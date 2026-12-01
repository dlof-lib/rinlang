package com.dlof.rinlang

import android.content.Context
import android.content.Intent
import android.text.format.Formatter
import android.widget.Toast
import androidx.appcompat.app.AlertDialog
import com.dlof.rinlang.packs.PackStore
import org.json.JSONObject
import java.io.File

/**
 * حزمة «طرفية لينكس» المدمجة في RinStudio.
 *
 * الكود الأصلي (جلسة cli/linux) موجود في المحرّك أصلاً، فالتثبيت **محلي بلا تنزيل**: ينسخ ملفات الحزمة من
 * `assets/packs/linux-terminal/` إلى مخزن الحزم ([PackStore]) مع علامة `.installed.json` (فتظهر في «الحزم
 * والتنزيلات» وتُحذف من هناك أيضاً). الميزة كلها (الصفحة المستقلة، زر `>_`، وضع LINUX، أمر `linux`) لا تعمل
 * إلا إذا كانت الحزمة مثبّتة ومفعّلة من الإعدادات.
 *
 * محتوى الحزمة: `rinrc` (ملف بدء)، `motd.txt` (رسالة اليوم)، `examples/` (أمثلة)، `README.md`.
 */
object LinuxTerminalPack {

    const val ID = "linux-terminal"
    private const val VERSION = 1
    private const val ASSET_ROOT = "packs/linux-terminal"
    private const val MARKER = ".installed.json"
    private const val HISTORY_FILE = "history.txt"
    private const val MAX_HISTORY = 500

    // ---- الحالة ----

    fun isInstalled(context: Context): Boolean = PackStore.isInstalled(context, ID)

    fun isEnabled(context: Context): Boolean = AppSettings.getBoolean(context, AppSettings.Key.LT_ENABLED)

    /** مثبّتة ومفعّلة. */
    fun isReady(context: Context): Boolean = isInstalled(context) && isEnabled(context)

    fun dir(context: Context): File = PackStore.dirOf(context, ID)

    /** حجم ملفات الحزمة المضمّنة في الـ APK (لعرضه قبل التثبيت). */
    fun bundledBytes(context: Context): Long = assetSize(context, ASSET_ROOT)

    fun installedBytes(context: Context): Long = PackStore.installedInfo(context, ID)?.bytesOnDisk ?: 0L

    // ---- التثبيت / الحذف ----

    /** ينسخ الحزمة من الـ assets. يعيد true عند النجاح. آمن للاستدعاء على الخيط الرئيسي (ملفات صغيرة). */
    fun install(context: Context): Boolean {
        val target = dir(context)
        val staging = File(target.parentFile, ".staging-$ID-${System.nanoTime()}")
        return try {
            staging.deleteRecursively()
            copyAssets(context, ASSET_ROOT, staging)
            // نحافظ على ملفات المستخدم عند إعادة التثبيت (rinrc المعدّل + التاريخ).
            for (keep in listOf("rinrc", HISTORY_FILE)) {
                val old = File(target, keep)
                if (old.isFile) old.copyTo(File(staging, keep), overwrite = true)
            }
            File(staging, MARKER).writeText(
                JSONObject().put("id", ID).put("version", VERSION).put("sha256", "")
                    .put("installedAt", System.currentTimeMillis()).toString(),
                Charsets.UTF_8
            )
            if (target.exists()) target.deleteRecursively()
            val ok = staging.renameTo(target)
            if (ok) AppSettings.setBoolean(context, AppSettings.Key.LT_ENABLED, true)
            ok
        } catch (t: Throwable) {
            false
        } finally {
            staging.deleteRecursively()
        }
    }

    fun uninstall(context: Context): Boolean {
        RinNativeTerminal.reset()
        RinNativeTerminal.nativeMode = false
        return PackStore.delete(context, ID)
    }

    // ---- ملفات الحزمة ----

    /** أسطر ملف البدء القابلة للتنفيذ (بلا تعليقات `#` ولا أسطر فارغة). */
    fun rcLines(context: Context): List<String> {
        val f = File(dir(context), "rinrc")
        if (!f.isFile) return emptyList()
        return try {
            f.readLines(Charsets.UTF_8).map { it.trimEnd() }.filter { it.isNotBlank() && !it.trimStart().startsWith("#") }
        } catch (_: Throwable) { emptyList() }
    }

    fun motd(context: Context): String {
        val f = File(dir(context), "motd.txt")
        return try { if (f.isFile) f.readText(Charsets.UTF_8).trim() else "" } catch (_: Throwable) { "" }
    }

    fun loadHistory(context: Context): List<String> {
        val f = File(dir(context), HISTORY_FILE)
        return try { if (f.isFile) f.readLines(Charsets.UTF_8).filter { it.isNotBlank() } else emptyList() } catch (_: Throwable) { emptyList() }
    }

    fun saveHistory(context: Context, lines: List<String>) {
        if (!isInstalled(context)) return
        try {
            File(dir(context), HISTORY_FILE).writeText(lines.takeLast(MAX_HISTORY).joinToString("\n"), Charsets.UTF_8)
        } catch (_: Throwable) { }
    }

    // ---- واجهات مساعدة ----

