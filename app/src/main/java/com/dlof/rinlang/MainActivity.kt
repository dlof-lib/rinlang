package com.dlof.rinlang

import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.provider.OpenableColumns
import android.text.Editable
import android.text.TextWatcher
import android.view.ContextThemeWrapper
import android.view.KeyEvent
import android.view.View
import android.view.WindowManager
import android.widget.Button
import android.widget.HorizontalScrollView
import android.widget.EditText
import android.widget.ImageButton
import android.widget.LinearLayout
import android.widget.PopupMenu
// RinSpinner (مؤشر التحميل الدائري المخصَّص بهوية العلامة) في نفس الحزمة، لا حاجة لاستيراده صراحةً.
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.appcompat.widget.TooltipCompat
import androidx.core.content.ContextCompat
import androidx.core.view.GravityCompat
import androidx.core.view.isVisible
import androidx.drawerlayout.widget.DrawerLayout
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.R as MaterialR
import java.io.BufferedReader
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import kotlin.math.roundToInt

/**
 * IDE-style activity for the Rin language:
 *  - A code editor with line numbers, syntax highlighting, undo/redo,
 *    auto-indent and find/replace — implemented from scratch in pure Kotlin
 *    ([RinCodeEditorView], [RinCodeEditorController], [RinNativeEditor], [rin::Lexer]).
 *  - A "Run" button that hands source off to the native C++ engine through
 *    [RinEngine], scheduled and tracked by [RinJobScheduler] so runs never
 *    block the UI and every execution is kept as its own timestamped entry
 *    (mirroring how the Rin language itself organizes data into containers).
 *  - Open/Save buttons that read and write `.rin` files via SAF.
 */
class MainActivity : RinBaseActivity() {

    companion object {
        /** اسم مشروع (اختياري) جاء من شاشة الملفات/المشاريع؛ يحدّد basePath خاصاً بهذا المشروع. */
        const val EXTRA_PROJECT_NAME = "extra_project_name"
        /** اسم ملف .rin (اختياري) داخل ذلك المشروع، يُفتَح تلقائياً في المحرر. */
        const val EXTRA_FILE_NAME = "extra_file_name"
        /** رقم سطر (1-based، اختياري) يُنتقل إليه بعد فتح الملف — من نتائج البحث في شاشة الملفات. */
        const val EXTRA_GOTO_LINE = "extra_goto_line"
        private const val FIND_HISTORY_KEY = "__editor_find__"
        /** عمودا بداية/نهاية المطابقة (اختياري) على ذلك السطر لتحديدها في المحرر. */
        const val EXTRA_GOTO_COL = "extra_goto_col"
        const val EXTRA_GOTO_END_COL = "extra_goto_end_col"
        /** اسم مكتبة .og.rin (اختياري) داخل lib/ الخاصة بذلك المشروع، تُفتَح للتعديل في نفس المحرر. */
        const val EXTRA_LIBRARY_NAME = "extra_library_name"

        /** مهلة التوقف عن الكتابة قبل التشغيل التلقائي (إعداد "التشغيل التلقائي"). */
        private const val AUTO_RUN_DELAY_MS = 1_200L
        /** مهلة دفع التعديلات إلى المعاينة الحية بعد آخر ضغطة مفتاح. */
        private const val LIVE_PREVIEW_DELAY_MS = 200L
    }

    /** المشروع الحالي إن جاء التطبيق من شاشة الملفات، وإلا null (وضع الملف الحر عبر SAF كما كان سابقاً). */
    private var currentProject: Project? = null
    private var currentProjectFile: RinFile? = null
    /** غير null فقط عندما يكون المحرر مفتوحاً على مكتبة lib/ *.og.rin بدل ملف .rin عادي. */
    private var currentProjectLibrary: RinLibrary? = null

    private lateinit var editCode: RinCodeEditorView
    /** شريط رموز البرمجة/الأسهم أسفل المحرر (activity_main.xml)؛ يظهر فقط عند تركيز [editCode]. */
    private lateinit var editorKeyboardPanel: LinearLayout
    /** شريط تنسيق Markdown (يُبنى برمجياً داخل [editorKeyboardPanel] ويظهر فقط لملفات md). */
    private var markdownBar: View? = null
    /** شريط JSON (يُبنى برمجياً داخل [editorKeyboardPanel] ويظهر فقط لملفات json/jsonc). */
    private var jsonBar: View? = null
    /** مسافة تنسيق JSON المختارة (null = مستخرجة من المستند، وإلا 2/4 مسافات أو Tab). */
    private var jsonIndentChoice: String? = null
    private lateinit var txtLineNumbers: TextView
    private lateinit var txtEngineVersion: TextView
    private lateinit var txtFileName: TextView
    private lateinit var rvJobs: RecyclerView
    private lateinit var rinTerminal: RinTerminalView
    private lateinit var tabTerminal: TextView
    private lateinit var tabRuns: TextView
    private lateinit var btnCopyTerminal: Button
    private lateinit var progressRunning: RinSpinner
    private lateinit var findBar: LinearLayout
    private lateinit var txtFind: EditText
    private lateinit var txtReplace: EditText
    private lateinit var txtFindCount: TextView
    private lateinit var scrollEditor: ScrollView
    private lateinit var txtCursorPosition: TextView
    private lateinit var txtDocumentInfo: TextView

    private lateinit var editorController: RinCodeEditorController
    private lateinit var jobAdapter: RinJobAdapter

    // --- درج "مستكشف المشروع" المدمج في المحرر (view_project_explorer.xml داخل DrawerLayout
    // في activity_main.xml): شجرة ملفات/مجلدات + شجرة بنية الحاويات، بدل شاشة FilesActivity
    // منفصلة أو حوار AlertDialog منفصل لكل منهما. انظر setupExplorerDrawer(). ---
    private lateinit var drawerLayout: DrawerLayout
    private lateinit var btnExplorer: ImageButton
    private lateinit var txtExplorerProjectName: TextView
    private lateinit var btnExplorerClose: ImageButton
    private lateinit var btnExplorerTabFiles: TextView
    private lateinit var btnExplorerTabOutline: TextView
    private lateinit var rvExplorerFiles: RecyclerView
    private lateinit var rvExplorerOutline: RecyclerView
    private lateinit var txtExplorerEmpty: TextView
    private lateinit var btnExplorerOpenProjects: TextView
    private lateinit var explorerFilesAdapter: ProjectExplorerAdapter
    /** تحديد متعدد + إيماءات صفوف الدرج (ضغطة مستمرة/سحب ↑↓/سحب أفقي) — انظر FileSelection.kt. */
    private val explorerSelection = SelectionModel()
    private lateinit var explorerSelectionController: ExplorerSelectionController
    /** مسارات المجلدات (relPath) الموسَّعة حالياً في شجرة المستكشف؛ تُصفَّر بإعادة إنشاء الشاشة. */
    private val expandedExplorerFolders = mutableSetOf<String>()
    /** true = تبويب "الملفات" ظاهر حالياً في الدرج، false = تبويب "البنية" (الحاويات). */
    private var explorerShowingFiles = true

    /** URI of the file currently open, if any. Null means "unsaved / new file". */
    private var currentUri: Uri? = null

    // --- حالة التعديل والمهام المؤجَّلة (حفظ تلقائي / تشغيل تلقائي / معاينة حية) ---
    private val uiHandler = Handler(Looper.getMainLooper())
    private var livePreviewTask: Runnable? = null
    /** لوحة المعاينة الحية المدمجة بجانب المحرر (تُنشأ في onCreate قبل STARTED لأنها تسجّل ActivityResult launchers). */
    private lateinit var livePanel: IndsinLivePanel
    private var autoSaveTask: Runnable? = null
    private var autoRunTask: Runnable? = null
    private var lastAutoRunSource: String? = null

    /** نص المحرر لحظة آخر تحميل أو حفظ؛ أي اختلاف عنه = تعديلات غير محفوظة. */
    private var savedSnapshot: String = ""

    /** true أثناء تغيير النص برمجيًا (فتح ملف، ملف جديد، تنسيق عند الحفظ) كي لا يُعامَل كتعديل من المستخدم. */
    private var programmaticChange = false

    private lateinit var backCallback: OnBackPressedCallback

    // --- Storage Access Framework launchers ---

