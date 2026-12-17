package com.dlof.rinlang

import org.json.JSONObject
import java.util.Locale
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow

/**
 * «فهم الصفحة»: محلّل خالص لإطار المعاينة يفسّر ما يراه — لا يعرض الأرقام فقط بل يقول ما المشكلة ولماذا وكيف تُصلح،
 * مربوطًا بسطر المصدر. قواعده تعتمد على هندسة المحرك الفعلية (x/y/w/h) وخصائص العقد:
 *  أهداف لمس صغيرة · تباين نص/خلفية · ابن خارج حدود أبيه · حشو أكبر من العنصر · gap مصرَّح يخالف المقيس ·
 *  حجم صفري · أسماء مكرّرة · غلاف زائد · حاوية فارغة · تداخل عميق.
 * للفحص فقط — لا أثر في المعاينة.
 */
object IndsinInsights {

    enum class Severity(val rank: Int, val icon: String, val argb: Int) {
        ERROR(0, "✖", 0xFFFF6B6B.toInt()), WARN(1, "⚠", 0xFFFFA000.toInt()), INFO(2, "ⓘ", 0xFF4C8DFF.toInt())
    }

    /** [why] سبب المشكلة و[fix] الحل المقترح؛ [node] فهرس العقدة بترتيب الزيارة الأمامي (نفس ترتيب [IndsinStructure.tree]). */
    data class Finding(val severity: Severity, val code: String, val title: String, val why: String, val fix: String, val node: Int, val line: Int, val label: String)

    private const val MAX_NODES = 2000
    private const val MIN_TAP = 44f
    private const val MAX_DEPTH = 8

    private val ar get() = Locale.getDefault().language == "ar"
    private fun t(a: String, e: String) = if (ar) a else e

    private fun hex(v: String?): Int? {
        val s = v?.trim() ?: return null
        if (!s.startsWith("#")) return null
        return when (s.length) {
            4 -> (0xFF000000.toInt()) or ((s[1].toString().repeat(2) + s[2].toString().repeat(2) + s[3].toString().repeat(2)).toIntOrNull(16) ?: return null)
            7 -> (0xFF000000.toInt()) or (s.substring(1).toIntOrNull(16) ?: return null)
            else -> null
        }
    }

    private fun lum(c: Int): Double {
        fun ch(v: Int): Double { val x = v / 255.0; return if (x <= 0.03928) x / 12.92 else ((x + 0.055) / 1.055).pow(2.4) }
        return 0.2126 * ch((c shr 16) and 255) + 0.7152 * ch((c shr 8) and 255) + 0.0722 * ch(c and 255)
    }
    fun contrast(a: Int, b: Int): Double { val la = lum(a); val lb = lum(b); return (max(la, lb) + 0.05) / (min(la, lb) + 0.05) }

