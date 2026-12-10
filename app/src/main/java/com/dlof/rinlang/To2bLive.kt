package com.dlof.rinlang

import android.graphics.Color
import android.os.Handler
import android.os.Looper
import org.json.JSONArray
import org.json.JSONObject

/**
 * to2b Live — النموذج والمشغّل المشترك بين شاشة to2b الخاصة ([To2bLiveActivity]) ولوحتها داخل indsin ([To2bIndsinDock]).
 *
 * البروتوكول (lib/to2b.og.rin، القسم 14): نشغّل برنامج المستخدم ثم نُلحق `tb_liveEmit();` فتطبع المكتبة
 * سطراً لكل عالم معلَّم بـ tb_live (أو مسمّى بـ tb_name):  `@@TO2B@@{json}`. نقرأ هذه الأسطر ونرسم الإطارات أصلياً.
 * في التشغيل العادي (زر Run) لا يُلحق شيء فلا يظهر أي JSON في المخرجات.
 */
object To2bLive {
    const val MARK = "@@TO2B@@"

    class Body(
        val id: String, val kind: String, val r: Float, val w: Float, val h: Float,
        val color: Int, val fixed: Boolean
    ) { val isCircle get() = kind == "circle" }

    class Frame(
        val f: Int, val t: Float,
        val present: BooleanArray, val x: FloatArray, val y: FloatArray,
        val vx: FloatArray, val vy: FloatArray, val hit: IntArray,
        val contacts: FloatArray // [x0, y0, x1, y1, …]
    )

    class Event(val f: Int, val type: String, val a: String, val b: String, val speed: Float)

    class World(
        val name: String, val title: String, val w: Float, val h: Float,
        val dt: Float, val fps: Float, val gx: Float, val gy: Float,
        val bg: Int, val grid: Int, val frameColor: Int, val outline: Int, val flash: Int, val contact: Int,
        val bodies: List<Body>, val frames: List<Frame>, val events: List<Event>
    ) {
        /** عدد تصادمات collide حتى الإطار [frame] (رقم الخطوة في العالم، لا فهرس القائمة). */
        fun hitsUntil(frame: Int): Int = events.count { it.type == "collide" && it.f <= frame }

        fun energyAt(i: Int): Float {
            val fr = frames.getOrNull(i) ?: return 0f
            var e = 0f
            for (k in bodies.indices) if (fr.present[k] && !bodies[k].fixed) {
                val b = bodies[k]
                val m = if (b.isCircle) (Math.PI * b.r * b.r).toFloat() else b.w * b.h // تقريب: كتلة ∝ المساحة
                e += 0.5f * m * (fr.vx[k] * fr.vx[k] + fr.vy[k] * fr.vy[k]) / 1000f
            }
            return e
        }
    }

    class Result(val worlds: List<World>, val console: String, val error: String?)

    /** هل يستعمل المصدر to2b؟ (استيراد المكتبة أو مكوّنات indsin الخاصة بها) */
    fun usesTo2b(src: String): Boolean =
        src.contains("\"to2b\"") || src.contains("to2b.og.rin") || src.contains("<To2bView") || src.contains("<To2bPlayer")

    private val rinBlock = Regex("<Rin>([\\s\\S]*?)</Rin>")
    private val warpCell = Regex("<warp\\s+([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*\\{([^}]*)\\}\\s*/>")

    /**
     * سكربت Rin قابل للتشغيل وحده: لملف indsin نجمع كتل <Rin> ونحوّل خلايا <warp x={v} /> إلى let
     * (حتى لا تفشل الكتل التي تقرأها)، ثم نُلحق tb_liveEmit().
     */
    fun buildScript(src: String): String {
        val isIndsin = src.contains("<Rin>") && (src.contains("@view") || src.contains("<Column") || src.contains("<Row") ||
            src.contains("<To2b") || src.contains("<Card") || src.contains("<Screen"))
        val body = if (!isIndsin) src else buildString {
            for (m in warpCell.findAll(src)) append("let ").append(m.groupValues[1]).append(" = ").append(m.groupValues[2]).append(";\n")
            for (m in rinBlock.findAll(src)) append(m.groupValues[1]).append('\n')
        }
        return "$body\ntb_liveEmit();\n"
    }

