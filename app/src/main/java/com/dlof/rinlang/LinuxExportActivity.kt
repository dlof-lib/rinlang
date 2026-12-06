package com.dlof.rinlang

import android.content.Intent
import android.graphics.Typeface
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.content.ContextCompat
import androidx.core.content.FileProvider
import java.io.File
import java.util.concurrent.Executors

/**
 * شاشة «Export Linux app (.deb)»: تبني حزمة .deb من مشروع Panda (تطبيق لينكس / تطبيق طرفية) عبر [PandaProject.buildDeb].
 * بناء فقط — لا تشغّل أي شيء. الواجهة برمجية (بلا layout XML) كي تبقى الشاشة ملفاً واحداً.
 * الناتج في cacheDir/linux_export/ ويُشارَك عبر FileProvider (file_paths.xml: linux_export).
 */
class LinuxExportActivity : RinBaseActivity() {

    private val ui = Handler(Looper.getMainLooper())
    private val worker = Executors.newSingleThreadExecutor()
    private val d by lazy { resources.displayMetrics.density }
    private fun dp(v: Int) = (v * d).toInt()
    private fun col(id: Int) = ContextCompat.getColor(this, id)

    private lateinit var root: LinearLayout
    private lateinit var logView: TextView
    private lateinit var shareBtn: Button
    private var chosen: Project? = null
    private var lastDeb: File? = null
    private val rows = HashMap<String, TextView>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setPadding(dp(16), dp(16), dp(16), dp(24)) }
        setContentView(ScrollView(this).apply { isFillViewport = true; addView(root) })
        title = getString(R.string.linux_export_title)

        root.addView(text(getString(R.string.linux_export_title), 20f, true, R.color.rin_pg_text))
        root.addView(text(getString(R.string.linux_export_note), 13f, false, R.color.rin_pg_text_dim), lp(top = 6))

        val pandaProjects = ProjectManager.listProjects(this).filter { PandaProject.allows(it.dir, PandaProject.TARGET_DEB) }
        if (pandaProjects.isEmpty()) {
            root.addView(text(getString(R.string.linux_export_empty), 14f, false, R.color.rin_pg_text), lp(top = 16))
            return
        }
        root.addView(text(getString(R.string.linux_export_pick), 14f, true, R.color.rin_pg_text), lp(top = 16))
        val wanted = intent.getStringExtra(EXTRA_PROJECT_NAME)
        for (p in pandaProjects) {
            val row = text("${p.name}   ·   ${typeText(p)}", 15f, false, R.color.rin_pg_text).apply {
                setBackgroundResource(R.drawable.bg_pg_card)
                setPadding(dp(14), dp(12), dp(14), dp(12))
                setOnClickListener { select(p) }
            }
            rows[p.name] = row
            root.addView(row, lp(top = 8))
        }
        select(pandaProjects.firstOrNull { it.name == wanted } ?: pandaProjects[0])

        root.addView(Button(this).apply {
            text = getString(R.string.linux_export_build)
            setOnClickListener { build() }
        }, lp(top = 16))
        shareBtn = Button(this).apply {
            text = getString(R.string.linux_export_share)
            isEnabled = false
            setOnClickListener { share() }
        }
        root.addView(shareBtn, lp(top = 8))
        logView = text("", 13f, false, R.color.rin_pg_text_dim).apply { typeface = Typeface.MONOSPACE }
        root.addView(logView, lp(top = 12))
    }

    private fun typeText(p: Project) = when (p.type) {
        ProjectType.LINUX_APP -> getString(R.string.project_type_linux_app)
        ProjectType.TERMINAL_APP -> getString(R.string.project_type_terminal_app)
        else -> "Panda"
    }

    private fun select(p: Project) {
        chosen = p
        for ((name, v) in rows) v.alpha = if (name == p.name) 1f else 0.55f
    }

    private fun build() {
        val p = chosen ?: return
        logView.text = getString(R.string.linux_export_building)
        shareBtn.isEnabled = false
        worker.execute {
            val msg: String
            var out: File? = null
            try {
                val r = PandaProject.buildDeb(p.dir)
                val dir = File(cacheDir, "linux_export").apply { mkdirs() }
                out = File(dir, r.fileName)
                out.writeBytes(r.bytes)
                msg = getString(R.string.linux_export_done, r.fileName, "${r.bytes.size / 1024 + 1} KB") + "\n" +
                    getString(R.string.linux_export_files, r.paths.size) + "\n\n" + r.paths.joinToString("\n")
            } catch (e: Exception) {
                ui.post { logView.text = getString(R.string.linux_export_failed, e.message ?: e.toString()) }
                return@execute
            }
            ui.post { lastDeb = out; logView.text = msg; shareBtn.isEnabled = true }
        }
    }

    private fun share() {
        val f = lastDeb ?: return
        try {
            val uri = FileProvider.getUriForFile(this, "$packageName.fileprovider", f)
            val intent = Intent(Intent.ACTION_SEND).apply {
                type = "application/vnd.debian.binary-package"
                putExtra(Intent.EXTRA_STREAM, uri)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            startActivity(Intent.createChooser(intent, getString(R.string.linux_export_share)))
        } catch (e: Exception) {
            ErrorReporter.report(this, e, "LINUX_EXPORT_SHARE")
        }
    }

    private fun text(s: String, size: Float, bold: Boolean, color: Int) = TextView(this).apply {
        text = s; textSize = size; setTextColor(col(color)); gravity = Gravity.START
        if (bold) setTypeface(typeface, Typeface.BOLD)
    }

    private fun lp(top: Int = 0) = LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
        .apply { topMargin = dp(top) }

    override fun onDestroy() { super.onDestroy(); worker.shutdown() }

    companion object { const val EXTRA_PROJECT_NAME = "extra_project_name" }
}
