package com.dlof.rinlang

import android.graphics.Color
import android.os.Handler
import android.os.Looper
import org.json.JSONArray
import org.json.JSONObject

/**
 * 3d Live — النموذج والمشغّل المشترك بين شاشة 3d الخاصة ([D3LiveActivity]) ولوحتها داخل indsin ([D3IndsinDock]).
 *
 * البروتوكول (lib/3d.og.rin، القسم 8): نشغّل برنامج المستخدم ثم نُلحق `d3_liveEmit();` فتطبع المكتبة سطراً
 * لكل مشهد فيه مجسّمات:  `@@D3@@{json}` — شبكات محلية + تحويلات + spin + الكاميرا المحسوبة + الضوء.
 * الرسم نفسه أصلي ([D3LiveView]) بنفس رياضيات Rin/C++/C# (التحويل R = Rz·Ry·Rx، رسّام بالعمق، تظليل لامبرت).
 * في التشغيل العادي (زر Run) لا يُلحق شيء فلا يظهر أي JSON في المخرجات.
 */
object D3Live {
    const val MARK = "@@D3@@"

    class Obj(
        val name: String, val kind: String,
        val v: FloatArray, val f: List<IntArray>, val two: Boolean, val color: Int,
        val p: FloatArray, val r: FloatArray, val s: FloatArray, val spin: FloatArray,
        val parent: Int, val visible: Boolean, val wire: Boolean, val opacity: Float
    ) { val drawable get() = f.isNotEmpty() }

    class Camera(val yaw: Float, val pitch: Float, val fov: Float, val distance: Float, val target: FloatArray)
    class Light(val direction: FloatArray, val ambient: Float, val intensity: Float)

    class Scene(
        val name: String, val title: String, val background: Int,
        val objects: List<Obj>, val camera: Camera, val light: Light
    ) {
        val faceCount: Int get() = objects.sumOf { it.f.size }
        val animated: Boolean get() = objects.any { o -> o.spin.any { it != 0f } }
    }

    class Result(val scenes: List<Scene>, val console: String, val error: String?)

