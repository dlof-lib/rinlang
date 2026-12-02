package com.dlof.rinlang

import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.BatteryManager
import android.os.Build
import android.os.PowerManager
import android.os.Process
import java.io.File
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

/**
 * BBR (Betaforce Bytecode Rin) داخل RinStudio — ضغط شفّاف لملفات البايتكود (.rbc) وصور VM (.rvm)
 * للحفاظ على مساحة الجهاز، يعمل **تدريجياً وبشكل مريح** خلف الكواليس:
 *
 *  - فقط والتطبيق في الخلفية (onStop)، ويُلغى فور عودة المستخدم (onStart) فلا يزاحم الواجهة أبداً.
 *  - خيط واحد بأولوية الأدنى + نسبة تشغيل [DUTY_PERCENT]% (ينام بعد كل ملف بما يلزم).
 *  - لا يلمس ملفاً عُدِّل قبل أقل من [IDLE_SECONDS] ثانية، ولا يتجاوز [BUDGET_MS] لكل دفعة.
 *  - يتوقف عند: وضع توفير الطاقة، بطارية < [MIN_BATTERY_PCT]% غير موصولة بالشاحن، حرارة عالية،
 *    أو (إن فُعِّل الإعداد) عند عدم الشحن.
 *  - آمن للانقطاع في أي لحظة: الكتابة ذرّية والعملية idempotent، فالدفعة التالية تكمل من حيث توقفت.
 *
 * الملفات تبقى بنفس أسمائها؛ الصيغة تُعرَف بالمحتوى (magic "BBR1")، وقارئات Rin (rin_toolchain / rin_vm)
 * تفكّها تلقائياً. إن احتاجت أداة خارجية البايتكود الخام فاستعمل [expand] قبل التسليم.
 * منطق الضغط نفسه في C++ (app/src/main/cpp/bbr) وكل ناتج يُتحقَّق من عودته للأصل قبل استبدال الملف.
 */
object RinBBR {
    const val DUTY_PERCENT = 30
    const val IDLE_SECONDS = 600L
    const val BUDGET_MS = 60_000L
    const val MIN_BATTERY_PCT = 20
    private const val MIN_INTERVAL_MS = 15 * 60_000L
    private const val PREFS = "rin_bbr_state"
    private const val KEY_LAST_RUN = "last_run_ms"

    @Volatile private var nativeOk = false
    init {
        try { System.loadLibrary("rinengine"); nativeOk = true }
        catch (t: Throwable) { android.util.Log.w("RinBBR", "native BBR unavailable", t) }
    }

    private external fun squeezeNative(path: String, level: Int, all: Boolean, idleSec: Long): Long
    private external fun expandNative(path: String): Boolean
    private external fun isBbrNative(path: String): Boolean
    private external fun candidateSizeNative(path: String, all: Boolean): Long

    data class Progress(val done: Int, val total: Int, val savedBytes: Long, val current: String)
    data class Result(val filesCompressed: Int, val savedBytes: Long, val remaining: Int, val stoppedReason: String?)

    private val running = AtomicBoolean(false)
    private val cancel = AtomicBoolean(false)
    private val executor = Executors.newSingleThreadExecutor { r ->
        Thread({ Process.setThreadPriority(Process.THREAD_PRIORITY_LOWEST); r.run() }, "rin-bbr").apply { isDaemon = true }
    }

    val isAvailable: Boolean get() = nativeOk

    fun isBbr(file: File): Boolean = nativeOk && file.isFile && isBbrNative(file.absolutePath)

    /** يفكّ ملف BBR في مكانه (للتسليم لأداة خارجية). true إن كان الملف BBR وتم فكّه. */
    fun expand(file: File): Boolean = nativeOk && file.isFile && expandNative(file.absolutePath)

    /** يوقف أي دفعة جارية بلطف (تكمل الملف الحالي فقط). يُستدعى عند عودة المستخدم للتطبيق. */
    fun pause() { cancel.set(true) }

