package com.dlof.rinlang

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.view.View
import org.json.JSONObject
import kotlin.math.max
import kotlin.math.min

/**
 * «طبقات الصندوق» لعنصر indsin: margin ← border ← padding ← content كحلقات متداخلة بأسلوب indsin
 * (زوايا مدوّرة، ألوان شفافة، شارات أرقام) — للفحص فقط، لا تُرسم في المعاينة.
 * القيم تُقرأ من خصائص العقدة (padding/margin + _x/_y/_left/_top/_right/_bottom + border + radius)
 * بنفس قواعد المحرك: رقم · أو رمز تباعد compact/normal/comfortable/spacious · أو نسبة % من عرض العنصر.
 */
object IndsinBoxModel {

    /** كل جهة بترتيب: يسار، أعلى، يمين، أسفل. */
    data class Box(
        val margin: FloatArray, val border: Float, val padding: FloatArray,
        val w: Float, val h: Float, val radius: Float, val kind: String, val name: String,
    ) {
        /** المحتوى = صندوق الحدّ − الحدّ − الحشو (لا يقلّ عن 0). */
        val contentW get() = max(0f, w - 2 * border - padding[0] - padding[2])
        val contentH get() = max(0f, h - 2 * border - padding[1] - padding[3])
        /** الحجم الخارجي = صندوق الحدّ + الهوامش. */
        val outerW get() = w + margin[0] + margin[2]
        val outerH get() = h + margin[1] + margin[3]
        val hasMargin get() = margin.any { it > 0f }
        val hasPadding get() = padding.any { it > 0f }
        /** هل الحشو والحدّ أكبر من العنصر نفسه (محتوى مقصوص)؟ */
        val overflow get() = w - 2 * border - padding[0] - padding[2] < 0f || h - 2 * border - padding[1] - padding[3] < 0f
        /** صيغة مختصرة على نمط CSS: «16» أو «8 16» أو «8 16 4 16» (أعلى يمين أسفل يسار). */
        private fun short(v: FloatArray): String {
            fun f(x: Float) = if (x == x.toInt().toFloat()) x.toInt().toString() else String.format("%.1f", x)
            val (l, t, r, b) = listOf(v[0], v[1], v[2], v[3])
            return when {
                l == t && t == r && r == b -> f(t)
                t == b && l == r -> "${f(t)} ${f(l)}"
                else -> "${f(t)} ${f(r)} ${f(b)} ${f(l)}"
            }
        }
        val marginText get() = short(margin)
        val paddingText get() = short(padding)
    }

    private val tokens = mapOf("compact" to 8f, "normal" to 12f, "comfortable" to 16f, "spacious" to 24f)

    private fun num(attrs: JSONObject?, key: String, base: Float): Float? {
        if (attrs == null || !attrs.has(key)) return null
        val raw = attrs.opt(key)
        if (raw is Number) return raw.toFloat()
        val s = raw?.toString()?.trim() ?: return null
        tokens[s]?.let { return it }
        if (s.endsWith("%")) return s.dropLast(1).toFloatOrNull()?.let { base * it / 100f }
        return s.removeSuffix("px").toFloatOrNull()
    }

    private fun sides(attrs: JSONObject?, prefix: String, def: Float, base: Float): FloatArray {
        val all = num(attrs, prefix, base) ?: def
        val x = num(attrs, "${prefix}_x", base) ?: all
        val y = num(attrs, "${prefix}_y", base) ?: all
        return floatArrayOf(
            max(0f, num(attrs, "${prefix}_left", base) ?: x), max(0f, num(attrs, "${prefix}_top", base) ?: y),
            max(0f, num(attrs, "${prefix}_right", base) ?: x), max(0f, num(attrs, "${prefix}_bottom", base) ?: y),
        )
    }

    fun of(node: JSONObject): Box {
        val attrs = node.optJSONObject("attrs")
        val kind = node.optString("sourceTag").ifBlank { node.optString("kind", "?") }
        val w = node.optDouble("w", 0.0).toFloat(); val h = node.optDouble("h", 0.0).toFloat()
        // افتراضي المحرك: Card/Object = 12 والبقية 0 (الأوراق لا تدعم الحشو).
        val padDef = if (kind.equals("Card", true) || kind.equals("Object", true) || node.optString("kind").equals("card", true) || node.optString("kind").equals("object", true)) 12f else 0f
        val border = max(0f, num(attrs, "border", w) ?: 0f)
        return Box(
            margin = sides(attrs, "margin", 0f, w), border = border, padding = sides(attrs, "padding", padDef, w),
            w = w, h = h, radius = max(0f, num(attrs, "radius", w) ?: 0f), kind = kind, name = node.optString("name"),
        )
    }
}

