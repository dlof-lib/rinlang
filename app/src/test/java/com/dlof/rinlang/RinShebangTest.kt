package com.dlof.rinlang

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** ترويسة التنفيذ وختم السلامة (RinShebang) — بلا واجهة ولا JNI. */
class RinShebangTest {
    @Test fun insertHeaderAddsOnlyWhenMissing() {
        assertEquals("#!/usr/bin/env rin\n#!rin require 1.0\nprint 1;\n", RinShebang.insertHeader("print 1;\n"))
        val with = "#!/bin/rin\nprint 1;\n"
        assertEquals(with, RinShebang.insertHeader(with))
    }

    @Test fun sealThenValidThenTamperedThenResealed() {
        val sealed = RinShebang.seal("#!/bin/rin\n#!rin timeout=5s\nprint \"x\";\n")
        assertTrue(RinShebang.isSealed(sealed))
        assertEquals(true, RinShebang.sealValid(sealed))
        val tampered = sealed.replace("\"x\"", "\"y\"")
        assertEquals(false, RinShebang.sealValid(tampered))
        assertEquals(true, RinShebang.sealValid(RinShebang.resealIfSealed(tampered)))
    }

    @Test fun sealIsIdempotentAndKeepsOneSealLine() {
        val once = RinShebang.seal("#!/bin/rin\nprint 1;\n")
        assertEquals(once, RinShebang.seal(once))
        assertEquals(1, once.lines().count { it.startsWith("#!rin seal") })
    }

    @Test fun unsealedFileIsLeftAloneOnSave() {
        val t = "#!/bin/rin\nprint 1;\n"
        assertEquals(t, RinShebang.resealIfSealed(t))
        assertEquals(null, RinShebang.sealValid(t))
        assertFalse(RinShebang.isSealed(t))
    }
}
