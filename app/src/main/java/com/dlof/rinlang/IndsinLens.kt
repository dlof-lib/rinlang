package com.dlof.rinlang

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.view.View
import org.json.JSONObject
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

/**
 * «عدسة indsin» — فحص عنصر بمفردات indsin لا بمفردات CSS:
 *  ١) خريطة الأبناء الحقيقية: يُرسم الأبناء بهندستهم الفعلية داخل العنصر مع الفجوات (gap) المقيسة لا المصرَّح بها فقط.
 *  ٢) رقائق مجمَّعة: التخطيط (direction/align/justify/gap/columns/القيود/aspect) · الشكل (bg/radius/shadow/opacity)
 *     · السلوك (⚡onTap/bind/navigate) · البيانات (متغيّرات warp المستعملة في النص).
 * منطق خالص (بلا واجهة) في [IndsinLens]، والرسم في [IndsinLensView] و[IndsinChipsView]. للفحص فقط — لا أثر في المعاينة.
 */
object IndsinLens {

    enum class Flow { COLUMN, ROW, STACK, GRID, WRAP, LEAF }
    enum class Lane(val argb: Int, val title: String) {
        LAYOUT(0xFF4C8DFF.toInt(), "layout"), STYLE(0xFF8E5CF7.toInt(), "style"),
        BEHAVIOR(0xFFFFA000.toInt(), "behavior"), DATA(0xFF1DB9A4.toInt(), "data"),
    }

    data class Child(val x: Float, val y: Float, val w: Float, val h: Float, val label: String)
    data class Chip(val lane: Lane, val text: String, val swatch: Int? = null)
    class Info(
        val flow: Flow, val w: Float, val h: Float, val children: List<Child>, val moreChildren: Int,
        val declaredGap: Float?, val measuredGaps: List<Float>, val chips: List<Chip>,
    ) {
        /** لا شيء يستحق العرض (ورقة بلا خصائص). */
        val isEmpty get() = children.isEmpty() && chips.isEmpty()
    }

    private val layoutKeys = listOf("direction", "align", "align_items", "justify", "justify_items", "align_self", "justify_self",
        "gap", "columns", "width", "height", "min_width", "max_width", "min_height", "max_height", "aspect")
    private val styleKeys = listOf("bg", "background", "color", "tone", "radius", "shadow", "elevation", "opacity")
    private val behaviorKeys = listOf("onTap", "onChange", "bind", "navigate")
    private val reWarp = Regex("""\{\s*([A-Za-z_]\w*)\s*\}""")
    private const val MAX_CHILDREN = 12

    private fun parseColor(v: String): Int? = try { if (v.startsWith("#") && (v.length == 7 || v.length == 9)) Color.parseColor(v) else null } catch (_: Throwable) { null }

    fun of(node: JSONObject): Info {
        val kind = node.optString("kind").lowercase()
        val nx = node.optDouble("x", 0.0).toFloat(); val ny = node.optDouble("y", 0.0).toFloat()
        val w = node.optDouble("w", 0.0).toFloat(); val h = node.optDouble("h", 0.0).toFloat()
        val attrs = node.optJSONObject("attrs")

        // ---- الأبناء بإحداثيات نسبية للعنصر (يقبل إحداثيات مطلقة أو نسبية من المحرك)
        val kids = node.optJSONArray("children")
        val all = ArrayList<Child>()
        for (i in 0 until (kids?.length() ?: 0)) {
            val k = kids!!.optJSONObject(i) ?: continue
            val kx = k.optDouble("x", 0.0).toFloat(); val ky = k.optDouble("y", 0.0).toFloat()
            val kw = k.optDouble("w", 0.0).toFloat(); val kh = k.optDouble("h", 0.0).toFloat()
            val absolute = kx >= nx - 0.5f && ky >= ny - 0.5f && kx + kw <= nx + w + 0.5f && ky + kh <= ny + h + 0.5f
            val lab = k.optString("sourceTag").ifBlank { k.optString("kind", "?") }.let { t ->
                val nm = k.optString("name"); if (nm.isNotBlank() && !nm.startsWith("column_")) "$t#$nm" else t
            }
            all.add(Child(if (absolute) kx - nx else kx, if (absolute) ky - ny else ky, kw, kh, lab))
        }
        val shown = all.take(MAX_CHILDREN)

        // ---- نوع التدفّق: من نوع العنصر، وإلا من هندسة الأبناء
        fun infer(): Flow {
            if (all.size < 2) return if (all.isEmpty()) Flow.LEAF else Flow.STACK
            val vertical = (1 until all.size).all { all[it].y >= all[it - 1].y + all[it - 1].h - 0.5f }
            val horizontal = (1 until all.size).all { all[it].x >= all[it - 1].x + all[it - 1].w - 0.5f }
            return when { vertical -> Flow.COLUMN; horizontal -> Flow.ROW; else -> Flow.STACK }
        }
        val flow = when {
            all.isEmpty() -> Flow.LEAF
            kind == "column" || kind == "list" -> Flow.COLUMN
            kind == "row" -> Flow.ROW
            kind == "stack" -> Flow.STACK
            kind == "grid" -> Flow.GRID
            kind == "wrap" -> Flow.WRAP
            else -> infer()
        }

        // ---- الفجوات المقيسة على محور التدفّق
        val gaps = ArrayList<Float>()
        if (flow == Flow.COLUMN) for (i in 1 until shown.size) gaps.add(shown[i].y - (shown[i - 1].y + shown[i - 1].h))
        if (flow == Flow.ROW) for (i in 1 until shown.size) gaps.add(shown[i].x - (shown[i - 1].x + shown[i - 1].w))
        val declaredGap = attrs?.takeIf { it.has("gap") }?.optString("gap")?.let {
            when (it) { "compact" -> 8f; "normal" -> 12f; "comfortable" -> 16f; "spacious" -> 24f; else -> it.toFloatOrNull() }
        }

        // ---- الرقائق
        val chips = ArrayList<Chip>()
        fun add(lane: Lane, keys: List<String>) {
            for (k in keys) {
                if (attrs == null || !attrs.has(k)) continue
                val v = attrs.optString(k).trim()
                if (v.isEmpty()) continue
                val clean = if (v.length > 28) v.take(27) + "…" else v
                chips.add(Chip(lane, if (lane == Lane.BEHAVIOR && k == "onTap") "⚡ onTap $clean" else "$k $clean", if (lane == Lane.STYLE) parseColor(v) else null))
            }
        }
        add(Lane.LAYOUT, layoutKeys); add(Lane.STYLE, styleKeys); add(Lane.BEHAVIOR, behaviorKeys)
        if (attrs != null) {
            val seen = LinkedHashSet<String>()
            for (k in listOf("text", "label", "value", "placeholder", "src")) reWarp.findAll(attrs.optString(k)).forEach { seen.add(it.groupValues[1]) }
            seen.take(6).forEach { chips.add(Chip(Lane.DATA, "{$it}")) }
        }
        return Info(flow, w, h, shown, max(0, all.size - shown.size), declaredGap, gaps, chips)
    }
}

