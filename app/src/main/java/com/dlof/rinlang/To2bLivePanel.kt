package com.dlof.rinlang

import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.ViewGroup
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.TextView

/**
 * لوحة to2b Live الكاملة: العارض الأصلي + أزرار التشغيل + شريط الإطارات + السرعة/التكرار + مفاتيح العرض
 * + فحص الجسم المختار + سجل الأحداث حتى الإطار الحالي. تُستعمل في الشاشة الخاصة وفي لوحة indsin.
 * [compact] = بلا سجل أحداث (للوحة المدمجة داخل indsin).
 */
class To2bLivePanel(context: Context, private val compact: Boolean = false) : LinearLayout(context), To2bLiveView.Listener {

    private val dp = resources.displayMetrics.density
    private fun px(v: Int) = (v * dp).toInt()

    val view = To2bLiveView(context)
    private val title = TextView(context)
    private val worldSwitch = chip("")
    private val playBtn = chip("▶")
    private val seek = SeekBar(context)
    private val info = TextView(context)
    private val inspect = TextView(context)
    private val log = TextView(context)
    private val speeds = floatArrayOf(0.25f, 0.5f, 1f, 2f, 4f)
    private var speedIdx = 2
    private val speedBtn = chip("1×")
    private val loopBtn = chip("⟲")

    private var worlds: List<To2bLive.World> = emptyList()
    private var current = 0
    private var userSeeking = false

    init {
        orientation = VERTICAL
        setBackgroundColor(Color.rgb(12, 15, 24))
        setPadding(px(8), px(6), px(8), px(8))

        val header = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL }
        title.setTextColor(Color.WHITE); title.textSize = 15f; title.setTypeface(Typeface.DEFAULT, Typeface.BOLD)
        header.addView(title, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        worldSwitch.visibility = GONE
        worldSwitch.setOnClickListener { if (worlds.size > 1) showWorld((current + 1) % worlds.size) }
        header.addView(worldSwitch)
        addView(header)

        view.listener = this
        addView(view, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = px(6) })

