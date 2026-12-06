package com.dlof.rinlang

import java.io.ByteArrayOutputStream
import java.io.File
import java.security.MessageDigest
import java.util.zip.GZIPOutputStream

/**
 * Panda rin داخل RinStudio — منطق خالص (بلا Android) لمشروعي «تطبيق لينكس» و«تطبيق طرفية».
 *
 *  • القوالب: Panda.toml + .PANDALIKE + src/main.rin + assets/icon.svg (نفس تخطيط panda-rin/templates).
 *  • .PANDALIKE: علامة المشروع الإلزامية (format=1, targets=deb,terminal) — انظر panda-rin/docs/PANDALIKE.md.
 *  • كتابة حزمة .deb بوضع script (Architecture: all؛ /usr/bin/<name> يشغّل `panda app-run`) — لا تشغيل لأي شيء هنا.
 *  • تحضير ملف تمهيد app_* لتشغيل تطبيقات الطرفية (المصدر: assets/panda/panda_app_shim.rin).
 */
object PandaProject {
    const val MARKER = ".PANDALIKE"
    const val FORMAT = "1"
    const val TARGET_DEB = "deb"
    const val TARGET_TERMINAL = "terminal"
    const val PANDA_VERSION = "0.3"

    // ------------------------------------------------------------------ الأسماء

    private fun isAlnumLower(c: Char) = c in 'a'..'z' || c in '0'..'9'

    /** نفس قاعدة Panda: حرفان على الأقل، يبدأ بحرف/رقم صغير، ثم a-z 0-9 + - . */
    fun isValidPkgName(n: String): Boolean {
        if (n.length < 2 || !isAlnumLower(n[0])) return false
        return n.all { isAlnumLower(it) || it == '+' || it == '-' || it == '.' }
    }

    /** اسم مشروع RinStudio ← اسم حزمة صالح (أحرف لاتينية صغيرة؛ غيرها يصير «-»). */
    fun toPkgName(projectName: String): String {
        val cleaned = projectName.trim().lowercase()
            .map { c -> if (isAlnumLower(c) || c == '+' || c == '.') c else '-' }
            .joinToString("")
            .replace(Regex("-+"), "-")
            .trim('-', '.', '+')
        return if (isValidPkgName(cleaned)) cleaned else "rin-app"
    }

    fun titleCase(pkgName: String): String =
        pkgName.split('-', '.', '+').filter { it.isNotEmpty() }
            .joinToString(" ") { it.replaceFirstChar { ch -> ch.uppercaseChar() } }

    // ------------------------------------------------------------------ .PANDALIKE

    fun pandalikeText(targets: List<String>): String =
        "# .PANDALIKE — علامة مشروع Panda (إلزامية؛ يقرؤها Panda وRinStudio). لا تحذفها.\n" +
            "# format  : إصدار الصيغة\n" +
            "# targets : deb = يُصدَّر حزمة .deb لينكس | terminal = يعمل داخل طرفية RinStudio\n" +
            "format=$FORMAT\ntargets=${targets.joinToString(",")}\n"

    /** key=value، وأسطر # تعليقات. */
    fun parsePandalike(text: String): Map<String, String> {
        val out = LinkedHashMap<String, String>()
        for (raw in text.replace("\r", "").split("\n")) {
            val ln = raw.trim()
            if (ln.isEmpty() || ln.startsWith("#")) continue
            val eq = ln.indexOf('=')
            if (eq < 1) continue
            out[ln.substring(0, eq).trim()] = ln.substring(eq + 1).trim()
        }
        return out
    }

    /** يتحقق من .PANDALIKE ويُرجع الأهداف، أو يرمي IllegalArgumentException برسالة واضحة. */
    fun targetsOf(dir: File): List<String> {
        val f = File(dir, MARKER)
        require(f.isFile) { "ينقص الملف الإلزامي $MARKER" }
        val kv = parsePandalike(f.readText())
        require(kv["format"] == FORMAT) { "$MARKER: format يجب أن يكون $FORMAT" }
        val out = ArrayList<String>()
        for (t in (kv["targets"] ?: "").split(",").map { it.trim() }.filter { it.isNotEmpty() }) {
            require(t == TARGET_DEB || t == TARGET_TERMINAL) { "$MARKER: هدف غير معروف '$t' (المتاح: deb, terminal)" }
            if (t !in out) out.add(t)
        }
        require(out.isNotEmpty()) { "$MARKER: targets فارغ — اكتب deb و/أو terminal" }
        return out
    }

