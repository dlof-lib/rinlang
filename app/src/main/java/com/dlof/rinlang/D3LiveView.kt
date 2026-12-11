package com.dlof.rinlang

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.View
import kotlin.math.cos
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt
import kotlin.math.sin
import kotlin.math.sqrt
import kotlin.math.tan

/**
 * رسم مشهد 3d أصلياً على Canvas — نفس رياضيات lib/3d.og.rin (القسم 5) وrin3d.hpp وRin3D.cs:
 * تحويل R = Rz·Ry·Rx × تحجيم + موضع، تركيب مع الأب، كاميرا مدارية، حذف الوجه الخلفي، تظليل لامبرت، رسّام بالعمق.
 *
 * اللمس: سحب بإصبع = دوران حول الهدف · قرص بإصبعين = تقريب · نقر مزدوج = إعادة الكاميرا · نقر = تحديد مجسّم.
 * الحركة: spin (درجات/ثانية) يتقدّم مع الزمن أثناء التشغيل.
 */
class D3LiveView(context: Context) : View(context) {

    var scene: D3Live.Scene? = null
        private set

    var playing = true
        set(v) { field = v; lastFrameNs = 0L; if (v) postInvalidateOnAnimation() }
    var autoRotate = false
        set(v) { field = v; lastFrameNs = 0L; if (v) postInvalidateOnAnimation() }
    var showGrid = true
        set(v) { field = v; invalidate() }
    var wireAll = false
        set(v) { field = v; invalidate() }
    var selected = -1
        set(v) { field = v; invalidate(); onSelect?.invoke(v) }

    var onSelect: ((Int) -> Unit)? = null
    var onInfo: ((String) -> Unit)? = null

    private var time = 0f
    private var yaw = 35f
    private var pitch = 25f
    private var dist = 8f
    private var fov = 50f
    private val target = FloatArray(3)
    private var lastFrameNs = 0L

