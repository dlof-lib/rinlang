package com.dlof.rinlang

import android.app.Activity
import android.graphics.Color
import android.graphics.Typeface
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView

/**
 * لوحة to2b Live داخل معاينة indsin: تظهر تلقائياً عندما يكون مصدر indsin مربوطاً بـ to2b
 * (@import "to2b" أو <To2bView>/<To2bPlayer>)، وتختفي عند فكّ الربط. قابلة للطي، وتعيد التشغيل
 * بعد كل تعديل (بتأخير قصير) عبر نفس عامل indsin المتسلسل. زر «⤢» يفتح الشاشة الخاصة [To2bLiveActivity].
 */
class To2bIndsinDock(private val activity: Activity, parent: ViewGroup, insertBefore: View?) {

    private val dp = activity.resources.displayMetrics.density
    private val root = LinearLayout(activity).apply {
        orientation = LinearLayout.VERTICAL
        setBackgroundColor(Color.rgb(12, 15, 24))
        visibility = View.GONE
    }
    private val panel = To2bLivePanel(activity, compact = true)
    private val headerText = TextView(activity)
    private var expanded = true
    private var lastHash = 0
    private var lastSource = ""
    private val main = Handler(Looper.getMainLooper())
    private val runLater = Runnable { runNow() }

    init {
        val header = LinearLayout(activity).apply {
            gravity = Gravity.CENTER_VERTICAL
            setPadding((12 * dp).toInt(), (6 * dp).toInt(), (6 * dp).toInt(), (6 * dp).toInt())
            setBackgroundColor(Color.rgb(20, 25, 38))
            setOnClickListener { setExpanded(!expanded) }
        }
        headerText.setTextColor(Color.WHITE); headerText.textSize = 13f; headerText.setTypeface(Typeface.DEFAULT, Typeface.BOLD)
        header.addView(headerText, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        header.addView(TextView(activity).apply {
            text = "⤢"; setTextColor(Color.WHITE); textSize = 17f
            setPadding((10 * dp).toInt(), 0, (10 * dp).toInt(), 0)
            setOnClickListener { if (lastSource.isNotEmpty()) To2bLiveActivity.start(activity, lastSource) }
        })
        root.addView(header)
        root.addView(panel, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        val idx = if (insertBefore != null) parent.indexOfChild(insertBefore).coerceAtLeast(0) else parent.childCount
        parent.addView(root, idx, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        updateHeader()
    }

    private fun updateHeader() {
        headerText.text = activity.getString(R.string.to2b_live_title) + if (expanded) "  ▾" else "  ▸"
    }

    fun setExpanded(v: Boolean) {
        expanded = v
        panel.visibility = if (v) View.VISIBLE else View.GONE
        if (!v) panel.stop()
        updateHeader()
    }

    /** يُستدعى مع كل تحديث لمصدر indsin (أول تشغيل وكل تعديل حيّ). */
    fun update(source: String?) {
        val src = source ?: return
        if (!To2bLive.usesTo2b(src)) {
            if (root.visibility != View.GONE) { panel.stop(); root.visibility = View.GONE }
            lastSource = ""; lastHash = 0
            return
        }
        root.visibility = View.VISIBLE
        val h = src.hashCode()
        if (h == lastHash) return
        lastHash = h
        lastSource = src
        main.removeCallbacks(runLater)
        main.postDelayed(runLater, 450)
    }

    private fun runNow() {
        val src = lastSource
        if (src.isEmpty()) return
        To2bLive.run(src) { r ->
            if (activity.isFinishing || src != lastSource) return@run
            if (r.worlds.isEmpty()) panel.showError(r.error ?: activity.getString(R.string.to2b_live_no_world))
            else panel.setWorlds(r.worlds)
        }
    }

    fun stop() { main.removeCallbacks(runLater); panel.stop() }
}