    /** هل المجلد مشروع Panda صالح (Panda.toml + .PANDALIKE سليم) ويسمح بالهدف [target]؟ */
    fun allows(dir: File, target: String): Boolean =
        File(dir, "Panda.toml").isFile && runCatching { target in targetsOf(dir) }.getOrDefault(false)

    // ------------------------------------------------------------------ Panda.toml (مجموعة جزئية من TOML)

    class Manifest(
        val name: String, val version: String, val description: String, val authors: List<String>,
        val license: String, val entry: String, val kind: String, val maintainer: String,
        val include: List<String>, val homepage: String, val section: String, val priority: String,
        val depends: List<String>, val desktopEnable: Boolean, val desktopName: String,
        val desktopComment: String, val desktopCategories: String, val desktopIcon: String,
        val desktopKeywords: String, val targets: List<String>
    )

    private fun stripComment(line: String): String {
        var inQ = false
        var i = 0
        while (i < line.length) {
            val c = line[i]
            if (c == '\\' && inQ) { i += 2; continue }
            if (c == '"') inQ = !inQ
            if (c == '#' && !inQ) return line.substring(0, i)
            i++
        }
        return line
    }

    private fun unquote(s: String): String {
        val b = StringBuilder()
        var i = 1
        while (i < s.length - 1) {
            val c = s[i]
            if (c == '\\' && i + 1 < s.length - 1) {
                when (val n = s[i + 1]) { 'n' -> b.append('\n'); 't' -> b.append('\t'); else -> b.append(n) }
                i += 2
            } else { b.append(c); i++ }
        }
        return b.toString()
    }

    private fun splitArray(inner: String): List<String> {
        val parts = ArrayList<String>()
        val cur = StringBuilder()
        var inQ = false
        var i = 0
        while (i < inner.length) {
            val c = inner[i]
            if (c == '\\' && inQ && i + 1 < inner.length) { cur.append(c).append(inner[i + 1]); i += 2; continue }
            if (c == '"') inQ = !inQ
            if (c == ',' && !inQ) { parts.add(cur.toString().trim()); cur.setLength(0) } else cur.append(c)
            i++
        }
        if (cur.toString().isNotBlank()) parts.add(cur.toString().trim())
        return parts.filter { it.isNotEmpty() }
    }

    private fun parseValue(v: String): Any = when {
        v.startsWith("\"") && v.endsWith("\"") && v.length >= 2 -> unquote(v)
        v == "true" -> true
        v == "false" -> false
        v.startsWith("[") && v.endsWith("]") -> splitArray(v.substring(1, v.length - 1)).map { parseValue(it) }
        else -> v
    }

    private fun parseToml(text: String): Map<String, Map<String, Any>> {
        val out = LinkedHashMap<String, MutableMap<String, Any>>()
        var cur = out.getOrPut("") { LinkedHashMap() }
        for (raw in text.replace("\r", "").split("\n")) {
            val line = stripComment(raw).trim()
            if (line.isEmpty()) continue
            if (line.startsWith("[") && line.endsWith("]") && !line.contains("=")) {
                cur = out.getOrPut(line.substring(1, line.length - 1).trim()) { LinkedHashMap() }
                continue
            }
            val eq = line.indexOf('=')
            if (eq < 1) continue
            cur[line.substring(0, eq).trim()] = parseValue(line.substring(eq + 1).trim())
        }
        return out
    }

    private fun Map<String, Any>?.str(key: String, dflt: String = ""): String = (this?.get(key) as? String) ?: dflt
    private fun Map<String, Any>?.list(key: String): List<String> =
        ((this?.get(key) as? List<*>)?.filterIsInstance<String>()) ?: emptyList()