    private val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE; strokeJoin = Paint.Join.ROUND }
    private val gridPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE; color = Color.argb(56, 138, 147, 171) }
    private val path = Path()
    private val dp = resources.displayMetrics.density

    private class Face(val xs: FloatArray, val ys: FloatArray, val depth: Float, val argb: Int, val alpha: Float,
                       val wire: Boolean, val obj: Int, val idx: Int)
    private val faces = ArrayList<Face>(1024)
    private var hitFaces: List<Face> = emptyList()

    fun setScene(s: D3Live.Scene?, keepView: Boolean) {
        val sameName = keepView && scene != null && s != null && scene?.name == s.name
        scene = s
        if (!sameName) resetCamera()
        if (selected >= (s?.objects?.size ?: 0)) selected = -1
        invalidate()
        if (playing || autoRotate) postInvalidateOnAnimation()
    }

    fun resetCamera() {
        val c = scene?.camera ?: return
        yaw = c.yaw; pitch = c.pitch; dist = c.distance; fov = c.fov
        c.target.copyInto(target)
        time = 0f
        invalidate()
    }

    // ------------------------------------------------------------- التحويلات (12 رقماً)
    private fun local(p: FloatArray, r: FloatArray, s: FloatArray): DoubleArray {
        val ax = Math.toRadians(r[0].toDouble()); val ay = Math.toRadians(r[1].toDouble()); val az = Math.toRadians(r[2].toDouble())
        val cx = cos(ax); val sx = sin(ax); val cy = cos(ay); val sy = sin(ay); val cz = cos(az); val sz = sin(az)
        return doubleArrayOf(
            cz * cy * s[0], (cz * sy * sx - sz * cx) * s[1], (cz * sy * cx + sz * sx) * s[2],
            sz * cy * s[0], (sz * sy * sx + cz * cx) * s[1], (sz * sy * cx - cz * sx) * s[2],
            -sy * s[0], cy * sx * s[1], cy * cx * s[2], p[0].toDouble(), p[1].toDouble(), p[2].toDouble())
    }
    private fun compose(p: DoubleArray, l: DoubleArray) = doubleArrayOf(
        p[0] * l[0] + p[1] * l[3] + p[2] * l[6], p[0] * l[1] + p[1] * l[4] + p[2] * l[7], p[0] * l[2] + p[1] * l[5] + p[2] * l[8],
        p[3] * l[0] + p[4] * l[3] + p[5] * l[6], p[3] * l[1] + p[4] * l[4] + p[5] * l[7], p[3] * l[2] + p[4] * l[5] + p[5] * l[8],
        p[6] * l[0] + p[7] * l[3] + p[8] * l[6], p[6] * l[1] + p[7] * l[4] + p[8] * l[7], p[6] * l[2] + p[7] * l[5] + p[8] * l[8],
        p[0] * l[9] + p[1] * l[10] + p[2] * l[11] + p[9], p[3] * l[9] + p[4] * l[10] + p[5] * l[11] + p[10],
        p[6] * l[9] + p[7] * l[10] + p[8] * l[11] + p[11])

    private fun worldMat(s: D3Live.Scene, i: Int, depth: Int): DoubleArray {
        val o = s.objects[i]
        val r = FloatArray(3) { o.r[it] + o.spin[it] * time }
        val m = local(o.p, r, o.s)
        return if (o.parent in s.objects.indices && depth < 32) compose(worldMat(s, o.parent, depth + 1), m) else m
    }
    private fun visible(s: D3Live.Scene, i: Int, depth: Int): Boolean {
        val o = s.objects[i]
        if (!o.visible) return false
        return if (o.parent in s.objects.indices && depth < 32) visible(s, o.parent, depth + 1) else true
    }

    // ------------------------------------------------------------- الرسم
    override fun onDraw(canvas: Canvas) {
        val s = scene
        if (s == null) { canvas.drawColor(Color.rgb(15, 18, 34)); return }
        val now = System.nanoTime()
        if (lastFrameNs != 0L) {
            val dt = min(0.1f, (now - lastFrameNs) / 1e9f)
            if (playing) time += dt
            if (autoRotate) yaw += dt * 20f
        }
        lastFrameNs = now
        canvas.drawColor(s.background)

        val W = width.toFloat(); val H = height.toFloat()
        val ya = Math.toRadians(yaw.toDouble()); val pa = Math.toRadians(pitch.toDouble())
        val ex = target[0] + dist * cos(pa) * sin(ya); val ey = target[1] + dist * sin(pa); val ez = target[2] + dist * cos(pa) * cos(ya)
        // f = norm(target - eye) · r = norm(f × up) · u = r × f
        var fx = target[0] - ex; var fy = target[1] - ey; var fz = target[2] - ez
        var l = sqrt(fx * fx + fy * fy + fz * fz); fx /= l; fy /= l; fz /= l
        var rx = -fz; var ry = 0.0; var rz = fx
        l = sqrt(rx * rx + rz * rz)
        if (l < 1e-9) { rx = 1.0; rz = 0.0 } else { rx /= l; rz /= l }
        val ux = ry * fz - rz * fy; val uy = rz * fx - rx * fz; val uz = rx * fy - ry * fx
        val focal = (H / 2) / tan(Math.toRadians(fov / 2.0))
        val ld = s.light.direction
        l = sqrt((ld[0] * ld[0] + ld[1] * ld[1] + ld[2] * ld[2]).toDouble())
        val lx = ld[0] / l; val ly = ld[1] / l; val lz = ld[2] / l

        if (showGrid) {
            val n = min(20, floor(dist * 0.6).toInt() + 1)
            val gx = floor(target[0] + 0.5).toFloat(); val gz = floor(target[2] + 0.5).toFloat()
            gridPaint.strokeWidth = dp
            for (i in -n..n) {
                gridLine(canvas, gx + i, gz - n, gx + i, gz + n, ex, ey, ez, fx, fy, fz, rx, ry, rz, ux, uy, uz, focal, W, H)
                gridLine(canvas, gx - n, gz + i, gx + n, gz + i, ex, ey, ez, fx, fy, fz, rx, ry, rz, ux, uy, uz, focal, W, H)
            }
        }

        faces.clear()
        var total = 0
        for (oi in s.objects.indices) {
            val o = s.objects[oi]
            if (!o.drawable || !visible(s, oi, 0)) continue
            val m = worldMat(s, oi, 0)
            val nv = o.v.size / 3
            val wx = DoubleArray(nv); val wy = DoubleArray(nv); val wz = DoubleArray(nv)
            for (k in 0 until nv) {
                val x = o.v[k * 3].toDouble(); val y = o.v[k * 3 + 1].toDouble(); val z = o.v[k * 3 + 2].toDouble()
                wx[k] = m[0] * x + m[1] * y + m[2] * z + m[9]; wy[k] = m[3] * x + m[4] * y + m[5] * z + m[10]; wz[k] = m[6] * x + m[7] * y + m[8] * z + m[11]
            }
            val cr = Color.red(o.color); val cg = Color.green(o.color); val cb = Color.blue(o.color)
            for (fc in o.f) {
                val idx = total++
                if (fc.size < 3) continue
                val xs = FloatArray(fc.size); val ys = FloatArray(fc.size)
                var dsum = 0.0; var ok = true
                for (j in fc.indices) {
                    val dx = wx[fc[j]] - ex; val dy = wy[fc[j]] - ey; val dz = wz[fc[j]] - ez
                    val cz = dx * fx + dy * fy + dz * fz
                    if (cz < 0.05) { ok = false; break }
                    xs[j] = (W / 2 + (dx * rx + dy * ry + dz * rz) * focal / cz).toFloat()
                    ys[j] = (H / 2 - (dx * ux + dy * uy + dz * uz) * focal / cz).toFloat()
                    dsum += cz
                }
                if (!ok) continue
                val a = fc[0]; val b = fc[1]; val c = fc[2]
                val e1x = wx[b] - wx[a]; val e1y = wy[b] - wy[a]; val e1z = wz[b] - wz[a]
                val e2x = wx[c] - wx[a]; val e2y = wy[c] - wy[a]; val e2z = wz[c] - wz[a]
                var nx = e1y * e2z - e1z * e2y; var ny = e1z * e2x - e1x * e2z; var nz = e1x * e2y - e1y * e2x
                val nl = sqrt(nx * nx + ny * ny + nz * nz)
                if (nl < 1e-12) continue
                nx /= nl; ny /= nl; nz /= nl
                var facing = nx * (ex - wx[a]) + ny * (ey - wy[a]) + nz * (ez - wz[a]) > 0
                if (!facing && o.two) { nx = -nx; ny = -ny; nz = -nz; facing = true }
                if (!facing) continue
                val k = s.light.ambient + s.light.intensity * max(0.0, nx * lx + ny * ly + nz * lz)
                val argb = Color.rgb(min(255, (cr * k).roundToInt()), min(255, (cg * k).roundToInt()), min(255, (cb * k).roundToInt()))
                faces.add(Face(xs, ys, (dsum / fc.size).toFloat(), argb, o.opacity, o.wire, oi, idx))
            }
        }
        faces.sortWith(compareByDescending<Face> { it.depth }.thenBy { it.idx })
        for (f in faces) {
            path.rewind()
            path.moveTo(f.xs[0], f.ys[0])
            for (j in 1 until f.xs.size) path.lineTo(f.xs[j], f.ys[j])
            path.close()
            val alpha = (f.alpha * 255).roundToInt()
            fill.color = f.argb; fill.alpha = alpha
            canvas.drawPath(path, fill)
            when {
                f.obj == selected -> { stroke.color = Color.WHITE; stroke.strokeWidth = 1.6f * dp }
                f.wire || wireAll -> {
                    stroke.color = Color.rgb((Color.red(f.argb) * 0.55f).toInt(), (Color.green(f.argb) * 0.55f).toInt(), (Color.blue(f.argb) * 0.55f).toInt())
                    stroke.strokeWidth = 1.2f * dp
                }
                else -> { stroke.color = f.argb; stroke.strokeWidth = 0.6f * dp }
            }
            stroke.alpha = alpha
            canvas.drawPath(path, stroke)
        }
        hitFaces = ArrayList(faces)
        onInfo?.invoke("yaw ${yaw.roundToInt()}°  pitch ${pitch.roundToInt()}°  t ${"%.1f".format(time)}s  ${faces.size}/$total")
        if ((playing && s.animated) || autoRotate) postInvalidateOnAnimation()
    }

    private fun gridLine(c: Canvas, x1: Float, z1: Float, x2: Float, z2: Float, ex: Double, ey: Double, ez: Double,
                         fx: Double, fy: Double, fz: Double, rx: Double, ry: Double, rz: Double,
                         ux: Double, uy: Double, uz: Double, focal: Double, W: Float, H: Float) {
        val ax = x1 - ex; val ay = -ey; val az = z1 - ez
        val bx = x2 - ex; val by = -ey; val bz = z2 - ez
        val za = ax * fx + ay * fy + az * fz; val zb = bx * fx + by * fy + bz * fz
        if (za < 0.05 || zb < 0.05) return
        c.drawLine((W / 2 + (ax * rx + ay * ry + az * rz) * focal / za).toFloat(), (H / 2 - (ax * ux + ay * uy + az * uz) * focal / za).toFloat(),
            (W / 2 + (bx * rx + by * ry + bz * rz) * focal / zb).toFloat(), (H / 2 - (bx * ux + by * uy + bz * uz) * focal / zb).toFloat(), gridPaint)
    }

    // ------------------------------------------------------------- اللمس
    private var lastX = 0f
    private var lastY = 0f
    private val scaler = ScaleGestureDetector(context, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
        override fun onScale(d: ScaleGestureDetector): Boolean {
            dist = (dist / d.scaleFactor).coerceIn(0.5f, 500f); invalidate(); return true
        }
    })
    private val taps = GestureDetector(context, object : GestureDetector.SimpleOnGestureListener() {
        override fun onDoubleTap(e: MotionEvent): Boolean { resetCamera(); return true }
        override fun onSingleTapConfirmed(e: MotionEvent): Boolean { selected = pick(e.x, e.y); return true }
    })

    /** أقرب وجه تحت النقطة (آخر ما رُسم فوقها) ⇒ فهرس المجسّم، أو -1 */
    private fun pick(x: Float, y: Float): Int {
        for (i in hitFaces.indices.reversed()) {
            val f = hitFaces[i]
            var inside = false
            var j = f.xs.size - 1
            for (k in f.xs.indices) {
                if ((f.ys[k] > y) != (f.ys[j] > y) && x < (f.xs[j] - f.xs[k]) * (y - f.ys[k]) / (f.ys[j] - f.ys[k]) + f.xs[k]) inside = !inside
                j = k
            }
            if (inside) return if (f.obj == selected) -1 else f.obj
        }
        return -1
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        parent?.requestDisallowInterceptTouchEvent(true)
        scaler.onTouchEvent(e)
        taps.onTouchEvent(e)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { lastX = e.x; lastY = e.y }
            MotionEvent.ACTION_MOVE -> if (e.pointerCount == 1 && !scaler.isInProgress) {
                yaw -= (e.x - lastX) * 0.4f / dp * 1.5f
                pitch = (pitch + (e.y - lastY) * 0.4f / dp * 1.5f).coerceIn(-89f, 89f)
                lastX = e.x; lastY = e.y
                invalidate()
            } else { lastX = e.x; lastY = e.y }
            MotionEvent.ACTION_POINTER_UP -> { val k = if (e.actionIndex == 0) 1 else 0; lastX = e.getX(k); lastY = e.getY(k) }
        }
        return true
    }

    fun stop() { playing = false; autoRotate = false }
}
