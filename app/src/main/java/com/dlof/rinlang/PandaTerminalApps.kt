package com.dlof.rinlang

import android.content.Context
import java.io.File

/**
 * تطبيقات الطرفية (Panda rin) داخل طرفية RinStudio: الأوامر
 *   panda list                      — تطبيقات الطرفية المتاحة (مشاريع Panda التي يسمح .PANDALIKE فيها بالهدف terminal)
 *   panda run <name> [وسائط…]       — شغّل تطبيقاً
 *   panda help
 * التشغيل = تحميل ملف تمهيد يعرّف واجهة app_* (assets/panda/panda_app_shim.rin) ثم تشغيل ملف الدخول داخل مجلد المشروع،
 * بنفس ما يفعله `panda term` على لينكس. تطبيقات «لينكس» (targets=deb) لا تُشغَّل أبداً هنا.
 * هذا الكائن لا ينفّذ شيئاً بنفسه: يُرجع خطة ([Plan]) تنفّذها الطرفية سطراً سطراً.
 */
object PandaTerminalApps {

    sealed class Plan {
        /** أسطر تُرسَل للجلسة بالترتيب. */
        class Lines(val lines: List<String>) : Plan()
        /** نص يُعرَض فقط. */
        class Message(val text: String, val error: Boolean = false) : Plan()
    }

    class App(val projectName: String, val pkg: String, val version: String, val dir: File, val entry: String)

    private fun tr(ctx: Context, ar: String, en: String): String =
        if (ctx.resources.configuration.locales[0].language == "ar") ar else en

    fun list(ctx: Context): List<App> = ProjectManager.listProjects(ctx).mapNotNull { appOf(it) }

    private fun appOf(p: Project): App? {
        if (!PandaProject.allows(p.dir, PandaProject.TARGET_TERMINAL)) return null
        return try {
            val m = PandaProject.readManifest(p.dir)
            App(p.name, m.name, m.version, p.dir, m.entry)
        } catch (_: Exception) { null }
    }

    /** يقسّم السطر إلى كلمات مع احترام علامات الاقتباس المزدوجة. */
    fun tokenize(line: String): List<String> {
        val out = ArrayList<String>()
        val cur = StringBuilder()
        var inQ = false
        var any = false
        for (c in line) {
            when {
                c == '"' -> { inQ = !inQ; any = true }
                c.isWhitespace() && !inQ -> { if (any || cur.isNotEmpty()) { out.add(cur.toString()); cur.setLength(0); any = false } }
                else -> cur.append(c)
            }
        }
        if (any || cur.isNotEmpty()) out.add(cur.toString())
        return out
    }

    private fun q(path: String) = if (path.any { it.isWhitespace() }) "\"$path\"" else path

    /** null = ليس أمر panda (تتولاه الطرفية كالمعتاد). [restoreDir] المجلد الذي يُعاد إليه بعد انتهاء التطبيق. */
    fun plan(ctx: Context, line: String, restoreDir: File): Plan? {
        val toks = tokenize(line.trim())
        if (toks.isEmpty() || (toks[0] != "panda" && toks[0] != ":panda")) return null
        val sub = toks.getOrNull(1) ?: "help"
        return when (sub) {
            "help", "-h", "--help" -> Plan.Message(
                tr(ctx,
                    "panda list — تطبيقات الطرفية\npanda run <اسم> [وسائط…] — شغّل تطبيق طرفية\n(تطبيقات «لينكس» للبناء فقط: More ← تصدير تطبيق لينكس)",
                    "panda list — terminal apps\npanda run <name> [args…] — run a terminal app\n(\"Linux app\" projects are build-only: More ← Export Linux app)")
            )
            "list", "ls" -> {
                val apps = list(ctx)
                if (apps.isEmpty()) Plan.Message(tr(ctx, "لا توجد تطبيقات طرفية. أنشئ مشروع «تطبيق طرفية».", "No terminal apps. Create a \"Terminal app\" project."))
                else Plan.Message(apps.joinToString("\n") { "${it.projectName}  v${it.version}" })
            }
            "run" -> run(ctx, toks.drop(2), restoreDir)
            else -> Plan.Message(tr(ctx, "أمر panda غير معروف: $sub (جرّب: panda help)", "unknown panda command: $sub (try: panda help)"), true)
        }
    }

    private fun run(ctx: Context, rest: List<String>, restoreDir: File): Plan {
        val name = rest.firstOrNull()
            ?: return Plan.Message(tr(ctx, "الاستعمال: panda run <اسم> [وسائط…]", "usage: panda run <name> [args…]"), true)
        val args = rest.drop(1)
        val all = ProjectManager.listProjects(ctx)
        val project = all.firstOrNull { it.name == name } ?: all.firstOrNull { p -> appOf(p)?.pkg == name }
            ?: return Plan.Message(tr(ctx, "لا يوجد مشروع باسم '$name' (panda list)", "no project named '$name' (panda list)"), true)
        val app = appOf(project)
        if (app == null) {
            val blocked = File(project.dir, "Panda.toml").isFile
            return Plan.Message(
                if (blocked) tr(ctx, "'$name' تطبيق لينكس (للبناء فقط) — لا يُشغَّل في RinStudio. صدّره من More.",
                    "'$name' is a Linux app (build-only) — it does not run in RinStudio. Export it from More.")
                else tr(ctx, "'$name' ليس مشروع Panda (ينقصه Panda.toml أو .PANDALIKE).", "'$name' is not a Panda project (missing Panda.toml or .PANDALIKE)."),
                true
            )
        }
        val entry = app.entry
        if (entry.startsWith("/") || entry.split("/").contains("..") || !File(app.dir, entry).isFile) {
            return Plan.Message(tr(ctx, "ملف الدخول غير صالح أو غير موجود: $entry", "entry file invalid or missing: $entry"), true)
        }
        val shim = try {
            ctx.assets.open("panda/panda_app_shim.rin").bufferedReader(Charsets.UTF_8).use { it.readText() }
        } catch (e: Exception) {
            return Plan.Message(tr(ctx, "تعذّر قراءة panda_app_shim.rin: ${e.message}", "cannot read panda_app_shim.rin: ${e.message}"), true)
        }
        val prelude = File(app.dir, ".panda/run/prelude.rin")
        try {
            prelude.parentFile?.mkdirs()
            prelude.writeText(PandaProject.termPrelude(shim, app.pkg, app.version, args), Charsets.UTF_8)
        } catch (e: Exception) {
            return Plan.Message(tr(ctx, "تعذّر كتابة ملف التمهيد: ${e.message}", "cannot write the prelude: ${e.message}"), true)
        }
        return Plan.Lines(listOf(
            ":cd ${q(app.dir.absolutePath)}",
            ":load .panda/run/prelude.rin",
            ":run ${q(entry)}",
            ":cd ${q(restoreDir.absolutePath)}"
        ))
    }
}