    /** يقرأ Panda.toml + .PANDALIKE؛ يرمي IllegalArgumentException عند أي خطأ. */
    fun readManifest(dir: File): Manifest {
        val toml = File(dir, "Panda.toml")
        require(toml.isFile) { "لا يوجد Panda.toml" }
        val doc = parseToml(toml.readText())
        val pk = doc["package"] ?: throw IllegalArgumentException("Panda.toml: القسم [package] مفقود")
        val name = pk.str("name")
        require(isValidPkgName(name)) { "Panda.toml: اسم الحزمة '$name' غير صالح (أحرف صغيرة وأرقام و - + . فقط، حرفان على الأقل)" }
        val version = pk.str("version", "0.1.0")
        require(version.isNotEmpty() && version[0].isDigit()) { "Panda.toml: version يجب أن يبدأ برقم" }
        val bd = doc["build"]
        val dk = doc["desktop"]
        val dbs = doc["deb"]
        val authors = pk.list("authors")
        var maint = pk.str("maintainer")
        if (maint.isEmpty() && authors.isNotEmpty()) maint = authors[0]
        if (maint.isEmpty()) maint = "RinStudio user <user@localhost>"
        if (!maint.contains("<") || !maint.contains(">")) maint = "$maint <user@localhost>"
        val kind = pk.str("kind", "terminal")
        val desc = pk.str("description", name)
        return Manifest(
            name = name, version = version, description = desc, authors = authors,
            license = pk.str("license", "MIT"), entry = pk.str("entry", "src/main.rin"), kind = kind,
            maintainer = maint,
            include = if (bd?.containsKey("include") == true) bd.list("include") else listOf("src", "assets"),
            homepage = pk.str("homepage"), section = pk.str("section", "utils"),
            priority = dbs.str("priority", "optional"), depends = dbs.list("depends"),
            desktopEnable = (dk?.get("enable") as? Boolean) ?: true,
            desktopName = dk.str("name", titleCase(name)),
            desktopComment = dk.str("comment", desc),
            desktopCategories = dk.str("categories", "Utility;"),
            desktopIcon = dk.str("icon"),
            desktopKeywords = dk.str("keywords"),
            targets = targetsOf(dir)
        )
    }

    // ------------------------------------------------------------------ إنشاء المشروع (قوالب)

    private fun tomlFor(name: String, title: String, author: String, desc: String) =
        "# Panda.toml — ملف مشروع Panda rin\n[package]\nname = \"$name\"\nversion = \"0.1.0\"\n" +
            "description = \"$desc\"\nauthors = [\"$author\"]\nlicense = \"MIT\"\nentry = \"src/main.rin\"\n" +
            "kind = \"terminal\"\n\n[build]\nmode = \"standalone\"\ninclude = [\"src\", \"assets\"]\n\n" +
            "[desktop]\nenable = true\nname = \"$title\"\ncategories = \"Utility;\"\nicon = \"assets/icon.svg\"\n\n[deb]\ndepends = []\n"

    private const val ICON_SVG =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 64 64\"><rect width=\"64\" height=\"64\" rx=\"14\" fill=\"#2b2d42\"/>" +
            "<text x=\"32\" y=\"43\" font-size=\"30\" text-anchor=\"middle\" fill=\"#ffffff\" font-family=\"sans-serif\">R</text></svg>\n"

    private val TERMINAL_MAIN = """// {{title}} — تطبيق طرفية: عدّاد يُحفظ بين التشغيلات. يعمل كما هو في طرفية RinStudio وعلى لينكس.
// الوسائط:  app_args()   الحفظ: app_write/app_read   (نفس الواجهة في الموضعين)
let FILE = "counter.txt";

fun load() {
    if (!app_exists(FILE)) { return 0; }
    let n = toNumber(trim(app_read(FILE)));
    if (n == nil) { return 0; }
    return n;
}

let count = load();
let args = app_args();
if (len(args) > 0 && args[0] == "reset") { count = 0; app_write(FILE, "0\n"); print "تم التصفير"; }
else if (len(args) > 0 && args[0] == "show") { print app_name() + ": " + count; }
else {
    let running = true;
    while (running) {
        print "";
        print "== {{title}} v" + app_version() + " ==  العدّاد: " + count;
        print "[+] زيادة   [-] إنقاص   [r] تصفير   [q] خروج";
        let c = trim(input("> "));
        if (c == "+") { count = count + 1; }
        else if (c == "-") { count = count - 1; }
        else if (c == "r") { count = 0; }
        else if (c == "q") { running = false; }
        app_write(FILE, count + "\n");
    }
}
"""

