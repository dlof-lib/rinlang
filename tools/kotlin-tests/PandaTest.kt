import com.dlof.rinlang.*
import java.io.File

fun main() {
    var bad = 0
    fun ok(c: Boolean, m: String) { if (!c) { bad++; println("FAIL: $m") } }

    ok(PandaProject.isValidPkgName("my-app") && !PandaProject.isValidPkgName("m") && !PandaProject.isValidPkgName("My"), "pkg names")
    ok(PandaProject.toPkgName("My App 2") == "my-app-2", "toPkgName: " + PandaProject.toPkgName("My App 2"))
    ok(PandaProject.toPkgName("مشروع") == "rin-app", "toPkgName arabic fallback")
    ok(PandaProject.titleCase("my-app") == "My App", "titleCase")

    val kv = PandaProject.parsePandalike(PandaProject.pandalikeText(listOf("terminal", "deb")))
    ok(kv["format"] == "1" && kv["targets"] == "terminal,deb", "pandalike roundtrip $kv")

    val pre = PandaProject.termPrelude("let __panda = {};\nfun x() {}", "a\"b", "0.1.0", listOf("x y", "q\"r"))
    ok(pre.startsWith("let __panda = {name: \"a\\\"b\", version: \"0.1.0\", args: [\"x y\", \"q\\\"r\"], exit: 0};\nfun x()"), "prelude: $pre")

    val tmp = File.createTempFile("panda", "").apply { delete(); mkdirs() }
    try {
        val t = File(tmp, "t").apply { mkdirs() }
        PandaProject.scaffold(t, "Demo App", ProjectType.TERMINAL_APP)
        ok(File(t, ".PANDALIKE").isFile && File(t, "src/main.rin").isFile && File(t, "main.rin").isFile, "terminal scaffold files")
        val m = PandaProject.readManifest(t)
        ok(m.name == "demo-app" && m.entry == "src/main.rin" && m.targets == listOf("terminal", "deb"), "manifest ${m.name} ${m.targets}")
        ok(PandaProject.allows(t, "terminal") && PandaProject.allows(t, "deb"), "terminal allows both")
        val r = PandaProject.buildDeb(t, 1700000000L)
        ok(r.fileName == "demo-app_0.1.0_all.deb", "deb name ${r.fileName}")
        ok(String(r.bytes, 0, 8, Charsets.US_ASCII) == "!<arch>\n", "ar magic")
        ok(r.paths.contains("/usr/share/demo-app/.PANDALIKE") && r.paths.contains("/usr/bin/demo-app"), "deb paths ${r.paths}")

        val l = File(tmp, "l").apply { mkdirs() }
        PandaProject.scaffold(l, "Lin", ProjectType.LINUX_APP)
        ok(PandaProject.allows(l, "deb") && !PandaProject.allows(l, "terminal"), "linux app is deb-only")

        File(t, ".PANDALIKE").delete()
        ok(!PandaProject.allows(t, "deb"), "missing marker rejected")
        ok(runCatching { PandaProject.buildDeb(t) }.isFailure, "build without marker fails")
        File(t, ".PANDALIKE").writeText("format=1\ntargets=terminal\n")
        ok(runCatching { PandaProject.buildDeb(t) }.isFailure, "build without deb target fails")
    } finally { tmp.deleteRecursively() }
    println(if (bad == 0) "OK" else "FAIL $bad")
}
