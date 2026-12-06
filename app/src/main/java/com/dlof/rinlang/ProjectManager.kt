package com.dlof.rinlang

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import org.json.JSONObject
import java.io.BufferedOutputStream
import java.io.File
import java.io.FileOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream

/**
 * يدير مشاريع Rin على تخزين التطبيق الخاص (filesDir/projects/<name>/...).
 * كل مشروع مجلد مستقل، حتى يحصل على basePath خاص به عند تمريره لـ RinEngine —
 * فتبقى عمليات save/installation/file (انظر لغة الحاويات في README) معزولة
 * بين مشروع وآخر بدل أن تتشارك كلها rin_installed/ واحدة.
 *
 * "رفع ملف" (upload) هنا يعني: استيراد ملف موجود بالفعل على الجهاز (أو Google
 * Drive وغيرها عبر SAF) بنسخ محتواه داخل مجلد المشروع، تماماً كما يفعل زر
 * "فتح" في MainActivity لكن مع الاحتفاظ بنسخة دائمة داخل المشروع بدل مجرد
 * فتحها في المحرر لمرة واحدة.
 */
object ProjectManager {

    private const val PROJECTS_DIR = "projects"
    private const val RIN_EXTENSION = ".rin"

    /**
     * يطهّر مسار عنصر داخل أرشيف ZIP ليمنع هجوم "Zip Slip": يرفض المسارات المطلقة،
     * ومسارات Windows بحرف السواقة (مثل C:\)، وأي مقطع يساوي ".." يمكن أن يخرج به
     * الملف من مجلد الوجهة. يعيد مساراً نسبياً آمناً بفواصل '/' موحّدة، أو null إن كان
     * المسار غير آمن أو فارغاً بعد التطهير.
     */
    private fun sanitizeZipEntryPath(rawName: String): String? {
        val normalized = rawName.replace('\\', '/')
        if (normalized.isBlank()) return null
        if (normalized.startsWith("/")) return null
        if (normalized.contains(":")) return null // e.g. C:\... على ويندوز
        val segments = normalized.split('/').filter { it.isNotEmpty() }
        if (segments.isEmpty()) return null
        if (segments.any { it == ".." }) return null
        val cleaned = segments.filter { it != "." }.joinToString("/")
        return cleaned.ifBlank { null }
    }

    /**
     * خيارات "رسم الواجهة" لمشروع نوع UI، تُختار في حوار "مشروع جديد" (انظر
     * ProjectsActivity.showCreateDialog) قبل الإنشاء: توب بار/بلا توب بار، قائمة جانبية/بلا
     * قائمة جانبية، ولون أساسي (primary) يُكتب داخل @theme في main.rin المولَّد باستخدام
     * محرّك الواجهات Indsintime (@view.Scaffold/@view.TopBar/@view.Drawer، انظر
     * docs/indsintime/RIN_INDSIN_ENGINE_ARCHITECTURE.md وsite.rin). لا تؤثر على أنواع المشاريع
     * الأخرى (Container/Table/Free)، وتُستخدم قيمها الافتراضية عند عدم تمريرها صراحةً.
     */
    data class UiDesignOptions(
        val topBar: Boolean = true,
        val sidebar: Boolean = true,
        val bottomNav: Boolean = false,
        val buttonStyle: String = "filled",
        val primaryColor: String = "#7C5CFF",
        val background: String = "#0F0F14",
        val text: String = "#F5F5F7",
        val fontFamily: String = "sans",
        val typography: String = "medium",
        val cornerRadius: Int = 14
    )

    /**
     * خيارات مشروع نوع Container، تُختار في حوار "مشروع جديد" (قسم "خيارات الحاوية") قبل
     * الإنشاء: اسم المتغيّر الحيّ (warp) الابتدائي وقيمته، بدل "counter"/"0" الثابتين دائماً.
     * لا تؤثر على أنواع المشاريع الأخرى.
     */
    data class ContainerOptions(
        val varName: String = "counter",
        val varValue: String = "0"
    )

    /**
     * خيارات مشروع نوع Table، تُختار في حوار "مشروع جديد" (قسم "خيارات الجدول") قبل الإنشاء:
     * عدد الأعمدة (2-6) وعدد صفوف البيانات الابتدائية (1-10)، تُستخدم لتوليد رؤوس أعمدة
     * وصفوف تجريبية مطابقة للعدد المختار بدل عمودين وصف واحد ثابتين.
     */
    data class TableOptions(
        val columns: Int = 2,
        val rows: Int = 1
    )

    /**
     * خيارات مشروع نوع Free Project، تُختار في حوار "مشروع جديد" (قسم "خيارات المشروع الحر")
     * قبل الإنشاء: قالب البداية — "empty" (ملف فارغ تماماً)، "greeting" (تعليق ترحيبي، السلوك
     * الافتراضي السابق)، "example" (أمثلة تعليمية بسيطة على متغيّرات/طباعة)، أو "library" (مشروع مكتبة يُبنى
     * إلى Bytecode بمحرّك libforge).
     */
    data class FreeOptions(
        val template: String = "greeting"
    )

    /**
     * خيارات مشروع نوع Illust، تُختار في حوار "مشروع جديد" (قسم "خيارات الرسم") قبل الإنشاء:
     * تضمين ملف مثال جاهز (hello.illust) أو البدء بلوحة فارغة (canvas.illust) بدلاً منه.
     */
    data class IllustOptions(
        val includeExample: Boolean = true
    )

    /**
     * ملف البيانات الوصفية لمشروع واحد، في جذر مجلد المشروع مباشرة. يحفظ حالياً نوع المشروع
     * (container/table/ui/free) الذي اختاره المستخدم عند الإنشاء، داخل حاوية Rin مصغّرة
     * (@container ... .end/container) بدل سطر "مفتاح=قيمة" خام — تماشياً مع لغة Rin نفسها
     * ونفس البنية المستخدمة في main.rin. يتنقّل مع المشروع تلقائياً عند إعادة التسمية لأنه
     * مجرد ملف داخل نفس المجلد. القراءة تبقى متوافقة مع المشاريع القديمة التي كُتب فيها هذا
     * الملف بصيغة "type=xxx" الخام قبل هذا التعديل.
     */
    private const val PROJECT_META_FILE = RinProjectMeta.FILE_NAME
    /** الامتداد الرسمي لحزمة مشروع Rin القابلة للنقل: RinPak (انظر [RinPak] وdocs/rinpak-format.md). */
    const val OFFICIAL_PROJECT_EXTENSION = RinPak.EXTENSION
    const val OFFICIAL_PROJECT_MIME = RinPak.MIME
    /** الصيغة القديمة (ZIP + rin.project.json): تبقى مدعومة للاستيراد فقط، والتصدير دائماً RinPak. */
    const val LEGACY_PROJECT_EXTENSION = ".rinproj"
    const val LEGACY_PROJECT_MIME = "application/vnd.rin.project+zip"
    private const val PROJECT_MANIFEST = "rin.project.json"
    private const val PROJECT_FORMAT = "rin-project"
    private const val PROJECT_FORMAT_VERSION = 1

    private fun projectsRoot(context: Context): File {
        val root = File(context.filesDir, PROJECTS_DIR)
        if (!root.exists()) root.mkdirs()
        return root
    }

    /** أسماء المشاريع الصالحة: حروف/أرقام/شرطة/شرطة سفلية فقط، لتفادي مشاكل مسارات الملفات. */
    fun isValidProjectName(name: String): Boolean {
        val trimmed = name.trim()
        return trimmed.isNotEmpty() && trimmed.matches(Regex("^[A-Za-z0-9_\\-\\u0600-\\u06FF ]{1,64}$"))
    }

    fun listProjects(context: Context): List<Project> {
        val root = projectsRoot(context)
        // المجلدات المخفية (.import_* مؤقتة أثناء الاستيراد، .replaced_* نسخة احتياطية أثناء الاستبدال) ليست مشاريع.
        return (root.listFiles { f -> f.isDirectory && !f.name.startsWith(".") } ?: emptyArray())
            .map { Project(it.name, it, it.lastModified(), readProjectType(it)) }
            .sortedByDescending { it.lastModified }
    }

    /** يلتقط "type=container" (صيغة قديمة خام) أو "type="container";" (صيغة الحاوية الجديدة) سواء بسواء. */
    private val TYPE_LINE_REGEX = Regex("type\\s*=\\s*\"?([A-Za-z0-9_]+)\"?")

    /**
     * يقرأ نوع المشروع من [PROJECT_META_FILE] داخل [dir]، أو FREE لو الملف غائب/تالف (مشاريع
     * أُنشئت قبل هذه الميزة). يعمل مع الصيغتين: الحاوية الجديدة (@container=ProjectMeta ...
     * type="container"; ... .end/container) والصيغة الخام القديمة (type=container سطراً بسطر)،
     * حتى تبقى المشاريع التي أُنشئت قبل التحديث تعمل دون أي هجرة يدوية.
     */
    internal fun readProjectTypeForAlbum(dir: File): ProjectType = readProjectType(dir)

    private fun readProjectType(dir: File): ProjectType {
        val metaFile = File(dir, PROJECT_META_FILE)
        if (!metaFile.isFile) return ProjectType.FREE
        // المحلّل الرسمي (RinProjectMeta) يفهم v2 وv1 والصيغة الخام القديمة؛ وإن تعذّر نرجع للنمط القديم.
        RinProjectMeta.read(dir)?.let { return it.type }
        val typeId = runCatching { TYPE_LINE_REGEX.find(metaFile.readText())?.groupValues?.get(1) }.getOrNull()
        return ProjectType.fromId(typeId)
    }

    /** بيانات المشروع الوصفية الكاملة (project.og.urin)، أو الافتراضية للمشاريع القديمة التي لا تملك الملف. */
    fun readProjectMeta(project: Project): RinProjectMeta =
        RinProjectMeta.read(project.dir) ?: RinProjectMeta.forNewProject(project.type, project.name)

    /** يعدّل بيانات المشروع الوصفية (الإصدار، الوسوم، الصلاحيات...) ويحفظها. النوع والاسم لا يتغيران من هنا. */
    fun updateProjectMeta(project: Project, change: (RinProjectMeta) -> RinProjectMeta): RinProjectMeta =
        RinProjectMeta.update(project.dir, project.type, project.name) { change(it).copy(type = project.type, name = project.name) }

    private fun appVersionName(context: Context): String = runCatching {
        context.packageManager.getPackageInfo(context.packageName, 0).versionName
    }.getOrNull().orEmpty().ifBlank { "1.0.0" }

    /**
     * يكتب/يحدّث [PROJECT_META_FILE] بنوع المشروع الحالي، بصيغة حاوية Rin مصغّرة (@container)
     * بدل سطر key=value خام: البيانات الوصفية للمشروع تُخزَّن الآن هي نفسها داخل حاوية، بنفس
     * منطق main.rin لمشاريع نوع Container.
     */
    private fun writeProjectMeta(dir: File, type: ProjectType, manifest: RinPak.Manifest? = null, name: String = dir.name) {
        RinProjectMeta.ensure(dir, type, name, manifest)
    }

    /**
     * القالب الابتدائي لملف main.rin حسب نوع المشروع المختار عند الإنشاء. [uiOptions] لا يُقرأ
     * إلا عندما [type] == ProjectType.UI (انظر فرع ProjectType.UI أدناه).
     */
    private fun mainRinTemplateFor(
        type: ProjectType,
        name: String,
        uiOptions: UiDesignOptions = UiDesignOptions(),
        containerOptions: ContainerOptions = ContainerOptions(),
        tableOptions: TableOptions = TableOptions(),
        freeOptions: FreeOptions = FreeOptions()
    ): String {
        // القالب «الفارغ» لمشروع Free يبقى فارغاً تماماً بطلب المستخدم؛ كل غيره يبدأ بهوية Rin.
        if (type == ProjectType.FREE && freeOptions.template == "empty") return ""
        return rinIdentityPrologue(name) + mainRinBodyFor(type, name, uiOptions, containerOptions, tableOptions, freeOptions)
    }

    /**
     * أول ما في كل main.rin جديد: كود Rin حقيقي (لا تعليق) يعرّف اللغة نفسها — اسمها ونسختها وإصدارها
     * من المحرّك الفعلي (rinVersion()/rinEdition()) ثم اسم المشروع — فيكون أول ما يراه المستخدم عند Run
     * هو توقيع Rin، ويُعرف الملف بصرياً أنه Rin قبل أي تعليق.
     */
    private fun rinIdentityPrologue(name: String): String =
        "print \"◆ Rin \" + rinVersion() + \" · \" + rinEdition();\n" +
            "print \"▸ $name\";\n\n"

