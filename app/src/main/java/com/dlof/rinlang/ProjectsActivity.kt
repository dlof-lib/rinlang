package com.dlof.rinlang

import android.app.AlertDialog
import android.content.Intent
import android.graphics.BitmapFactory
import android.graphics.Color
import android.graphics.drawable.BitmapDrawable
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.net.Uri
import androidx.activity.result.contract.ActivityResultContracts
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import android.widget.ArrayAdapter
import android.widget.PopupMenu
import android.widget.RadioButton
import android.widget.LinearLayout
import android.widget.Switch
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import androidx.core.view.isVisible
import androidx.recyclerview.widget.GridLayoutManager
import androidx.recyclerview.widget.ItemTouchHelper
import androidx.swiperefreshlayout.widget.SwipeRefreshLayout
import androidx.recyclerview.widget.RecyclerView

/**
 * شاشة "أنشئ مشروع": تعرض كل مشاريع Rin الموجودة (مجلدات داخل filesDir/projects)
 * وتسمح بإنشاء مشروع جديد، إعادة تسميته، حذفه، أو فتحه (ينتقل لشاشة الملفات
 * الخاصة به عبر [FilesActivity]).
 */
class ProjectsActivity : RinBaseActivity() {

    private lateinit var rvProjects: RecyclerView
    private lateinit var txtEmpty: View
    private lateinit var txtEmptyTitle: TextView
    private lateinit var txtEmptyHint: TextView
    private lateinit var txtProjectCount: TextView
    private lateinit var adapter: ProjectsAdapter

    // --- التحديد المتعدد + الإيماءات (FileSelection.kt) ---
    private val selection = SelectionModel()
    private lateinit var selBar: View
    private lateinit var txtSelCount: TextView
    private lateinit var fabNewProjectView: View
    private val selBackCallback = object : androidx.activity.OnBackPressedCallback(false) {
        override fun handleOnBackPressed() { clearSelection() }
    }

    /** كل المشاريع بعد الفرز، قبل تطبيق فلتر البحث — المصدر الذي يُعاد فلترته عند كل كتابة. */
    private var sortedProjects: List<Project> = emptyList()
    private var searchQuery: String = ""

    /** فلتر نوع المشروع (null = كل الأنواع) — يُضبط من «تصفية حسب النوع» في قائمة الفرز. */
    private var typeFilter: ProjectType? = null

    /** أسماء المشاريع المثبّتة (تُحدَّث في refresh) — تُقرأ من البطاقات لإظهار شارة التثبيت. */
    private var pinnedNames: Set<String> = emptySet()