    /**
     * يضمن أن الميزة جاهزة ثم ينفّذ [then]: غير مثبّتة ← حوار تثبيت؛ معطّلة ← حوار تفعيل؛ جاهزة ← فوراً.
     * يحتاج [context] من نوع Activity لعرض الحوار.
     */
    fun ensureReady(context: Context, then: () -> Unit) {
        when {
            isReady(context) -> then()
            !isInstalled(context) -> confirmInstall(context, then)
            else -> AlertDialog.Builder(context)
                .setMessage(R.string.lt_pack_disabled_msg)
                .setPositiveButton(R.string.lt_pack_enable_btn) { _, _ ->
                    AppSettings.setBoolean(context, AppSettings.Key.LT_ENABLED, true)
                    then()
                }
                .setNegativeButton(R.string.packs_action_cancel, null)
                .show()
        }
    }

    fun confirmInstall(context: Context, onInstalled: () -> Unit) {
        val size = Formatter.formatShortFileSize(context, bundledBytes(context).coerceAtLeast(1024L))
        AlertDialog.Builder(context)
            .setTitle(R.string.lt_pack_install_title)
            .setMessage(context.getString(R.string.lt_pack_install_msg, size))
            .setPositiveButton(R.string.lt_pack_install_btn) { _, _ ->
                if (install(context)) {
                    Toast.makeText(context, R.string.lt_pack_installed_toast, Toast.LENGTH_SHORT).show()
                    onInstalled()
                } else {
                    Toast.makeText(context, R.string.lt_pack_install_failed, Toast.LENGTH_LONG).show()
                }
            }
            .setNegativeButton(R.string.packs_action_cancel, null)
            .show()
    }

    fun confirmUninstall(context: Context, onRemoved: () -> Unit) {
        AlertDialog.Builder(context)
            .setTitle(R.string.lt_pack_remove_title)
            .setMessage(R.string.lt_pack_remove_msg)
            .setPositiveButton(R.string.packs_action_delete) { _, _ ->
                uninstall(context)
                Toast.makeText(context, R.string.lt_pack_removed_toast, Toast.LENGTH_SHORT).show()
                onRemoved()
            }
            .setNegativeButton(R.string.packs_action_cancel, null)
            .show()
    }

    /** يفتح صفحة طرفية لينكس بعد التأكد من التثبيت والتفعيل. */
    fun openTerminal(context: Context) = ensureReady(context) { LinuxTerminalActivity.open(context) }

    /** يفتح الإعدادات مباشرة على قسم «طرفية لينكس». */
    fun openSettings(context: Context) {
        context.startActivity(
            Intent(context, SettingsActivity::class.java).putExtra(SettingsActivity.EXTRA_SECTION_TITLE, R.string.settings_lt_section_title)
        )
    }

    // ---- assets ----

    private fun copyAssets(context: Context, assetPath: String, dest: File) {
        val am = context.assets
        val children = am.list(assetPath) ?: emptyArray()
        if (children.isEmpty()) {
            dest.parentFile?.mkdirs()
            am.open(assetPath).use { input -> dest.outputStream().use { input.copyTo(it) } }
        } else {
            dest.mkdirs()
            for (c in children) copyAssets(context, "$assetPath/$c", File(dest, c))
        }
    }

    private fun assetSize(context: Context, assetPath: String): Long {
        val am = context.assets
        val children = am.list(assetPath) ?: emptyArray()
        if (children.isEmpty()) {
            return try { am.open(assetPath).use { it.available().toLong() } } catch (_: Throwable) { 0L }
        }
        return children.sumOf { assetSize(context, "$assetPath/$it") }
    }
}

/** إعدادات طرفية لينكس (قراءة مريحة من [AppSettings]). */
object LinuxTerminalPrefs {

    val THEMES = listOf("ubuntu", "classic", "solarized", "dracula")
    val PROMPTS = listOf("full", "short", "minimal")
    val FONTS = listOf("11", "13", "15", "18")

    private fun b(c: Context, k: String) = AppSettings.getBoolean(c, k)

    fun chips(c: Context) = b(c, AppSettings.Key.LT_CHIPS)
    fun defaultNative(c: Context) = b(c, AppSettings.Key.LT_DEFAULT_NATIVE)
    fun translate(c: Context) = b(c, AppSettings.Key.LT_TRANSLATE)
    fun tabComplete(c: Context) = b(c, AppSettings.Key.LT_TABCOMPLETE)
    fun saveHistory(c: Context) = b(c, AppSettings.Key.LT_HISTORY)
    fun runRc(c: Context) = b(c, AppSettings.Key.LT_RC)
    fun banner(c: Context) = b(c, AppSettings.Key.LT_BANNER)
    fun menuBar(c: Context) = b(c, AppSettings.Key.LT_MENUBAR)
    fun windowButtons(c: Context) = b(c, AppSettings.Key.LT_WINBTNS)
    fun extraKeys(c: Context) = b(c, AppSettings.Key.LT_KEYS)
    fun keepScreenOn(c: Context) = b(c, AppSettings.Key.LT_KEEP_SCREEN)
    fun haptic(c: Context) = b(c, AppSettings.Key.LT_HAPTIC)

    fun theme(c: Context): String = AppSettings.getRawString(c, AppSettings.Key.LT_THEME, "ubuntu").let { if (it in THEMES) it else "ubuntu" }
    fun prompt(c: Context): String = AppSettings.getRawString(c, AppSettings.Key.LT_PROMPT, "full").let { if (it in PROMPTS) it else "full" }
    fun fontSp(c: Context): Float = (AppSettings.getRawString(c, AppSettings.Key.LT_FONT, "13").toFloatOrNull() ?: 13f).coerceIn(8f, 24f)
}
