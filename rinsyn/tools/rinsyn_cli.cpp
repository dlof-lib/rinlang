// rinsyn — أداة سطر الأوامر الرسمية (ويندوز/لينكس/ماك): تلوين، رموز، تشخيص، تصدير.
//   rinsyn ansi|html|json|tokens|symbols|folds|check|bench <file|->  [--legacy] [--no-semantic]
#include "rinsyn/rinsyn.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

static std::string readAll(const char* p) {
    std::ostringstream ss;
    if (std::strcmp(p, "-") == 0) ss << std::cin.rdbuf();
    else { std::ifstream f(p, std::ios::binary); if (!f) { std::fprintf(stderr, "rinsyn: cannot open %s\n", p); std::exit(2); } ss << f.rdbuf(); }
    return ss.str();
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "rinsyn %s — Rin syntax engine\nusage: rinsyn <ansi|html|json|tokens|symbols|folds|check|bench> <file|-> [--legacy] [--no-semantic]\n", rinsyn::version());
        return 2;
    }
    rinsyn::Options o;
    for (int i = 3; i < argc; ++i) { if (!std::strcmp(argv[i], "--legacy")) o.legacyKinds = true; if (!std::strcmp(argv[i], "--no-semantic")) o.semantic = false; }
    std::string cmd = argv[1], src = readAll(argv[2]);
    if (cmd == "ansi") { std::cout << rinsyn::toAnsi(src, o) << "\n"; return 0; }
    if (cmd == "html") { std::cout << rinsyn::toHtml(src, o) << "\n"; return 0; }
    if (cmd == "json") { std::cout << rinsyn::toJson(src, o) << "\n"; return 0; }
    rinsyn::Document d(o); d.setText(src);
    if (cmd == "tokens") {
        for (auto& s : d.spans()) std::printf("%d:%d-%d\t%s\t%s\n", s.line + 1, s.startCol, s.endCol, rinsyn::kindName(s.kind), d.line(s.line).substr(s.startCol, s.endCol - s.startCol).c_str());
        return 0;
    }
    if (cmd == "raw") { for (auto& s : d.rawTokens()) std::printf("%d\t%d\t%d\t%d\n", s.line + 1, s.startCol + 1, s.endCol + 1, (int)s.kind); return 0; }
    if (cmd == "symbols") {
        for (auto& s : d.symbols()) {
            std::printf("%*s%s %s%s  [%d:%d-%d:%d]\n", s.depth * 2, "", rinsyn::symKindName(s.kind), s.name.c_str(), s.detail.empty() ? "" : (" " + s.detail).c_str(), s.rangeStartLine + 1, s.rangeStartCol, s.rangeEndLine + 1, s.rangeEndCol);
        }
        return 0;
    }
    if (cmd == "folds") { for (auto& f : d.folds()) std::printf("%d-%d\n", f.startLine + 1, f.endLine + 1); return 0; }
    if (cmd == "check") {
        int errs = 0;
        for (auto& g : d.diagnostics()) {
            static const char* sv[] = {"error", "warning", "info", "hint"};
            std::printf("%s:%d:%d: %s %s: %s\n", argv[2], g.line + 1, g.startCol + 1, sv[(int)g.severity], g.code.c_str(), g.message.c_str());
            if (g.severity == rinsyn::Severity::Error) ++errs;
        }
        return errs ? 1 : 0;
    }
    if (cmd == "bench") {
        using C = std::chrono::steady_clock;
        auto t0 = C::now(); int N = 20; size_t n = 0;
        for (int i = 0; i < N; ++i) { rinsyn::Document x(o); x.setText(src); n += x.spans().size(); }
        double ms = std::chrono::duration<double, std::milli>(C::now() - t0).count() / N;
        std::printf("%zu bytes, %d lines, %zu spans: %.2f ms/full-pass (%.1f MB/s)\n", src.size(), d.lineCount(), n / N, ms, src.size() / 1e6 / (ms / 1e3));
        return 0;
    }
    std::fprintf(stderr, "unknown command %s\n", cmd.c_str()); return 2;
}
