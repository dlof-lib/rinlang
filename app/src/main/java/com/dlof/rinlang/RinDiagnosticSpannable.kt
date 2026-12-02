package com.dlof.rinlang

import android.graphics.Typeface
import android.text.Spannable
import android.text.SpannableStringBuilder
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan

/** يحوّل بطاقة Rin النصية إلى نص ملوَّن لعرضه في TextView (الخطأ أحمر، التحذير أصفر...). */
object RinDiagnosticSpannable {
    fun build(card: String): CharSequence {
        val sb = SpannableStringBuilder(card)
        for (s in RinDiagnosticColors.spans(card)) {
            if (s.end > sb.length) continue
            s.color?.let { sb.setSpan(ForegroundColorSpan(it), s.start, s.end, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE) }
            if (s.bold) sb.setSpan(StyleSpan(Typeface.BOLD), s.start, s.end, Spannable.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
        return sb
    }
}