    private fun mainRinBodyFor(
        type: ProjectType,
        name: String,
        uiOptions: UiDesignOptions,
        containerOptions: ContainerOptions,
        tableOptions: TableOptions,
        freeOptions: FreeOptions
    ): String = when (type) {
        ProjectType.CONTAINER -> {
            val varName = containerOptions.varName.trim().ifEmpty { "counter" }
            val varValue = containerOptions.varValue.trim().ifEmpty { "0" }
            "// مشروع: $name\n" +
                "// نوع المشروع: حاوية (@container) — بيانات حية (warp) داخل حاوية مسمّاة.\n\n" +
                "@container=Main\n" +
                "    warp $varName = $varValue;\n\n" +
                "    print \"مرحباً من حاوية مشروع $name\";\n" +
                "    print \"$varName:\", $varName;\n" +
                ".end/container\n"
        }

        ProjectType.TABLE -> {
            val columns = tableOptions.columns.coerceIn(2, 6)
            val rows = tableOptions.rows.coerceIn(1, 10)
            val headerCells = (1..columns).joinToString(", ") { "\"العمود $it\"" }
            val dataRows = (1..rows).joinToString("\n") { r ->
                val cells = (1..columns).joinToString(", ") { c -> "\"قيمة $r-$c\"" }
                "    row cells=[$cells];"
            }
            "// مشروع: $name\n" +
                "// نوع المشروع: جدول بيانات (@table) — $columns عمود × $rows صف بيانات ابتدائي.\n\n" +
                "@table=main_table\n" +
                "    row cells=[$headerCells];\n" +
                "$dataRows\n" +
                ".end/table\n\n" +
                "print \"جدول مشروع $name جاهز\";\n"
        }

        ProjectType.UI -> buildUiRinTemplate(name, uiOptions)

        ProjectType.FREE -> when (freeOptions.template) {
            "empty" -> ""
            "library" ->
                "// مشروع مكتبة: $name — تُبنى إلى Bytecode (RLIB1) بمحرّك libforge.\n" +
                    "// أضف المكتبات rinbc و libforge و forgekit من «المكتبات» أولاً.\n" +
                    "@import \"lib/rinbc.og.rin\";\n" +
                    "@import \"lib/libforge.og.rin\";\n" +
                    "@import \"lib/forgekit.og.rin\";\n" +
                    "\n" +
                    "// مصدر المكتبة: نواة rinbc فقط (fun/let/if/while/for-in، مصفوفات وخرائط). ما يبدأ اسمه بـ _ خاص.\n" +
                    "let src = \"fun add(a, b) { return a + b; }\\n\"\n" +
                    "        + \"fun clamp(x, lo, hi) {\\n    if (x < lo) { return lo; }\\n    if (x > hi) { return hi; }\\n    return x;\\n}\\n\";\n" +
                    "\n" +
                    "let r = lf_build({\"name\": \"mylib\", \"version\": \"0.1.0\", \"description\": \"مكتبتي\",\n" +
                    "                  \"sources\": [{\"path\": \"main.rin\", \"source\": src}]}, nil);\n" +
                    "print lf_reportText(r);\n" +
                    "if (r[\"ok\"]) {\n" +
                    "    let lib = lf_open(r[\"pkg\"], nil);\n" +
                    "    print \"add(2, 3) =\", lf_call(lib, \"add\", [2, 3]);\n" +
                    "    let t = lf_test(r[\"pkg\"], [{\"fn\": \"clamp\", \"args\": [15, 0, 10], \"expect\": 10}], nil);\n" +
                    "    print \"اختبارات:\", t[\"passed\"], \"/\", t[\"total\"];\n" +
                    "    print fk_lintText(fk_lint([{\"path\": \"main.rin\", \"source\": src}], nil));\n" +
                    "    writeFile(\"mylib.md\", fk_docs(r[\"pkg\"]));\n" +
                    "    writeFile(\"mylib.rlib\", lf_pack(r[\"pkg\"]));\n" +
                    "}\n"
            "example" ->
                "// مشروع: $name\n" +
                    "// أمثلة تعليمية بسيطة — احذفها متى شئت.\n\n" +
                    "warp userName = \"صديقي\";\n" +
                    "warp total = 10 + 5;\n\n" +
                    "print \"مرحباً،\", userName;\n" +
                    "print \"الناتج:\", total;\n\n" +
                    "// يمكن قراءة إصدار محرّك Rin نفسه من داخل الكود:\n" +
                    "print \"يعمل هذا المشروع على Rin \" + rinVersion() + \" (\" + rinEdition() + \")\";\n"
            else ->
                "// مشروع: $name\n" +
                    "// جولة سريعة في ما يميّز Rin — احذف ما لا تحتاجه.\n\n" +
                    "// 1) warp: متغيّر حيّ، تتحدّث أي واجهة مرتبطة به عند تغيّره\n" +
                    "warp score = 0;\n" +
                    "score = score + 10;\n" +
                    "print \"score:\", score;\n\n" +
                    "// 2) الأنابيب |> : مرّر القيمة عبر سلسلة دوال\n" +
                    "fun double(x) { return x * 2; }\n" +
                    "fun inc(x) { return x + 1; }\n" +
                    "print \"pipeline:\", 5 |> double() |> inc();\n\n" +
                    "// 3) الحاويات @container: بيانات وسلوك داخل كتلة مسمّاة\n" +
                    "@container=Main\n" +
                    "    warp counter = 0;\n" +
                    "    print \"counter:\", counter;\n" +
                    ".end/container\n"
        }

        // main.rin نقطة دخول رمزية فقط (مطلوبة لتصدير/استيراد .rinproj)؛ المنطق الفعلي في container.rin.
        ProjectType.HTML ->
            "// مشروع: $name\n" +
                "// نوع المشروع: HTML — الواجهة في index.html والتنسيق في style.css والمنطق في container.rin.\n" +
                "// اضغط تشغيل (Run) لفتح الصفحة داخل التطبيق مربوطةً بـ container.rin.\n"

        // main.rin رمزي أيضاً: المنطق الفعلي JavaScript في script.js (لا يحتاج المشروع إلى ملف Rin).
        ProjectType.HTML_JS ->
            "// مشروع: $name\n" +
                "// نوع المشروع: HTML + JS — الواجهة في index.html والتنسيق في style.css والمنطق في script.js، وcontainer.rin حاوية Rin اختيارية تستدعيها JS عبر rin.call().\n" +
                "// اضغط تشغيل (Run) لفتح الصفحة داخل التطبيق، أو افتحها في المتصفح على http://localhost:7700/\n"

        // يُستبدَل فوراً بعد الإنشاء عبر CustomLanguageProjectScaffolder.installBundledIllust
        // (انظر ProjectsActivity)؛ هذا المحتوى احتياطي فقط في حال لم يُستدعَ ذلك لأي سبب.
        ProjectType.ILLUST ->
            "// مشروع: $name\n" +
                "// نوع المشروع: Illust (لغة رسم/SVG مبنية فوق Rin)\n" +
                "print \"مرحباً من مشروع $name\";\n"

        // يُستبدل فوراً في createProject عبر PandaProject.scaffold (main.rin رمزي؛ التطبيق في src/main.rin).
        ProjectType.LINUX_APP, ProjectType.TERMINAL_APP ->
            "// مشروع Panda: $name — التطبيق في src/main.rin\n"
    }

    /**
     * يبني main.rin لمشروع UI باستخدام محرّك الواجهات Indsintime (@view.Scaffold/@view.TopBar/
     * @view.Drawer، نفس النحو المستخدم في site.rin وdocs/indsintime/RIN_INDSIN_ENGINE_ARCHITECTURE.md)،
     * مطابقاً لمخطّط "رسم الواجهة": شريط علوي اختياري (دائرة صورة رمزية + عنوان)، محتوى رئيسي
     * (بطاقتان مؤطّرتان)، وقائمة جانبية اختيارية (زر "القائمة" + عنصرا تنقّل). كلا العنصرين
     * يُدرج أو يُستبعد حسب [options.topBar]/[options.sidebar]، واللون الأساسي المختار يُستخدم
     * في @theme وفي عناصر الهوية (الدائرة/الزر/العنوان) بدل البنفسجي الثابت وحده.
     */
    private fun buildUiRinTemplate(name: String, options: UiDesignOptions): String {
        val sb = StringBuilder()
        sb.append("// مشروع: $name\n")
        sb.append("// نوع المشروع: واجهة مستخدم (Indsintime) — @container يحوي @theme و@view.\n")
        sb.append("// وُلِّد من خيارات UI: topBar=${options.topBar}, sidebar=${options.sidebar}, bottomNav=${options.bottomNav}, buttonStyle=${options.buttonStyle}.\n")
        sb.append("// font=${options.fontFamily}, typography=${options.typography}, radius=${options.cornerRadius}.\n\n")
        sb.append("@container=Home\n")
        sb.append("    warp userName = \"زائر\";\n\n")
        sb.append("    @theme=Midnight\n")
        sb.append("        active=true;\n")
        sb.append("        primary=\"${options.primaryColor}\";\n")
        sb.append("        background=\"${options.background}\";\n")
        sb.append("        text=\"${options.text}\";\n")
        sb.append("        font=\"${options.fontFamily}\"; typography=\"${options.typography}\"; radius=${options.cornerRadius};\n")
        sb.append("        // خطوط مخصصة: font_local=\"fonts/MyFont.ttf\" أو font_url=\"https://example.com/MyFont.ttf\"\n")
        sb.append("    .end/theme\n\n")

        sb.append("    @view.Scaffold=Root\n")

        // الشريط العلوي: دائرة صورة رمزية + عنوان، فقط لو options.topBar == true.
        if (options.topBar) {
            sb.append("        @view.TopBar=nav\n")
            sb.append("            role=\"topbar\"; padding=16; bg=\"${options.background}\";\n")
            sb.append("            @view.Row=navRow\n")
            sb.append("                gap=12; valign=\"center\";\n")
            sb.append("                @view.Card=navAvatar width=44; height=44; radius=999; bg=\"${options.primaryColor}\"; .end/view\n")
            sb.append("                @view.Text=navTitle text=\"شريط علوي\"; size=18; weight=\"800\"; color=\"${options.primaryColor}\"; .end/view\n")
            sb.append("            .end/view\n")
            sb.append("        .end/view\n\n")
        }

        // الجسم: محتوى رئيسي (بطاقتان مؤطّرتان) + قائمة جانبية اختيارية بعرض ثابت.
        sb.append("        @view.Row=body\n")
        sb.append("            gap=0;\n\n")

        sb.append("            @view.Column=content\n")
        sb.append("                grow=1; gap=20; padding=20;\n")
        sb.append("                @view.Card=placeholder1 height=180; radius=${options.cornerRadius}; bg=\"transparent\"; borderColor=\"${options.text}22\"; borderWidth=1; .end/view\n")
        sb.append("                @view.Card=placeholder2 height=180; radius=${options.cornerRadius}; bg=\"transparent\"; borderColor=\"${options.text}22\"; borderWidth=1; .end/view\n")
        sb.append("                // فيديو خارجي: استخدم video_url فقط؛ لا تحتاج لذكر مزود الخدمة.\n")
        sb.append("                // @view.Video=demoVideo width=100% height=220; video_url=\"https://example.com/video.mp4\"; ratio=\"16:9\"; .end/view\n")
        sb.append("            .end/view\n")

        val buttonBg = when (options.buttonStyle) {
            "outline" -> "transparent"
            "soft" -> options.primaryColor + "22"
            else -> options.primaryColor
        }
        val buttonBorder = if (options.buttonStyle == "outline") " borderColor=\"${options.primaryColor}\"; borderWidth=1;" else ""

        if (options.sidebar) {
            sb.append("\n            @view.Drawer=sidebar\n")
            sb.append("                role=\"sidebar\"; open=\"true\"; width=220; bg=\"${options.background}\";\n")
            sb.append("                @view.Column=sidebarCol\n")
            sb.append("                    gap=10; padding=16;\n")
            sb.append("                    @view.Button=menuBtn label=\"القائمة\"; bg=\"$buttonBg\"; color=\"${options.primaryColor}\"; radius=${options.cornerRadius};$buttonBorder .end/view\n")
            sb.append("                    @view.MenuItem=sidebarItem1 label=\"\"; bg=\"${options.text}14\"; radius=10; height=34; .end/view\n")
            sb.append("                    @view.MenuItem=sidebarItem2 label=\"\"; bg=\"${options.text}14\"; radius=10; height=34; .end/view\n")
            sb.append("                .end/view\n")
            sb.append("            .end/view\n")
        }

        if (options.bottomNav) {
            sb.append("\n        @view.BottomBar=bottomNav\n")
            sb.append("            height=64; bg=\"${options.background}\";\n")
            sb.append("            @view.Row=bottomItems gap=18; valign=\"center\";\n")
            sb.append("                @view.Button=home label=\"الرئيسية\"; bg=\"$buttonBg\"; color=\"${options.primaryColor}\"; radius=${options.cornerRadius};$buttonBorder .end/view\n")
            sb.append("                @view.Button=settings label=\"الإعدادات\"; bg=\"$buttonBg\"; color=\"${options.primaryColor}\"; radius=${options.cornerRadius};$buttonBorder .end/view\n")
            sb.append("            .end/view\n")
            sb.append("        .end/view\n")
        }

        sb.append("        .end/view\n")
        sb.append("    .end/view\n")
        sb.append(".end/container\n")
        return sb.toString()
    }