    fun parseOutput(out: String): Result {
        val worlds = ArrayList<World>()
        val console = StringBuilder()
        var parseErr: String? = null
        for (line in out.lineSequence()) {
            val k = line.indexOf(MARK)
            if (k >= 0) {
                try { worlds.add(parseWorld(JSONObject(line.substring(k + MARK.length)))) }
                catch (t: Throwable) { parseErr = "to2b: " + (t.message ?: t.javaClass.simpleName) }
                if (k > 0) console.append(line, 0, k).append('\n')
            } else if (!line.startsWith("📥")) {
                console.append(line).append('\n')
            }
        }
        val text = console.toString().trimEnd()
        val err = when {
            worlds.isNotEmpty() -> parseErr
            parseErr != null -> parseErr
            text.isNotEmpty() -> text
            else -> "لا يوجد عالم to2b مسجَّل — استعمل tb_live(w, {name: \"…\"}) أو tb_name(w, \"…\")"
        }
        return Result(worlds, text, err)
    }

    private fun col(s: String?, def: Int): Int = try { if (s.isNullOrEmpty()) def else Color.parseColor(s) } catch (_: Throwable) { def }

    private fun f(a: JSONArray?, i: Int): Float = if (a == null || a.isNull(i)) 0f else a.optDouble(i, 0.0).toFloat()

    fun parseWorld(o: JSONObject): World {
        val th = o.optJSONObject("theme") ?: JSONObject()
        val bj = o.optJSONArray("bodies") ?: JSONArray()
        val bodies = ArrayList<Body>(bj.length())
        for (i in 0 until bj.length()) {
            val b = bj.getJSONObject(i)
            bodies.add(Body(
                b.optString("id"), b.optString("kind", "box"),
                b.optDouble("r", 0.0).toFloat(), b.optDouble("w", 0.0).toFloat(), b.optDouble("h", 0.0).toFloat(),
                col(b.optString("color"), Color.LTGRAY), b.optBoolean("fixed", false)
            ))
        }
        val n = bodies.size
        val fj = o.optJSONArray("frames") ?: JSONArray()
        val frames = ArrayList<Frame>(fj.length())
        for (i in 0 until fj.length()) {
            val fr = fj.getJSONObject(i)
            val cells = fr.optJSONArray("b") ?: JSONArray()
            val present = BooleanArray(n); val x = FloatArray(n); val y = FloatArray(n)
            val vx = FloatArray(n); val vy = FloatArray(n); val hit = IntArray(n)
            for (k in 0 until minOf(n, cells.length())) {
                val c = cells.optJSONArray(k) ?: continue
                present[k] = true
                x[k] = f(c, 0); y[k] = f(c, 1); vx[k] = f(c, 2); vy[k] = f(c, 3); hit[k] = c.optInt(4, 0)
            }
            val cj = fr.optJSONArray("c") ?: JSONArray()
            val cs = FloatArray(cj.length() * 2)
            for (k in 0 until cj.length()) { val p = cj.optJSONArray(k); cs[k * 2] = f(p, 0); cs[k * 2 + 1] = f(p, 1) }
            frames.add(Frame(fr.optInt("f", i), fr.optDouble("t", 0.0).toFloat(), present, x, y, vx, vy, hit, cs))
        }
        val ej = o.optJSONArray("events") ?: JSONArray()
        val events = ArrayList<Event>(ej.length())
        for (i in 0 until ej.length()) {
            val e = ej.getJSONObject(i)
            events.add(Event(e.optInt("f"), e.optString("type"), e.optString("a"),
                e.optString("b", e.optString("side")), e.optDouble("speed", 0.0).toFloat()))
        }
        val g = o.optJSONArray("gravity")
        return World(
            o.optString("name", "world"), o.optString("title", o.optString("name", "world")),
            o.optDouble("w", 160.0).toFloat(), o.optDouble("h", 100.0).toFloat(),
            o.optDouble("dt", 1.0 / 60).toFloat(), o.optDouble("fps", 60.0).toFloat(), f(g, 0), f(g, 1),
            col(th.optString("bg"), Color.rgb(16, 20, 32)), col(th.optString("grid"), Color.rgb(30, 36, 54)),
            col(th.optString("frame"), Color.rgb(76, 88, 120)), col(th.optString("outline"), Color.rgb(8, 10, 18)),
            col(th.optString("flash"), Color.WHITE), col(th.optString("contact"), Color.rgb(205, 220, 57)),
            bodies, frames, events
        )
    }

    private val main = Handler(Looper.getMainLooper())

    /**
     * يشغّل [source] على عامل indsin (نفس الخيط المتسلسل لكل الاستدعاءات الأصلية) ثم يسلّم النتيجة على الخيط الرئيسي.
     */
    fun run(source: String, onDone: (Result) -> Unit) {
        val script = buildScript(source)
        IndsinPreviewManager.postToWorker {
            val r = try { parseOutput(RinEngine.runSource(script)) }
                    catch (t: Throwable) { Result(emptyList(), "", t.message ?: t.javaClass.simpleName) }
            main.post { onDone(r) }
        }
    }
}
