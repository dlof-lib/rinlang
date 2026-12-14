// rin_indsin_run.cpp — Real Rin Live Preview runner.
//
// This is NOT a mock/simulator. It links directly against RIN's actual
// Lexer -> Parser -> Interpreter -> Indsintime pipeline (the same C++ engine
// the Android app calls over JNI in RinEngine.kt#renderView()) via the flat
// C ABI in indsin/rin_indsin_c_api.h. Every JSON "Fabric" this prints is produced
// by genuinely lexing, parsing, and (for taps) interpreting the .rin source —
// nothing here hand-writes or fakes the layout output.
//
// Usage:
//   rin_indsin_run render <file.rin> [rootWidth]
//       One-shot: parse + layout, print the Fabric JSON, exit.
//
//   rin_indsin_run session <file.rin> [rootWidth]
//       Interactive: keeps a live Indsintime session open (same session API
//       the app's Live Preview uses) and reads commands from stdin:
//         tap <x> <y>      - dispatch a real tap; if the target Strand has
//                            onTap=..., the actual interpreter runs it
//                            (a matching top-level `fun`, or a built-in Warp
//                            op) and the Fabric is genuinely re-laid-out.
//         edit <file.rin>  - re-read the file from disk and hot-diff it into
//                            the running session (Shuttle), keeping Warp state.
//         print            - print the current Fabric JSON again.
//         quit
//
// Build (see README.md next to this file for the full command):
//   g++ -std=c++17 -O2 -o rin_indsin_run rin_indsin_run.cpp indsin/rin_indsin_c_api.cpp \
//       rin_lexer.cpp rin_parser.cpp rin_interpreter.cpp rin_c_api.cpp -I .

#include "indsin/rin_indsin_c_api.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

void printJson(char* json, const char* label) {
    if (!json) { fprintf(stderr, "%s: (null result)\n", label); return; }
    printf("%s\n", json);
    fflush(stdout);
}


// ---- وضع الملخّص (--brief): سطر واحد لكل حدث بدل JSON كامل — مفيد للاختبارات وCI.
// يستخرج نصوص الرسم (op:"text") وحقول handled/changed/error من نفس JSON الذي يعيده المحرّك؛
// لا يُنشئ أي معلومة من عنده.
std::string jsonStringAfter(const std::string& j, const std::string& key, size_t from, size_t& endPos) {
    std::string pat = "\"" + key + "\":\"";
    size_t p = j.find(pat, from);
    if (p == std::string::npos) { endPos = std::string::npos; return ""; }
    p += pat.size();
    std::string out;
    while (p < j.size() && j[p] != '"') {
        if (j[p] == '\\' && p + 1 < j.size()) { out += j[p + 1]; p += 2; continue; }
        out += j[p++];
    }
    endPos = p;
    return out;
}

std::string briefOf(const char* json) {
    if (!json) return "(null)";
    std::string j = json;
    std::string out;
    if (j.find("\"ok\":false") != std::string::npos) {
        size_t e; std::string err = jsonStringAfter(j, "error", 0, e);
        return "ERROR " + err;
    }
    size_t hp = j.find("\"handled\":");
    if (hp != std::string::npos) out += (j.compare(hp + 10, 4, "true") == 0) ? "handled " : "unhandled ";
    size_t cp = j.find("\"changed\":[");
    if (cp != std::string::npos) {
        size_t ce = j.find(']', cp);
        out += "changed=" + j.substr(cp + 10, ce - cp - 9) + " ";
    }
    size_t ep = j.find("\"error\":\"");
    if (ep != std::string::npos) { size_t e; out += "error=" + jsonStringAfter(j, "error", ep, e) + " "; }
    size_t ap = j.find("\"animating\":true");
    if (ap != std::string::npos) out += "animating ";
    out += "texts=[";
    bool first = true;
    size_t pos = 0;
    while (true) {
        size_t q = j.find("\"op\":\"text\"", pos);
        if (q == std::string::npos) break;
        size_t e;
        std::string t = jsonStringAfter(j, "text", q + 10, e);
        if (e == std::string::npos) break;
        if (!first) out += "|";
        out += t; first = false; pos = e;
    }
    out += "]";
    return out;
}

void emit(char* json, const char* label, bool brief) {
    if (brief) { printf("%s: %s\n", label, briefOf(json).c_str()); fflush(stdout); }
    else printJson(json, label);
}

int cmdRender(const std::string& path, int width) {
    std::string src;
    if (!readFile(path, src)) {
        fprintf(stderr, "error: cannot read %s\n", path.c_str());
        return 1;
    }
    char* json = rin_indsin_render_json(src.c_str(), width);
    printJson(json, "render");
    rin_free_string(json);
    return 0;
}

