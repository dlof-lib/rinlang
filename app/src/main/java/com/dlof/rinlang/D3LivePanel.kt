package com.dlof.rinlang

import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.TextView

/**
 * لوحة 3d Live: تبويب لكل مشهد، الرسم الأصلي [D3LiveView]، أزرار (تشغيل/إيقاف · دوران تلقائي · شبكة · حواف · إعادة)،
 * سطر حالة، وشرائح المجسّمات (نقرة = تحديد/إبراز). [compact] للوحة المدمجة داخل معاينة indsin.
 */
class D3LivePanel(context: Context, private val compact: Boolean) : LinearLayout(context) {

    private val dp = resources.displayMetrics.density
    private val view = D3LiveView(context)
    private val tabs = LinearLayout(context).apply { orientation = HORIZONTAL }
    private val chips = LinearLayout(context).apply { orientation = HORIZONTAL }
    private val info = TextView(context)
    private val error = TextView(context)
    private val bPlay: TextView
    private val bAuto: TextView
    private val bGrid: TextView
    private val bWire: TextView
    private var scenes: List<D3Live.Scene> = emptyList()
    private var current = 0

    init {
        orientation = VERTICAL
        setBackgroundColor(Color.rgb(12, 15, 24))
        addView(HorizontalScrollView(context).apply { isHorizontalScrollBarEnabled = false; addView(tabs) },
            LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))
        tabs.setPadding(px(10), px(4), px(10), px(4))

        val h = if (compact) LayoutParams(LayoutParams.MATCH_PARENT, px(260)) else LayoutParams(LayoutParams.MATCH_PARENT, 0, 1f)
        addView(view, h)
        error.apply {
            setTextColor(Color.rgb(255, 138, 101)); textSize = 12.5f; typeface = Typeface.MONOSPACE
            setPadding(px(12), px(10), px(12), px(10)); visibility = View.GONE
        }
        addView(error, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))

        val bar = LinearLayout(context).apply { orientation = HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; setPadding(px(8), px(6), px(8), px(2)) }
        bPlay = button("⏸") { view.playing = !view.playing; sync() }
        bAuto = button("⟳") { view.autoRotate = !view.autoRotate; sync() }
        bGrid = button("▦") { view.showGrid = !view.showGrid; sync() }
        bWire = button("◇") { view.wireAll = !view.wireAll; sync() }
        for (b in listOf(bPlay, bAuto, bGrid, bWire, button("⌂") { view.resetCamera() })) bar.addView(b)
        info.apply { setTextColor(Color.rgb(140, 150, 175)); textSize = 11f; gravity = Gravity.END; textDirection = View.TEXT_DIRECTION_LTR }
        bar.addView(info, LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f))
        addView(bar)
        addView(HorizontalScrollView(context).apply { isHorizontalScrollBarEnabled = false; addView(chips) },
            LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))
        chips.setPadding(px(8), px(2), px(8), px(8))

        view.onInfo = { info.text = it }
        view.onSelect = { buildChips() }
        sync()
    }

    private fun px(v: Int) = (v * dp).toInt()

    private fun pill(on: Boolean) = GradientDrawable().apply {
        cornerRadius = 10 * dp
        setColor(Color.rgb(23, 27, 46))
        setStroke((1 * dp).toInt().coerceAtLeast(1), if (on) Color.rgb(124, 92, 255) else Color.rgb(42, 49, 80))
    }

    private fun button(label: String, onTap: () -> Unit) = TextView(context).apply {
        text = label; textSize = 15f; setTextColor(Color.WHITE); gravity = Gravity.CENTER
        minWidth = px(40); minHeight = px(36)
        setPadding(px(10), px(4), px(10), px(4))
        layoutParams = LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT).apply { marginEnd = px(6) }
        setOnClickListener { onTap() }
    }

    private fun sync() {
        bPlay.text = if (view.playing) "⏸" else "▶"
        bPlay.background = pill(view.playing); bAuto.background = pill(view.autoRotate)
        bGrid.background = pill(view.showGrid); bWire.background = pill(view.wireAll)
    }

    fun setScenes(list: List<D3Live.Scene>) {
        val keepName = scenes.getOrNull(current)?.name
        scenes = list
        current = list.indexOfFirst { it.name == keepName }.let { if (it < 0) 0 else it }
        error.visibility = View.GONE
        view.visibility = View.VISIBLE
        view.setScene(list.getOrNull(current), keepView = true)
        if (!view.playing && list.getOrNull(current)?.animated == true && !compact) { view.playing = true; sync() }
        buildTabs(); buildChips()
    }

    fun showError(msg: String) {
        scenes = emptyList()
        view.setScene(null, keepView = false)
        view.visibility = if (compact) View.GONE else View.VISIBLE
        error.text = msg; error.visibility = View.VISIBLE
        tabs.removeAllViews(); chips.removeAllViews(); info.text = ""
    }

    private fun buildTabs() {
        tabs.removeAllViews()
        if (scenes.size < 2) return
        scenes.forEachIndexed { i, s ->
            tabs.addView(button(s.name) { current = i; view.selected = -1; view.setScene(s, keepView = false); buildTabs(); buildChips() }.apply {
                textSize = 13f; background = pill(i == current)
            })
        }
    }

    private fun buildChips() {
        chips.removeAllViews()
        val s = scenes.getOrNull(current) ?: return
        s.objects.forEachIndexed { i, o ->
            if (!o.drawable) return@forEachIndexed
            chips.addView(TextView(context).apply {
                text = "● ${o.name} · ${o.kind}"; textSize = 12f
                setTextColor(if (i == view.selected) Color.WHITE else Color.rgb(200, 205, 220))
                val dot = text.toString()
                setText(android.text.SpannableString(dot).apply {
                    setSpan(android.text.style.ForegroundColorSpan(o.color), 0, 1, 0)
                })
                setPadding(px(10), px(5), px(10), px(5)); background = pill(i == view.selected)
                layoutParams = LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { marginEnd = px(6) }
                setOnClickListener { view.selected = if (view.selected == i) -1 else i }
            })
        }
    }

    fun stop() { view.stop(); sync() }
}
