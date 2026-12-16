// tools/indsinlib.cpp — أداة إدارة مكتبات indsin (.inss/.inson): إنشاء · فحص · معلومات · تحويل CSS · بناء مصادر ts/cpp.
// header-only (indsin/rin_indsin_lib.h)، بلا اعتماد على المفسّر:   g++ -std=c++17 -Iapp/src/main/cpp/indsin tools/indsinlib.cpp -ldl -o indsinlib
//
//   indsinlib new NAME [--dir D] [--json]      هيكل مكتبة جديدة (.inss افتراضياً أو .inson) بكل لغات المصادر
//   indsinlib check LIB|PATH [--allow-native]  يحمّل المكتبة واعتمادياتها ويطبع التحذيرات والأخطاء (رمز خروج 1 عند خطأ)
//   indsinlib info LIB|PATH                    JSON: الاسم/الإصدار/المكوّنات/الأنماط/المصادر
//   indsinlib css FILE.css                     يحوّل CSS إلى وسوم indsin ويطبع التحذيرات إلى stderr
//   indsinlib build DIR|LIB                    يبني مصادر ts (tsc) وcpp (g++ -shared) المذكورة في المكتبة
//   خيارات عامة: --lib-path DIR (تتكرر) · INDSIN_LIB_PATH
#include "rin_indsin_lib.h"
#include <cstdio>
#include <filesystem>
#include <iostream>

using namespace indsin;

static int usage() {
    std::puts("indsinlib — new NAME | check LIB | info LIB | css FILE.css | build LIB   [--lib-path DIR] [--allow-native] [--dir D] [--json]");
    return 64;
}
static bool mkdirs(const std::string& p) { return std::system(("mkdir -p '" + p + "'").c_str()) == 0; }
static bool writeFile(const std::string& p, const std::string& t) { std::ofstream o(p, std::ios::binary); if (!o) return false; o << t; return true; }

static std::string absPath(const std::string& p) { std::error_code ec; auto r = std::filesystem::absolute(p, ec); return ec ? p : lib::normalizePath(r.string()); }
static std::string resolveArg0(const std::string& a);
static std::string resolveArg(const std::string& a) { std::string r = resolveArg0(a); return r.empty() ? r : absPath(r); }
static std::string resolveArg0(const std::string& a) {
    std::string r = lib::resolve(a, ".");
    if (r.empty() && !lib::isLibraryFile(a)) { // مجلد؟
        for (const char* f : {"index.inson", "index.inss"}) { std::string c = lib::joinPath(a, f); if (lib::fileExists(c)) return lib::normalizePath(c); }
        std::string b = lib::baseName(a);
        for (const char* e : {".inson", ".inss"}) { std::string c = lib::joinPath(a, b + e); if (lib::fileExists(c)) return lib::normalizePath(c); }
    }
    return r;
}

static int cmdNew(const std::string& name, const std::string& dir, bool asJson) {
    std::string d = lib::joinPath(dir, name);
    if (!mkdirs(d + "/rin") || !mkdirs(d + "/native") || !mkdirs(d + "/web")) { std::fprintf(stderr, "تعذّر إنشاء %s\n", d.c_str()); return 1; }
    const std::string Cap = std::string(1, (char)std::toupper((unsigned char)name[0])) + name.substr(1);
    if (asJson) {
        writeFile(d + "/" + name + ".inson",
            "{\n  \"inson\": 1,\n  \"name\": \"" + name + "\",\n  \"version\": \"0.1.0\",\n  \"title\": \"" + Cap + "\",\n  \"tokens\": { \"" + name + "Brand\": \"#6C5CE7\" },\n"
            "  \"styles\": { \"" + name + "_card\": { \"radius\": 16, \"padding\": 14, \"bg\": \"surface\" } },\n"
            "  \"components\": {\n    \"" + Cap + "Tag\": { \"props\": { \"label\": \"tag\" }, \"body\": \"<Row#t><Text#tt>{label}</Text></Row>\" }\n  },\n"
            "  \"sources\": [\n    { \"lang\": \"rin\", \"path\": \"rin/" + name + ".og.rin\" },\n    { \"lang\": \"cpp\", \"path\": \"native/" + name + "_native.cpp\" },\n    { \"lang\": \"js\",  \"path\": \"web/" + name + ".js\" }\n  ]\n}\n");
    } else {
        writeFile(d + "/" + name + ".inss",
            "<Library#" + name + " version=\"0.1.0\" title=\"" + Cap + "\" license=\"MIT\" />\n\n<Tokens " + name + "Brand=#6C5CE7 />\n<Style#" + name + "_card radius=16 padding=14 bg=surface />\n\n"
            "<Define#" + Cap + "Tag label=\"tag\">\n  <Row#t><Text#tt>{label}</Text></Row>\n</Define>\n\n"
            "<Native lang=\"rin\" src=\"rin/" + name + ".og.rin\" />\n<Native lang=\"cpp\" src=\"native/" + name + "_native.cpp\" exports=\"hello\" />\n<Native lang=\"js\"  src=\"web/" + name + ".js\" />\n");
    }
    writeFile(d + "/rin/" + name + ".og.rin", "// " + name + ".og.rin — منطق Rin للمكتبة (أصلي فقط؛ للويب استعمل <Fun> في .inss أو js)\nfun " + name + "_hello(who) {\n    return \"Hello, \" + who;\n}\n");
    writeFile(d + "/native/" + name + "_native.cpp",
        "#include \"rin_indsin_plugin.h\"\nusing namespace indsin::plugin;\n\nINDSIN_PLUGIN_MODULE(\"" + name + "\") {   // ساكن: INDSIN_PLUGIN_STATIC(" + name + ")\n"
        "    lib.fn(\"hello\", [](const Args& a) { return jstr(\"Hello, \" + argStr(a, 0)); });\n}\n");
    writeFile(d + "/web/" + name + ".js", "// دوال للويب — نفس أسماء plugin الأصلي لتتطابق الواجهة على كل المنصات\nIndsin.defineLibrary(\"" + name + "\", { functions: { hello: function (who) { return \"Hello, \" + who; } } });\n");
    std::printf("أُنشئت المكتبة في %s\n  استعملها:  <Use lib=\"%s\" />   (--lib-path %s)\n", d.c_str(), name.c_str(), dir.c_str());
    return 0;
}

