// tests/indsin_lib/lib_test.cpp — اختبار نظام مكتبات indsin على المسار الحقيقي (tags → Lexer → Parser → rin::Interpreter → Fabric).
// البناء/التشغيل: bash tests/indsin_lib/run.sh
#include "indsin/rin_indsin_pipeline.h"
#include "indsin/rin_indsin_lib.h"
#include <cstdio>
#include <iostream>
#ifdef ACME_STATIC
#include "../../examples/indsin_libs/acme/native/acme_native.cpp" // plugin ساكن: يُسجَّل عند بدء البرنامج
#endif

using namespace indsin;
static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { ++checks; auto _a = (a); auto _b = (b); if (!(_a == _b)) { ++fails; std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << "  " << #a << " == " << #b << "\n   got: [" << _a << "] want: [" << _b << "]\n"; } } while (0)

static StrandPtr find(const StrandPtr& s, const std::string& name) {
    if (!s) return nullptr;
    if (s->name == name) return s;
    for (auto& c : s->children) if (auto r = find(c, name)) return r;
    return nullptr;
}
static StrandPtr findPrefix(const StrandPtr& s, const std::string& pre) { // معرّفات المكوّنات تُلحَق بلاحقة فريدة لكل نسخة (da → da_1)
    if (!s) return nullptr;
    if (s->name == pre || s->name.compare(0, pre.size() + 1, pre + "_") == 0) return s;
    for (auto& c : s->children) if (auto r = findPrefix(c, pre)) return r;
    return nullptr;
}
static std::string textOf(const PipelineResult& r, const std::string& id) { auto s = findPrefix(r.fabric, id); return s ? s->attrStr("text", "<none>") : "<missing " + id + ">"; }
static PipelineResult run(const std::string& src) { return runColdPipeline(src); }
static std::string fixture(const std::string& f) { return std::string(FIXTURES) + "/" + f; }
static std::string W(const std::string& name, const std::string& body) { // يكتب ملفاً مؤقتاً داخل fixtures/tmp
    std::string p = fixture("tmp/" + name); std::ofstream(p) << body; return p;
}

int main() {
    const std::string examples = EXAMPLES;
    lib::setBaseDir(examples);
    const bool dyn = std::getenv("INDSIN_ALLOW_NATIVE") != nullptr;

    // ── 1) تحميل بالاسم، مكوّنات، أنماط، Rin، ترتيب الأسطر ─────────────────────────────────────────
    {
        auto r = run("<Use lib=\"acme\" />\n<warp name={\"Hello World\"} />\n<Screen#app size=phone>\n<Column#root>\n"
                     "<AcmeTitle text={name} />\n<AcmePill label=\"Pill\" />\n<AcmeBadge text=\"New\" />\n"
                     "<Card#c1 class=\"acme_hero\"><Text#t1>{acme_greet(\"Jo\")}</Text></Card>\n<Card#c2 class=\"acme-chip\"><Text#t2>x</Text></Card>\n</Column>\n</Screen>\n");
        CHECK(r.ok); if (!r.ok) std::printf("   [%s] line %d\n", r.errorMessage.c_str(), r.errorLine);
        CHECK_EQ(textOf(r, "t1"), std::string("Hello, Jo!"));          // rin (acme.og.rin)
        CHECK_EQ(textOf(r, "apt_2"), std::string("Pill"));             // Define من .inson
        CHECK_EQ(textOf(r, "abt_3"), std::string("New"));              // Define من جزء .inss
        auto c1 = find(r.fabric, "c1");
        CHECK(c1 && c1->attrStr("bg", "") != "");                       // <Style#acme_hero extends acme_card bg={acmeBrand}>
        auto c2 = find(r.fabric, "c2");
        CHECK(c2 && c2->attrNum("radius", 0) == 20);                    // من acme.css: .acme-chip{border-radius:20px}
        CHECK(c1 && find(r.fabric, "c1")->sourceLine == 8);             // الأسطر محفوظة رغم حقن المكتبة
    }
    // ── 2) الدوال الأصلية (cpp) ─────────────────────────────────────────────────────────────────────
    {
        auto r = run("<Use lib=\"acme\" />\n<Screen#app size=phone><Column#root>"
                     "<Text#h>{acme.hash(\"abc\")}</Text><Text#s>{acme.slug(\"Hello  World!\")}</Text><Text#c>{acme.clamp01(1.7)}</Text>"
                     "</Column></Screen>\n");
#if defined(ACME_STATIC) || !defined(NO_NATIVE_EXPECT)
        if (dyn || 
#ifdef ACME_STATIC
            true
#else
            false
#endif
        ) {
            CHECK(r.ok); if (!r.ok) std::printf("   [%s] line %d\n", r.errorMessage.c_str(), r.errorLine);
            CHECK_EQ(textOf(r, "s"), std::string("hello-world"));
            CHECK_EQ(textOf(r, "c"), std::string("1"));
            CHECK_EQ(textOf(r, "h"), std::string("193485963")); // djb2("abc") % 1000000007 = 193485963
            auto e = run("<Use lib=\"acme\" />\n<Rin>\nlet boom = acme.fail();\n</Rin>\n<Screen#s size=phone><Text#t>x</Text></Screen>\n");
            CHECK(!e.ok); CHECK(e.errorMessage.find("acme.fail") != std::string::npos && e.errorMessage.find("boom") != std::string::npos); // خطأ plugin يصل Rin برسالته
        } else {
            // بلا --allow-native لا تُحمَّل المكتبة المشتركة ⇒ الدالة غير معرّفة: لا قيمة صحيحة، وتحذير في diagnostics
            CHECK(textOf(r, "h") != std::string("193485963"));
            std::printf("   (unavailable native renders as: [%s], ok=%d)\n", textOf(r, "h").c_str(), (int)r.ok);
            bool warned = false; for (auto& d : lib::state().diags) if (d.message.find("INDSIN_ALLOW_NATIVE") != std::string::npos) warned = true;
            CHECK(warned);
        }
#endif
    }
    // ── 2b) تسجيل دالة من مضيف خارجي عبر نفس مسار C API (rin_indsin_lib_register_fn) — كما يفعل مضيف C#/C ─────────
    {
        static auto twice = [](void*, int argc, const char* const* a, int* st) -> const char* {
            static std::string out; *st = 0;
            if (argc != 1) { *st = 1; out = "twice expects 1 arg"; return out.c_str(); }
            out = std::to_string(std::atoi(a[0]) * 2); return out.c_str();
        };
        CHECK(lib::hostRegisterFn(nullptr, "host", "twice", (indsin_native_fn)+[](void* u, int c, const char* const* a, int* s) { return twice(u, c, a, s); }, nullptr) == 0);
        auto r = run("<Screen#s size=phone><Column#c><Text#t>{host.twice(21)}</Text></Column></Screen>\n");
        CHECK(r.ok); CHECK_EQ(textOf(r, "t"), std::string("42"));
    }
    // ── 3) أخطاء واضحة بسطرها ─────────────────────────────────────────────────────────────────────
    {
        auto r = run("\n\n<Use lib=\"nope_missing\" />\n");
        CHECK(!r.ok); CHECK_EQ(r.errorLine, 3); CHECK(r.errorMessage.find("nope_missing") != std::string::npos);
        auto r2 = run("<Use src=\"" + W("bad.inson", "{ \"name\": \"bad\",\n  \"tokens\": { oops } }") + "\" />\n");
        CHECK(!r2.ok); CHECK(r2.errorMessage.find("JSON") != std::string::npos);
        auto r3 = run("<Use src=\"" + W("noheader.inss", "<Define#X><Text/></Define>") + "\" />\n");
        CHECK(!r3.ok); CHECK(r3.errorMessage.find("<Library") != std::string::npos);
    }
    // ── 4) اعتماديات، إصدارات، دوران ────────────────────────────────────────────────────────────────
    {
        W("dep_a.inss", "<Library#dep_a version=\"1.4.0\" />\n<Define#DepA><Text#da>A</Text></Define>\n");
        W("dep_b.inss", "<Library#dep_b version=\"1.0.0\" />\n<Require lib=\"dep_a\" version=\">=1.2 <2\" />\n<Define#DepB><DepA /></Define>\n");
        auto r = run("<Use src=\"" + fixture("tmp/dep_b.inss") + "\" />\n<Screen#s size=phone><DepB /></Screen>\n");
        CHECK(r.ok); if (!r.ok) std::printf("   [%s]\n", r.errorMessage.c_str());
        CHECK_EQ(textOf(r, "da"), std::string("A"));
        W("dep_c.inss", "<Library#dep_c version=\"1.0.0\" />\n<Require lib=\"dep_a\" version=\">=2.0\" />\n");
        auto r2 = run("<Use src=\"" + fixture("tmp/dep_c.inss") + "\" />\n");
        CHECK(!r2.ok); CHECK(r2.errorMessage.find("تتطلّب") != std::string::npos);
        W("cyc_a.inss", "<Library#cyc_a version=\"1.0.0\" />\n<Require src=\"cyc_b.inss\" />\n");
        W("cyc_b.inss", "<Library#cyc_b version=\"1.0.0\" />\n<Require src=\"cyc_a.inss\" />\n");
        auto r3 = run("<Use src=\"" + fixture("tmp/cyc_a.inss") + "\" />\n");
        CHECK(!r3.ok); CHECK(r3.errorMessage.find("دائري") != std::string::npos);
    }
    // ── 5) <Import src="x.inss"> بدل <Use>، واستيراد Rin العادي لا يتأثر ───────────────────────────────
    {
        auto r = run("<Import src=\"" + fixture("tmp/dep_a.inss") + "\" />\n<Screen#s size=phone><DepA /></Screen>\n");
        CHECK(r.ok); CHECK_EQ(textOf(r, "da"), std::string("A"));
    }
    // ── 6) محوّل CSS ────────────────────────────────────────────────────────────────────────────────
    {
        auto c = lib::cssToMarkup(":root{--brand:#6c5ce7;--g:12px} .a{background:var(--brand);padding:8px 4px;color:#fff} h1{font-size:2rem} .a:hover{opacity:.5} @media (min-width:1px){.a{padding:1px}} .b{margin:4px;border-radius:50%}", "t");
        CHECK(c.markup.find("<Tokens brand=#6c5ce7 g=12 />") != std::string::npos);
        CHECK(c.markup.find("<Style#a bg={brand} padding=8 color=#fff />") != std::string::npos);
        CHECK(c.markup.find("<Style for=\"Text\" size=32 />") != std::string::npos);
        CHECK(c.markup.find("radius=999") != std::string::npos);
        CHECK(c.warnings.size() >= 4); // hover · @media · padding متعدد · margin
    }
    // ── 7) JSON ─────────────────────────────────────────────────────────────────────────────────────
    {
        auto j = json::parse("{ // c\n a: 1, 'b': [true, null, \"x\\u0041\",], }");
        CHECK(j.get("a") && j.get("a")->n == 1);
        CHECK_EQ(j.get("b")->a[2].s, std::string("xA"));
        CHECK_EQ(json::dump(*j.get("b")), std::string("[true,null,\"xA\"]"));
    }
    // ── 8) إصدارات ──────────────────────────────────────────────────────────────────────────────────
    CHECK(lib::satisfies("1.4.0", ">=1.2 <2")); CHECK(!lib::satisfies("2.0.0", "^1.2")); CHECK(lib::satisfies("1.2.9", "~1.2.0")); CHECK(!lib::satisfies("1.3.0", "~1.2.0"));

    std::printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
