package com.dlof.rinlang

import org.json.JSONObject

/**
 * «هيكل الصفحة والاتصالات» لمعاينة indsin: يحوّل (أ) شجرة Fabric الحيّة إلى قائمة مسطّحة مزاحة بالمستوى،
 * و(ب) نص المصدر إلى كل ما تتصل به الصفحة: حاويات api/storage (العنوان والمسار والطريقة) · متغيّرات warp ·
 * نداءات الشبكة (httpGet/apiCall/…) · الملفات المضمَّنة والمكتبات · التنقّل بين الصفحات · الوسائط.
 * منطق خالص بلا واجهة كي يُختبر وحده؛ [IndsinLivePanel] يعرضه في حوار وكل سطر ينقل المحرر إلى سطره.
 */
object IndsinStructure {

    /** سطر في القائمة: [header] عنوان قسم (غير قابل للنقر)، و[line] ≤ 0 = بلا انتقال. */
    data class Entry(
        val text: String, val line: Int = 0, val level: Int = 0, val header: Boolean = false,
        /** طبقة خلفية indsin: ألوان الخلفية الفعلية (لون واحد أو تدرّج) تُرسم كعيّنة، و[accent] لون التمييز للصف. غير ظاهرة في المعاينة. */
        val swatch: IntArray? = null, val accent: Int = 0, val gradientAngle: Double = 180.0,
        /** صندوق العنصر (margin/border/padding/content) لمخطط الطبقات الموسَّع؛ null للأقسام والاتصالات. */
        val box: IndsinBoxModel.Box? = null,
        /** عدسة indsin: خريطة الأبناء الحقيقية + رقائق (layout/style/behavior/data). */
        val lens: IndsinLens.Info? = null,
        /** ما فهمه المحلّل من هذا العنصر (مشكلات + السبب + الحل). */
        val insights: List<IndsinInsights.Finding> = emptyList(),
    )

    /** لونا تمييز الطبقة في الهيكل فقط: بنفسجي = الافتراضية، كهرماني = bge (خلفية حدّدها المستخدم). */
    const val ACCENT_DEFAULT = 0xFF8E5CF7.toInt()
    const val ACCENT_BGE = 0xFFFFA000.toInt()

    /** اسما الطبقة (تُمرَّران محلّيّتين من الواجهة؛ الافتراضيان للاختبار المستقل). */
    const val LAYER_NAME = "indsin background layer"
    const val LAYER_NAME_BGE = "indsin bge"

    /**
     * «طبقة خلفية indsin»: طبقة وهمية في قاع الهيكل تمثّل خلفية الصفحة (canvas) — تظهر في الهيكل فقط
     * ولا تُرسم في المعاينة ولا تؤثّر في أبعاد العناصر.
     *  • لم يضف المستخدم خلفية (source = theme | host) ← «indsin background layer» بلون الثيم/المضيف الافتراضي.
     *  • أضاف المستخدم `bg`/`canvas` على الشاشة (source = screen) ← تصبح «indsin bge» بلونه (أو تدرّجه) وتنقل إلى سطر وسم الشاشة.
     */
    fun backgroundLayer(frameJson: String, name: String = LAYER_NAME, nameBge: String = LAYER_NAME_BGE): Entry? {
        val top = try { JSONObject(frameJson) } catch (_: Throwable) { return null }
        val cv = top.optJSONObject("canvas") ?: return null
        val bgHex = cv.optString("background")
        fun parse(h: String): Int? = if (h.length == 7 && h[0] == '#') h.substring(1).toIntOrNull(16)?.let { 0xFF000000.toInt() or it } else null
        val first = parse(bgHex) ?: return null
        val stopsArr = cv.optJSONArray("stops")
        val stops = (0 until (stopsArr?.length() ?: 0)).mapNotNull { parse(stopsArr!!.optString(it)) }
        val colors = if (stops.size >= 2) stops.toIntArray() else intArrayOf(first)
        val user = cv.optString("source") == "screen"
        val hex = if (stops.size >= 2) stops.joinToString("→") { String.format("#%06X", it and 0xFFFFFF) } else bgHex.uppercase()
        val line = if (user) top.optJSONObject("fabric")?.optInt("line", 0) ?: 0 else 0
        return Entry(
            text = (if (user) nameBge else name) + "  " + hex,
            line = line, level = 0, header = false,
            swatch = colors, accent = if (user) ACCENT_BGE else ACCENT_DEFAULT, gradientAngle = cv.optDouble("angle", 180.0),
        )
    }

