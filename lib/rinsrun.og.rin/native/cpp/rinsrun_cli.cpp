// rinsrun_cli — سطر أوامر لمحرّك rins run (C++17)
//   rinsrun_cli parse <level.rrun>
//   rinsrun_cli run   <level.rrun> [--frames N] [--bot | --jumps a,b,c] [--trace K]
//   rinsrun_cli scene <level.rrun> [--frames N] [--bot | --jumps a,b,c]      (يطبع مشهد .puo لآخر إطار)
//   g++ -std=c++17 -O2 rinsrun_cli.cpp -o rinsrun_cli
//   رمز الخروج: 0 نجاح · 1 أخطاء في المستوى · 2 خطأ استعمال
#include "rinsrun.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace rinsrun;

int main(int argc, char** argv) {
    if (argc < 3) { std::cerr << "usage: rinsrun_cli parse|run|scene <level.rrun> [--frames N] [--bot|--jumps a,b] [--trace K]\n"; return 2; }
    std::string cmd = argv[1], path = argv[2];
    i64 frames = 600; int mode = 0; std::vector<i64> jumps; size_t traceN = 0;
    for (int i = 3; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--frames" && i + 1 < argc) frames = std::stoll(argv[++i]);
        else if (a == "--bot") mode = 1;
        else if (a == "--jumps" && i + 1 < argc) { mode = 2; for (auto& s : split(argv[++i], ',')) if (isint(s)) jumps.push_back(toint(s)); }
        else if (a == "--trace" && i + 1 < argc) traceN = (size_t)std::stoll(argv[++i]);
        else { std::cerr << "unknown option " << a << "\n"; return 2; }
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) { std::cerr << "cannot open " << path << "\n"; return 2; }
    std::stringstream ss; ss << f.rdbuf();
    ParseResult r = parse(ss.str());
    if (!r.ok) { for (auto& e : r.errors) std::cout << e << "\n"; return 1; }
    if (cmd == "parse") { std::cout << dump(r.level) << "\n"; return 0; }
    std::vector<std::string> trace;
    Game g = run(r.level, frames, mode, jumps, traceN, &trace);
    if (cmd == "run") {
        for (auto& l : trace) std::cout << l << "\n";
        std::cout << summary(g) << "\n";
        return 0;
    }
    if (cmd == "scene") { std::cout << sceneJson(g) << "\n"; return 0; }
    std::cerr << "unknown command " << cmd << "\n";
    return 2;
}
