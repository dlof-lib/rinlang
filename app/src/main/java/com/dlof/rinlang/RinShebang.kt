package com.dlof.rinlang

import java.security.MessageDigest

/**
 * ترويسة التنفيذ في RinStudio (docs/shebang.md): `#!/bin/rin` + أسطر `#!rin ...`.
 * دوال نصّية خالصة (بلا أندرويد) تطابق خوارزمية الختم في CLI (rin_shebang.h::sealOf) حرفياً:
 * SHA-256 لكل الملف بعد حذف أسطر `#!rin seal` نفسها — فيبقى الختم صالحاً عند فتح الملف في RinStudio أو في الطرفية.
 */
object RinShebang {
    const val DEFAULT_LINE = "#!/usr/bin/env rin"
    private const val SEAL_PREFIX = "#!rin seal"

    fun hasHeader(text: String): Boolean = text.removePrefix("﻿").startsWith("#!")

    /** يقسّم النص إلى أسطر مع إبقاء فواصل الأسطر (لا يفقد '\n' الأخير). */
    private fun linesKeepEol(text: String): List<String> {
        val out = ArrayList<String>()
        var pos = 0
        while (pos < text.length) {
            val e = text.indexOf('\n', pos)
            val end = if (e == -1) text.length else e + 1
            out.add(text.substring(pos, end))
            pos = end
        }
        return out
    }

    private fun isSealLine(line: String) = line.startsWith(SEAL_PREFIX)

    fun isSealed(text: String): Boolean = linesKeepEol(text).any { isSealLine(it) }

    fun sealOf(text: String): String {
        val body = StringBuilder()
        for (l in linesKeepEol(text)) if (!isSealLine(l)) body.append(l)
        val d = MessageDigest.getInstance("SHA-256").digest(body.toString().toByteArray(Charsets.UTF_8))
        return d.joinToString("") { "%02x".format(it) }
    }

    /** يضيف ترويسة افتراضية إن لم توجد (السطر الأول + require). لا يغيّر ملفاً له ترويسة. */
    fun insertHeader(text: String): String {
        if (hasHeader(text)) return text
        return "$DEFAULT_LINE\n#!rin require 1.0\n$text"
    }

    /** يختم الملف: يحذف الختم القديم ويُدرج الجديد في آخر الترويسة. بلا ترويسة → يضيفها أولاً. */
    fun seal(text: String): String {
        val base = insertHeader(text)
        val lines = linesKeepEol(base).filter { !isSealLine(it) }
        var headerEnd = 0
        for (l in lines) { if (l.startsWith("#!")) headerEnd++ else break }
        val withoutSeal = lines.joinToString("")
        val line = "#!rin seal sha256:" + sealOf(withoutSeal) + "\n"
        val sb = StringBuilder()
        for ((i, l) in lines.withIndex()) {
            if (i == headerEnd) sb.append(line)
            sb.append(l)
        }
        if (headerEnd >= lines.size) {
            if (lines.isNotEmpty() && !lines.last().endsWith("\n")) sb.append('\n')
            sb.append(line)
        }
        return sb.toString()
    }

    /** عند الحفظ: إن كان الملف مختوماً يُعاد ختمه تلقائياً كي لا يرفض CLI تشغيله بعد تعديلك في RinStudio. */
    fun resealIfSealed(text: String): String = if (isSealed(text)) seal(text) else text

    /** هل الختم الحالي مطابق للمحتوى؟ null = غير مختوم. */
    fun sealValid(text: String): Boolean? {
        val l = linesKeepEol(text).firstOrNull { isSealLine(it) } ?: return null
        val v = l.trim().removePrefix(SEAL_PREFIX).trim()
        return v == "sha256:" + sealOf(text)
    }
}