    /**
     * ينشئ مشروعاً جديداً بمجلد + ملف main.rin ابتدائي مناسب لـ [type] + ملف بيانات وصفية
     * يحفظ هذا النوع، ويرمي IllegalArgumentException لو الاسم مستخدم أو غير صالح.
     */
    fun createProject(
        context: Context,
        name: String,
        type: ProjectType = ProjectType.FREE,
        uiOptions: UiDesignOptions = UiDesignOptions(),
        containerOptions: ContainerOptions = ContainerOptions(),
        tableOptions: TableOptions = TableOptions(),
        freeOptions: FreeOptions = FreeOptions(),
        // قالب indsin جاهز اختياري (انظر [indsinTemplateContentFor]): "calculator"/"blog"/
        // "buttons"/"gallery"/"webview"، أو null للقالب الترحيبي الافتراضي كما كان الحال دائماً.
        // مستقل تماماً عن [type] (يعمل فوق أي نوع مشروع).
        indsinTemplate: String? = null
    ): Project {
        val trimmed = name.trim()
        require(isValidProjectName(trimmed)) { "اسم المشروع غير صالح" }
        val dir = File(projectsRoot(context), trimmed)
        require(!dir.exists()) { "يوجد مشروع بهذا الاسم بالفعل" }
        dir.mkdirs()
        writeProjectMeta(dir, type)
        File(dir, "main.rin").writeText(
            mainRinTemplateFor(type, trimmed, uiOptions, containerOptions, tableOptions, freeOptions)
        )
        if (type == ProjectType.HTML_JS) {
            File(dir, "index.html").writeText(htmlJsIndexTemplate(trimmed))
            File(dir, "style.css").writeText(htmlStyleTemplate())
            File(dir, "script.js").writeText(htmlJsScriptTemplate(trimmed))
            File(dir, "container.rin").writeText(htmlJsContainerTemplate(trimmed))
            return Project(trimmed, dir, dir.lastModified(), type)
        }
        if (type == ProjectType.HTML) {
            File(dir, "index.html").writeText(htmlIndexTemplate(trimmed))
            File(dir, "style.css").writeText(htmlStyleTemplate())
            File(dir, "container.rin").writeText(htmlContainerTemplate(trimmed))
            return Project(trimmed, dir, dir.lastModified(), type)
        }
        if (type == ProjectType.LINUX_APP || type == ProjectType.TERMINAL_APP) {
            // هيكل Panda: Panda.toml + .PANDALIKE + src/main.rin (بلا indsin/)
            PandaProject.scaffold(dir, trimmed, type)
            return Project(trimmed, dir, dir.lastModified(), type)
        }
        // indsin جزء أساسي من أي مشروع Rin حديث (لا مجرد مجلد اختياري): كل مشروع جديد يبدأ
        // بمجلد indsin/ فيه واجهة ابتدائية حقيقية بصياغة @view.* الفعلية (نفس محرّك المعاينة
        // الحية)، لا ملف نائم فارغ.
        val indsinDir = File(dir, "indsin").apply { mkdirs() }
        File(indsinDir, "main.indsin").writeText(indsinTemplateContentFor(indsinTemplate, trimmed))
        return Project(trimmed, dir, dir.lastModified(), type)
    }

    /**
     * محتوى indsin/main.indsin لمشروع جديد: إمّا أحد القوالب الجاهزة الخمسة الجاهزة للاستخدام
     * فعلياً (لا مجرد عرض ثابت — كل واحد يستخدم warp/fun حقيقية تعمل مع محرّك indsin نفسه)،
     * أو القالب الترحيبي الافتراضي [indsinStarterTemplateFor] عند [template] فارغ/غير معروف.
     */
    private fun indsinTemplateContentFor(template: String?, projectName: String): String = when (template) {
        "calculator" -> indsinCalculatorTemplate()
        "blog" -> indsinBlogTemplate(projectName)
        "buttons" -> indsinButtonsTemplate()
        "gallery" -> indsinGalleryTemplate()
        "webview" -> indsinWebViewTemplate()
        else -> indsinStarterTemplateFor(projectName)
    }

    /** آلة حاسبة تفاعلية كاملة: جمع/طرح/ضرب/قسمة حقيقية عبر warp + fun، لا واجهة ثابتة. */
    private fun indsinCalculatorTemplate(): String =
        "// indsin/main.indsin — قالب \"آلة حاسبة\" جاهز (محرّك indsin، @view.*)\n\n" +
            "warp display = \"0\";\n" +
            "warp stored = 0;\n" +
            "warp pendingOp = \"\";\n" +
            "warp freshEntry = true;\n\n" +
            "fun inputDigit(d) {\n" +
            "    if (freshEntry) { display = d; freshEntry = false; }\n" +
            "    else if (display == \"0\") { display = d; }\n" +
            "    else { display = display + d; }\n" +
            "}\n\n" +
            "fun inputDot() {\n" +
            "    if (freshEntry) { display = \"0.\"; freshEntry = false; }\n" +
            "    else if (!contains(display, \".\")) { display = display + \".\"; }\n" +
            "}\n\n" +
            "fun applyPending() {\n" +
            "    let current = toNumber(display);\n" +
            "    if (pendingOp == \"+\") { stored = stored + current; }\n" +
            "    else if (pendingOp == \"-\") { stored = stored - current; }\n" +
            "    else if (pendingOp == \"*\") { stored = stored * current; }\n" +
            "    else if (pendingOp == \"/\") {\n" +
            "        if (current == 0) { stored = 0; } else { stored = stored / current; }\n" +
            "    }\n" +
            "    else { stored = current; }\n" +
            "}\n\n" +
            "fun chooseOp(op) {\n" +
            "    applyPending();\n" +
            "    pendingOp = op;\n" +
            "    freshEntry = true;\n" +
            "    display = toString(stored);\n" +
            "}\n\n" +
            "fun pressEquals() {\n" +
            "    applyPending();\n" +
            "    display = toString(stored);\n" +
            "    pendingOp = \"\";\n" +
            "    freshEntry = true;\n" +
            "}\n\n" +
            "fun clearAll() {\n" +
            "    display = \"0\"; stored = 0; pendingOp = \"\"; freshEntry = true;\n" +
            "}\n\n" +
            "@view.Column=root\n" +
            "    padding=16;\n" +
            "    gap=10;\n\n" +
            "    @view.Text=heading text=\"Calculator App\"; size=\"title\"; .end/view\n\n" +
            "    @view.Card=screen\n" +
            "        padding=18;\n" +
            "        @view.Text=out text=display; size=32; .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Row=row1 gap=8;\n" +
            "        @view.Button=b7 label=\"7\"; sizing=\"expand\"; onTap=inputDigit(\"7\"); .end/view\n" +
            "        @view.Button=b8 label=\"8\"; sizing=\"expand\"; onTap=inputDigit(\"8\"); .end/view\n" +
            "        @view.Button=b9 label=\"9\"; sizing=\"expand\"; onTap=inputDigit(\"9\"); .end/view\n" +
            "        @view.Button=bDiv label=\"÷\"; sizing=\"expand\"; onTap=chooseOp(\"/\"); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Row=row2 gap=8;\n" +
            "        @view.Button=b4 label=\"4\"; sizing=\"expand\"; onTap=inputDigit(\"4\"); .end/view\n" +
            "        @view.Button=b5 label=\"5\"; sizing=\"expand\"; onTap=inputDigit(\"5\"); .end/view\n" +
            "        @view.Button=b6 label=\"6\"; sizing=\"expand\"; onTap=inputDigit(\"6\"); .end/view\n" +
            "        @view.Button=bMul label=\"×\"; sizing=\"expand\"; onTap=chooseOp(\"*\"); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Row=row3 gap=8;\n" +
            "        @view.Button=b1 label=\"1\"; sizing=\"expand\"; onTap=inputDigit(\"1\"); .end/view\n" +
            "        @view.Button=b2 label=\"2\"; sizing=\"expand\"; onTap=inputDigit(\"2\"); .end/view\n" +
            "        @view.Button=b3 label=\"3\"; sizing=\"expand\"; onTap=inputDigit(\"3\"); .end/view\n" +
            "        @view.Button=bSub label=\"-\"; sizing=\"expand\"; onTap=chooseOp(\"-\"); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Row=row4 gap=8;\n" +
            "        @view.Button=bClear label=\"C\"; sizing=\"expand\"; onTap=clearAll(); .end/view\n" +
            "        @view.Button=b0 label=\"0\"; sizing=\"expand\"; onTap=inputDigit(\"0\"); .end/view\n" +
            "        @view.Button=bDot label=\".\"; sizing=\"expand\"; onTap=inputDot(); .end/view\n" +
            "        @view.Button=bAdd label=\"+\"; sizing=\"expand\"; onTap=chooseOp(\"+\"); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Button=bEquals label=\"=\"; onTap=pressEquals(); .end/view\n" +
            ".end/view\n"

    /** مدونة بسيطة: 3 تدوينات، كل واحدة قابلة للطيّ/التوسيع عبر warp bool + visible=. */
    private fun indsinBlogTemplate(projectName: String): String =
        "// indsin/main.indsin — قالب \"مدونة\" جاهز (محرّك indsin، @view.*)\n\n" +
            "warp post1Open = false;\n" +
            "warp post2Open = false;\n" +
            "warp post3Open = false;\n\n" +
            "fun toggle1() { post1Open = !post1Open; }\n" +
            "fun toggle2() { post2Open = !post2Open; }\n" +
            "fun toggle3() { post3Open = !post3Open; }\n\n" +
            "@view.Column=root\n" +
            "    padding=16;\n" +
            "    gap=14;\n\n" +
            "    @view.Text=heading text=\"مدونة $projectName\"; size=\"title\"; .end/view\n\n" +
            "    @view.Card=post1\n" +
            "        padding=16;\n" +
            "        @view.Text=p1title text=\"كيف تبدأ رحلتك في تعلّم البرمجة\"; size=18; .end/view\n" +
            "        @view.Text=p1meta text=\"12 سبتمبر · 4 دقائق قراءة\"; size=12; .end/view\n" +
            "        @view.Text=p1excerpt text=\"نصائح عملية لأي شخص يريد الانطلاق في عالم البرمجة من الصفر...\"; size=14; .end/view\n" +
            "        @view.Text=p1full text=\"ابدأ بمشروع صغير، لا تنتظر إتقان كل شيء أولاً، اكتب كوداً كل يوم ولو لخمس دقائق، وشارك ما تتعلّمه مع الآخرين.\"; size=14; visible=post1Open; .end/view\n" +
            "        @view.Button=p1btn label=\"اقرأ المزيد\"; onTap=toggle1(); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Card=post2\n" +
            "        padding=16;\n" +
            "        @view.Text=p2title text=\"جولة سريعة في محرّك indsin\"; size=18; .end/view\n" +
            "        @view.Text=p2meta text=\"18 سبتمبر · 6 دقائق قراءة\"; size=12; .end/view\n" +
            "        @view.Text=p2excerpt text=\"كيف يحوّل indsin وصف @view.* إلى شاشة فعلية عبر القياس والرسم...\"; size=14; .end/view\n" +
            "        @view.Text=p2full text=\"المحرّك يبني شجرة عناصر مقاسة (Fabric) من مصدر @view/@element/@loop، ثم ينتج عمليات رسم (paint ops) يرسمها كل مضيف (أندرويد/سطح المكتب/CLI) بنفس المسار تماماً.\"; size=14; visible=post2Open; .end/view\n" +
            "        @view.Button=p2btn label=\"اقرأ المزيد\"; onTap=toggle2(); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Card=post3\n" +
            "        padding=16;\n" +
            "        @view.Text=p3title text=\"5 نصائح لكتابة كود Rin أنظف\"; size=18; .end/view\n" +
            "        @view.Text=p3meta text=\"22 سبتمبر · 3 دقائق قراءة\"; size=12; .end/view\n" +
            "        @view.Text=p3excerpt text=\"من تسمية المتغيرات إلى تقسيم الدوال — عادات صغيرة بفرق كبير...\"; size=14; .end/view\n" +
            "        @view.Text=p3full text=\"سمِّ الدوال بأفعال والمتغيرات بأسماء واضحة، اجعل كل دالة تفعل شيئاً واحداً، واستخدم warp فقط لما يحتاج فعلاً إعادة رسم.\"; size=14; visible=post3Open; .end/view\n" +
            "        @view.Button=p3btn label=\"اقرأ المزيد\"; onTap=toggle3(); .end/view\n" +
            "    .end/view\n" +
            ".end/view\n"