/** مخطط الصندوق: أربع حلقات بألوان indsin المميّزة مع شارات القيم. */
class IndsinBoxModelView(context: Context) : View(context) {
    private var box: IndsinBoxModel.Box? = null
    private val dp = resources.displayMetrics.density
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val stroke = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE; strokeWidth = 1.5f * dp }
    private val label = Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = Typeface.MONOSPACE; textSize = 11f * dp; textAlign = Paint.Align.CENTER }
    private val title = Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = Typeface.DEFAULT_BOLD; textSize = 10f * dp; textAlign = Paint.Align.LEFT }

    // أبعاد الطبقات في الفحص فقط: بنفسجي margin · كهرماني border · أخضر مائل للزرقة padding · أزرق content.
    private val cMargin = 0xFF8E5CF7.toInt(); private val cBorder = 0xFFFFA000.toInt()
    private val cPadding = 0xFF1DB9A4.toInt(); private val cContent = 0xFF4C8DFF.toInt()

    fun setNode(node: JSONObject) = setBox(IndsinBoxModel.of(node))
    fun setBox(b: IndsinBoxModel.Box) { box = b; requestLayout(); invalidate() }

    override fun onMeasure(wSpec: Int, hSpec: Int) {
        val w = MeasureSpec.getSize(wSpec)
        setMeasuredDimension(w, (190 * dp).toInt())
    }

    private fun fmt(v: Float) = if (v == v.toInt().toFloat()) v.toInt().toString() else String.format("%.1f", v)

    private fun drawRing(r: RectF, color: Int, corner: Float, dashed: Boolean, name: String) {
        fill.color = (color and 0x00FFFFFF) or 0x2E000000
        canvas!!.drawRoundRect(r, corner, corner, fill)
        stroke.color = color
        stroke.pathEffect = if (dashed) android.graphics.DashPathEffect(floatArrayOf(6 * dp, 4 * dp), 0f) else null
        canvas!!.drawRoundRect(r, corner, corner, stroke)
        title.color = color
        canvas!!.drawText(name, r.left + 8 * dp, r.top + 12 * dp, title)
    }

    private var canvas: Canvas? = null

    private fun chip(text: String, cx: Float, cy: Float, color: Int) {
        label.color = color
        val tw = label.measureText(text) + 10 * dp
        val r = RectF(cx - tw / 2, cy - 9 * dp, cx + tw / 2, cy + 9 * dp)
        fill.color = 0xE6101319.toInt(); canvas!!.drawRoundRect(r, 9 * dp, 9 * dp, fill)
        canvas!!.drawText(text, cx, cy + 4 * dp, label)
    }

    override fun onDraw(c: Canvas) {
        val b = box ?: return
        canvas = c
        // الحلقات بتناسب ثابت مع بعضها (الأرقام الحقيقية في الشارات) كي يبقى المخطط مقروءًا لأي مقاس.
        val pad = 6 * dp
        val ring = (34 * dp).coerceAtMost(min(width, height) / 6f)
        val outer = RectF(pad, pad, width - pad, height - pad)
        val bR = RectF(outer).apply { inset(ring, ring) }
        val pR = RectF(bR).apply { inset(ring * 0.8f, ring * 0.8f) }
        val cR = RectF(pR).apply { inset(ring * 1.05f, ring * 1.05f) }
        drawRing(outer, cMargin, 14 * dp, true, "margin")
        drawRing(bR, cBorder, (10 * dp + min(b.radius, 12f) * dp * 0.3f), false, "border")
        drawRing(pR, cPadding, 8 * dp, true, "padding")
        drawRing(cR, cContent, 6 * dp, false, "")
        label.color = if (b.overflow) 0xFFFF6B6B.toInt() else 0xFFEAF0FF.toInt(); label.textSize = 13f * dp
        c.drawText("${fmt(b.contentW)} × ${fmt(b.contentH)}", cR.centerX(), cR.centerY() + 5 * dp, label)
        label.textSize = 11f * dp
        fun four(v: FloatArray, r: RectF, inner: Float, color: Int) {
            chip(fmt(v[1]), r.centerX(), r.top + inner, color); chip(fmt(v[3]), r.centerX(), r.bottom - inner, color)
            chip(fmt(v[0]), r.left + inner, r.centerY(), color); chip(fmt(v[2]), r.right - inner, r.centerY(), color)
        }
        four(b.margin, outer, ring * 0.5f + 4 * dp, cMargin)
        val bv = floatArrayOf(b.border, b.border, b.border, b.border)
        four(bv, bR, ring * 0.4f, cBorder)
        four(b.padding, pR, ring * 0.52f, cPadding)
        canvas = null
    }
}
