// اختبار: RIN___include من مجلد المشروع عبر rin_studio::beginRun (نفس ترتيب runStructuredCore).
#include "rin_studio_core.h"
#include "rin_lexer.h"
#include "rin_parser.h"
#include "rin_interpreter.h"
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
static std::string run(const std::string& src, const std::string& dir, bool withBegin) {
    if (withBegin) rin_studio::beginRun(dir);
    try {
        rin::Lexer lx(src); auto t = lx.scanTokens(); rin::Parser p(t); auto s = p.parse();
        rin::Interpreter in; in.setBasePath(dir); return in.run(s);
    } catch (rin::RinError& e) { return "ERR:" + e.message; }
}
int main() {
    int fail = 0;
    auto check = [&](bool c, const char* m) { if (!c) { ++fail; std::cout << "FAIL: " << m << "\n"; } };
    std::string a = (fs::temp_directory_path() / "rs_a").string(), b = (fs::temp_directory_path() / "rs_b").string();
    for (auto& d : {a, b}) { fs::remove_all(d); fs::create_directories(d); }
    std::ofstream(a + "/h.rin") << "fun hi() { return \"from A\"; }\n";
    std::ofstream(b + "/h.rin") << "fun hi() { return \"from B\"; }\n";
    const std::string prog = "RIN___include \"h.rin\"\nprint hi();\n";
    std::string o1 = run(prog, a, true);
    check(o1.find("from A") != std::string::npos, "include resolves from project A");
    std::string o2 = run(prog, b, true);   // تبديل المشروع: يجب أن ينتقل البحث إلى B لا أن يبقى على A
    check(o2.find("from B") != std::string::npos, "switching project switches include dir");
    std::string o3 = run("RIN___define X 7\nprint X;\n", a, true);
    check(o3.find("7") != std::string::npos, "preprocessor defines still work");
    std::cout << (fail ? "FAILED\n" : "all studio tests passed\n");
    return fail;
}