    /** استعراض أنماط أزرار مختلفة: أساسي/إطار/معطّل + زر عدّاد تفاعلي حقيقي. */
    private fun indsinButtonsTemplate(): String =
        "// indsin/main.indsin — قالب \"أزرار\" جاهز (محرّك indsin، @view.*)\n\n" +
            "warp tapCount = 0;\n\n" +
            "fun bump() { tapCount = tapCount + 1; }\n\n" +
            "@view.Column=root\n" +
            "    padding=16;\n" +
            "    gap=14;\n\n" +
            "    @view.Text=heading text=\"معرض الأزرار\"; size=\"title\"; .end/view\n\n" +
            "    @view.Text=lbl1 text=\"زر أساسي (Filled)\"; size=12; .end/view\n" +
            "    @view.Button=btnPrimary label=\"زر أساسي\"; bg=\"#7c5cff\"; color=\"#ffffff\"; radius=12; .end/view\n\n" +
            "    @view.Text=lbl2 text=\"زر بإطار (Outline)\"; size=12; .end/view\n" +
            "    @view.Button=btnOutline label=\"زر بإطار\"; variant=\"outline\"; tone=\"primary\"; radius=12; .end/view\n\n" +
            "    @view.Text=lbl3 text=\"زر مُعطَّل (Disabled)\"; size=12; .end/view\n" +
            "    @view.Button=btnDisabled label=\"زر معطّل\"; state=\"disabled\"; radius=12; .end/view\n\n" +
            "    @view.Text=lbl4 text=\"زر أيقونة\"; size=12; .end/view\n" +
            "    @view.Button=btnIcon label=\"تنبيه\"; radius=20; .end/view\n\n" +
            "    @view.Text=lbl5 text=\"زر عدّاد تفاعلي\"; size=12; .end/view\n" +
            "    @view.Button=btnCounter label=\"اضغط هنا\"; onTap=bump(); radius=12; .end/view\n" +
            "    @view.Text=counterOut text=\"تم الضغط \" + tapCount + \" مرة\"; size=14; .end/view\n" +
            ".end/view\n"

    /** معرض صور: صورة معاينة كبيرة + شبكة مصغّرات قابلة للنقر (تبديل المعاينة عبر warp). */
    private fun indsinGalleryTemplate(): String =
        "// indsin/main.indsin — قالب \"معرض صور\" جاهز (محرّك indsin، @view.*)\n" +
            "// استبدل قيم src= بروابط/أسماء ملفات صورك الفعلية داخل مجلد المشروع.\n\n" +
            "warp selected = \"photo1.jpg\";\n\n" +
            "fun selectImage(src) { selected = src; }\n\n" +
            "@view.Column=root\n" +
            "    padding=16;\n" +
            "    gap=12;\n\n" +
            "    @view.Text=heading text=\"معرض الصور\"; size=\"title\"; .end/view\n\n" +
            "    @view.Card=preview\n" +
            "        padding=8;\n" +
            "        @view.Image=big src=selected; width=340; height=220; .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Wrap=grid gap=8;\n" +
            "        @view.Image=t1 src=\"photo1.jpg\"; width=100; height=100; onTap=selectImage(\"photo1.jpg\"); .end/view\n" +
            "        @view.Image=t2 src=\"photo2.jpg\"; width=100; height=100; onTap=selectImage(\"photo2.jpg\"); .end/view\n" +
            "        @view.Image=t3 src=\"photo3.jpg\"; width=100; height=100; onTap=selectImage(\"photo3.jpg\"); .end/view\n" +
            "        @view.Image=t4 src=\"photo4.jpg\"; width=100; height=100; onTap=selectImage(\"photo4.jpg\"); .end/view\n" +
            "        @view.Image=t5 src=\"photo5.jpg\"; width=100; height=100; onTap=selectImage(\"photo5.jpg\"); .end/view\n" +
            "        @view.Image=t6 src=\"photo6.jpg\"; width=100; height=100; onTap=selectImage(\"photo6.jpg\"); .end/view\n" +
            "    .end/view\n" +
            ".end/view\n"

    /** ويب فيو مدموج بشريط تنقّل بسيط: أزرار تبدّل الرابط عبر warp url. */
    private fun indsinWebViewTemplate(): String =
        "// indsin/main.indsin — قالب \"ويب فيو\" جاهز (محرّك indsin، @view.*)\n" +
            "// استبدل روابط url= أدناه بروابطك الفعلية.\n\n" +
            "warp url = \"https://example.com\";\n\n" +
            "fun openHome() { url = \"https://example.com\"; }\n" +
            "fun openDocs() { url = \"https://example.com/docs\"; }\n" +
            "fun openBlog() { url = \"https://example.com/blog\"; }\n\n" +
            "@view.Column=root\n" +
            "    padding=16;\n" +
            "    gap=10;\n\n" +
            "    @view.Text=heading text=\"متصفّح داخل التطبيق\"; size=\"title\"; .end/view\n\n" +
            "    @view.Row=nav gap=8;\n" +
            "        @view.Button=bHome label=\"الرئيسية\"; onTap=openHome(); .end/view\n" +
            "        @view.Button=bDocs label=\"التوثيق\"; onTap=openDocs(); .end/view\n" +
            "        @view.Button=bBlog label=\"المدونة\"; onTap=openBlog(); .end/view\n" +
            "    .end/view\n\n" +
            "    @view.Text=urlLabel text=url; size=12; .end/view\n\n" +
            "    @view.Card=frame\n" +
            "        padding=4;\n" +
            "        @view.WebView=browser url=url; width=360; height=480; .end/view\n" +
            "    .end/view\n" +
            ".end/view\n"

    /** واجهة ابتدائية حقيقية لمجلد indsin/ لأي مشروع جديد (بصياغة @view.* الفعلية التي يفهمها
     *  محرّك indsin/rin_indsin_*.h نفسه، لا نص وهمي) — تُفتح مباشرة في المحرر وفي المعاينة الحية. */
    private fun indsinStarterTemplateFor(projectName: String): String =
        "// indsin/main.indsin — نقطة الدخول لواجهة مشروع \"$projectName\" (محرّك indsin، @view.*)\n" +
            "// افتح هذا الملف في \"المعاينة الحية\" لرؤيته مرسوماً فعلياً داخل إطار جهاز.\n\n" +
            "@view.Column=root\n" +
            "    padding=16;\n" +
            "    gap=12;\n\n" +
            "    @view.Text=heading\n" +
            "        text=\"$projectName\";\n" +
            "        size=\"title\";\n" +
            "    .end/view\n\n" +
            "    @view.Text=subheading\n" +
            "        text=\"Built with indsin\";\n" +
            "    .end/view\n" +
            ".end/view\n"

    // ---- قوالب مشروع HTML ----

    private fun htmlIndexTemplate(name: String): String = """<!DOCTYPE html>
<html lang="ar" dir="rtl">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>$name</title>
  <link rel="stylesheet" href="style.css">
  <!-- ملف المنطق: أي ملف .rin يبدأ بالتوقيع //! rin:container web، أو سمِّه صراحةً بوسم link من نوع rin (انظر docs/html-projects.md) -->
</head>
<body>
  <main class="card">
    <h1>$name</h1>
    <p class="hint">الواجهة من index.html والمنطق من ملف الحاوية</p>

    <!-- عدّاد: rin-text يعرض متغيّراً، rin-click يستدعي دالة Rin -->
    <div class="count" rin-text="count">0</div>
    <div class="row">
      <button rin-click="add()">+1</button>
      <button rin-click="addBy(5)">+5</button>
      <button class="secondary" rin-click="reset()">تصفير</button>
    </div>
    <p class="note" rin-if="isHigh">وصل العدّاد إلى 10 أو أكثر</p>

    <hr>

    <!-- قائمة مهام: rin-for يكرّر العنصر، rin-class/rin-if/rin-else بحسب حالة كل مهمة -->
    <div class="add-row">
      <input type="text" placeholder="مهمة جديدة" rin-model="newTodo">
      <button rin-click="addTodo()">إضافة</button>
    </div>
    <ul class="todos">
      <li rin-for="t in todos" rin-class="done:t.done">
        <span class="title" rin-click="toggle(t.id)" rin-text="t.title"></span>
        <small rin-if="t.done">منجزة</small>
        <small rin-else>قيد التنفيذ</small>
        <button class="x" rin-click="removeTodo(t.id)">✕</button>
      </li>
    </ul>
    <p class="hint" rin-if="todos.length == 0">لا توجد مهام بعد</p>
    <p class="hint" rin-else>المتبقي: <span rin-text="remaining"></span> من <span rin-text="todos.length"></span></p>
  </main>
</body>
</html>
"""

    /** قالب «HTML + JS»: نفس مظهر قالب Rin (عدّاد + قائمة مهام) لكن المنطق JavaScript في script.js. */
    private fun htmlJsIndexTemplate(name: String): String = """<!DOCTYPE html>
<html lang="ar" dir="rtl">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>$name</title>
  <link rel="stylesheet" href="style.css">
</head>
<body>
  <main class="card">
    <h1>$name</h1>
    <p class="hint">الواجهة من index.html والمنطق من script.js (JavaScript)</p>

    <div class="count" id="count">0</div>
    <div class="row">
      <button data-add="1">+1</button>
      <button data-add="5">+5</button>
      <button class="secondary" id="reset">تصفير</button>
    </div>
    <p class="note" id="note" hidden>وصل العدّاد إلى 10 أو أكثر</p>

    <hr>

    <form class="add-row" id="addForm">
      <input type="text" id="newTodo" placeholder="مهمة جديدة" autocomplete="off">
      <button type="submit">إضافة</button>
    </form>
    <ul class="todos" id="todos"></ul>
    <p class="hint" id="empty">لا توجد مهام بعد</p>
    <p class="hint" id="left" hidden></p>

    <hr>

    <!-- جسر JS ↔ Rin: الزر يستدعي fun greet() في container.rin عبر rin.call، والنتيجة من rin.get -->
    <button id="callRin">نداء Rin</button>
    <p class="note" id="rinMessage"></p>
  </main>

  <script src="script.js"></script>
</body>
</html>
"""

    private fun htmlJsScriptTemplate(name: String): String = """// script.js — منطق مشروع "$name" بلغة JavaScript
// يُدمَج هذا الملف تلقائياً في الصفحة عند التشغيل (داخل التطبيق أو على http://localhost:7700/).
// المهام تُحفظ في localStorage فتبقى بعد إعادة التشغيل.
(function () {
  'use strict';

  var KEY = 'todos:' + document.title;
  var count = 0;
  var todos = load();
  var nextId = todos.reduce(function (m, t) { return Math.max(m, t.id); }, 0) + 1;

  var ui = {
    count: document.getElementById('count'),
    note: document.getElementById('note'),
    input: document.getElementById('newTodo'),
    list: document.getElementById('todos'),
    empty: document.getElementById('empty'),
    left: document.getElementById('left')
  };

  function load() {
    try { return JSON.parse(localStorage.getItem(KEY)) || []; } catch (e) { return []; }
  }

  function save() {
    try { localStorage.setItem(KEY, JSON.stringify(todos)); } catch (e) { /* التخزين غير متاح */ }
  }

  function render() {
    ui.count.textContent = count;
    ui.note.hidden = count < 10;

    ui.list.textContent = '';
    todos.forEach(function (t) {
      var li = document.createElement('li');
      if (t.done) li.className = 'done';

      var title = document.createElement('span');
      title.className = 'title';
      title.textContent = t.title;
      title.addEventListener('click', function () { t.done = !t.done; save(); render(); });

      var state = document.createElement('small');
      state.textContent = t.done ? 'منجزة' : 'قيد التنفيذ';

      var remove = document.createElement('button');
      remove.className = 'x';
      remove.textContent = '✕';
      remove.addEventListener('click', function () {
        todos = todos.filter(function (x) { return x.id !== t.id; });
        save(); render();
      });

      li.appendChild(title);
      li.appendChild(state);
      li.appendChild(remove);
      ui.list.appendChild(li);
    });

    var remaining = todos.filter(function (t) { return !t.done; }).length;
    ui.empty.hidden = todos.length > 0;
    ui.left.hidden = todos.length === 0;
    ui.left.textContent = 'المتبقي: ' + remaining + ' من ' + todos.length;
  }

  Array.prototype.forEach.call(document.querySelectorAll('[data-add]'), function (btn) {
    btn.addEventListener('click', function () { count += Number(btn.getAttribute('data-add')); render(); });
  });

  // JS ↔ Rin: container.rin حاوية جاهزة؛ نستدعي دالتها greet ثم نقرأ المتغير message (rin يُحقن عند التشغيل).
  document.getElementById('callRin').addEventListener('click', function () {
    var box = document.getElementById('rinMessage');
    if (!window.rin) { box.textContent = 'جسر Rin غير متاح'; return; }
    window.rin.call('greet', ui.input.value.trim() || 'زائر');
    box.textContent = window.rin.get('message');
  });

  document.getElementById('reset').addEventListener('click', function () { count = 0; render(); });

  document.getElementById('addForm').addEventListener('submit', function (e) {
    e.preventDefault();
    var text = ui.input.value.trim();
    if (!text) return;
    todos.push({ id: nextId++, title: text, done: false });
    ui.input.value = '';
    save(); render();
  });

  render();
})();
"""