static int cmdCheck(const std::string& ref, bool allowNative) {
    std::string path = resolveArg(ref);
    if (path.empty()) { std::fprintf(stderr, "المكتبة `%s` غير موجودة\n", ref.c_str()); return 1; }
    lib::setBaseDir(lib::dirOf(path));
    if (allowNative) lib::setAllowNative(true);
    int rc = 0;
    try { lib::expandUses("<Use src=\"" + path + "\" />\n"); }
    catch (const lib::LibError& e) { std::fprintf(stderr, "خطأ: %s\n", e.message.c_str()); rc = 1; }
    if (rc == 0) {
        const lib::Library& L = lib::parseFile(path);
        // تحقق من الصادرات المعلنة للدوال الأصلية cpp
        for (auto& s : L.sources) {
            if (s.lang != "cpp" || s.exports.empty()) continue;
            for (auto& ex : s.exports) {
                bool found = false; for (auto& n : lib::state().natives) if (n.lib == L.name && n.name == ex) found = true;
                if (!found) lib::diag(1, L.name, "الدالة المعلنة `" + ex + "` غير مسجَّلة من plugin cpp (لم يُحمَّل أو الاسم مختلف)");
            }
        }
        for (auto& s : L.sources) if (s.lang == "ts" || s.lang == "js" || s.lang == "css" || s.lang == "rin")
            if (!s.path.empty() && !lib::fileExists(s.path)) { if (s.lang == "ts" && lib::fileExists(s.out.empty() ? s.path.substr(0, s.path.rfind('.')) + ".js" : s.out)) continue; lib::diag(2, L.name, "المصدر غير موجود: " + s.path); rc = 1; }
        std::printf("%s %s  (%s, %zu مكوّن، %zu نمط، %zu ثيم، %zu تأثير، %zu مصدر)\n", L.name.c_str(), L.version.c_str(), L.format.c_str(),
                    L.components.size(), L.styles.size(), L.themes.size(), L.effects.size(), L.sources.size());
    }
    for (auto& d : lib::state().diags) { std::printf("%s [%s] %s\n", d.level == 0 ? "info " : d.level == 1 ? "تحذير" : "خطأ  ", d.lib.c_str(), d.message.c_str()); if (d.level == 2) rc = 1; }
    return rc;
}