    private const val MAX_NODES = 400

    // ------------------------------------------------------------------ شجرة العناصر

    fun tree(frameJson: String, layerName: String = LAYER_NAME, layerNameBge: String = LAYER_NAME_BGE): List<Entry> {
        val root = try { JSONObject(frameJson).optJSONObject("fabric") } catch (_: Throwable) { null } ?: return emptyList()
        val out = ArrayList<Entry>()
        backgroundLayer(frameJson, layerName, layerNameBge)?.let { out.add(it) }
        val summaryAt = out.size
        out.add(Entry("", header = true)) // يُستبدل بملخص الصفحة بعد المشي
        val found = IndsinInsights.byNode(IndsinInsights.analyze(frameJson))
        var visit = 0
        var maxDepth = 0; var withPad = 0; var withMargin = 0; var overflow = 0; var count = 0
        fun walk(n: JSONObject, level: Int) {
            if (out.size >= MAX_NODES) return
            val kind = n.optString("sourceTag").ifBlank { n.optString("kind", "?") }
            val name = n.optString("name")
            val a = n.optJSONObject("attrs")
            val hint = a?.optString("text").orEmpty().ifBlank { a?.optString("label").orEmpty() }.trim().take(24)
            val label = StringBuilder(kind)
            if (name.isNotBlank() && !name.startsWith("column_") && !isGenerated(name)) label.append('#').append(name)
            label.append("  ").append(n.optDouble("w", 0.0).toInt()).append('×').append(n.optDouble("h", 0.0).toInt())
            if (hint.isNotEmpty()) label.append("  “").append(hint).append('”')
            if (a?.has("onTap") == true) label.append("  ⚡")
            val bx = IndsinBoxModel.of(n)
            val mine = found[visit++].orEmpty()
            count++; if (level > maxDepth) maxDepth = level
            if (bx.hasPadding) withPad++
            if (bx.hasMargin) withMargin++
            if (bx.overflow) overflow++
            out.add(Entry(label.toString(), n.optInt("line", 0), level, box = bx, lens = IndsinLens.of(n), insights = mine))
            val kids = n.optJSONArray("children") ?: return
            for (i in 0 until kids.length()) kids.optJSONObject(i)?.let { walk(it, level + 1) }
        }
        walk(root, 0)
        out[summaryAt] = Entry(
            "Σ $count  ·  depth ${maxDepth + 1}  ·  padding $withPad  ·  margin $withMargin" + (if (overflow > 0) "  ·  ⚠ overflow $overflow" else "") +
                found.values.sumOf { it.size }.let { if (it > 0) "  ·  ⚠ $it" else "  ·  ✓" },
            0, 0, true,
        )
        if (out.size >= MAX_NODES) out.add(Entry("… (+)", 0, 0))
        return out
    }

    /** أسماء يولّدها المحرك لعناصر مشتقّة (title/label/close…) — تُحذف لتقليل الضجيج. */
    private fun isGenerated(name: String) = Regex("_(title|message|label|close|sep\\d*|item\\d*|p\\d+)$").containsMatchIn(name)

    // ------------------------------------------------------------------ الاتصالات (من المصدر)