    private val LINUX_MAIN = """// {{title}} — تطبيق لينكس. يُبنى حزمة .deb؛ RinStudio لا يشغّله (بناء فقط).
print app_name() + " v" + app_version();
let a = app_args();
if (len(a) == 0) { print "لا وسائط. جرّب: " + app_name() + " مرحبا"; }
else { for (let i = 0; i < len(a); i = i + 1) { print (i + 1) + ": " + a[i]; } }
app_write("last-run.txt", "تم التشغيل\n");
"""

    private const val GITIGNORE = "target/\n.panda/\n.panda-term.rin\n"

    /**
     * يكتب هيكل مشروع Panda داخل [dir] (موجود وفارغ). يرمي IllegalArgumentException لو النوع ليس من أنواع Panda.
     * main.rin الجذري رمزي فقط (تتطلبه آلية التصدير/الاستيراد في RinStudio)؛ التطبيق الحقيقي في src/main.rin.
     */
    fun scaffold(dir: File, projectName: String, type: ProjectType, author: String = "") {
        require(type == ProjectType.LINUX_APP || type == ProjectType.TERMINAL_APP) { "ليس نوع Panda" }
        val pkg = toPkgName(projectName)
        val title = titleCase(pkg)
        val who = author.trim().ifEmpty { "RinStudio user" }.let { if (it.contains("<")) it else "$it <user@localhost>" }
        val isTerm = type == ProjectType.TERMINAL_APP
        val desc = if (isTerm) "$title — تطبيق طرفية مكتوب بلغة rin (يعمل في طرفية RinStudio وعلى لينكس)"
        else "$title — تطبيق لينكس مكتوب بلغة rin (يُبنى حزمة deb ولا يُشغَّل داخل RinStudio)"
        File(dir, "src").mkdirs(); File(dir, "assets").mkdirs()
        File(dir, "Panda.toml").writeText(tomlFor(pkg, title, who, desc))
        File(dir, MARKER).writeText(pandalikeText(if (isTerm) listOf(TARGET_TERMINAL, TARGET_DEB) else listOf(TARGET_DEB)))
        File(dir, "src/main.rin").writeText((if (isTerm) TERMINAL_MAIN else LINUX_MAIN).replace("{{title}}", title))
        File(dir, "assets/icon.svg").writeText(ICON_SVG)
        File(dir, ".gitignore").writeText(GITIGNORE)
        File(dir, "README.md").writeText(
            if (isTerm) "# $title\n\nتطبيق **طرفية** (Panda rin). في طرفية RinStudio: `panda run $pkg`.\n" +
                "الهدفان في `.PANDALIKE`: `terminal` و`deb`.\n"
            else "# $title\n\nتطبيق **لينكس** (Panda rin) — بناء فقط: More ← Export Linux app (.deb). لا زر تشغيل.\n" +
                "الهدف في `.PANDALIKE`: `deb` فقط.\n"
        )
        // رمزي: تتطلبه آلية تصدير/استيراد .rinproj؛ لا يُنفَّذ كتطبيق Panda
        File(dir, "main.rin").writeText(
            "// مشروع Panda: ${projectName.trim()}\n" +
                "// ${if (isTerm) "تطبيق طرفية — شغّله من الطرفية: panda run $pkg" else "تطبيق لينكس — بناء فقط (More ← Export Linux app)"}\n" +
                "// التطبيق الفعلي في src/main.rin، والإعدادات في Panda.toml و$MARKER.\n"
        )
    }

    // ------------------------------------------------------------------ تشغيل الطرفية (تمهيد app_*)