    /** container.rin لمشروع «HTML + JS»: حاوية Rin موقَّعة تستدعيها JavaScript عبر rin.call / rin.get. */
    private fun htmlJsContainerTemplate(name: String): String = """${RinContainerFile.SIGNATURE}
// container.rin — حاوية Rin لمشروع "$name" (المنطق الرئيسي في script.js بلغة JavaScript)
// من JavaScript:  rin.call("greet", "اسم")   ثم   rin.get("message")
// المتغيرات العامة هنا هي حالة تقرؤها الصفحة، والدوال العلوية تُستدعى منها.

let message = "مرحباً من Rin";
let calls = 0;

fun greet(who) {
    calls = calls + 1;
    message = "مرحباً " + who + " — نداء رقم " + toString(calls) + " من Rin";
}
"""

    private fun htmlStyleTemplate(): String = """/* style.css — تنسيق index.html */
* { box-sizing: border-box; }

body {
  margin: 0;
  min-height: 100vh;
  display: flex;
  align-items: center;
  justify-content: center;
  font-family: system-ui, sans-serif;
  background: #0a0a10;
  color: #eceef7;
}

.card {
  width: min(92vw, 400px);
  padding: 28px 24px;
  border-radius: 16px;
  background: #14141c;
  text-align: center;
}

h1 { margin: 0 0 6px; font-size: 20px; }
.hint { margin: 8px 0; font-size: 13px; color: #9a9ab0; }
.count { margin: 10px 0 16px; font-size: 56px; font-weight: bold; }
.row { display: flex; gap: 8px; justify-content: center; margin-bottom: 12px; }
hr { border: none; border-top: 1px solid #2a2a38; margin: 18px 0; }

button {
  padding: 10px 18px;
  border: none;
  border-radius: 8px;
  background: #7c5cff;
  color: #fff;
  font-size: 15px;
}
button:active { filter: brightness(1.15); }
button.secondary { background: #2a2a38; }
button.x { padding: 4px 9px; background: transparent; color: #9a9ab0; }

input {
  flex: 1;
  min-width: 0;
  padding: 10px 12px;
  border: 1px solid #2a2a38;
  border-radius: 8px;
  background: #0a0a10;
  color: inherit;
  font-size: 15px;
}

.add-row { display: flex; gap: 8px; margin-bottom: 10px; }
.todos { list-style: none; margin: 0; padding: 0; text-align: start; }
.todos li { display: flex; align-items: center; gap: 8px; padding: 8px 4px; border-bottom: 1px solid #1f1f2b; }
.todos .title { flex: 1; }
.todos li small { color: #9a9ab0; font-size: 11px; }
.todos li.done .title { text-decoration: line-through; color: #7fe3a1; }
.note { margin-top: 10px; color: #7fe3a1; }
"""

    private fun htmlContainerTemplate(name: String): String = """${RinContainerFile.SIGNATURE} persist=count,todos,nextId
// container.rin — منطق مشروع "$name"
// السطر الأول توقيع «حاوية الويب»: به (لا باسم الملف) يتعرّف التطبيق على هذا الملف. persist= يحفظ تلك المتغيرات بين التشغيلات.
// المتغيرات العامة هنا هي "حالة" الصفحة، والدوال العلوية تُستدعى من index.html:
//   rin-text="count"          يعرض count          rin-click="add()"       يستدعي fun add()
//   rin-model="newTodo"       يربط حقل إدخال      rin-for="t in todos"    يكرّر عنصراً لكل مهمة
//   rin-if="isHigh"           يُظهر بشرط          rin-class="done:t.done" يضيف صنفاً بشرط

let count = 0;
let isHigh = false;

let todos = [];
let nextId = 1;
let newTodo = "";
let remaining = 0;

fun refresh() {
    isHigh = count >= 10;
    let left = 0;
    for (let t in todos) {
        if (!t["done"]) { left = left + 1; }
    }
    remaining = left;
}

fun add() {
    count = count + 1;
    refresh();
}

fun addBy(n) {
    count = count + n;
    refresh();
}

fun reset() {
    count = 0;
    refresh();
}

fun addTodo() {
    if (newTodo != "") {
        push(todos, {"id": nextId, "title": newTodo, "done": false});
        nextId = nextId + 1;
        newTodo = "";
    }
    refresh();
}

fun toggle(id) {
    for (let t in todos) {
        if (t["id"] == id) { t["done"] = !t["done"]; }
    }
    refresh();
}

fun removeTodo(id) {
    let kept = [];
    for (let t in todos) {
        if (t["id"] != id) { push(kept, t); }
    }
    todos = kept;
    refresh();
}
"""

    fun deleteProject(project: Project): Boolean = project.dir.deleteRecursively()

    fun renameProject(project: Project, newName: String): Project {
        require(isValidProjectName(newName)) { "اسم المشروع غير صالح" }
        val newDir = File(project.dir.parentFile, newName.trim())
        require(!newDir.exists()) { "يوجد مشروع بهذا الاسم بالفعل" }
        val ok = project.dir.renameTo(newDir)
        require(ok) { "تعذّر إعادة تسمية المشروع" }
        // ملف project.og.urin ينتقل تلقائياً مع المجلد؛ نحدّث فيه الاسم فقط (المعرّف id يبقى ثابتاً).
        runCatching { RinProjectMeta.update(newDir, project.type, newName.trim()) { it.copy(name = newName.trim()) } }
        return Project(newName.trim(), newDir, newDir.lastModified(), project.type)
    }

    // ---- ملفات داخل مشروع ----

    /**
     * أنواع الملفات "غير النصية" التي لا يصحّ فتحها/تعديلها كنص عادي في المحرر (صور/فيديو/صوت/خطوط/
     * أرشيفات/مستندات ثنائية...). أي امتداد آخر (بما فيه .rin وكل لغات البرمجة الأخرى) يُعامَل كملف
     * نصّي قابل للفتح في [MainActivity] كما كان الحال دائماً.
     */
    private val imageExtensions = setOf("jpg", "jpeg", "png", "webp", "gif", "bmp", "heic", "heif")
    private val videoExtensions = setOf("mp4", "mkv", "webm", "3gp", "mov", "avi", "m4v")
    private val audioExtensions = setOf("mp3", "wav", "ogg", "m4a", "flac", "aac", "opus")
    private val otherBinaryExtensions = setOf(
        "ttf", "otf", "woff", "woff2",
        "zip", "rar", "7z", "apk", "jar", "rinpak", "rinproj",
        "pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx"
    )

    private fun extensionOf(name: String): String = name.substringAfterLast('.', "").lowercase()

    fun isImageFile(name: String): Boolean = extensionOf(name) in imageExtensions
    fun isVideoFile(name: String): Boolean = extensionOf(name) in videoExtensions
    fun isAudioFile(name: String): Boolean = extensionOf(name) in audioExtensions
    fun isMediaFile(name: String): Boolean = isImageFile(name) || isVideoFile(name) || isAudioFile(name)

    /** true لأي ملف يُفضَّل فتحه بتطبيق خارجي (ACTION_VIEW) بدل معاينته داخل التطبيق أو فتحه كنص. */
    fun isBinaryFile(name: String): Boolean =
        isImageFile(name) || isVideoFile(name) || isAudioFile(name) || extensionOf(name) in otherBinaryExtensions

    /**
     * كل ملفات المشروع مباشرة داخل مجلده (بدون تنقيب في مجلدات فرعية مثل lib/ أو rin_installed/):
     * ملفات .rin كما كان الحال دائماً، بالإضافة إلى أي ملف آخر (صور/فيديو/صوت/خطوط/ملفات لغات
     * برمجة أخرى...) رُفع عبر "رفع ملف" أو "رفع وسائط".
     */
    fun listFiles(project: Project): List<RinFile> = listEntries(project, "").second

    /** حل مجلد نسبي [relDir] (فواصل "/"، فارغ = جذر المشروع) إلى [File] فعلي داخل مجلد المشروع. */
    fun resolveDir(project: Project, relDir: String): File {
        if (relDir.isBlank()) return project.dir
        var dir = project.dir
        for (segment in relDir.split('/').filter { it.isNotBlank() }) dir = File(dir, segment)
        return dir
    }

    /**
     * المجلدات والملفات الموجودة مباشرة (مستوى واحد فقط) داخل [relDir] (فارغ = جذر المشروع)،
     * لدعم التصفّح داخل مجلدات فرعية تُنشأ يدوياً أو عبر "/" في اسم ملف جديد أو فك أرشيف ZIP.
     */
    fun listEntries(project: Project, relDir: String): Pair<List<RinFolder>, List<RinFile>> {
        val dir = resolveDir(project, relDir)
        val prefix = if (relDir.isBlank()) "" else "${relDir.trim('/')}/"
        val children = (dir.listFiles() ?: emptyArray()).filter { it.name != ".rin_state" && it.name != ".rin_preview" } // حالة حاويات الويب المحفوظة
        val folders = children.filter { it.isDirectory }
            .map { RinFolder(it.name, "$prefix${it.name}", it, it.lastModified()) }
            .sortedByDescending { it.lastModified }
        val files = children.filter { it.isFile }
            .map { RinFile(it.name, it, it.length(), it.lastModified(), "$prefix${it.name}") }
            .sortedByDescending { it.lastModified }
        return folders to files
    }

    fun readFile(rinFile: RinFile): String = rinFile.file.readText()

    /**
     * يبحث عن ملف داخل المشروع بمساره النسبي الكامل [relPath] (مثل "ui/home.rin")، وليس فقط
     * اسمه المجرّد كما كان [listFiles] يفعل ضمناً — لازم لفتح ملفات داخل مجلدات فرعية بشكل صحيح
     * بدل الخلط بينها وبين ملف آخر بنفس الاسم في الجذر، أو فشل الفتح تماماً.
     */
    fun findFileByRelPath(project: Project, relPath: String): RinFile? {
        val trimmed = relPath.trim().trim('/')
        if (trimmed.isEmpty()) return null
        val target = File(project.dir, trimmed)
        if (!target.isFile) return null
        return RinFile(target.name, target, target.length(), target.lastModified(), trimmed)
    }

    /**
     * ينشئ ملفاً جديداً داخل [relDir] (فارغ = جذر المشروع). يقبل [fileName] بفواصل "/" لإنشاء
     * مجلدات فرعية تلقائياً قبل الملف (مثل "ui/screens/home.rin")، تماماً كما لو ضُغط زر
     * "مجلد جديد" لكل مستوى ثم أُنشئ الملف بداخله.
     */
    fun writeFile(project: Project, relDir: String, fileName: String, content: String): RinFile {
        val segments = fileName.trim().split('/').filter { it.isNotBlank() }
        require(segments.isNotEmpty()) { "اسم الملف غير صالح" }
        var dir = resolveDir(project, relDir)
        for (segment in segments.dropLast(1)) {
            dir = File(dir, segment)
            dir.mkdirs()
        }
        val safeName = ensureRinExtension(segments.last())
        val target = File(dir, safeName)
        target.writeText(content)
        val prefix = if (relDir.isBlank()) "" else "${relDir.trim('/')}/"
        val subDirPrefix = segments.dropLast(1).joinToString("") { "$it/" }
        return RinFile(safeName, target, target.length(), target.lastModified(), "$prefix$subDirPrefix$safeName")
    }

    /** إبقاءً على التوافق مع أي استدعاء قديم بلا [relDir] (يُنشئ الملف في جذر المشروع مباشرة). */
    fun writeFile(project: Project, fileName: String, content: String): RinFile =
        writeFile(project, "", fileName, content)

    fun deleteFile(rinFile: RinFile): Boolean = rinFile.file.delete()

    /** اسم مجلد/ملف صالح لمقطع مسار واحد: حروف/أرقام/شرطة/شرطة سفلية/عربي فقط. */
    fun isValidPathSegment(name: String): Boolean {
        val trimmed = name.trim()
        return trimmed.isNotEmpty() && trimmed.matches(Regex("^[A-Za-z0-9_\\-.\\u0600-\\u06FF ]{1,64}$"))
    }