static int cmdInfo(const std::string& ref) {
    std::string path = resolveArg(ref);
    if (path.empty()) { std::fprintf(stderr, "المكتبة `%s` غير موجودة\n", ref.c_str()); return 1; }
    try {
        const lib::Library& L = lib::parseFile(path);
        auto arr = [](const std::vector<std::string>& v) { json::Value a = json::Value::arr(); for (auto& s : v) a.push(json::Value::str(s)); return a; };
        json::Value o = json::Value::obj();
        o.set("name", json::Value::str(L.name)); o.set("version", json::Value::str(L.version)); o.set("title", json::Value::str(L.title));
        o.set("description", json::Value::str(L.description)); o.set("license", json::Value::str(L.license)); o.set("format", json::Value::str(L.format));
        o.set("file", json::Value::str(L.file)); o.set("authors", arr(L.authors));
        o.set("components", arr(L.components)); o.set("styles", arr(L.styles)); o.set("tokens", arr(L.tokens)); o.set("themes", arr(L.themes));
        o.set("effects", arr(L.effects)); o.set("functions", arr(L.functions));
        json::Value deps = json::Value::obj(); for (auto& d : L.deps) deps.set(d.ref, json::Value::str(d.constraint)); o.set("requires", deps);
        json::Value src = json::Value::arr();
        for (auto& s : L.sources) { json::Value e = json::Value::obj(); e.set("lang", json::Value::str(s.lang)); e.set("path", json::Value::str(s.path.empty() ? s.import : s.path)); e.set("exports", arr(s.exports)); src.push(e); }
        o.set("sources", src);
        std::puts(json::dump(o).c_str());
        return 0;
    } catch (const lib::LibError& e) { std::fprintf(stderr, "خطأ: %s\n", e.message.c_str()); return 1; }
}

static int cmdCss(const std::string& file) {
    bool ok = false; std::string t = lib::readFile(file, &ok);
    if (!ok) { std::fprintf(stderr, "تعذّرت قراءة %s\n", file.c_str()); return 1; }
    lib::CssResult r = lib::cssToMarkup(t, "css");
    std::string m = r.markup; // سطر لكل وسم لسهولة القراءة
    for (size_t p = 0; (p = m.find("/> ", p)) != std::string::npos; p += 3) m.replace(p, 3, "/>\n");
    std::fputs(m.c_str(), stdout);
    for (auto& w : r.warnings) std::fprintf(stderr, "تحذير: %s\n", w.c_str());
    return 0;
}

static int cmdBuild(const std::string& ref) {
    std::string path = resolveArg(ref);
    if (path.empty()) { std::fprintf(stderr, "المكتبة `%s` غير موجودة\n", ref.c_str()); return 1; }
    const lib::Library* L;
    try { L = &lib::parseFile(path); } catch (const lib::LibError& e) { std::fprintf(stderr, "خطأ: %s\n", e.message.c_str()); return 1; }
    int rc = 0;
    for (auto& s : L->sources) {
        std::string cmd;
        if (s.lang == "ts") {
            std::string out = s.out.empty() ? s.path.substr(0, s.path.rfind('.')) + ".js" : s.out;
            cmd = "tsc --target es2019 --lib es2019,dom --strict --outDir '" + lib::dirOf(out) + "' --rootDir '" + lib::dirOf(s.path) + "' '" + s.path + "'";
        } else if (s.lang == "cpp" && !s.path.empty()) {
            std::string stem = s.path.substr(0, s.path.rfind('.'));
            std::string so = !s.shared.empty() ? s.shared : stem + ".so";
            // يفترض أن rin_indsin_plugin.h بجوار rin_indsin_lib.h (مجلد المحرّك)؛ INDSIN_INCLUDE يغيّره
            const char* inc = std::getenv("INDSIN_INCLUDE");
            const std::string defInc = lib::normalizePath(absPath(lib::dirOf(__FILE__)) + "/../app/src/main/cpp/indsin"); // نسبةً لموقع هذا المصدر
            cmd = std::string("g++ -std=c++17 -O2 -shared -fPIC -I'") + (inc ? inc : defInc.c_str()) + "' '" + s.path + "' -o '" + so + "'";
        } else continue;
        std::printf("$ %s\n", cmd.c_str());
        if (std::system(cmd.c_str()) != 0) { std::fprintf(stderr, "فشل بناء %s (%s)\n", lib::baseName(s.path).c_str(), s.lang.c_str()); rc = 1; }
    }
    return rc;
}

int main(int argc, char** argv) {
    std::vector<std::string> pos; std::string dir = "."; bool allow = false, asJson = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--lib-path" && i + 1 < argc) lib::addSearchPath(argv[++i]);
        else if (a == "--allow-native") allow = true;
        else if (a == "--dir" && i + 1 < argc) dir = argv[++i];
        else if (a == "--json") asJson = true;
        else pos.push_back(a);
    }
    if (pos.size() < 2) return usage();
    const std::string& c = pos[0];
    if (c == "new") return cmdNew(pos[1], dir, asJson);
    if (c == "check") return cmdCheck(pos[1], allow);
    if (c == "info") return cmdInfo(pos[1]);
    if (c == "css") return cmdCss(pos[1]);
    if (c == "build") return cmdBuild(pos[1]);
    return usage();
}
