package com.dlof.rinlang

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.max
import kotlin.math.min

/**
 * يرسم عالم to2b أصلياً (Canvas) من إطاراته المسجَّلة ويشغّلها بسلاسة: استيفاء خطّي بين الإطارات بمعدّل الشاشة،
 * سرعة متغيّرة، تكرار، ذيول حركة، أسهم السرعة، نقاط التماس، أسماء الأجسام، والنقر لاختيار جسم وفحصه.
 */
class To2bLiveView(context: Context) : View(context) {

    interface Listener {
        fun onFrame(index: Int, playing: Boolean) {}
        fun onSelect(bodyIndex: Int) {}
    }

    var listener: Listener? = null
    var world: To2bLive.World? = null
        set(v) { field = v; pos = 0f; selected = -1; requestLayout(); invalidate(); listener?.onFrame(0, playing) }

    var speed = 1f
    var loop = true
    var showGrid = true
    var showVectors = false
    var showContacts = true
    var showLabels = false
    var showTrails = false
        set(v) { field = v; invalidate() }

    /** فهرس الإطار الحالي (عشري أثناء التشغيل للاستيفاء). */
    private var pos = 0f
    var playing = false
        private set
    var selected = -1
        private set
    private var lastNanos = 0L

    private val dp = resources.displayMetrics.density
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG)
    private val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
    private val text = Paint(Paint.ANTI_ALIAS_FLAG).apply { textAlign = Paint.Align.CENTER }
    private val hud = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.argb(200, 220, 226, 240); textSize = 11f * resources.displayMetrics.density }
    private val path = Path()
    private val rect = RectF()

    val frameIndex: Int get() = pos.toInt()
    val frameCount: Int get() = world?.frames?.size ?: 0

    fun play() { if (frameCount < 2) return; if (!loop && frameIndex >= frameCount - 1) pos = 0f; playing = true; lastNanos = 0L; postInvalidateOnAnimation(); notifyFrame() }
    fun pause() { playing = false; pos = pos.toInt().toFloat(); invalidate(); notifyFrame() }
    fun toggle() { if (playing) pause() else play() }
    fun seek(i: Int) { val n = frameCount; if (n == 0) return; pos = i.coerceIn(0, n - 1).toFloat(); invalidate(); notifyFrame() }
    fun stepBy(d: Int) { pause(); val n = frameCount; if (n == 0) return; var k = frameIndex + d; if (loop) k = ((k % n) + n) % n; seek(k) }
    fun select(i: Int) { selected = i; invalidate(); listener?.onSelect(i) }

    private fun notifyFrame() { listener?.onFrame(frameIndex, playing) }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val w = MeasureSpec.getSize(widthMeasureSpec)
        val wd = world
        val ratio = if (wd != null && wd.w > 0f) wd.h / wd.w else 0.625f
        var h = (w * ratio).toInt()
        if (MeasureSpec.getMode(heightMeasureSpec) != MeasureSpec.UNSPECIFIED) h = min(h, MeasureSpec.getSize(heightMeasureSpec))
        setMeasuredDimension(w, max(h, (80 * dp).toInt()))
    }

    private fun advance() {
        val wd = world ?: return
        val now = System.nanoTime()
        if (lastNanos != 0L) {
            val dtSec = (now - lastNanos) / 1e9f
            // كل إطار مسجَّل = خطوة dt من زمن المحاكاة؛ نتقدّم بالزمن الحقيقي × السرعة
            val stepDt = if (wd.dt > 0f) wd.dt else 1f / 60f
            pos += dtSec * speed / stepDt
            val n = wd.frames.size
            if (pos >= n - 1) {
                if (loop) pos %= (n - 1).toFloat().coerceAtLeast(1f) else { pos = (n - 1).toFloat(); playing = false }
            }
        }
        lastNanos = now
        notifyFrame()
    }

    override fun onDraw(canvas: Canvas) {
        val wd = world
        if (wd == null || wd.frames.isEmpty()) { canvas.drawColor(Color.rgb(16, 20, 32)); return }
        if (playing) advance()
        val s = min(width / wd.w, height / wd.h)
        val ox = (width - wd.w * s) / 2f
        val oy = (height - wd.h * s) / 2f
        canvas.drawColor(wd.bg)
        canvas.save()
        canvas.translate(ox, oy)

        if (showGrid) {
            stroke.color = wd.grid; stroke.strokeWidth = 1f
            var g = 20f
            while (g < wd.w) { canvas.drawLine(g * s, 0f, g * s, wd.h * s, stroke); g += 20f }
            g = 20f
            while (g < wd.h) { canvas.drawLine(0f, g * s, wd.w * s, g * s, stroke); g += 20f }
        }
        stroke.color = wd.frameColor; stroke.strokeWidth = 2f
        canvas.drawRect(0f, 0f, wd.w * s, wd.h * s, stroke)

        val n = wd.frames.size
        val i0 = pos.toInt().coerceIn(0, n - 1)
        val i1 = min(i0 + 1, n - 1)
        val a = if (playing) pos - i0 else 0f
        val f0 = wd.frames[i0]
        val f1 = wd.frames[i1]

        if (showTrails) {
            val from = max(0, i0 - 30)
            for (k in wd.bodies.indices) {
                if (wd.bodies[k].fixed) continue
                path.reset(); var started = false
                for (j in from..i0) {
                    val fr = wd.frames[j]
                    if (!fr.present[k]) { started = false; continue }
                    if (!started) { path.moveTo(fr.x[k] * s, fr.y[k] * s); started = true } else path.lineTo(fr.x[k] * s, fr.y[k] * s)
                }
                stroke.color = wd.bodies[k].color; stroke.alpha = 110; stroke.strokeWidth = 2f * dp
                canvas.drawPath(path, stroke)
            }
            stroke.alpha = 255
        }

        for (pass in 0..1) for (k in wd.bodies.indices) {
            val b = wd.bodies[k]
            if ((pass == 0) != b.fixed || !f0.present[k]) continue
            val x = if (f1.present[k]) f0.x[k] + (f1.x[k] - f0.x[k]) * a else f0.x[k]
            val y = if (f1.present[k]) f0.y[k] + (f1.y[k] - f0.y[k]) * a else f0.y[k]
            fill.color = b.color
            val hit = f0.hit[k] > 0
            stroke.color = if (hit) wd.flash else wd.outline
            stroke.strokeWidth = (if (hit) 2.5f else 1.5f) * dp
            if (b.isCircle) {
                canvas.drawCircle(x * s, y * s, b.r * s, fill)
                canvas.drawCircle(x * s, y * s, b.r * s, stroke)
            } else {
                rect.set((x - b.w / 2) * s, (y - b.h / 2) * s, (x + b.w / 2) * s, (y + b.h / 2) * s)
                canvas.drawRoundRect(rect, 2f * dp, 2f * dp, fill)
                canvas.drawRoundRect(rect, 2f * dp, 2f * dp, stroke)
            }
            if (k == selected) {
                stroke.color = Color.WHITE; stroke.strokeWidth = 1.5f * dp
                stroke.pathEffect = android.graphics.DashPathEffect(floatArrayOf(6f * dp, 4f * dp), 0f)
                val rr = (if (b.isCircle) b.r else max(b.w, b.h) / 2f) * s + 5f * dp
                canvas.drawCircle(x * s, y * s, rr, stroke)
                stroke.pathEffect = null
            }
            if (showVectors && !b.fixed) {
                stroke.color = Color.WHITE; stroke.strokeWidth = 1.5f * dp
                canvas.drawLine(x * s, y * s, (x + f0.vx[k] * 0.15f) * s, (y + f0.vy[k] * 0.15f) * s, stroke)
            }
            if (showLabels) {
                text.color = Color.WHITE; text.textSize = 10f * dp
                canvas.drawText(b.id, x * s, y * s + 3.5f * dp, text)
            }
        }

        if (showContacts) {
            stroke.color = wd.contact; stroke.strokeWidth = 2f * dp
            val arm = 4f * dp
            var c = 0
            while (c + 1 < f0.contacts.size) {
                val cx = f0.contacts[c] * s; val cy = f0.contacts[c + 1] * s
                canvas.drawLine(cx - arm, cy, cx + arm, cy, stroke)
                canvas.drawLine(cx, cy - arm, cx, cy + arm, stroke)
                c += 2
            }
        }
        canvas.restore()
        canvas.drawText("f ${f0.f}  ·  t ${"%.2f".format(f0.t)}s  ·  ${"%.2g".format(speed)}×", 8f * dp, 16f * dp, hud)
        if (playing) postInvalidateOnAnimation()
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val wd = world ?: return false
        if (e.action == MotionEvent.ACTION_DOWN) return true
        if (e.action != MotionEvent.ACTION_UP || wd.frames.isEmpty()) return false
        val s = min(width / wd.w, height / wd.h)
        val wx = (e.x - (width - wd.w * s) / 2f) / s
        val wy = (e.y - (height - wd.h * s) / 2f) / s
        val fr = wd.frames[frameIndex.coerceIn(0, wd.frames.size - 1)]
        var pick = -1
        val slop = 6f * dp / s
        for (k in wd.bodies.indices) {
            if (!fr.present[k]) continue
            val b = wd.bodies[k]
            val dx = wx - fr.x[k]; val dy = wy - fr.y[k]
            val inside = if (b.isCircle) dx * dx + dy * dy <= (b.r + slop) * (b.r + slop)
                         else kotlin.math.abs(dx) <= b.w / 2 + slop && kotlin.math.abs(dy) <= b.h / 2 + slop
            if (inside && (pick == -1 || !b.fixed)) pick = k
        }
        select(if (pick == selected) -1 else pick)
        performClick()
        return true
    }

    override fun performClick(): Boolean = super.performClick()

    override fun onDetachedFromWindow() { playing = false; super.onDetachedFromWindow() }
}