    /** ينشئ مجلداً فرعياً جديداً داخل [relDir] (فارغ = جذر المشروع). */
    fun createFolder(project: Project, relDir: String, name: String): RinFolder {
        val trimmed = name.trim()
        require(isValidPathSegment(trimmed)) { "اسم المجلد غير صالح" }
        val parent = resolveDir(project, relDir)
        val target = File(parent, trimmed)
        require(!target.exists()) { "يوجد ملف أو مجلد بهذا الاسم بالفعل" }
        target.mkdirs()
        val prefix = if (relDir.isBlank()) "" else "${relDir.trim('/')}/"
        return RinFolder(trimmed, "$prefix$trimmed", target, target.lastModified())
    }

    fun deleteFolder(folder: RinFolder): Boolean = folder.dir.deleteRecursively()

    /**
     * يعيد تسمية ملف داخل مجلده الحالي (لا ينقله بين مجلدات). إن كتب المستخدم اسماً بلا امتداد
     * (مثل "notes" بدل "notes.rin")، يُبقي على الامتداد الأصلي للملف تلقائياً.
     */
    fun renameFile(project: Project, rinFile: RinFile, newName: String): RinFile {
        val trimmed = newName.trim()
        require(isValidPathSegment(trimmed)) { "اسم الملف غير صالح" }
        val finalName = if ('.' in trimmed) trimmed else {
            val dot = rinFile.name.lastIndexOf('.')
            if (dot > 0) "$trimmed${rinFile.name.substring(dot)}" else trimmed
        }
        val parentDir = rinFile.file.parentFile ?: project.dir
        val target = File(parentDir, finalName)
        require(!target.exists()) { "يوجد ملف بهذا الاسم بالفعل" }
        val ok = rinFile.file.renameTo(target)
        require(ok) { "تعذّر إعادة تسمية الملف" }
        val parentRelPath = rinFile.relPath.substringBeforeLast('/', "")
        val newRelPath = if (parentRelPath.isEmpty()) finalName else "$parentRelPath/$finalName"
        return RinFile(finalName, target, target.length(), target.lastModified(), newRelPath)
    }

    /** يعيد تسمية مجلد فرعي داخل مكانه الحالي (لا ينقله). */
    fun renameFolder(folder: RinFolder, newName: String): RinFolder {
        val trimmed = newName.trim()
        require(isValidPathSegment(trimmed)) { "اسم المجلد غير صالح" }
        val parentDir = folder.dir.parentFile ?: return folder
        val target = File(parentDir, trimmed)
        require(!target.exists()) { "يوجد ملف أو مجلد بهذا الاسم بالفعل" }
        val ok = folder.dir.renameTo(target)
        require(ok) { "تعذّر إعادة تسمية المجلد" }
        val parentRelPath = folder.relPath.substringBeforeLast('/', "")
        val newRelPath = if (parentRelPath.isEmpty()) trimmed else "$parentRelPath/$trimmed"
        return RinFolder(trimmed, newRelPath, target, target.lastModified())
    }

    /**
     * ينسخ [rinFile] داخل مجلده الحالي نفسه باسم فريد تلقائياً: "name (2).ext" ثم "name (3).ext"
     * وهكذا إن كانت النسخة السابقة موجودة أصلاً (نفس تعارف "نسخ" في مستكشفات الملفات المعروفة).
     */
    fun duplicateFile(rinFile: RinFile): RinFile {
        val parentDir = rinFile.file.parentFile ?: throw IllegalStateException("لا يوجد مجلد أب للملف")
        val dot = rinFile.name.lastIndexOf('.')
        val base = if (dot > 0) rinFile.name.substring(0, dot) else rinFile.name
        val ext = if (dot > 0) rinFile.name.substring(dot) else ""
        var candidate: File
        var n = 2
        do {
            candidate = File(parentDir, "$base ($n)$ext")
            n++
        } while (candidate.exists())
        rinFile.file.copyTo(candidate)
        val parentRelPath = rinFile.relPath.substringBeforeLast('/', "")
        val newRelPath = if (parentRelPath.isEmpty()) candidate.name else "$parentRelPath/${candidate.name}"
        return RinFile(candidate.name, candidate, candidate.length(), candidate.lastModified(), newRelPath)
    }

    /**
     * ينقل [rinFile] إلى مجلد آخر [destRelDir] (فارغ = جذر المشروع) بنفس اسمه. يفشل صراحةً إن
     * وُجد ملف بنفس الاسم في الوجهة، أو كانت الوجهة نفس المجلد الحالي (نقل بلا فائدة).
     */
    fun moveFile(project: Project, rinFile: RinFile, destRelDir: String): RinFile {
        val destDir = resolveDir(project, destRelDir)
        destDir.mkdirs()
        val target = File(destDir, rinFile.name)
        require(target.canonicalPath != rinFile.file.canonicalPath) { "الملف موجود بالفعل في هذا المجلد" }
        require(!target.exists()) { "يوجد ملف بهذا الاسم في المجلد الوجهة بالفعل" }
        val ok = rinFile.file.renameTo(target)
        require(ok) { "تعذّر نقل الملف" }
        val prefix = if (destRelDir.isBlank()) "" else "${destRelDir.trim('/')}/"
        return RinFile(rinFile.name, target, target.length(), target.lastModified(), "$prefix${rinFile.name}")
    }

    /**
     * بحث عن الملفات داخل المشروع كله (بكل مجلداته الفرعية، لا مستوى واحد فقط كـ[listEntries])
     * بمطابقة جزئية غير حسّاسة لحالة الأحرف على اسم الملف، لدعم شريط "🔍 البحث في الملفات" في
     * مستكشف المشروع. نتيجة فارغة لاستعلام فارغ (لا تُرجع كل الملفات دفعة واحدة بلا داعٍ).
     */
    fun searchFiles(project: Project, query: String): List<RinFile> {
        val trimmed = query.trim()
        if (trimmed.isEmpty()) return emptyList()
        val results = mutableListOf<RinFile>()
        fun walk(dir: File, relDir: String) {
            val children = dir.listFiles() ?: return
            val prefix = if (relDir.isBlank()) "" else "${relDir.trim('/')}/"
            for (child in children.sortedBy { it.name }) {
                if (child.isDirectory) {
                    walk(child, "$prefix${child.name}")
                } else if (child.name.contains(trimmed, ignoreCase = true)) {
                    results += RinFile(child.name, child, child.length(), child.lastModified(), "$prefix${child.name}")
                }
            }
        }
        walk(project.dir, "")
        return results
    }

    /**
     * إن كتب المستخدم امتداداً صريحاً (نقطة قبل جزء أخير غير فارغ، مثل "layout.indsin" أو
     * "sketch.illust") يبقى كما هو — قبل هذا الإصلاح كان أي اسم لا ينتهي حرفياً بـ".rin" يُقحَم
     * ".rin" في آخره (فـ"layout.indsin" كان يصبح "layout.indsin.rin" خطأً)، ما كان يمنع إنشاء
     * أي نوع ملف آخر (.indsin، .illust...) من زر "ملف جديد" فعلياً. بلا امتداد إطلاقاً -> ".rin"
     * افتراضياً كما كان دائماً (لا كسر لأي سلوك حالي لملفات .rin العادية).
     */
    private fun ensureRinExtension(name: String): String {
        val trimmed = name.trim()
        val dot = trimmed.lastIndexOf('.')
        return if (dot > 0 && dot < trimmed.length - 1) trimmed else "$trimmed$RIN_EXTENSION"
    }

    /**
     * "رفع" ملف من الجهاز (أو أي مزوّد SAF: تخزين محلي، Google Drive، معرض الصور/الفيديو...) إلى
     * داخل المشروع. يحتفظ بامتداد الملف الأصلي كما هو (لم يعد يُجبَر على .rin، حتى تُقبل أنواع
     * أخرى: صور، فيديو، صوت، خطوط، ملفات لغات برمجة أخرى...)، وينسخ المحتوى بايتاً بايت (لا كنص
     * UTF-8) حتى لا تتلف الملفات الثنائية (صور/فيديو/صوت) عند الاستيراد.
     */
    fun importFileFromUri(context: Context, project: Project, uri: Uri, relDir: String = ""): RinFile {
        val resolver: ContentResolver = context.contentResolver
        val displayName = queryDisplayName(resolver, uri) ?: uri.lastPathSegment ?: "imported"

        // يُرفَع الملف داخل المجلد الذي يتصفّحه المستخدم حالياً [relDir]، لا داخل جذر المشروع
        // دوماً كما كان سابقاً — حتى لا "يختفي" الملف المرفوع من المجلد الفرعي المفتوح فعلياً.
        val targetDir = resolveDir(project, relDir)
        targetDir.mkdirs()

        var safeName = sanitizeFileName(displayName)
        if (safeName.isBlank()) safeName = "imported"
        var target = File(targetDir, safeName)
        var counter = 1
        // تفادي الكتابة فوق ملف موجود بنفس الاسم: أضف رقماً متسلسلاً قبل الامتداد (إن وجد).
        while (target.exists()) {
            val dot = safeName.lastIndexOf('.')
            safeName = if (dot > 0) {
                "${safeName.substring(0, dot)}_$counter${safeName.substring(dot)}"
            } else {
                "${safeName}_$counter"
            }
            target = File(targetDir, safeName)
            counter++
        }

        val input = resolver.openInputStream(uri)
            ?: throw IllegalStateException("تعذّرت قراءة الملف المحدد")
        input.use { streamIn ->
            BufferedOutputStream(FileOutputStream(target)).use { streamOut ->
                streamIn.copyTo(streamOut)
            }
        }
        val prefix = if (relDir.isBlank()) "" else "${relDir.trim('/')}/"
        return RinFile(safeName, target, target.length(), target.lastModified(), "$prefix$safeName")
    }

    private fun sanitizeFileName(name: String): String =
        name.replace(Regex("[^A-Za-z0-9_\\-.\\u0600-\\u06FF]"), "_")

    // ---- مكتبات المشروع (lib/ *.og.rin) ----
    //
    // كل مشروع يملك مجلداً فرعياً lib/ (أسفل basePath الممرَّر لـ RinEngine)، وأي ملف
    // بداخله بامتداد .og.rin هو "مكتبة" يمكن لأي كود في هذا المشروع استيرادها مباشرة عبر
    // @import "lib/<name>.og.rin"; بالضبط بنفس آلية المكتبات القياسية الخمس المدمجة —
    // فرق المستخدم الوحيد هو أنّ مكتباته توجد فعلياً على القرص بدل أن تكون مدمجة في الثنائي.

    private const val LIB_DIR = "lib"
    private const val LIB_EXTENSION = ".og.rin"

    /** مجلد lib/ الخاص بالمشروع، يُنشأ تلقائياً إن لم يكن موجوداً. */
    fun libDir(project: Project): File {
        val dir = File(project.dir, LIB_DIR)
        if (!dir.exists()) dir.mkdirs()
        return dir
    }

    /** اسم مكتبة صالح: حروف/أرقام/شرطة/شرطة سفلية فقط (قبل امتداد .og.rin)، لتفادي مشاكل مسارات الاستيراد. */
    fun isValidLibraryName(name: String): Boolean {
        val base = name.trim().removeSuffix(LIB_EXTENSION)
        return base.isNotEmpty() && base.matches(Regex("^[A-Za-z0-9_\\-]{1,64}$"))
    }

    /** كل مكتبات المشروع (ملفات lib/ *.og.rin)، الأحدث تعديلاً أولاً. */
    fun listLibraries(project: Project): List<RinLibrary> {
        return (libDir(project).listFiles { f -> f.isFile && f.name.endsWith(LIB_EXTENSION) } ?: emptyArray())
            .map { RinLibrary(it.name, it, it.length(), it.lastModified()) }
            .sortedByDescending { it.lastModified }
    }

    fun readLibrary(library: RinLibrary): String = library.file.readText()

    /** يُنشئ مكتبة جديدة (فارغة أو بمحتوى بدائي جاهز) داخل lib/ الخاص بالمشروع. */
    fun createLibrary(project: Project, name: String): RinLibrary {
        val trimmed = name.trim()
        require(isValidLibraryName(trimmed)) { "اسم المكتبة غير صالح (حروف/أرقام/شرطة فقط)" }
        val safeName = ensureLibExtension(trimmed)
        val target = File(libDir(project), safeName)
        require(!target.exists()) { "توجد مكتبة بهذا الاسم بالفعل" }
        val libId = safeName.removeSuffix(LIB_EXTENSION)
        target.writeText(
            "// ============================================================================\n" +
                "//  lib/$safeName — مكتبتك الخاصة\n" +
                "//  استيراد:\n" +
                "//    @import \"lib/$safeName\";\n" +
                "//    @import \"lib/$safeName\" as $libId;\n" +
                "// ============================================================================\n\n" +
                "fun hello() {\n" +
                "    return \"مرحباً من مكتبة $libId\";\n" +
                "}\n"
        )
        return RinLibrary(safeName, target, target.length(), target.lastModified())
    }