/** خريطة الأبناء: الأبناء الحقيقيون بحجمهم النسبي مع شارات الفجوة (أخضر = مطابقة للمصرَّح، كهرماني = تختلف). */
class IndsinLensView(context: Context) : View(context) {
    private var info: IndsinLens.Info? = null
    private val dp = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val palette = intArrayOf(0xFF4C8DFF.toInt(), 0xFF1DB9A4.toInt(), 0xFF8E5CF7.toInt(), 0xFFFFA000.toInt(), 0xFFE8618C.toInt(), 0xFF7BC043.toInt())

    fun set(i: IndsinLens.Info) { info = i; requestLayout(); invalidate() }

    private fun ratio(i: IndsinLens.Info) = if (i.w > 0f && i.h > 0f) (i.h / i.w).coerceIn(0.12f, 2.2f) else 0.5f

    override fun onMeasure(wSpec: Int, hSpec: Int) {
        val w = MeasureSpec.getSize(wSpec); val i = info
        val h = if (i == null || i.children.isEmpty()) 0 else (w * ratio(i)).toInt().coerceIn((70 * dp).toInt(), (220 * dp).toInt())
        setMeasuredDimension(w, h + if (h > 0) (22 * dp).toInt() else 0)
    }

    private fun fmt(v: Float) = if (abs(v - v.toInt()) < 0.05f) v.toInt().toString() else String.format("%.1f", v)