    private val importRe = Regex("""@import\s+"(?:3d|lib/3d\.og\.rin)"""")

    /** ملف .r3d: كتلة @make.<شكل معروف> في بداية سطر بلا استيراد (لا تلتبس بحاويات @make.Name). */
    private val r3dBlock = Regex("""(?m)^\s*@make\.(cube|box|sphere|ball|cylinder|cone|pyramid|plane|floor|torus|ring|group|scene|camera|light|مكعب|صندوق|كرة|أسطوانة|اسطوانة|مخروط|هرم|مستوى|أرضية|حلقة|مجموعة|مشهد|كاميرا|ضوء)(\s+"|\s*$)""")

    /** هل يستعمل المصدر مكتبة 3d؟ (استيرادها، مكوّنات indsin الخاصة بها، أو نص .r3d) */
    fun usesD3(src: String): Boolean =
        importRe.containsMatchIn(src) || src.contains("<View3D") || src.contains("<Player3D") || r3dBlock.containsMatchIn(src)

    private val rinBlock = Regex("<Rin>([\\s\\S]*?)</Rin>")
    private val warpCell = Regex("<warp\\s+([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*\\{([^}]*)\\}\\s*/>")

    /**
     * سكربت Rin قابل للتشغيل وحده: لملف indsin نجمع كتل <Rin> ونحوّل خلايا <warp x={v} /> إلى let،
     * ونضمن استيراد 3d (المكوّن <View3D> يستوردها تلقائياً في indsin فقط)، ثم نُلحق d3_liveEmit().
     * كتل @make.<شكل> تبقى كما هي: يحوّلها المعالج المسبق في المحرّك (rin_3d_preproc.h).
     */
    fun buildScript(src: String): String {
        val isIndsin = src.contains("<Rin>") && (src.contains("@view") || src.contains("<Column") || src.contains("<Row") ||
            src.contains("<View3D") || src.contains("<Player3D") || src.contains("<Card") || src.contains("<Screen"))
        val body = if (!isIndsin) src else buildString {
            for (m in warpCell.findAll(src)) append("let ").append(m.groupValues[1]).append(" = ").append(m.groupValues[2]).append(";\n")
            for (m in rinBlock.findAll(src)) append(m.groupValues[1]).append('\n')
        }
        val head = if (importRe.containsMatchIn(body)) "" else "@import \"3d\";\n"
        return "$head$body\nd3_liveEmit();\n"
    }

    fun parseOutput(out: String): Result {
        val scenes = ArrayList<Scene>()
        val console = StringBuilder()
        var parseErr: String? = null
        for (line in out.lineSequence()) {
            val k = line.indexOf(MARK)
            if (k >= 0) {
                try { scenes.add(parseScene(JSONObject(line.substring(k + MARK.length)))) }
                catch (t: Throwable) { parseErr = "3d: " + (t.message ?: t.javaClass.simpleName) }
                if (k > 0) console.append(line, 0, k).append('\n')
            } else if (!line.startsWith("📥") && !line.startsWith("📦")) {
                console.append(line).append('\n')
            }
        }
        val text = console.toString().trimEnd()
        val err = when {
            scenes.isNotEmpty() -> parseErr
            parseErr != null -> parseErr
            text.isNotEmpty() -> text
            else -> "لا توجد مجسّمات — أضف مثلاً:  @make.cube \"Box\"  size: 2  .end;"
        }
        return Result(scenes, text, err)
    }

    private fun col(s: String?, def: Int): Int = try { if (s.isNullOrEmpty()) def else Color.parseColor(s) } catch (_: Throwable) { def }

    private fun floats(a: JSONArray?, n: Int, def: Float): FloatArray {
        val out = FloatArray(if (n > 0) n else (a?.length() ?: 0)) { def }
        if (a == null) return out
        for (i in 0 until minOf(out.size, a.length())) out[i] = a.optDouble(i, def.toDouble()).toFloat()
        return out
    }

    fun parseScene(o: JSONObject): Scene {
        val oj = o.optJSONArray("objects") ?: JSONArray()
        val objs = ArrayList<Obj>(oj.length())
        for (i in 0 until oj.length()) {
            val b = oj.getJSONObject(i)
            val fj = b.optJSONArray("f") ?: JSONArray()
            val faces = ArrayList<IntArray>(fj.length())
            for (k in 0 until fj.length()) {
                val fa = fj.getJSONArray(k)
                faces.add(IntArray(fa.length()) { fa.getInt(it) })
            }
            objs.add(Obj(
                b.optString("name"), b.optString("kind"),
                floats(b.optJSONArray("v"), 0, 0f), faces, b.optBoolean("two", false), col(b.optString("c"), Color.rgb(124, 92, 255)),
                floats(b.optJSONArray("p"), 3, 0f), floats(b.optJSONArray("r"), 3, 0f),
                floats(b.optJSONArray("s"), 3, 1f), floats(b.optJSONArray("spin"), 3, 0f),
                b.optInt("parent", -1), b.optBoolean("vis", true), b.optBoolean("wire", false),
                b.optDouble("op", 1.0).toFloat().coerceIn(0f, 1f)
            ))
        }
        val c = o.optJSONObject("camera") ?: JSONObject()
        val l = o.optJSONObject("light") ?: JSONObject()
        return Scene(
            o.optString("name", "main"), o.optString("title", o.optString("name", "main")),
            col(o.optString("background"), Color.rgb(15, 18, 34)), objs,
            Camera(c.optDouble("yaw", 35.0).toFloat(), c.optDouble("pitch", 25.0).toFloat(), c.optDouble("fov", 50.0).toFloat(),
                c.optDouble("distance", 8.0).toFloat(), floats(c.optJSONArray("target"), 3, 0f)),
            Light(floats(l.optJSONArray("direction"), 3, 0f).let { if (it.all { v -> v == 0f }) floatArrayOf(-0.5f, 1f, 0.8f) else it },
                l.optDouble("ambient", 0.35).toFloat(), l.optDouble("intensity", 0.75).toFloat())
        )
    }

    private val main = Handler(Looper.getMainLooper())

    /** يشغّل [source] على عامل indsin (نفس الخيط المتسلسل لكل الاستدعاءات الأصلية) ثم يسلّم النتيجة على الخيط الرئيسي. */
    fun run(source: String, onDone: (Result) -> Unit) {
        val script = buildScript(source)
        IndsinPreviewManager.postToWorker {
            val r = try { parseOutput(RinEngine.runSource(script)) }
                    catch (t: Throwable) { Result(emptyList(), "", t.message ?: t.javaClass.simpleName) }
            main.post { onDone(r) }
        }
    }
}
