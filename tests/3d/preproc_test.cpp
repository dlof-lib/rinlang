// اختبار rin_3d_preproc.h:  g++ -std=c++17 -I app/src/main/cpp tests/3d/preproc_test.cpp -o /tmp/d3pp && /tmp/d3pp
// ومع وسيط ملف: يطبع الملف بعد التحويل (أداة d3pp لتشغيل الكتل بمفسّر لا يحوي الخطّاف).
#include "rin_3d_preproc.h"
#include <fstream>
#include <iostream>
#include <sstream>

static int lines(const std::string& s) { int n = 1; for (char c : s) n += c == '\n'; return n; }

int main(int argc, char** argv) {
    if (argc > 1) {
        std::ifstream f(argv[1]); std::stringstream b; b << f.rdbuf();
        std::cout << rin3d::expandBlocks(b.str());
        return 0;
    }
    int fails = 0, runs = 0;
    auto expect = [&](const std::string& name, const std::string& src, const std::string& want) {
        ++runs;
        std::string got = rin3d::expandBlocks(src);
        if (got != want || lines(got) != lines(src)) { ++fails; std::cerr << "FAIL " << name << "\n--- got:\n" << got << "\n--- want:\n" << want << "\n"; }
    };
    expect("user example",
        "@import \"3d\";\n//start.main\n@make.cube \"Box\"\n    size: 2\n    color: \"#7C5CFF\"\n    position: (0, 0, 0)\n    rotation: (30, 45, 0)\n.end;\n",
        "@import \"3d\";\n//start.main\nlet Box = d3_begin(\"cube\", \"Box\");\n    d3_set(nil, \"size\", 2);\n    d3_set(nil, \"color\", \"#7C5CFF\");\n    d3_set(nil, \"position\", [0, 0, 0]);\n    d3_set(nil, \"rotation\", [30, 45, 0]);\nd3_end();\n");
    expect("expressions + comments + rin lines",
        "@import \"3d\";\n@make.sphere \"Ball\" // كرة\n  let r = 2;\n  radius: r * (1 + 0.5),   // نصف القطر\n  position: (f(1, 2), 0, -1);\n  color: d3_hsl(20, 90, 60)\n.end\n",
        "@import \"3d\";\nlet Ball = d3_begin(\"sphere\", \"Ball\");\n  let r = 2;\n  d3_set(nil, \"radius\", r * (1 + 0.5));\n  d3_set(nil, \"position\", [f(1, 2), 0, -1]);\n  d3_set(nil, \"color\", d3_hsl(20, 90, 60));\nd3_end();\n");
    expect("nesting + arabic + non-identifier names",
        "@import \"3d\";\n@make.group \"robot arm\"\n  @make.مكعب \"قاعدة\"\n    حجم: (1, 0.2, 1)\n  .end;\n.end;\n",
        "@import \"3d\";\nd3_begin(\"group\", \"robot arm\");\n  d3_begin(\"مكعب\", \"قاعدة\");\n    d3_set(nil, \"حجم\", [1, 0.2, 1]);\n  d3_end();\nd3_end();\n");
    expect("parenthesized scalar stays", "@import \"3d\";\n@make.cube \"if\"\nsize: (1 + 2)\n.end;\n",
        "@import \"3d\";\nd3_begin(\"cube\", \"if\");\nd3_set(nil, \"size\", (1 + 2));\nd3_end();\n");
    { // لا استيراد ⇒ لا تغيير، وحاويات @make.Name لا تُمسّ
        ++runs;
        std::string a = "@make.cube \"Box\"\nsize: 2\n.end;\n";
        std::string b = "@import \"3d\";\n@make.Worker\nkind: x\n.end/make\n";
        if (rin3d::expandBlocks(a) != a || rin3d::expandBlocks(b) != b) { ++fails; std::cerr << "FAIL untouched sources\n"; }
    }
    std::cout << (runs - fails) << "/" << runs << " passed\n";
    return fails ? 1 : 0;
}
