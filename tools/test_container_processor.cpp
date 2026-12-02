// اختبار معالج الحاويات (rin_container_processor.h) — تحليل ثابت فقط، بلا تنفيذ.
#include "rin_container_processor.h"
#include "rin_studio_core.h"
#include "rin_lexer.h"
#include "rin_parser.h"
#include "rin_interpreter.h"
#include <iostream>
using namespace rin;
static int fails = 0;
static void check(bool c, const char* m) { if (!c) { ++fails; std::cout << "FAIL: " << m << "\n"; } }
static bool has(const std::string& h, const std::string& n) { return h.find(n) != std::string::npos; }
static cproc::Plan plan(const std::string& src) {
    Lexer lx(src); auto t = lx.scanTokens(); Parser p(t); auto s = p.parse(); return cproc::process(s);
}
int main() {
    { auto p = plan("@container=one\n easy_key = \"same\";\n.end/container\n@container=two\n easy_key = \"same\";\n.end/container\n");
      check(p.hasErrors() && has(p.render(), "CP001") && has(p.render(), "'one'"), "duplicate easy_key detected before run"); }
    { auto p = plan("@container=one\n easy_key = \"a\";\n.end/container\n@container=two\n easy_key = \"b\";\n.end/container\n");
      check(p.issues.empty() && p.entities.size() == 2, "distinct easy_keys: no issue"); }
    { auto p = plan("@container=one\n easy_key = \"a\";\n.end/container\n@container=one\n easy_key = \"a\";\n.end/container\n");
      check(p.issues.empty(), "same container redefined with same key: allowed"); }
    { auto p = plan("@container=A\n let x = 1;\n @container=B\n  state n = 0;\n  slot header;\n  on init() { print 1; }\n  on update(prev) { print 2; }\n .end/container\n.end/container\n");
      check(p.issues.empty() && p.entities.size() == 2 && p.entities[1].parent == 0 && p.entities[1].depth == 1, "nesting builds parent/child");
      check(p.entities[1].hooks.size() == 2 && p.entities[1].states.size() == 1 && p.entities[1].slots.size() == 1, "hooks/state/slots collected");
      std::cout << p.render(); }
    { auto p = plan("@container=C\n let x = 1;\n on update(prev) { print 2; }\n.end/container\n");
      check(!p.hasErrors() && has(p.render(), "CP004"), "on update without state warns"); }
    { auto p = plan("@container=C\n state s = 1;\n on init() { print 1; }\n on init() { print 2; }\n.end/container\n");
      check(has(p.render(), "CP005"), "duplicate hook warns"); }
    { auto p = plan("fun f() {\n @make.(a2)\n  kind task;\n  use io; use api;\n  deny api;\n  let r = make.api(\"http://x/\");\n .end/make=a2\n}\n");
      check(p.hasErrors() && has(p.render(), "CP003"), "invalid make policy reported statically (inside function)"); }
    { auto p = plan("let a = 1;\nprint a;\n"); check(p.entities.empty() && p.notices().empty(), "no containers: nothing"); }
    // التكامل: notices() تُنتج أسطر ⚠️ تحوي الرقم والرسالة، ولا تغيّر ناتج التشغيل نفسه
    { Lexer lx("@container=one\n easy_key = \"same\";\n.end/container\n@container=two\n easy_key = \"same\";\n.end/container\n");
      auto t = lx.scanTokens(); Parser pr(t); auto s = pr.parse();
      std::string n = rin_studio::containerNotices(s);
      std::cout << "NOTICE: " << n; check(has(n, "[container] line 4") && has(n, "E0014"), "studio notice text");
      Interpreter in; std::string out; try { out = in.run(s); } catch (RinError& e) { out = std::string("ERR:") + e.message; }
      check(has(out, "ERR:") || has(out, "easy_key"), "runtime still fails exactly as before (advisory only)"); }
    std::cout << (fails ? "FAILED\n" : "all container-processor tests passed\n");
    return fails;
}
