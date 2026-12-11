package com.dlof.rinlang

import java.io.File

/**
 * مكتبة Rin تابعة لمستخدم: ملف `.og.rin` حقيقي داخل مجلد `lib/` الخاص بمشروع ما
 * (انظر [ProjectManager] لعمليات القراءة/الكتابة/الرفع/الحذف عليها).
 *
 * تخزَّن هذه المكتبات فعلياً على القرص داخل `<project>/lib/<name>.og.rin`، أي أسفل
 * basePath الذي يُمرَّر للمحرّك C++ (انظر [RinEngine]) — لذا فإن عبارة
 * `@import "lib/<name>.og.rin";` بداخل كود المشروع تجدها وتستوردها مباشرة دون أي
 * إعداد إضافي (نفس آلية container.import، انظر rin_interpreter.cpp).
 */
data class RinLibrary(
    val name: String,
    val file: File,
    val sizeBytes: Long,
    val lastModified: Long
)

/** وصف ثابت لمكتبة مدمجة (embedded) داخل محرّك C++ نفسه (rin_stdlib_libs.h)، لعرضها في قسم "المكتبات". */
data class BuiltinLibraryInfo(
    /** الاسم الكامل كما يُستورد به، مثل "lib/math.og.rin". */
    val importPath: String,
    /** اسم مختصر للعرض، مثل "math". */
    val displayName: String,
    /** وصف قصير بالعربية لما تحتويه المكتبة. */
    val description: String,
    /** أبرز الدوال المتاحة، للعرض السريع دون الحاجة لفتح الشيفرة المصدرية. */
    val sampleFunctions: String,
    /** أيقونة العرض في شاشة "المكتبات" — افتراضياً شارة "rin+" العامة؛ لبعض المكتبات
     *  أيقونة مخصّصة تعبّر عن فكرتها (مثل movingmask أدناه). */
    val iconRes: Int = R.drawable.ic_rin_stack
) {
    /** فئة الفلترة في شاشة "المكتبات" (مشتقّة من الاسم، فلا تتغيّر بنية السجل). */
    val category: LibCategory get() = BuiltinLibraries.categoryOf(displayName)
}

/** فئات فلترة المكتبات المدمجة (شرائح أعلى شاشة "المكتبات"). */
enum class LibCategory(val labelRes: Int) {
    UI(R.string.libs_filter_ui),
    DATA(R.string.libs_filter_data),
    LANGUAGE(R.string.libs_filter_language),
    GAMES(R.string.libs_filter_games),
    SYSTEM(R.string.libs_filter_system)
}

/**
 * سجل مرجعي (يطابق `embeddedRinLibraries()` في rin_stdlib_libs.h) بالمكتبات القياسية
 * المدمجة داخل المفسّر نفسه، وتعمل @import عليها فوراً على أي جهاز دون رفعها.
 * هذا السجل نصي فقط (للعرض والإدراج السريع في المحرر)، ولا يكرر شيفرة المكتبات نفسها.
 */
object BuiltinLibraries {
    /** اسم المكتبة المميّزة (بطاقتها الكبيرة أعلى الشاشة + متصفّح الأيقونات). */
    const val FEATURED = "indsinicons"

    fun categoryOf(displayName: String): LibCategory = when (displayName) {
        "indsinicons", "indsinlive", "inputkit", "rinxg", "previewkit", "twinkling-stars" -> LibCategory.UI
        "oglang", "ringo", "langkit", "astwalk", "envkit", "lexkit", "parsekit", "runkit", "bob" -> LibCategory.LANGUAGE
        "movingmask", "physics", "to2b", "to2b_joints", "to2b_zones", "to2b_ai", "to2b_level", "3d" -> LibCategory.GAMES
        "syskit", "cakea", "ghpublish", "passkit", "passkitlang", "passkitcrypt", "passkitdb" -> LibCategory.SYSTEM
        else -> LibCategory.DATA
    }