    fun rinStr(s: String): String =
        "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", "\\n").replace("\r", "") + "\""

    /** نص التمهيد: السطر الأول من الشيم (let __panda = ...) يُستبدل باسم التطبيق وإصداره ووسائطه. */
    fun termPrelude(shim: String, name: String, version: String, args: List<String>): String {
        val head = "let __panda = {name: ${rinStr(name)}, version: ${rinStr(version)}, " +
            "args: [${args.joinToString(", ") { rinStr(it) }}], exit: 0};"
        val lines = shim.split("\n").toMutableList()
        if (lines.isNotEmpty() && lines[0].startsWith("let __panda =")) lines[0] = head else lines.add(0, head)
        return lines.joinToString("\n")
    }

    // ------------------------------------------------------------------ كتابة .deb (وضع script)

    class DebFile(val dest: String, val bytes: ByteArray, val mode: Int)
    class BuildResult(val fileName: String, val bytes: ByteArray, val paths: List<String>)

    private fun gzip(b: ByteArray): ByteArray {
        val o = ByteArrayOutputStream()
        GZIPOutputStream(o).use { it.write(b) }
        return o.toByteArray()
    }

    private fun walk(root: File, destBase: String, out: MutableList<DebFile>) {
        val names = root.list()?.sorted() ?: return
        for (n in names) {
            val f = File(root, n)
            if (n == ".DS_Store") continue
            if (f.isDirectory) walk(f, "$destBase/$n", out)
            else if (f.isFile) out.add(DebFile("$destBase/$n", f.readBytes(), 0b110_100_100))
        }
    }

    /** يجمع ملفات الحزمة من مجلد المشروع. يرمي IllegalArgumentException لو المشروع لا يسمح بـ deb أو ينقصه ملف. */
    fun collect(dir: File): Pair<Manifest, List<DebFile>> {
        val m = readManifest(dir)
        require(TARGET_DEB in m.targets) { "هذا المشروع لا يسمح بالهدف deb ($MARKER: targets=${m.targets.joinToString(",")})" }
        require(File(dir, m.entry).isFile) { "ملف الدخول غير موجود: ${m.entry}" }
        val data = "/usr/share/${m.name}"
        val files = ArrayList<DebFile>()
        files.add(DebFile("/usr/bin/${m.name}", "#!/bin/sh\nexec panda app-run $data \"\$@\"\n".toByteArray(), 0b111_101_101))
        files.add(DebFile("$data/panda-app.conf", "name=${m.name}\nversion=${m.version}\nentry=${m.entry}\n".toByteArray(), 0b110_100_100))
        var include = m.include
        if (include.none { it == m.entry || m.entry.startsWith("$it/") }) include = include + m.entry
        for (inc in include) {
            val p = File(dir, inc)
            require(!inc.startsWith("/") && !inc.split("/").contains("..")) { "build.include غير آمن: $inc" }
            if (p.isDirectory) walk(p, "$data/$inc", files)
            else if (p.isFile) files.add(DebFile("$data/$inc", p.readBytes(), 0b110_100_100))
        }
        files.add(DebFile("$data/$MARKER", File(dir, MARKER).readBytes(), 0b110_100_100))
        if (m.desktopEnable) {
            val b = StringBuilder("[Desktop Entry]\nType=Application\nName=${m.desktopName}\nComment=${m.desktopComment}\nExec=${m.name}\n")
            if (m.desktopIcon.isNotEmpty()) b.append("Icon=${m.name}\n")
            b.append("Terminal=${m.kind == "terminal"}\nCategories=${m.desktopCategories}\n")
            if (m.desktopKeywords.isNotEmpty()) b.append("Keywords=${m.desktopKeywords}\n")
            files.add(DebFile("/usr/share/applications/${m.name}.desktop", b.toString().toByteArray(), 0b110_100_100))
            if (m.desktopIcon.isNotEmpty()) {
                val ip = File(dir, m.desktopIcon)
                require(ip.isFile) { "desktop.icon غير موجود: ${m.desktopIcon}" }
                when {
                    m.desktopIcon.endsWith(".svg") -> files.add(DebFile("/usr/share/icons/hicolor/scalable/apps/${m.name}.svg", ip.readBytes(), 0b110_100_100))
                    m.desktopIcon.endsWith(".png") -> files.add(DebFile("/usr/share/pixmaps/${m.name}.png", ip.readBytes(), 0b110_100_100))
                    else -> throw IllegalArgumentException("desktop.icon يجب أن يكون .svg أو .png")
                }
            }
        }
        val holder = if (m.authors.isNotEmpty()) m.authors.joinToString(", ") else m.maintainer
        val doc = "/usr/share/doc/${m.name}"
        files.add(DebFile("$doc/copyright", ("Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/\n" +
            "Upstream-Name: ${m.name}\n\nFiles: *\nCopyright: $holder\nLicense: ${m.license}\n").toByteArray(), 0b110_100_100))
        val now = java.text.SimpleDateFormat("EEE, dd MMM yyyy HH:mm:ss Z", java.util.Locale.US).format(java.util.Date())
        files.add(DebFile("$doc/changelog.Debian.gz", gzip(("${m.name} (${m.version}) unstable; urgency=low\n\n" +
            "  * Built with RinStudio (Panda rin $PANDA_VERSION).\n\n -- ${m.maintainer}  $now\n").toByteArray()), 0b110_100_100))
        val readme = File(dir, "README.md")
        if (readme.isFile) files.add(DebFile("$doc/README.md", readme.readBytes(), 0b110_100_100))
        return m to files
    }

    /** يبني حزمة .deb (Architecture: all) من مجلد مشروع Panda. لا يشغّل شيئاً. */
    fun buildDeb(dir: File, mtimeSeconds: Long = System.currentTimeMillis() / 1000): BuildResult {
        val (m, files) = collect(dir)
        val control = LinkedHashMap<String, String>()
        control["Package"] = m.name
        control["Version"] = m.version
        control["Architecture"] = "all"
        control["Maintainer"] = m.maintainer
        control["Depends"] = (listOf("panda-rin (>= $PANDA_VERSION)") + m.depends).distinct().joinToString(", ")
        control["Section"] = m.section
        control["Priority"] = m.priority
        if (m.homepage.isNotEmpty()) control["Homepage"] = m.homepage
        control["Description"] = m.description
        val scripts = LinkedHashMap<String, String>()
        if (m.desktopEnable) {
            scripts["postinst"] = "#!/bin/sh\nset -e\nif [ \"\$1\" = \"configure\" ]; then\n" +
                "  command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q /usr/share/applications || true\n" +
                "  command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor 2>/dev/null || true\n" +
                "fi\nexit 0\n"
            scripts["postrm"] = "#!/bin/sh\nset -e\n" +
                "command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q /usr/share/applications || true\nexit 0\n"
        }
        val bytes = writeDeb(control, files, scripts, mtimeSeconds)
        return BuildResult("${m.name}_${m.version}_all.deb", bytes, files.map { it.dest })
    }

    // ---- ar / tar / md5sums (مُختبَرة بنموذج مطابق مع dpkg-deb)

    private fun putStr(h: ByteArray, off: Int, s: String, len: Int) {
        val b = s.toByteArray(Charsets.UTF_8)
        System.arraycopy(b, 0, h, off, minOf(b.size, len))
    }

    private fun octal(v: Long, width: Int): String = java.lang.Long.toOctalString(v).padStart(width - 1, '0')

    private fun tarHeader(out: ByteArrayOutputStream, path: String, dir: Boolean, size: Long, mode: Int, mtime: Long) {
        val h = ByteArray(512)
        var name = if (dir && !path.endsWith("/")) "$path/" else path
        var prefix = ""
        if (name.toByteArray(Charsets.UTF_8).size > 100) {
            var cut = name.lastIndexOf('/', name.length - 2)
            while (cut > 0 && name.substring(cut + 1).toByteArray(Charsets.UTF_8).size > 100) cut = name.lastIndexOf('/', cut - 1)
            require(cut > 0) { "مسار طويل جداً: $path" }
            prefix = name.substring(0, cut)
            name = name.substring(cut + 1)
            require(prefix.toByteArray(Charsets.UTF_8).size <= 155) { "مسار طويل جداً: $path" }
        }
        putStr(h, 0, name, 100)
        putStr(h, 100, octal(mode.toLong(), 8), 8)
        putStr(h, 108, octal(0, 8), 8)
        putStr(h, 116, octal(0, 8), 8)
        putStr(h, 124, octal(size, 12), 12)
        putStr(h, 136, octal(mtime, 12), 12)
        for (i in 148 until 156) h[i] = ' '.code.toByte()
        h[156] = (if (dir) '5' else '0').code.toByte()
        putStr(h, 257, "ustar", 6)
        putStr(h, 263, "00", 2)
        putStr(h, 265, "root", 32)
        putStr(h, 297, "root", 32)
        putStr(h, 345, prefix, 155)
        var sum = 0L
        for (b in h) sum += (b.toInt() and 0xff)
        putStr(h, 148, octal(sum, 7), 7)
        h[154] = 0
        h[155] = ' '.code.toByte()
        out.write(h)
    }

    private fun tarBody(out: ByteArrayOutputStream, bytes: ByteArray) {
        out.write(bytes)
        out.write(ByteArray((512 - bytes.size % 512) % 512))
    }

    private fun dataTar(files: List<DebFile>, mtime: Long): ByteArray {
        val out = ByteArrayOutputStream()
        val dirs = java.util.TreeSet<String>()
        for (e in files) {
            val parts = e.dest.removePrefix("/").split("/")
            var cur = "."
            for (i in 0 until parts.size - 1) { cur = "$cur/${parts[i]}"; dirs.add(cur) }
        }
        tarHeader(out, "./", true, 0, 0b111_101_101, mtime)
        for (d in dirs) tarHeader(out, d, true, 0, 0b111_101_101, mtime)
        for (e in files) { tarHeader(out, ".${e.dest}", false, e.bytes.size.toLong(), e.mode, mtime); tarBody(out, e.bytes) }
        out.write(ByteArray(1024))
        return out.toByteArray()
    }

    private fun arMember(o: ByteArrayOutputStream, name: String, data: ByteArray, mtime: Long) {
        val hdr = name.padEnd(16) + mtime.toString().padEnd(12) + "0".padEnd(6) + "0".padEnd(6) +
            "100644".padEnd(8) + data.size.toString().padEnd(10) + "`\n"
        o.write(hdr.toByteArray(Charsets.US_ASCII))
        o.write(data)
        if (data.size % 2 == 1) o.write('\n'.code)
    }

    fun writeDeb(control: Map<String, String>, files: List<DebFile>, scripts: Map<String, String>, mtime: Long): ByteArray {
        val md5 = StringBuilder()
        var installed = 0L
        for (e in files) {
            val d = MessageDigest.getInstance("MD5").digest(e.bytes)
            md5.append(d.joinToString("") { "%02x".format(it.toInt() and 0xff) }).append("  ").append(e.dest.removePrefix("/")).append('\n')
            installed += e.bytes.size
        }
        val c = StringBuilder()
        for ((k, v) in control) {
            if (k == "Description") {
                val ls = v.split("\n")
                c.append("Description: ").append(ls[0]).append('\n')
                for (i in 1 until ls.size) c.append(' ').append(if (ls[i].isBlank()) "." else ls[i]).append('\n')
            } else c.append(k).append(": ").append(v).append('\n')
        }
        c.append("Installed-Size: ").append((installed + 1023) / 1024).append('\n')
        val ctl = ArrayList<DebFile>()
        ctl.add(DebFile("/control", c.toString().toByteArray(Charsets.UTF_8), 0b110_100_100))
        ctl.add(DebFile("/md5sums", md5.toString().toByteArray(Charsets.UTF_8), 0b110_100_100))
        for ((k, v) in scripts) ctl.add(DebFile("/$k", v.toByteArray(Charsets.UTF_8), 0b111_101_101))
        val ct = ByteArrayOutputStream()
        tarHeader(ct, "./", true, 0, 0b111_101_101, mtime)
        for (e in ctl) { tarHeader(ct, ".${e.dest}", false, e.bytes.size.toLong(), e.mode, mtime); tarBody(ct, e.bytes) }
        ct.write(ByteArray(1024))
        val ar = ByteArrayOutputStream()
        ar.write("!<arch>\n".toByteArray(Charsets.US_ASCII))
        arMember(ar, "debian-binary", "2.0\n".toByteArray(Charsets.US_ASCII), mtime)
        arMember(ar, "control.tar.gz", gzip(ct.toByteArray()), mtime)
        arMember(ar, "data.tar.gz", gzip(dataTar(files, mtime)), mtime)
        return ar.toByteArray()
    }
}