    fun analyze(frameJson: String): List<Finding> {
        val top = try { JSONObject(frameJson) } catch (_: Throwable) { return emptyList() }
        val root = top.optJSONObject("fabric") ?: return emptyList()
        val canvasBg = hex(top.optJSONObject("canvas")?.optString("background"))
        val out = ArrayList<Finding>()
        val names = HashMap<String, Int>()
        var idx = 0
        val nameFirst = HashMap<String, Int>()

        fun label(n: JSONObject): String {
            val k = n.optString("sourceTag").ifBlank { n.optString("kind", "?") }
            val nm = n.optString("name")
            return if (nm.isNotBlank() && !nm.startsWith("column_")) "$k#$nm" else k
        }

        fun walk(n: JSONObject, depth: Int, parent: JSONObject?, bgAbove: Int?) {
            if (idx >= MAX_NODES) return
            val me = idx++
            val kind = n.optString("kind").lowercase()
            val a = n.optJSONObject("attrs")
            val line = n.optInt("line", 0)
            val lab = label(n)
            val x = n.optDouble("x", 0.0).toFloat(); val y = n.optDouble("y", 0.0).toFloat()
            val w = n.optDouble("w", 0.0).toFloat(); val h = n.optDouble("h", 0.0).toFloat()
            fun add(s: Severity, code: String, title: String, why: String, fix: String) = out.add(Finding(s, code, title, why, fix, me, line, lab))

            // ١) هدف لمس صغير
            if (a?.has("onTap") == true && w > 0 && h > 0 && (w < MIN_TAP || h < MIN_TAP))
                add(Severity.WARN, "tap-small", t("هدف لمس صغير", "Small tap target"),
                    t("العنصر قابل للنقر لكن مقاسه ${w.toInt()}×${h.toInt()} وأقل من ${MIN_TAP.toInt()}dp في أحد الاتجاهين فيصعب لمسه بالإصبع.", "Tappable but only ${w.toInt()}×${h.toInt()}; below ${MIN_TAP.toInt()}dp on one axis, hard to hit with a finger."),
                    t("ارفع min_width/min_height إلى ${MIN_TAP.toInt()} أو أضف padding.", "Set min_width/min_height to ${MIN_TAP.toInt()} or add padding."))

            // ٢) حشو/حدّ أكبر من العنصر
            val bx = IndsinBoxModel.of(n)
            if (bx.overflow)
                add(Severity.ERROR, "pad-overflow", t("الحشو أكبر من العنصر", "Padding exceeds the element"),
                    t("padding+border يلتهمان المحتوى (المحتوى ${bx.contentW.toInt()}×${bx.contentH.toInt()} من ${w.toInt()}×${h.toInt()}).", "padding+border consume the content (content ${bx.contentW.toInt()}×${bx.contentH.toInt()} of ${w.toInt()}×${h.toInt()})."),
                    t("قلّل padding/border أو كبّر العنصر.", "Reduce padding/border or enlarge the element."))

            // ٣) حجم صفري
            if ((w <= 0f || h <= 0f) && kind != "spacer" && kind != "divider" && parent != null)
                add(Severity.WARN, "zero-size", t("حجم صفري", "Zero size"),
                    t("العنصر يُرسم بمقاس ${w.toInt()}×${h.toInt()} فلا يظهر.", "Laid out at ${w.toInt()}×${h.toInt()}, so it is invisible."),
                    t("حدّد width/height أو أعطه محتوى.", "Give it width/height or some content."))

            // ٤) تباين النص مع الخلفية الفعلية
            val bgHere = hex(a?.optString("bg")) ?: hex(a?.optString("background")) ?: bgAbove
            val fg = if (kind == "text" || kind == "button" || kind == "link") hex(a?.optString("color")) else null
            val bgEff = bgHere ?: canvasBg
            if (fg != null && bgEff != null) {
                val cr = contrast(fg, bgEff)
                if (cr < 3.0) add(Severity.WARN, "contrast", t("تباين منخفض", "Low contrast"),
                    t("نسبة التباين %.1f:1 بين النص والخلفية؛ المقروء يحتاج ≥ 4.5 (≥ 3 للخط الكبير).".format(cr), "Contrast is %.1f:1; readable text needs ≥ 4.5 (≥ 3 for large text).".format(cr)),
                    t("غيّر color أو bg لعنصر أو أبيه.", "Change color, or the bg of this element or its parent."))
            }

            // ٥) أبناء: خروج عن الحدود · gap مخالف · غلاف زائد · حاوية فارغة · تكرار الأسماء
            val kids = n.optJSONArray("children")
            val kidList = (0 until (kids?.length() ?: 0)).mapNotNull { kids!!.optJSONObject(it) }
            val container = kind in setOf("column", "row", "stack", "grid", "wrap", "box", "card", "object")
            if (container && kidList.isEmpty() && a?.optString("text").isNullOrBlank() && a?.optString("label").isNullOrBlank())
                add(Severity.INFO, "empty", t("حاوية فارغة", "Empty container"), t("لا أبناء ولا نص.", "No children and no text."), t("احذفها أو أضف محتوى.", "Remove it or add content."))
            if (kind in setOf("column", "row") && kidList.size == 1 && a != null && listOf("gap", "padding", "bg", "radius", "border", "onTap", "align", "justify").none { a.has(it) })
                add(Severity.INFO, "wrapper", t("غلاف زائد", "Redundant wrapper"), t("$kind بابن واحد وبلا أي خاصية فلا يضيف شيئًا.", "A $kind with one child and no attributes adds nothing."), t("استبدله بابنه مباشرة.", "Replace it with its child."))
            if (depth == MAX_DEPTH + 1)
                add(Severity.INFO, "deep", t("تداخل عميق", "Deep nesting"), t("العمق ${depth + 1} أكبر من $MAX_DEPTH؛ يثقل التخطيط ويصعّب القراءة.", "Depth ${depth + 1} exceeds $MAX_DEPTH; slows layout and hurts readability."), t("قسّمه إلى مكوّنات (Define).", "Extract parts into components (Define)."))

            if (container && kidList.isNotEmpty() && w > 0 && h > 0) {
                val lens = IndsinLens.of(n)
                val declared = lens.declaredGap
                val gaps = lens.measuredGaps
                if (declared != null && gaps.isNotEmpty()) {
                    val bad = gaps.firstOrNull { abs(it - declared) > 0.6f }
                    if (bad != null) add(Severity.INFO, "gap-mismatch", t("gap مختلف عن المقيس", "gap differs from measured"),
                        t("المصرَّح ${declared.toInt()} لكن بين الأبناء ${bad.toInt()}؛ غالبًا هامش (margin) لأحدهم أو محاذاة توزّع المساحة.", "Declared ${declared.toInt()} but children are ${bad.toInt()} apart; likely a child margin or space-distributing justify."),
                        t("افحص margin الأبناء و justify.", "Check child margins and justify."))
                }
                for (k in kidList) {
                    val kx = k.optDouble("x", 0.0).toFloat(); val ky = k.optDouble("y", 0.0).toFloat()
                    val kw = k.optDouble("w", 0.0).toFloat(); val kh = k.optDouble("h", 0.0).toFloat()
                    // إحداثيات نسبية للأب (تقع كلها داخل [0,w]×[0,h]) لا تتجاوز بالتعريف؛ المطلقة تُقارن بحدّ الأب.
                    val relative = (kx < x - 0.5f || ky < y - 0.5f) && kx + kw <= w + 0.5f && ky + kh <= h + 0.5f
                    val over = if (relative) 0f else max(max(x - kx, y - ky), max(kx + kw - (x + w), ky + kh - (y + h)))
                    if (over > 1.5f && kw > 0 && kh > 0) {
                        out.add(Finding(Severity.WARN, "out-of-bounds", t("ابن خارج حدود أبيه", "Child outside its parent"),
                            t("يتجاوز الحدّ بنحو ${over.toInt()}dp فيُقصّ أو يتداخل مع ما حوله.", "Exceeds the edge by about ${over.toInt()}dp and gets clipped or overlaps."),
                            t("قلّل عرضه/ارتفاعه أو فعّل التمرير/الالتفاف (wrap).", "Reduce its size or use scrolling/wrap."),
                            me, k.optInt("line", 0), label(k)))
                        break // مرة واحدة لكل أب
                    }
                }
            }
            val nm = n.optString("name")
            if (nm.isNotBlank() && !nm.startsWith("column_") && !Regex("_(title|message|label|close|sep\\d*|item\\d*|p\\d+)$").containsMatchIn(nm)) {
                val first = nameFirst[nm]
                if (first == null) nameFirst[nm] = me
                else if (names.put(nm, 1) == null) add(Severity.WARN, "dup-name", t("اسم مكرّر", "Duplicate name"),
                    t("الاسم #$nm مستعمل أكثر من مرة؛ تعارض في الربط والاختبار.", "#$nm is used more than once; breaks binding and tests."), t("أعطِ كل عنصر اسمًا فريدًا.", "Give each element a unique name."))
            }

            for (k in kidList) walk(k, depth + 1, n, bgHere)
        }
        walk(root, 0, null, null)
        return out
    }

    fun byNode(findings: List<Finding>): Map<Int, List<Finding>> = findings.groupBy { it.node }

    /** قائمة صفحة كاملة مرتّبة بالخطورة، جاهزة لـ showEntries (كل صف ينقل المحرر إلى سطره). */
    fun entries(findings: List<Finding>): List<IndsinStructure.Entry> {
        if (findings.isEmpty()) return listOf(IndsinStructure.Entry(t("✓ لا مشكلات ظاهرة", "✓ No issues found"), 0, 0, true))
        val out = ArrayList<IndsinStructure.Entry>()
        for (sev in Severity.values()) {
            val g = findings.filter { it.severity == sev }
            if (g.isEmpty()) continue
            out.add(IndsinStructure.Entry("${sev.icon} ${sev.name.lowercase()} (${g.size})", 0, 0, true))
            g.forEach { f -> out.add(IndsinStructure.Entry("${f.title} — ${f.label}\n${f.why}\n→ ${f.fix}", f.line, 1, accent = sev.argb)) }
        }
        return out
    }
}