        val controls = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL }
        controls.addView(chip("⏮").apply { setOnClickListener { view.pause(); view.seek(0) } })
        controls.addView(chip("◀").apply { setOnClickListener { view.stepBy(-1) } })
        playBtn.setOnClickListener { view.toggle() }
        controls.addView(playBtn)
        controls.addView(chip("▶|").apply { setOnClickListener { view.stepBy(1) } })
        controls.addView(chip("⏭").apply { setOnClickListener { view.pause(); view.seek(view.frameCount - 1) } })
        speedBtn.setOnClickListener {
            speedIdx = (speedIdx + 1) % speeds.size
            view.speed = speeds[speedIdx]
            speedBtn.text = speedLabel(view.speed)
            view.invalidate()
        }
        controls.addView(speedBtn)
        loopBtn.setOnClickListener { view.loop = !view.loop; styleToggle(loopBtn, view.loop) }
        styleToggle(loopBtn, true)
        controls.addView(loopBtn)
        addView(HorizontalScrollView(context).apply { isHorizontalScrollBarEnabled = false; addView(controls) },
            LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = px(6) })

        seek.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(sb: SeekBar, p: Int, fromUser: Boolean) { if (fromUser) view.seek(p) }
            override fun onStartTrackingTouch(sb: SeekBar) { userSeeking = true; view.pause() }
            override fun onStopTrackingTouch(sb: SeekBar) { userSeeking = false }
        })
        addView(seek, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))

        info.setTextColor(Color.rgb(170, 180, 200)); info.textSize = 12f; info.typeface = Typeface.MONOSPACE
        addView(info)

        val toggles = LinearLayout(context)
        toggles.addView(toggle(R.string.to2b_live_grid, view.showGrid) { view.showGrid = it })
        toggles.addView(toggle(R.string.to2b_live_vectors, view.showVectors) { view.showVectors = it })
        toggles.addView(toggle(R.string.to2b_live_contacts, view.showContacts) { view.showContacts = it })
        toggles.addView(toggle(R.string.to2b_live_labels, view.showLabels) { view.showLabels = it })
        toggles.addView(toggle(R.string.to2b_live_trails, view.showTrails) { view.showTrails = it })
        addView(HorizontalScrollView(context).apply { isHorizontalScrollBarEnabled = false; addView(toggles) },
            LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = px(4) })

        inspect.setTextColor(Color.rgb(230, 235, 245)); inspect.textSize = 12f; inspect.typeface = Typeface.MONOSPACE
        inspect.setText(R.string.to2b_live_tap_hint)
        addView(inspect, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = px(6) })

        if (!compact) {
            val head = TextView(context).apply { setText(R.string.to2b_live_events); setTextColor(Color.rgb(140, 150, 175)); textSize = 12f }
            addView(head, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = px(8) })
            log.setTextColor(Color.rgb(190, 198, 215)); log.textSize = 11.5f; log.typeface = Typeface.MONOSPACE
            addView(ScrollView(context).apply { addView(log) }, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        }
    }

    private fun speedLabel(v: Float) = if (v < 1f) "${v}×" else "${v.toInt()}×"

    private fun chip(label: String) = TextView(context).apply {
        text = label
        setTextColor(Color.WHITE); textSize = 14f; gravity = Gravity.CENTER
        setPadding(px(12), px(6), px(12), px(6))
        minWidth = px(44)
        background = GradientDrawable().apply { cornerRadius = 10 * dp; setColor(Color.rgb(32, 38, 56)) }
        layoutParams = LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { marginEnd = px(6) }
        isClickable = true
    }

    private fun styleToggle(v: TextView, on: Boolean) {
        (v.background as? GradientDrawable)?.setColor(if (on) Color.rgb(66, 120, 220) else Color.rgb(32, 38, 56))
    }

    private fun toggle(label: Int, initial: Boolean, onChange: (Boolean) -> Unit): TextView {
        val t = chip(context.getString(label)).apply { textSize = 12f }
        var state = initial
        styleToggle(t, state)
        t.setOnClickListener { state = !state; styleToggle(t, state); onChange(state); view.invalidate() }
        return t
    }

    fun setWorlds(list: List<To2bLive.World>) {
        clearError()
        val keepName = worlds.getOrNull(current)?.name
        worlds = list
        val idx = list.indexOfFirst { it.name == keepName }.let { if (it < 0) 0 else it }
        worldSwitch.visibility = if (list.size > 1) VISIBLE else GONE
        if (list.isEmpty()) { view.world = null; title.text = ""; info.text = ""; return }
        showWorld(idx)
    }

    private fun showWorld(i: Int) {
        current = i
        val w = worlds[i]
        title.text = w.title
        worldSwitch.text = "${i + 1}/${worlds.size} ⇄"
        view.world = w
        seek.max = (w.frames.size - 1).coerceAtLeast(0)
        if (w.frames.size > 1) view.play()
        onFrame(0, view.playing)
    }

    fun stop() { view.pause() }

    override fun onFrame(index: Int, playing: Boolean) {
        val w = view.world ?: return
        playBtn.text = if (playing) "⏸" else "▶"
        if (!userSeeking && seek.progress != index) seek.progress = index
        val fr = w.frames.getOrNull(index) ?: return
        val hits = w.hitsUntil(fr.f)
        info.text = "${index + 1}/${w.frames.size}  t=${"%.2f".format(fr.t)}s  ${w.bodies.size} bodies  $hits hits  E≈${"%.1f".format(w.energyAt(index))}"
        if (view.selected >= 0) onSelect(view.selected)
        if (!compact && !playing) renderLog(w, fr.f)
    }

    override fun onSelect(bodyIndex: Int) {
        val w = view.world ?: return
        if (bodyIndex < 0) { inspect.setText(R.string.to2b_live_tap_hint); return }
        val b = w.bodies[bodyIndex]
        val fr = w.frames.getOrNull(view.frameIndex) ?: return
        if (!fr.present[bodyIndex]) { inspect.text = "${b.id} —"; return }
        val shape = if (b.isCircle) "circle r=${"%.1f".format(b.r)}" else "box ${"%.1f".format(b.w)}×${"%.1f".format(b.h)}"
        val fixed = if (b.fixed) "  fixed" else ""
        inspect.text = "● ${b.id}  $shape$fixed\n  pos (${"%.1f".format(fr.x[bodyIndex])}, ${"%.1f".format(fr.y[bodyIndex])})" +
            "  vel (${"%.1f".format(fr.vx[bodyIndex])}, ${"%.1f".format(fr.vy[bodyIndex])})" +
            "  hits ${w.events.count { it.type == "collide" && it.f <= fr.f && (it.a == b.id || it.b == b.id) }}"
    }

    private fun renderLog(w: To2bLive.World, upTo: Int) {
        val sb = StringBuilder()
        val list = w.events.filter { it.f <= upTo }
        for (e in list.takeLast(80)) {
            sb.append("f").append(e.f).append("  ").append(e.type.padEnd(8)).append(' ').append(e.a)
            if (e.b.isNotEmpty()) sb.append(if (e.type == "wall") " @" else " ↔ ").append(e.b)
            if (e.speed > 0f) sb.append("  v=").append("%.1f".format(e.speed))
            sb.append('\n')
        }
        log.text = if (sb.isEmpty()) "—" else sb.toString()
    }

    /** يُعرض بدل العالم عند فشل التشغيل. */
    fun showError(msg: String) {
        stop()
        view.world = null
        title.setText(R.string.to2b_live_title)
        info.text = ""
        inspect.text = msg
        inspect.setTextColor(Color.rgb(255, 140, 140))
    }

    fun clearError() { inspect.setTextColor(Color.rgb(230, 235, 245)) }

}
