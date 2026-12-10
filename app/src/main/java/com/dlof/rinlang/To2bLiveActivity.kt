package com.dlof.rinlang

import android.content.Context
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.view.Gravity
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

/**
 * شاشة to2b الخاصة — Run Live Preview: تشغّل البرنامج (ملف Rin أو ملف indsin يستعمل to2b) وتعرض كل عوالمه
 * المعلَّمة بـ tb_live في [To2bLivePanel]: تشغيل/إيقاف، تقديم/إرجاع إطاراً إطاراً، شريط، سرعة، تكرار، مفاتيح عرض،
 * فحص الأجسام بالنقر، وسجل الأحداث — مع مخرجات print الخاصة بالبرنامج أسفلها.
 */
class To2bLiveActivity : RinBaseActivity() {

    companion object {
        const val EXTRA_CODE = "com.dlof.rinlang.to2b.CODE"
        const val EXTRA_TITLE = "com.dlof.rinlang.to2b.TITLE"

        fun start(ctx: Context, source: String, title: String? = null) {
            ctx.startActivity(Intent(ctx, To2bLiveActivity::class.java)
                .putExtra(EXTRA_CODE, source)
                .putExtra(EXTRA_TITLE, title ?: "to2b Live"))
        }
    }

    private lateinit var panel: To2bLivePanel
    private lateinit var status: TextView
    private lateinit var console: TextView
    private var source = ""

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val dp = resources.displayMetrics.density
        source = intent.getStringExtra(EXTRA_CODE) ?: ""

        val root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setBackgroundColor(Color.rgb(12, 15, 24)) }

        val bar = LinearLayout(this).apply {
            gravity = Gravity.CENTER_VERTICAL
            setPadding((12 * dp).toInt(), (10 * dp).toInt(), (8 * dp).toInt(), (6 * dp).toInt())
        }
        val back = barButton("✕") { finish() }
        bar.addView(back)
        val ttl = TextView(this).apply {
            text = intent.getStringExtra(EXTRA_TITLE) ?: getString(R.string.to2b_live_title)
            setTextColor(Color.WHITE); textSize = 17f; setTypeface(Typeface.DEFAULT, Typeface.BOLD)
            setPadding((8 * dp).toInt(), 0, 0, 0)
        }
        bar.addView(ttl, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        status = TextView(this).apply { setTextColor(Color.rgb(140, 150, 175)); textSize = 12f; setPadding(0, 0, (8 * dp).toInt(), 0) }
        bar.addView(status)
        bar.addView(barButton("⟳") { rerun() })
        root.addView(bar)

        panel = To2bLivePanel(this, compact = false)
        root.addView(panel, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 3f))

        console = TextView(this).apply {
            setTextColor(Color.rgb(170, 180, 200)); textSize = 11.5f; typeface = Typeface.MONOSPACE
            setPadding((10 * dp).toInt(), (6 * dp).toInt(), (10 * dp).toInt(), (10 * dp).toInt())
        }
        root.addView(ScrollView(this).apply { setBackgroundColor(Color.rgb(8, 10, 16)); addView(console) },
            LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        setContentView(root)
        rerun()
    }

    private fun barButton(label: String, onTap: () -> Unit) = TextView(this).apply {
        text = label; setTextColor(Color.WHITE); textSize = 18f; gravity = Gravity.CENTER
        val p = (10 * resources.displayMetrics.density).toInt()
        setPadding(p, p / 2, p, p / 2)
        setOnClickListener { onTap() }
    }

    private fun rerun() {
        if (source.isBlank()) { panel.showError(getString(R.string.to2b_live_no_source)); return }
        status.setText(R.string.to2b_live_running)
        panel.stop()
        val t0 = System.currentTimeMillis()
        To2bLive.run(source) { r ->
            if (isFinishing || isDestroyed) return@run
            val ms = System.currentTimeMillis() - t0
            if (r.worlds.isEmpty()) {
                panel.showError(r.error ?: getString(R.string.to2b_live_no_world))
                status.text = "${ms}ms"
            } else {
                panel.setWorlds(r.worlds)
                status.text = "${r.worlds.size} · ${ms}ms"
            }
            console.text = r.console.ifEmpty { "—" }
        }
    }

    override fun onPause() { panel.stop(); super.onPause() }
}