    override fun onDraw(c: Canvas) {
        val i = info ?: return
        if (i.children.isEmpty()) return
        val top = 18 * dp
        val area = RectF(2 * dp, top, width - 2 * dp, height - 2 * dp)
        val s = min(area.width() / max(i.w, 1f), area.height() / max(i.h, 1f))
        val ox = area.left + (area.width() - i.w * s) / 2f; val oy = area.top
        p.typeface = Typeface.DEFAULT_BOLD; p.textSize = 10f * dp; p.color = 0xFF9AA3B5.toInt(); p.style = Paint.Style.FILL; p.textAlign = Paint.Align.LEFT
        c.drawText("flow · ${i.flow.name.lowercase()}" + (i.declaredGap?.let { " · gap ${fmt(it)}" } ?: "") + (if (i.moreChildren > 0) " · +${i.moreChildren}" else ""), 2 * dp, 12 * dp, p)
        // إطار العنصر
        val frame = RectF(ox, oy, ox + i.w * s, oy + i.h * s)
        p.style = Paint.Style.STROKE; p.strokeWidth = 1.2f * dp; p.color = 0xFF6B7385.toInt()
        p.pathEffect = android.graphics.DashPathEffect(floatArrayOf(5 * dp, 4 * dp), 0f); c.drawRoundRect(frame, 8 * dp, 8 * dp, p); p.pathEffect = null
        i.children.forEachIndexed { idx, ch ->
            val col = palette[idx % palette.size]
            val r = RectF(ox + ch.x * s, oy + ch.y * s, ox + (ch.x + ch.w) * s, oy + (ch.y + ch.h) * s)
            if (r.width() < 2f || r.height() < 2f) return@forEachIndexed
            p.style = Paint.Style.FILL; p.color = (col and 0x00FFFFFF) or 0x40000000; c.drawRoundRect(r, 5 * dp, 5 * dp, p)
            p.style = Paint.Style.STROKE; p.strokeWidth = 1.3f * dp; p.color = col; c.drawRoundRect(r, 5 * dp, 5 * dp, p)
            if (r.width() > 38 * dp && r.height() > 15 * dp) {
                p.style = Paint.Style.FILL; p.typeface = Typeface.MONOSPACE; p.textSize = 9.5f * dp; p.color = 0xFFEAF0FF.toInt()
                val t = ch.label.let { l -> var x = l; while (x.length > 1 && p.measureText(x) > r.width() - 8 * dp) x = x.dropLast(2); if (x.length < l.length) "$x…" else x }
                c.drawText(t, r.left + 5 * dp, r.top + 12 * dp, p)
                if (r.height() > 30 * dp) { p.color = 0xFF9AA3B5.toInt(); c.drawText("${fmt(ch.w)}×${fmt(ch.h)}", r.left + 5 * dp, r.top + 23 * dp, p) }
            }
        }
        // شارات الفجوات بين الأبناء المتتاليين
        i.measuredGaps.forEachIndexed { k, g ->
            if (g < 0.5f) return@forEachIndexed
            val a = i.children[k]
            val vertical = i.flow == IndsinLens.Flow.COLUMN
            val cx = if (vertical) ox + (a.x + a.w / 2) * s else ox + (a.x + a.w + g / 2) * s
            val cy = if (vertical) oy + (a.y + a.h + g / 2) * s else oy + (a.y + a.h / 2) * s
            val match = i.declaredGap?.let { abs(it - g) < 0.6f } ?: true
            val color = if (match) 0xFF1DB9A4.toInt() else 0xFFFFA000.toInt()
            val label = fmt(g); p.typeface = Typeface.MONOSPACE; p.textSize = 9.5f * dp
            val tw = p.measureText(label) + 8 * dp
            val rr = RectF(cx - tw / 2, cy - 7 * dp, cx + tw / 2, cy + 7 * dp)
            p.style = Paint.Style.FILL; p.color = 0xF2101319.toInt(); c.drawRoundRect(rr, 7 * dp, 7 * dp, p)
            p.style = Paint.Style.STROKE; p.strokeWidth = 1f * dp; p.color = color; c.drawRoundRect(rr, 7 * dp, 7 * dp, p)
            p.style = Paint.Style.FILL; p.textAlign = Paint.Align.CENTER; c.drawText(label, cx, cy + 3.4f * dp, p); p.textAlign = Paint.Align.LEFT
        }
    }
}

/** رقائق ملفوفة مجمَّعة بألوان المسارات (layout/style/behavior/data) مع عيّنة لون عند وجودها. */
class IndsinChipsView(context: Context) : View(context) {
    private var chips: List<IndsinLens.Chip> = emptyList()
    private val dp = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = Typeface.MONOSPACE; textSize = 11f * dp }
    private val rects = ArrayList<RectF>()
    private val chipH get() = 22 * dp
    private val gapX get() = 6 * dp
    private val gapY get() = 6 * dp

    fun set(list: List<IndsinLens.Chip>) { chips = list; requestLayout(); invalidate() }

    private fun chipW(c: IndsinLens.Chip) = p.measureText(c.text) + 18 * dp + (if (c.swatch != null) 14 * dp else 0f)

    override fun onMeasure(wSpec: Int, hSpec: Int) {
        val w = MeasureSpec.getSize(wSpec)
        rects.clear()
        var x = 0f; var y = 0f
        for (c in chips) {
            val cw = min(chipW(c), w.toFloat())
            if (x > 0f && x + cw > w) { x = 0f; y += chipH + gapY }
            rects.add(RectF(x, y, x + cw, y + chipH)); x += cw + gapX
        }
        setMeasuredDimension(w, if (chips.isEmpty()) 0 else (y + chipH + 2 * dp).toInt())
    }

    override fun onDraw(c: Canvas) {
        chips.forEachIndexed { i, chip ->
            val r = rects.getOrNull(i) ?: return@forEachIndexed
            val col = chip.lane.argb
            p.style = Paint.Style.FILL; p.color = (col and 0x00FFFFFF) or 0x2E000000; c.drawRoundRect(r, 11 * dp, 11 * dp, p)
            p.style = Paint.Style.STROKE; p.strokeWidth = 1f * dp; p.color = col; c.drawRoundRect(r, 11 * dp, 11 * dp, p)
            var tx = r.left + 9 * dp
            chip.swatch?.let { sw ->
                p.style = Paint.Style.FILL; p.color = sw; c.drawCircle(tx + 5 * dp, r.centerY(), 5 * dp, p)
                p.style = Paint.Style.STROKE; p.color = 0xFFEAF0FF.toInt(); c.drawCircle(tx + 5 * dp, r.centerY(), 5 * dp, p); tx += 14 * dp
            }
            p.style = Paint.Style.FILL; p.color = 0xFFEAF0FF.toInt(); c.drawText(chip.text, tx, r.centerY() + 4 * dp, p)
        }
    }
}