    /** مستورد حزمة مشروع Rin الرسمية RinPak (*.rinpak) — ويقبل .rinproj القديمة. */
    private val importProjectLauncher = registerForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        uri ?: return@registerForActivityResult
        importProject(uri)
    }

    // ---- مزامنة مشروع مع مجلد على الهاتف ----
    private var pendingLink: Project? = null
    private val linkFolderLauncher = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri: Uri? ->
        val p = pendingLink; pendingLink = null
        if (uri == null || p == null) return@registerForActivityResult
        ExternalProjectSaver.persist(this, uri)
        if (ExternalProjectSaver.check(this, uri) != ExternalProjectSaver.Check.OK) {
            Toast.makeText(this, R.string.wiz_save_not_writable, Toast.LENGTH_LONG).show(); return@registerForActivityResult
        }
        ExternalProjectSaver.setDefaultTree(this, uri)
        runSave { ExternalProjectSaver.saveNew(applicationContext, p, uri, false, true) }
    }

    private fun syncProject(project: Project) {
        if (ExternalProjectSaver.linkOf(this, project.name) == null) { pendingLink = project; linkFolderLauncher.launch(null); return }
        runSave { ExternalProjectSaver.sync(applicationContext, project) }
    }

    private fun runSave(job: () -> ExternalProjectSaver.Result) {
        Thread {
            val r = job()
            runOnUiThread {
                val msg = when {
                    !r.ok -> getString(R.string.proj_sync_failed, r.error ?: "?")
                    r.files == 0 -> getString(R.string.proj_sync_none)
                    else -> getString(R.string.proj_sync_done, r.files)
                }
                Toast.makeText(this, msg, Toast.LENGTH_LONG).show()
            }
        }.start()
    }

    /** معالج «مشروع جديد» (NewProjectActivity): عند النجاح يعيد اسم المشروع فنفتحه مباشرة. */
    private val newProjectLauncher = registerForActivityResult(
        ActivityResultContracts.StartActivityForResult()
    ) { result ->
        if (result.resultCode == RESULT_OK) {
            val created = result.data?.getStringExtra(NewProjectActivity.EXTRA_CREATED) ?: return@registerForActivityResult
            refresh()
            ProjectManager.listProjects(this).firstOrNull { it.name == created }?.let { openProject(it) }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_projects)
        RinLoading.startup(this, 700L)
        BottomNavHelper.setup(this, BottomNavTab.PROJECTS)

        findViewById<TextView>(R.id.txtToolbarTitle).text = getString(R.string.projects_screen_title)
        findViewById<View>(R.id.btnToolbarBack).setOnClickListener { finish() }

        rvProjects = findViewById(R.id.rvProjects)
        txtEmpty = findViewById(R.id.txtEmptyProjects)
        txtEmptyTitle = findViewById(R.id.txtEmptyProjectsTitle)
        txtEmptyHint = findViewById(R.id.txtEmptyProjectsHint)
        txtProjectCount = findViewById(R.id.txtProjectCount)
        val fabNewProject: View = findViewById(R.id.fabNewProject)

        adapter = ProjectsAdapter(
            onOpen = { project -> openProject(project) },
            onRename = { project -> showRenameDialog(project) },
            onDelete = { project -> showDeleteConfirm(project) },
            onMove = { project -> showMoveDialog(project) },
            onExport = { project -> exportProject(project) },
            onDownload = { project -> DownloadExporter.saveProject(this, project) },
            onSync = { project -> syncProject(project) },
            onPin = { project -> togglePin(project) },
            onDuplicate = { project -> duplicateProject(project) },
            onInfo = { project -> showProjectInfo(project) },
            isPinned = { project -> project.name in pinnedNames },
            selection = selection,
            onSelectionChanged = { onSelectionChanged() }
        )
        // شبكة عمودين بمظهر "غلاف ألبوم" (انظر item_project.xml) بدل قائمة مسطّحة أحادية
        // العمود — يوحّد مظهر شاشة "مشاريعي" مع شاشة "الألبومات" بدل أن تبدو شاشتين من
        // تطبيقين مختلفين.
        rvProjects.layoutManager = GridLayoutManager(this, savedColumns())
        rvProjects.adapter = adapter
        setupGestures()

        fabNewProject.setOnClickListener { newProjectLauncher.launch(Intent(this, NewProjectActivity::class.java)) }
        // ضغطة مستمرة على زر «مشروع جديد» = قائمة الاستيراد (ملف/مستودع) مباشرة.
        fabNewProject.setOnLongClickListener { showImportChoices(); true }
        handleIncomingPackage(intent)
        findViewById<View>(R.id.btnProjectAlbums).setOnClickListener { startActivity(Intent(this, AlbumsActivity::class.java)) }
        findViewById<View>(R.id.btnProjectImport).setOnClickListener {
            showImportChoices()
        }
        // فُتح التطبيق من أيقونة RinPak في قائمة التطبيقات (alias RinPakLauncher): اعرض منتقي الحزم مباشرة.
        if (savedInstanceState == null) handleLauncherIntent(intent)
        findViewById<View>(R.id.btnProjectSort).setOnClickListener { anchor -> showSortMenu(anchor) }

        // شريط البحث كان موجوداً بصرياً فقط بلا أي منطق خلفه — الكتابة فيه لم تكن تفعل شيئاً.
        // الآن يفلتر شبكة المشاريع فورياً بحسب الاسم مع كل حرف يُكتب.
        findViewById<EditText>(R.id.inputProjectSearch).addTextChangedListener(object : android.text.TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) {}
            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {
                searchQuery = s?.toString().orEmpty()
                applyFilter()
            }
            override fun afterTextChanged(s: android.text.Editable?) {}
        })
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        handleIncomingPackage(intent)
        handleLauncherIntent(intent)
    }

    /** «استيراد»: من ملف (RinPak/ZIP) أو من مستودع (GitHub وغيره). */
    private fun showImportChoices() {
        IconMenu.show(this, getString(R.string.import_project_action), listOf(
            IconMenu.Item(R.drawable.fx_zip, getString(R.string.repo_import_from_file)) { pickPackage() },
            IconMenu.Item(R.drawable.fx_repo, getString(R.string.repo_import_from_repo)) {
                RepoRestore.showImportDialog(this) { project ->
                    refresh()
                    openProject(project)
                }
            }
        ))
    }

    private fun pickPackage() {
        importProjectLauncher.launch(arrayOf(ProjectManager.OFFICIAL_PROJECT_MIME, ProjectManager.LEGACY_PROJECT_MIME, "application/zip", "application/octet-stream", "*/*"))
    }

    private fun handleLauncherIntent(intent: Intent?) {
        if (intent?.action == Intent.ACTION_MAIN && intent.component?.className?.endsWith(".RinPakLauncher") == true) {
            intent.action = null // مرة واحدة فقط (لا يتكرر مع تدوير الشاشة)
            pickPackage()
        }
    }

    /**
     * استقبال ملف .rinpak من مدير الملفات/البريد/المحادثات: ACTION_VIEW (alias RinPakFileViewer) أو
     * ACTION_SEND (زر «مشاركة» في أي تطبيق). الرابط يُنسخ ويُفحص في خيط خلفي ([importProject]).
     */
    private fun handleIncomingPackage(intent: Intent?) {
        val uri = RinPakActions.incomingUri(intent) ?: return
        intent?.data = null // لا نعيد عرض الحوار عند تدوير الشاشة
        intent?.action = Intent.ACTION_MAIN
        importProject(uri)
    }

    /** قائمة "ترتيب المشاريع" المنبثقة من رأس الشاشة: تكرار سريع لخيارات AppSettings.setProjectSort
     * المتاحة أصلاً في الإعدادات، لكن مباشرة فوق شاشة المشاريع نفسها. */
    // ---- التحديد المتعدد والإيماءات ----

    private fun savedColumns(): Int =
        getSharedPreferences("rin_projects_view", MODE_PRIVATE).getInt("cols", 2).coerceIn(1, 3)

    private fun setColumns(n: Int) {
        val c = n.coerceIn(1, 3)
        getSharedPreferences("rin_projects_view", MODE_PRIVATE).edit().putInt("cols", c).apply()
        (rvProjects.layoutManager as GridLayoutManager).spanCount = c
        adapter.notifyDataSetChanged()
    }

    private fun setupGestures() {
        selBar = findViewById(R.id.layoutProjSelBar)
        txtSelCount = findViewById(R.id.txtProjSelCount)
        fabNewProjectView = findViewById(R.id.fabNewProject)
        onBackPressedDispatcher.addCallback(this, selBackCallback)

        // 1) ضغطة مستمرة على بطاقة = بدء التحديد، ثم سحب ↑↓←→ = تحديد نطاق (بترتيب الشبكة).
        rvProjects.addOnItemTouchListener(
            DragSelectTouchListener(
                rv = rvProjects, model = selection,
                keyAt = { adapter.keyAt(it) },
                onChanged = { onSelectionChanged() },
                handleViewIds = intArrayOf(R.id.frameProjectTypeIcon)
            )
        )

        // 2) سحب البطاقة أفقياً: يمين = إعادة تسمية، يسار = حذف (مع تأكيد وتراجع).
        val swipe = RowSwipeCallback(
            ctx = this, model = selection,
            rightAction = RowSwipeCallback.Action(
                R.drawable.ic_edit_pencil, ContextCompat.getColor(this, R.color.rin_proj_accent), getString(R.string.swipe_rename_label)
            ) { pos -> adapter.projectAt(pos)?.let { showRenameDialog(it) } },
            leftAction = RowSwipeCallback.Action(
                R.drawable.ic_trash_red, 0xFFE5484D.toInt(), getString(R.string.swipe_delete_label)
            ) { pos -> adapter.projectAt(pos)?.let { confirmDeleteProjects(listOf(it)) } },
            cornerDp = 18f
        )
        ItemTouchHelper(swipe).attachToRecyclerView(rvProjects)

        // 3) سحب لأسفل من أعلى القائمة = تحديث.
        findViewById<SwipeRefreshLayout>(R.id.swipeProjects).apply {
            setColorSchemeColors(ContextCompat.getColor(this@ProjectsActivity, R.color.rin_proj_accent))
            setOnRefreshListener { refresh(); isRefreshing = false }
        }

        // 4) حركة القرص: تصغير = أعمدة أكثر (بطاقات أصغر)، تكبير = أعمدة أقل (بطاقات أكبر).
        val pinch = object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
            private var acc = 1f
            override fun onScaleBegin(d: ScaleGestureDetector): Boolean { acc = 1f; return true }
            override fun onScale(d: ScaleGestureDetector): Boolean { acc *= d.scaleFactor; return true }
            override fun onScaleEnd(d: ScaleGestureDetector) {
                val cur = (rvProjects.layoutManager as GridLayoutManager).spanCount
                when {
                    acc < 0.85f && cur < 3 -> setColumns(cur + 1)
                    acc > 1.15f && cur > 1 -> setColumns(cur - 1)
                }
            }
        }
        val pinchDetector = ScaleGestureDetector(this, pinch)
        rvProjects.addOnItemTouchListener(object : RecyclerView.SimpleOnItemTouchListener() {
            override fun onInterceptTouchEvent(rv: RecyclerView, e: MotionEvent): Boolean {
                pinchDetector.onTouchEvent(e)
                return false
            }
        })

        // 5) عنوان الشاشة: نقرتان = أول القائمة، ضغطة مستمرة = آخرها.
        val titleGestures = GestureDetector(this, object : GestureDetector.SimpleOnGestureListener() {
            override fun onDoubleTap(e: MotionEvent): Boolean {
                if (adapter.itemCount > 0) rvProjects.smoothScrollToPosition(0); return true
            }
            override fun onLongPress(e: MotionEvent) {
                if (adapter.itemCount > 0) rvProjects.smoothScrollToPosition(adapter.itemCount - 1)
            }
        })
        findViewById<View>(R.id.txtToolbarTitle).setOnTouchListener { _, ev -> titleGestures.onTouchEvent(ev); true }

        // 6) ضغطة مستمرة على عدّاد المشاريع = تبديل عدد الأعمدة بالتدوير (1 ← 2 ← 3).
        findViewById<View>(R.id.btnProjectSort).setOnLongClickListener {
            val cur = (rvProjects.layoutManager as GridLayoutManager).spanCount
            setColumns(if (cur >= 3) 1 else cur + 1); true
        }

        findViewById<View>(R.id.btnProjSelClose).setOnClickListener { clearSelection() }
        findViewById<View>(R.id.btnProjSelAll).setOnClickListener {
            val all = adapter.allKeys()
            if (all.isNotEmpty() && all.all { it in selection }) selection.clear() else all.forEach { selection.add(it) }
            onSelectionChanged()
        }
        findViewById<View>(R.id.btnProjSelMove).setOnClickListener { showBatchMoveDialog(selectedProjects()) }
        findViewById<View>(R.id.btnProjSelDownload).setOnClickListener {
            DownloadExporter.saveProjects(this, selectedProjects())
        }
        findViewById<View>(R.id.btnProjSelDelete).setOnClickListener { confirmDeleteProjects(selectedProjects()) }
    }

    private fun selectedProjects(): List<Project> = adapter.allProjects().filter { it.dir.absolutePath in selection }

    private fun onSelectionChanged() {
        adapter.refreshSelection()
        updateSelectionBar()
    }

    private fun updateSelectionBar() {
        val active = selection.active
        selBar.isVisible = active
        fabNewProjectView.isVisible = !active
        selBackCallback.isEnabled = active
        if (active) txtSelCount.text = getString(R.string.selection_count_format, selection.count)
    }

    private fun clearSelection() {
        if (!selection.active) return
        selection.clear()
        onSelectionChanged()
    }

    /** حذف مشروع أو أكثر إلى سلة مؤقتة مع زر "تراجع" فوري. */
    private fun confirmDeleteProjects(projects: List<Project>) {
        if (projects.isEmpty()) return
        AlertDialog.Builder(this)
            .setTitle(R.string.delete_project_title)
            .setMessage(
                if (projects.size == 1) getString(R.string.delete_project_confirm, projects[0].name)
                else getString(R.string.proj_delete_many_confirm, projects.size)
            )
            .setPositiveButton(R.string.delete) { _, _ ->
                val batch = FileTrash.trash(this, "__projects__", projects.map { it.dir })
                selection.clear()
                refresh()
                if (batch != null) {
                    com.google.android.material.snackbar.Snackbar
                        .make(findViewById(android.R.id.content), getString(R.string.selection_done_toast, batch.moves.size),
                            com.google.android.material.snackbar.Snackbar.LENGTH_LONG)
                        .setAction(R.string.undo_action) { FileTrash.restore(batch); refresh() }
                        .show()
                }
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    /** نقل عدة مشاريع إلى ألبوم دفعة واحدة. */
    private fun showBatchMoveDialog(projects: List<Project>) {
        if (projects.isEmpty()) return
        val albums = ProjectAlbumManager.listAlbums(this)
        if (albums.isEmpty()) {
            Toast.makeText(this, R.string.move_no_folders, Toast.LENGTH_SHORT).show()
            return
        }
        AlertDialog.Builder(this)
            .setTitle(R.string.album_move_title)
            .setItems(albums.toTypedArray()) { _, which ->
                var ok = 0; var failed = 0
                for (p in projects) {
                    try { ProjectAlbumManager.moveProjectToAlbum(this, p, albums[which]); ok++ }
                    catch (_: Throwable) { failed++ }
                }
                val msg = listOfNotNull(
                    if (ok > 0) getString(R.string.selection_done_toast, ok) else null,
                    if (failed > 0) getString(R.string.selection_skipped_toast, failed) else null
                ).joinToString("\n")
                Toast.makeText(this, msg, Toast.LENGTH_LONG).show()
                selection.clear()
                refresh()
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    private fun showSortMenu(anchor: View) {
        val popup = PopupMenu(this, anchor)
        popup.menuInflater.inflate(R.menu.menu_project_sort, popup.menu)
        popup.menu.add(0, MENU_FILTER_TYPE, 90, getString(R.string.proj_filter_type))
        popup.setOnMenuItemClickListener { item ->
            if (item.itemId == MENU_FILTER_TYPE) {
                showTypeFilterDialog()
                return@setOnMenuItemClickListener true
            }
            val value = when (item.itemId) {
                R.id.sortProjectsName -> "name"
                R.id.sortProjectsType -> "type"
                else -> "recent"
            }
            AppSettings.setProjectSort(this, value)
            refresh()
            true
        }
        popup.show()
    }

    override fun onResume() {
        super.onResume()
        refresh()
    }

    private fun refresh() {
        sortedProjects = ProjectManager.listProjects(this).let { list ->
            when (AppSettings.getProjectSort(this)) {
                AppSettings.SORT_NAME -> list.sortedBy { it.name.lowercase() }
                AppSettings.SORT_TYPE -> list.sortedWith(compareBy<Project> { it.type.id }.thenBy { it.name.lowercase() })
                else -> list
            }
        }
        // المشاريع المثبّتة أولاً (الفرز مستقر فيبقى الترتيب المختار داخل كل مجموعة).
        ProjectPins.prune(this, sortedProjects.map { it.name }.toSet())
        pinnedNames = ProjectPins.all(this)
        sortedProjects = sortedProjects.sortedByDescending { it.name in pinnedNames }
        // عدّاد المشاريع كان نصاً ثابتاً على "لا توجد مشاريع" دوماً بغضّ النظر عن العدد
        // الفعلي — لم يكن مربوطاً بأي منطق. الآن يعرض العدد الحقيقي.
        txtProjectCount.text = if (sortedProjects.isEmpty()) {
            getString(R.string.projects_count_zero)
        } else {
            getString(R.string.projects_count_format, sortedProjects.size)
        }
        applyFilter()
    }

    /** يطبّق فلتر البحث الحالي فوق [sortedProjects] ويُحدّث الشبكة وحالة "لا توجد نتائج/مشاريع". */
    private fun applyFilter() {
        val query = searchQuery.trim()
        val byType = typeFilter?.let { t -> sortedProjects.filter { it.type == t } } ?: sortedProjects
        val filtered = if (query.isEmpty()) {
            byType
        } else {
            byType.filter { it.name.contains(query, ignoreCase = true) }
        }
        txtProjectCount.text = when {
            sortedProjects.isEmpty() -> getString(R.string.projects_count_zero)
            filtered.size != sortedProjects.size -> getString(R.string.proj_count_filtered, filtered.size, sortedProjects.size)
            else -> getString(R.string.projects_count_format, sortedProjects.size)
        }
        adapter.submit(filtered)
        if (::selBar.isInitialized) {
            selection.retainOnly(filtered.map { it.dir.absolutePath }.toSet())
            updateSelectionBar()
        }

        if (filtered.isEmpty()) {
            txtEmpty.visibility = View.VISIBLE
            if (sortedProjects.isEmpty()) {
                txtEmptyTitle.text = getString(R.string.no_projects_yet)
                txtEmptyHint.text = getString(R.string.no_projects_hint)
                txtEmptyHint.visibility = View.VISIBLE
            } else {
                txtEmptyTitle.text = getString(R.string.no_search_results)
                txtEmptyHint.visibility = View.GONE
            }
        } else {
            txtEmpty.visibility = View.GONE
        }
    }

    private fun exportProject(project: Project) = RinPakActions.startExport(this, project)

    private fun openProject(project: Project) {
        val intent = Intent(this, FilesActivity::class.java)
        intent.putExtra(FilesActivity.EXTRA_PROJECT_NAME, project.name)
        startActivity(intent)
    }

    /**
     * استيراد حزمة مشروع على مراحل، كلها خارج خيط الواجهة (الحزم قد تبلغ مئات الميغابايت):
     * نسخ الحزمة إلى ملف مؤقت ← فحص المانيفست والتوقيع ← معاينة + تقييم ثقة الناشر ← اختيار الإجراء
     * (نسخة جديدة / استبدال / ثقة بالناشر / تحقق فقط) ← فك وتحقق كاملان ← تثبيت ذري.
     */
    private fun importProject(uri: Uri) {
        val main = android.os.Handler(android.os.Looper.getMainLooper())
        val progress = RinDownloadProgressDialog(this, RinPakActions.displayName(this, uri))
        progress.show()
        Thread {
            var staged: java.io.File? = null
            try {
                staged = RinPakActions.stageIncoming(this, uri) { c, t -> main.post { progress.updateProgress(c, if (t > 0) t else c) } }
                val stagedUri = Uri.fromFile(staged)
                val info = ProjectManager.inspectProjectPackage(this, stagedUri)
                val file = staged
                main.post { progress.dismiss(); showImportPreview(file, stagedUri, info) }
            } catch (t: Throwable) {
                staged?.delete()
                main.post {
                    progress.dismiss()
                    Toast.makeText(this, "${getString(R.string.import_project_error)}: ${t.message}", Toast.LENGTH_LONG).show()
                }
            }
        }.start()
    }

    private fun showImportPreview(staged: java.io.File, stagedUri: Uri, info: ProjectManager.ProjectPackageInfo) {
        val trust = RinPakActions.trust(this)
        val assessment = trust.assess(info.name, info.signerKeyId, RinPakSigner.deviceKeyId(this))
        val analysis = info.analysis
        val incompatible = analysis?.incompatible == true
        val sizeKb = (info.totalBytes + 1023) / 1024
        val summary = buildString {
            append(info.name)
            if (info.version.isNotBlank()) append("  v").append(info.version)
            if (info.id.isNotBlank()) append("\n").append(getString(R.string.rinpak_info_id, info.id))
            append("\nالنوع: ").append(info.type.id)
            append("\nالملفات: ").append(info.fileCount)
            if (!info.legacy) append(" (").append(sizeKb).append(" KB)")
            if (info.description.isNotBlank()) append("\n").append(info.description)
            if (info.author.isNotBlank()) append("\nالمؤلف: ").append(info.author)
            if (info.license.isNotBlank()) append("\nالرخصة: ").append(info.license)
            if (info.tags.isNotEmpty()) append("\n#").append(info.tags.joinToString(" #"))
            if (info.generator.isNotBlank()) append("\nأُنشئت بواسطة: ").append(info.generator)
            if (info.permissions.isNotEmpty()) append("\nالصلاحيات: ").append(info.permissions.joinToString())
            if (!info.legacy) append("\n").append(trustLine(assessment))
            // التحليل الأمني (RinPak.analyze): كود أصلي، سكربتات، انتحال اتجاه النص، صلاحيات حساسة، توافق الإصدار.
            analysis?.findings?.forEach { f ->
                val line = when (f.code) {
                    "NATIVE_CODE" -> getString(R.string.rinpak_find_native, f.detail)
                    "BIDI_SPOOF" -> getString(R.string.rinpak_find_bidi, f.detail)
                    "EMBEDDED_PACKAGE" -> getString(R.string.rinpak_find_package, f.detail)
                    "SHELL_SCRIPT" -> getString(R.string.rinpak_find_script, f.detail)
                    "SENSITIVE_PERMISSIONS" -> getString(R.string.rinpak_find_perms, f.detail)
                    "NEWER_RIN_REQUIRED" -> getString(R.string.rinpak_find_newer, f.detail)
                    else -> null // ملاحظات INFO لا تحتاج تنبيهاً (غير موقّعة تظهر في سطر الثقة)
                }
                if (line != null) append("\n").append(line)
            }
            append(if (info.legacy) "\nصيغة قديمة (.rinproj) — بلا بصمات تحقق"
                   else "\nRinPak v${info.formatVersion} — تم التحقق من سلامة المانيفست\n" + getString(R.string.rinpak_fingerprint, info.root.take(12)))
        }
        val builder = AlertDialog.Builder(this)
            .setTitle(if (assessment.isWarning) getString(R.string.rinpak_warning_title) else getString(R.string.import_project_preview_title))
            .setMessage(summary)
            .setCancelable(false)
            .setNeutralButton(R.string.rinpak_preview_verify) { _, _ -> verifyStaged(staged, stagedUri, info) }
            .setNegativeButton(R.string.cancel) { _, _ -> staged.delete() }
        // أيقونة الحزمة (موثّقة بالـSHA-256 داخل المانيفست) أو شعار RinPak الافتراضي.
        val bmp = info.iconPng?.let { BitmapFactory.decodeByteArray(it, 0, it.size) }
        if (bmp != null) builder.setIcon(BitmapDrawable(resources, bmp)) else builder.setIcon(R.drawable.ic_rinpak_file)
        // الحزمة التي تتطلب Rin أحدث لا تُستورد (يبقى «تحقق فقط»)؛ والعالية الخطورة تحتاج تأكيداً ثانياً.
        if (!incompatible) {
            builder.setPositiveButton(R.string.rinpak_preview_continue) { _, _ ->
                confirmRiskThen(analysis) { showImportChoices(staged, stagedUri, info, assessment) }
            }
        }
        builder.show()
    }

    /** الحزم عالية الخطورة تحتاج تأكيداً ثانياً صريحاً قبل المتابعة. */
    private fun confirmRiskThen(analysis: RinPak.Analysis?, action: () -> Unit) {
        if (analysis == null || analysis.risk != RinPak.Level.HIGH) { action(); return }
        AlertDialog.Builder(this)
            .setTitle(R.string.rinpak_risk_confirm_title)
            .setMessage(R.string.rinpak_risk_confirm_message)
            .setPositiveButton(R.string.rinpak_risk_confirm_yes) { _, _ -> action() }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    private fun trustLine(a: RinPakTrust.Assessment): String = when (a.status) {
        RinPakTrust.Status.UNSIGNED -> getString(R.string.rinpak_trust_unsigned)
        RinPakTrust.Status.OWN -> getString(R.string.rinpak_trust_own, a.keyId)
        RinPakTrust.Status.TRUSTED -> getString(R.string.rinpak_trust_trusted, a.label?.let { " ($it)" }.orEmpty(), a.keyId)
        RinPakTrust.Status.KNOWN_SIGNER -> getString(R.string.rinpak_trust_known, a.keyId)
        RinPakTrust.Status.NEW_SIGNER -> getString(R.string.rinpak_trust_new, a.keyId)
        RinPakTrust.Status.KEY_CHANGED -> getString(R.string.rinpak_trust_changed, a.keyId, a.previousKeyId)
        RinPakTrust.Status.SIGNATURE_REMOVED -> getString(R.string.rinpak_trust_removed, a.previousKeyId)
    }

    /** تحقق كامل بلا كتابة على القرص (SHA-256 لكل ملف + التوقيع) ثم العودة للمعاينة. */
    private fun verifyStaged(staged: java.io.File, stagedUri: Uri, info: ProjectManager.ProjectPackageInfo) {
        if (info.legacy) {
            Toast.makeText(this, R.string.rinpak_verify_legacy, Toast.LENGTH_LONG).show()
            showImportPreview(staged, stagedUri, info); return
        }
        val main = android.os.Handler(android.os.Looper.getMainLooper())
        val progress = RinDownloadProgressDialog(this, staged.name)
        progress.show()
        Thread {
            val result = runCatching {
                staged.inputStream().buffered().use { RinPak.verify(it, { d, t -> main.post { progress.updateProgress(d, t) } }) }
            }
            main.post {
                progress.dismiss()
                val msg = result.fold(
                    { getString(R.string.rinpak_verify_ok, it.fileCount) },
                    { "${getString(R.string.rinpak_verify_fail)}: ${it.message}" }
                )
                AlertDialog.Builder(this)
                    .setMessage(msg)
                    .setCancelable(false)
                    .setPositiveButton(android.R.string.ok) { _, _ -> showImportPreview(staged, stagedUri, info) }
                    .show()
            }
        }.start()
    }

    private fun showImportChoices(
        staged: java.io.File, stagedUri: Uri, info: ProjectManager.ProjectPackageInfo, a: RinPakTrust.Assessment
    ) {
        val exists = ProjectManager.projectExists(this, info.name)
        val labels = ArrayList<String>()
        val actions = ArrayList<() -> Unit>()
        labels += getString(R.string.rinpak_choice_import_new)
        actions += { runImport(staged, stagedUri, info, replace = false, trustPublisher = false) }
        if (exists) {
            labels += getString(R.string.rinpak_choice_replace, info.name)
            actions += { confirmReplace(staged, stagedUri, info) }
        }
        if (!info.legacy && a.canTrust) {
            labels += getString(R.string.rinpak_choice_import_trust)
            actions += { runImport(staged, stagedUri, info, replace = false, trustPublisher = true) }
        }
        AlertDialog.Builder(this)
            .setTitle(info.name)
            .setItems(labels.toTypedArray()) { _, which -> actions[which]() }
            .setNegativeButton(R.string.cancel) { _, _ -> staged.delete() }
            .setCancelable(false)
            .show()
    }

    private fun confirmReplace(staged: java.io.File, stagedUri: Uri, info: ProjectManager.ProjectPackageInfo) {
        AlertDialog.Builder(this)
            .setMessage(getString(R.string.rinpak_replace_warning, info.name))
            .setCancelable(false)
            .setPositiveButton(R.string.rinpak_choice_replace_confirm) { _, _ ->
                runImport(staged, stagedUri, info, replace = true, trustPublisher = false)
            }
            .setNegativeButton(R.string.cancel) { _, _ -> staged.delete() }
            .show()
    }

    private fun runImport(
        staged: java.io.File, stagedUri: Uri, info: ProjectManager.ProjectPackageInfo,
        replace: Boolean, trustPublisher: Boolean
    ) {
        val main = android.os.Handler(android.os.Looper.getMainLooper())
        val progress = RinDownloadProgressDialog(this, staged.name)
        progress.show()
        Thread {
            try {
                val project = ProjectManager.importProjectPackage(
                    this, stagedUri, replaceExisting = replace,
                    onProgress = { d, t -> main.post { progress.updateProgress(d, t) } }
                )
                val trust = RinPakActions.trust(this)
                trust.recordImport(info.name, info.signerKeyId)
                if (trustPublisher && info.signerKeyId != null) {
                    trust.trust(info.signerKeyId, info.author.ifBlank { info.name })
                }
                main.post {
                    progress.dismiss()
                    refresh()
                    Toast.makeText(this, getString(R.string.import_project_success, project.name), Toast.LENGTH_LONG).show()
                }
            } catch (t: Throwable) {
                main.post {
                    progress.dismiss()
                    Toast.makeText(this, "${getString(R.string.import_project_error)}: ${t.message}", Toast.LENGTH_LONG).show()
                }
            } finally {
                staged.delete()
            }
        }.start()
    }

    /**
     * حوار "مشروع جديد": اسم المشروع + صفوف اختيار النوع في قسمين — الويب (HTML + Rin / HTML + JS)
     * وRin (Free/Container/Table/UI/Illust، انظر [ProjectType]). عند الضغط على "إنشاء" تظهر مراحل الإنشاء
     * (جاري التحميل.. / يتم التجهيز.. / تم..) عبر [ProjectCreationProgressDialog]، ثم يُفتح
     * المشروع تلقائياً في [FilesActivity].
     */
    private fun showCreateDialog() {
        val view = LayoutInflater.from(this).inflate(R.layout.dialog_create_project, null)
        val input: EditText = view.findViewById(R.id.inputProjectName)
        // بطاقات نوع المشروع أصبحت LinearLayout (أيقونة + عنوان + وصف) بدل TextView مفردة،
        // لكن منطق التحديد (isSelected) نفسه لأن bg_project_type_chip.xml selector يعمل على أي View.
        val chipContainer: View = view.findViewById(R.id.chipTypeContainer)
        val chipTable: View = view.findViewById(R.id.chipTypeTable)
        val chipUi: View = view.findViewById(R.id.chipTypeUi)
        val chipFree: View = view.findViewById(R.id.chipTypeFree)
        val chipIllust: View = view.findViewById(R.id.chipTypeIllust)
        val chips = mapOf(
            chipContainer to ProjectType.CONTAINER,
            chipTable to ProjectType.TABLE,
            chipUi to ProjectType.UI,
            chipFree to ProjectType.FREE,
            chipIllust to ProjectType.ILLUST,
            view.findViewById<View>(R.id.chipTypeHtml) to ProjectType.HTML,
            view.findViewById<View>(R.id.chipTypeHtmlJs) to ProjectType.HTML_JS
        )

        // قسم "رسم الواجهة" (يظهر فقط عند اختيار نوع UI): توب بار/بلا توب بار، قائمة جانبية/بلا
        // قائمة جانبية، ولون أساسي — تُقرأ كلها عند الضغط على "إنشاء" وتُمرَّر كـ
        // ProjectManager.UiDesignOptions لتوليد main.rin المطابق (انظر ProjectManager.kt).
        val sectionUiDesign: View = view.findViewById(R.id.sectionUiDesign)
        val switchUiTopBar: Switch = view.findViewById(R.id.switchUiTopBar)
        val switchUiSidebar: Switch = view.findViewById(R.id.switchUiSidebar)
        val rowUiColors: LinearLayout = view.findViewById(R.id.rowUiColors)
        val rowUiTextColor: LinearLayout = view.findViewById(R.id.rowUiTextColor)
        val rowUiBackground: LinearLayout = view.findViewById(R.id.rowUiBackground)
        val switchUiBottomNav: Switch = view.findViewById(R.id.switchUiBottomNav)
        val radioUiFilled: RadioButton = view.findViewById(R.id.radioUiFilled)
        val radioUiSoft: RadioButton = view.findViewById(R.id.radioUiSoft)
        val radioUiOutline: RadioButton = view.findViewById(R.id.radioUiOutline)
        val spinnerUiFont: android.widget.Spinner = view.findViewById(R.id.spinnerUiFont)
        val spinnerUiTypography: android.widget.Spinner = view.findViewById(R.id.spinnerUiTypography)
        val spinnerUiRadius: android.widget.Spinner = view.findViewById(R.id.spinnerUiRadius)
        val uiPreview: UiDesignPreviewView = view.findViewById(R.id.uiDesignPreview)

        // لوحة الألوان الأساسية المتاحة لاختيار المستخدم؛ أول لون (البنفسجي) هو الافتراضي
        // نفسه المستخدم سابقاً في قالب UI الثابت، حتى لا يتغيّر الشكل الافتراضي لمن لا يلمس هذا الخيار.
        val colorPalette = listOf(
            R.color.ui_design_color_purple,
            R.color.ui_design_color_blue,
            R.color.ui_design_color_green,
            R.color.ui_design_color_amber,
            R.color.ui_design_color_pink,
            R.color.ui_design_color_cyan
        ).map { ContextCompat.getColor(this, it) }
        // فهرس اصطناعي (خارج مدى colorPalette) يمثّل اختيار "لون مخصص" عبر عجلة الألوان الكاملة
        // بدل أحد الألوان الجاهزة الستة.
        val customColorIndex = colorPalette.size
        var selectedColorIndex = 0
        var customColor: Int? = null
        var backgroundColor = ContextCompat.getColor(this, R.color.rin_background)
        var textColor = ContextCompat.getColor(this, R.color.rin_on_toolbar)

        val swatchSizePx = (30 * resources.displayMetrics.density).toInt()
        val swatchStrokePx = (2.5f * resources.displayMetrics.density).toInt()
        val plusIconPx = (7 * resources.displayMetrics.density).toInt()

        fun renderColorSwatches() {
            rowUiColors.removeAllViews()
            colorPalette.forEachIndexed { index, color ->
                val swatch = View(this)
                val params = LinearLayout.LayoutParams(0, swatchSizePx, 1f).apply {
                    val marginPx = (4 * resources.displayMetrics.density).toInt()
                    setMargins(marginPx, 0, marginPx, 0)
                }
                swatch.layoutParams = params
                swatch.background = GradientDrawable().apply {
                    shape = GradientDrawable.OVAL
                    setColor(color)
                    if (index == selectedColorIndex) {
                        setStroke(swatchStrokePx, ContextCompat.getColor(this@ProjectsActivity, R.color.rin_on_toolbar))
                    }
                }
                swatch.setOnClickListener {
                    selectedColorIndex = index
                    renderColorSwatches()
                    uiPreview.configure(colorPalette[selectedColorIndex], backgroundColor, textColor, switchUiTopBar.isChecked, switchUiSidebar.isChecked, switchUiBottomNav.isChecked, "filled", 14, "sans", "medium")
                }
                rowUiColors.addView(swatch)
            }

            // شارة "لون مخصص": تعرض علامة + فوق دائرة فارغة إن لم يُختر لون مخصص بعد، أو
            // اللون المخصص نفسه إن كان موجوداً. الضغط عليها يفتح عجلة الألوان الكاملة دوماً
            // (لتعديل الاختيار حتى لو كان محدَّداً سلفاً).
            val customSwatch = android.widget.ImageView(this)
            val customParams = LinearLayout.LayoutParams(0, swatchSizePx, 1f).apply {
                val marginPx = (4 * resources.displayMetrics.density).toInt()
                setMargins(marginPx, 0, marginPx, 0)
            }
            customSwatch.layoutParams = customParams
            val isCustomSelected = selectedColorIndex == customColorIndex
            customSwatch.background = GradientDrawable().apply {
                shape = GradientDrawable.OVAL
                if (customColor != null) {
                    setColor(customColor!!)
                } else {
                    setColor(ContextCompat.getColor(this@ProjectsActivity, android.R.color.transparent))
                }
                setStroke(
                    if (isCustomSelected) swatchStrokePx else (1.5f * resources.displayMetrics.density).toInt(),
                    ContextCompat.getColor(
                        this@ProjectsActivity,
                        if (isCustomSelected) R.color.rin_on_toolbar else R.color.rin_editor_hint
                    )
                )
            }
            if (customColor == null) {
                val plusIcon = ContextCompat.getDrawable(this, android.R.drawable.ic_input_add)?.mutate()
                plusIcon?.setTint(ContextCompat.getColor(this, R.color.rin_editor_hint))
                customSwatch.setImageDrawable(plusIcon)
                customSwatch.setPadding(plusIconPx, plusIconPx, plusIconPx, plusIconPx)
            } else {
                customSwatch.setImageDrawable(null)
                customSwatch.setPadding(0, 0, 0, 0)
            }
            customSwatch.contentDescription = getString(R.string.color_picker_custom_desc)
            customSwatch.setOnClickListener {
                showColorPickerDialog(customColor ?: colorPalette[selectedColorIndex.coerceIn(0, colorPalette.lastIndex)]) { pickedColor ->
                    customColor = pickedColor
                    selectedColorIndex = customColorIndex
                    renderColorSwatches()
                    uiPreview.configure(pickedColor, backgroundColor, textColor, switchUiTopBar.isChecked, switchUiSidebar.isChecked, switchUiBottomNav.isChecked, "filled", 14, "sans", "medium")
                }
            }
            rowUiColors.addView(customSwatch)
        }
        renderColorSwatches()

        fun addColorControl(row: LinearLayout, color: Int, onPick: (Int) -> Unit) {
            val swatch = View(this)
            val size = (34 * resources.displayMetrics.density).toInt()
            swatch.layoutParams = LinearLayout.LayoutParams(size, size).apply { setMargins(0, 2, 8, 2) }
            swatch.background = GradientDrawable().apply { shape = GradientDrawable.RECTANGLE; cornerRadius = 10f; setColor(color); setStroke(2, ContextCompat.getColor(this@ProjectsActivity, R.color.rin_divider)) }
            swatch.setOnClickListener { showColorPickerDialog(color, onPick) }
            row.removeAllViews(); row.addView(swatch)
        }

        fun currentUiColor(): Int =
            if (selectedColorIndex == customColorIndex) (customColor ?: colorPalette[0]) else colorPalette[selectedColorIndex]

        val fontAdapter = ArrayAdapter.createFromResource(this, R.array.ui_font_names, android.R.layout.simple_spinner_item).also { it.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item) }
        spinnerUiFont.adapter = fontAdapter
        val typoAdapter = ArrayAdapter.createFromResource(this, R.array.ui_typography_names, android.R.layout.simple_spinner_item).also { it.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item) }
        spinnerUiTypography.adapter = typoAdapter
        val radiusAdapter = ArrayAdapter.createFromResource(this, R.array.ui_radius_names, android.R.layout.simple_spinner_item).also { it.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item) }
        spinnerUiRadius.adapter = radiusAdapter
        spinnerUiRadius.setSelection(2)

        fun currentButtonStyle(): String = when { radioUiOutline.isChecked -> "outline"; radioUiSoft.isChecked -> "soft"; else -> "filled" }
        fun currentFont(): String = resources.getStringArray(R.array.ui_font_values)[spinnerUiFont.selectedItemPosition.coerceIn(0, 2)]
        fun currentTypography(): String = resources.getStringArray(R.array.ui_typography_values)[spinnerUiTypography.selectedItemPosition.coerceIn(0, 2)]
        fun currentRadius(): Int = resources.getIntArray(R.array.ui_radius_values)[spinnerUiRadius.selectedItemPosition.coerceIn(0, 4)]
        fun updateUiPreview() { uiPreview.configure(currentUiColor(), backgroundColor, textColor, switchUiTopBar.isChecked, switchUiSidebar.isChecked, switchUiBottomNav.isChecked, currentButtonStyle(), currentRadius(), currentFont(), currentTypography()) }

        addColorControl(rowUiTextColor, textColor) { textColor = it; updateUiPreview() }
        addColorControl(rowUiBackground, backgroundColor) { backgroundColor = it; updateUiPreview() }

        // Spinner (وأي AdapterView) لا يدعم setOnClickListener إطلاقاً — يرمي RuntimeException
        // فوراً عند أول محاولة استخدامه ("Don't call setOnClickListener for an AdapterView").
        // اختيار عنصر من Spinner أصلاً يُعاد بثه عبر setOnItemSelectedListener بالأسفل، فلا
        // حاجة لإضافته هنا أساساً.
        val previewListeners = listOf<View>(switchUiTopBar, switchUiSidebar, switchUiBottomNav, radioUiFilled, radioUiSoft, radioUiOutline)
        previewListeners.forEach { it.setOnClickListener { updateUiPreview() } }
        spinnerUiFont.setOnItemSelectedListener(object : android.widget.AdapterView.OnItemSelectedListener { override fun onNothingSelected(parent: android.widget.AdapterView<*>?) {} override fun onItemSelected(parent: android.widget.AdapterView<*>?, v: View?, position: Int, id: Long) { updateUiPreview() } })
        spinnerUiTypography.setOnItemSelectedListener(spinnerUiFont.onItemSelectedListener)
        spinnerUiRadius.setOnItemSelectedListener(spinnerUiFont.onItemSelectedListener)
        updateUiPreview()

        var selectedType = ProjectType.FREE
        fun selectChip(chip: View) {
            selectedType = chips.getValue(chip)
            chips.keys.forEach { it.isSelected = it === chip }
            sectionUiDesign.visibility = if (selectedType == ProjectType.UI) View.VISIBLE else View.GONE
            if (selectedType == ProjectType.UI) updateUiPreview()
        }
        chips.keys.forEach { chip -> chip.setOnClickListener { selectChip(chip) } }
        selectChip(chipFree)

        // صفّ "قوالب indsin جاهزة" (اختياري، مستقل تماماً عن شرائح نوع المشروع أعلاه):
        // خريطة معرّف نصّي -> شريحة، تُمرَّر لـ ProjectManager.createProject لتوليد
        // indsin/main.indsin جاهز بدل القالب الترحيبي الافتراضي. null = بلا قالب (الافتراضي).
        val indsinTemplateChips = mapOf(
            view.findViewById<TextView>(R.id.chipIndsinCalculator) to "calculator",
            view.findViewById<TextView>(R.id.chipIndsinBlog) to "blog",
            view.findViewById<TextView>(R.id.chipIndsinButtons) to "buttons",
            view.findViewById<TextView>(R.id.chipIndsinGallery) to "gallery",
            view.findViewById<TextView>(R.id.chipIndsinWebview) to "webview"
        )
        var selectedIndsinTemplate: String? = null
        fun selectIndsinTemplateChip(chip: TextView) {
            // الضغط على شريحة محدَّدة مسبقاً يلغي التحديد (اختياري بطبيعته، بخلاف نوع المشروع
            // الإلزامي أعلاه) — يعود القالب الافتراضي.
            selectedIndsinTemplate = if (chip.isSelected) null else indsinTemplateChips.getValue(chip)
            indsinTemplateChips.keys.forEach { it.isSelected = it === chip && selectedIndsinTemplate != null }
        }
        indsinTemplateChips.keys.forEach { chip -> chip.setOnClickListener { selectIndsinTemplateChip(chip) } }

        AlertDialog.Builder(this)
            .setTitle(R.string.new_project_title)
            .setView(view)
            .setPositiveButton(R.string.create) { _, _ ->
                val name = input.text.toString()
                val uiOptions = ProjectManager.UiDesignOptions(
                    topBar = switchUiTopBar.isChecked,
                    sidebar = switchUiSidebar.isChecked,
                    bottomNav = switchUiBottomNav.isChecked,
                    buttonStyle = currentButtonStyle(),
                    primaryColor = String.format("#%06X", 0xFFFFFF and currentUiColor()),
                    background = String.format("#%06X", 0xFFFFFF and backgroundColor),
                    text = String.format("#%06X", 0xFFFFFF and textColor),
                    fontFamily = currentFont(),
                    typography = currentTypography(),
                    cornerRadius = currentRadius()
                )
                val create = {
                ProjectCreationProgressDialog(this).run(
                    work = {
                        val project = ProjectManager.createProject(this, name, selectedType, uiOptions, indsinTemplate = selectedIndsinTemplate)
                        if (selectedType == ProjectType.ILLUST) {
                            com.dlof.rinlang.store.languages.CustomLanguageProjectScaffolder
                                .installBundledIllust(this, project.dir)
                        }
                        project
                    },
                    onDone = { project, errorMessage ->
                        if (project != null) {
                            refresh()
                            openProject(project)
                        } else {
                            Toast.makeText(this, errorMessage ?: getString(R.string.project_name_hint), Toast.LENGTH_SHORT).show()
                        }
                    }
                )
                }
                // لغة Illust لا تُشحن داخل الـ APK (لتقليل الحجم): تُنزَّل كحزمة أصول عند أول مشروع Illust.
                if (selectedType == ProjectType.ILLUST) {
                    com.dlof.rinlang.packs.PackDownloadDialog.ensure(
                        this,
                        com.dlof.rinlang.store.languages.CustomLanguageProjectScaffolder.ILLUST_PACK_ID,
                        getString(R.string.project_type_illust)
                    ) { create() }
                } else {
                    create()
                }
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    /**
     * حوار "اختيار لون" الكامل: عجلة ألوان (Hue+Saturation) تفاعلية + معاينة دائرية + حقل هكس
     * قابل للتعديل يدوياً. يُفتح من شارة "لون مخصص" في حوار "مشروع جديد" ([showCreateDialog]).
     * [onPicked] يُستدعى فقط عند الضغط على "رجوع" (وليس أثناء السحب)، باللون النهائي المختار.
     */
    private fun showColorPickerDialog(initialColor: Int, onPicked: (Int) -> Unit) {
        val view = LayoutInflater.from(this).inflate(R.layout.dialog_color_picker, null)
        val wheel: HueSaturationPickerView = view.findViewById(R.id.hueSaturationPicker)
        val preview: View = view.findViewById(R.id.imgColorPreview)
        val hexInput: EditText = view.findViewById(R.id.inputColorHex)

        var currentColor = initialColor

        fun updatePreview(color: Int, updateHexField: Boolean) {
            currentColor = color
            preview.background = GradientDrawable().apply {
                shape = GradientDrawable.OVAL
                setColor(color)
                setStroke(
                    (1.5f * resources.displayMetrics.density).toInt(),
                    ContextCompat.getColor(this@ProjectsActivity, R.color.rin_divider)
                )
            }
            if (updateHexField) {
                hexInput.setText(String.format("%06X", 0xFFFFFF and color))
            }
        }

        wheel.post { wheel.setColor(initialColor) }
        updatePreview(initialColor, updateHexField = true)
        wheel.onColorChanged = { color -> updatePreview(color, updateHexField = true) }

        // تعديل الهكس يدوياً: عند مغادرة الحقل (فقدان التركيز)، إن كانت القيمة صالحة (6 خانات
        // hex) نطبّقها على المعاينة وموضع المؤشر في العجلة، وإلا نعيد القيمة السابقة الصالحة.
        hexInput.setOnFocusChangeListener { _, hasFocus ->
            if (!hasFocus) {
                val text = hexInput.text.toString().removePrefix("#")
                val parsed = text.toIntOrNull(16)
                if (text.length == 6 && parsed != null) {
                    val color = (0xFF000000).toInt() or parsed
                    wheel.setColor(color)
                    updatePreview(color, updateHexField = false)
                } else {
                    updatePreview(currentColor, updateHexField = true)
                }
            }
        }

        AlertDialog.Builder(this)
            .setTitle(R.string.color_picker_title)
            .setView(view)
            .setPositiveButton(R.string.color_picker_back) { _, _ -> onPicked(currentColor) }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    // FIX (مشكلة البومات): كانت هذه الشاشة تحمل نسخة قديمة موازية من تدفّق الألبومات بالكامل
    // (showAlbumsDialog/showCreateAlbumDialog/showAlbumProjects — حوارات AlertDialog بسيطة)،
    // من قبل أن تُبنى شاشتا AlbumsActivity/AlbumDetailActivity المخصّصتين بتصميم الغلاف
    // المرئي. لم تعد الدوال الثلاث مستدعاة من أي مكان (btnProjectAlbums يفتح AlbumsActivity
    // مباشرة الآن) وبقيت معلّقة بلا استخدام — كود ميت يعرض منطق ألبومات مختلف/متضارب لو
    // استُدعي بالخطأ لاحقاً. أُزيلت هنا نهائياً.
    //
    // كما كان showMoveDialog نفسه ينتهي بطريق مسدود: إن لم يملك المستخدم أي ألبوم بعد، يعرض
    // Toast فقط ("أنشئ ألبوماً أولاً") ويُغلق — بلا أي طريق فعلي لإنشاء الألبوم من هنا، فيضطر
    // المستخدم للخروج، فتح شاشة الألبومات، إنشاء واحد، ثم العودة والمحاولة من جديد. أصبح
    // الآن "+ ألبوم جديد" خياراً دائم الظهور أول القائمة، فينشئ الألبوم وينقل المشروع إليه
    // في خطوة واحدة.
    private fun showMoveDialog(project: Project) {
        val albums = ProjectAlbumManager.listAlbums(this)
        val newAlbumLabel = getString(R.string.album_new)
        val names = (listOf("+ $newAlbumLabel") + albums).toTypedArray()
        AlertDialog.Builder(this)
            .setTitle(R.string.album_move_title)
            .setItems(names) { _, which ->
                if (which == 0) {
                    showCreateAlbumThenMove(project)
                } else {
                    try {
                        ProjectAlbumManager.moveProjectToAlbum(this, project, albums[which - 1])
                        refresh()
                    } catch (e: IllegalArgumentException) {
                        Toast.makeText(this, e.message, Toast.LENGTH_SHORT).show()
                    }
                }
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    private fun showCreateAlbumThenMove(project: Project) {
        val input = EditText(this).apply { hint = getString(R.string.album_name_hint) }
        AlertDialog.Builder(this)
            .setTitle(R.string.album_new)
            .setView(input)
            .setPositiveButton(R.string.create) { _, _ ->
                val name = input.text.toString()
                try {
                    ProjectAlbumManager.createAlbum(this, name)
                    ProjectAlbumManager.moveProjectToAlbum(this, project, name.trim())
                    refresh()
                    Toast.makeText(this, R.string.album_created, Toast.LENGTH_SHORT).show()
                } catch (e: IllegalArgumentException) {
                    Toast.makeText(this, e.message, Toast.LENGTH_SHORT).show()
                }
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    private fun typeName(type: ProjectType): String = getString(when (type) {
        ProjectType.CONTAINER -> R.string.project_type_container
        ProjectType.TABLE -> R.string.project_type_table
        ProjectType.UI -> R.string.project_type_ui
        ProjectType.FREE -> R.string.project_type_free
        ProjectType.ILLUST -> R.string.project_type_illust
        ProjectType.HTML -> R.string.project_type_html
        ProjectType.HTML_JS -> R.string.project_type_html_js
        ProjectType.LINUX_APP -> R.string.project_type_linux_app
        ProjectType.TERMINAL_APP -> R.string.project_type_terminal_app
    })

    /** تثبيت/إلغاء تثبيت مشروع: المثبّت يظهر أولاً بشارة دبوس على بطاقته. */
    private fun togglePin(project: Project) {
        ProjectPins.toggle(this, project.name)
        refresh()
    }

    /** «تصفية حسب النوع»: يعرض المشاريع من نوع واحد فقط، والعدّاد يصير «س من ص». */
    private fun showTypeFilterDialog() {
        val types = ProjectType.values().toList()
        val labels = (listOf(getString(R.string.proj_filter_all)) + types.map { typeName(it) }).toTypedArray()
        val checked = typeFilter?.let { types.indexOf(it) + 1 } ?: 0
        AlertDialog.Builder(this)
            .setTitle(R.string.proj_filter_type)
            .setSingleChoiceItems(labels, checked) { dialog, which ->
                typeFilter = if (which == 0) null else types[which - 1]
                dialog.dismiss()
                applyFilter()
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    /** نسخ مشروع كامل (خيط خلفي) ثم تحديث القائمة. */
    private fun duplicateProject(project: Project) {
        Thread {
            val result = runCatching { ProjectOps.duplicate(project) }
            runOnUiThread {
                if (isFinishing) return@runOnUiThread
                result.fold(
                    { copy ->
                        refresh()
                        Toast.makeText(this, getString(R.string.proj_duplicate_done, copy.name), Toast.LENGTH_LONG).show()
                    },
                    { e ->
                        Toast.makeText(this, getString(R.string.proj_duplicate_failed, e.message ?: "?"), Toast.LENGTH_LONG).show()
                    }
                )
            }
        }.start()
    }

    /** معلومات المشروع: النوع، عدد الملفات والمجلدات، الحجم الكلي، آخر تعديل، الإصدار والوصف إن وُجدا. */
    private fun showProjectInfo(project: Project) {
        Thread {
            val stats = ProjectOps.stats(project.dir)
            val meta = runCatching { ProjectManager.readProjectMeta(project) }.getOrNull()
            runOnUiThread {
                if (isFinishing) return@runOnUiThread
                val date = java.text.DateFormat.getDateTimeInstance(java.text.DateFormat.MEDIUM, java.text.DateFormat.SHORT)
                    .format(java.util.Date(stats.lastModified))
                val msg = buildString {
                    append(getString(R.string.proj_info_body, typeName(project.type), stats.files, stats.folders, ProjectOps.formatSize(stats.bytes), date))
                    if (meta != null) {
                        if (meta.version.isNotBlank()) append("\n").append(getString(R.string.proj_info_version, meta.version))
                        if (meta.description.isNotBlank()) append("\n\n").append(meta.description)
                    }
                }
                AlertDialog.Builder(this).setTitle(project.name).setMessage(msg)
                    .setPositiveButton(android.R.string.ok, null).show()
            }
        }.start()
    }

    private fun showRenameDialog(project: Project) {
        val input = EditText(this)
        input.setText(project.name)
        AlertDialog.Builder(this)
            .setTitle(R.string.rename_project_title)
            .setView(input)
            .setPositiveButton(R.string.rename) { _, _ ->
                try {
                    val renamed = ProjectManager.renameProject(project, input.text.toString())
                    ProjectPins.rename(this, project.name, renamed.name)
                    refresh()
                } catch (e: IllegalArgumentException) {
                    Toast.makeText(this, e.message, Toast.LENGTH_SHORT).show()
                }
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }

    private fun showDeleteConfirm(project: Project) {
        AlertDialog.Builder(this)
            .setTitle(R.string.delete_project_title)
            .setMessage(getString(R.string.delete_project_confirm, project.name))
            .setPositiveButton(R.string.delete) { _, _ ->
                ProjectManager.deleteProject(project)
                refresh()
            }
            .setNegativeButton(R.string.cancel, null)
            .show()
    }
}

private const val MENU_SYNC_PHONE = 9001
private const val MENU_FILTER_TYPE = 9101
private const val MENU_PIN = 9102
private const val MENU_DUPLICATE = 9103
private const val MENU_INFO = 9104

private class ProjectsAdapter(
    val onOpen: (Project) -> Unit,
    val onRename: (Project) -> Unit,
    val onDelete: (Project) -> Unit,
    val onMove: (Project) -> Unit,
    val onExport: (Project) -> Unit,
    val onDownload: (Project) -> Unit,
    val onSync: (Project) -> Unit,
    val onPin: (Project) -> Unit,
    val onDuplicate: (Project) -> Unit,
    val onInfo: (Project) -> Unit,
    val isPinned: (Project) -> Boolean,
    private val selection: SelectionModel,
    private val onSelectionChanged: () -> Unit
) : RecyclerView.Adapter<ProjectsAdapter.VH>() {

    private var items: List<Project> = emptyList()

    private companion object { const val PAYLOAD_SELECTION = "selection" }

    fun keyAt(position: Int): String? = items.getOrNull(position)?.dir?.absolutePath
    fun projectAt(position: Int): Project? = items.getOrNull(position)
    fun allKeys(): List<String> = items.map { it.dir.absolutePath }
    fun allProjects(): List<Project> = items

    fun refreshSelection() {
        if (items.isNotEmpty()) notifyItemRangeChanged(0, items.size, PAYLOAD_SELECTION)
    }

    private fun bindSelection(holder: VH, position: Int) {
        val key = keyAt(position) ?: return
        val selected = key in selection
        holder.cover.setBackgroundResource(if (selected) R.drawable.bg_proj_card_selected else R.drawable.bg_proj_card)
        holder.check.visibility = if (selected) View.VISIBLE else View.GONE
        val vis = if (selection.active) View.GONE else View.VISIBLE
        holder.btnMore.visibility = vis
        holder.btnOpen.visibility = vis
    }

    override fun onBindViewHolder(holder: VH, position: Int, payloads: MutableList<Any>) {
        if (payloads.contains(PAYLOAD_SELECTION)) bindSelection(holder, position)
        else super.onBindViewHolder(holder, position, payloads)
    }

    fun submit(newItems: List<Project>) {
        items = newItems
        notifyDataSetChanged()
    }

    class VH(view: View) : RecyclerView.ViewHolder(view) {
        val txtName: TextView = view.findViewById(R.id.txtProjectName)
        val txtType: TextView = view.findViewById(R.id.txtProjectType)
        val txtMeta: TextView = view.findViewById(R.id.txtProjectMeta)
        val frameTypeIcon: android.widget.FrameLayout = view.findViewById(R.id.frameProjectTypeIcon)
        val imgTypeIcon: android.widget.ImageView = view.findViewById(R.id.imgProjectTypeIcon)
        val btnMore: View = view.findViewById(R.id.btnProjectMore)
        val btnOpen: View = view.findViewById(R.id.btnOpenProject)
        val cover: View = view.findViewById(R.id.projectCover)
        val check: View = view.findViewById(R.id.imgProjectSelectCheck)
        val imgPin: android.widget.ImageView = view.findViewById(R.id.imgProjectPin)
        val accentLine: View = view.findViewById(R.id.viewProjectAccent)
    }

    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): VH {
        val view = LayoutInflater.from(parent.context).inflate(R.layout.item_project, parent, false)
        return VH(view)
    }

    override fun onBindViewHolder(holder: VH, position: Int) {
        val project = items[position]
        val context = holder.itemView.context
        val density = context.resources.displayMetrics.density

        // كانت البطاقة كلها تُلوَّن بتدرّج زاهٍ حسب نوع المشروع (يبدو مرحاً/طفولياً أقرب
        // لتطبيق ألبومات صور). الآن البطاقة مسطّحة محايدة (bg_project_card)، وهوية نوع
        // المشروع تنحصر في شارة أيقونة صغيرة ملوّنة بخفّة (لون النوع بشفافية منخفضة كخلفية
        // + نفس اللون كامل التشبّع للأيقونة والتسمية) — تصميم أهدأ وأقرب لأدوات برمجية جادة.
        val (iconRes, colorRes) = typeIconAndColor(project.type)
        val color = ContextCompat.getColor(context, colorRes)
        holder.frameTypeIcon.background = GradientDrawable().apply {
            shape = GradientDrawable.RECTANGLE
            cornerRadius = 12f * density
            setColor(withAlpha(color, 0.18f))
            setStroke((1 * density).toInt().coerceAtLeast(1), withAlpha(color, 0.35f))
        }
        val icon = ContextCompat.getDrawable(context, iconRes)?.mutate()
        icon?.setTint(color)
        holder.imgTypeIcon.setImageDrawable(icon)

        holder.accentLine.backgroundTintList = android.content.res.ColorStateList.valueOf(color)
        holder.txtName.text = project.name
        // شارة الدبوس للمشاريع المثبّتة.
        holder.imgPin.visibility = if (isPinned(project)) View.VISIBLE else View.GONE
        holder.imgPin.setColorFilter(ContextCompat.getColor(context, R.color.rin_proj_accent))
        holder.txtType.text = typeLabel(context, project.type).uppercase()
        holder.txtType.setTextColor(color)
        // البطاقة كانت تعرض عدد الملفات فقط — لا شيء يوحي متى آخر مرة عُدِّل فيها المشروع
        // رغم أن Project.lastModified متوفّر أصلاً. إضافة وقت نسبي ("قبل يومين"، محلَّى تلقائياً
        // حسب لغة الجهاز عبر DateUtils) تجعل البطاقة تعكس مشروعاً حياً قيد العمل، لا مجرّد مجلد.
        val fileCount = ProjectManager.listFiles(project).size
        val relativeTime = android.text.format.DateUtils.getRelativeTimeSpanString(
            project.lastModified, System.currentTimeMillis(), android.text.format.DateUtils.MINUTE_IN_MILLIS
        )
        holder.txtMeta.text = context.getString(R.string.project_meta_with_time_format, fileCount, relativeTime)

        holder.itemView.setOnClickListener {
            if (selection.active) { selection.toggle(project.dir.absolutePath); onSelectionChanged() } else onOpen(project)
        }
        // projectCover قابل للنقر بذاته (clickable) فيبتلع النقرة قبل itemView؛ نوجّهها لنفس المنطق.
        holder.cover.setOnClickListener {
            if (selection.active) { selection.toggle(project.dir.absolutePath); onSelectionChanged() } else onOpen(project)
        }
        holder.btnOpen.setOnClickListener { onOpen(project) }
        // ضغطة مستمرة على زر «فتح» = قائمة إجراءات المشروع (إعادة تسمية/نقل/تصدير/مزامنة/حذف).
        holder.btnOpen.setOnLongClickListener { showActionsMenu(it, project); true }
        holder.btnMore.setOnClickListener { anchor -> showActionsMenu(anchor, project) }
        bindSelection(holder, position)
    }

    override fun getItemCount(): Int = items.size

    /** قائمة "المزيد" المنبثقة على غلاف البطاقة: إعادة تسمية / نقل لألبوم / حذف. */
    private fun showActionsMenu(anchor: View, project: Project) {
        val popup = PopupMenu(anchor.context, anchor)
        popup.menuInflater.inflate(R.menu.menu_project_actions, popup.menu)
        popup.menu.add(0, MENU_SYNC_PHONE, 90, anchor.context.getString(R.string.proj_sync_phone))
        popup.menu.add(0, MENU_PIN, 1,
            anchor.context.getString(if (isPinned(project)) R.string.proj_unpin else R.string.proj_pin))
        popup.menu.add(0, MENU_DUPLICATE, 91, anchor.context.getString(R.string.proj_duplicate))
        popup.menu.add(0, MENU_INFO, 92, anchor.context.getString(R.string.proj_info))
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                MENU_PIN -> onPin(project)
                MENU_DUPLICATE -> onDuplicate(project)
                MENU_INFO -> onInfo(project)
                MENU_SYNC_PHONE -> onSync(project)
                R.id.actionRenameProject -> onRename(project)
                R.id.actionMoveProject -> onMove(project)
                R.id.actionExportProject -> onExport(project)
                R.id.actionDownloadProject -> onDownload(project)
                R.id.actionDeleteProject -> onDelete(project)
            }
            true
        }
        popup.show()
    }

    /** يُرجع نفس اللون بدرجة شفافية مخفَّضة (alpha 0..1) — تُستخدَم لخلفية شارة أيقونة النوع
     * كي تبقى شارة صغيرة خفيفة بدل تلوين كامل البطاقة. */
    private fun withAlpha(c: Int, alpha: Float): Int =
        Color.argb((alpha * 255).toInt(), Color.red(c), Color.green(c), Color.blue(c))

    /** نص شارة نوع المشروع المعروضة بجانب اسمه في القائمة. */
    private fun typeLabel(context: android.content.Context, type: ProjectType): String = when (type) {
        ProjectType.CONTAINER -> context.getString(R.string.project_type_container)
        ProjectType.TABLE -> context.getString(R.string.project_type_table)
        ProjectType.UI -> context.getString(R.string.project_type_ui)
        ProjectType.FREE -> context.getString(R.string.project_type_free)
        ProjectType.ILLUST -> context.getString(R.string.project_type_illust)
        ProjectType.HTML -> context.getString(R.string.project_type_html)
        ProjectType.HTML_JS -> context.getString(R.string.project_type_html_js)
        ProjectType.LINUX_APP -> context.getString(R.string.project_type_linux_app)
        ProjectType.TERMINAL_APP -> context.getString(R.string.project_type_terminal_app)
    }

    /** أيقونة + لون هوية شارة نوع المشروع، بنفس الأيقونات المستخدمة في حوار "مشروع جديد". */
    private fun typeIconAndColor(type: ProjectType): Pair<Int, Int> = when (type) {
        ProjectType.CONTAINER -> R.drawable.ic_type_container to R.color.project_type_container_color
        ProjectType.TABLE -> R.drawable.ic_type_table to R.color.project_type_table_color
        ProjectType.UI -> R.drawable.ic_type_ui to R.color.project_type_ui_color
        ProjectType.FREE -> R.drawable.ic_type_free to R.color.project_type_free_color
        ProjectType.ILLUST -> R.drawable.ic_illust_file to R.color.project_type_illust_color
        ProjectType.HTML -> R.drawable.ic_type_html to R.color.project_type_html_color
        ProjectType.HTML_JS -> R.drawable.ic_type_html to R.color.project_type_html_js_color
        ProjectType.LINUX_APP -> R.drawable.ic_type_linux to R.color.project_type_linux_app_color
        ProjectType.TERMINAL_APP -> R.drawable.ic_type_terminal_app to R.color.project_type_terminal_app_color
    }
}
