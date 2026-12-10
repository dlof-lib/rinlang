package com.dlof.rinlang

import android.annotation.SuppressLint
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.webkit.JavascriptInterface
import android.webkit.WebView
import org.json.JSONObject
import java.lang.ref.WeakReference
import java.util.concurrent.Executors

/**
 * شاشة «to2b Live»: معاينة حيّة خاصة بمكتبة to2b (تصادم الأجسام والتباعد).
 *
 * تشغّل كود المحرر مع سطر خاتمة (انظر [To2bTracer.epilogue]) يطبع مشغّل to2b التفاعلي لكل العوالم
 * المُنشأة، وتعرضه في WebView: تشغيل/إيقاف، شريط زمن، سرعة، شبكة، أسهم السرعة، نقاط التماس، أثر الحركة،
 * سجل الأحداث، والمخرجات النصية. التعديلات في المحرر تُعيد التشغيل تلقائياً (بتأخير قصير) وتُحمَّل
 * البيانات الجديدة دون إعادة بناء الصفحة.
 *
 * ملاحظة: الملفات المربوطة بـ indsin لا تصل إلى هنا — تُعرض في معاينة indsin ([To2bTracer.shouldOpenTo2bPreview]).
 */
class To2bPreviewActivity : RinBaseActivity() {

    companion object {
        const val EXTRA_CODE = "to2b_preview_code"
        const val EXTRA_FILE_NAME = "to2b_preview_file_name"
        private const val LIVE_DELAY_MS = 800L

        private var current: WeakReference<To2bPreviewActivity>? = null

        val isOpen: Boolean get() = current?.get()?.isFinishing == false

        fun open(context: Context, source: String, fileName: String?) {
            val i = Intent(context, To2bPreviewActivity::class.java)
            i.putExtra(EXTRA_CODE, source)
            i.putExtra(EXTRA_FILE_NAME, fileName ?: "main.rin")
            i.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP)
            context.startActivity(i)
        }

        /** من المحرر أثناء الكتابة: إعادة تشغيل حيّة إن كانت الشاشة مفتوحة والكود ما زال to2b بلا indsin. */
        fun pushLiveEdit(source: String) {
            val a = current?.get() ?: return
            if (!To2bTracer.shouldOpenTo2bPreview(source)) return
            a.scheduleLive(source)
        }
    }

    private lateinit var web: WebView
    private val ui = Handler(Looper.getMainLooper())
    private val worker = Executors.newSingleThreadExecutor()
    private var source = ""
    private var fileName = "main.rin"
    private var pageLoaded = false
    private var runSeq = 0
    private var liveTask: Runnable? = null

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        current = WeakReference(this)
        web = WebView(this)
        web.settings.javaScriptEnabled = true
        web.settings.domStorageEnabled = false
        web.settings.allowFileAccess = false
        web.addJavascriptInterface(Bridge(), "To2bHost")
        setContentView(web)
        readIntent(intent)
        run(fullPage = true)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        readIntent(intent)
        run(fullPage = !pageLoaded)
    }

    override fun onDestroy() {
        liveTask?.let { ui.removeCallbacks(it) }
        if (current?.get() === this) current = null
        worker.shutdownNow()
        web.destroy()
        super.onDestroy()
    }

    private fun readIntent(i: Intent) {
        source = i.getStringExtra(EXTRA_CODE) ?: source
        fileName = i.getStringExtra(EXTRA_FILE_NAME) ?: fileName
        title = "to2b Live — $fileName"
    }

    internal fun scheduleLive(newSource: String) {
        source = newSource
        liveTask?.let { ui.removeCallbacks(it) }
        val t = Runnable { run(fullPage = !pageLoaded) }
        liveTask = t
        ui.postDelayed(t, LIVE_DELAY_MS)
    }

    /** يشغّل الكود في الخلفية؛ أحدث تشغيل فقط يُعرض (seq) كي لا تتسابق نتائج الكتابة السريعة. */
    private fun run(fullPage: Boolean) {
        val seq = ++runSeq
        val code = source + To2bTracer.epilogue(fullPage, fileName)
        worker.execute {
            val out = try { RinEngine.runSource(code) } catch (t: Throwable) { "to2b Live: ${t.message}" }
            val (text, payload) = To2bTracer.split(out)
            ui.post { if (seq == runSeq && !isFinishing) show(fullPage, text, payload) }
        }
    }

    private fun show(fullPage: Boolean, output: String, payload: String?) {
        if (payload == null) {
            // خطأ قبل الخاتمة (أو لا to2b): صفحة خطأ بسيطة، والتشغيل التالي يبني المشغّل من جديد.
            pageLoaded = false
            web.loadDataWithBaseURL(null, errorPage(output), "text/html", "utf-8", null)
            return
        }
        val outJs = JSONObject.quote(output)
        if (fullPage) {
            pageLoaded = true
            web.webViewClient = object : android.webkit.WebViewClient() {
                override fun onPageFinished(view: WebView, url: String?) {
                    view.evaluateJavascript("window.to2bOutput&&to2bOutput($outJs)", null)
                }
            }
            web.loadDataWithBaseURL(null, payload, "text/html", "utf-8", null)
        } else {
            web.evaluateJavascript("window.to2bLoad&&to2bLoad($payload);window.to2bOutput&&to2bOutput($outJs)", null)
        }
    }

    private fun errorPage(output: String): String {
        val esc = output.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        return """<!doctype html><html dir="rtl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<style>:root{--bg:#0f1320;--ink:#e8ebf4;--muted:#8a93ab;--line:#2a3150;--hot:#ff7043}
@media (prefers-color-scheme:light){:root{--bg:#f3f5fa;--ink:#1b2033;--muted:#5d6680;--line:#d9deea;--hot:#e2562b}}
body{margin:0;padding:16px;background:var(--bg);color:var(--ink);font:14px system-ui,sans-serif}
pre{white-space:pre-wrap;direction:ltr;text-align:left;border:1px solid var(--line);border-radius:12px;padding:12px;overflow:auto}
h3{color:var(--hot);margin:0 0 6px}p{color:var(--muted)}button{font:inherit;padding:8px 14px;border-radius:10px;border:1px solid var(--line);background:transparent;color:var(--ink)}</style></head>
<body><h3>to2b Live: لم تُنتج المعاينة</h3><p>صحّح الخطأ في المحرر — تُعاد المعاينة تلقائياً عند التعديل.</p><pre>$esc</pre>
<button onclick="To2bHost.rerun()">⟳ إعادة التشغيل</button></body></html>"""
    }

    private inner class Bridge {
        @JavascriptInterface fun rerun() { ui.post { run(fullPage = !pageLoaded) } }
        @JavascriptInterface fun close() { ui.post { finish() } }
    }
}