    val all: List<BuiltinLibraryInfo> = listOf(
        BuiltinLibraryInfo(
            "lib/twinkling-stars.og.rin", "twinkling-stars",
            "استوديو بناء التطبيقات: نظام تصميم، شاشات ومكوّنات، تنقّل، نماذج وتحقّق، أدوات JSON وHTML، وعقود ربط Android/C++",
            "ts_app • ts_screen • ts_button • ts_card • ts_form • ts_validate_fields • ts_navigate • ts_html_document • ts_native_request",
            iconRes = R.drawable.ic_lib_twinkling_stars
        ),
        BuiltinLibraryInfo(
            "lib/compose.og.rin", "compose",
            "مكتبة أساسية — تركيب ودمج وتفاعل كل مفاهيم Rin (دوال، map، array، Set، كائنات، حاويات) بجسر واحد",
            "compose • chain • through • combine • mergeWith • mapOver • filterOver • connect • sync"
        ),
        BuiltinLibraryInfo(
            "lib/compose_seq.og.rin", "compose_seq",
            "مساعدة compose — ترتيب مستقر وتجميع وتقطيع وضمّ وبحث فوق أي مفهوم (array وSet وmap وكائن ونص)",
            "sortBy • groupOver • tally • chunkOver • windowOver • zipWith • flattenDeep • findOver"
        ),
        BuiltinLibraryInfo(
            "lib/compose_path.og.rin", "compose_path",
            "مساعدة compose — مسارات \"a.b.0\" للقراءة والكتابة غير المُعدِّلة والتسطيح والنسخ العميق",
            "getIn • setIn • updateIn • deleteIn • flattenKeys • cloneDeep • mapLeaves"
        ),
        BuiltinLibraryInfo(
            "lib/compose_flow.og.rin", "compose_flow",
            "مساعدة compose — curry وmemoize وretry وcond وmatchKind ونتائج Result وتتبّع المراحل",
            "curryN • memoize1 • retry • cond • matchKind • safeChain • traceChain"
        ),
        BuiltinLibraryInfo(
            "lib/compose_schema.og.rin", "compose_schema",
            "مساعدة compose — مخططات تحقّق وتطبيع مختصرة (أنواع، حقول، عناصر، enum، default، coerce)",
            "schemaCheck • schemaConform • schemaAssert • schemaOf • isValid"
        ),
        BuiltinLibraryInfo(
            "lib/compose_diff.og.rin", "compose_diff",
            "مساعدة compose — مقارنة البنى وتطبيق الفروق وعكسها ودمج ثلاثي",
            "diffDeep • patchDeep • invertChanges • describeChanges • merge3"
        ),
        BuiltinLibraryInfo(
            "lib/compose_store.og.rin", "compose_store",
            "مساعدة compose — مخزن حالة تفاعلي: اشتراكات وقيم مشتقّة وbatch وتراجع وربط بالحاويات",
            "storeNew • storeSet • storeSubscribe • storeComputed • storeBatch • storeUndo"
        ),
        BuiltinLibraryInfo(
            "lib/indsinicons.og.rin", "indsinicons",
            "مكتبة أيقونات متجهية (SVG) لواجهات indsin: 187 أيقونة مرسومة على شبكة 24×24 مع بحث وأسماء بديلة وتوليد SVG جاهز",
            "ic_svg • ic_search • ic_has • ic_snippet • ic_html • ic_dataUri • ic_sprite • ic_register • ic_audit",
            iconRes = R.drawable.ic_lib_indsinicons
        ),
        BuiltinLibraryInfo(
            "lib/indsinlive.og.rin", "indsinlive",
            "Rin يُحرّك واجهات indsin ويستجيب للمستخدم: أحداث، نماذج بتحقق ودورة إرسال، محتوى يتحدّث بلا إعادة تحميل (فرق add/remove/move/update)، وحركة تكتب في خلايا warp",
            "ilApp • ilOn • ilEmit • ilForm • ilFormSubmit • ilRegion • ilUpdate • ilLoad • ilOptimistic • ilAnim • ilPreset • ilTick"
        ),
        BuiltinLibraryInfo(
            "lib/math.og.rin", "math",
            "امتدادات رياضية فوق stdlib الأساسية",
            "factorial • gcd • lcm • isPrime • clamp • lerp • sign"
        ),
        BuiltinLibraryInfo(
            "lib/strings.og.rin", "strings",
            "دوال نصوص إضافية",
            "capitalize • reverseStr • startsWith • padLeft • titleCase"
        ),
        BuiltinLibraryInfo(
            "lib/data.og.rin", "data",
            "أدوات مصفوفات وقواميس (arrays/maps)",
            "range • unique • chunk • zip • first • last • mapGet • mapMerge"
        ),
        BuiltinLibraryInfo(
            "lib/validate.og.rin", "validate",
            "دوال تحقّق (validation) آمنة لا ترمي أخطاء أبداً",
            "isEmpty • isNumeric • isEmail • isInRange • isStrongPassword"
        ),
        BuiltinLibraryInfo(
            "lib/inputkit.og.rin", "inputkit",
            "أصناف OOP للتحقق من الإدخال تُمرَّر كـ validator أو في مخطّط النموذج",
            "Required • Length • Range • Integer • OneOf • Matches • Email • Every"
        ),
        BuiltinLibraryInfo(
            "lib/functional.og.rin", "functional",
            "دوال ترتيبية عليا (map/filter/reduce) على المصفوفات",
            "mapArr • filterArr • reduceArr • forEachArr • findArr • composeApply"
        ),
        BuiltinLibraryInfo(
            "lib/oglang.og.rin", "oglang",
            "صناعة حزم .og.rin ومحرّك لغات مصغّرة (mini-languages) فوق Rin",
            "pkgInfo • describePkg • rule • langNew • runLine • runProgram"
        ),
        BuiltinLibraryInfo(
            "lib/ringo.og.rin", "ringo",
            "لغة ترميز خفيفة بوسوم [tag] (Ringo)، تُصيَّر إلى HTML أو نص عادي",
            "ringoToHtml • ringoToPlain • ringoTokenize • ringoInfo"
        ),
        BuiltinLibraryInfo(
            "lib/langkit.og.rin", "langkit",
            "لبنات جاهزة (tok/tokenNew وتصنيف محارف) لبناء Lexer/Parser/Interpreter للغتك الخاصة",
            "languageInfo • describeLanguage • classifyWord"
        ),
        BuiltinLibraryInfo(
            "lib/astwalk.og.rin", "astwalk",
            "طواف وزيارة شجرة AST (visitor pattern) لمفسّر/مولّد كود لغتك",
            "dispatchTable • visit • visitAll • countNodesDeep • formatAstDeep • formatAstDeepInto"
        ),
        BuiltinLibraryInfo(
            "lib/envkit.og.rin", "envkit",
            "بيئة تنفيذ (Environment / نطاقات متداخلة) لمفسّر لغتك",
            "envNew • envChild • envDefine • envHasOwn • envHas • envGet • envSet • envDepth"
        ),
        BuiltinLibraryInfo(
            "lib/gridkit.og.rin", "gridkit",
            "حلقات متداخلة على شبكات ثنائية الأبعاد (2D grids / matrices)",
            "makeGrid • gridRows • gridCols • gridInBounds • getCell • setCell • forEachCell • mapGrid"
        ),
        BuiltinLibraryInfo(
            "lib/iterkit.og.rin", "iterkit",
            "مكرِّرات (iterators) بنمط hasNext/next فوق المصفوفات",
            "iterNew • iterHasNext • iterPeek • iterNext • iterRemaining • iterReset • iterSkip • iterToArray"
        ),
        BuiltinLibraryInfo(
            "lib/lexkit.og.rin", "lexkit",
            "لبنات محرّك Lexer عام قابل لإعادة الاستخدام لصناعة لغتك",
            "newKeywordTable • classifyWord • newOperatorTable • matchLongestOp • sAtEnd • sPeek • sPeekNext"
        ),
        BuiltinLibraryInfo(
            "lib/loopkit.og.rin", "loopkit",
            "تحكّم عام بالحلقات (loop control primitives) فوق while/for",
            "repeatTimes • countdown • stepLoop • stepLoopCollect • loopUntil • retryUntil • whileCollect"
        ),
        BuiltinLibraryInfo(
            "lib/loopstats.og.rin", "loopstats",
            "تجميع إحصاءات وتقدّم بشكل تدريجي أثناء تنفيذ حلقة",
            "runningStatsNew • runningStatsAdd • runningStatsFromArray • tallyNew • tallyAdd • tallyGet"
        ),
        BuiltinLibraryInfo(
            "lib/parsekit.og.rin", "parsekit",
            "لبنات محلِّل (Parser) بأسلوب أسبقية العمليات (precedence climbing)",
            "precTable • precOf • litNode • identNode • unaryNode • binNode • groupNode • callNode"
        ),
        BuiltinLibraryInfo(
            "lib/runkit.og.rin", "runkit",
            "تشغيل ملفات/أسطر لغتك المخصّصة وبناء تقرير REPL موحّد",
            "runLines • runLinesUntilError • runFile • countSucceeded • countFailed • formatRunReport"
        ),
        BuiltinLibraryInfo(
            "lib/seqkit.og.rin", "seqkit",
            "توليد متتاليات جاهزة كمدخلات لحلقات for/while",
            "rangeStep • linspace • geometricSeq • repeatValue • cycleArr • cycleToLength"
        ),
        BuiltinLibraryInfo(
            "lib/bob.og.rin", "bob",
            "لغة ترميز خفيفة (Markdown-lite) بأسطر بادئة #/>/- ، تُصيَّر إلى HTML أو نص عادي",
            "bobTokenize • bobToHtml • bobToPlain • bobEscapeHtml • bobInfo"
        ),
        BuiltinLibraryInfo(
            "lib/ghpublish.og.rin", "ghpublish",
            "نشر/تحميل مشاريع GitHub حقيقية: دخول بتوكن (ghp_...)، رفع أرشيف zip وفكّ ضغطه ونشره، وتحميل مستودع كاملاً",
            "ghpLogin • ghpPublishProject • ghpUploadZip • ghpDownloadRepo • ghpCreateRepo • ghpRepoInfo"
        ),
        BuiltinLibraryInfo(
            "lib/rinxg.og.rin", "rinxg",
            "لغة تصريحية كاملة (Lexer+Parser+مُصيِّر) لتصميم واجهات الويب فوق Rin، تُترجَم إلى HTML+CSS حقيقي",
            "rxToHtml • rxParseToAst • rxInfo"
        ),
        BuiltinLibraryInfo(
            "lib/movingmask.og.rin", "movingmask",
            "أقنعة متحركة فوق الحاويات والحلقات: فيزياء وحركة (seek/patrol/orbit/سرب/تشكيلات)، آلة حالات، تسلسل JSON، فهرسة مكانية، مؤقتات، FPS وخطوة زمنية ثابتة، أحجام شاشة متجاوبة، أنواع شريط تحميل، لمس وسلاسة حركة، عملات ونقاط، عصا تحكّم وأزرار افتراضية، وقناع منزلق فوق مصفوفات وشبكات، مع تكامل اختياري مع Indsin",
            "mm_new • mm_spawn • mm_tick • mm_flockStep • mm_fsmFire • mm_serialize • mm_setViewport • mm_progressTick • mm_smoothFollow • mm_collectCoinsNear • mm_joystickUpdate • mm_buttonPress",
            iconRes = R.drawable.ic_lib_movingmask
        ),
        BuiltinLibraryInfo(
            "lib/3d.og.rin", "3d",
            "مجسّمات ثلاثية الأبعاد بكتل تصريحية @make.cube \"Box\" … .end; أو بدوال Rin (d3_cube/d3_sphere/…): مكعب وكرة وأسطوانة ومخروط وهرم ومستوى وحلقة ومجموعات متداخلة، أسماء عربية للأشكال والخصائص، كاميرا مدارية وضوء وتظليل، دوران متحرك spin، SVG بنفس النتيجة بايتاً ببايت في Rin وC++ (rin3d.hpp) وC# (Rin3D.cs)، ملفات .r3d، JSON، شاشة «3d Live» بالرسم الأصلي، ومكوّنا indsin <View3D>/<Player3D>",
            "d3_cube • d3_sphere • d3_cylinder • d3_cone • d3_pyramid • d3_plane • d3_torus • d3_group • d3_make • d3_move • d3_rotate • d3_spin • d3_hsl • d3_svg • d3_exportSvg • d3_html • d3_parse • d3_toJson • d3_view"
        ),
        BuiltinLibraryInfo(
            "lib/to2b.og.rin", "to2b",
            "أداة تصادم الأجسام والتباعد مع جويستيك (عصا تحكّم باللمس/الكيبورد تقود الأجسام + صفحة لعب تفاعلية tb_exportPlay): دوائر ومستطيلات ومضلعات، تعمل أيضاً على أي كائنات عادية بلا عالم (tb_pointIn/tb_pushOut/tb_raycast) وتحرّك أي رسم حر (tb_animate)، كشف تداخل ومسافة دقيقة، ارتداد واحتكاك، إبقاء مسافة دنيا وتنافر وانفجار طارد، أحداث تصادم/تباعد، وتسجيل الحركة إطاراً بإطار مع تصدير لقطات PNG وشريط لقطات وGIF متحرك، ومشاهد وصفية (tb_scene) وحفظ/استعادة JSON، وSVG متحرك ومشغّل HTML تفاعلي، وشاشة «to2b Live» خاصة في RinStudio، ومكوّن <To2bView> في indsin، ورسم بثيمات piano (pn_to2b_*)",
            "tb_world • tb_scene • tb_circle • tb_box • tb_collide • tb_gap • tb_keepApart • tb_repel • tb_burst • tb_run • tb_simulate • tb_describe • tb_toJson • tb_svg • tb_html • tb_view • tb_indsin • tb_exportGif",
            iconRes = R.drawable.ic_lib_to2b
        ),
        BuiltinLibraryInfo(
            "lib/to2b_joints.og.rin", "to2b_joints",
            "امتداد to2b للمفاصل: نوابض (قانون هوك + تخميد مستقل عن الكتلة)، حبال بطول أقصى، قضبان صلبة، تثبيت جسم بنقطة (بندول)، سلاسل جاهزة، كسر المفصل عند تمدّد محدّد مع حدث joint_break، وطبقة SVG للمفاصل (النوابض متعرّجة). يُربط بـ tb_run بسطر واحد: tj_attach",
            "tj_spring • tj_rope • tj_rod • tj_pin • tj_chain • tj_attach • tj_step • tj_apply • tj_remove • tj_info • tj_svg",
            iconRes = R.drawable.ic_lib_to2b
        ),
        BuiltinLibraryInfo(
            "lib/to2b_zones.og.rin", "to2b_zones",
            "امتداد to2b للمناطق الحسّاسة ومجالات القوى: مناطق دائرية/مستطيلة بأحداث دخول/خروج/مكوث، رياح، سحب، طفو، جاذبية نقطية ودوّامة، مقياس جاذبية، منصّات إطلاق، نقل آني بفترة تبريد، إزالة الأجسام، فلتر only وردود onEnter/onExit، وطبقة SVG",
            "tz_rect • tz_circle • tz_attach • tz_step • tz_apply • tz_bodiesIn • tz_zonesOf • tz_isInside • tz_dwellFrames • tz_stats • tz_move • tz_enable • tz_svg",
            iconRes = R.drawable.ic_lib_to2b
        ),
        BuiltinLibraryInfo(
            "lib/to2b_ai.og.rin", "to2b_ai",
            "امتداد to2b للذكاء والتوجيه (Steering): seek/flee/arrive/follow بالتنبؤ/evade/wander حتمي/patrol بنقاط/سرب Boids/تجنّب عوائق بالأشعة/سلوك مخصّص، رؤية بمدى وزاوية وحجب (ta_canSee)، وأحداث ai_arrive وai_waypoint",
            "ta_agent • ta_seek • ta_flee • ta_arrive • ta_follow • ta_evade • ta_wander • ta_patrol • ta_flock • ta_avoid • ta_custom • ta_attach • ta_canSee • ta_visible",
            iconRes = R.drawable.ic_lib_to2b
        ),
        BuiltinLibraryInfo(
            "lib/to2b_level.og.rin", "to2b_level",
            "امتداد to2b لمحمّل المراحل: ارسم المرحلة كنص (# جدار، = منصّة، o كرة، x صندوق، P لاعب، $ عملة، ^ خطر، G هدف) فتُبنى كعالم كامل بجدران مدموجة، مع جمع العملات والأرواح وإعادة الظهور والفوز (requireAll)، وربط عصا تحكّم تلقائي، وأحداث coin/hurt/dead/win، وطبقة SVG",
            "tl_load • tl_attach • tl_tick • tl_step • tl_stats • tl_reset • tl_respawn • tl_cell • tl_worldPos • tl_gridPos • tl_toText • tl_svg",
            iconRes = R.drawable.ic_lib_to2b
        ),
        BuiltinLibraryInfo(
            "lib/extdb.og.rin", "extdb",
            "قواعد بيانات خارجية لحاويات Rin وindsin عبر «مزوّد اتصال» مسمّى (rtdb أو pgrest): CRUD ودفعات واستعلامات بعوامل (gt/in/like...)، جلسات مستخدمين مع تجديد تلقائي، كاش وإعادة محاولة وطابور دون اتصال، مخطط محلي، مراقبة تغييرات، مزامنة حاويات doc، تصدير/استيراد JSON",
            "xdb_connect • xdb_open • xdb_get • xdb_put • xdb_list • xdb_putMany • xdb_sync • xdb_pull • xdb_push • xdb_signIn • xdb_schema • xdb_watch • xdb_tx • xdb_flushQueue • xdb_session",
            iconRes = R.drawable.ic_lib_extdb
        ),
        BuiltinLibraryInfo(
            "lib/syskit.og.rin", "syskit",
            "عدّة نظام: معلومات المحرّك، مسارات ملفات، ملفات آمنة، إعدادات دائمة (JSON)، سجلّ، وفحوصات",
            "sysInfo • pathJoin • pathNormalize • fileRead • fileReadLines • sysConfigLoad • sysConfigSave • sysLogInfo • sysAssert • sysCheckAll"
        ),
        BuiltinLibraryInfo(
            "lib/cakea.og.rin", "cakea",
            "Cakea_Cake255: أداة بناء حزم ومكتبات Rin/indsin/piano (.cakepkg) وتثبيتها من الإنترنت وGitHub مع sha256 وتوقيع وقفل",
            "ckBuild • ckInstall • ckLoadProject • ckValidate • ckParseCakeafile • ckRun • ckTomlParse • ckMinifyRin"
        ),
        BuiltinLibraryInfo(
            "lib/requirekit.og.rin", "requirekit",
            "عدّة الحقول والاشتراطات الإلزامية: حقول إلزامية في نموذج/كائن، مجموعات شرطية (أحدها فقط/على الأقل)، واشتراطات عامة تُجمَع أخطاؤها معاً",
            "requireField • requireNonEmptyFields • requireAtLeastOne • requireExactlyOne • requireThat • requireInRange • requireOneOf • requireAll"
        ),
        BuiltinLibraryInfo(
            "lib/physics.og.rin", "physics",
            "مكتبة فيزياء متكاملة: متجهات px*، حركة خطية وإسقاطية، قوى نيوتن، طاقة وزخم واصطدامات، حركة دائرية، نوابض واهتزاز توافقي، وسوائل/طفو",
            "pxVecAdd • pxProjectileRange • pxProjectilePositionAt • pxForceScalar • pxKineticEnergy • pxElasticCollision • pxCentripetalForce • pxSpringPeriod • pxBuoyantForce"
        ),
        BuiltinLibraryInfo(
            "lib/passkit.og.rin", "passkit",
            "Password kit: ready-made policies, strength and entropy analysis, secure generation (password/PIN/passphrase), PBKDF2-HMAC-SHA256 hashing (600k iterations) with constant-time verification, lifecycle (history/expiry/lockout), reset tokens and log redaction",
            "pkPolicyStandard • pkCheck • pkAnalyze • pkGenerate • pkGeneratePin • pkPassphrase • pkHash • pkVerify • pkLogin • pkChange • pkResetToken • pkRedact"
        ),
        BuiltinLibraryInfo(
            "lib/passkitlang.og.rin", "passkitlang",
            "The <passkit> tag language as a library: run .passkit files from Rin, register Rin functions callable from .passkit, link .passkit files together (import/run) and link Rin containers",
            "passkitRun • passkitRunSource • passkitGet • passkitRegister • passkitHandlers • passkitUnregister • passkitHandlerNames"
        ),
        BuiltinLibraryInfo(
            "lib/passkitcrypt.og.rin", "passkitcrypt",
            "Encryption and signing for the Passkit family: AES-256-GCM Seal/Open (NIST-verified, native), keys (HKDF/PBKDF2/keyring/envelope), signed tokens, URLs and requests, TOTP, recovery codes and Shamir secret sharing",
            "pcSeal • pcOpen • pcKeyringSeal • pcEnvelopeSeal • pcHkdf • pcPbkdf2 • pcTokenSign • pcTokenVerify • pcTotp • pcShamirSplit • pcMerkleRoot"
        ),
        BuiltinLibraryInfo(
            "lib/passkitdb.og.rin", "passkitdb",
            "Database and container layer for the Passkit family over RCSQL: CRUD, transactions, migrations, encrypted fields and blind index, users, sessions, API keys, hash-chained audit log, rate limit, 2FA and Rin container linking",
            "pdInsert • pdFind • pdInsertEnc • pdFindByBlind • pdUserCreate • pdUserLogin • pdSessionCreate • pdApiKeyCreate • pdAuditLog • pdContSeal"
        ),
        BuiltinLibraryInfo(
            "lib/previewkit.og.rin", "previewkit",
            "معاينة حيّة لملفات PDF وMarkdown وTypeScript/JavaScript/JSON: توليد صفحة HTML (ثيم عربي/إنجليزي، وضع داكن، هيكل الملف)، استخراج نص PDF (Flate/ObjStm/ToUnicode/عربي RTL)، تلوين الكود وتشخيص الأقواس، ومراقبة الملف وإعادة التوليد تلقائياً عند أي تعديل",
            "pvRun • pvPreview • pvRender • pvLive • pvPollOnce • pvPdfText • pvPdfInfo • pvTsOutline • pvDetect"
        )
    )
}
