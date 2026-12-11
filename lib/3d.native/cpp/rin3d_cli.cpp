// rin3d — سطر أوامر C++ لمكتبة 3d:  يقرأ ملف .r3d (أو .rin بقيم حرفية) ويرسم المشهد.
//   g++ -std=c++17 -O2 rin3d_cli.cpp -o rin3d
//   rin3d scene.r3d --svg out.svg [--bmp out.bmp] [--width 640 --height 420 --yaw 30 --pitch 20 --time 0 --wire --no-grid]
//   rin3d scene.r3d --info
#include "rin3d.hpp"
#include <cstring>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: rin3d <file.r3d> [--svg out.svg] [--bmp out.bmp] [--info] [--scene name] [--width N] [--height N] [--yaw D] [--pitch D] [--time S] [--wire] [--no-grid]\n"; return 2; }
    std::ifstream in(argv[1]);
    if (!in) { std::cerr << "rin3d: cannot open " << argv[1] << "\n"; return 1; }
    std::stringstream buf; buf << in.rdbuf();
    rin3d::Document doc = rin3d::parse(buf.str());
    rin3d::RenderOptions o;
    std::string svgPath, bmpPath, sceneName;
    bool info = false;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--svg") svgPath = next();
        else if (a == "--bmp") bmpPath = next();
        else if (a == "--scene") sceneName = next();
        else if (a == "--width") o.width = std::stod(next());
        else if (a == "--height") o.height = std::stod(next());
        else if (a == "--yaw") o.yaw = std::stod(next());
        else if (a == "--pitch") o.pitch = std::stod(next());
        else if (a == "--time") o.time = std::stod(next());
        else if (a == "--wire") o.wire = true;
        else if (a == "--no-grid") o.grid = 0;
        else if (a == "--info") info = true;
    }
    rin3d::Scene& s = sceneName.empty() ? doc.cur() : *[&]() { for (auto& x : doc.scenes) if (x->name == sceneName) return x.get(); return &doc.cur(); }();
    if (info || (svgPath.empty() && bmpPath.empty())) {
        std::cout << "scene \"" << s.name << "\" — " << s.objects.size() << " objects\n";
        for (auto& ob : s.objects)
            std::cout << "  " << ob->kind << " \"" << ob->name << "\" faces " << rin3d::mesh(*ob).f.size()
                      << (ob->parentName.empty() ? "" : "  ⊂ " + ob->parentName) << "\n";
    }
    if (!svgPath.empty()) { std::ofstream f(svgPath); f << rin3d::svg(s, o); }
    if (!bmpPath.empty() && !rin3d::writeBmp(s, o, bmpPath)) { std::cerr << "rin3d: cannot write " << bmpPath << "\n"; return 1; }
    return 0;
}
