package com.dlof.rinlang

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.webkit.WebView
import android.webkit.WebViewClient
import org.json.JSONObject

/**
 * تشغيل Rin / indsin / piano داخل WebView عبر محرك RinWeb (assets/rinweb/: rin-web.js + rin-piano.js + run.html).
 * لا يعتمد على المحرك الأصلي (librinengine) ويعمل دون اتصال.
 *
 * مثال (من FilePreviewActivity أو غيرها):
 *     RinWebHost.run(webView, file.readText(), RinWebHost.detect(file.name, text))
 *
 * ملاحظة: @import لملفات محلية غير مدعوم هنا؛ المكتبة piano مضمَّنة وتُستورد بـ @import "piano".
 */
object RinWebHost {
    const val PAGE_URL = "file:///android_asset/rinweb/run.html"

    enum class Kind(val js: String) { RIN("rin"), INDSIN("indsin"), PIANO("piano") }

    /** يحدّد نوع المصدر من اسم الملف ومحتواه (وسوم indsin داخل .rin تُعامَل كـ indsin). */
    fun detect(fileName: String, source: String): Kind {
        val n = fileName.lowercase()
        return when {
            n.endsWith(".indsin") -> Kind.INDSIN
            n.endsWith(".pia") -> Kind.PIANO
            INDSIN_TAGS.containsMatchIn(source) -> Kind.INDSIN
            else -> Kind.RIN
        }
    }
    private val INDSIN_TAGS = Regex("<(Rin|Column|Row|Card|Wrap|warp)\\b")

    /** سطر JS الذي يشغّل المصدر (JSONObject.quote يهرّب النص كاملاً بأمان). */
    fun script(source: String, kind: Kind): String =
        "rinRun(${JSONObject.quote(kind.js)}, ${JSONObject.quote(source)});"

    /** يحمّل صفحة RinWeb في [web] ثم يشغّل [source]. */
    @SuppressLint("SetJavaScriptEnabled")
    fun run(web: WebView, source: String, kind: Kind) {
        web.settings.javaScriptEnabled = true
        web.settings.domStorageEnabled = true
        web.settings.allowFileAccess = true          // file:///android_asset/
        web.webViewClient = object : WebViewClient() {
            override fun onPageFinished(view: WebView, url: String?) {
                view.evaluateJavascript(script(source, kind), null)
            }
            @Deprecated("kept for older API levels")
            override fun onPageStarted(view: WebView?, url: String?, favicon: Bitmap?) {}
        }
        web.loadUrl(PAGE_URL)
    }
}