    private val reApiStart = Regex("""^\s*@container\.(api|storage)\s*=\s*([A-Za-z_]\w*)""")
    private val reApiEnd = Regex("""^\s*\.end/container\.(api|storage)""")
    private val reLet = Regex("""^\s*let\s+(\w+)\s*=\s*(.+?);?\s*$""")
    private val reWarpTag = Regex("""<warp\s+([^>]*?)/?>""", RegexOption.IGNORE_CASE)
    private val reWarpAttr = Regex("""([A-Za-z_]\w*)\s*=""")
    private val reWarpLet = Regex("""^\s*warp\s+([A-Za-z_]\w*)\s*=""")
    private val reNet = Regex("""\b(httpGet|httpPost|httpPut|httpDelete|apiCall|fetch|download|upload|uploadMedia|pickMedia)\s*\(\s*("[^"]*")?""")
    private val reInclude = Regex("""<(Include|Import|Use)\b[^>]*?\b(src|lib)\s*=\s*\x22([^\x22]+)\x22""", RegexOption.IGNORE_CASE)
    private val reRinSrc = Regex("""<Rin\b[^>]*\bsrc\s*=\s*\x22([^\x22]+)\x22""")
    private val reNav = Regex("""navigate\s*[:=]\s*"?([\w./-]+\.rin|[\w./-]+)"?""")
    private val reLink = Regex("""\b(?:href|src|url)\s*=\s*\x22(https?://[^\x22]+)\x22""")

    fun connections(source: String): List<Entry> {
        val api = ArrayList<Entry>(); val storage = ArrayList<Entry>(); val warps = ArrayList<Entry>()
        val net = ArrayList<Entry>(); val files = ArrayList<Entry>(); val nav = ArrayList<Entry>(); val urls = ArrayList<Entry>()
        var cur: String? = null; var curKind = ""; var curLine = 0; val fields = LinkedHashMap<String, String>()
        fun flush() {
            val n = cur ?: return
            val shown = if (curKind == "api") listOf("baseUrl", "path", "method", "every", "stream").mapNotNull { k -> fields[k]?.let { "$k=${it.trim('"')}" } }
                        else listOf("store", "storeKey", "version", "ttl").mapNotNull { k -> fields[k]?.let { "$k=${it.trim('"')}" } }
            val text = "$n  " + shown.joinToString("  ").ifBlank { "(${fields.size} حقول)" }
            (if (curKind == "api") api else storage).add(Entry(text, curLine, 1))
            cur = null; fields.clear()
        }
        source.lineSequence().forEachIndexed { idx, raw ->
            val ln = idx + 1
            reApiStart.find(raw)?.let { flush(); curKind = it.groupValues[1]; cur = it.groupValues[2]; curLine = ln; return@forEachIndexed }
            if (cur != null) {
                if (reApiEnd.containsMatchIn(raw)) { flush(); return@forEachIndexed }
                reLet.find(raw)?.let { fields[it.groupValues[1]] = it.groupValues[2] }
                return@forEachIndexed
            }
            reWarpTag.find(raw)?.let { m -> reWarpAttr.findAll(m.groupValues[1]).forEach { warps.add(Entry(it.groupValues[1], ln, 1)) } }
            reWarpLet.find(raw)?.let { warps.add(Entry(it.groupValues[1], ln, 1)) }
            reNet.findAll(raw).forEach { m ->
                val target = m.groupValues[2].trim('"')
                net.add(Entry(m.groupValues[1] + "(" + (if (target.isNotEmpty()) target else "…") + ")", ln, 1))
            }
            reInclude.findAll(raw).forEach { files.add(Entry("${it.groupValues[1]} ${it.groupValues[3]}", ln, 1)) }
            reRinSrc.findAll(raw).forEach { files.add(Entry("Rin ${it.groupValues[1]}", ln, 1)) }
            if (raw.contains("navigate")) reNav.findAll(raw).forEach { nav.add(Entry("→ ${it.groupValues[1]}", ln, 1)) }
            reLink.findAll(raw).forEach { urls.add(Entry(it.groupValues[1], ln, 1)) }
        }
        flush()
        val out = ArrayList<Entry>()
        fun section(title: String, items: List<Entry>) { if (items.isNotEmpty()) { out.add(Entry("$title (${items.size})", 0, 0, true)); out.addAll(items) } }
        section("API", api); section("Storage", storage); section("Network", net); section("Warp", warps)
        section("Files / Libs", files); section("Navigate", nav); section("URLs", urls)
        return out
    }
}