    private val openDocumentLauncher =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
            if (uri != null) openFile(uri)
        }

    private val terminalBackgroundLauncher =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
            if (uri != null) rinTerminal.setBackgroundFromUri(uri)
        }

    private val createDocumentLauncher =
        registerForActivityResult(ActivityResultContracts.CreateDocument("text/plain")) { uri ->
            if (uri != null) writeToUri(uri)
        }

    /** تستقبل سطر @import الذي اختاره المستخدم من شاشة "المكتبات" وتُدرجه عند مكان المؤشر في الكود. */
    private val librariesLauncher =
        registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
            val importStatement = result.data?.getStringExtra(LibrariesActivity.EXTRA_IMPORT_STATEMENT)
            if (result.resultCode == RESULT_OK && importStatement != null) {
                editorController.insertAtCursor("$importStatement\n")
                Toast.makeText(this, getString(R.string.library_import_inserted_toast), Toast.LENGTH_SHORT).show()
            }
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)
        // RIN logo is redrawn progressively and acts as the editor loading bar.
        RinLogoLoadingOverlay.show(this, 1050L)
        BottomNavHelper.setup(this, BottomNavTab.EDITOR)
        RinEngine.init(applicationContext) // يفعّل save/installation/file الحقيقية على تخزين التطبيق الخاص

        // إن جاء التطبيق من شاشة الملفات/المشاريع، اربط RinEngine بمجلد ذلك المشروع تحديداً
        // (basePath مستقل لكل مشروع)، حتى لا تتشارك مشاريع مختلفة نفس rin_installed/.
        val projectName = intent.getStringExtra(EXTRA_PROJECT_NAME)
        if (projectName != null) {
            val project = ProjectManager.listProjects(this).find { it.name == projectName }
            if (project != null) {
                currentProject = project
                RinEngine.init(applicationContext, project.dir.absolutePath)
            }
        }

        editCode = findViewById(R.id.editCode)
        txtLineNumbers = findViewById(R.id.txtLineNumbers)
        txtEngineVersion = findViewById(R.id.txtEngineVersion)
        txtFileName = findViewById(R.id.txtFileName)
        rvJobs = findViewById(R.id.rvJobs)
        rinTerminal = findViewById(R.id.rinTerminal)
        tabTerminal = findViewById(R.id.tabTerminal)
        tabRuns = findViewById(R.id.tabRuns)
        btnCopyTerminal = findViewById(R.id.btnCopyTerminal)
        progressRunning = findViewById(R.id.progressRunning)
        findBar = findViewById(R.id.findBar)
        txtFind = findViewById(R.id.txtFind)
        txtReplace = findViewById(R.id.txtReplace)
        txtFindCount = findViewById(R.id.txtFindCount)
        scrollEditor = findViewById(R.id.scrollEditor)
        txtCursorPosition = findViewById(R.id.txtCursorPosition)
        txtDocumentInfo = findViewById(R.id.txtDocumentInfo)

        drawerLayout = findViewById(R.id.drawerLayout)
        btnExplorer = findViewById(R.id.btnExplorer)
        txtExplorerProjectName = findViewById(R.id.txtExplorerProjectName)
        btnExplorerClose = findViewById(R.id.btnExplorerClose)
        btnExplorerTabFiles = findViewById(R.id.btnExplorerTabFiles)
        btnExplorerTabOutline = findViewById(R.id.btnExplorerTabOutline)
        rvExplorerFiles = findViewById(R.id.rvExplorerFiles)
        rvExplorerOutline = findViewById(R.id.rvExplorerOutline)
        txtExplorerEmpty = findViewById(R.id.txtExplorerEmpty)
        btnExplorerOpenProjects = findViewById(R.id.btnExplorerOpenProjects)

        applyStoredEditorSettings()
        RinLogoLoadingOverlay.setProgress(0.34f)

        // أزرار الوصول السريع (أيقونة فقط، صغيرة جداً) في الصف الأول من الشريط العلوي
        val btnRun: ImageButton = findViewById(R.id.btnRun)
        val btnProjects: ImageButton = findViewById(R.id.btnProjects)

        // شريط البحث والاستبدال (يُفتح من قائمة Edit)
        val btnFindPrev: Button = findViewById(R.id.btnFindPrev)
        val btnFindNext: Button = findViewById(R.id.btnFindNext)
        val btnFindCase: ImageButton = findViewById(R.id.btnFindCase)
        val btnReplaceOne: Button = findViewById(R.id.btnReplaceOne)
        val btnReplaceAll: Button = findViewById(R.id.btnReplaceAll)
        val btnFindClose: ImageButton = findViewById(R.id.btnFindClose)
        val btnClearConsole: Button = findViewById(R.id.btnClearConsole)

        // شريط القوائم المصغّر بأسلوب الكمبيوتر: File / Edit / View / Run
        val btnMenuFile: Button = findViewById(R.id.btnMenuFile)
        val btnMenuEdit: Button = findViewById(R.id.btnMenuEdit)
        val btnMenuView: Button = findViewById(R.id.btnMenuView)
        val btnMenuRun: Button = findViewById(R.id.btnMenuRun)
        val btnMenuLibraries: Button = findViewById(R.id.btnMenuLibraries)

        var initialLanguageExtension = "rin"
        if (savedInstanceState == null) {
            val project = currentProject
            val libraryName = intent.getStringExtra(EXTRA_LIBRARY_NAME)
            val fileName = intent.getStringExtra(EXTRA_FILE_NAME)
            val libraryToOpen = if (project != null && libraryName != null) {
                ProjectManager.listLibraries(project).find { it.name == libraryName }
            } else null
            val fileToOpen = if (libraryToOpen == null && project != null && fileName != null) {
                ProjectManager.findFileByRelPath(project, fileName)
            } else null
            when {
                libraryToOpen != null -> {
                    currentProjectLibrary = libraryToOpen
                    editCode.setText(ProjectManager.readLibrary(libraryToOpen))
                    txtFileName.text = getString(R.string.library_file_name_format, libraryToOpen.name)
                    initialLanguageExtension = "rin"
                }
                fileToOpen != null -> {
                    currentProjectFile = fileToOpen
                    editCode.setText(ProjectManager.readFile(fileToOpen))
                    txtFileName.text = fileToOpen.name
                    initialLanguageExtension = extensionOf(fileToOpen.name)
                }
                else -> editCode.setText(getString(R.string.sample_program))
            }
        }
        markClean()

        // أرقام الأسطر + تراجع/إعادة + مسافة بادئة تلقائية + أقواس مغلقة تلقائياً + تظليل الأقواس/السطر الحالي
        // + تلوين نحوي حقيقي (Kotlin خالص عبر RinSyntax، بلا أي C++/JNI) يتبدّل تلقائيًا حسب امتداد الملف.
        editorController = RinCodeEditorController(this, editCode, txtLineNumbers, scrollEditor)
        editorController.setLanguage(initialLanguageExtension)
        val gotoLine = intent.getIntExtra(EXTRA_GOTO_LINE, 0)
        if (savedInstanceState == null && gotoLine > 0 && currentProjectFile != null) {
            // بعد اكتمال القياس/الرسم الأول حتى يُحسب إحداثي السطر فعلاً.
            val gotoCol = intent.getIntExtra(EXTRA_GOTO_COL, -1)
            val gotoEnd = intent.getIntExtra(EXTRA_GOTO_END_COL, -1)
            editCode.postDelayed({ editorController.goToMatch(gotoLine, gotoCol, gotoEnd) }, 150)
        }
        editorController.addCursorStateChangeListener { updateStatusBar() }
        updateStatusBar()
        // حركة القرص (pinch-to-zoom) داخل المحرر تُغيّر حجم خطه مباشرة؛ نُزامن هنا عمود أرقام
        // الأسطر (لا يملكه RinCodeEditorView) ونحفظ القيمة الجديدة، تمامًا مثل أزرار +/- الحالية.
        editCode.onFontSizeChangeListener = { newSp ->
            txtLineNumbers.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, newSp)
            AppSettings.setEditorFontSizeSp(this, newSp)
        }
        RinLogoLoadingOverlay.setProgress(0.78f)

        // المعاينة الحية المدمجة: تبقى حيّة عبر تدوير الشاشة (الحالة في IndsinPreviewManager.panelVisible).
        livePanel = IndsinLivePanel(this, findViewById(R.id.livePreviewPanel))
        livePanel.onExpandRequested = { openLivePreviewFullscreen() }
        livePanel.onGoToLine = { line -> editorController.goToLine(line) }
        livePanel.onOpenInBrowser = { openLiveInBrowser() }
        livePanel.onSizeChanged = { applyInterfaceSettings() }
        livePanel.onResumeLive = {
            // بعد التجميد: ادفع أحدث نص دفعة واحدة (الجلسة تُحدَّث بنفس مسار الكتابة الحية فتبقى حالة Warp).
            val src = editCode.text.toString()
            if (IndsinViewTracer.containsView(src)) IndsinPreviewManager.pushLiveEdit(src)
        }
        livePanel.resume()

        // كل تعديل في المحرر يمرّ من هنا مرة واحدة: دفع للمعاينة الحية، ثم الحفظ التلقائي، ثم التشغيل التلقائي
        // (انظر onEditorTextChanged) — بدل مراقب مستقل لكل ميزة.
        editCode.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) {}
            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {}
            override fun afterTextChanged(s: Editable?) = onEditorTextChanged()
        })

        // قائمة التشغيل المجدولة (job queue): كل عملية Run بطاقة مستقلة
        jobAdapter = RinJobAdapter(this)
        jobAdapter.onCancelRequested = { number -> RinJobScheduler.cancel(number) }
        jobAdapter.onPinToggleRequested = { number -> RinJobScheduler.togglePin(number) }
        jobAdapter.onOpenOutputRequested = { number -> startActivity(OutputActivity.intent(this, number)) }
        rvJobs.layoutManager = LinearLayoutManager(this)
        rvJobs.adapter = jobAdapter
        // Wired through RinExecutionManager (Queue -> Structured Events -> Run Session) rather
        // than reading RinJobScheduler directly, so the adapter's per-run stats footer
        // (RinExecutionManager.toSession(job).stats) reflects the same real data pipeline the
        // rest of the run-history UI uses, instead of two code paths reading the scheduler.
        RinExecutionManager.attach { sessions ->
            val jobs = sessions.map { it.job }
            jobAdapter.submit(jobs)
            if (jobs.isNotEmpty()) rvJobs.scrollToPosition(jobs.size - 1)
            val anyRunning = jobs.any { it.status == JobStatus.RUNNING }
            progressRunning.visibility = if (anyRunning) android.view.View.VISIBLE else android.view.View.GONE
            if (anyRunning) progressRunning.start() else progressRunning.stop()
        }

        // نافذة إدخال المستخدم لدوال Rin (input/inputNumber/confirm/choose) — انظر RinInputBridge.
        setupTerminal()
        RinInputBridge.setPresenter(rinInputPresenter)

        // شاشة Output المستقلة: زر الفتح + جسر «اذهب إلى سطر الخطأ» + تسليم/استرجاع أسئلة input().
        findViewById<View>(R.id.btnOpenOutput).setOnClickListener {
            startActivity(OutputActivity.intent(this))
        }
        RinOutputNav.goToLine = { line -> editorController.goToLine(line) }
        RinOutputNav.releaseInput = { RinInputBridge.clearPresenter(rinInputPresenter) }
        RinOutputNav.restoreInput = { RinInputBridge.setPresenter(rinInputPresenter) }

        RinLogoLoadingOverlay.setProgress(0.94f)
        window.decorView.post { RinLogoLoadingOverlay.finish() }

        txtEngineVersion.text = try {
            RinEngine.engineVersion()
        } catch (t: Throwable) {
            "engine unavailable"
        }

        // ----- أزرار الوصول السريع (الصف الأول) -----
        btnRun.setOnClickListener { runProgram() }
        btnProjects.setOnClickListener {
            startActivity(android.content.Intent(this, ProjectsActivity::class.java))
        }

        btnClearConsole.setOnClickListener {
            if (RinTerminal.terminalTabSelected) RinTerminal.clear() else RinJobScheduler.clear()
        }

        // ----- شريط البحث والاستبدال -----
        btnFindClose.setOnClickListener {
            findBar.visibility = android.view.View.GONE
            editorController.clearMatchHighlights()
        }
        btnFindPrev.setOnClickListener {
            val found = editorController.findPrevious(txtFind.text.toString())
            if (!found) {
                Toast.makeText(this, getString(R.string.find_not_found_toast, txtFind.text.toString()), Toast.LENGTH_SHORT).show()
            }
            updateFindCount()
        }
        btnFindNext.setOnClickListener {
            val found = editorController.findNext(txtFind.text.toString())
            if (!found) {
                Toast.makeText(this, getString(R.string.find_not_found_toast, txtFind.text.toString()), Toast.LENGTH_SHORT).show()
            }
            updateFindCount()
        }
        btnFindCase.setOnClickListener {
            editorController.caseSensitiveSearch = !editorController.caseSensitiveSearch
            val msg = if (editorController.caseSensitiveSearch) R.string.find_case_sensitive_on_toast else R.string.find_case_sensitive_off_toast
            Toast.makeText(this, getString(msg), Toast.LENGTH_SHORT).show()
            refreshFindModeIndicator(btnFindCase)
            editorController.highlightMatches(txtFind.text.toString())
            updateFindCount()
        }
        // اضغط مطولاً على زر "حساسية الأحرف" لتبديل وضع البحث بتعبير نمطي (regex) — بلا حاجة لزر
        // إضافي في شريط ضيّق أصلاً على شاشة الهاتف؛ الوضعان مستقلّان (يمكن الجمع بينهما).
        btnFindCase.setOnLongClickListener {
            editorController.regexSearch = !editorController.regexSearch
            val msg = if (editorController.regexSearch) R.string.find_regex_on_toast else R.string.find_regex_off_toast
            Toast.makeText(this, getString(msg), Toast.LENGTH_SHORT).show()
            refreshFindModeIndicator(btnFindCase)
            editorController.highlightMatches(txtFind.text.toString())
            updateFindCount()
            true
        }
        btnReplaceOne.setOnClickListener {
            editorController.replaceOne(txtFind.text.toString(), txtReplace.text.toString())
            updateFindCount()
        }
        btnReplaceAll.setOnClickListener {
            val count = editorController.replaceAll(txtFind.text.toString(), txtReplace.text.toString())
            Toast.makeText(this, getString(R.string.replaced_count_toast, count), Toast.LENGTH_SHORT).show()
            editorController.highlightMatches(txtFind.text.toString())
            updateFindCount()
        }
        txtFind.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) {}
            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {}
            override fun afterTextChanged(s: Editable?) {
                editorController.highlightMatches(s?.toString().orEmpty())
                updateFindCount()
            }
        })

        setupFindExtras(btnFindNext, btnFindCase)

        // ----- شريط القوائم المصغّر: File / Edit / View / Run -----
        // كل زر صغير جداً يفتح PopupMenu بأسلوب قوائم الكمبيوتر (File/Edit/View/Run)،
        // فيتوفّر عدد أكبر من الخيارات دون تكديس عشرات الأزرار على شاشة الموبايل.
        btnMenuFile.setOnClickListener { showFileMenu(it) }
        btnMenuEdit.setOnClickListener { showEditMenu(it) }
        btnMenuView.setOnClickListener { showViewMenu(it) }
        btnMenuRun.setOnClickListener { showRunMenu(it) }
        btnMenuLibraries.setOnClickListener { openLibrariesScreen() }

        setupEditorKeyboardPanel()
        setupExplorerDrawer()

        // زر الرجوع: يسأل قبل المغادرة فقط عند تفعيل "تأكيد قبل الخروج" ووجود تعديلات غير محفوظة.
        backCallback = object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() = onBackRequested()
        }
        onBackPressedDispatcher.addCallback(this, backCallback)
    }

    // ---- لوحة مفاتيح المحرر: شريط رموز برمجة شائعة + أسهم تنقل ------------------------------

    /**
     * يربط كل زر في [R.id.editorKeyboardPanel] (activity_main.xml) إمّا بإدراج نصّه عند مؤشر
     * [editCode] مباشرة ([insertEditorSymbol]، بلا إغلاق أقواس تلقائي — تمامًا كالكتابة اليدوية)
     * أو بمحاكاة ضغطة مفتاح فعلي ([sendEditorKey]) لمفاتيح التنقل/Tab/Backspace التي يتعامل معها
     * [RinCodeEditorView.onKeyDown] أصلاً (نفس مسار لوحة مفاتيح خارجية بلوتوث). اللوحة نفسها
     * تظهر/تختفي تبعًا لتركيز [editCode] فقط: أزرارها كلها focusable="false" حتى لا تسرق التركيز
     * منه عند اللمس (وإلا اختفت اللوحة قبل تنفيذ الضغطة).
     */
    private fun setupEditorKeyboardPanel() {
        editorKeyboardPanel = findViewById(R.id.editorKeyboardPanel)

        val symbolButtons = listOf(
            R.id.btnKeyBraceOpen to "{", R.id.btnKeyBraceClose to "}",
            R.id.btnKeyParenOpen to "(", R.id.btnKeyParenClose to ")",
            R.id.btnKeyBracketOpen to "[", R.id.btnKeyBracketClose to "]",
            R.id.btnKeySemicolon to ";", R.id.btnKeyColon to ":",
            R.id.btnKeyDquote to "\"", R.id.btnKeySquote to "'",
            R.id.btnKeyLt to "<", R.id.btnKeyGt to ">",
            R.id.btnKeyEq to "=", R.id.btnKeyPlus to "+", R.id.btnKeyMinus to "-",
            R.id.btnKeyStar to "*", R.id.btnKeySlash to "/", R.id.btnKeyPercent to "%",
            R.id.btnKeyBang to "!", R.id.btnKeyAmp to "&", R.id.btnKeyPipe to "|",
            R.id.btnKeyBackslash to "\\", R.id.btnKeyBacktick to "`", R.id.btnKeyTilde to "~",
            R.id.btnKeyHash to "#", R.id.btnKeyAt to "@", R.id.btnKeyDollar to "$",
            R.id.btnKeyCaret to "^", R.id.btnKeyUnderscore to "_",
            R.id.btnKeyDot to ".", R.id.btnKeyComma to ","
        )
        symbolButtons.forEach { (id, symbol) ->
            findViewById<Button>(id).setOnClickListener { insertEditorSymbol(symbol) }
        }

        val navButtons = listOf(
            R.id.btnKeyTab to KeyEvent.KEYCODE_TAB,
            R.id.btnKeyHome to KeyEvent.KEYCODE_MOVE_HOME,
            R.id.btnKeyLeft to KeyEvent.KEYCODE_DPAD_LEFT,
            R.id.btnKeyUp to KeyEvent.KEYCODE_DPAD_UP,
            R.id.btnKeyDown to KeyEvent.KEYCODE_DPAD_DOWN,
            R.id.btnKeyRight to KeyEvent.KEYCODE_DPAD_RIGHT,
            R.id.btnKeyEnd to KeyEvent.KEYCODE_MOVE_END,
            R.id.btnKeyBackspace to KeyEvent.KEYCODE_DEL
        )
        navButtons.forEach { (id, keyCode) ->
            findViewById<Button>(id).setOnClickListener { sendEditorKey(keyCode) }
        }

        // تراجع/إعادة (Undo/Redo): عبر دالتي editCode.undo()/redo() الحقيقيتين مباشرة (نفس ما
        // يستدعيه btnMenuEdit)، لا محاكاة KeyEvent — أبسط وأدق لأنهما ليستا KeyEvent أصلاً.
        findViewById<Button>(R.id.btnKeyUndo).setOnClickListener {
            if (!editCode.hasFocus()) editCode.requestFocus()
            editCode.undo()
        }
        findViewById<Button>(R.id.btnKeyRedo).setOnClickListener {
            if (!editCode.hasFocus()) editCode.requestFocus()
            editCode.redo()
        }

        // صف ثانٍ خاص بلغة Rin نفسها: حبّة لكل كلمة محجوزة حقيقية في rin_lexer.cpp (نفس مصدر
        // توثيق hover في RinKeywordDocs)، بدل الاكتفاء برموز ترقيم عامة كأي محرر نصوص. تُنشأ
        // برمجيًا لا في XML حتى تبقى قائمة الأزرار متزامنة دومًا مع RinKeywordDocs.allKeywords
        // بلا تكرار يدوي قد يفوته تحديث مستقبلي للغة.
        val keywordsRow: LinearLayout = findViewById(R.id.editorKeyboardKeywordsRow)
        val chipHeightPx = (30 * resources.displayMetrics.density).roundToInt()
        val chipMarginEndPx = (5 * resources.displayMetrics.density).roundToInt()
        RinKeywordDocs.allKeywords.forEach { keyword ->
            val chip = Button(this, null, 0, R.style.RinEditorKeywordChip)
            chip.text = keyword
            chip.layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, chipHeightPx
            ).apply { marginEnd = chipMarginEndPx }
            // مسافة زائدة بعد الكلمة (وليس قبلها) تسهّل متابعة الكتابة مباشرة بعد إدراجها.
            chip.setOnClickListener { insertEditorSymbol("$keyword ") }
            keywordsRow.addView(chip)
        }

        setupMarkdownBar()
        setupJsonBar()
        setupKeyboardAwareChrome()

        // اللوحة تظهر فقط أثناء تركيز المحرر (أي أثناء ظهور لوحة مفاتيح النظام أو التركيز
        // البرمجي)، بدل شغل مساحة دائمة على شاشة هاتف صغيرة. بفضل windowSoftInputMode=
        // "adjustResize" لهذا الـActivity وكونها آخر عنصر في العمود الرأسي الجذر، تطفو تلقائياً
        // مباشرة فوق لوحة مفاتيح النظام دون أي حساب WindowInsets يدوي.
        editCode.setOnFocusChangeListener { _, hasFocus ->
            editorKeyboardPanel.visibility = if (hasFocus) View.VISIBLE else View.GONE
        }
        if (editCode.hasFocus()) editorKeyboardPanel.visibility = View.VISIBLE
    }

    private fun insertEditorSymbol(symbol: String) {
        if (!editCode.hasFocus()) editCode.requestFocus()
        editCode.insertAtCursor(symbol)
    }

    // ---- شريط JSON: تحقق/تنسيق/ترتيب/إصلاح/مسارات، يظهر فقط عند تحرير ملف json/jsonc ------------------

    /**
     * يبني صفاً أفقياً داخل [editorKeyboardPanel] (مثل شريط Markdown): تحقق، تنسيق، تصغير، ترتيب المفاتيح،
     * إصلاح تلقائي، مخطط هيكلي، نسخ مسار JSON تحت المؤشر، انتقال إلى مسار، تبديل سلسلة JSON (escape/unescape)،
     * إدراج مفتاح/كائن/مصفوفة بفاصلة تلقائية، وقائمة «المزيد». كل العمليات من [JsonEdit] وتُطبَّق باستبدال
     * واحد قابل للتراجع. يتبع [RinCodeEditorController.onLanguageChanged] فيظهر مع امتداد الملف المفتوح.
     */
    private fun setupJsonBar() {
        val scroll = HorizontalScrollView(this).apply {
            layoutDirection = View.LAYOUT_DIRECTION_LTR
            isHorizontalScrollBarEnabled = false
            overScrollMode = View.OVER_SCROLL_NEVER
            setBackgroundColor(ContextCompat.getColor(this@MainActivity, R.color.rin_console_header))
            visibility = View.GONE
        }
        val row = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = android.view.Gravity.CENTER_VERTICAL
            val h = (6 * resources.displayMetrics.density).roundToInt()
            val v = (4 * resources.displayMetrics.density).roundToInt()
            setPadding(h, v, h, v)
        }
        scroll.addView(row)

        val heightPx = (34 * resources.displayMetrics.density).roundToInt()
        val endPx = (3 * resources.displayMetrics.density).roundToInt()
        val iconPx = (36 * resources.displayMetrics.density).roundToInt()
        val padPx = (7 * resources.displayMetrics.density).roundToInt()
        fun key(iconRes: Int, descRes: Int, accent: Boolean = false, action: (View) -> Unit) {
            val b = ImageButton(this)
            b.setImageResource(iconRes)
            b.contentDescription = getString(descRes)
            b.setBackgroundResource(R.drawable.bg_toolbar_btn_ghost)
            b.scaleType = android.widget.ImageView.ScaleType.FIT_CENTER
            b.setPadding(padPx, padPx, padPx, padPx)
            b.isFocusable = false
            b.imageTintList = android.content.res.ColorStateList.valueOf(
                ContextCompat.getColor(this, if (accent) R.color.rin_accent else R.color.rin_on_toolbar))
            b.layoutParams = LinearLayout.LayoutParams(iconPx, heightPx).apply { marginEnd = endPx }
            b.setOnClickListener { if (!editCode.hasFocus()) editCode.requestFocus(); action(b) }
            TooltipCompat.setTooltipText(b, b.contentDescription)
            row.addView(b)
        }
        fun divider() {
            val d = View(this)
            d.setBackgroundColor(ContextCompat.getColor(this, R.color.rin_divider))
            d.layoutParams = LinearLayout.LayoutParams((1 * resources.displayMetrics.density).roundToInt().coerceAtLeast(1), (20 * resources.displayMetrics.density).roundToInt())
                .apply { marginStart = endPx * 2; marginEnd = endPx * 3 }
            row.addView(d)
        }

        key(R.drawable.json_ic_validate, R.string.json_validate, accent = true) { jsonValidate() }
        key(R.drawable.json_ic_format, R.string.json_format) { jsonRun(R.string.json_formatted) { d, s, e, c ->
            JsonEdit.pretty(d, s, e, indent = jsonIndentChoice, comments = c) } }
        key(R.drawable.json_ic_minify, R.string.json_minify) { jsonRun(R.string.json_minified) { d, s, e, c ->
            JsonEdit.minify(d, s, e, comments = c) } }
        key(R.drawable.json_ic_sort, R.string.json_sort) { jsonRun(R.string.json_sorted) { d, s, e, c ->
            JsonEdit.sortKeys(d, s, e, JsonEdit.SortMode(), comments = c, fallback = jsonIndentChoice ?: "  ") } }
        key(R.drawable.json_ic_repair, R.string.json_repair) { jsonRun(R.string.json_repaired) { d, _, _, _ ->
            JsonEdit.repair(d, fallback = jsonIndentChoice ?: "  ") } }
        divider()
        key(R.drawable.json_ic_outline, R.string.json_outline) { jsonShowOutline() }
        key(R.drawable.json_ic_path, R.string.json_copy_path) { jsonCopyPath() }
        key(R.drawable.json_ic_goto, R.string.json_goto_path) { jsonGotoPath() }
        divider()
        key(R.drawable.json_ic_quote, R.string.json_string_toggle) {
            if (!editorController.textEdit { d, s, e -> JsonEdit.toggleStringLiteral(d, s, e) })
                Toast.makeText(this, getString(R.string.json_select_text), Toast.LENGTH_SHORT).show()
        }
        key(R.drawable.json_ic_pair, R.string.json_insert_pair) {
            editorController.textEdit { d, s, e -> JsonEdit.insertPair(d, s, e, getString(R.string.json_key_placeholder)) }
        }
        key(R.drawable.json_ic_object, R.string.json_insert_object) {
            editorController.textEdit { d, s, e -> JsonEdit.insertContainer(d, s, e, true) }
        }
        key(R.drawable.json_ic_array, R.string.json_insert_array) {
            editorController.textEdit { d, s, e -> JsonEdit.insertContainer(d, s, e, false) }
        }
        divider()
        key(R.drawable.json_ic_more, R.string.json_more) { anchor -> showJsonMoreMenu(anchor) }

        editorKeyboardPanel.addView(scroll, 1)
        jsonBar = scroll
        updateJsonBarVisibility()
    }

    private fun updateJsonBarVisibility() {
        jsonBar?.visibility = if (editorController.isJson) View.VISIBLE else View.GONE
    }

    /** نص خطأ مقروء: السبب + السطر والعمود. */
    private fun jsonErrorMessage(e: JsonEdit.JsonError): String {
        val reason = when (e.kind) {
            JsonEdit.ErrKind.EMPTY -> getString(R.string.json_err_empty)
            JsonEdit.ErrKind.UNEXPECTED_CHAR -> getString(R.string.json_err_unexpected_char, e.ch?.toString() ?: "")
            JsonEdit.ErrKind.UNEXPECTED_END -> getString(R.string.json_err_unexpected_end)
            JsonEdit.ErrKind.EXPECTED_KEY -> getString(R.string.json_err_expected_key)
            JsonEdit.ErrKind.EXPECTED_COLON -> getString(R.string.json_err_expected_colon)
            JsonEdit.ErrKind.EXPECTED_COMMA_OR_END -> getString(R.string.json_err_expected_comma)
            JsonEdit.ErrKind.TRAILING_COMMA -> getString(R.string.json_err_trailing_comma)
            JsonEdit.ErrKind.COMMENT -> getString(R.string.json_err_comment)
            JsonEdit.ErrKind.SINGLE_QUOTE -> getString(R.string.json_err_single_quote)
            JsonEdit.ErrKind.EXTRA_DATA -> getString(R.string.json_err_extra_data)
            JsonEdit.ErrKind.CONTROL_CHAR -> getString(R.string.json_err_control_char)
            JsonEdit.ErrKind.BAD_ESCAPE -> getString(R.string.json_err_bad_escape)
            JsonEdit.ErrKind.UNTERMINATED_STRING -> getString(R.string.json_err_unterminated)
            JsonEdit.ErrKind.BAD_NUMBER -> getString(R.string.json_err_bad_number)
            JsonEdit.ErrKind.TOO_DEEP -> getString(R.string.json_err_too_deep)
        }
        return getString(R.string.json_error_at, reason, e.line, e.col)
    }

    /** حوار الخطأ مع زر «اذهب إلى الخطأ» الذي ينقل المؤشر إلى موضعه. */
    private fun showJsonError(e: JsonEdit.JsonError) {
        AlertDialog.Builder(this)
            .setTitle(R.string.json_invalid_title)
            .setMessage(jsonErrorMessage(e))
            .setPositiveButton(R.string.json_goto_error) { _, _ -> editorController.jumpToOffset(e.offset) }
            .setNegativeButton(R.string.json_ok, null)
            .show()
    }

    private fun jsonValidate() {
        val doc = editCode.text.toString()
        val err = JsonEdit.validate(doc, editorController.jsonAllowsComments)
        if (err != null) { showJsonError(err); return }
        val st = JsonEdit.stats(doc, editorController.jsonAllowsComments)
        val msg = if (st != null) getString(R.string.json_valid_detail, st.keys, st.maxDepth) else getString(R.string.json_valid)
        Toast.makeText(this, msg, Toast.LENGTH_SHORT).show()
    }

    /** ينفّذ عملية [JsonEdit] على المستند/التحديد الحاليين ويعرض نتيجتها (خطأ/تعليقات/لا تغيير/نجاح). */
    private fun jsonRun(okMsg: Int, op: (doc: String, s: Int, e: Int, comments: Boolean) -> JsonEdit.Result) {
        val doc = editCode.text.toString()
        val (s, e) = editorController.selectionOffsets()
        val r = op(doc, s, e, editorController.jsonAllowsComments)
        val edit = r.edit
        when {
            r.error != null -> showJsonError(r.error)
            r.hasComments -> Toast.makeText(this, getString(R.string.json_has_comments), Toast.LENGTH_LONG).show()
            edit == null || r.noChange -> Toast.makeText(this, getString(R.string.json_no_change), Toast.LENGTH_SHORT).show()
            else -> {
                editorController.textEdit { _, _, _ -> edit }
                Toast.makeText(this, getString(okMsg), Toast.LENGTH_SHORT).show()
            }
        }
    }

    /** مسار JSON تحت المؤشر؛ null (مع عرض الخطأ) إن كان المستند غير صالح. */
    private fun jsonCurrentPath(): String? {
        val doc = editCode.text.toString()
        val comments = editorController.jsonAllowsComments
        val (s, _) = editorController.selectionOffsets()
        val path = JsonEdit.pathAt(doc, s, comments)
        if (path == null) JsonEdit.validate(doc, comments)?.let { showJsonError(it) }
        return path
    }

    private fun jsonCopyPath() {
        val path = jsonCurrentPath() ?: return
        val cm = getSystemService(android.content.Context.CLIPBOARD_SERVICE) as android.content.ClipboardManager
        cm.setPrimaryClip(android.content.ClipData.newPlainText("JSON path", path))
        Toast.makeText(this, getString(R.string.json_path_copied, path), Toast.LENGTH_SHORT).show()
    }

    private fun jsonGotoPath() {
        val current = jsonCurrentPath() ?: return
        val input = EditText(this).apply {
            setText(current)
            setSingleLine()
            hint = getString(R.string.json_goto_hint)
            layoutDirection = View.LAYOUT_DIRECTION_LTR
            textDirection = View.TEXT_DIRECTION_LTR
            setSelection(text.length)
        }
        val pad = (20 * resources.displayMetrics.density).roundToInt()
        val box = android.widget.FrameLayout(this).apply { setPadding(pad, pad / 2, pad, 0); addView(input) }
        AlertDialog.Builder(this)
            .setTitle(R.string.json_goto_title)
            .setView(box)
            .setPositiveButton(R.string.json_goto) { _, _ ->
                val off = JsonEdit.offsetOfPath(editCode.text.toString(), input.text.toString(), editorController.jsonAllowsComments)
                if (off == null) Toast.makeText(this, getString(R.string.json_path_not_found), Toast.LENGTH_SHORT).show()
                else editorController.jumpToOffset(off)
            }
            .setNegativeButton(R.string.json_ok, null)
            .show()
    }

    private fun jsonShowOutline() {
        val doc = editCode.text.toString()
        val comments = editorController.jsonAllowsComments
        val items = JsonEdit.outline(doc, comments)
        if (items == null) {
            JsonEdit.validate(doc, comments)?.let { showJsonError(it) }
            return
        }
        if (items.isEmpty()) {
            Toast.makeText(this, getString(R.string.json_outline_empty), Toast.LENGTH_SHORT).show()
            return
        }
        val labels = items.map { "    ".repeat(it.depth) + it.label }.toTypedArray()
        AlertDialog.Builder(this)
            .setTitle(R.string.json_outline_title)
            .setItems(labels) { _, which -> editorController.jumpToOffset(items[which].offset) }
            .setNegativeButton(R.string.json_ok, null)
            .show()
    }

    /** قائمة «المزيد»: إحصاءات، ترتيب سطحي/تنازلي، وحجم المسافة البادئة للتنسيق. */
    private fun showJsonMoreMenu(anchor: View) {
        val popup = darkPopupMenu(anchor)
        popup.menu.add(0, 1, 0, R.string.json_menu_stats)
        popup.menu.add(0, 2, 1, R.string.json_menu_sort_shallow)
        popup.menu.add(0, 3, 2, R.string.json_menu_sort_desc)
        popup.menu.add(0, 4, 3, R.string.json_menu_indent)
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                1 -> jsonShowStats()
                2 -> jsonRun(R.string.json_sorted) { d, s, e, c ->
                    JsonEdit.sortKeys(d, s, e, JsonEdit.SortMode(deep = false), comments = c, fallback = jsonIndentChoice ?: "  ") }
                3 -> jsonRun(R.string.json_sorted) { d, s, e, c ->
                    JsonEdit.sortKeys(d, s, e, JsonEdit.SortMode(descending = true), comments = c, fallback = jsonIndentChoice ?: "  ") }
                4 -> jsonChooseIndent()
            }
            true
        }
        popup.show()
    }

    private fun jsonShowStats() {
        val doc = editCode.text.toString()
        val comments = editorController.jsonAllowsComments
        val st = JsonEdit.stats(doc, comments)
        if (st == null) { JsonEdit.validate(doc, comments)?.let { showJsonError(it) }; return }
        AlertDialog.Builder(this)
            .setTitle(R.string.json_stats_title)
            .setMessage(getString(R.string.json_stats_message, st.objects, st.arrays, st.keys, st.strings, st.numbers,
                st.bools, st.nulls, st.maxDepth, st.lines, st.bytes, st.minifiedBytes))
            .setPositiveButton(R.string.json_ok, null)
            .show()
    }

    /** اختيار مسافة التنسيق: تلقائي (من المستند) أو 2 / 4 مسافات أو Tab. يبقى الاختيار طوال الجلسة. */
    private fun jsonChooseIndent() {
        val values = arrayOf<String?>(null, "  ", "    ", "\t")
        val labels = arrayOf(
            getString(R.string.json_indent_auto), getString(R.string.json_indent_2),
            getString(R.string.json_indent_4), getString(R.string.json_indent_tab)
        )
        AlertDialog.Builder(this)
            .setTitle(R.string.json_menu_indent)
            .setSingleChoiceItems(labels, values.indexOf(jsonIndentChoice).coerceAtLeast(0)) { dlg, which ->
                jsonIndentChoice = values[which]
                dlg.dismiss()
            }
            .setNegativeButton(R.string.json_ok, null)
            .show()
    }

    // ---- شريط Markdown: تنسيق سريع + معاينة، يظهر فقط عند تحرير ملف .md ---------------------------

    /**
     * يبني صفاً أفقياً فوق صف الرموز داخل [editorKeyboardPanel]: عناوين H1–H3، عريض/مائل/مشطوب/كود،
     * كتلة كود، اقتباس، قوائم (نقطية/مرقّمة/مهام) وقلب مربّع المهمة، رابط وصورة وجدول وخط فاصل،
     * وزر معاينة حيّة. كل زر يستدعي [MarkdownEdit] عبر [RinCodeEditorController.markdownEdit] (استبدال واحد قابل للتراجع).
     * يتبع [RinCodeEditorController.onLanguageChanged] فيظهر/يختفي تلقائياً مع امتداد الملف المفتوح.
     */
    private fun setupMarkdownBar() {
        val scroll = HorizontalScrollView(this).apply {
            layoutDirection = View.LAYOUT_DIRECTION_LTR
            isHorizontalScrollBarEnabled = false
            overScrollMode = View.OVER_SCROLL_NEVER
            setBackgroundColor(ContextCompat.getColor(this@MainActivity, R.color.rin_console_header))
            visibility = View.GONE
        }
        val row = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = android.view.Gravity.CENTER_VERTICAL
            val h = (6 * resources.displayMetrics.density).roundToInt()
            val v = (4 * resources.displayMetrics.density).roundToInt()
            setPadding(h, v, h, v)
        }
        scroll.addView(row)

        val heightPx = (34 * resources.displayMetrics.density).roundToInt()
        val endPx = (3 * resources.displayMetrics.density).roundToInt()
        // أزرار أيقونية (ImageButton) بدل نصوص/إيموجي: الأيقونات متجهات مرسومة داخل التطبيق وتُلوَّن بلون شريط الأدوات.
        val iconPx = (36 * resources.displayMetrics.density).roundToInt()
        val padPx = (7 * resources.displayMetrics.density).roundToInt()
        fun key(iconRes: Int, descRes: Int, accent: Boolean = false, action: (View) -> Unit) {
            val b = ImageButton(this)
            b.setImageResource(iconRes)
            b.contentDescription = getString(descRes)
            b.setBackgroundResource(R.drawable.bg_toolbar_btn_ghost)
            b.scaleType = android.widget.ImageView.ScaleType.FIT_CENTER
            b.setPadding(padPx, padPx, padPx, padPx)
            b.isFocusable = false
            b.imageTintList = android.content.res.ColorStateList.valueOf(
                ContextCompat.getColor(this, if (accent) R.color.rin_accent else R.color.rin_on_toolbar))
            b.layoutParams = LinearLayout.LayoutParams(iconPx, heightPx).apply { marginEnd = endPx }
            b.setOnClickListener { if (!editCode.hasFocus()) editCode.requestFocus(); action(b) }
            TooltipCompat.setTooltipText(b, b.contentDescription)
            row.addView(b)
        }
        fun divider() {
            val d = View(this)
            d.setBackgroundColor(ContextCompat.getColor(this, R.color.rin_divider))
            d.layoutParams = LinearLayout.LayoutParams((1 * resources.displayMetrics.density).roundToInt().coerceAtLeast(1), (20 * resources.displayMetrics.density).roundToInt())
                .apply { marginStart = endPx * 2; marginEnd = endPx * 3 }
            row.addView(d)
        }

        val ph = getString(R.string.md_placeholder_text)
        val urlPh = getString(R.string.md_placeholder_url)

        key(R.drawable.md_ic_preview, R.string.md_preview, accent = true) { openMarkdownPreview() }
        divider()
        key(R.drawable.md_ic_h1, R.string.md_h1) { editorController.markdownEdit { d, s, e -> MarkdownEdit.heading(d, s, e, 1) } }
        key(R.drawable.md_ic_h2, R.string.md_h2) { editorController.markdownEdit { d, s, e -> MarkdownEdit.heading(d, s, e, 2) } }
        key(R.drawable.md_ic_h3, R.string.md_h3) { editorController.markdownEdit { d, s, e -> MarkdownEdit.heading(d, s, e, 3) } }
        divider()
        key(R.drawable.md_ic_bold, R.string.md_bold) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleInline(d, s, e, "**", ph) } }
        key(R.drawable.md_ic_italic, R.string.md_italic) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleInline(d, s, e, "_", ph) } }
        key(R.drawable.md_ic_strike, R.string.md_strike) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleInline(d, s, e, "~~", ph) } }
        key(R.drawable.md_ic_code, R.string.md_inline_code) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleInline(d, s, e, "`", ph) } }
        key(R.drawable.md_ic_codeblock, R.string.md_code_block) { editorController.markdownEdit { d, s, e -> MarkdownEdit.codeBlock(d, s, e) } }
        divider()
        key(R.drawable.md_ic_quote, R.string.md_quote) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleLineKind(d, s, e, MarkdownEdit.LineKind.QUOTE) } }
        key(R.drawable.md_ic_bullet, R.string.md_bullet_list) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleLineKind(d, s, e, MarkdownEdit.LineKind.BULLET) } }
        key(R.drawable.md_ic_numbered, R.string.md_numbered_list) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleLineKind(d, s, e, MarkdownEdit.LineKind.NUMBER) } }
        key(R.drawable.md_ic_task, R.string.md_task_list) { editorController.markdownEdit { d, s, e -> MarkdownEdit.toggleLineKind(d, s, e, MarkdownEdit.LineKind.TASK) } }
        key(R.drawable.md_ic_check, R.string.md_toggle_checkbox) { editorController.markdownEdit { d, s, _ -> MarkdownEdit.toggleCheckbox(d, s) } }
        divider()
        key(R.drawable.md_ic_link, R.string.md_link) { editorController.markdownEdit { d, s, e -> MarkdownEdit.link(d, s, e, false, ph, urlPh) } }
        key(R.drawable.md_ic_image, R.string.md_image) { editorController.markdownEdit { d, s, e -> MarkdownEdit.link(d, s, e, true, ph, urlPh) } }
        key(R.drawable.md_ic_table, R.string.md_table) { editorController.markdownEdit { d, s, _ -> MarkdownEdit.table(d, s, 3, getString(R.string.md_table_col)) } }
        key(R.drawable.md_ic_hr, R.string.md_hr) { editorController.markdownEdit { d, s, _ -> MarkdownEdit.horizontalRule(d, s) } }
        divider()
        key(R.drawable.md_ic_outdent, R.string.md_outdent) { editorController.markdownEdit { d, s, e -> MarkdownEdit.shiftIndent(d, s, e, -1) } }
        key(R.drawable.md_ic_indent, R.string.md_indent) { editorController.markdownEdit { d, s, e -> MarkdownEdit.shiftIndent(d, s, e, 1) } }
        divider()
        key(R.drawable.md_ic_headings, R.string.md_headings) { showMarkdownHeadings() }
        key(R.drawable.md_ic_more, R.string.md_more) { anchor -> showMarkdownMoreMenu(anchor) }

        // يُدرَج بعد الفاصل العلوي (index 0) مباشرةً، أي فوق صف الرموز وصف الكلمات المحجوزة.
        editorKeyboardPanel.addView(scroll, 1)
        markdownBar = scroll

        editorController.onLanguageChanged = {
            updateMarkdownBarVisibility(); updateJsonBarVisibility(); updateKeywordsRowVisibility()
        }
        updateMarkdownBarVisibility()
        updateKeywordsRowVisibility()
    }

    /** كلمات Rin المحجوزة لا معنى لها في Markdown/JSON: نخفي صفّها لتقليل ازدحام لوحة المفاتيح. */
    private fun updateKeywordsRowVisibility() {
        val show = !(editorController.isMarkdown || editorController.isJson)
        (findViewById<View>(R.id.editorKeyboardKeywordsRow).parent as? View)?.visibility =
            if (show) View.VISIBLE else View.GONE
    }

    /**
     * يخفي الشريط السفلي العائم أثناء ظهور لوحة مفاتيح النظام، فتلتصق لوحة الرموز مباشرة بالمفاتيح
     * ويكسب المحرر ~64dp إضافية؛ ويعود الشريط فور إغلاق اللوحة (يعمل مع Back أيضاً).
     */
    private fun setupKeyboardAwareChrome() {
        val root = window.decorView
        val nav = findViewById<View?>(R.id.bottomNavBar) ?: return
        root.viewTreeObserver.addOnGlobalLayoutListener {
            val imeVisible = androidx.core.view.ViewCompat.getRootWindowInsets(root)
                ?.isVisible(androidx.core.view.WindowInsetsCompat.Type.ime()) == true
            val want = if (imeVisible) View.GONE else View.VISIBLE
            if (nav.visibility != want) nav.visibility = want
        }
    }

    private fun updateMarkdownBarVisibility() {
        markdownBar?.visibility = if (editorController.isMarkdown) View.VISIBLE else View.GONE
    }

    /** حوار «الانتقال إلى عنوان»: قائمة عناوين الملف بإزاحة حسب المستوى، والنقر ينقل المؤشر إلى سطر العنوان. */
    private fun showMarkdownHeadings() {
        val hs = MarkdownEdit.headings(editCode.text.toString())
        if (hs.isEmpty()) {
            Toast.makeText(this, getString(R.string.md_no_headings), Toast.LENGTH_SHORT).show()
            return
        }
        val labels = hs.map { "    ".repeat(it.level - 1) + it.text }.toTypedArray()
        AlertDialog.Builder(this)
            .setTitle(R.string.md_headings_title)
            .setItems(labels) { _, which -> editorController.goToLine(hs[which].line + 1) }
            .setNegativeButton(R.string.md_ok, null)
            .show()
    }

    /** قائمة «المزيد»: تنسيق الجدول، إدراج جدول محتويات، وإحصاءات المستند. */
    private fun showMarkdownMoreMenu(anchor: View) {
        val popup = darkPopupMenu(anchor)
        popup.menu.add(0, 1, 0, R.string.md_menu_format_table)
        popup.menu.add(0, 2, 1, R.string.md_menu_toc)
        popup.menu.add(0, 3, 2, R.string.md_menu_stats)
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                1 -> if (!editorController.markdownEdit { d, s, _ -> MarkdownEdit.formatTable(d, s) })
                    Toast.makeText(this, getString(R.string.md_not_in_table), Toast.LENGTH_SHORT).show()
                2 -> if (!editorController.markdownEdit { d, s, _ -> MarkdownEdit.insertToc(d, s) })
                    Toast.makeText(this, getString(R.string.md_no_headings), Toast.LENGTH_SHORT).show()
                3 -> showMarkdownStats()
            }
            true
        }
        popup.show()
    }

    private fun showMarkdownStats() {
        val st = MarkdownEdit.stats(editCode.text.toString())
        AlertDialog.Builder(this)
            .setTitle(R.string.md_stats_title)
            .setMessage(getString(R.string.md_stats_message, st.words, st.chars, st.charsNoSpaces, st.lines, st.headings, st.readingMinutes))
            .setPositiveButton(R.string.md_ok, null)
            .show()
    }

    /** زر 👁: يحفظ الملف ثم يفتح المعاينة الحيّة؛ للملف غير المحفوظ في مشروع يُنبَّه المستخدم. */
    private fun openMarkdownPreview() {
        if (!openFilePreviewIfApplicable()) {
            Toast.makeText(this, getString(R.string.md_preview_needs_project), Toast.LENGTH_SHORT).show()
        }
    }

    private fun sendEditorKey(keyCode: Int) {
        if (!editCode.hasFocus()) editCode.requestFocus()
        val now = SystemClock.uptimeMillis()
        editCode.dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_DOWN, keyCode, 0))
        editCode.dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_UP, keyCode, 0))
    }

    override fun onResume() {
        super.onResume()
        // الإعدادات تتغيّر من شاشة الإعدادات والمحرر ما زال حيًا في المكدّس (singleTop)؛ نعيد تطبيقها هنا.
        applyStoredEditorSettings()
        applyEditorDesign()
        editCode.invalidate()
        // عودة من الشاشة الكاملة (أو من الخلفية): أعِد ربط اللوحة بالجلسة الحيّة — الإطار الأخير يُرسم فوراً.
        livePanel.resume()
    }

    override fun onStop() {
        super.onStop()
        // لا معنى لمؤقتات الساعة/التأثيرات والمحرر خارج الشاشة؛ الجلسة نفسها تبقى حيّة.
        livePanel.release()
        // BBR: والتطبيق خارج الشاشة نضغط البايتكود غير المستخدم تدريجياً وبأولوية دنيا (يحترم البطارية والحرارة).
        RinBBR.scheduleGentle(this)
    }

    override fun onStart() {
        super.onStart()
        // عاد المستخدم: أوقف أي ضغط جارٍ فوراً كي لا يزاحم الواجهة.
        RinBBR.pause()
    }

    override fun onPause() {
        super.onPause()
        // المهام المؤجَّلة لا معنى لها والمحرر خارج الشاشة: الحفظ يتم هنا مباشرة، والتشغيل التلقائي يُلغى.
        autoSaveTask?.let { uiHandler.removeCallbacks(it) }
        autoRunTask?.let { uiHandler.removeCallbacks(it) }
        if (AppSettings.isSaveOnPause(this) && hasSaveTarget() && hasUnsavedChanges()) saveSilently()
        // نسخة مرآة في مجلد الهاتف (إن رُبط المشروع بمزامنة تلقائية): رفع المعدَّل فقط وفي الخلفية.
        currentProject?.let { ExternalProjectSaver.syncAsync(this, it) }
    }

    // ---- تتبّع التعديل والحفظ/التشغيل التلقائيان --------------------------------------------

    private fun hasUnsavedChanges(): Boolean = editCode.text.toString() != savedSnapshot

    private fun markClean() {
        savedSnapshot = editCode.text.toString()
        // انصهار كل مسارات الحفظ في نقطة واحدة: أي حفظ ناجح (يدوي/تلقائي/onPause) يمر من هنا،
        // فهذا المكان الوحيد الكافي لإزالة علامة "تعديل غير محفوظ" الحقيقية من مستكشف المشروع.
        val proj = currentProject
        val file = currentProjectFile
        if (proj != null && file != null) EditorDirtyState.unmark(proj.name, file.relPath)
    }

    /** هل للمحرر وجهة حفظ معروفة (ملف مشروع/مكتبة/URI)؟ الملف الجديد بلا وجهة يحتاج حوار SAF فلا يُحفَظ صامتًا. */
    private fun hasSaveTarget(): Boolean =
        currentProjectLibrary != null || currentProjectFile != null || currentUri != null

    /** يحمّل نصًا في المحرر برمجيًا (لا يُحتسب تعديلًا من المستخدم) ثم يعدّه "نظيفًا". */
    private fun loadIntoEditor(text: String) {
        programmaticChange = true
        try { editCode.setText(text) } finally { programmaticChange = false }
        markClean()
        lastAutoRunSource = null
    }

    private fun onEditorTextChanged() {
        scheduleLivePreviewPush()
        if (programmaticChange) return
        // تعديل حقيقي من المستخدم (لا فتح ملف برمجياً): علِّم الملف "غير محفوظ" فوراً لمستكشف
        // المشروع (EditorDirtyState)، حتى قبل أن يمرّ التهدئة القصيرة للحفظ التلقائي.
        val proj = currentProject
        val file = currentProjectFile
        if (proj != null && file != null) EditorDirtyState.mark(proj.name, file.relPath)
        scheduleAutoSave()
        scheduleAutoRun()
    }

    /**
     * دفع التعديلات (بعد تهدئة قصيرة) إلى جلسة المعاينة الحية إن كانت مفتوحة (IndsinPreviewManager.pushLiveEdit).
     * لا يُدفَع نص بلا جذر واجهة (@view/@loop/<Screen>…): مثلاً ملف .rin عادي فُتح في المحرر أو جذر مسحه المستخدم
     * أثناء التعديل — تبقى المعاينة على آخر إطار سليم بدل أن تتحوّل إلى خطأ فارغ.
     */
    private fun scheduleLivePreviewPush() {
        // livePanel يُنشأ في onCreate بعد أول setText؛ وفجوة «اللوحة ظاهرة تنتظر أول قياس» لا جلسة فيها بعد.
        val panelWaiting = ::livePanel.isInitialized && livePanel.hasPendingStart
        if (!IndsinPreviewManager.isRunning && !panelWaiting && !IndsinLiveServer.isRunning) return
        livePreviewTask?.let { uiHandler.removeCallbacks(it) }
        val task = Runnable {
            // يُقرأ النص لحظة التنفيذ لا لحظة الجدولة: أحدث ما كُتب دائماً.
            val source = editCode.text.toString()
            if (!IndsinViewTracer.containsView(source)) return@Runnable
            // تبويبات المتصفح (فتح في المتصفح) تتحدّث لحظياً مستقلةً عن تجميد اللوحة المدمجة.
            if (IndsinLiveServer.isRunning) IndsinLiveServer.pushSource(currentProjectFile?.relPath ?: currentProjectFile?.name, source)
            if (livePanel.isShown) livePanel.onEditorEdit(currentProjectFile?.name, source)
            if (livePanel.isFrozen) return@Runnable // مجمَّد: يُدفَع النص كاملاً عند الاستئناف
            if (IndsinPreviewManager.isRunning) IndsinPreviewManager.pushLiveEdit(source)
        }
        livePreviewTask = task
        uiHandler.postDelayed(task, LIVE_PREVIEW_DELAY_MS)
    }

    private fun scheduleAutoSave() {
        autoSaveTask?.let { uiHandler.removeCallbacks(it) }
        val delayMs = AppSettings.getAutoSaveDelayMs(this)
        if (delayMs <= 0 || !hasSaveTarget()) return
        val task = Runnable { if (hasUnsavedChanges()) saveSilently() }
        autoSaveTask = task
        uiHandler.postDelayed(task, delayMs.toLong())
    }

    private fun scheduleAutoRun() {
        autoRunTask?.let { uiHandler.removeCallbacks(it) }
        if (!AppSettings.isAutoRunEnabled(this)) return
        val task = Runnable { autoRunNow() }
        autoRunTask = task
        uiHandler.postDelayed(task, AUTO_RUN_DELAY_MS)
    }

    /** تشغيل صامت للكود الحالي: لا معاينة ولا Snackbar، ولا يُشغَّل كود غير مكتمل أو لم يتغيّر منذ آخر تشغيل تلقائي. */
    private fun autoRunNow() {
        val source = editCode.text.toString()
        if (source.isBlank() || source == lastAutoRunSource) return
        // أقواس/وسوم غير متوازنة = كود ما زال قيد الكتابة؛ تشغيله يملأ الكونسول بأخطاء لا فائدة منها.
        if (editorController.checkBracketBalance() != null || editorController.checkTagBalance() != null) return
        lastAutoRunSource = source
        if (IndsinViewTracer.isTagSyntax(source)) return // واجهة وسوم: تُحدَّث عبر المعاينة الحية لا بمفسّر Rin العادي
        if (AppSettings.isClearConsoleOnRun(this)) { RinJobScheduler.clear(); RinTerminal.clear() }
        RinJobScheduler.submit(source) // الطابور ممتلئ → يُتجاهَل بصمت (هذا تشغيل لم يطلبه المستخدم صراحةً)
    }

    // ---- درج "مستكشف المشروع" المدمج: شجرة الملفات/المجلدات + شجرة بنية الحاويات -----------

    /**
     * يهيّئ درج "مستكشف المشروع" (view_project_explorer.xml داخل DrawerLayout في
     * activity_main.xml) مرة واحدة: شجرة ملفات حقيقية عبر [ProjectExplorerAdapter] في تبويب
     * "الملفات"، وشجرة بنية الحاويات (نفس [OutlineDialogAdapter] الذي كان يُستخدَم سابقاً داخل
     * حوار [showOutlineDialog] فقط) في تبويب "البنية" — كلاهما الآن داخل المحرر نفسه بلا أي
     * Activity أو Dialog منفصل.
     */
    private fun setupExplorerDrawer() {
        txtExplorerProjectName.text = currentProject?.name ?: getString(R.string.file_unsaved)

        explorerFilesAdapter = ProjectExplorerAdapter(
            onFolderToggled = { folder ->
                if (!expandedExplorerFolders.add(folder.relPath)) expandedExplorerFolders.remove(folder.relPath)
                refreshExplorerFiles()
            },
            onFileClicked = { file -> openProjectFileFromExplorer(file) },
            selection = explorerSelection,
            onSelectionChanged = { explorerSelectionController.onSelectionChanged() }
        )
        rvExplorerFiles.layoutManager = LinearLayoutManager(this)
        rvExplorerFiles.adapter = explorerFilesAdapter
        explorerSelectionController = ExplorerSelectionController(
            activity = this,
            rv = rvExplorerFiles,
            adapter = explorerFilesAdapter,
            selection = explorerSelection,
            project = { currentProject },
            currentFileRelPath = { currentProjectFile?.relPath },
            refreshTree = { refreshExplorerFiles() }
        )
        rvExplorerOutline.layoutManager = LinearLayoutManager(this)

        btnExplorer.setOnClickListener { openExplorerDrawer(preferOutlineTab = false) }
        btnExplorerClose.setOnClickListener { drawerLayout.closeDrawer(GravityCompat.START) }
        btnExplorerTabFiles.setOnClickListener { switchExplorerTab(showFiles = true) }
        btnExplorerTabOutline.setOnClickListener { switchExplorerTab(showFiles = false) }
        btnExplorerOpenProjects.setOnClickListener {
            startActivity(android.content.Intent(this, ProjectsActivity::class.java))
        }

        // يعيد بناء التبويب الظاهر حالياً في كل مرة يُفتَح فيها الدرج (زر شريط الأدوات، أو
        // سحبة إصبع من حافة الشاشة)، حتى يعكس أي تعديل حدث بعد آخر فتح (كتابة تجعل ملفاً "متسخاً"،
        // حفظ يزيل العلامة، إلخ) دون الحاجة لتحديث حيّ مكلف مع كل ضغطة مفتاح.
        drawerLayout.addDrawerListener(object : DrawerLayout.SimpleDrawerListener() {
            override fun onDrawerOpened(drawerView: View) {
                if (explorerShowingFiles) refreshExplorerFiles() else refreshExplorerOutline()
            }

            override fun onDrawerClosed(drawerView: View) {
                explorerSelectionController.clear()
            }
        })
    }

    private fun openExplorerDrawer(preferOutlineTab: Boolean) {
        switchExplorerTab(showFiles = !preferOutlineTab)
        drawerLayout.openDrawer(GravityCompat.START)
    }

    private fun switchExplorerTab(showFiles: Boolean) {
        if (!showFiles) explorerSelectionController.clear()
        explorerShowingFiles = showFiles
        rvExplorerFiles.isVisible = showFiles
        rvExplorerOutline.isVisible = !showFiles
        btnExplorerTabFiles.setBackgroundResource(if (showFiles) R.drawable.bg_explorer_tab_selected else R.drawable.bg_menubar_btn)
        btnExplorerTabFiles.setTextColor(ContextCompat.getColor(this, if (showFiles) R.color.rin_on_toolbar else R.color.rin_on_toolbar_dim))
        btnExplorerTabOutline.setBackgroundResource(if (!showFiles) R.drawable.bg_explorer_tab_selected else R.drawable.bg_menubar_btn)
        btnExplorerTabOutline.setTextColor(ContextCompat.getColor(this, if (!showFiles) R.color.rin_on_toolbar else R.color.rin_on_toolbar_dim))
        if (showFiles) refreshExplorerFiles() else refreshExplorerOutline()
    }

    /**
     * يعيد بناء شجرة الملفات/المجلدات من القرص فعلياً في كل مرة (لا كاش وسيط) حتى تعكس أي تعديل
     * خارجي (رفع ملف، إنشاء مجلد من شاشة "الملفات" الكاملة...) فوراً عند فتح الدرج. في وضع
     * "الملف الحر" (بلا مشروع، عبر SAF) تُستبدَل الشجرة برسالة توضيحية بدل قائمة فارغة صامتة.
     */
    private fun refreshExplorerFiles() {
        val project = currentProject
        txtExplorerEmpty.isVisible = false
        btnExplorerOpenProjects.isVisible = false
        if (project == null) {
            rvExplorerFiles.isVisible = false
            txtExplorerEmpty.text = getString(R.string.explorer_no_project)
            txtExplorerEmpty.isVisible = true
            btnExplorerOpenProjects.isVisible = true
            return
        }
        val nodes = ProjectExplorerTree.build(project, expandedExplorerFolders, this)
        explorerFilesAdapter.setPinned(FilePins.get(this, project.name))
        explorerFilesAdapter.submit(nodes, currentProjectFile?.relPath, EditorDirtyState.dirtyPaths(project.name))
        explorerSelectionController.onTreeRebuilt()
        if (nodes.isEmpty()) {
            rvExplorerFiles.isVisible = false
            txtExplorerEmpty.text = getString(R.string.explorer_empty_folder)
            txtExplorerEmpty.isVisible = true
        } else {
            rvExplorerFiles.isVisible = true
        }
    }

    /** يعيد بناء شجرة بنية الحاويات ([RinContainerTags.buildOutline]) لنص المحرر الحالي — بنفس
     *  البيانات التي كانت تُعرَض سابقاً داخل حوار [showOutlineDialog] فقط. */
    private fun refreshExplorerOutline() {
        val entries = editorController.buildOutline()
        btnExplorerOpenProjects.isVisible = false
        if (entries.isEmpty()) {
            rvExplorerOutline.isVisible = false
            txtExplorerEmpty.text = getString(R.string.explorer_outline_empty)
            txtExplorerEmpty.isVisible = true
            return
        }
        txtExplorerEmpty.isVisible = false
        rvExplorerOutline.isVisible = true
        rvExplorerOutline.adapter = OutlineDialogAdapter(
            entries = entries,
            lineLabel = { entry ->
                val end = entry.endLine
                if (end != null && end > entry.lineNumber) {
                    "(" + getString(R.string.outline_line_range_format, entry.lineNumber, end) + ")"
                } else {
                    "(" + getString(R.string.outline_line_format, entry.lineNumber) + ")"
                }
            },
            onEntryClick = { entry ->
                editorController.goToLine(entry.lineNumber)
                drawerLayout.closeDrawer(GravityCompat.START)
            }
        )
    }

    /**
     * يفتح ملف مشروع آخر مباشرة في نفس نسخة [MainActivity] الحالية — هذا صلب طلب الدمج: قبل هذا
     * التعديل كان أي نقر على ملف في شاشة "الملفات" يفتح Activity جديدة بالكامل عبر Intent
     * ([FilesActivity] → EXTRA_PROJECT_NAME/EXTRA_FILE_NAME). يسأل أولاً عن التعديلات غير
     * المحفوظة بنفس حوار [onBackRequested] وخياراته الثلاثة (إلغاء/تجاهل/حفظ)، ثم يحمّل نص
     * الملف الجديد ويحدّث اسم/لغة المحرر وشريط الحالة، ويصفّر [currentProjectLibrary] لأن
     * المستكشف يفتح ملفات .rin عادية فقط (لا مكتبات lib/ *.og.rin).
     */
    private fun openProjectFileFromExplorer(file: RinFile) {
        if (currentProjectLibrary == null && currentProjectFile?.relPath == file.relPath) {
            drawerLayout.closeDrawer(GravityCompat.START)
            return
        }
        fun proceed() {
            currentProjectLibrary = null
            currentProjectFile = file
            loadIntoEditor(ProjectManager.readFile(file))
            txtFileName.text = file.name
            editorController.setLanguage(extensionOf(file.name))
            updateStatusBar()
            drawerLayout.closeDrawer(GravityCompat.START)
            refreshExplorerFiles()
        }
        if (hasUnsavedChanges() && hasSaveTarget()) {
            AlertDialog.Builder(this)
                .setTitle(R.string.exit_unsaved_title)
                .setMessage(R.string.exit_unsaved_message)
                .setNegativeButton(R.string.exit_unsaved_stay, null)
                .setPositiveButton(R.string.exit_unsaved_discard) { _, _ -> proceed() }
                .setNeutralButton(R.string.exit_unsaved_save) { _, _ -> if (saveSilently()) proceed() }
                .show()
        } else {
            proceed()
        }
    }

    private fun onBackRequested() {
        // الرجوع أثناء وضع التحديد في الدرج يُلغي التحديد فقط، ثم الرجوع التالي يغلق الدرج.
        if (drawerLayout.isDrawerOpen(GravityCompat.START) && explorerSelectionController.handleBack()) return
        if (drawerLayout.isDrawerOpen(GravityCompat.START)) {
            drawerLayout.closeDrawer(GravityCompat.START)
            return
        }
        if (!AppSettings.isConfirmExit(this) || !hasUnsavedChanges()) { leaveEditor(); return }
        val builder = AlertDialog.Builder(this)
            .setTitle(R.string.exit_unsaved_title)
            .setMessage(R.string.exit_unsaved_message)
            .setNegativeButton(R.string.exit_unsaved_stay, null)
            .setPositiveButton(R.string.exit_unsaved_discard) { _, _ -> leaveEditor() }
        if (hasSaveTarget()) {
            builder.setNeutralButton(R.string.exit_unsaved_save) { _, _ -> if (saveSilently()) leaveEditor() }
        }
        builder.show()
    }

    /** ينفّذ الرجوع الافتراضي للنظام (نعطّل معالجنا أولًا كي لا يعيد الطلب إلى نفسه). */
    private fun leaveEditor() {
        backCallback.isEnabled = false
        onBackPressedDispatcher.onBackPressed()
    }

    /** يبني PopupMenu ببطاقة داكنة دائرية الزوايا وظل واضح (bg_popup_menu)، بدل مستطيل النظام
     *  المسطّح الافتراضي، لتتطابق قوائم File/Edit/View/Run مع هوية التطبيق الاحترافية. */
    private fun darkPopupMenu(anchor: android.view.View): PopupMenu {
        val themedContext = ContextThemeWrapper(this, R.style.ThemeOverlay_RinLang_PopupMenu)
        return PopupMenu(themedContext, anchor)
    }

    private fun showFileMenu(anchor: android.view.View) {
        val popup = darkPopupMenu(anchor)
        // ترتيب تطبيقات الكمبيوتر: New · Open · Save | Projects · Libraries | Exit  (مجموعات متتالية بالأرقام order)
        popup.menu.add(0, 1, 10, R.string.menu_file_new)
        popup.menu.add(0, 2, 20, R.string.menu_file_open)
        popup.menu.add(0, 3, 30, R.string.menu_file_save)
        popup.menu.add(1, 4, 40, R.string.menu_file_projects)
        popup.menu.add(1, 5, 50, R.string.menu_file_libraries)
        popup.menu.add(2, 6, 60, R.string.menu_file_exit)
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                1 -> newFile()
                2 -> openDocumentLauncher.launch(arrayOf("text/plain", "application/octet-stream", "*/*"))
                3 -> saveFile()
                4 -> startActivity(android.content.Intent(this, ProjectsActivity::class.java))
                5 -> openLibrariesScreen()
                6 -> leaveEditor()
            }
            true
        }
        popup.show()
    }

    /**
     * يفتح شاشة "المكتبات" (رفع/إنشاء/تعديل مكتبات lib/ *.og.rin + إدراج @import في الكود).
     * تحتاج مكتبات المستخدم مشروعاً حقيقياً (basePath) تُحفَظ أسفله، لذا تُطلَب أولاً هنا لو لم
     * يكن المحرر مفتوحاً من داخل مشروع بعد (وضع "فتح ملف حر" عبر SAF).
     */
    private fun openLibrariesScreen() {
        val project = currentProject
        if (project == null) {
            Toast.makeText(this, getString(R.string.libraries_need_project_toast), Toast.LENGTH_LONG).show()
            startActivity(android.content.Intent(this, ProjectsActivity::class.java))
            return
        }
        val intent = android.content.Intent(this, LibrariesActivity::class.java)
        intent.putExtra(LibrariesActivity.EXTRA_PROJECT_NAME, project.name)
        librariesLauncher.launch(intent)
    }

    private fun showEditMenu(anchor: android.view.View) {
        val popup = darkPopupMenu(anchor)
        // ترتيب تطبيقات الكمبيوتر: Undo/Redo | Cut/Copy/Paste | Select | Find | قوائم فرعية مجمّعة | أدوات | Clear
        val m = popup.menu
        m.add(0, 1, 10, R.string.menu_edit_undo)
        m.add(0, 2, 20, R.string.menu_edit_redo)
        m.add(1, 18, 30, android.R.string.cut)
        m.add(1, 19, 40, android.R.string.copy)
        m.add(1, 20, 50, android.R.string.paste)
        m.addSubMenu(1, 100, 60, R.string.menu_group_clipboard).apply {
            add(0, 21, 10, R.string.action_paste_plain)
            add(0, 22, 20, R.string.action_clip_history)
            add(0, 26, 30, R.string.action_copy_markdown)
        }
        m.add(2, 4, 70, R.string.menu_edit_select_all)
        m.add(2, 25, 80, R.string.action_select_line)
        m.add(2, 3, 90, R.string.menu_edit_find)
        m.addSubMenu(3, 101, 100, R.string.menu_group_lines).apply {
            add(0, 7, 10, R.string.menu_edit_duplicate_line)
            add(0, 8, 20, R.string.menu_edit_delete_line)
            add(0, 9, 30, R.string.menu_edit_move_line_up)
            add(0, 10, 40, R.string.menu_edit_move_line_down)
            add(0, 15, 50, R.string.menu_edit_join_line)
            add(0, 14, 60, R.string.menu_edit_sort_lines)
            add(0, 23, 70, R.string.action_copy_line)
            add(0, 24, 80, R.string.action_cut_line)
        }
        m.addSubMenu(3, 102, 110, R.string.menu_group_code).apply {
            add(0, 6, 10, R.string.menu_edit_toggle_comment)
            add(0, 11, 20, R.string.menu_edit_indent)
            add(0, 12, 30, R.string.menu_edit_unindent)
            add(0, 27, 40, R.string.menu_edit_format_document)
            add(0, 13, 50, R.string.menu_edit_insert_snippet)
        }
        m.addSubMenu(3, 103, 120, R.string.menu_group_cleanup).apply {
            add(0, 16, 10, R.string.menu_edit_trim_now)
            add(0, 17, 20, R.string.menu_edit_convert_tabs_now)
        }
        m.add(4, 29, 130, R.string.menu_edit_smart)
        m.add(4, 28, 140, R.string.menu_edit_editor_design)
        m.add(5, 5, 150, R.string.menu_edit_clear_all)
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                27 -> toastChanged(editCode.formatDocument(AppSettings.getTabSize(this)), R.string.document_formatted_toast)
                28 -> EditorThemeDesigner.show(this) { applyEditorDesign() }
                29 -> SmartEditMenu.show(this, editCode)
                1 -> editorController.undo()
                2 -> editorController.redo()
                3 -> toggleFindBar()
                4 -> editCode.selectAll()
                5 -> editCode.setText("")
                6 -> editorController.toggleLineComment()
                7 -> editorController.duplicateCurrentLine()
                8 -> {
                    editorController.deleteCurrentLine()
                    Toast.makeText(this, getString(R.string.line_deleted_toast), Toast.LENGTH_SHORT).show()
                }
                9 -> editorController.moveLineUp()
                10 -> editorController.moveLineDown()
                11 -> editorController.indentSelection()
                12 -> editorController.unindentSelection()
                13 -> showSnippetsDialog()
                14 -> toastChanged(editorController.sortLines(), R.string.lines_sorted_toast)
                15 -> toastChanged(editorController.joinCurrentLine(), R.string.lines_joined_toast)
                16 -> toastChanged(editorController.trimTrailingWhitespaceNow(), R.string.trailing_trimmed_toast)
                17 -> toastChanged(editorController.convertTabsToSpacesNow(AppSettings.getTabSize(this)), R.string.tabs_converted_toast)
                18 -> editorController.cut()
                19 -> editorController.copy()
                20 -> editorController.paste()
                21 -> editorController.pasteAsIs()
                22 -> editorController.showClipboardHistory()
                23 -> editorController.copyLines()
                24 -> editorController.cutLines()
                25 -> editorController.selectLine()
                26 -> editorController.copyAsMarkdown()
            }
            true
        }
        popup.show()
    }

    /** رسالة سريعة موحَّدة لأفعال Edit الفورية: [changed] يحدّد أي رسالة تُعرَض (نجاح أم "لا تغييرات"). */
    private fun toastChanged(changed: Boolean, successMessage: Int) {
        val message = if (changed) successMessage else R.string.no_changes_toast
        Toast.makeText(this, getString(message), Toast.LENGTH_SHORT).show()
    }

    /**
     * يعرض قائمة مقتطفات لغة الحاويات في Rin ([RinSnippets.all])، ويُدرج المقتطف المختار عند
     * المؤشر مع ترك المؤشر داخل جسم الحاوية مباشرة (انظر [RinCodeEditorController.insertSnippetAtCursor]).
     */
    private fun showSnippetsDialog() {
        val snippets = RinSnippets.all
        val titles = snippets.map { it.title }.toTypedArray()
        val themedContext = ContextThemeWrapper(this, MaterialR.style.ThemeOverlay_MaterialComponents_Dark)
        AlertDialog.Builder(themedContext)
            .setTitle(R.string.snippets_dialog_title)
            .setItems(titles) { dialog, which ->
                editorController.insertSnippetAtCursor(snippets[which].template)
                dialog.dismiss()
            }
            .setNegativeButton(R.string.go_to_line_cancel) { dialog, _ -> dialog.dismiss() }
            .show()
    }

    private fun showViewMenu(anchor: android.view.View) {
        val popup = darkPopupMenu(anchor)
        // ترتيب تطبيقات الكمبيوتر: اللوحات | التنقّل | التكبير | العرض | الطيّ | السجلّ | الإعدادات
        val m = popup.menu
        m.add(0, 13, 5, R.string.menu_view_command_palette)
        m.add(0, 12, 10, R.string.menu_view_explorer)
        m.add(0, 6, 20, R.string.menu_view_outline)
        m.add(1, 5, 30, R.string.menu_view_go_to_line)
        m.add(2, 1, 40, R.string.menu_view_zoom_in)
        m.add(2, 2, 50, R.string.menu_view_zoom_out)
        m.add(3, 3, 60, R.string.menu_view_toggle_lines)
        m.add(3, 10, 70, R.string.menu_view_toggle_whitespace)
        m.addSubMenu(4, 100, 80, R.string.menu_group_fold).apply {
            add(0, 7, 10, R.string.menu_view_fold_current)
            add(0, 8, 20, R.string.menu_view_fold_all)
            add(0, 9, 30, R.string.menu_view_unfold_all)
        }
        m.add(5, 4, 90, R.string.menu_view_clear_console)
        m.add(6, 11, 100, R.string.menu_view_settings)
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                1 -> changeEditorFontSize(1f)
                2 -> changeEditorFontSize(-1f)
                3 -> toggleLineNumbers()
                4 -> RinJobScheduler.clear()
                5 -> showGoToLineDialog()
                6 -> showOutlineDialog()
                7 -> editCode.foldCurrentLevel()
                8 -> editCode.foldAll()
                9 -> editCode.unfoldAll()
                10 -> toggleWhitespace()
                11 -> startActivity(android.content.Intent(this, SettingsActivity::class.java))
                12 -> openExplorerDrawer(preferOutlineTab = false)
                13 -> showCommandPalette()
            }
            true
        }
        popup.show()
    }

    /**
     * يعرض "بنية الملف": كل حاويات/أقسام Rin (@container، Section، Translations...) مع رقم
     * سطرها وعمق تعشيشها، والنقر على أي عنصر يقفز إليه مباشرة عبر
     * [RinCodeEditorController.goToLine] — تنقّل أسرع من التمرير اليدوي في الملفات الطويلة.
     *
     * كانت هذه الشجرة تُعرَض سابقاً داخل [AlertDialog] منفصل قائم بذاته. الآن تُعرَض داخل تبويب
     * "البنية" في درج "مستكشف المشروع" المدمج في المحرر نفسه (انظر [openExplorerDrawer]،
     * [refreshExplorerOutline]) بدل نافذة منبثقة منفصلة، فيبقى المستخدم داخل سياق المحرر دائماً.
     */
    private fun showOutlineDialog() {
        openExplorerDrawer(preferOutlineTab = true)
    }

    private fun showRunMenu(anchor: android.view.View) {
        val popup = darkPopupMenu(anchor)
        // ترتيب تطبيقات الكمبيوتر: Run | المعاينة | الفحص
        val m = popup.menu
        m.add(0, 1, 10, R.string.menu_run_run)
        if (currentProject?.let { HtmlRunActivity.isHtmlProject(it) } == true) {
            m.add(0, 5, 20, R.string.menu_run_html_page)
        }
        m.add(1, 3, 30, R.string.menu_run_live_panel)
        m.add(1, 7, 40, R.string.menu_run_live_fullscreen)
        // شاشة to2b الخاصة (Run Live Preview) — تظهر فقط حين يستعمل الملف مكتبة to2b
        if (To2bLive.usesTo2b(editCode.text.toString())) m.add(1, 8, 45, R.string.menu_run_to2b_live)
        // شاشة 3d الخاصة (3d Live) — تظهر فقط حين يستعمل الملف مكتبة 3d
        if (D3Live.usesD3(editCode.text.toString())) m.add(1, 9, 46, R.string.menu_run_3d_live)
        // معاينة المشروع (HTML أو Rin) في متصفح الجهاز على http://localhost:7700/
        if (currentProject != null) m.add(1, 6, 50, R.string.menu_run_open_localhost)
        m.addSubMenu(2, 100, 60, R.string.menu_group_check).apply {
            add(0, 2, 10, R.string.menu_run_check_brackets)
            add(0, 4, 20, R.string.menu_run_check_tags)
        }
        popup.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                1 -> runProgram()
                2 -> checkBrackets()
                3 -> openLivePreviewManually()
                7 -> openLivePreviewFullscreenManually()
                8 -> openTo2bLive()
                9 -> openD3Live()
                4 -> checkContainerTags()
                5 -> runAsHtmlPage()
                6 -> openOnLocalhost()
            }
            true
        }
        popup.show()
    }

    /**
     * Run: ملف حاوية الويب (يبدأ بتوقيع `//! rin:container web`، انظر [RinContainerFile]) داخل مشروع فيه
     * index.html يفتح الصفحة مربوطةً به؛ كذلك index.html / style.css، وmain.rin داخل مشروع من نوع HTML.
     * أي ملف .rin آخر — حتى لو سُمّي container.rin بلا توقيع — يعمل كبرنامج Rin عادي في الـ terminal.
     * يعيد true إن تولّى التشغيل.
     */
    private fun runHtmlProjectIfApplicable(): Boolean {
        val project = currentProject ?: return false
        val file = currentProjectFile
        val name = file?.name?.lowercase()
        if (RinContainerFile.parseHeader(editCode.text.toString()) != null &&
            file != null && HtmlRunActivity.isHtmlProject(project)) {
            return openHtmlPage(logicFile = file.relPath)
        }
        val isWebType = project.type == ProjectType.HTML || project.type == ProjectType.HTML_JS
        val isHtmlSide = name == HtmlRunActivity.ENTRY_HTML || name == "style.css" ||
            (isWebType && (name == null || name == "main.rin" || name.endsWith(".js")))
        if (!isHtmlSide) return false
        return openHtmlPage(logicFile = null)
    }

    /**
     * يفتح index.html في [HtmlRunActivity] مربوطاً بملف منطق Rin: [logicFile] (مسار نسبي) إن مُرِّر،
     * وإلا ما يحدده index.html نفسه (<link rel="rin" href="..."> أو <meta name="rin" content="...">)،
     * وإلا container.rin ثم main.rin. من قائمة التشغيل: «تشغيل كصفحة HTML» يمرّر الملف .rin المفتوح حالياً.
     */
    private fun openHtmlPage(logicFile: String?): Boolean {
        val project = currentProject ?: return false
        if (!HtmlRunActivity.isHtmlProject(project)) {
            Toast.makeText(this, getString(R.string.html_run_no_index), Toast.LENGTH_SHORT).show()
            return false
        }
        if (hasSaveTarget()) saveSilently()
        HtmlRunActivity.start(this, project.name, logicFile)
        return true
    }

    /** «فتح على localhost:7700»: يحفظ الملف الحالي ثم يفتح المشروع في المتصفح عبر [RinLocalServer]. */
    private fun openOnLocalhost() {
        val project = currentProject ?: return
        if (hasSaveTarget()) saveSilently()
        RinLocalServer.openInBrowser(this, project.name)
    }

    /** «تشغيل كصفحة HTML» من قائمة Run: يستعمل الملف .rin المفتوح كملف المنطق (أي اسم، لا container.rin فقط). */
    private fun runAsHtmlPage() {
        val file = currentProjectFile
        val logic = file?.takeIf { it.name.endsWith(".rin", ignoreCase = true) && !it.name.endsWith(".og.rin", ignoreCase = true) }
            ?.relPath
        openHtmlPage(logic)
    }

    /** Run على ملف .md/.pdf/.ts…: يفتح المعاينة الحيّة (lib/previewkit) بدل تشغيل برنامج Rin. */
    private fun openFilePreviewIfApplicable(): Boolean {
        val file = currentProjectFile ?: return false
        if (!FilePreviewActivity.isPreviewable(file.name)) return false
        if (hasSaveTarget()) saveSilently()
        val project = currentProject ?: return false
        FilePreviewActivity.start(this, project.name, file.relPath)
        return true
    }

    /** Panda: «تطبيق لينكس» للبناء فقط (لا تشغيل)، و«تطبيق طرفية» يُشغَّل في الطرفية بـ panda run. */
    private fun runPandaProjectIfApplicable(): Boolean {
        val p = currentProject ?: return false
        when (p.type) {
            ProjectType.LINUX_APP -> {
                Toast.makeText(this, getString(R.string.linux_run_blocked), Toast.LENGTH_LONG).show()
                return true
            }
            ProjectType.TERMINAL_APP -> {
                startActivity(android.content.Intent(this, LinuxTerminalActivity::class.java)
                    .putExtra(LinuxTerminalActivity.EXTRA_INITIAL_LINE, "panda run \"${p.name}\""))
                return true
            }
            else -> return false
        }
    }

    private fun runProgram() {
        if (runPandaProjectIfApplicable()) return
        if (openFilePreviewIfApplicable()) return
        if (runHtmlProjectIfApplicable()) return
        val source = editCode.text.toString()
        // واجهة بصيغة الوسوم (<Column#root> …): لا تُشغَّل بمفسّر Rin العادي (كان يفشل بـ E0011 unexpected
        // character عند أول وسم/حرف عربي) — تُعرَض مباشرة في المعاينة الحية التي توسّع الوسوم ثم تشغّل Rin.
        if (IndsinViewTracer.isTagSyntax(source)) {
            if (AppSettings.isClearConsoleOnRun(this)) { RinJobScheduler.clear(); RinTerminal.clear() }
            showLivePanel(source)
            return
        }
        if (AppSettings.isClearConsoleOnRun(this)) { RinJobScheduler.clear(); RinTerminal.clear() }
        val job = RinJobScheduler.submit(source)
        if (job == null) {
            Toast.makeText(this, getString(R.string.job_queue_full_toast), Toast.LENGTH_SHORT).show()
            return
        }
        // تشغيل صريح من المستخدم: أظهِر الـ terminal ليرى المخرجات ويجيب عن input() فيه.
        showConsoleTab(terminal = true)
        if (AppSettings.isAutoOpenOutput(this)) startActivity(OutputActivity.intent(this, job.number))

        // لا نشغّل الأنبوب فعلياً هنا (ذلك يحدث داخل شاشة RinFlow نفسها عبر محرّك Flow الأصلي)؛
        // فقط نتحقّق بسرعة (مسح ساكن) هل يحتوي الكود على أي مفهوم أنابيب — كتلة @container.pipe أو
        // سلسلة `|>` أو reckon — لنعرض خيار الانتقال إليها.
        if (RinPipeScanner.hasPipes(source)) {
            com.google.android.material.snackbar.Snackbar
                .make(rvJobs, getString(R.string.rinflow_detected_snackbar), com.google.android.material.snackbar.Snackbar.LENGTH_LONG)
                .setAction(getString(R.string.rinflow_open_action)) { openPipeline() }
                .setActionTextColor(ContextCompat.getColor(this, R.color.rin_accent))
                .show()
        }

        // وبالمثل: أي @view/@loop root حقيقي في الكود يفتح شاشة "المعاينة الحية" مباشرةً —
        // كل تشغيل (Run) هو إعادة تنفيذ كاملة عمداً (تماماً كبطاقة عمل جديدة في قائمة RinJobScheduler)،
        // بينما التعديلات اللاحقة أثناء الكتابة تُحدَّث حيّاً عبر IndsinPreviewManager.pushLiveEdit
        // دون فقدان حالة Warp (كعدّاد ضُغط عليه).
        if (IndsinViewTracer.containsView(source)) {
            showLivePanel(source)
        }
    }

    /** يسجّل مشروع/ملف المحرر الحاليين كهدف «فتح في المتصفح» (تقرؤه [IndsinPreviewActivity] أيضاً). */
    private fun rememberBrowserTarget() {
        IndsinPreviewManager.browserProjectDir = currentProject?.dir
        IndsinPreviewManager.browserPage = currentProjectFile?.relPath ?: currentProjectFile?.name
    }

    /**
     * «فتح في المتصفح»: خادم محلي بنفس محرّك المعاينة الحية يخدم المشروع كاملاً، فيعمل اللمس والإدخال والتنقّل والوسائط فعلاً
     * في متصفح الجهاز، وتظهر كتابتك فيه لحظياً قبل الحفظ.
     */
    private fun openLiveInBrowser() {
        val source = editCode.text.toString()
        if (!IndsinViewTracer.containsView(source)) {
            Toast.makeText(this, getString(R.string.indsin_no_view_toast), Toast.LENGTH_SHORT).show()
            return
        }
        if (hasSaveTarget()) saveSilently()
        rememberBrowserTarget()
        IndsinLiveServer.openInBrowser(
            this, currentProject?.dir,
            currentProjectFile?.relPath ?: currentProjectFile?.name ?: "main.rin", source
        )
    }

    /** يُظهر المعاينة الحية بجانب المحرر ويبدأ جلسة جديدة بالكود الحالي (الكتابة بعدها تُحدّثها لحظياً). */
    private fun showLivePanel(source: String) {
        rememberBrowserTarget()
        if (hasSaveTarget()) saveSilently()
        livePanel.show(source, currentProjectFile?.name ?: "main.rin")
        // أخفِ لوحة المفاتيح؟ لا — المطلوب أن يواصل المستخدم الكتابة ويرى الأثر فوراً.
    }

    /** زر «ملء الشاشة» في اللوحة: ينقل الجلسة الحيّة نفسها إلى IndsinPreviewActivity دون فقدان حالة Warp. */
    private fun openLivePreviewFullscreen() {
        rememberBrowserTarget()
        val source = editCode.text.toString()
        livePanel.hide(stopSession = false)
        val intent = android.content.Intent(this, IndsinPreviewActivity::class.java)
        intent.putExtra(IndsinPreviewActivity.EXTRA_CODE, source)
        intent.putExtra(IndsinPreviewActivity.EXTRA_FILE_NAME, currentProjectFile?.name ?: "main.rin")
        intent.addFlags(android.content.Intent.FLAG_ACTIVITY_SINGLE_TOP)
        startActivity(intent)
        // ملاحظة: panelVisible يُعاد true كي تعود اللوحة تلقائياً عند الرجوع (انظر onResume → livePanel.resume()).
        IndsinPreviewManager.panelVisible = true
    }

    /** يفتح المعاينة الحية ويبدأ/يعيد تشغيل جلستها بالكود الحالي للمحرر. */
    private fun openLivePreview(source: String) {
        rememberBrowserTarget()
        // نترك IndsinPreviewActivity نفسها تستدعي IndsinPreviewManager.start() (في onCreate أو
        // onNewIntent حسب الحال) — فهي التي تعرف عرض الجهاز (rootWidth) الحالي المختار هناك؛
        // استدعاؤه هنا أيضاً كان سيعيد التشغيل مرتين بلا داعٍ.
        val intent = android.content.Intent(this, IndsinPreviewActivity::class.java)
        intent.putExtra(IndsinPreviewActivity.EXTRA_CODE, source)
        intent.putExtra(IndsinPreviewActivity.EXTRA_FILE_NAME, currentProjectFile?.name ?: "main.rin")
        intent.addFlags(android.content.Intent.FLAG_ACTIVITY_SINGLE_TOP)
        startActivity(intent)
    }

    /** فتح يدوي من قائمة التشغيل (زر "معاينة حية"): يتحقق من وجود @view أو @loop root. */
    /** شاشة to2b Live الخاصة: تشغّل الملف الحالي وتعرض عوالمه (tb_live) بالرسم الأصلي. */
    /** شاشة 3d Live الخاصة: تشغّل الملف الحالي وتعرض مشاهده (كتل @make / d3_*) بالرسم الأصلي. */
    private fun openD3Live() {
        val source = editCode.text.toString()
        if (!D3Live.usesD3(source)) return
        D3LiveActivity.start(this, source, currentProjectFile?.name?.let { "3d · $it" })
    }

    private fun openTo2bLive() {
        val source = editCode.text.toString()
        if (!To2bLive.usesTo2b(source)) return
        To2bLiveActivity.start(this, source, currentProjectFile?.name?.let { "to2b · $it" })
    }

    private fun openLivePreviewManually() {
        val source = editCode.text.toString()
        if (!IndsinViewTracer.containsView(source) && D3Live.usesD3(source)) { openD3Live(); return }
        if (!IndsinViewTracer.containsView(source) && To2bLive.usesTo2b(source)) { openTo2bLive(); return }
        if (!IndsinViewTracer.containsView(source)) {
            Toast.makeText(this, getString(R.string.indsin_no_view_toast), Toast.LENGTH_SHORT).show()
            return
        }
        // زر الإظهار/الإخفاء: إن كانت اللوحة ظاهرة يُغلقها، وإلا يفتحها بجلسة جديدة.
        if (livePanel.isShown) livePanel.hide() else showLivePanel(source)
    }

    /** فتح يدوي للشاشة الكاملة المنفصلة (القديمة) من قائمة التشغيل. */
    private fun openLivePreviewFullscreenManually() {
        rememberBrowserTarget()
        val source = editCode.text.toString()
        if (!IndsinViewTracer.containsView(source) && D3Live.usesD3(source)) { openD3Live(); return }
        if (!IndsinViewTracer.containsView(source) && To2bLive.usesTo2b(source)) { openTo2bLive(); return }
        if (!IndsinViewTracer.containsView(source)) {
            Toast.makeText(this, getString(R.string.indsin_no_view_toast), Toast.LENGTH_SHORT).show()
            return
        }
        // نفس عقد openLivePreviewFullscreen: إن كانت اللوحة ظاهرة تعود عند الرجوع (الجلسة نفسها حيّة)،
        // وإلا تبقى جلسة بلا لوحة ولا مستمع تستقبل كل ضغطة مفتاح إلى الأبد.
        val wasShown = livePanel.isShown
        livePanel.hide(stopSession = false)
        IndsinPreviewManager.panelVisible = wasShown
        openLivePreview(source)
    }

    private fun openPipeline() {
        val source = editCode.text.toString()
        val intent = android.content.Intent(this, PipelineRunnerActivity::class.java)
        intent.putExtra(PipelineRunnerActivity.EXTRA_CODE, source)
        startActivity(intent)
    }

    private fun newFile() {
        loadIntoEditor("")
        currentUri = null
        currentProjectFile = null
        currentProjectLibrary = null
        txtFileName.text = getString(R.string.new_file_name)
        editorController.setLanguage("rin")
        Toast.makeText(this, getString(R.string.new_file_toast), Toast.LENGTH_SHORT).show()
    }

    private fun saveFile() {
        if (!hasSaveTarget()) { createDocumentLauncher.launch(suggestedFileName()); return }
        saveSilently()
    }

    /** يحفظ إلى الوجهة المعروفة الحالية (ملف مشروع/مكتبة/URI) بلا حوار SAF. false إن لم توجد وجهة أو فشل الحفظ. */
    private fun saveSilently(): Boolean {
        val projectLibrary = currentProjectLibrary
        val projectFile = currentProjectFile
        val existingUri = currentUri
        return when {
            projectLibrary != null -> saveToProjectLibrary(projectLibrary)
            projectFile != null -> saveToProjectFile(projectFile)
            existingUri != null -> writeToUri(existingUri)
            else -> false
        }
    }

    /** خيارات إضافية لشريط البحث: Enter = التالي، والنقر على عدّاد «N/M» يفتح قائمة (كلمة كاملة، كل النتائج، بحث في المشروع، السجل). */
    private fun setupFindExtras(btnNext: Button, btnCase: ImageButton) {
        txtFind.imeOptions = android.view.inputmethod.EditorInfo.IME_ACTION_SEARCH
        txtFind.setOnEditorActionListener { _, _, _ ->
            SearchHistory.add(this, FIND_HISTORY_KEY, txtFind.text.toString())
            btnNext.performClick()
            true
        }
        txtFindCount.isClickable = true
        txtFindCount.setOnClickListener { showFindOptionsMenu(it, btnCase) }
    }

    private fun showFindOptionsMenu(anchor: View, btnCase: ImageButton) {
        val c = editorController
        val pm = android.widget.PopupMenu(this, anchor)
        pm.menu.add(0, 1, 0, R.string.find_opt_case).apply { isCheckable = true; isChecked = c.caseSensitiveSearch }
        pm.menu.add(0, 2, 1, R.string.find_opt_word).apply { isCheckable = true; isChecked = c.wholeWordSearch }
        pm.menu.add(0, 3, 2, R.string.find_opt_regex).apply { isCheckable = true; isChecked = c.regexSearch }
        pm.menu.add(0, 4, 3, R.string.find_opt_list)
        pm.menu.add(0, 5, 4, R.string.find_opt_project)
        pm.menu.add(0, 6, 5, R.string.find_opt_history)
        pm.setOnMenuItemClickListener { item ->
            when (item.itemId) {
                1 -> c.caseSensitiveSearch = !c.caseSensitiveSearch
                2 -> c.wholeWordSearch = !c.wholeWordSearch
                3 -> c.regexSearch = !c.regexSearch
                4 -> showFindAllDialog()
                5 -> searchQueryInProject()
                6 -> showFindHistory()
            }
            if (item.itemId in 1..3) {
                refreshFindModeIndicator(btnCase)
                c.highlightMatches(txtFind.text.toString())
                updateFindCount()
            }
            true
        }
        pm.show()
    }

    /** قائمة بكل مطابقات حقل البحث (سطر + مقتطف مميَّز)؛ النقر ينتقل ويحدّد المطابقة. */
    private fun showFindAllDialog() {
        val q = txtFind.text.toString()
        val list = editorController.matchList(q)
        if (list.isEmpty()) {
            Toast.makeText(this, getString(R.string.find_not_found_toast, q), Toast.LENGTH_SHORT).show()
            return
        }
        val items = list.map { SearchHighlight.line(this, "${it.line}:  ", it) }.toTypedArray()
        AlertDialog.Builder(this)
            .setTitle(getString(R.string.find_list_title, list.size))
            .setItems(items) { _, i -> list[i].let { editorController.goToMatch(it.line, it.col, it.endCol) } }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    private fun showFindHistory() {
        val items = SearchHistory.list(this, FIND_HISTORY_KEY)
        if (items.isEmpty()) {
            Toast.makeText(this, R.string.sr_history_empty, Toast.LENGTH_SHORT).show()
            return
        }
        AlertDialog.Builder(this)
            .setTitle(R.string.sr_history_title)
            .setItems(items.toTypedArray()) { _, i ->
                txtFind.setText(items[i])
                txtFind.setSelection(txtFind.text.length)
            }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    /** يفتح شاشة الملفات على بحث المحتوى في المشروع كله بنفس نص الحقل وخياراته. */
    private fun searchQueryInProject() {
        val proj = currentProject
        val q = txtFind.text.toString()
        if (proj == null) {
            Toast.makeText(this, R.string.find_project_none, Toast.LENGTH_SHORT).show()
            return
        }
        if (q.isNotBlank()) SearchHistory.add(this, FIND_HISTORY_KEY, q)
        startActivity(
            android.content.Intent(this, FilesActivity::class.java)
                .putExtra(FilesActivity.EXTRA_PROJECT_NAME, proj.name)
                .putExtra(FilesActivity.EXTRA_SEARCH_QUERY, q)
                .putExtra(FilesActivity.EXTRA_SEARCH_CASE, editorController.caseSensitiveSearch)
                .putExtra(FilesActivity.EXTRA_SEARCH_WORD, editorController.wholeWordSearch)
                .putExtra(FilesActivity.EXTRA_SEARCH_REGEX, editorController.regexSearch)
        )
    }

    private fun toggleFindBar() {
        val showing = findBar.visibility != android.view.View.VISIBLE
        findBar.visibility = if (showing) android.view.View.VISIBLE else android.view.View.GONE
        if (showing) {
            // تحديد قصير على سطر واحد يصبح نص البحث مباشرة (كما في محررات الكمبيوتر).
            val (s0, e0) = editorController.selectionOffsets()
            val a = minOf(s0, e0)
            val b = maxOf(s0, e0)
            val doc = editCode.text.toString()
            if (b > a && b - a <= 100 && b <= doc.length) {
                val sel = doc.substring(a, b)
                if (!sel.contains('\n')) {
                    txtFind.setText(sel)
                    txtFind.selectAll()
                }
            }
        }
        if (!showing) editorController.clearMatchHighlights()
    }

    /** يحدّث شارة "N/M" بجانب حقل البحث حسب مطابقات النص الحالي وموضع المؤشر. */
    private fun updateFindCount() {
        val (current, total) = editorController.matchInfo(txtFind.text.toString())
        txtFindCount.text = if (total == 0) getString(R.string.find_count_none)
        else getString(R.string.find_count_format, current, total)
    }

    /** النافذة الحالية لسؤال إدخال Rin (إن وُجدت)، لإغلاقها بهدوء عند إغلاق الـ Activity. */
    private var rinInputDialog: AlertDialog? = null

    /**
     * الإدخال يحدث داخل الـ terminal (سطر الإدخال أسفل المخرجات) بدل النافذة المنبثقة. تبقى النافذة
     * احتياطاً فقط حين يكون الكونسول مخفياً بالكامل (إعداد "إظهار الطرفية" معطّل أو تخطيط التركيز).
     */
    private val rinInputPresenter: RinInputPresenter = { prompt, deliver ->
        if (isConsoleVisible()) {
            showConsoleTab(terminal = true)
            rinTerminal.beginProgramInput(prompt, deliver)
        } else {
            showRinInputDialog(prompt, deliver)
        }
    }

    private fun isConsoleVisible(): Boolean =
        AppSettings.isShowConsole(this) && AppSettings.getEditorLayout(this) != AppSettings.LAYOUT_FOCUS

    /** يربط الـ terminal بالمحرر: أمر run، تنفيذ شيفرة Rin من سطر الأوامر، والتبويبان. */
    private fun setupTerminal() {
        rinTerminal.onRunRequested = { runProgram() }
        rinTerminal.onPickBackground = { terminalBackgroundLauncher.launch(arrayOf("image/*")) }
        // أوامر سطر الـ terminal تُنفَّذ كتشغيل REPL: بلا ترويسة run#N، وتُحفَظ تصريحاتها في الجلسة عند النجاح فقط.
        rinTerminal.onExecuteRequested = { source, onSuccess ->
            RinJobScheduler.submit(source, repl = true) { status ->
                if (status == JobStatus.SUCCESS) onSuccess()
            } != null
        }
        // النقر على سطر [Error line N] في الـ terminal (أو أمر goto N) ينقل المحرر إلى ذلك السطر.
        rinTerminal.onGoToLine = { line -> editorController.goToLine(line) }
        tabTerminal.setOnClickListener { consoleCollapsed = false; showConsoleTab(terminal = true) }
        tabRuns.setOnClickListener { consoleCollapsed = false; showConsoleTab(terminal = false) }
        findViewById<View>(R.id.btnCollapseConsole).setOnClickListener { setConsoleCollapsed(!consoleCollapsed) }
        btnCopyTerminal.setOnClickListener { rinTerminal.copyTranscript() }
        showConsoleTab(RinTerminal.terminalTabSelected)
    }

    /** يبدّل ذيل المحرر بين Terminal وقائمة Runs ويحدّث شكل التبويبين وزرّي النسخ/المسح. */
    /** الكونسول مطويّ بزر السهم في رأسه: يبقى الرأس ظاهراً وتختفي المخرجات ليأخذ المحرر المساحة كلها. */
    private var consoleCollapsed = false

    private fun setConsoleCollapsed(collapsed: Boolean) {
        consoleCollapsed = collapsed
        findViewById<View>(R.id.btnCollapseConsole).animate().rotation(if (collapsed) 180f else 0f).setDuration(160).start()
        showConsoleTab(RinTerminal.terminalTabSelected)
    }

    private fun showConsoleTab(terminal: Boolean) {
        RinTerminal.terminalTabSelected = terminal
        val console = isConsoleVisible() && !consoleCollapsed
        rinTerminal.visibility = if (console && terminal) View.VISIBLE else View.GONE
        rvJobs.visibility = if (console && !terminal) View.VISIBLE else View.GONE
        btnCopyTerminal.visibility = if (terminal) View.VISIBLE else View.GONE
        findViewById<Button>(R.id.btnClearConsole).text = getString(if (terminal) R.string.terminal_clear else R.string.action_clear_console)
        styleTab(tabTerminal, terminal)
        styleTab(tabRuns, !terminal)
    }

    private fun styleTab(tab: TextView, active: Boolean) {
        tab.setTextColor(ContextCompat.getColor(this, if (active) R.color.rin_accent else R.color.rin_editor_hint))
        tab.background = if (active) android.graphics.drawable.GradientDrawable().apply {
            cornerRadius = 8f * resources.displayMetrics.density
            setColor(ContextCompat.getColor(this@MainActivity, R.color.rin_accent))
            alpha = 36
        } else null
    }

    /**
     * يعرض سؤال إدخال صادراً من برنامج Rin قيد التشغيل. [deliver] تُستدعى بالنص عند "موافق"،
     * وبـ null عند الإلغاء (زر إلغاء / Back / لمس خارج النافذة) فيُوقَف البرنامج بخطأ واضح.
     */
    private fun showRinInputDialog(prompt: String, deliver: (String?) -> Unit) {
        if (isFinishing || isDestroyed) return
        rinInputDialog?.dismiss()
        val field = EditText(this).apply {
            inputType = android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            imeOptions = android.view.inputmethod.EditorInfo.IME_ACTION_DONE
            setSingleLine(true)
            hint = getString(R.string.rin_input_hint)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.rin_on_toolbar))
            setHintTextColor(ContextCompat.getColor(this@MainActivity, R.color.rin_editor_hint))
            setPadding(48, 24, 48, 24)
        }
        val themedContext = ContextThemeWrapper(this, MaterialR.style.ThemeOverlay_MaterialComponents_Dark)
        val dialog = AlertDialog.Builder(themedContext)
            .setTitle(R.string.rin_input_title)
            .setMessage(prompt.ifBlank { getString(R.string.rin_input_default_prompt) })
            .setView(field)
            .setCancelable(true)
            .setPositiveButton(android.R.string.ok) { d, _ ->
                deliver(field.text.toString())
                d.dismiss()
            }
            .setNegativeButton(android.R.string.cancel) { _, _ -> deliver(null) }
            .setOnCancelListener { deliver(null) }
            .create()
        field.setOnEditorActionListener { _, actionId, _ ->
            if (actionId == android.view.inputmethod.EditorInfo.IME_ACTION_DONE) {
                dialog.getButton(AlertDialog.BUTTON_POSITIVE)?.performClick()
                true
            } else false
        }
        dialog.setCanceledOnTouchOutside(false)
        dialog.window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE)
        rinInputDialog = dialog
        dialog.show()
        field.requestFocus()
    }

    /** يفتح حواراً بسيطاً لإدخال رقم سطر والقفز إليه مباشرة، مع تمرير المحرر لإظهاره. */
    private fun showGoToLineDialog() {
        val input = EditText(this).apply {
            inputType = android.text.InputType.TYPE_CLASS_NUMBER
            hint = getString(R.string.go_to_line_hint)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.rin_on_toolbar))
            setHintTextColor(ContextCompat.getColor(this@MainActivity, R.color.rin_editor_hint))
            setPadding(48, 24, 48, 24)
        }
        val themedContext = ContextThemeWrapper(this, MaterialR.style.ThemeOverlay_MaterialComponents_Dark)
        AlertDialog.Builder(themedContext)
            .setTitle(R.string.go_to_line_title)
            .setView(input)
            .setPositiveButton(R.string.go_to_line_action) { dialog, _ ->
                val line = input.text.toString().toIntOrNull()
                if (line == null) {
                    Toast.makeText(this, getString(R.string.go_to_line_invalid_toast), Toast.LENGTH_SHORT).show()
                } else {
                    editorController.goToLine(line)
                }
                dialog.dismiss()
            }
            .setNegativeButton(R.string.go_to_line_cancel) { dialog, _ -> dialog.dismiss() }
            .show()
    }

    /** يتحقق من توازن الأقواس في كامل الكود، ويعرض النتيجة كرسالة سريعة. */
    private fun checkBrackets() {
        val problemLine = editorController.checkBracketBalance()
        if (problemLine == null) {
            Toast.makeText(this, getString(R.string.brackets_balanced_toast), Toast.LENGTH_SHORT).show()
        } else {
            Toast.makeText(this, getString(R.string.brackets_unbalanced_toast, problemLine), Toast.LENGTH_LONG).show()
            editorController.goToLine(problemLine)
        }
    }

    /**
     * يتحقق من توازن وسوم لغة الحاويات في Rin (`@container=x ... .end/container`, `Section`,
     * `Translations`, `@view.*`, `@theme`...)، تماماً كـ [checkBrackets] لكن للوسوم النصية بدل
     * الأقواس — مفيد خاصة في ملفات @container.doc/@container.pipe الطويلة متعددة المستويات.
     */
    private fun checkContainerTags() {
        val problemLine = editorController.checkTagBalance()
        if (problemLine == null) {
            Toast.makeText(this, getString(R.string.tags_balanced_toast), Toast.LENGTH_SHORT).show()
        } else {
            Toast.makeText(this, getString(R.string.tags_unbalanced_toast, problemLine), Toast.LENGTH_LONG).show()
            editorController.goToLine(problemLine)
        }
    }

    private var lineNumbersVisible = true

    /** يقرأ إعدادات المحرر المحفوظة من شاشة "الإعدادات" (حجم الخط، أرقام الأسطر) ويطبّقها فور فتح المحرر. */
    private fun applyStoredEditorSettings() {
        val savedSp = AppSettings.getEditorFontSizeSp(this)
        editCode.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, savedSp)
        txtLineNumbers.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, savedSp)

        lineNumbersVisible = AppSettings.getShowLineNumbers(this)
        txtLineNumbers.visibility = if (lineNumbersVisible) android.view.View.VISIBLE else android.view.View.GONE

        applyInterfaceSettings()
    }

    private var gutterDefaultBackground: android.graphics.drawable.Drawable? = null

    /** يطبّق ثيم التصميم (ألوان الكود/الخلفية/دليل الصفحة) على المحرر وعمود أرقام الأسطر المجاور. */
    private fun applyEditorDesign() {
        if (gutterDefaultBackground == null) gutterDefaultBackground = txtLineNumbers.background
        editCode.onSurfaceChanged = { bg ->
            if (bg != null) txtLineNumbers.setBackgroundColor(bg) else txtLineNumbers.background = gutterDefaultBackground
        }
        editCode.refreshTheme()
    }

    /** شريط الأدوات، الكونسول، تخطيط المحرر، وإبقاء الشاشة مضاءة — كلها من شاشة الإعدادات. */
    private fun applyInterfaceSettings() {
        // "شريط الأدوات" = صف الهوية (شعار/اسم الملف/اختصارات) فقط. صف القوائم File/Edit/View/Run يبقى دائمًا
        // كي لا يفقد المستخدم الحفظ والتشغيل حين يُخفي الشريط.
        val header = if (AppSettings.isShowToolbar(this)) View.VISIBLE else View.GONE
        findViewById<View>(R.id.editorHeaderRow).visibility = header
        findViewById<View>(R.id.editorHeaderDivider).visibility = header

        // قياسي: محرر 3 : كونسول 2 — مضغوط: 4 : 1 — تركيز: بلا كونسول أصلًا (وكذلك إن عُطِّل "إظهار الطرفية").
        val layout = AppSettings.getEditorLayout(this)
        val console = if (AppSettings.isShowConsole(this) && layout != AppSettings.LAYOUT_FOCUS) View.VISIBLE else View.GONE
        for (id in listOf(R.id.editorConsoleDivider, R.id.editorConsoleRoot)) {
            findViewById<View>(id).visibility = console
        }
        // rvJobs و rinTerminal يتشاركان نفس المساحة؛ الظاهر منهما يحدّده التبويب المختار.
        showConsoleTab(RinTerminal.terminalTabSelected)
        val compact = layout == AppSettings.LAYOUT_COMPACT
        setLayoutWeight(R.id.editorSurface, if (compact) 4f else 3f)
        setLayoutWeight(R.id.livePreviewPanel, livePanelWeight(compact))
        setLayoutWeight(R.id.rvJobs, if (compact) 1f else 2f)
        setLayoutWeight(R.id.rinTerminal, if (compact) 1f else 2f)

        if (AppSettings.isKeepScreenOn(this)) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    /** وزن لوحة المعاينة: الأساس حسب نمط المحرر × حجم اللوحة الذي يختاره المستخدم (صغير 0.6 / متوسط 1 / كبير 1.8). */
    private fun livePanelWeight(compact: Boolean): Float {
        val base = if (compact) 4f else 3f
        val factor = when (getSharedPreferences("indsin_prefs", MODE_PRIVATE).getInt("live_size", 1)) {
            0 -> 0.6f
            2 -> 1.8f
            else -> 1f
        }
        return base * factor
    }

    private fun setLayoutWeight(viewId: Int, weight: Float) {
        val view = findViewById<View>(viewId)
        val params = view.layoutParams as LinearLayout.LayoutParams
        if (params.weight != weight) {
            params.weight = weight
            view.layoutParams = params
        }
    }

    private fun toggleWhitespace() {
        AppSettings.setBoolean(this, AppSettings.Key.SHOW_WHITESPACE, !AppSettings.isShowWhitespace(this))
        editCode.invalidate()
    }

    /** يلوّن زر "حساسية الأحرف/regex" بخلفية بارزة عندما يكون أي من الوضعين مفعَّلًا، ليكون
     *  للمستخدم مؤشر بصري دائم على حالة البحث الحالية، لا مجرد Toast يختفي. */
    private fun refreshFindModeIndicator(button: ImageButton) {
        val active = editorController.caseSensitiveSearch || editorController.regexSearch || editorController.wholeWordSearch
        button.setBackgroundResource(if (active) R.drawable.bg_icon_btn_accent else R.drawable.bg_toolbar_btn_ghost)
    }

    /** يحدّث شريط الحالة الرفيع أسفل المحرر: موضع المؤشر، طول التحديد إن وُجد، وعدد أسطر المستند. */
    private fun updateStatusBar() {
        val info = editorController.statusInfo()
        txtCursorPosition.text = if (info.selectedChars > 0) {
            getString(R.string.status_cursor_position_selection, info.line, info.col, info.selectedChars)
        } else {
            getString(R.string.status_cursor_position, info.line, info.col)
        }
        // شريط حالة بأسلوب الكمبيوتر: النوع · الترميز · المسافات/التبويبات · عدد الأسطر. النقر على أي جزء ينتقل لسطر.
        val ext = (currentProjectFile?.name ?: "").substringAfterLast('.', "rin").uppercase().ifEmpty { "RIN" }
        val indent = if (EditorDesign.isIndentWithTabs(this)) "Tabs" else "Spaces"
        txtDocumentInfo.text = "$ext  ·  UTF-8  ·  $indent: ${AppSettings.getTabSize(this)}  ·  " +
            getString(R.string.status_line_count, info.totalLines)
        if (!txtCursorPosition.hasOnClickListeners()) {
            txtCursorPosition.setOnClickListener { showGoToLineDialog() }
            txtDocumentInfo.setOnClickListener { showCommandPalette() }
        }
    }

    private fun toggleLineNumbers() {
        lineNumbersVisible = !lineNumbersVisible
        txtLineNumbers.visibility = if (lineNumbersVisible) android.view.View.VISIBLE else android.view.View.GONE
        AppSettings.setShowLineNumbers(this, lineNumbersVisible)
    }

    private fun changeEditorFontSize(deltaSp: Float) {
        val currentSp = editCode.textSize / resources.displayMetrics.scaledDensity
        val newSp = (currentSp + deltaSp).coerceIn(AppSettings.MIN_FONT_SIZE_SP, AppSettings.MAX_FONT_SIZE_SP)
        editCode.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, newSp)
        txtLineNumbers.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, newSp)
        AppSettings.setEditorFontSizeSp(this, newSp)
    }

    /**
     * يجهّز محتوى المحرر للحفظ: يطبّق تحويلات "تنسيق عند الحفظ" (حسب إعدادات الحفظ الحالية —
     * انظر [AppSettings.saveOptions] و[EditorTextTransforms]) ويحدّث المحرر نفسه إن تغيّر شيء،
     * حتى يرى المستخدم فورًا ما كُتِب فعليًا في الملف بدل فرق صامت بين الشاشة والقرص.
     */
    private fun contentForSave(): String {
        val original = editCode.text.toString()
        // الملف المختوم (#!rin seal) يُعاد ختمه بعد أي تحويل حتى لا ينكسر الختم بمجرد الحفظ من RinStudio
        val transformed = RinShebang.resealIfSealed(EditorTextTransforms.applyOnSave(original, AppSettings.saveOptions(this)))
        if (transformed != original) loadIntoEditor(transformed)
        return transformed
    }

    /** يحفظ محتوى المحرر مباشرة داخل ملف المشروع الحالي (بدون المرور بحوار SAF). يُرجع نجاح العملية. */
    private fun saveToProjectFile(file: RinFile): Boolean {
        return try {
            // نكتب مباشرة إلى مسار الملف الحقيقي (file.file) بدل إعادة بنائه من اسمه المجرّد في
            // جذر المشروع — وإلا كان حفظ ملف داخل مجلد فرعي يُنشئ نسخة جديدة في الجذر (أو، الأسوأ،
            // يستبدل محتوى ملف آخر غير مرتبط يحمل نفس الاسم هناك) بدل تحديث الملف الأصلي مكانه.
            file.file.writeText(contentForSave())
            val updated = RinFile(file.name, file.file, file.file.length(), file.file.lastModified(), file.relPath)
            currentProjectFile = updated
            markClean()
            Toast.makeText(this, getString(R.string.file_saved_toast, updated.name), Toast.LENGTH_SHORT).show()
            true
        } catch (t: Throwable) {
            Toast.makeText(this, "${getString(R.string.file_save_error)}: ${t.message}", Toast.LENGTH_LONG).show()
            false
        }
    }

    /** يحفظ محتوى المحرر مباشرة داخل ملف المكتبة الحالي (lib/ *.og.rin) بدون المرور بحوار SAF. يُرجع نجاح العملية. */
    private fun saveToProjectLibrary(library: RinLibrary): Boolean {
        val project = currentProject ?: return false
        return try {
            val updated = ProjectManager.writeLibrary(project, library, contentForSave())
            currentProjectLibrary = updated
            markClean()
            Toast.makeText(this, getString(R.string.file_saved_toast, updated.name), Toast.LENGTH_SHORT).show()
            true
        } catch (t: Throwable) {
            Toast.makeText(this, "${getString(R.string.file_save_error)}: ${t.message}", Toast.LENGTH_LONG).show()
            false
        }
    }

    private fun suggestedFileName(): String = "program.rin"

    /** يستخرج امتداد الملف (بلا نقطة، بحروف صغيرة) من اسمه، أو "rin" إن لم يوجد امتداد. */
    private fun extensionOf(name: String): String {
        val ext = name.substringAfterLast('.', "")
        return ext.ifEmpty { "rin" }.lowercase()
    }

    private fun openFile(uri: Uri) {
        try {
            contentResolver.openInputStream(uri)?.use { input ->
                BufferedReader(InputStreamReader(input)).use { reader ->
                    val text = reader.readText()
                    loadIntoEditor(text)
                }
            }
            currentUri = uri
            currentProjectFile = null
            currentProjectLibrary = null
            val name = queryDisplayName(uri) ?: uri.lastPathSegment ?: "opened.rin"
            txtFileName.text = name
            editorController.setLanguage(extensionOf(name))
            Toast.makeText(this, getString(R.string.file_opened_toast, name), Toast.LENGTH_SHORT).show()
        } catch (t: Throwable) {
            Toast.makeText(this, "${getString(R.string.file_open_error)}: ${t.message}", Toast.LENGTH_LONG).show()
        }
    }

    private fun writeToUri(uri: Uri): Boolean {
        return try {
            contentResolver.openOutputStream(uri, "wt")?.use { output ->
                OutputStreamWriter(output).use { writer ->
                    writer.write(contentForSave())
                }
            }
            currentUri = uri
            markClean()
            val name = queryDisplayName(uri) ?: uri.lastPathSegment ?: "program.rin"
            txtFileName.text = name
            Toast.makeText(this, getString(R.string.file_saved_toast, name), Toast.LENGTH_SHORT).show()
            true
        } catch (t: Throwable) {
            Toast.makeText(this, "${getString(R.string.file_save_error)}: ${t.message}", Toast.LENGTH_LONG).show()
            false
        }
    }

    private fun queryDisplayName(uri: Uri): String? {
        return try {
            contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst()) {
                    val idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                    if (idx >= 0) cursor.getString(idx) else null
                } else null
            }
        } catch (t: Throwable) {
            null
        }
    }

    override fun onDestroy() {
        // RinJobScheduler (and RinExecutionManager, which wraps it) is a process-wide singleton
        // that outlives this Activity; without this the lambda above would keep the destroyed
        // Activity reachable (and every view it holds) for as long as the process stays alive.
        RinExecutionManager.detach()
        // أغلق نافذة الإدخال بلا إلغاء السؤال: يبقى معلّقاً في RinInputBridge وتعرضه الواجهة التالية.
        rinInputDialog?.dismiss()
        rinInputDialog = null
        RinInputBridge.clearPresenter(rinInputPresenter)
        RinOutputNav.goToLine = null
        RinOutputNav.releaseInput = null
        RinOutputNav.restoreInput = null
        livePanel.release()
        uiHandler.removeCallbacksAndMessages(null)
        super.onDestroy()
    }

    // ---- اختصارات لوحة المفاتيح بأسلوب تطبيقات الكمبيوتر (لوحة بلوتوث/USB أو Chromebook/DeX) ----
    // لا تتعارض مع اختصارات المحرر نفسه (نسخ/قص/لصق/تحديد الكل/تكرار السطر/إكمال)، فتلك يعالجها RinCodeEditorView.
    //   Ctrl+S حفظ · Ctrl+N جديد · Ctrl+O فتح · Ctrl+F بحث · Ctrl+B المستكشف · Ctrl+` الـ terminal
    //   Ctrl+Shift+P لوحة الأوامر · Ctrl+Shift+O المشاريع · Ctrl+G انتقال لسطر · F5 / Ctrl+Enter تشغيل · Esc إغلاق البحث/الدرج

    // ---- لوحة الأوامر (Command Palette) بأسلوب VS Code: ابحث بالاسم ونفّذ أي أمر من أي قائمة ----

    private class PaletteCommand(val title: String, val shortcut: String, val action: () -> Unit)

    private fun paletteCommands(): List<PaletteCommand> {
        fun c(res: Int, shortcut: String = "", action: () -> Unit) = PaletteCommand(getString(res), shortcut, action)
        val list = mutableListOf(
            // File
            c(R.string.menu_file_new, "Ctrl+N") { newFile() },
            c(R.string.menu_file_open, "Ctrl+O") { openDocumentLauncher.launch(arrayOf("text/plain", "application/octet-stream", "*/*")) },
            c(R.string.menu_file_save, "Ctrl+S") { saveFile() },
            c(R.string.menu_file_projects, "Ctrl+Shift+O") { startActivity(android.content.Intent(this, ProjectsActivity::class.java)) },
            c(R.string.menu_file_libraries) { openLibrariesScreen() },
            c(R.string.menu_file_exit) { leaveEditor() },
            // Edit
            c(R.string.menu_edit_undo, "Ctrl+Z") { editorController.undo() },
            c(R.string.menu_edit_redo, "Ctrl+Y") { editorController.redo() },
            c(R.string.menu_edit_find, "Ctrl+F") { if (findBar.visibility != View.VISIBLE) toggleFindBar() },
            c(R.string.menu_edit_select_all, "Ctrl+A") { editCode.selectAll() },
            c(R.string.menu_edit_toggle_comment) { editorController.toggleLineComment() },
            c(R.string.menu_edit_duplicate_line, "Ctrl+D") { editorController.duplicateCurrentLine() },
            c(R.string.menu_edit_delete_line) { editorController.deleteCurrentLine() },
            c(R.string.menu_edit_move_line_up) { editorController.moveLineUp() },
            c(R.string.menu_edit_move_line_down) { editorController.moveLineDown() },
            c(R.string.menu_edit_indent) { editorController.indentSelection() },
            c(R.string.menu_edit_unindent) { editorController.unindentSelection() },
            c(R.string.menu_edit_format_document) { toastChanged(editCode.formatDocument(AppSettings.getTabSize(this)), R.string.document_formatted_toast) },
            c(R.string.menu_edit_sort_lines) { toastChanged(editorController.sortLines(), R.string.lines_sorted_toast) },
            c(R.string.menu_edit_insert_snippet) { showSnippetsDialog() },
            c(R.string.menu_edit_trim_now) { toastChanged(editorController.trimTrailingWhitespaceNow(), R.string.trailing_trimmed_toast) },
            c(R.string.menu_edit_convert_tabs_now) { toastChanged(editorController.convertTabsToSpacesNow(AppSettings.getTabSize(this)), R.string.tabs_converted_toast) },
            c(R.string.menu_edit_insert_header) { toastChanged(editorController.insertShebangHeaderNow(), R.string.header_inserted_toast) },
            c(R.string.menu_edit_seal_file) { toastChanged(editorController.sealFileNow(), R.string.file_sealed_toast) },
            c(R.string.menu_edit_editor_design) { EditorThemeDesigner.show(this) { applyEditorDesign() } },
            // View
            c(R.string.menu_view_explorer, "Ctrl+B") { openExplorerDrawer(preferOutlineTab = false) },
            c(R.string.menu_view_outline) { showOutlineDialog() },
            c(R.string.menu_view_go_to_line, "Ctrl+G") { showGoToLineDialog() },
            c(R.string.menu_view_zoom_in) { changeEditorFontSize(1f) },
            c(R.string.menu_view_zoom_out) { changeEditorFontSize(-1f) },
            c(R.string.menu_view_toggle_lines) { toggleLineNumbers() },
            c(R.string.menu_view_toggle_whitespace) { toggleWhitespace() },
            c(R.string.menu_view_fold_current) { editCode.foldCurrentLevel() },
            c(R.string.menu_view_fold_all) { editCode.foldAll() },
            c(R.string.menu_view_unfold_all) { editCode.unfoldAll() },
            c(R.string.menu_view_clear_console) { RinJobScheduler.clear() },
            c(R.string.menu_view_settings) { startActivity(android.content.Intent(this, SettingsActivity::class.java)) },
            // Run
            c(R.string.menu_run_run, "F5") { runProgram() },
            c(R.string.menu_run_live_panel) { openLivePreviewManually() },
            c(R.string.menu_run_live_fullscreen) { openLivePreviewFullscreenManually() },
            c(R.string.menu_run_check_brackets) { checkBrackets() },
            c(R.string.menu_run_check_tags) { checkContainerTags() }
        )
        if (currentProject != null) list.add(c(R.string.menu_run_open_localhost) { openOnLocalhost() })
        return list
    }

    private fun showCommandPalette() {
        val all = paletteCommands()
        var shown: List<PaletteCommand> = all
        val themedContext = ContextThemeWrapper(this, MaterialR.style.ThemeOverlay_MaterialComponents_Dark)
        val density = resources.displayMetrics.density
        val pad = (16 * density).toInt()
        val search = EditText(themedContext).apply {
            hint = getString(R.string.palette_hint)
            setSingleLine(true)
            imeOptions = android.view.inputmethod.EditorInfo.IME_ACTION_GO
        }
        val list = android.widget.ListView(themedContext)
        fun label(c: PaletteCommand) = if (c.shortcut.isEmpty()) c.title else "${c.title}    ·    ${c.shortcut}"
        val adapter = android.widget.ArrayAdapter(themedContext, android.R.layout.simple_list_item_1, all.map(::label).toMutableList())
        list.adapter = adapter
        val root = LinearLayout(themedContext).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(pad, pad / 2, pad, 0)
            addView(search, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT))
            addView(list, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, (360 * density).toInt()))
        }
        val dialog = AlertDialog.Builder(themedContext).setTitle(R.string.palette_title).setView(root).create()
        fun run(index: Int) {
            val cmd = shown.getOrNull(index) ?: return
            dialog.dismiss()
            cmd.action()
        }
        search.addTextChangedListener(object : android.text.TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
            override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
            override fun afterTextChanged(s: android.text.Editable?) {
                val q = s?.toString()?.trim()?.lowercase().orEmpty()
                shown = if (q.isEmpty()) all else all.filter { (it.title + " " + it.shortcut).lowercase().contains(q) }
                adapter.clear(); adapter.addAll(shown.map(::label))
            }
        })
        search.setOnEditorActionListener { _, _, _ -> run(0); true }
        list.setOnItemClickListener { _, _, position, _ -> run(position) }
        dialog.window?.setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE)
        dialog.show()
        search.requestFocus()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0 && handleDesktopShortcut(event)) return true
        return super.dispatchKeyEvent(event)
    }

    private fun handleDesktopShortcut(event: KeyEvent): Boolean {
        val ctrl = event.isCtrlPressed
        val shift = event.isShiftPressed
        when {
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_S -> saveFile()
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_N -> newFile()
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_O ->
                openDocumentLauncher.launch(arrayOf("text/plain", "application/octet-stream", "*/*"))
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_F -> {
                if (findBar.visibility != View.VISIBLE) toggleFindBar()
                findViewById<View>(R.id.txtFind).requestFocus()
            }
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_B -> {
                if (drawerLayout.isDrawerOpen(GravityCompat.START)) drawerLayout.closeDrawer(GravityCompat.START)
                else openExplorerDrawer(preferOutlineTab = false)
            }
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_GRAVE -> showConsoleTab(terminal = true)
            ctrl && shift && event.keyCode == KeyEvent.KEYCODE_P -> showCommandPalette()
            ctrl && shift && event.keyCode == KeyEvent.KEYCODE_O ->
                startActivity(android.content.Intent(this, ProjectsActivity::class.java))
            ctrl && !shift && event.keyCode == KeyEvent.KEYCODE_G -> showGoToLineDialog()
            event.keyCode == KeyEvent.KEYCODE_F5 ||
                (ctrl && (event.keyCode == KeyEvent.KEYCODE_ENTER || event.keyCode == KeyEvent.KEYCODE_NUMPAD_ENTER)) -> runProgram()
            event.keyCode == KeyEvent.KEYCODE_ESCAPE && drawerLayout.isDrawerOpen(GravityCompat.START) ->
                drawerLayout.closeDrawer(GravityCompat.START)
            event.keyCode == KeyEvent.KEYCODE_ESCAPE && findBar.visibility == View.VISIBLE -> toggleFindBar()
            else -> return false
        }
        return true
    }
}