    fun writeLibrary(project: Project, library: RinLibrary, content: String): RinLibrary {
        val target = File(libDir(project), library.name)
        target.writeText(content)
        return RinLibrary(library.name, target, target.length(), target.lastModified())
    }

    fun deleteLibrary(library: RinLibrary): Boolean = library.file.delete()

    /** يعيد تسمية مكتبة lib/ *.og.rin، مع فرض امتداد .og.rin دوماً على الاسم الجديد. */
    fun renameLibrary(project: Project, library: RinLibrary, newName: String): RinLibrary {
        val trimmed = newName.trim().removeSuffix(LIB_EXTENSION)
        require(isValidLibraryName(trimmed)) { "اسم المكتبة غير صالح (حروف/أرقام/شرطة فقط)" }
        val safeName = ensureLibExtension(trimmed)
        val target = File(libDir(project), safeName)
        require(!target.exists()) { "توجد مكتبة بهذا الاسم بالفعل" }
        val ok = library.file.renameTo(target)
        require(ok) { "تعذّر إعادة تسمية المكتبة" }
        return RinLibrary(safeName, target, target.length(), target.lastModified())
    }

    private fun ensureLibExtension(name: String): String =
        if (name.endsWith(LIB_EXTENSION)) name else "$name$LIB_EXTENSION"

    /**
     * "رفع" مكتبة من الجهاز (أو أي مزوّد SAF) إلى داخل lib/ الخاص بالمشروع، مثل
     * [importFileFromUri] تماماً لكن للمكتبات: يضمن امتداد .og.rin دوماً حتى لو كان
     * اسم الملف الأصلي على الجهاز مختلفاً (مثل mylib.rin أو mylib.txt).
     */
    fun importLibraryFromUri(context: Context, project: Project, uri: Uri): RinLibrary {
        val resolver: ContentResolver = context.contentResolver
        val displayName = queryDisplayName(resolver, uri) ?: uri.lastPathSegment ?: "imported"
        val text = resolver.openInputStream(uri)?.bufferedReader()?.use { it.readText() }
            ?: throw IllegalStateException("تعذّرت قراءة المكتبة المحددة")

        val baseName = sanitizeFileName(displayName)
            .removeSuffix(".rin").removeSuffix(LIB_EXTENSION).removeSuffix(".txt")
        var safeName = ensureLibExtension(baseName.ifBlank { "library" })
        var target = File(libDir(project), safeName)
        var counter = 1
        while (target.exists()) {
            val base = safeName.removeSuffix(LIB_EXTENSION)
            safeName = "${base}_$counter$LIB_EXTENSION"
            target = File(libDir(project), safeName)
            counter++
        }
        target.writeText(text)
        return RinLibrary(safeName, target, target.length(), target.lastModified())
    }

    // ---- رفع أرشيف مضغوط (ZIP) وفك ضغطه داخل المشروع، وتنزيل المشروع كأرشيف ----
    //
    // "رفع مضغوط": يقرأ ملف .zip من [uri] عبر ContentResolver ويفكّ ضغطه مباشرة داخل
    // مجلد المشروع، محافظاً على بنية المجلدات الداخلية للأرشيف (مثل lib/mylib.og.rin).
    // نتحقق من كل مسار داخل الأرشيف حتى لا يخرج ("Zip Slip") إلى خارج مجلد المشروع.

    /** معلومات حزمة مشروع Rin الرسمية بعد فحص الـManifest. */
    data class ProjectPackageInfo(
        val name: String,
        val type: ProjectType,
        val formatVersion: Int,
        val entry: String,
        val fileCount: Int,
        val hasManifest: Boolean,
        /** true إن كانت الحزمة بصيغة .rinproj القديمة (بلا بصمات تحقق). */
        val legacy: Boolean = false,
        val totalBytes: Long = 0L,
        val generator: String = "",
        /** معرّف مفتاح المُوقِّع إن كانت الحزمة موقّعة وصحيحة التوقيع، وإلا null. */
        val signerKeyId: String? = null,
        val version: String = "",
        val author: String = "",
        val permissions: List<String> = emptyList(),
        val id: String = "",
        val description: String = "",
        val license: String = "",
        val tags: List<String> = emptyList(),
        val minRinVersion: String = "",
        /** أيقونة الحزمة (PNG) بعد التحقق من بصمتها، أو null. */
        val iconPng: ByteArray? = null,
        /** التحليل الأمني ([RinPak.analyze]) — null للصيغة القديمة. */
        val analysis: RinPak.Analysis? = null,
        /** بصمة الجذر SHA-256 لمحتوى الحزمة. */
        val root: String = ""
    )

    /** يفكّ ضغط ZIP legacy داخل مشروع موجود. أبقيناه للتوافق فقط؛ الصيغة الرسمية هي .rinproj. */
    fun importZipFromUri(context: Context, project: Project, uri: Uri, relDir: String = ""): Int {
        val resolver: ContentResolver = context.contentResolver
        val projectRoot = project.dir.canonicalFile
        // يُفكّ الأرشيف داخل المجلد الحالي [relDir] بدل جذر المشروع دوماً؛ حد الأمان (منع
        // الخروج عبر Zip Slip) يبقى محسوباً بالنسبة لجذر المشروع كاملاً وليس المجلد الحالي فقط.
        val targetRoot = resolveDir(project, relDir).canonicalFile
        targetRoot.mkdirs()
        var extractedCount = 0
        val input = resolver.openInputStream(uri)
            ?: throw IllegalStateException("تعذّرت قراءة الأرشيف المحدد")
        ZipInputStream(input).use { zip ->
            var entry: ZipEntry? = zip.nextEntry
            while (entry != null) {
                val safeRelPath = sanitizeZipEntryPath(entry.name)
                if (safeRelPath != null) {
                    val outFile = File(targetRoot, safeRelPath)
                    if (outFile.canonicalFile.path == projectRoot.path ||
                        outFile.canonicalFile.path.startsWith(projectRoot.path + File.separator)) {
                        if (entry.isDirectory) outFile.mkdirs() else {
                            outFile.parentFile?.mkdirs()
                            BufferedOutputStream(FileOutputStream(outFile)).use { out -> zip.copyTo(out) }
                            extractedCount++
                        }
                    }
                }
                zip.closeEntry()
                entry = zip.nextEntry
            }
        }
        return extractedCount
    }

    /**
     * يستورد حزمة RinPak (.rinpak) — أو .rinproj القديمة — كعملية ذرية:
     * 1) يقرأ manifest، 2) يتحقق من الصيغة والمسارات، 3) يفكها في مجلد مؤقت،
     * 4) يكتب metadata المتوافق، 5) ينقل المجلد للمشاريع فقط بعد نجاح كل الفحوص.
     */
    fun importProjectPackage(
        context: Context,
        uri: Uri,
        requestedName: String? = null,
        /** true: إن وُجد مشروع بنفس الاسم يُستبدل (بعد نجاح الفك والتحقق فقط) بدل إنشاء نسخة `_2`. */
        replaceExisting: Boolean = false,
        onProgress: ((doneBytes: Long, totalBytes: Long) -> Unit)? = null,
        isCancelled: (() -> Boolean)? = null
    ): Project {
        val resolver = context.contentResolver
        val sourceName = queryDisplayName(resolver, uri) ?: "project$OFFICIAL_PROJECT_EXTENSION"
        val root = projectsRoot(context)
        sweepStaleTemp(root)
        val tempRoot = File(root, ".import_${System.currentTimeMillis()}_${(1000..9999).random()}")
        require(!tempRoot.exists()) { "تعذّر إنشاء مساحة استيراد مؤقتة" }
        tempRoot.mkdirs()
        var committed = false
        try {
            val name: String
            val type: ProjectType
            var packManifest: RinPak.Manifest? = null
            if (isRinPak(resolver, uri)) {
                val manifest = openPackage(resolver, uri).use { RinPak.extract(it, tempRoot, onProgress, isCancelled) }
                // الحزمة التي تتطلب Rin أحدث لا تُثبَّت (قد تعتمد ميزات غير موجودة هنا).
                require(!RinPak.analyze(manifest, appVersionName(context)).incompatible) {
                    "الحزمة تتطلب Rin ${manifest.meta.minRinVersion} أو أحدث"
                }
                packManifest = manifest
                name = manifest.name; type = ProjectType.fromId(manifest.type)
            } else {
                val manifestText = extractProjectPackage(resolver, uri, tempRoot, requireManifest = true)
                val info = parseProjectManifest(manifestText)
                require(info.formatVersion == PROJECT_FORMAT_VERSION) {
                    "إصدار حزمة Rin غير مدعوم: ${info.formatVersion}"
                }
                name = info.name; type = info.type
            }
            require(File(tempRoot, "main.rin").isFile) {
                "الحزمة غير صالحة: الملف main.rin مفقود"
            }

            val safeBase = sanitizeProjectName(requestedName?.trim().orEmpty().ifBlank { name.ifBlank { sourceName } })
            val replacing = replaceExisting && File(root, safeBase).isDirectory
            val finalName = if (replacing) safeBase else uniqueProjectName(context, safeBase)
            val finalDir = File(root, finalName)

            // الاستبدال: المشروع القديم يُنقل جانباً أولاً، فإن فشل التثبيت يُعاد كما كان — لا فقدان بيانات.
            var backup: File? = null
            if (replacing) {
                backup = File(root, ".replaced_${System.currentTimeMillis()}_${(1000..9999).random()}")
                require(finalDir.renameTo(backup)) { "تعذّر استبدال المشروع الحالي" }
            } else {
                require(!finalDir.exists()) { "يوجد مشروع بهذا الاسم بالفعل" }
            }
            if (!tempRoot.renameTo(finalDir)) {
                backup?.renameTo(finalDir)
                throw IllegalStateException("تعذّر تثبيت المشروع المستورد")
            }
            committed = true
            backup?.deleteRecursively()
            // المانيفست المتحقَّق منه يتقدّم على project.og.urin المضمَّن (انظر RinProjectMeta.withManifest).
            writeProjectMeta(finalDir, type, packManifest, finalName)
            return Project(finalName, finalDir, finalDir.lastModified(), type)
        } finally {
            if (!committed && tempRoot.exists()) tempRoot.deleteRecursively()
        }
    }

    // ---- استرداد مستودع (GitHub وغيره): انظر RepoRestore ----

    /**
     * مجلد مؤقت مخفي (.import_*) داخل جذر المشاريع نفسه، كي يكون نقله لاحقاً إلى مجلد المشروع النهائي
     * عملية rename ذرّية على نفس نظام الملفات. يُنظَّف تلقائياً إن انقطعت العملية ([sweepStaleTemp]).
     */
    fun newImportTempDir(context: Context): File {
        val root = projectsRoot(context)
        sweepStaleTemp(root)
        val temp = File(root, ".import_${System.currentTimeMillis()}_${(1000..9999).random()}")
        require(temp.mkdirs()) { "تعذّر إنشاء مساحة استيراد مؤقتة" }
        return temp
    }

    /**
     * يثبّت شجرة ملفات جاهزة ([tree]، يجب أن تكون داخل مجلد مؤقت من [newImportTempDir]) كمشروع جديد
     * باسم فريد، ويكتب بيانات المشروع الوصفية بالنوع [type]. لا يشترط وجود main.rin (المستودعات العامة
     * لا تحويه دائماً).
     */
    fun installImportedTree(context: Context, tree: File, requestedName: String, type: ProjectType): Project {
        val root = projectsRoot(context)
        val finalName = uniqueProjectName(context, sanitizeProjectName(requestedName))
        val finalDir = File(root, finalName)
        require(!finalDir.exists()) { "يوجد مشروع بهذا الاسم بالفعل" }
        if (!tree.renameTo(finalDir)) throw IllegalStateException("تعذّر تثبيت المشروع المستورد")
        writeProjectMeta(finalDir, type, null, finalName)
        return Project(finalName, finalDir, finalDir.lastModified(), type)
    }

    /** يحذف بقايا استيراد/استبدال انقطع (انهيار أو قتل التطبيق) أقدم من ساعة. */
    private fun sweepStaleTemp(root: File) {
        val cutoff = System.currentTimeMillis() - 60L * 60L * 1000L
        root.listFiles { f -> f.isDirectory && (f.name.startsWith(".import_") || f.name.startsWith(".replaced_")) }
            ?.filter { it.lastModified() < cutoff }
            ?.forEach { it.deleteRecursively() }
    }