    /** يُستدعى عند إيقاف التطبيق (onStop): دفعة واحدة صغيرة إن كان الإعداد مفعَّلاً والجهاز مرتاحاً. */
    fun scheduleGentle(context: Context) {
        if (!nativeOk || !AppSettings.isBbrAuto(context)) return
        val app = context.applicationContext
        val prefs = app.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        val now = System.currentTimeMillis()
        if (now - prefs.getLong(KEY_LAST_RUN, 0L) < MIN_INTERVAL_MS) return
        if (!running.compareAndSet(false, true)) return
        cancel.set(false)
        executor.execute {
            try {
                val root = File(app.filesDir, "projects")
                if (root.isDirectory) {
                    squeezeTree(app, root, onlyBytecode = true, idleSeconds = IDLE_SECONDS, budgetMs = BUDGET_MS, listener = null)
                }
                prefs.edit().putLong(KEY_LAST_RUN, System.currentTimeMillis()).apply()
            } catch (t: Throwable) {
                android.util.Log.w("RinBBR", "gentle pass failed", t)
            } finally {
                running.set(false)
            }
        }
    }

    /**
     * يضغط الملفات المرشّحة تحت [root] تدريجياً (الأكبر أولاً). حاجب — استدعِه من خيط خلفي.
     * [onlyBytecode]=true: RBC1/RVM1 فقط (آمن افتراضياً). يُرجع ملخصاً وسبب التوقف المبكر إن وُجد.
     */
    fun squeezeTree(
        context: Context, root: File, onlyBytecode: Boolean = true, idleSeconds: Long = IDLE_SECONDS,
        budgetMs: Long = BUDGET_MS, dutyPercent: Int = DUTY_PERCENT, listener: ((Progress) -> Unit)?
    ): Result {
        if (!nativeOk) return Result(0, 0, 0, "native unavailable")
        val items = ArrayList<Pair<File, Long>>()
        root.walkTopDown()
            .onEnter { d -> d == root || !d.name.startsWith(".") || d.name == ".rin-cache" }
            .filter { it.isFile }
            .forEach { f ->
                val sz = candidateSizeNative(f.absolutePath, !onlyBytecode)
                if (sz >= 0) items.add(f to sz)
            }
        items.sortByDescending { it.second }

        val start = System.nanoTime()
        var saved = 0L; var done = 0; var idx = 0; var reason: String? = null
        while (idx < items.size) {
            if (cancel.get()) { reason = "paused (user returned)"; break }
            if ((System.nanoTime() - start) / 1_000_000 >= budgetMs) { reason = "time budget reached"; break }
            val blocker = comfortBlocker(context, AppSettings.isBbrOnlyCharging(context))
            if (blocker != null) { reason = blocker; break }
            val (file, _) = items[idx]
            val t0 = System.nanoTime()
            val s = squeezeNative(file.absolutePath, 0, !onlyBytecode, idleSeconds)
            if (s > 0) { saved += s; done++ }
            idx++
            listener?.invoke(Progress(idx, items.size, saved, file.name))
            // نسبة التشغيل: ننام بعد كل ملف بما يحفظ duty% (بحد أقصى 3 ثوانٍ)، على شرائح 50ms قابلة للإلغاء.
            val workMs = (System.nanoTime() - t0) / 1_000_000
            val sleepMs = minOf(workMs * (100 - dutyPercent) / dutyPercent.coerceAtLeast(1), 3000L)
            var slept = 0L
            while (slept < sleepMs && !cancel.get()) { Thread.sleep(50); slept += 50 }
        }
        return Result(done, saved, items.size - idx, reason)
    }

    /** يُرجع سبب وجوب التوقف الآن لراحة الجهاز، أو null إن كان كل شيء مناسباً. */
    private fun comfortBlocker(context: Context, onlyCharging: Boolean): String? {
        val pm = context.getSystemService(Context.POWER_SERVICE) as? PowerManager
        if (pm?.isPowerSaveMode == true) return "power saver on"
        if (Build.VERSION.SDK_INT >= 29 && (pm?.currentThermalStatus ?: 0) >= PowerManager.THERMAL_STATUS_MODERATE) return "device is warm"
        val b = context.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
        if (b != null) {
            val plugged = b.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) != 0
            val level = b.getIntExtra(BatteryManager.EXTRA_LEVEL, -1)
            val scale = b.getIntExtra(BatteryManager.EXTRA_SCALE, 100)
            val pct = if (level >= 0 && scale > 0) level * 100 / scale else 100
            if (onlyCharging && !plugged) return "not charging"
            if (!plugged && pct < MIN_BATTERY_PCT) return "battery low"
        }
        return null
    }
}