int cmdSession(const std::string& path, int width, bool brief) {
    std::string src;
    if (!readFile(path, src)) {
        fprintf(stderr, "error: cannot read %s\n", path.c_str());
        return 1;
    }

    void* session = rin_indsin_session_create(src.c_str(), width);
    if (!session) {
        fprintf(stderr, "error: could not create Indsintime session\n");
        return 1;
    }

    char* initial = rin_indsin_session_render_json(session);
    emit(initial, "session:init", brief);
    rin_free_string(initial);

    fprintf(stderr,
        "# Live session running against the REAL Rin interpreter.\n"
        "# Commands: tap x y | longpress x y | dbltap x y | hover x y [0|1] | input name text |\n"
        "#           tick [n] | resize w h | scrollto name x y | edit [file] | print |\n"
        "#           outline | audit | stats | vmstats | select <selector> | png <path> | html <path> | quit\n");

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "quit" || cmd == "exit") {
            break;
        } else if (cmd == "print") {
            char* j = rin_indsin_session_render_json(session);
            emit(j, "session:print", brief);
            rin_free_string(j);
        } else if (cmd == "tap") {
            double x = 0, y = 0;
            iss >> x >> y;
            char* j = rin_indsin_session_tap(session, x, y);
            emit(j, "session:tap", brief);
            rin_free_string(j);
        } else if (cmd == "edit") {
            std::string newPath;
            iss >> newPath;
            std::string newSrc;
            if (!readFile(newPath.empty() ? path : newPath, newSrc)) {
                fprintf(stderr, "error: cannot read %s\n", (newPath.empty() ? path : newPath).c_str());
                continue;
            }
            char* j = rin_indsin_session_update_source(session, newSrc.c_str());
            emit(j, "session:edit", brief);
            rin_free_string(j);
        } else if (cmd == "longpress" || cmd == "dbltap") {
            double x = 0, y = 0; iss >> x >> y;
            char* j = (cmd == "longpress") ? rin_indsin_session_long_press(session, x, y)
                                           : rin_indsin_session_double_tap(session, x, y);
            emit(j, cmd == "longpress" ? "session:longpress" : "session:dbltap", brief);
            rin_free_string(j);
        } else if (cmd == "hover") {
            double x = 0, y = 0; int entering = 1; iss >> x >> y;
            if (!(iss >> entering)) entering = 1;
            char* j = rin_indsin_session_hover(session, x, y, entering);
            emit(j, "session:hover", brief);
            rin_free_string(j);
        } else if (cmd == "input") {
            std::string name; iss >> name;
            std::string text; std::getline(iss, text);
            if (!text.empty() && text[0] == ' ') text.erase(0, 1);
            char* j = rin_indsin_session_set_input(session, name.c_str(), text.c_str());
            emit(j, "session:input", brief);
            rin_free_string(j);
        } else if (cmd == "tick") {
            int n = 1; if (!(iss >> n) || n < 1) n = 1;
            if (n > 10000) n = 10000;
            char* j = nullptr;
            for (int i = 0; i < n; ++i) { if (j) rin_free_string(j); j = rin_indsin_session_tick(session); }
            emit(j, "session:tick", brief);
            rin_free_string(j);
        } else if (cmd == "resize") {
            int w = width, h = 0; iss >> w >> h;
            rin_indsin_session_resize(session, w, h);
            char* j = rin_indsin_session_render_json(session);
            emit(j, "session:resize", brief);
            rin_free_string(j);
        } else if (cmd == "scrollto") {
            std::string name; double x = 0, y = 0; iss >> name >> x >> y;
            int done = rin_indsin_scroll_to(session, name.c_str(), x, y);
            printf("session:scrollto: %s\n", done ? "done" : "not-found"); fflush(stdout);
        } else if (cmd == "components") {
            char* j = rin_indsin_components_json();
            printJson(j, "session:components");
            rin_free_string(j);
        } else if (cmd == "vmstats") {
            char* j = rin_indsin_session_vm_stats_json(session);
            printJson(j, "session:vmstats");
            rin_free_string(j);
        } else if (cmd == "outline" || cmd == "audit" || cmd == "stats") {
            char* j = (cmd == "outline") ? rin_indsin_session_outline(session)
                    : (cmd == "audit")   ? rin_indsin_session_audit_json(session)
                                         : rin_indsin_session_stats_json(session);
            printJson(j, ("session:" + cmd).c_str());
            rin_free_string(j);
        } else if (cmd == "select") {
            std::string sel; std::getline(iss, sel);
            if (!sel.empty() && sel[0] == ' ') sel.erase(0, 1);
            char* j = rin_indsin_query_selector_json(session, sel.c_str());
            printJson(j, "session:select");
            rin_free_string(j);
        } else if (cmd == "png") {
            std::string out; iss >> out;
            int ok = rin_indsin_session_export_png(session, out.c_str());
            printf("session:png: %s\n", ok ? "written" : "failed"); fflush(stdout);
        } else if (cmd == "html") {
            std::string out; iss >> out;
            char* h = rin_indsin_session_export_html(session);
            bool ok = false;
            if (h) { std::ofstream f(out, std::ios::binary); if (f) { f << h; ok = true; } rin_free_string(h); }
            printf("session:html: %s\n", ok ? "written" : "failed"); fflush(stdout);
        } else if (!cmd.empty()) {
            fprintf(stderr, "unknown command: %s\n", cmd.c_str());
        }
    }

    rin_indsin_session_free(session);
    return 0;
}

void usage(const char* prog) {
    fprintf(stderr,
        "Rin Live Preview — real engine CLI\n"
        "usage:\n"
        "  %s render  <file.rin> [rootWidth=390]\n"
        "  %s session <file.rin> [rootWidth=390] [--brief] [--vm|--interp]\n",
        prog, prog);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { usage(argv[0]); return 1; }
    std::string mode = argv[1];
    std::string path = argv[2];
    int width = 390;
    bool brief = false;
    for (int i = 3; i < argc; ++i) {
        if (std::string(argv[i]) == "--brief") brief = true;
        else if (std::string(argv[i]) == "--vm") rin_indsin_set_engine_vm(1);      // بايتكود RinVM
        else if (std::string(argv[i]) == "--interp") rin_indsin_set_engine_vm(0);  // المفسّر الشجري
        else width = std::atoi(argv[i]);
    }

    if (mode == "render") return cmdRender(path, width);  // يحترم --vm أيضاً (يُضبط أعلاه قبل الإنشاء)
    if (mode == "session") return cmdSession(path, width, brief);

    usage(argv[0]);
    return 1;
}