    /** هل يوجد مشروع بهذا الاسم (بعد التنظيف)؟ — لعرض خيار «استبدال» في معاينة الاستيراد. */
    /**
     * يطبّق [ProjectBlueprint] فوق مشروع أُنشئ للتو: يكتب ملفات البنية (README/src/tests/docs/…) دون أن يمسّ
     * أي ملف موجود، ويضيف كتلة استيراد المكتبات المختارة أعلى main.rin (لا تُكرَّر إن وُجدت).
     * يرمي IOException عند فشل الكتابة؛ المستدعي (المعالج) يعرضها كرسالة خطأ.
     */
    fun applyBlueprint(project: Project, blueprint: ProjectBlueprint) {
        val stamp = java.text.SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", java.util.Locale.US)
            .apply { timeZone = java.util.TimeZone.getTimeZone("UTC") }.format(java.util.Date())
        for (entry in blueprint.plan(stamp)) {
            val target = File(project.dir, entry.path)
            // حماية من أي مسار يخرج عن مجلد المشروع
            if (!target.canonicalPath.startsWith(project.dir.canonicalPath + File.separator)) continue
            if (entry.dir) { target.mkdirs(); continue }
            if (target.exists()) continue
            target.parentFile?.mkdirs()
            target.writeText(entry.content)
        }
        if (!blueprint.isWeb) {
            val main = File(project.dir, "main.rin")
            val original = if (main.exists()) main.readText() else ""
            val patched = blueprint.patchMain(original)
            if (patched != original) main.writeText(patched)
        }
    }

    fun projectExists(context: Context, name: String): Boolean =
        File(projectsRoot(context), sanitizeProjectName(name)).isDirectory

    private fun openPackage(resolver: ContentResolver, uri: Uri): java.io.InputStream =
        resolver.openInputStream(uri) ?: throw IllegalStateException("تعذّرت قراءة حزمة المشروع")

    private fun isRinPak(resolver: ContentResolver, uri: Uri): Boolean =
        openPackage(resolver, uri).use { RinPak.looksLikeRinPak(it) }

    /** يقرأ معلومات مشروع من .rinproj بدون تثبيته داخل مجلد المشاريع. */
    fun inspectProjectPackage(context: Context, uri: Uri): ProjectPackageInfo {
        val resolver = context.contentResolver
        if (isRinPak(resolver, uri)) {
            val m = openPackage(resolver, uri).use { RinPak.inspect(it) }
            return ProjectPackageInfo(
                name = sanitizeProjectName(m.name), type = ProjectType.fromId(m.type),
                formatVersion = m.specVersion, entry = m.entry, fileCount = m.fileCount,
                hasManifest = true, legacy = false, totalBytes = m.totalBytes,
                generator = "${m.generatorName} ${m.generatorVersion}".trim(),
                signerKeyId = m.signature?.keyId, version = m.meta.version, author = m.meta.author,
                permissions = m.meta.permissions, id = m.meta.id, description = m.meta.description,
                license = m.meta.license, tags = m.meta.tags, minRinVersion = m.meta.minRinVersion,
                iconPng = m.iconPng, analysis = RinPak.analyze(m, appVersionName(context)), root = m.root
            )
        }
        val tempRoot = File(context.cacheDir, "rinpak_inspect_${System.currentTimeMillis()}_${(1000..9999).random()}")
        tempRoot.mkdirs()
        return try {
            val manifestText = extractProjectPackage(resolver, uri, tempRoot, requireManifest = true)
            parseProjectManifest(manifestText).copy(legacy = true)
        } finally {
            tempRoot.deleteRecursively()
        }
    }

    private fun parseProjectManifest(text: String): ProjectPackageInfo {
        val o = JSONObject(text)
        require(o.optString("format") == PROJECT_FORMAT) { "هذا الملف ليس حزمة مشروع Rin رسمية" }
        val version = o.optInt("formatVersion", -1)
        require(version > 0) { "Manifest الخاص بالمشروع غير صالح" }
        val name = sanitizeProjectName(o.optString("name", "RinProject"))
        val type = ProjectType.fromId(o.optString("type", ProjectType.FREE.id))
        val entry = o.optString("entry", "main.rin")
        require(entry == "main.rin") { "ملف الدخول غير مدعوم: $entry" }
        val fileCount = o.optInt("fileCount", 0).coerceAtLeast(0)
        return ProjectPackageInfo(name, type, version, entry, fileCount, true)
    }

    private fun extractProjectPackage(
        resolver: ContentResolver,
        uri: Uri,
        destination: File,
        requireManifest: Boolean
    ): String {
        val root = destination.canonicalFile
        var manifestText: String? = null
        var entryCount = 0
        var totalBytes = 0L
        val seenEntries = HashSet<String>()
        val input = resolver.openInputStream(uri) ?: throw IllegalStateException("تعذّرت قراءة حزمة المشروع")
        ZipInputStream(input).use { zip ->
            var entry = zip.nextEntry
            while (entry != null) {
                entryCount++
                require(entryCount <= 10000) { "الحزمة تحتوي عدداً كبيراً جداً من الملفات" }
                val normalizedEntry = entry.name.replace('\\', '/') .trim('/')
                require(seenEntries.add(normalizedEntry)) { "الحزمة تحتوي عنصراً مكرراً: ${entry.name}" }
                val safeRel = sanitizeZipEntryPath(entry.name)
                require(safeRel != null) { "الحزمة تحتوي مساراً غير آمن: ${entry.name}" }
                val out = File(root, safeRel).canonicalFile
                require(out.path == root.path || out.path.startsWith(root.path + File.separator)) {
                    "الحزمة تحتوي مساراً خارج جذر المشروع"
                }
                if (entry.isDirectory) {
                    out.mkdirs()
                } else {
                    require(entry.compressedSize <= 64L * 1024L * 1024L || entry.compressedSize < 0) {
                        "ملف داخل الحزمة أكبر من الحد المسموح"
                    }
                    out.parentFile?.mkdirs()
                    BufferedOutputStream(FileOutputStream(out)).use { target ->
                        val buffer = ByteArray(DEFAULT_BUFFER_SIZE)
                        while (true) {
                            val n = zip.read(buffer)
                            if (n <= 0) break
                            totalBytes += n
                            require(totalBytes <= 256L * 1024L * 1024L) { "حجم محتوى المشروع يتجاوز الحد المسموح" }
                            target.write(buffer, 0, n)
                        }
                    }
                    if (safeRel == PROJECT_MANIFEST) {
                        manifestText = out.readText(Charsets.UTF_8)
                    }
                }
                zip.closeEntry()
                entry = zip.nextEntry
            }
        }
        if (requireManifest) require(!manifestText.isNullOrBlank()) { "حزمة Rin تفتقد $PROJECT_MANIFEST" }
        return manifestText ?: "{}"
    }

    /** اسم مشروع صالح للاستخدام كمجلد، مع إزالة الامتداد الرسمي إن ظهر في الاسم. */
    private fun sanitizeProjectName(raw: String): String {
        val normalized = raw.trim().removeSuffix(OFFICIAL_PROJECT_EXTENSION).removeSuffix(LEGACY_PROJECT_EXTENSION)
            .replace(Regex("[^A-Za-z0-9_\\-\\u0600-\\u06FF ]"), "_")
            .replace(Regex("\\s+"), " ")
            .trim()
        return normalized.take(64).ifBlank { "ImportedProject" }
    }

    private fun uniqueProjectName(context: Context, requested: String): String {
        val root = projectsRoot(context)
        if (!File(root, requested).exists()) return requested
        var i = 2
        while (File(root, "${requested}_$i").exists()) i++
        return "${requested}_$i"
    }

    /**
     * يصدر المشروع بصيغة RinPak الرسمية (.rinpak): ZIP بترتيب ثابت — mimetype ثم
     * META-INF/manifest.json (الهوية + SHA-256 لكل ملف) ثم content/ (شجرة المشروع). التفاصيل في
     * docs/rinpak-format.md. الملفات المخفية (مثل .rin_state) لا تُصدَّر.
     */
    fun exportProject(context: Context, project: Project, meta: RinPak.PackMeta? = null): File {
        val cacheDir = File(context.cacheDir, "project_exports").apply { mkdirs() }
        val packageFile = File(cacheDir, "${sanitizeProjectName(project.name)}$OFFICIAL_PROJECT_EXTENSION")
        if (packageFile.exists()) packageFile.delete()
        try {
            val appVersion = appVersionName(context)
            // الحقول التي لا يحررها حوار التصدير (id/وسوم/صلاحيات/اعتماديات/أدنى إصدار) تأتي من project.og.urin.
            val pm = readProjectMeta(project)
            val merged = (meta ?: loadPackMeta(context, project)).copy(
                id = pm.id.takeIf { RinPak.isValidId(it) } ?: RinPak.makeId(project.name),
                tags = pm.tags, permissions = pm.permissions, dependencies = pm.dependencies,
                minRinVersion = pm.minRinVersion.ifBlank { appVersion }
            )
            FileOutputStream(packageFile).use { out ->
                RinPak.write(
                    sourceDir = project.dir, name = project.name, typeId = project.type.id, out = out,
                    generatorVersion = appVersion, iconPng = packIcon(context, project, pm),
                    meta = merged, signer = RinPakSigner.forDevice(context)
                )
            }
        } catch (t: Throwable) {
            packageFile.delete()
            throw t
        }
        return packageFile
    }

    /**
     * أيقونة الحزمة: PNG يحدّدها المشروع (حقل icon في project.og.urin) إن كانت صالحة، وإلا شعار RinPak
     * المضمّن (res/raw/rinpak_pack_icon.png) فيحمل كل ملف مصدَّر هويته البصرية.
     */
    private fun packIcon(context: Context, project: Project, meta: RinProjectMeta): ByteArray? {
        RinProjectMeta.resolveIcon(project.dir, meta.icon)?.let { f -> runCatching { return f.readBytes() } }
        return runCatching {
            context.resources.openRawResource(R.raw.rinpak_pack_icon).use { it.readBytes() }
        }.getOrNull()?.takeIf { it.size <= RinPak.MAX_ICON_BYTES }
    }

    // ───────── البيانات الوصفية للحزمة (الإصدار/المؤلف/الوصف/الرخصة) ─────────
    // المصدر الأساسي الآن project.og.urin داخل المشروع (ينتقل مع المشروع ومع الحزمة)؛ ملف rinpak_meta/ القديم
    // يبقى احتياطاً للقيم التي لم تُكتب بعد في project.og.urin.
    // تُحفظ خارج شجرة المشروع (filesDir/rinpak_meta/<اسم>.json) كي لا تدخل الحزمة ولا تظهر في شاشة الملفات.

    private fun packMetaFile(context: Context, project: Project): File =
        File(File(context.filesDir, "rinpak_meta").apply { mkdirs() }, sanitizeProjectName(project.name) + ".json")

    /** آخر بيانات وصفية استُخدمت لهذا المشروع؛ المؤلف والرخصة يُستعاران من آخر تصدير لأي مشروع إن لم يُحفظ شيء. */
    fun loadPackMeta(context: Context, project: Project): RinPak.PackMeta {
        val own = readMetaJson(packMetaFile(context, project))
        val shared = readMetaJson(File(File(context.filesDir, "rinpak_meta"), "_defaults.json"))
        val pm = RinProjectMeta.read(project.dir)
        return RinPak.PackMeta(
            version = pm?.version.orEmpty().ifBlank { own?.optString("version").orEmpty() },
            description = pm?.description.orEmpty().ifBlank { own?.optString("description").orEmpty() },
            author = pm?.author.orEmpty().ifBlank { (own?.optString("author") ?: shared?.optString("author")).orEmpty() },
            license = pm?.license.orEmpty().ifBlank { (own?.optString("license") ?: shared?.optString("license")).orEmpty() }
        )
    }

    fun savePackMeta(context: Context, project: Project, meta: RinPak.PackMeta) {
        val o = JSONObject()
            .put("version", meta.version.trim().take(32))
            .put("description", meta.description.trim().take(1000))
            .put("author", meta.author.trim().take(128))
            .put("license", meta.license.trim().take(64))
        // يُحفظ أيضاً في project.og.urin حتى ينتقل مع المشروع (النسخ، التصدير، المشاركة).
        runCatching {
            updateProjectMeta(project) {
                it.copy(version = o.optString("version"), description = o.optString("description"),
                    author = o.optString("author"), license = o.optString("license"))
            }
        }
        runCatching {
            packMetaFile(context, project).writeText(o.toString(), Charsets.UTF_8)
            File(File(context.filesDir, "rinpak_meta"), "_defaults.json")
                .writeText(JSONObject().put("author", o.optString("author")).put("license", o.optString("license")).toString(), Charsets.UTF_8)
        }
    }

    private fun readMetaJson(f: File): JSONObject? =
        if (f.isFile) runCatching { JSONObject(f.readText(Charsets.UTF_8)) }.getOrNull() else null

    /** اسم قديم للتوافق: أصبح exportProject هو API الرسمي، لكن الاسم السابق يستمر بالعمل. */
    fun exportProjectAsZip(context: Context, project: Project): File = exportProject(context, project)

    private fun queryDisplayName(resolver: ContentResolver, uri: Uri): String? {
        return try {
            resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst()) {
                    val idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                    if (idx >= 0) cursor.getString(idx) else null
                } else null
            }
        } catch (t: Throwable) {
            null
        }
    }
}
