// ============================================================================
//  rin — Rin Language Unified CLI (Linux)
// ============================================================================
//  نقطة الدخول الموحّدة لأدوات Rin على لينكس. لا يعيد هذا الملف تنفيذ أي محرك:
//  التشغيل/REPL/الفحص تستخدم نفس محرك المفسّر الحقيقي (rin_lexer/rin_parser/
//  rin_interpreter) المُستخدَم في تطبيق أندرويد، والبناء التنفيذي (`rin build`)
//  يستدعي المترجم الحقيقي rinc (compiler/rinc.cpp) كعملية فرعية — لا يوجد أي
//  محاكاة أو أوامر وهمية هنا: كل أمر إما يعمل فعلياً أو يطبع بوضوح أنه غير مدعوم.
//
//  الأوامر:
//    rin new <name> [--template console]   إنشاء مشروع Rin جديد
//    rin build [file] [-o out] [--release]  بناء تنفيذي أصلي (عبر rinc)
//    rin run [file]                         تشغيل برنامج Rin
//    rin check <file> [--format=plain|short|json|lsp]
//    rin test [dir]                         تشغيل اختبارات .rin و.rint
//    rin fmt <file> [--write]               إعادة محاذاة المسافات البادئة
//    rin clean                              حذف مخرجات ./build
//    rin doctor                             فحص بيئة التطوير الفعلية
//    rin -c "print 1+1;"                    تشغيل كود مباشر
//    rin < file.rin                          قراءة الكود من stdin
//    rin                                     الطرفية التفاعلية
//    rin terminal|repl|shell [خيارات] [ملفات]  الطرفية التفاعلية الكاملة
//    rin --version | -v ، --help | -h
// ============================================================================
#include "rin_version.h"
#include "rin_lexer.h"
#include "rin_filetypes.h"   // امتدادات الأدوار .rint .rinh .rinm .rind (docs/FILE_EXTENSIONS.md)
#include "rin_preproc.h"   // المعالج المسبق: -D -U -I -E --no-preprocess (docs/PREPROCESSOR.md)
#include "rin_shebang.h"
#include "rin_parser.h"
#include "rin_interpreter.h"
#include "rin_disconom.h"   // مترجم Disconom + disconom.lock (rin lib translate|fmt|lock)
#include "rin_bcvm.h"
#include "indsin/rin_indsin_c_api.h"
#include "diagnostics/diagnostic_renderer.h"
#include "diagnostics/source_manager.h"
#include "pkg/cli_pkg.h"
#include "toolchain/rin_toolchain.h"
#include "terminal/rin_terminal.h"
#include "rin_ava_payload.h"
#include "rin_vm.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cstring>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/time.h>
#include <csignal>
#include <sys/wait.h>
#include <dirent.h>
#include <climits>

namespace {

// رقم إصدار موحَّد يأتي من rin_version.h (المصدر الرسمي الوحيد) — كان قبل
// هذا الملف رقماً منفصلاً هنا (0.2.0) اختلف بالصدفة عن macOS/Windows
// (0.1.0/0.1.0) رغم أنها نفس أداة rin CLI. انظر docs/VERSIONING.md.
constexpr const char* kVersion = RIN_VERSION_STRING;

// ---------------------------------------------------------------------------
// أدوات عامة
// ---------------------------------------------------------------------------
std::string readAll(std::istream& in) {
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out = readAll(f);
    return true;
}

bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f << content;
    return true;
}

bool fileExists(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0;
}

bool isDir(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool makeDir(const std::string& path) {
    return ::mkdir(path.c_str(), 0755) == 0 || errno == EEXIST;
}

// مسار مجلّد الملف التنفيذي الحالي (rin نفسه) — يُستخدم لإيجاد rinc بجانبه
// عند تثبيت أدوات Rin معاً في نفس مجلد bin/.
std::string exeDir() {
    char buf[PATH_MAX];
    ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return "";
    buf[n] = '\0';
    std::string full(buf);
    auto pos = full.find_last_of('/');
    return pos == std::string::npos ? "" : full.substr(0, pos);
}

// ينفّذ عملية فرعية وينتظر خروجها، يعيد رمز الخروج (أو -1 إن تعذّر التشغيل).
int runSubprocess(const std::vector<std::string>& args) {
    if (args.empty()) return -1;
    std::vector<char*> cargs;
    cargs.reserve(args.size() + 1);
    for (auto& a : args) cargs.push_back(const_cast<char*>(a.c_str()));
    cargs.push_back(nullptr);

    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(cargs[0], cargs.data());
        std::cerr << "rin: تعذّر تشغيل '" << args[0] << "': " << std::strerror(errno) << "\n";
        _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return -1;
}

// يبحث عن rinc: بجانب rin نفسه أولاً (توزيع مُثبّت)، ثم RIN_HOME/bin، ثم PATH.
std::string findRinc() {
    std::string dir = exeDir();
    if (!dir.empty() && fileExists(dir + "/rinc")) return dir + "/rinc";
    const char* home = std::getenv("RIN_HOME");
    if (home && fileExists(std::string(home) + "/bin/rinc")) return std::string(home) + "/bin/rinc";
    return "rinc"; // يعتمد على execvp للبحث في PATH؛ يفشل بوضوح إن لم يوجد
}

// ---------------------------------------------------------------------------
// rin.toml — محلّل بسيط وحقيقي (key = "value" داخل أقسام [section])
// لا يدّعي دعم TOML كاملاً؛ يكفي لما يحتاجه rin فعلياً حالياً.
// ---------------------------------------------------------------------------
struct RinToml {
    std::map<std::string, std::map<std::string, std::string>> sections;

    std::string get(const std::string& section, const std::string& key, const std::string& def = "") const {
        auto s = sections.find(section);
        if (s == sections.end()) return def;
        auto k = s->second.find(key);
        return k == s->second.end() ? def : k->second;
    }
};

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

RinToml parseToml(const std::string& content) {
    RinToml toml;
    std::string section = "";
    std::istringstream ss(content);
    std::string line;
    while (std::getline(ss, line)) {
        std::string t = trim(line);
        if (t.empty() || t[0] == '#') continue;
        if (t.front() == '[' && t.back() == ']') {
            section = t.substr(1, t.size() - 2);
            continue;
        }
        auto eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(t.substr(0, eq));
        std::string val = trim(t.substr(eq + 1));
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"') {
            val = val.substr(1, val.size() - 2);
        }
        toml.sections[section][key] = val;
    }
    return toml;
}

// يصعد من المجلد الحالي بحثاً عن rin.toml (جذر مشروع Rin). فارغ إن لم يوجد.
std::string findProjectRoot() {
    char cwd[PATH_MAX];
    if (!getcwd(cwd, sizeof(cwd))) return "";
    std::string dir(cwd);
    for (int i = 0; i < 64 && !dir.empty(); ++i) {
        if (fileExists(dir + "/rin.toml")) return dir;
        auto pos = dir.find_last_of('/');
        if (pos == std::string::npos || pos == 0) break;
        dir = dir.substr(0, pos);
    }
    return "";
}

void printUsage() {
    std::cout <<
        "Rin Language CLI - v" << kVersion << "\n\n"
        "الاستخدام:\n"
        "  rin new <name> [--template console]   إنشاء مشروع Rin جديد\n"
        "  rin explain [E0001] [--ar|--en]        شرح كود خطأ: أسبابه الشائعة وطريقة إصلاحه (بلا كود = فهرس الأكواد)\n"
        "  rin pkg <command> [...]                RinPM: مدير حزم Rin (rin pkg --help)\n"
        "  rin --allow-native file.rin            تفعيل جسر C++ (cpp.*) لهذا التشغيل\n"
        "  rin shebang add|check|seal|verify|remove|show|install   ترويسة #!/bin/rin وعقد التنفيذ #!rin\n"
        "  rin build [file] [-o out] [--release]  بناء تنفيذي أصلي (عبر rinc)\n"
        "  rin run [file] [--import-progress] [--time]  تشغيل برنامج Rin (شريط تحميل لـ @import، --time يعرض زمن التشغيل)\n"
        "  rin check <file> [--format=plain|short|json|lsp]\n"
        "  rin analyze <file>                      semantic analyzer + type checker\n"
        "  rin bytecode <file> [--optimize] [--out file.rbc]  compile/disassemble bytecode\n"
        "  rin vm <file> [--disasm] [--stats]      run on RinVM (real bytecode VM)\n"
        "  rin --vm <file>                         run any program on RinVM\n"
        "  rin toolchain-new <name>                generate a complete toolchain project skeleton\n"
        "  rin app <new|info|check|head|export|inject|bump|changelog|urin|list>  هوية التطبيق/الموقع: اسم وإصدار وأيقونات ووصف وSEO في حاوية واحدة — rin app --help\n"
        "  rin lib <new|check|info|list|run>      مكتبات Rin المقسَّمة (.og.rin: Disconom + .zpp + .rinz) — rin lib --help\n"
        "  rin test [dir]                         تشغيل اختبارات .rin و.rint\n"
        "  rin run|check x.rint|.rinh|.rinm|.rind  امتدادات الأدوار: اختبارات · إعلانات · ماكرو · بيانات (docs/FILE_EXTENSIONS.md)\n"
        "  rin fmt <file> [--write]               إعادة محاذاة المسافات البادئة\n"
        "  rin clean                              حذف مخرجات ./build\n"
        "  rin doctor                             فحص بيئة التطوير\n"
        "  rin -c \"print 1+1;\"                    تشغيل كود مباشر\n"
        "  rin < file.rin                          قراءة الكود من stdin\n"
        "  rin                                     الطرفية التفاعلية (rin terminal --help)\n"
        "  rin terminal [-i file] [-e code] [...]  الطرفية التفاعلية الكاملة (أو rin repl / rin shell)\n"
        "  rin indsin <file.rin> [--width N] [--dump]  تشغيل واجهة indsin داخل الطرفية\n"
        "  rin img <image> [--mode half|braille|shade|ascii] [--width N]  عرض صورة بحروف Unicode في الطرفية\n"
        "  rin --version | -v ، --help | -h\n"
        "  rin [--max-depth=N] [--budget=N] file.rin   حدود وقت التشغيل (docs/runtime.md)\n";
}

// ---------------------------------------------------------------------------
// تشغيل عبر المفسّر (نفس محرك rin_interpreter الحقيقي)
// ---------------------------------------------------------------------------
bool runSource(const std::string& source, const std::string& sourceName, rin::Interpreter& interp,
               bool printOutput = true) {
    try {
        rin::Lexer lexer(source, sourceName);
        auto tokens = lexer.scanTokens();
        rin::Parser parser(tokens, sourceName);
        auto statements = parser.parse();
        interp.setSourceFile(sourceName);
        std::string out = interp.run(statements);
        if (printOutput) std::cout << out;
        // interp.run() catches RinError/ThrowSignal/ReturnSignal internally and appends the
        // rendered diagnostic to `out` instead of rethrowing -- so a runtime failure never
        // reaches the catch clauses below. hadError() is the interpreter's own accessor for
        // exactly this case (see rin_interpreter.h): without checking it, this function
        // reported success for any script that merely parsed, even if it failed at runtime.
        return !interp.hadError();
    } catch (rin::RinError& e) {
        if (e.diagnostic) {
            std::cerr << "\n" << rin::diag::renderPlain(*e.diagnostic, rin::diag::globalSourceManager());
        } else {
            std::cerr << "\n[rin] خطأ في " << sourceName << " عند السطر " << e.line << ": " << e.message << "\n";
        }
        return false;
    } catch (std::exception& e) {
        std::cerr << "\n[rin] خطأ داخلي: " << e.what() << "\n";
        return false;
    }
}

static int checkRoleFile(const std::string& path, const std::string& source, rin::diag::OutputFormat fmt);

int runCheck(const std::string& path, rin::diag::OutputFormat fmt) {
    std::string source;
    if (!readFile(path, source)) {
        std::cerr << "rin check: تعذّر فتح الملف '" << path << "'\n";
        return 2;
    }
    { int rrc = checkRoleFile(path, source, fmt); if (rrc >= 0) return rrc; }   // .rinh/.rinm/.rind
    rin::diag::DiagnosticEngine engine;
    try {
        rin::Lexer lexer(source, path);
        auto tokens = lexer.scanTokens();
        rin::Parser parser(tokens, path);
        parser.parseCollectingDiagnostics(engine);
    } catch (rin::RinError& e) {
        if (e.diagnostic) engine.emit(*e.diagnostic);
    }
    std::cout << rin::diag::renderAll(engine, rin::diag::globalSourceManager(), fmt);
    return engine.hasErrors() ? 1 : 0;
}


// ---------------------------------------------------------------------------
// امتدادات الأدوار الأربعة (docs/FILE_EXTENSIONS.md):  .rint اختبارات · .rinh إعلانات · .rinm ماكرو · .rind بيانات
//   rin check x.rinh|x.rinm|x.rind   فحص الدور (إعلانات فقط / ماكروات فقط / بيانات صرفة) — رمز 1 عند المخالفة
//   rin run   x.rinh|x.rinm|x.rind   فحص + ملخّص (إعلانات الترويسة / ماكروات الملف / طباعة البيانات)
//   rin run   x.rint  ،  rin test    تشغيل الاختبارات (المقدمة تُحقَن تلقائياً)
// ---------------------------------------------------------------------------
static std::string jsonEsc(const std::string& s) {
    std::string o;
    for (char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += c; } else if (c == '\n') o += "\\n"; else o += c; }
    return o;
}

static int reportRoleProblems(const std::string& path, const std::vector<rin::ft::Problem>& probs, rin::diag::OutputFormat fmt) {
    if (fmt == rin::diag::OutputFormat::Json) {
        std::cout << "[";
        for (size_t i = 0; i < probs.size(); ++i)
            std::cout << (i ? "," : "") << "{\"file\":\"" << jsonEsc(path) << "\",\"line\":" << probs[i].line
                      << ",\"severity\":\"error\",\"message\":\"" << jsonEsc(probs[i].message) << "\"}";
        std::cout << "]\n";
    } else {
        for (auto& p : probs) {
            std::cout << path << ":" << p.line << ": error: " << p.message << "\n";
            if (fmt == rin::diag::OutputFormat::Plain && !p.hint.empty()) std::cout << "    hint: " << p.hint << "\n";
        }
    }
    return probs.empty() ? 0 : 1;
}

// يفحص ملفاً من الأدوار .rinh/.rinm/.rind. يعيد -1 لغيرها (فيُكمل الفحص العادي).
static int checkRoleFile(const std::string& path, const std::string& source, rin::diag::OutputFormat fmt) {
    using rin::ft::Role;
    const Role role = rin::ft::roleOf(path);
    std::vector<rin::ft::Problem> probs;
    if (role == Role::Macro) {
        probs = rin::ft::checkMacroText(source);
        if (probs.empty()) {   // ماكروات سليمة الصياغة؟ (define ناقص، endif مفقود…) — يمرّ على المعالج الحقيقي
            rin::pp::Options o;
            auto r = rin::pp::process(source, path, o);
            for (auto& m : r.messages) if (m.isError) probs.push_back({m.line, m.text, ""});
        }
        if (probs.empty() && fmt != rin::diag::OutputFormat::Json) std::cout << path << ": OK (macro file)\n";
        return reportRoleProblems(path, probs, fmt);
    }
    if (role == Role::Header || role == Role::Data) {
        std::vector<rin::StmtPtr> stmts;
        try {
            rin::Lexer lexer(role == Role::Data ? rin::ft::dataWrap(source) : source, path);
            auto tokens = lexer.scanTokens();
            rin::Parser parser(tokens, path);
            stmts = parser.parse();
        } catch (rin::RinError& e) {
            probs.push_back({e.line, e.message, ""});
            return reportRoleProblems(path, probs, fmt);
        }
        probs = role == Role::Header ? rin::ft::checkHeader(stmts) : rin::ft::checkDataStatements(stmts);
        if (probs.empty() && fmt != rin::diag::OutputFormat::Json)
            std::cout << path << ": OK (" << (role == Role::Header ? "header" : "data") << " file)\n";
        return reportRoleProblems(path, probs, fmt);
    }
    return -1;
}

// rin run على .rinh/.rinm/.rind: فحص ثم ملخّص. يعيد -1 لغيرها (.rint يُشغَّل كبرنامج بمقدمته، و.rin كالمعتاد).
static int runRoleFile(const std::string& path, const std::string& source) {
    using rin::ft::Role;
    const Role role = rin::ft::roleOf(path);
    if (role == Role::None || role == Role::Test) return -1;
    int rc = checkRoleFile(path, source, rin::diag::OutputFormat::Plain);
    if (rc != 0) return rc;
    if (role == Role::Data) {   // بيانات صرفة مُتحقَّق منها: آمن تقييمها وطباعتها
        rin::Interpreter interp;
        return runSource(rin::ft::dataWrap(source) + "print " + rin::ft::kDataVar + ";\n", path, interp) ? 0 : 1;
    }
    if (role == Role::Header) {
        rin::Lexer lexer(source, path);
        auto tokens = lexer.scanTokens();
        rin::Parser parser(tokens, path);
        auto stmts = parser.parse();
        for (auto& st : stmts) {
            if (!st) continue;
            std::string kind, name;
            if (auto f = std::dynamic_pointer_cast<rin::FunctionStmt>(st)) { kind = "fun"; name = f->name; }
            else if (auto c = std::dynamic_pointer_cast<rin::ClassStmt>(st)) { kind = c->isStruct ? "struct" : "class"; name = c->name; }
            else if (auto e = std::dynamic_pointer_cast<rin::EnumStmt>(st)) { kind = "enum"; name = e->name; }
            else if (auto l = std::dynamic_pointer_cast<rin::LetStmt>(st)) { kind = "let"; name = l->name; }
            else if (auto t = std::dynamic_pointer_cast<rin::TextStmt>(st)) { kind = "text"; name = t->name; }
            else if (st->stmtKind == rin::StmtKind::ImportStmt || st->stmtKind == rin::StmtKind::ImportSelectedStmt) { kind = "import"; }
            else continue;
            std::cout << "  " << kind << (name.empty() ? "" : " " + name) << "\n";
        }
    }
    return 0;
}

// REPL التفاعلي = الطرفية الكاملة (terminal/rin_terminal.cpp): تحرير سطر حقيقي، تاريخ دائم، إكمال Tab،
// تلوين صيغة، أسطر متتابعة، وحالة جلسة تبقى بين الأوامر. (كان هنا سابقاً حلقة getline من سطر واحد.)
int runRepl() {
    rin::terminal::Options o;
    o.version = kVersion;
    return rin::terminal::run(o);
}

// ---------------------------------------------------------------------------
// rin new <name>
// ---------------------------------------------------------------------------
int cmdNew(const std::string& name) {
    if (name.empty()) {
        std::cerr << "rin new: يلزم اسم المشروع. مثال: rin new hello\n";
        return 2;
    }
    if (fileExists(name)) {
        std::cerr << "rin new: المسار '" << name << "' موجود مسبقاً\n";
        return 1;
    }
    if (!makeDir(name) || !makeDir(name + "/src") || !makeDir(name + "/tests") || !makeDir(name + "/assets")) {
        std::cerr << "rin new: تعذّر إنشاء بنية المشروع\n";
        return 1;
    }
    std::ostringstream toml;
    toml << "[package]\n"
         << "name = \"" << name << "\"\n"
         << "version = \"0.1.0\"\n"
         << "edition = \"2026\"\n\n"
         << "[dependencies]\n";
    writeFile(name + "/rin.toml", toml.str());

    writeFile(name + "/src/main.rin",
        "// نقطة الدخول - " + name + "\n"
        "print \"Hello from Rin!\";\n");

    writeFile(name + "/tests/basic.rin",
        "// اختبار أساسي: ينجح إن لم يُطلق أي خطأ أثناء التنفيذ.\n"
        "let x = 2 + 2;\n"
        "if (x != 4) { print \"FAIL: 2+2 != 4\"; } else { print \"OK\"; }\n");

    writeFile(name + "/README.md",
        "# " + name + "\n\nمشروع Rin.\n\n```\nrin build\n./" + name + "\nrin run\nrin test\n```\n");

    std::cout << "تم إنشاء مشروع Rin: " << name << "/\n"
              << "  " << name << "/rin.toml\n"
              << "  " << name << "/src/main.rin\n"
              << "  " << name << "/tests/basic.rin\n"
              << "  " << name << "/README.md\n\n"
              << "التالي:\n  cd " << name << " && rin build && ./" << name << "\n";
    return 0;
}

// ---------------------------------------------------------------------------
// rin build [file] [-o out] [--release]
// ---------------------------------------------------------------------------
int cmdBuild(const std::vector<std::string>& args) {
    std::string file, out;
    bool release = false;
    std::string root = findProjectRoot();
    std::string projName;
    if (!root.empty()) {
        std::string tomlSrc;
        readFile(root + "/rin.toml", tomlSrc);
        RinToml toml = parseToml(tomlSrc);
        projName = toml.get("package", "name", "app");
        file = root + "/src/main.rin";
    }

    for (size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "-o" && i + 1 < args.size()) { out = args[++i]; }
        else if (args[i] == "--release") { release = true; }
        else if (args[i] == "--debug") { release = false; }
        else if (!args[i].empty() && args[i][0] != '-') { file = args[i]; }
    }

    if (file.empty()) {
        std::cerr << "rin build: لا يوجد ملف مصدر. حدّده أو شغّل داخل مشروع (يحتوي rin.toml)\n";
        return 2;
    }
    if (!fileExists(file)) {
        std::cerr << "rin build: الملف غير موجود: " << file << "\n";
        return 2;
    }

    std::string buildDir = root.empty() ? "build" : root + "/build";
    makeDir(buildDir);
    if (out.empty()) {
        out = buildDir + "/" + (!projName.empty() ? projName : "a.out");
    }

    std::string rinc = findRinc();
    std::vector<std::string> cmd = {rinc, file, "-o", out};
    (void)release; // rinc الحالي لا يميّز release/debug بعد؛ محجوز للتوسعة القادمة دون كسر الواجهة

    std::cout << "[rin build] " << rinc << " " << file << " -o " << out << "\n";
    auto buildT0 = std::chrono::steady_clock::now();
    int rc = runSubprocess(cmd);
    double buildSecs = std::chrono::duration<double>(std::chrono::steady_clock::now() - buildT0).count();
    if (rc == 127 || rc == -1) {
        std::cerr << "rin build: تعذّر إيجاد/تشغيل rinc. تأكد من تثبيته بجانب rin أو في PATH\n";
        return 1;
    }
    {
        // ملخّص Task::Build: الأمر الفرعي (rinc) يكتب في نفس الطرفية فلا يصلح مؤشر حي هنا؛
        // نعرض النتيجة الحقيقية: الزمن المقاس وحجم الناتج الفعلي.
        std::string text = out;
        struct stat st{};
        if (rc == 0 && ::stat(out.c_str(), &st) == 0) text += "  \xC2\xB7  " + rin::loaderui::formatBytes(static_cast<unsigned long long>(st.st_size));
        if (rc != 0) text = "rinc exit " + std::to_string(rc);
        rin::loaderui::report(std::cout, rin::loaderui::profileFor(rin::loaderui::Task::Build), rc == 0, text, buildSecs);
    }
    return rc;
}

// ---------------------------------------------------------------------------
// مكتبات Rin المقسَّمة (<name>.og.rin/ : Disconom + .zpp + .rinz + native/) — docs/split-libraries.md
//   rin lib new <name> [--dir D] [--xml] [--native] [--version V] [--author A] [--desc T]
//   rin lib check <name|dir>     rin lib info <name|dir>     rin lib list [dir]     rin lib run <name|dir>
// ---------------------------------------------------------------------------
// ملف .rinz داخل مكتبة: يُشغَّل وحده بعد ربط أجزاء مكتبته (لا يُنفَّذ مرتين). يُعيد بادئة @import على نفس السطر الأول.
static std::string rinzPrelude(const std::string& file, rin::Interpreter& interp) {
    if (file.size() < 5 || file.compare(file.size() - 5, 5, ".rinz") != 0) return "";
    char buf[PATH_MAX];
    if (!realpath(file.c_str(), buf)) return "";
    std::string dir = buf;
    for (int i = 0; i < 16; ++i) {
        size_t k = dir.find_last_of('/');
        if (k == std::string::npos || k == 0) break;
        dir = dir.substr(0, k);
        struct stat st;
        if (stat((dir + "/disconom.json").c_str(), &st) == 0 || stat((dir + "/disconom.xml").c_str(), &st) == 0 || stat((dir + "/disconom.toml").c_str(), &st) == 0) {
            interp.setSkipLibraryRun(true);
            return "@import \"" + dir + "\"; ";
        }
    }
    return "";
}

static bool resolveLibArg(const std::string& arg, rin::libdir::PackageRef& ref) {
    rin::Interpreter probe;
    if (probe.resolvePackage(arg, ref)) return true;
    std::string root;   // مجلد صريح بلا لاحقة .og.rin وبلا Disconom (يُقبل لـ check/info)
    std::error_code ec;
    if (std::filesystem::is_directory(arg, ec)) { ref.kind = rin::libdir::PackageKind::Library; ref.root = arg; return true; }
    return false;
}


// ---------------------------------------------------------------------------
// Disconom: المترجم (translate/fmt)، ملف القفل (lock)، السكربتات (scripts/script)
// ---------------------------------------------------------------------------
namespace ds = rin::disconom;

static bool isRegularFile(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode); }

// arg = ملف مانيفست، أو مجلد مكتبة (يُبحث فيه عن disconom.json|xml|toml ثم rin.toml ثم package.json)، أو اسم مكتبة في lib/.
static bool findManifestFile(const std::string& arg, std::string& path, ds::Fmt& fmt, std::string& text, std::string& err) {
    std::string dir;
    if (isRegularFile(arg)) path = arg;
    else {
        if (isDir(arg)) dir = arg;
        else { rin::libdir::PackageRef ref; if (resolveLibArg(arg, ref) && ref.kind == rin::libdir::PackageKind::Library) dir = ref.root; }
        if (dir.empty()) { err = "لم أجد ملفاً ولا مجلد مكتبة باسم '" + arg + "'"; return false; }
        for (const char* f : {"disconom.json", "disconom.xml", "disconom.toml", "rin.toml", "package.json"})
            if (isRegularFile(dir + "/" + f)) { path = dir + "/" + f; break; }
        if (path.empty()) { err = "لا يوجد ملف Disconom (disconom.json|xml|toml) في '" + dir + "'"; return false; }
    }
    if (!readFile(path, text)) { err = "تعذّر قراءة '" + path + "'"; return false; }
    return true;
}

static void printDsMessages(const ds::Result& r, bool quiet) {
    for (auto& e : r.errors) std::cerr << "  خطأ: " << e << "\n";
    if (quiet) return;
    for (auto& w : r.warnings) std::cerr << "  تحذير: " << w << "\n";
    for (auto& n : r.notes) std::cerr << "  ملاحظة: " << n << "\n";
}

// rin lib translate <ملف|مجلد|اسم> --to json|xml|toml|rinpm|npm [--from F] [-o OUT] [--write] [--force] [--strict] [--quiet]
// rin lib fmt       <ملف|مجلد|اسم> [--write] [--check]   (إعادة كتابة الوصف بالشكل القانوني بنفس صيغته)
static int cmdDisconomTranslate(const std::vector<std::string>& args, bool isFmt) {
    std::string input, toName, fromName, outFile;
    bool write = false, force = false, strict = false, quiet = false, check = false;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto val = [&](std::string& dst) { if (i + 1 < args.size()) dst = args[++i]; };
        if (a == "--to") val(toName); else if (a == "--from") val(fromName); else if (a == "-o" || a == "--out") val(outFile);
        else if (a == "--write") write = true; else if (a == "--force") force = true; else if (a == "--strict") strict = true;
        else if (a == "--quiet" || a == "-q") quiet = true; else if (a == "--check") check = true;
        else if (!a.empty() && a[0] != '-') input = a;
    }
    const std::string cmd = isFmt ? "fmt" : "translate";
    if (input.empty()) { std::cerr << "rin lib " << cmd << ": يلزم ملف أو مجلد مكتبة\n"; return 2; }
    std::string path, text, err;
    ds::Fmt from = ds::Fmt::Json, to = ds::Fmt::Json;
    if (!findManifestFile(input, path, from, text, err)) { std::cerr << "rin lib " << cmd << ": " << err << "\n"; return 1; }
    if (!fromName.empty()) { if (!ds::parseFmtName(fromName, from)) { std::cerr << "rin lib " << cmd << ": صيغة --from غير معروفة '" << fromName << "' (json|xml|toml|rinpm|npm)\n"; return 2; } }
    else if (!ds::detect(path, text, from)) { std::cerr << "rin lib " << cmd << ": تعذّر تخمين صيغة '" << path << "' — استعمل --from\n"; return 1; }
    if (isFmt) to = from;
    else {
        if (toName.empty()) { std::cerr << "rin lib translate: يلزم --to json|xml|toml|rinpm|npm\n"; return 2; }
        if (!ds::parseFmtName(toName, to)) { std::cerr << "rin lib translate: صيغة --to غير معروفة '" << toName << "' (json|xml|toml|rinpm|npm)\n"; return 2; }
    }
    ds::Result r = ds::translate(text, from, to, strict);
    if (!r.ok) { std::cerr << path << " [" << ds::fmtName(from) << "]\n"; printDsMessages(r, quiet); std::cerr << "FAILED\n"; return 1; }
    if (isFmt && check) {
        bool same = (r.out == text);
        std::cout << path << (same ? "  مُنسَّق" : "  يحتاج إعادة تنسيق (rin lib fmt --write)") << "\n";
        return same ? 0 : 1;
    }
    std::string target = outFile;
    if (target.empty() && write) {
        std::string dir = path.find('/') == std::string::npos ? std::string(".") : path.substr(0, path.find_last_of('/'));
        target = isFmt ? path : dir + "/" + ds::fmtFile(to);
    }
    if (target.empty()) { std::cout << r.out; printDsMessages(r, quiet); return 0; }
    if (!isFmt && target != path && isRegularFile(target) && !force) { std::cerr << "rin lib translate: '" << target << "' موجود — استعمل --force للاستبدال\n"; return 1; }
    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) { std::cerr << "rin lib " << cmd << ": تعذّرت الكتابة في '" << target << "'\n"; return 1; }
    out << r.out; out.close();
    std::cout << (isFmt ? "أُعيدت كتابة " : "كُتب ") << target << "  [" << ds::fmtName(from) << " → " << ds::fmtName(to) << "]\n";
    printDsMessages(r, quiet);
    return 0;
}

// rin lib lock <name|dir> [--check] [-o FILE]  — يولّد/يتحقق من disconom.lock (الإصدارات المحلولة + بصمة sha256 لكل تبعية)
static int cmdDisconomLock(const std::vector<std::string>& args) {
    namespace ld = rin::libdir;
    std::string input, outFile; bool check = false;
    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--check") check = true;
        else if ((args[i] == "-o" || args[i] == "--out") && i + 1 < args.size()) outFile = args[++i];
        else if (!args[i].empty() && args[i][0] != '-') input = args[i];
    }
    if (input.empty()) { std::cerr << "rin lib lock: يلزم اسم مكتبة أو مجلدها\n"; return 2; }
    ld::PackageRef ref;
    if (!resolveLibArg(input, ref) || ref.kind != ld::PackageKind::Library) { std::cerr << "rin lib lock: لم أجد مكتبة (مجلد) باسم '" << input << "'\n"; return 1; }
    ld::Plan plan; std::vector<std::string> errs;
    ld::planLibrary(ld::diskFS(), ref.root, "", plan, errs);
    if (!errs.empty()) { for (auto& e : errs) std::cerr << "  خطأ: " << e << "\n"; return 1; }
    rin::Interpreter in;
    ld::DepGraph g = in.dependencyGraph(ref.root);
    for (auto& cy : g.cycles) std::cerr << "  دورة: " << cy << "\n";
    for (auto& pr : g.problems) std::cerr << "  خطأ: " << pr << "\n";
    if (!g.ok()) { std::cerr << "FAILED — أصلح رسم التبعيات قبل القفل\n"; return 1; }
    for (auto& m : g.missing) std::cerr << "  تحذير: " << m << "\n";
    ds::J lock = ds::buildLock(plan.manifest, g, kVersion, [&](const std::string& root) { return in.libraryFingerprint(root); });
    const std::string lockPath = outFile.empty() ? ref.root + "/" + ld::kLockFile : outFile;
    if (check) {
        std::string old;
        if (!readFile(lockPath, old)) { std::cerr << "rin lib lock --check: لا يوجد " << lockPath << " (شغّل rin lib lock " << input << ")\n"; return 1; }
        ld::J saved; std::string perr;
        if (!ld::parseJson(old, saved, perr)) { std::cerr << "rin lib lock --check: " << lockPath << ": " << perr << "\n"; return 1; }
        auto diffs = ds::compareLock(saved, lock);
        for (auto& d : diffs) std::cout << "  " << d << "\n";
        std::cout << lockPath << (diffs.empty() ? "  محدَّث (OK)" : "  لا يطابق (FAILED) — شغّل rin lib lock لتحديثه") << "\n";
        return diffs.empty() ? 0 : 1;
    }
    std::ofstream out(lockPath, std::ios::binary | std::ios::trunc);
    if (!out) { std::cerr << "rin lib lock: تعذّرت الكتابة في '" << lockPath << "'\n"; return 1; }
    out << ld::dumpJson(lock, 2) << "\n"; out.close();
    size_t n = 0; if (auto* pk = lock.get("packages")) n = pk->a.size();
    std::cout << "كُتب " << lockPath << "  (" << n << " تبعية مقفولة)\n";
    return 0;
}

static std::string shQuote(const std::string& s) { std::string o = "'"; for (char ch : s) { if (ch == '\'') o += "'\\''"; else o += ch; } return o + "'"; }

// rin lib scripts <lib>             يسرد scripts المعلنة في Disconom
// rin lib script  <lib> <name> [--allow-scripts] [-- args…]   يشغّل أمراً منها داخل مجلد المكتبة (يتطلب --allow-scripts صراحةً)
static int cmdDisconomScripts(const std::vector<std::string>& args, bool run) {
    namespace ld = rin::libdir;
    std::string input, name; bool allow = false; std::string extra;
    bool afterDash = false;
    for (size_t i = 1; i < args.size(); ++i) {
        if (afterDash) { extra += " " + shQuote(args[i]); continue; }
        if (args[i] == "--") { afterDash = true; continue; }
        if (args[i] == "--allow-scripts") { allow = true; continue; }
        if (!args[i].empty() && args[i][0] != '-') { if (input.empty()) input = args[i]; else if (name.empty()) name = args[i]; }
    }
    if (input.empty()) { std::cerr << "rin lib " << (run ? "script" : "scripts") << ": يلزم اسم مكتبة أو مجلدها\n"; return 2; }
    ld::PackageRef ref;
    if (!resolveLibArg(input, ref) || ref.kind != ld::PackageKind::Library) { std::cerr << "rin lib script: لم أجد مكتبة (مجلد) باسم '" << input << "'\n"; return 1; }
    ld::Plan plan; std::vector<std::string> errs;
    ld::planLibrary(ld::diskFS(), ref.root, "", plan, errs);
    if (!errs.empty()) { for (auto& e : errs) std::cerr << "  خطأ: " << e << "\n"; return 1; }
    const auto& sc = plan.manifest.scripts;
    if (!run || name.empty()) {
        if (sc.empty()) { std::cout << plan.manifest.name << ": لا توجد scripts في Disconom\n"; return 0; }
        for (auto& kv : sc) std::cout << "  " << kv.first << "  →  " << kv.second << "\n";
        return 0;
    }
    const std::string* cmd = nullptr;
    for (auto& kv : sc) if (kv.first == name) cmd = &kv.second;
    if (!cmd) { std::cerr << "rin lib script: لا يوجد script باسم '" << name << "' (rin lib scripts " << input << ")\n"; return 1; }
    if (!allow) { std::cerr << "rin lib script: '" << name << "' = " << *cmd << "\n  لن يُنفَّذ دون --allow-scripts (الأوامر تأتي من ملف المكتبة، فتأكد أنك تثق بها)\n"; return 1; }
    std::string full = "cd " + shQuote(ref.root) + " && " + *cmd + extra;
    std::cerr << "> " << plan.manifest.name << " " << name << ": " << *cmd << extra << "\n";
    int rc = std::system(full.c_str());
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : 1;
}

// ---------------------------------------------------------------------------
// rin app <new|info|check|head|export|inject|bump|changelog|urin|list> [file.rin] [خيارات]
// واجهة سطر أوامر لهوية التطبيق/الموقع (container.app/site — docs/container_app.md). الملف يحمل الحاوية؛ الأمر يشغّله
// ثم يستدعي دوال container.app* عليه، فلا منطق مكرَّر: كل ما تفعله الدوال من سكربت Rin تفعله من الطرفية.
// ---------------------------------------------------------------------------
std::string appQuote(const std::string& s) { // نص Rin حرفي
    std::string o = "\"";
    for (char c : s) {
        if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t"; else o += c;
    }
    return o + "\"";
}
std::string appDirName(const std::string& path) {
    size_t p = path.find_last_of('/');
    return p == std::string::npos ? std::string(".") : (p == 0 ? std::string("/") : path.substr(0, p));
}
// يشغّل المصدر ويلتقط الناتج (بدل طباعته) كي نقرأ منه أسطراً مخصّصة؛ يعيد true عند النجاح.
bool appRunCaptured(const std::string& source, const std::string& name, std::string& out) {
    try {
        rin::Interpreter interp;
        rin::Lexer lexer(source, name);
        auto tokens = lexer.scanTokens();
        rin::Parser parser(tokens, name);
        auto statements = parser.parse();
        interp.setSourceFile(name);
        out = interp.run(statements);
        return !interp.hadError();
    } catch (rin::RinError& e) {
        if (e.diagnostic) std::cerr << "\n" << rin::diag::renderPlain(*e.diagnostic, rin::diag::globalSourceManager());
        else std::cerr << "\n[rin] خطأ في " << name << " عند السطر " << e.line << ": " << e.message << "\n";
        return false;
    } catch (std::exception& e) { std::cerr << "\n[rin] خطأ داخلي: " << e.what() << "\n"; return false; }
}
// نطاق حاوية الهوية في نص الملف: [begin,end) من سطر الترويسة حتى سطر .end/container.(app|site) ضمناً.
bool appRegion(const std::string& text, const std::string& name, size_t& b, size_t& e) {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos); if (nl == std::string::npos) nl = text.size();
        std::string line = text.substr(pos, nl - pos);
        size_t f = line.find_first_not_of(" \t");
        if (f != std::string::npos && line[f] == '@') {
            std::string t = line.substr(f + 1);
            while (!t.empty() && (t.back() == ' ' || t.back() == '\r' || t.back() == '\t')) t.pop_back();
            bool hit = false;
            for (const char* pre : {"container.app", "container.site"}) {
                std::string P = pre;
                if (t.compare(0, P.size(), P) == 0) { std::string r = t.substr(P.size()); size_t q = r.find_first_not_of(" \t"); if (q != std::string::npos && r[q] == '=') { std::string n = r.substr(q + 1); n.erase(0, n.find_first_not_of(" \t")); if (name.empty() || n == name) hit = true; } }
            }
            for (const char* suf : {".app", ".site"}) {
                std::string S = suf;
                if (t.size() > S.size() && t.compare(t.size() - S.size(), S.size(), S) == 0 && (name.empty() || t.substr(0, t.size() - S.size()) == name) && t.compare(0, 10, "container.") != 0) hit = true;
            }
            if (hit) {
                b = pos; size_t p2 = nl + 1;
                while (p2 < text.size()) {
                    size_t n2 = text.find('\n', p2); if (n2 == std::string::npos) n2 = text.size();
                    std::string l2 = text.substr(p2, n2 - p2); size_t f2 = l2.find_first_not_of(" \t");
                    if (f2 != std::string::npos && l2.compare(f2, 14, ".end/container") == 0) { e = std::min(text.size(), n2 + 1); return true; }
                    p2 = n2 + 1;
                }
                return false;
            }
        }
        pos = nl + 1;
    }
    return false;
}

int cmdApp(const std::vector<std::string>& args) {
    auto usage = []() {
        std::cout <<
            "rin app — هوية التطبيق/الموقع (container.app / container.site) — docs/container_app.md\n\n"
            "  rin app new <name> [--site] [--lang ar] [--dir D]    ينشئ <name>.app.rin بهوية جاهزة للتعبئة\n"
            "  rin app info [file] [--lang L] [--json]              الهوية المكتملة (القيم المشتقة مشمولة)\n"
            "  rin app check [file] [--strict]                      فحص الهوية؛ يخرج 1 عند أخطاء (و--strict عند تحذيرات أيضاً)\n"
            "  rin app head [file] [--lang L] [--embed N] [--assets-url U]   وسوم <head> (title/SEO/أيقونات/OG/JSON-LD)\n"
            "  rin app export [file] --out DIR [--paths /,/docs]    head.html + manifest + robots.txt (+ sitemap + CHANGELOG + لكل لغة)\n"
            "  rin app inject [file] --into page.html [--check]     يحدّث <!-- rin:app-head --> في الصفحة؛ --check يفحص الانجراف فقط (CI)\n"
            "  rin app bump [file] major|minor|patch [--notes T]    يرفع الإصدار في الملف نفسه (+ version_code وسجل releases)\n"
            "  rin app changelog [file]                             سجل الإصدارات markdown\n"
            "  rin app urin [file] [--type ui|html|free]            نص project.og.urin مُولَّداً من الهوية\n"
            "  rin app list [file]                                  حاويات الهوية في الملف\n\n"
            "[file] اختياري: وإلا يُبحث في المجلد الحالي عن *.app.rin ثم app.rin. --name N لاختيار حاوية عند تعدّدها.\n"
            "مجلد الملفات (الأيقونات/icons_dir) = مجلد الملف، أو --dir D.\n";
    };
    if (args.empty() || args[0] == "--help" || args[0] == "-h" || args[0] == "help") { usage(); return args.empty() ? 2 : 0; }
    const std::string sub = args[0];
    static const char* subs[] = {"new", "info", "check", "head", "export", "inject", "bump", "changelog", "urin", "list"};
    bool known = false; for (auto s : subs) if (sub == s) known = true;
    if (!known) { std::cerr << "rin app: أمر غير معروف '" << sub << "' (rin app --help)\n"; return 2; }

    std::string file, name, dirOpt, lang, out, into, paths, notes, assetsUrl, embed, type, part, manifest;
    bool asJson = false, strict = false, checkOnly = false, site = false;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto val = [&](std::string& dst) { if (i + 1 < args.size()) dst = args[++i]; else { std::cerr << "rin app: " << a << " يحتاج قيمة\n"; std::exit(2); } };
        if (a == "--name") val(name); else if (a == "--dir") val(dirOpt); else if (a == "--lang") val(lang); else if (a == "--out") val(out);
        else if (a == "--into") val(into); else if (a == "--paths") val(paths); else if (a == "--notes") val(notes);
        else if (a == "--assets-url") val(assetsUrl); else if (a == "--embed") val(embed); else if (a == "--type") val(type);
        else if (a == "--manifest") val(manifest);
        else if (a == "--json") asJson = true; else if (a == "--strict") strict = true; else if (a == "--check") checkOnly = true; else if (a == "--site") site = true;
        else if (!a.empty() && a[0] == '-') { std::cerr << "rin app: خيار غير معروف '" << a << "'\n"; return 2; }
        else if (sub == "bump" && part.empty() && (a == "major" || a == "minor" || a == "patch")) part = a;
        else if (sub == "new" && name.empty()) name = a;
        else if (file.empty()) file = a;
        else { std::cerr << "rin app: وسيط زائد '" << a << "'\n"; return 2; }
    }

    // ---- new
    if (sub == "new") {
        if (name.empty()) { std::cerr << "rin app new: يلزم اسم. مثال: rin app new piano\n"; return 2; }
        for (char c : name) if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || (static_cast<unsigned char>(c) >= 0x80))) { std::cerr << "rin app new: الاسم يحوي محارف غير صالحة لاسم حاوية\n"; return 2; }
        std::string dir = dirOpt.empty() ? "." : dirOpt;
        if (!isDir(dir) && !makeDir(dir)) { std::cerr << "rin app new: تعذّر إنشاء المجلد '" << dir << "'\n"; return 1; }
        std::string path = (dir == "." ? "" : dir + "/") + name + ".app.rin";
        if (fileExists(path)) { std::cerr << "rin app new: '" << path << "' موجود — لن يُستبدل\n"; return 1; }
        std::string kind = site ? "site" : "app", L = lang.empty() ? "ar" : lang;
        std::string body =
            "// هوية " + std::string(site ? "الموقع" : "التطبيق") + " " + name + " — مصدر الحقيقة الوحيد للاسم والإصدار والأيقونات والوصف وSEO.\n"
            "// rin app check " + name + ".app.rin   ·   rin app head   ·   rin app inject --into index.html   (docs/container_app.md)\n"
            "@container." + kind + "=" + name + "\n"
            "    let name = " + appQuote(name) + ";\n"
            "    let id = \"com.example." + name + "\";\n"
            "    let version = \"0.1.0\";\n"
            "    let channel = \"dev\";\n"
            "    let lang = " + appQuote(L) + ";\n"
            "    let homepage = \"https://example.com/\";\n"
            "    let description = \"وصف قصير يشرح ما يفعله " + std::string(site ? "الموقع" : "التطبيق") + ".\";\n"
            "    let icons_dir = \"icons\";          // يُمسَح تلقائياً: icon_192.png / icon_512.png ... (الأحجام من ترويسة PNG)\n"
            "    let seo = {keywords: []};\n"
            "    // let locales = {en: {name: \"...\", description: \"...\", url: \"https://example.com/en/\"}};\n"
            "    // let releases = [{version: \"0.1.0\", date: \"" + std::string("2026-01-01") + "\", notes: [\"الإصدار الأول\"]}];\n"
            ".end/container." + kind + "\n";
        if (!writeFile(path, body)) { std::cerr << "rin app new: تعذّرت الكتابة إلى '" << path << "'\n"; return 1; }
        std::cout << "تم إنشاء " << path << "\n";
        return 0;
    }

    // ---- حلّ الملف
    if (file.empty()) {
        std::vector<std::string> cands;
        if (DIR* d = opendir(".")) {
            while (dirent* e = readdir(d)) { std::string n = e->d_name; if (n.size() > 8 && n.compare(n.size() - 8, 8, ".app.rin") == 0) cands.push_back(n); }
            closedir(d);
        }
        std::sort(cands.begin(), cands.end());
        if (cands.size() == 1) file = cands[0];
        else if (cands.size() > 1) { std::cerr << "rin app " << sub << ": عدة ملفات *.app.rin — حدّد واحداً:"; for (auto& c : cands) std::cerr << " " << c; std::cerr << "\n"; return 2; }
        else if (fileExists("app.rin")) file = "app.rin";
        else { std::cerr << "rin app " << sub << ": لا يوجد ملف هوية (*.app.rin أو app.rin). أنشئ واحداً: rin app new <name>\n"; return 2; }
    }
    std::string source;
    if (!readFile(file, source)) { std::cerr << "rin app " << sub << ": تعذّر فتح '" << file << "'\n"; return 2; }
    std::string dir = dirOpt.empty() ? appDirName(file) : dirOpt;

    // خيارات مشتركة كقاموس Rin
    auto opts = [&](bool withLang) {
        std::string o = "{dir: " + appQuote(dir);
        if (withLang && !lang.empty()) o += ", lang: " + appQuote(lang);
        if (!assetsUrl.empty()) o += ", assets_url: " + appQuote(assetsUrl);
        if (!embed.empty()) o += ", embed: " + embed;
        if (!manifest.empty()) o += ", manifest: " + appQuote(manifest);
        return o;
    };
    std::string tail = "\nlet __app = container.appPick(" + appQuote(name) + ");\n";
    std::string o = opts(true);
    if (sub == "list") {
        tail = "\nfor (let a in container.appList()) { print a[\"name\"] + \"  [\" + a[\"kind\"] + \"]  \" + a[\"version\"] + \"  \" + a[\"title\"] + \"  \" + a[\"id\"]; }\n";
    } else if (sub == "info") {
        if (asJson) tail += "print jsonEncode(container.appInfo(__app, " + o + "}));\n";
        else tail +=
            "let __i = container.appInfo(__app, " + o + "});\n"
            "print \"الاسم:      \" + __i[\"name\"] + \"  (\" + __i[\"short_name\"] + \")\";\n"
            "print \"النوع:      \" + __i[\"kind\"] + \"   المعرّف: \" + __i[\"id\"];\n"
            "print \"الإصدار:    \" + __i[\"version\"] + \"  (build \" + str(__i[\"version_code\"]) + \")  قناة: \" + __i[\"channel\"];\n"
            "print \"اللغة:      \" + __i[\"lang\"] + \"  اتجاه: \" + __i[\"dir\"];\n"
            "print \"الوصف:      \" + __i[\"short_description\"];\n"
            "print \"الأيقونات:  \" + str(len(__i[\"icons\"])) + \"   اللغات: \" + str(len(keys(__i[\"locales\"]))) + \"   الإصدارات المسجّلة: \" + str(len(__i[\"releases\"]));\n"
            "print \"عنوان SEO:  \" + __i[\"seo\"][\"title\"];\n"
            "print \"canonical:  \" + __i[\"seo\"][\"canonical\"];\n";
    } else if (sub == "check") {
        tail +=
            "let __iss = container.appValidate(__app, {dir: " + appQuote(dir) + "});\n"
            "let __e = 0; let __w = 0; let __n = 0;\n"
            "for (let x in __iss) {\n"
            "    print x[\"level\"] + \"  \" + x[\"code\"] + \"  [\" + x[\"field\"] + \"]  \" + x[\"message\"];\n"
            "    if (x[\"level\"] == \"error\") { __e = __e + 1; } else if (x[\"level\"] == \"warn\") { __w = __w + 1; } else { __n = __n + 1; }\n"
            "}\n"
            "print str(__e) + \" خطأ · \" + str(__w) + \" تحذير · \" + str(__n) + \" ملاحظة\";\n"
            "if (__e > 0) { exit(1); }\n" +
            std::string(strict ? "if (__w > 0) { exit(1); }\n" : "");
    } else if (sub == "head") {
        tail += "print container.appHead(__app, " + o + "});\n";
    } else if (sub == "export") {
        if (out.empty()) { std::cerr << "rin app export: يلزم --out DIR\n"; return 2; }
        std::string ex = o;
        if (!paths.empty()) { ex += ", paths: ["; std::stringstream ps(paths); std::string t; bool first = true; while (std::getline(ps, t, ',')) { if (t.empty()) continue; ex += (first ? "" : ", ") + appQuote(t); first = false; } ex += "]"; }
        tail += "let __r = container.appExport(__app, " + appQuote(out) + ", " + ex + "});\nfor (let f in __r[\"files\"]) { print \"كُتب \" + f; }\n";
    } else if (sub == "inject") {
        if (into.empty()) { std::cerr << "rin app inject: يلزم --into page.html\n"; return 2; }
        std::string io = o; if (checkOnly) io += ", check: true";
        tail += "let __r = container.appInject(__app, " + appQuote(into) + ", " + io + "});\n";
        if (checkOnly) tail += "if (__r[\"in_sync\"]) { print \"متزامنة: \" + __r[\"path\"]; } else { print \"انجراف: \" + __r[\"path\"] + \" لا يطابق الهوية — نفّذ rin app inject\"; exit(1); }\n";
        else tail += "if (__r[\"changed\"]) { print \"حُدّثت (\" + __r[\"mode\"] + \"): \" + __r[\"path\"]; } else { print \"بلا تغيير: \" + __r[\"path\"]; }\n";
    } else if (sub == "changelog") {
        tail += "print container.appChangelog(__app);\n";
    } else if (sub == "urin") {
        tail += "print container.appUrin(__app, {dir: " + appQuote(dir) + (type.empty() ? "" : ", type: " + appQuote(type)) + "});\n";
    } else if (sub == "bump") {
        if (part.empty()) { std::cerr << "rin app bump: حدّد major أو minor أو patch\n"; return 2; }
        std::string bo = notes.empty() ? std::string() : ", {notes: " + appQuote(notes) + "}";
        tail = "\nlet __app = container.appPick(" + appQuote(name) + ");\n"
               "let __old = container.appInfo(__app);\n"
               "let __new = container.appBump(__app, " + appQuote(part) + bo + ");\n"
               "print \"RIN_APP_NAME:\" + __app;\nprint \"RIN_APP_OLD:\" + __old[\"version\"];\nprint \"RIN_APP_NEW:\" + __new;\n"
               "let __after = container.appInfo(__app);\nprint \"RIN_APP_CODE:\" + str(__after[\"version_code\"]);\n"
               "let __rel = __after[\"releases\"];\nif (len(__rel) > 0) { let __last = __rel[len(__rel) - 1]; print \"RIN_APP_DATE:\" + __last[\"date\"]; print \"RIN_APP_CHANNEL:\" + __last[\"channel\"]; }\n";
    }

    std::string result;
    bool ok = appRunCaptured(source + tail, file, result);
    // أول أسطر الناتج هي بنية الحاويات (🪪 container.app = …) — لا تُطبع في الأوامر المقروءة
    std::vector<std::string> lines; { std::stringstream ss(result); std::string l; while (std::getline(ss, l)) lines.push_back(l); }
    auto isNoise = [](const std::string& l) { return l.compare(0, 4, "\xF0\x9F\xAA\xAA") == 0 || l.compare(0, 3, "\xE2\x9C\x85") == 0; }; // 🪪 / ✅
    if (sub != "bump") {
        // محتوى head قد يبدأ بمسافات؛ نحذف فقط ضجيج إنشاء الحاويات من بداية الناتج
        size_t k = 0; while (k < lines.size() && isNoise(lines[k])) ++k;
        for (size_t i = k; i < lines.size(); ++i) std::cout << lines[i] << "\n";
        return ok ? 0 : 1;
    }
    if (!ok) { for (auto& l : lines) if (!isNoise(l)) std::cerr << l << "\n"; return 1; }
    std::string cname, oldV, newV, code, date, channel;
    for (auto& l : lines) {
        auto take = [&](const char* k, std::string& dst) { std::string K = k; if (l.compare(0, K.size(), K) == 0) dst = l.substr(K.size()); };
        take("RIN_APP_NAME:", cname); take("RIN_APP_OLD:", oldV); take("RIN_APP_NEW:", newV); take("RIN_APP_CODE:", code); take("RIN_APP_DATE:", date); take("RIN_APP_CHANNEL:", channel);
    }
    if (newV.empty()) { std::cerr << "rin app bump: تعذّر حساب الإصدار الجديد\n"; return 1; }
    size_t rb = 0, re = 0;
    if (!appRegion(source, cname, rb, re)) { std::cerr << "rin app bump: تعذّر تحديد حاوية '" << cname << "' في '" << file << "' لتحديثها\n"; return 1; }
    std::string region = source.substr(rb, re - rb);
    auto setLet = [&](const std::string& key, const std::string& valueLiteral) -> bool { // يستبدل `let key = …;` داخل النطاق
        size_t p = 0;
        while ((p = region.find("let " + key, p)) != std::string::npos) {
            size_t after = p + 4 + key.size();
            size_t q = region.find_first_not_of(" \t", after);
            bool boundary = after < region.size() && (region[after] == ' ' || region[after] == '\t' || region[after] == '=');
            if (boundary && q != std::string::npos && region[q] == '=' && (p == 0 || region[p - 1] == ' ' || region[p - 1] == '\t' || region[p - 1] == '\n')) {
                size_t semi = region.find(';', q); if (semi == std::string::npos) return false;
                region.replace(q + 1, semi - q - 1, " " + valueLiteral);
                return true;
            }
            p = after;
        }
        return false;
    };
    if (!setLet("version", appQuote(newV))) { std::cerr << "rin app bump: لا يوجد `let version = \"…\";` في الحاوية — أضفه ثم أعد المحاولة\n"; return 1; }
    if (region.find("let version_code") != std::string::npos) setLet("version_code", code);
    if (!notes.empty()) {
        std::string chan = channel.empty() ? "" : ", channel: " + appQuote(channel);
        std::string entry = "{version: " + appQuote(newV) + ", date: " + appQuote(date) + chan + ", notes: [" + appQuote(notes) + "]}";
        size_t lp = std::string::npos;
        for (size_t q = 0; (q = region.find("let releases", q)) != std::string::npos; q += 12) { // تجاهل السطور المعلَّقة
            size_t ls0 = region.rfind('\n', q); ls0 = ls0 == std::string::npos ? 0 : ls0 + 1;
            if (region.substr(ls0, q - ls0).find("//") == std::string::npos) { lp = q; break; }
        }
        size_t br = lp == std::string::npos ? std::string::npos : region.find('[', lp);
        if (br != std::string::npos) region.insert(br + 1, "\n        " + entry + ",");
        else {
            size_t endLine = region.rfind(".end/container");
            size_t ls = region.rfind('\n', endLine == std::string::npos ? region.size() : endLine);
            region.insert(ls == std::string::npos ? 0 : ls + 1, "    let releases = [\n        " + entry + "\n    ];\n");
        }
    }
    std::string updated = source.substr(0, rb) + region + source.substr(re);
    if (!writeFile(file, updated)) { std::cerr << "rin app bump: تعذّرت الكتابة إلى '" << file << "'\n"; return 1; }
    std::cout << oldV << " → " << newV << "  (" << file << ")\n";
    return 0;
}

int cmdLib(const std::vector<std::string>& args) {
    namespace ld = rin::libdir;
    if (args.empty() || args[0] == "--help" || args[0] == "-h") {
        std::cout <<
            "rin lib — الحزم: «مكتبة» (مجلد <name>.og.rin: Disconom + .zpp + .rinz + native/) و«توكن أداة OG» (ملف واحد <rinname>.og.rin)\n"
            "  rin lib new <name> [--dir D] [--xml|--toml] [--native] [--version V] [--author A] [--desc T]   إنشاء مكتبة جديدة\n"
            "  rin lib check <name|dir>   فحص (مكتبة: Disconom + تحليل كل .zpp/.rinz + التبعيات المتعدّية؛ توكن: صياغة) — رمز 1 عند الأخطاء\n"
            "  rin lib info  <name|dir>   وصف الحزمة وترتيب تحميل أجزائها\n"
            "  rin lib kind  <name>       نوع الحزمة: library | tool-token\n"
            "  rin lib list  [dir]        سرد المكتبات (المجلدات) في مجلد (الافتراضي lib)\n"
            "  rin lib tokens [dir]       سرد توكنات الأداة OG (الملفات المفردة + المدمجة في المفسّر)\n"
            "  rin lib packages [dir]     كل الحزم (مكتبات + توكنات)\n"
            "  rin lib graph <name|dir>   رسم التبعيات المتعدّية بترتيب التحميل (يكشف الدورات وعدم توافق الإصدارات)\n"
            "  rin lib fingerprint <name|dir>   بصمة SHA-256 لمحتوى الحزمة\n"
            "  rin lib run   <name|dir>   استيراد المكتبة وتنفيذ ملفات .rinz (أضف --allow-native للكود C++)\n"
            "  rin lib translate <ملف|dir> --to json|xml|toml|rinpm|npm [--from F] [-o OUT|--write] [--strict]   مترجم Disconom بين الصيغ (+ package.json وrin.toml)\n"
            "  rin lib fmt   <ملف|dir> [--write|--check]   إعادة كتابة Disconom بالشكل القانوني بنفس صيغته\n"
            "  rin lib lock  <name|dir> [--check]         توليد/فحص disconom.lock (الإصدارات المحلولة + بصمات sha256)\n"
            "  rin lib scripts <name|dir>                 سرد scripts المعلنة؛ rin lib script <name|dir> <script> --allow-scripts لتشغيل واحد\n"
            "  (ميزات اختيارية: RIN_FEATURES=feat1,feat2 قبل rin run/check)\n";
        return 0;
    }
    const std::string sub = args[0];
    if (sub == "new") {
        ld::ScaffoldOpts o; std::string dir = "lib";
        for (size_t i = 1; i < args.size(); ++i) {
            const std::string& a = args[i];
            auto val = [&](std::string& dst) { if (i + 1 < args.size()) dst = args[++i]; };
            if (a == "--dir") val(dir); else if (a == "--xml") o.xml = true; else if (a == "--toml") o.toml = true; else if (a == "--native") o.native = true;
            else if (a == "--version") val(o.version); else if (a == "--author") val(o.author); else if (a == "--desc") val(o.description);
            else if (a == "--license") val(o.license);
            else if (!a.empty() && a[0] != '-') o.name = a;
        }
        if (o.name.empty()) { std::cerr << "rin lib new: يلزم اسم المكتبة\n"; return 2; }
        std::string root, err; std::vector<std::string> created;
        if (!ld::scaffoldLibrary(dir, o, kVersion, root, created, err)) { std::cerr << "rin lib new: " << err << "\n"; return 1; }
        std::cout << "تم إنشاء مكتبة " << root << "\n";
        for (auto& f : created) std::cout << "  + " << f << "\n";
        return 0;
    }
    if (sub == "translate") return cmdDisconomTranslate(args, false);
    if (sub == "fmt") return cmdDisconomTranslate(args, true);
    if (sub == "lock") return cmdDisconomLock(args);
    if (sub == "scripts") return cmdDisconomScripts(args, false);
    if (sub == "script") return cmdDisconomScripts(args, true);
    if (sub == "list" || sub == "tokens" || sub == "packages") {
        std::string dir = args.size() > 1 ? args[1] : "lib";
        const char* fn = sub == "list" ? "discover" : sub == "tokens" ? "tokens" : "packages";
        rin::Interpreter in;
        std::string src = std::string("for (let l in rinlib.") + fn + "(\"" + dir + "\") { let v = l.version; if (v == nil) { v = \"\"; } " +
            "let d = l.description; if (d == nil) { d = \"\"; } print l.name + \" [\" + l.kind + \"] \" + v + \"  \" + l.root + (d == \"\" ? \"\" : \"  — \" + d); }";
        return runSource(src, "<rin lib " + sub + ">", in) ? 0 : 1;
    }
    if (args.size() < 2) { std::cerr << "rin lib " << sub << ": يلزم اسم الحزمة أو مسارها\n"; return 2; }
    ld::PackageRef ref;
    if (!resolveLibArg(args[1], ref)) { std::cerr << "rin lib " << sub << ": لم أجد مكتبة ولا توكن أداة OG باسم '" << args[1] << "'\n"; return 1; }
    const std::string root = ref.root;
    if (sub == "kind") { std::cout << ld::kindName(ref.kind) << "  (" << ld::kindLabelAr(ref.kind) << ", " << (ref.source.empty() ? "disk" : ref.source) << ")  " << root << "\n"; return 0; }
    if (sub == "fingerprint") {
        rin::Interpreter in; std::string fp = in.libraryFingerprint(root);
        if (fp.empty()) { std::cerr << "rin lib fingerprint: تعذّر حساب البصمة\n"; return 1; }
        std::cout << fp << "  " << root << "\n"; return 0;
    }
    if (sub == "graph") {
        rin::Interpreter in; auto g = in.dependencyGraph(root);
        int i = 1;
        for (auto& n : g.nodes) {
            std::cout << "  " << i++ << ". " << n.name << (n.version.empty() ? "" : " " + n.version) << "  [" << ld::kindName(n.kind) << "]"
                      << (n.range.empty() ? "" : "  يطلب " + n.range) << (n.found ? "" : "  (غير موجودة)") << (n.satisfied ? "" : "  (إصدار غير مطابق)") << "\n";
            for (auto& d : n.deps) std::cout << "       └─ " << d << "\n";
        }
        for (auto& c : g.cycles) std::cout << "  دورة: " << c << "\n";
        for (auto& p : g.problems) std::cout << "  خطأ: " << p << "\n";
        for (auto& m : g.missing) std::cout << "  تحذير: " << m << "\n";
        std::cout << (g.ok() ? "OK" : "FAILED") << "\n";
        return g.ok() ? 0 : 1;
    }
    if (sub == "check") {
        rin::Interpreter in; auto rep = in.checkLibraryDir(root);
        std::cout << root << "  [" << ld::kindName(ref.kind) << "]  " << rep.name << (rep.version.empty() ? "" : " " + rep.version) << "\n";
        for (auto& p : rep.parts) std::cout << "  part  " << p << "\n";
        for (auto& p : rep.runFiles) std::cout << "  run   " << p << "\n";
        if (rep.loadOrder.size() > 1) { std::cout << "  load  "; for (size_t i = 0; i < rep.loadOrder.size(); ++i) std::cout << (i ? " → " : "") << rep.loadOrder[i]; std::cout << "\n"; }
        if (!rep.fingerprint.empty()) std::cout << "  " << rep.fingerprint << "\n";
        for (auto& w : rep.warnings) std::cout << "  تحذير: " << w << "\n";
        for (auto& e : rep.errors) std::cout << "  خطأ: " << e << "\n";
        std::cout << (rep.ok ? "OK" : "FAILED") << "\n";
        return rep.ok ? 0 : 1;
    }
    if (sub == "info") {
        if (ref.kind == ld::PackageKind::ToolToken) {
            std::cout << ref.name << "  [توكن أداة OG]  " << root << "  (" << ref.source << ", " << ref.bytes << " bytes)\n"
                      << "  ملف واحد بلا Disconom — لتحويله إلى مكتبة بإصدار وتبعيات: rin lib new " << ref.name << "\n";
            return 0;
        }
        ld::Plan plan; std::vector<std::string> errs;
        ld::planLibrary(ld::diskFS(), root, "", plan, errs);
        const auto& m = plan.manifest;
        for (size_t i = 2; i < args.size(); ++i) if (args[i] == "--json") {
            std::cout << ld::dumpJson(ds::canonicalJson(m), 2) << "\n";
            return errs.empty() ? 0 : 1;
        }
        std::cout << m.name << " " << m.version << "  [مكتبة]" << (m.isPrivate ? " [خاصة]" : "") << "  (" << plan.root << ")\n";
        if (!m.description.empty()) std::cout << "  " << m.description << "\n";
        std::cout << "  Disconom: " << (plan.hasManifest ? plan.manifestFile : "—") << "   Rin: " << (m.rin.empty() ? "—" : m.rin) << "\n";
        if (!m.license.empty() || !m.authors.empty()) {
            std::cout << "  ";
            if (!m.license.empty()) std::cout << "license " << m.license << "   ";
            for (size_t k = 0; k < m.authors.size(); ++k) std::cout << (k ? ", " : "authors ") << m.authors[k];
            std::cout << "\n";
        }
        for (auto& d : m.dependencies) std::cout << "  dep   " << d.name << " " << d.range << "\n";
        for (auto& d : m.optionalDependencies) std::cout << "  opt   " << d.name << " " << d.range << "\n";
        for (auto& d : m.peerDependencies) std::cout << "  peer  " << d.name << " " << d.range << "\n";
        for (auto& d : m.devDependencies) std::cout << "  dev   " << d.name << " " << d.range << "\n";
        if (!m.features.empty()) {
            auto on = ld::activeFeatures(m);
            for (auto& f : m.features) { std::cout << "  feat  " << f.first << (on.count(f.first) ? " (افتراضية)" : "") << " = ["; for (size_t k = 0; k < f.second.size(); ++k) std::cout << (k ? ", " : "") << f.second[k]; std::cout << "]\n"; }
        }
        for (auto& kv : m.scripts) std::cout << "  script " << kv.first << " → " << kv.second << "\n";
        int i = 1; for (auto& p : plan.parts) std::cout << "  " << i++ << ". part " << p << "\n";
        for (auto& p : plan.runFiles) std::cout << "  " << i++ << ". run  " << p << "\n";
        for (auto& s : m.native.sources) std::cout << "  native " << s << "\n";
        for (auto& e : errs) std::cout << "  خطأ: " << e << "\n";
        return errs.empty() ? 0 : 1;
    }
    if (sub == "run") {
        rin::Interpreter in;
        return runSource("@import \"" + root + "\";", "<rin lib run>", in) ? 0 : 1;
    }
    std::cerr << "rin lib: أمر غير معروف '" << sub << "' (rin lib --help)\n";
    return 2;
}

// ---------------------------------------------------------------------------
// rin run [file]
// ---------------------------------------------------------------------------
int cmdRun(const std::vector<std::string>& args) {
    std::string file;
    bool importProgress = false;
    bool showTime = false;
    for (auto& a : args) {
        if (a == "--import-progress") importProgress = true;
        else if (a == "--time") showTime = true;
        else if (!a.empty() && a[0] != '-') file = a;
    }
    if (file.empty()) {
        std::string root = findProjectRoot();
        if (!root.empty()) file = root + "/src/main.rin";
    }
    if (file.empty()) {
        std::cerr << "rin run: لا يوجد ملف. حدّده أو شغّل داخل مشروع Rin\n";
        return 2;
    }
    std::string source;
    if (!readFile(file, source)) {
        std::cerr << "rin run: تعذّر فتح الملف '" << file << "'\n";
        return 2;
    }
    // ملف واجهة بصيغة الوسوم → مسار indsin (وإلا فشل lexer العادي عند أول `<!--` بخطأ E0011)
    if (rin::terminal::isIndsinTagSource(source)) return rin::terminal::runIndsinCommand({file, "--plain"});
    { int rrc = runRoleFile(file, source); if (rrc >= 0) return rrc; }   // .rinh/.rinm/.rind: فحص + ملخّص
    rin::Interpreter interp;
    rin::stripShebang(source);   // #!/bin/rin قبل البادئة كي لا تُزاح عن بداية الملف
    source = rinzPrelude(file, interp) + source;   // ملف .rinz داخل مكتبة: اربط أجزاءها أولاً
    source = rin::ft::wrapSource(file, source);    // ملف .rint: مقدمة الاختبارات + المُشغِّل
    // --import-progress اختياري تماماً: بدونه السلوك مطابق تماماً لما كان عليه قبل هذه الميزة
    // (لا شريط تحميل، لا أي فرق في الناتج). راجع rin::loaderui في app/src/main/cpp/loader_ui/.
    if (importProgress) interp.setImportUIMode(rin::loaderui::Mode::Verbose);
    auto runT0 = std::chrono::steady_clock::now();
    // Task::Run — مؤشر حيّ مرتبط بالتشغيل الفعلي. يظهر فقط للتشغيلات الأطول من ~0.35s وعلى طرفية حقيقية
    // (stderr tty) والبرنامج صامت، ويختفي عند أي مخرجات/input()، ويعرض الاستيراد الجاري. خارج الطرفية
    // (pipe/ملف/CI)، أو مع --import-progress (شريطه الخاص)، أو حين stdin ليس طرفية: لا يُفعَّل وتبقى
    // المسارات القديمة كما كانت حرفياً (بما فيها طباعة الناتج دفعة واحدة).
    rin::loaderui::RunIndicator::Options runOpts;
    runOpts.hint = "Ctrl-C to stop";
    runOpts.forceInactive = importProgress || !isatty(fileno(stdin));
    rin::loaderui::RunIndicator runInd(std::cerr, rin::loaderui::profileFor(rin::loaderui::Task::Run), file, /*fd=*/2, runOpts);
    const bool liveRun = runInd.active();
    if (liveRun) {
        interp.setStreamSink([&runInd](const std::string& chunk) {
            runInd.emit(chunk, [](const std::string& s) { std::cout << s << std::flush; });
        });
        interp.setImportUISink(runInd.importSink());
        interp.setInputProvider(runInd.inputProvider());
    }
    bool ok = runSource(source, file, interp, /*printOutput=*/!liveRun);
    runInd.stop();
    if (showTime) {
        // Task::Run: ملخّص الزمن الفعلي على stderr (لا يلوّث ناتج البرنامج على stdout).
        rin::loaderui::report(std::cerr, rin::loaderui::profileFor(rin::loaderui::Task::Run), ok,
            file + (ok ? "  finished" : "  failed"),
            std::chrono::duration<double>(std::chrono::steady_clock::now() - runT0).count());
    }
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// rin test [dir]  — يشغّل كل ملفات .rin و.rint تحت tests/ (أو المجلد المُعطى)
// النجاح = تنفيذ بلا استثناء (RinError). لا يوجد بعد إطار assert مخصص في اللغة؛
// هذا سلوك حقيقي (ليس مُصطنعاً) يطابق ما هو متاح فعلياً في المفسّر اليوم.
// ---------------------------------------------------------------------------
int cmdTest(const std::string& dirArg) {
    std::string dir = dirArg;
    if (dir.empty()) {
        std::string root = findProjectRoot();
        dir = root.empty() ? "tests" : root + "/tests";
    }
    if (!isDir(dir)) {
        std::cerr << "rin test: مجلد الاختبارات غير موجود: " << dir << "\n";
        return 2;
    }

    std::vector<std::string> files;
    DIR* d = opendir(dir.c_str());
    if (!d) { std::cerr << "rin test: تعذّر فتح " << dir << "\n"; return 2; }
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string name = ent->d_name;
        if ((name.size() > 4 && name.substr(name.size() - 4) == ".rin") || rin::ft::roleOf(name) == rin::ft::Role::Test) {   // .rin و.rint
            files.push_back(dir + "/" + name);
        }
    }
    closedir(d);
    std::sort(files.begin(), files.end());

    if (files.empty()) {
        std::cout << "rin test: لا توجد ملفات .rin/.rint في " << dir << "\n";
        return 0;
    }

    int passed = 0, failed = 0;
    // مؤشر Task::Test: بما أن الاختبار يعيد توجيه std::cout مؤقتاً لالتقاط ناتجه، نكتب الشريط
    // على دفق مستقل مربوط بالمخرج الحقيقي (fd=1) كي لا يختلط به ولا بالناتج الملتقَط.
    std::ostream real(std::cout.rdbuf());
    rin::loaderui::ProgressBar bar(real, rin::loaderui::profileFor(rin::loaderui::Task::Test), files.size(), /*fd=*/1);
    using Glyph = rin::loaderui::ProgressBar::Glyph;
    std::string failureLogs;   // ناتج الاختبارات الفاشلة: يُطبع بعد إغلاق الشريط (سطر الشريط لا يتحمّل متعدد الأسطر)
    for (auto& f : files) {
        bar.setStatus(f);
        auto t0 = std::chrono::steady_clock::now();
        std::string source;
        if (!readFile(f, source)) {
            ++failed;
            bar.note(Glyph::Fail, "FAIL  " + f + " (تعذّر القراءة)");
            bar.advance();
            continue;
        }
        if (rin::ft::roleOf(f) == rin::ft::Role::Test) {   // .rint: مقدمة الاختبارات + المُشغِّل
            rin::stripShebang(source);
            source = rin::ft::wrapSource(f, source);
        }
        rin::Interpreter interp;
        std::ostringstream captured;
        auto* oldBuf = std::cout.rdbuf(captured.rdbuf());
        auto* oldErr = std::cerr.rdbuf(captured.rdbuf());   // أخطاء التحليل تُلتقط أيضاً فلا تشوّه الشريط
        bool ok = runSource(source, f, interp, /*printOutput=*/true);
        std::cerr.rdbuf(oldErr);
        std::cout.rdbuf(oldBuf);
        std::string took = rin::loaderui::formatDuration(
            std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        if (ok) { ++passed; bar.note(Glyph::Ok, "PASS  " + f + "  (" + took + ")"); }
        else {
            ++failed;
            bar.note(Glyph::Fail, "FAIL  " + f + "  (" + took + ")");
            if (!captured.str().empty()) failureLogs += "\n--- " + f + " ---\n" + captured.str();
        }
        bar.advance();
    }
    bar.finish(failed == 0, std::to_string(passed) + " ناجح، " + std::to_string(failed) + " فاشل، من " +
                            std::to_string(files.size()) + " ملف");
    if (!failureLogs.empty()) std::cout << failureLogs;
    return failed == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------
// rin fmt <file> [--write]
// إعادة محاذاة مسافات بداية الأسطر حسب عمق الأقواس {} فقط (4 مسافات لكل مستوى)
// + إزالة المسافات الزائدة نهاية السطر + دمج الأسطر الفارغة المتتالية إلى سطر واحد.
// يعمل على مستوى السطر (لا يعيد بناء AST) لذا يحافظ حرفياً على التعليقات
// والنصوص الحرفية دون أي فقدان — هذا نطاقه المعلن، وليس Formatter كامل بعد.
// ---------------------------------------------------------------------------
std::string reindent(const std::string& source) {
    std::istringstream ss(source);
    std::string line;
    std::vector<std::string> outLines;
    int depth = 0;
    int blankRun = 0;

    while (std::getline(ss, line)) {
        std::string content = trim(line);
        if (content.empty()) {
            if (blankRun == 0 && !outLines.empty()) outLines.push_back("");
            ++blankRun;
            continue;
        }
        blankRun = 0;

        // اخفض العمق أولاً إن بدأ السطر بـ } واحد أو أكثر
        int leadingClose = 0;
        {
            bool inStr = false;
            for (size_t i = 0; i < content.size(); ++i) {
                char c = content[i];
                if (c == '"' && (i == 0 || content[i - 1] != '\\')) inStr = !inStr;
                if (inStr) continue;
                if (c == '}') { ++leadingClose; }
                else if (!isspace((unsigned char)c)) break;
            }
        }
        int thisDepth = depth - leadingClose;
        if (thisDepth < 0) thisDepth = 0;

        outLines.push_back(std::string(thisDepth * 4, ' ') + content);

        // احسب صافي فتح/إغلاق الأقواس في السطر (متجاهلاً ما داخل النصوص) لتحديث العمق للسطر التالي
        int net = 0;
        bool inStr = false;
        for (size_t i = 0; i < content.size(); ++i) {
            char c = content[i];
            if (c == '"' && (i == 0 || content[i - 1] != '\\')) { inStr = !inStr; continue; }
            if (inStr) continue;
            if (c == '/' && i + 1 < content.size() && content[i + 1] == '/') break; // تعليق سطري
            if (c == '{') ++net;
            else if (c == '}') --net;
        }
        depth += net;
        if (depth < 0) depth = 0;
    }

    std::ostringstream out;
    for (auto& l : outLines) out << l << "\n";
    return out.str();
}

int cmdFmt(const std::vector<std::string>& args) {
    std::string file;
    bool write = false;
    for (auto& a : args) {
        if (a == "--write" || a == "-w") write = true;
        else if (!a.empty() && a[0] != '-') file = a;
    }
    if (file.empty()) {
        std::cerr << "rin fmt: يلزم مسار ملف .rin\n";
        return 2;
    }
    std::string source;
    if (!readFile(file, source)) {
        std::cerr << "rin fmt: تعذّر فتح الملف '" << file << "'\n";
        return 2;
    }
    // تحقّق أولاً أن الملف صالح نحوياً (fmt على ملف به أخطاء نحوية قد يشوّهه)
    rin::diag::DiagnosticEngine engine;
    try {
        rin::Lexer lexer(source, file);
        auto tokens = lexer.scanTokens();
        rin::Parser parser(tokens, file);
        parser.parseCollectingDiagnostics(engine);
    } catch (rin::RinError&) { /* يُبلَّغ عبر engine أدناه إن أمكن */ }
    if (engine.hasErrors()) {
        std::cerr << "rin fmt: الملف يحتوي أخطاء نحوية؛ شغّل rin check أولاً\n";
        std::cerr << rin::diag::renderAll(engine, rin::diag::globalSourceManager(), rin::diag::OutputFormat::Short);
        return 1;
    }

    auto fmtT0 = std::chrono::steady_clock::now();
    std::string formatted = reindent(source);
    {
        // ملخّص Task::Format على stderr كي لا يلوّث الناتج المنسَّق على stdout (rin fmt file > out).
        std::istringstream a(source), b(formatted);
        std::string la, lb;
        unsigned long long total = 0, changed = 0;
        while (true) {
            bool ga = static_cast<bool>(std::getline(a, la)), gb = static_cast<bool>(std::getline(b, lb));
            if (!ga && !gb) break;
            ++total;
            if (!ga || !gb || la != lb) ++changed;
        }
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - fmtT0).count();
        rin::loaderui::report(std::cerr, rin::loaderui::profileFor(rin::loaderui::Task::Format), true,
            file + "  \xC2\xB7  " + std::to_string(changed) + " of " + std::to_string(total) + " lines " + (write ? "reformatted" : "would change"), secs);
    }
    if (write) {
        if (!writeFile(file, formatted)) {
            std::cerr << "rin fmt: تعذّر الكتابة إلى '" << file << "'\n";
            return 1;
        }
        std::cout << "rin fmt: تمت إعادة تنسيق " << file << "\n";
    } else {
        std::cout << formatted;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Rin Toolchain commands: semantic analysis, static typing and bytecode VM.
// These commands share the canonical Lexer/Parser/AST used by the interpreter.
// ---------------------------------------------------------------------------
bool loadAstForToolchain(const std::string& path, std::vector<rin::StmtPtr>& out) {
    std::string source;
    if (!readFile(path, source)) {
        std::cerr << "rin: تعذّر فتح الملف '" << path << "'\n";
        return false;
    }
    try {
        rin::Lexer lexer(source, path);
        auto tokens = lexer.scanTokens();
        rin::Parser parser(tokens, path);
        out = parser.parse();
        return true;
    } catch (rin::RinError& e) {
        if (e.diagnostic) std::cerr << rin::diag::renderPlain(*e.diagnostic, rin::diag::globalSourceManager());
        else std::cerr << "[rin] خطأ عند السطر " << e.line << ": " << e.message << "\n";
        return false;
    }
}

int cmdAnalyze(const std::vector<std::string>& args) {
    if (args.empty()) { std::cerr << "rin analyze: يلزم ملف .rin\n"; return 2; }
    std::vector<rin::StmtPtr> ast;
    if (!loadAstForToolchain(args[0], ast)) return 1;
    rin::toolchain::SemanticAnalyzer semantic;
    rin::toolchain::TypeChecker types;
    rin::loaderui::Spinner spin(std::cout, rin::loaderui::profileFor(rin::loaderui::Task::Check), "semantic + types  " + args[0]);
    auto sr=semantic.analyze(ast);
    auto tr=types.check(ast);
    if (sr.diagnostics.hasErrors() || tr.diagnostics.hasErrors()) spin.fail("issues found");
    else spin.succeed("no issues");
    std::cout << "Rin Toolchain Analysis\n";
    std::cout << "semantic: " << (sr.diagnostics.hasErrors() ? "FAILED" : "OK") << "\n";
    std::cout << sr.diagnostics.renderText();
    std::cout << "types:    " << (tr.diagnostics.hasErrors() ? "FAILED" : "OK") << "\n";
    std::cout << tr.diagnostics.renderText();
    return (sr.diagnostics.hasErrors() || tr.diagnostics.hasErrors()) ? 1 : 0;
}

int cmdBytecode(const std::vector<std::string>& args, bool execute) {
    if (args.empty()) { std::cerr << "rin " << (execute?"vm":"bytecode") << ": يلزم ملف .rin\n"; return 2; }
    std::vector<rin::StmtPtr> ast;
    if (!loadAstForToolchain(args[0], ast)) return 1;
    rin::toolchain::SemanticAnalyzer semantic;
    auto sr=semantic.analyze(ast);
    if (sr.diagnostics.hasErrors()) { std::cerr << sr.diagnostics.renderText(); return 1; }
    rin::toolchain::BytecodeCompiler compiler;
    auto cr=compiler.compile(ast);
    if (!cr.diagnostics.renderText().empty()) std::cerr << cr.diagnostics.renderText();
    if (cr.diagnostics.hasErrors()) return 1;
    bool optimize = std::find(args.begin(), args.end(), "--optimize") != args.end();
    auto outIt = std::find(args.begin(), args.end(), "--out");
    std::string outPath;
    if (outIt != args.end() && std::next(outIt) != args.end()) outPath = *std::next(outIt);
    if (optimize) {
        rin::toolchain::Optimizer opt;
        std::cout << "optimizer: " << opt.optimize(cr.chunk) << " optimization(s)\n";
    }
    if (!execute) {
        if (!outPath.empty()) {
            if (!rin::toolchain::writeBytecode(cr.chunk, outPath)) {
                std::cerr << "rin bytecode: تعذّر كتابة " << outPath << "\n"; return 1;
            }
            std::cout << "bytecode: " << outPath << "\n";
        }
        std::cout << rin::toolchain::BytecodeCompiler::disassemble(cr.chunk); return 0;
    }
    rin::toolchain::BytecodeVM vm;
    auto r=vm.run(cr.chunk);
    std::cout << r.output;
    if (!r.ok) { std::cerr << r.diagnostics.renderText(); return 1; }
    return 0;
}

int cmdToolchainNew(const std::vector<std::string>& args) {
    if (args.empty()) { std::cerr << "rin toolchain-new: يلزم اسم المشروع\n"; return 2; }
    rin::toolchain::DiagnosticBag d;
    rin::toolchain::ProjectOptions o; o.name=args[0];
    if (!rin::toolchain::generateProject(args[0],o,d)) { std::cerr << d.renderText(); return 1; }
    std::cout << "Rin Toolchain: تم إنشاء المشروع " << args[0] << "\n";
    return 0;
}

// ---------------------------------------------------------------------------
// rin clean
// ---------------------------------------------------------------------------
// يعدّ الملفات والبايتات تحت مجلد (بلا اتباع الروابط الرمزية).
void countTree(const std::string& dir, unsigned long long& files, unsigned long long& bytes) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    while (struct dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n == "." || n == "..") continue;
        std::string p = dir + "/" + n;
        struct stat st{};
        if (::lstat(p.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) countTree(p, files, bytes);
        else { ++files; bytes += static_cast<unsigned long long>(st.st_size); }
    }
    closedir(d);
}

int cmdClean() {
    std::string root = findProjectRoot();
    std::string buildDir = root.empty() ? "build" : root + "/build";
    if (!isDir(buildDir)) {
        std::cout << "rin clean: لا يوجد شيء لحذفه (" << buildDir << " غير موجود)\n";
        return 0;
    }
    // الكمية الحقيقية المحذوفة (عدد الملفات والحجم) تُحسب قبل الحذف.
    unsigned long long cleanFiles = 0, cleanBytes = 0;
    countTree(buildDir, cleanFiles, cleanBytes);
    rin::loaderui::Spinner spin(std::cout, rin::loaderui::profileFor(rin::loaderui::Task::Clean), buildDir);
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::string> cmd = {"rm", "-rf", buildDir};
    int rc = runSubprocess(cmd);
    (void)t0;
    if (rc == 0) spin.succeed("removed " + std::to_string(cleanFiles) + " files \xC2\xB7 " + rin::loaderui::formatBytes(cleanBytes));
    else spin.fail("rm failed (exit " + std::to_string(rc) + ")");
    return rc;
}

// ---------------------------------------------------------------------------
// rin doctor — فحص صادق: يُبلغ فقط عمّا تحقق فعلياً، ولا يدّعي جاهزية أي شيء
// لم يُختبر (Android/WASM/إلخ تُعرض بوضوح كـ"غير مُدمَج بعد" في هذا التوزيع).
// ---------------------------------------------------------------------------
bool commandExists(const std::string& name) {
    std::vector<std::string> cmd = {"/bin/sh", "-c", "command -v " + name + " >/dev/null 2>&1"};
    return runSubprocess(cmd) == 0;
}

int cmdDoctor() {
    std::cout << "Rin Doctor — فحص بيئة التطوير\n\n";
    using Glyph = rin::loaderui::ProgressBar::Glyph;
    rin::loaderui::ProgressBar bar(std::cout, rin::loaderui::profileFor(rin::loaderui::Task::Doctor), 5);
    bar.note(Glyph::Ok, std::string("rin CLI  (v") + kVersion + ")");
    bar.advance();

    bar.setStatus("rinc");
    std::string rinc = findRinc();
    bool rincOk = fileExists(rinc) || commandExists("rinc");
    bar.note(rincOk ? Glyph::Ok : Glyph::Fail, std::string("rinc (Native Compiler) — ") + (rincOk ? rinc : "غير موجود في PATH ولا بجانب rin"));
    bar.advance();

    bar.setStatus("cc / gcc / clang");
    bool ccOk = commandExists("cc") || commandExists("gcc") || commandExists("clang");
    bar.note(ccOk ? Glyph::Ok : Glyph::Fail, "مترجم C على النظام (مطلوب لـrinc: cc/gcc/clang)");
    bar.advance();

    const char* home = std::getenv("RIN_HOME");
    bar.note(home ? Glyph::Ok : Glyph::Fail, std::string("RIN_HOME — ") + (home ? home : "غير مضبوط"));
    bar.advance();

    std::string root = findProjectRoot();
    bar.note(!root.empty() ? Glyph::Ok : Glyph::Fail, std::string("مشروع Rin حالي — ") + (root.empty() ? "لا يوجد rin.toml في المسار الحالي" : root));
    bar.advance();
    bar.finish(rincOk && ccOk, rincOk && ccOk ? "environment ready" : "environment incomplete");

    std::cout << "\nما هو مدعوم فعلياً في هذا التوزيع:\n"
              << "  ✓ المفسّر (rin run / REPL)\n"
              << "  ✓ الفحص النحوي (rin check)\n"
              << "  ✓ البناء الأصلي عبر rinc (rin build) — اللغة الإجرائية الأساسية + @container/@container.data\n"
              << "  ✗ container.pipe/api/import/table/doc/object/portal/block/sticker/aukt، Containers.Group، Volume — غير مدعومة بعد في rinc\n"
              << "  ✗ WASM / Android backends من خلال هذا CLI — غير مُدمَجة بعد\n";

    return (rincOk && ccOk) ? 0 : 1;
}

} // namespace


// ---------------------------------------------------------------------------
// rin shebang — أدوات سطر #!/bin/rin  (docs/shebang.md)
//   rin shebang add [--env|--bin] [--args "..."] [--no-chmod] <file...>   يضيف/يستبدل السطر الأول ويجعل الملف قابلاً للتنفيذ
//   rin shebang check <file...>     يفحص: السطر، bit التنفيذ، CRLF، وجود المفسّر المذكور
//   rin shebang show                يعرض السطر الموصى به ومسار هذا المفسّر
//   rin shebang install [--dir D]   يربط D/rin (الافتراضي /usr/local/bin) بهذا المفسّر؛ --bin => /bin
//   rin shebang remove <file...>    يزيل سطر الـ shebang
// ---------------------------------------------------------------------------
static std::string selfExePath() {
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return "rin";
    buf[n] = 0;
    return buf;
}

static bool writeFileAll(const std::string& path, const std::string& data) {
    std::ofstream o(path, std::ios::binary | std::ios::trunc);
    if (!o) return false;
    o << data;
    return static_cast<bool>(o);
}

static std::string validateHeader(const rin::Header& h);
static std::string sealStatus(const std::string& src, const rin::Header& h);

static int cmdShebang(const std::vector<std::string>& a) {
    if (a.empty() || a[0] == "--help" || a[0] == "-h") {
        std::cout <<
            "rin shebang — دعم #!/bin/rin\n"
            "  rin shebang add [--env|--bin] [--args \"...\"] [--no-chmod] <file...>\n"
            "  rin shebang check <file...>\n"
            "  rin shebang seal|verify <file...>   ختم/فحص سلامة الملف (SHA-256)\n"
            "  (add: --d \"timeout=5s\" متكرر لإضافة توجيهات #!rin)\n"
            "  rin shebang remove <file...>\n"
            "  rin shebang show\n"
            "  rin shebang install [--dir D | --bin]\n";
        return a.empty() ? 2 : 0;
    }
    const std::string sub = a[0];
    std::vector<std::string> rest(a.begin() + 1, a.end());

    if (sub == "show") {
        std::cout << "المفسّر الحالي : " << selfExePath() << "\n"
                  << "السطر المحمول  : #!/usr/bin/env rin\n"
                  << "السطر المباشر  : #!/bin/rin   (يلزم: rin shebang install --bin)\n";
        return 0;
    }

    if (sub == "install") {
        std::string dir = "/usr/local/bin";
        for (size_t i = 0; i < rest.size(); ++i) {
            if (rest[i] == "--bin") dir = "/bin";
            else if (rest[i] == "--dir" && i + 1 < rest.size()) dir = rest[++i];
        }
        std::string target = dir + "/rin", self = selfExePath();
        unlink(target.c_str());
        if (symlink(self.c_str(), target.c_str()) != 0) {
            std::cerr << "rin shebang: تعذّر إنشاء " << target << " (" << std::strerror(errno) << ")\n"
                      << "جرّب:  sudo ln -sf " << self << " " << target << "\n";
            return 1;
        }
        std::cout << "تم: " << target << " -> " << self << "\n";
        return 0;
    }

    if (sub == "add") {
        std::string interp = "/usr/bin/env rin", extra;
        bool doChmod = true; std::string dirsAdd;
        std::vector<std::string> files;
        for (size_t i = 0; i < rest.size(); ++i) {
            if (rest[i] == "--env") interp = "/usr/bin/env rin";
            else if (rest[i] == "--bin") interp = "/bin/rin";
            else if (rest[i] == "--args" && i + 1 < rest.size()) extra = rest[++i];
            else if (rest[i] == "--no-chmod") doChmod = false;
            else if (rest[i] == "--d" && i + 1 < rest.size()) dirsAdd += "#!rin " + rest[++i] + "\n";
            else files.push_back(rest[i]);
        }
        if (files.empty()) { std::cerr << "rin shebang add: حدّد ملفاً واحداً على الأقل\n"; return 2; }
        std::string line = "#!" + interp + (extra.empty() ? "" : " " + extra);
        int rc = 0;
        for (auto& f : files) {
            std::string src;
            if (!readFile(f, src)) { std::cerr << "rin shebang: تعذّر فتح '" << f << "'\n"; rc = 2; continue; }
            bool had = rin::hasShebang(src);
            if (had) { size_t e = src.find('\n'); src = (e == std::string::npos) ? "" : src.substr(e + 1); }
            if (!writeFileAll(f, line + "\n" + dirsAdd + src)) { std::cerr << "rin shebang: تعذّرت الكتابة إلى '" << f << "'\n"; rc = 2; continue; }
            if (doChmod) chmod(f.c_str(), 0755);
            std::cout << (had ? "تحديث: " : "إضافة: ") << f << "  ->  " << line << (doChmod ? "  [+x]" : "") << "\n";
        }
        return rc;
    }

    if (sub == "remove") {
        int rc = 0;
        for (auto& f : rest) {
            std::string src;
            if (!readFile(f, src)) { std::cerr << "rin shebang: تعذّر فتح '" << f << "'\n"; rc = 2; continue; }
            if (!rin::hasShebang(src)) { std::cout << "لا يوجد shebang: " << f << "\n"; continue; }
            size_t e = src.find('\n');
            writeFileAll(f, e == std::string::npos ? "" : src.substr(e + 1));
            std::cout << "أُزيل: " << f << "\n";
        }
        return rc;
    }

    if (sub == "seal" || sub == "verify") {
        if (rest.empty()) { std::cerr << "rin shebang " << sub << ": حدّد ملفاً\n"; return 2; }
        int rc = 0;
        for (auto& f : rest) {
            std::string src;
            if (!readFile(f, src)) { std::cerr << f << ": تعذّر الفتح\n"; rc = 2; continue; }
            rin::Header h = rin::parseHeader(src);
            if (!h.present) { std::cerr << f << ": لا يوجد shebang — أضفه أولاً: rin shebang add " << f << "\n"; rc = 2; continue; }
            if (sub == "verify") { std::string st = sealStatus(src, h); std::cout << f << ": " << (st == "ok" ? "ختم سليم" : st == "none" ? "غير مختوم" : "الختم مكسور — عُدِّل الملف") << "\n"; if (st != "ok") rc = 1; continue; }
            // seal: احذف الختم القديم ثم أدرج الجديد في آخر الترويسة
            std::string out; size_t pos = 0;
            while (pos < src.size()) { size_t e = src.find('\n', pos); size_t n = (e == std::string::npos ? src.size() : e + 1) - pos; if (src.compare(pos, 10, "#!rin seal") != 0) out.append(src, pos, n); pos += n; }
            rin::Header h2 = rin::parseHeader(out);
            std::string line = "#!rin seal sha256:" + rin::sealOf(out) + "\n";
            out.insert(h2.endOffset, line);
            if (!writeFileAll(f, out)) { std::cerr << f << ": تعذّرت الكتابة\n"; rc = 2; continue; }
            std::cout << "مختوم: " << f << "  sha256:" << rin::sealOf(out).substr(0, 16) << "…\n";
        }
        return rc;
    }

    if (sub == "check") {
        if (rest.empty()) { std::cerr << "rin shebang check: حدّد ملفاً\n"; return 2; }
        int rc = 0;
        for (auto& f : rest) {
            std::string src, line;
            if (!readFile(f, src)) { std::cerr << f << ": تعذّر الفتح\n"; rc = 2; continue; }
            if (!rin::hasShebang(src, &line)) { std::cout << f << ": لا يوجد shebang\n"; rc = 1; continue; }
            rin::ShebangInfo si = rin::parseShebang(line);
            std::vector<std::string> problems;
            { rin::Header hh = rin::parseHeader(src); std::string ve = validateHeader(hh); if (!ve.empty()) problems.push_back("ترويسة: " + ve); std::string ss = sealStatus(src, hh); if (ss == "BROKEN") problems.push_back("ختم السلامة مكسور"); else if (ss == "ok") std::cout << "  ختم السلامة: سليم\n"; }
            size_t nl = src.find('\n');
            if (nl != std::string::npos && nl > 0 && src[nl - 1] == '\r') problems.push_back("نهايات أسطر CRLF: النواة ستبحث عن مفسّر باسم ينتهي بـ \\r (حوّل الملف إلى LF)");
            struct stat st;
            if (stat(f.c_str(), &st) == 0 && !(st.st_mode & S_IXUSR)) problems.push_back("لا يملك bit التنفيذ (chmod +x " + f + ")");
            if (!si.isRin) problems.push_back("المفسّر '" + si.interpreter + "' ليس rin");
            else if (!si.viaEnv && access(si.interpreter.c_str(), X_OK) != 0) problems.push_back("المسار " + si.interpreter + " غير موجود (rin shebang install" + std::string(si.interpreter == "/bin/rin" ? " --bin" : "") + " أو استعمل #!/usr/bin/env rin)");
            if (si.arg.find("--allow-native") != std::string::npos) problems.push_back("تنبيه: --allow-native في الـ shebang تعمل فقط عند التنفيذ المباشر ./file، وتُتجاهَل مع rin file");
            std::cout << f << ": " << line << (problems.empty() ? "  [سليم]" : "") << "\n";
            for (auto& p : problems) { std::cout << "  - " << p << "\n"; rc = 1; }
        }
        return rc;
    }
    std::cerr << "rin shebang: أمر فرعي غير معروف '" << sub << "' (rin shebang --help)\n";
    return 2;
}

static int realMain(int argc, char** argv);

namespace {
struct MainArgs { int argc; char** argv; int rc; };
void* mainThreadEntry(void* p) {
    auto* a = static_cast<MainArgs*>(p);
    a->rc = realMain(a->argc, a->argv);
    return nullptr;
}
} // namespace

// المفسِّر شجري (tree-walking) وكل استدعاء Rin يستهلك عدة إطارات C++؛ مكدّس العملية الافتراضي (8MB) لا
// يسمح إلا بمئات المستويات. لذا يعمل البرنامج كله على خيط بمكدّس افتراضي ضخم (1GB، ذاكرة افتراضية لا
// تُحجز فعلياً إلا عند الاستخدام) ويُرفع حدّ عمق الاستدعاء من 300 إلى 10000 — فتعمل الدوال التكرارية
// العميقة المشروعة، ويبقى تجاوز الحدّ خطأ Rin عادياً (E0035) لا انهياراً. فشل إنشاء الخيط => تشغيل مباشر.
static long long g_runtimeBudget = 0;
static bool g_depthFlag = false;
// rin vm file.rin [--disasm] [--stats] [args...] : ينفّذ البرنامج على RinVM الحقيقية (آلة بايتكود كاملة).
int cmdRealVM(const std::vector<std::string>& args) {
    std::string file; bool disasm = false, stats = false, noRun = false;
    std::vector<std::string> prog;
    for (auto& a : args) {
        if (a == "--disasm") disasm = true;
        else if (a == "--stats") stats = true;
        else if (a == "--no-run") noRun = true;
        else if (file.empty()) file = a;
        else prog.push_back(a);
    }
    if (file.empty()) { std::cerr << "rin vm: يلزم ملف .rin  [--disasm] [--stats] [--no-run]\n"; return 2; }
    std::string source;
    if (!readFile(file, source)) { std::cerr << "rin vm: تعذّر فتح الملف '" << file << "'\n"; return 2; }
    // ملف واجهة (وسوم أو @view) → مسار indsin نفسه لكن على آلة البايتكود: برنامج البداية ومعالجات الأحداث
    // وقيم الخصائص تُنفَّذ كلها على RinVM (انظر rin_indsin_set_engine_vm).
    if (!disasm && rin::terminal::isIndsinTagSource(source)) {
        rin_indsin_set_engine_vm(1);
        return rin::terminal::runIndsinCommand({file, "--plain"});
    }
    rin::Interpreter interp;
    interp.setEngineVM(true);
    if (g_runtimeBudget > 0) interp.setExecutionBudget(g_runtimeBudget);
    interp.setProgramArgs(prog);
    if (disasm) {
        try {
            rin::Lexer lexer(source, file);
            auto tokens = lexer.scanTokens();
            rin::Parser parser(tokens, file);
            auto ast = parser.parse();
            std::cout << interp.vmDisassembleProgram(ast);
        } catch (rin::RinError& e) { std::cerr << "rin vm: " << e.message << " (السطر " << e.line << ")\n"; return 1;
        } catch (std::exception& e) { std::cerr << "rin vm: " << e.what() << "\n"; return 1; }
        if (noRun) return 0;
    }
    bool ok = noRun ? true : runSource(source, file, interp);
    if (stats) {
        if (auto* st = interp.vmStats())
            std::cerr << "[vm] instructions=" << st->instructions << " calls=" << st->calls
                      << " nestedRuns=" << st->nestedRuns << " compiled=" << st->compiled
                      << " delegated=" << st->delegated << "\n";
    }
    return ok ? 0 : 1;
}

int main(int argc, char** argv) {
    MainArgs args{argc, argv, 0};
    pthread_attr_t attr;
    pthread_t th;
    rin::Interpreter::setDefaultMaxCallDepth(10000);
    if (pthread_attr_init(&attr) == 0 &&
        pthread_attr_setstacksize(&attr, static_cast<size_t>(1) << 30) == 0 &&
        pthread_create(&th, &attr, mainThreadEntry, &args) == 0) {
        pthread_join(th, nullptr);
        return args.rc;
    }
    rin::Interpreter::setDefaultMaxCallDepth(300); // لا خيط كبير => الحدّ الآمن للمكدّس العادي
    return realMain(argc, argv);
}

// حدود وقت التشغيل المرنة (docs/runtime.md §3): تُعطى قبل اسم الملف فقط، فلا تلتبس بوسائط البرنامج.
//   rin --max-depth=N file.rin   حد عمق الاستدعاء (الافتراضي 10000، الأقصى 50000)
//   rin --budget=N    file.rin   سقف عدد العبارات المنفَّذة (حماية من الحلقات اللانهائية؛ 0 = بلا حد)
static bool parseRuntimeLimit(const std::string& a, const char* flag, long long lo, long long hi, long long& out) {
    std::string pre = std::string(flag) + "=";
    if (a.rfind(pre, 0) != 0) return false;
    std::string v = a.substr(pre.size());
    char* end = nullptr;
    long long n = std::strtoll(v.c_str(), &end, 10);
    if (v.empty() || *end != '\0' || n < lo || n > hi) {
        std::cerr << "rin: قيمة غير صالحة للخيار " << flag << " (المسموح " << lo << ".." << hi << ")\n";
        std::exit(2);
    }
    out = n;
    return true;
}

// ---------------------------------------------------------------------------
// صورة RVM (rin_vm): تُنفَّذ إما ببايتكود (آلة toolchain) أو بالمحرّك الكامل مع ملفات الاستيراد الافتراضية
// ---------------------------------------------------------------------------
static int runImageBytes(const std::string& bytes, const std::vector<std::string>& progArgs) {
    rin_vm::Image im; std::string err;
    if (!rin_vm::deserialize(bytes, im, &err)) { std::cerr << "[rin] صورة VM غير صالحة: " << err << "\n"; return 1; }
    if (!im.bytecode.empty()) {
        rin::toolchain::Chunk chunk;
        if (!rin::toolchain::readBytecodeFromMemory(chunk, im.bytecode)) { std::cerr << "[rin] بايتكود الصورة تالف\n"; return 1; }
        rin::toolchain::BytecodeVM vm;
        auto r = vm.run(chunk);
        std::cout << r.output;
        if (!r.ok) { std::cerr << r.diagnostics.renderText(); return 1; }
        return 0;
    }
    rin::Interpreter interp;
    interp.setProgramArgs(progArgs);
    std::unordered_map<std::string, std::string> vf(im.files.begin(), im.files.end());
    interp.setVirtualFiles(std::move(vf));
    return runSource(im.main, im.name, interp) ? 0 : 1;
}


// ---------------------------------------------------------------------------
// ترويسة التنفيذ (#!rin ...) — انظر docs/shebang.md و rin_shebang.h
// ---------------------------------------------------------------------------
static bool isIdent(const std::string& n) {
    if (n.empty() || !(isalpha((unsigned char)n[0]) || n[0] == '_')) return false;
    for (char c : n) if (!(isalnum((unsigned char)c) || c == '_')) return false;
    return true;
}
static bool isIntStr(const std::string& v) { if (v.empty()) return false; size_t i = (v[0] == '-' ? 1 : 0); if (i >= v.size()) return false; for (; i < v.size(); ++i) if (!isdigit((unsigned char)v[i])) return false; return true; }
static bool isFloatStr(const std::string& v) { char* e = nullptr; if (v.empty()) return false; strtod(v.c_str(), &e); return e && *e == 0; }

static bool parseArgDecl(const rin::Directive& d, rin::ArgDecl& a, std::string& err) {
    if (d.args.empty()) { err = "arg: الصيغة  arg name[:type][=default] [\"help\"]"; return false; }
    std::string spec = d.args[0];
    size_t eq = spec.find('=');
    if (eq != std::string::npos) { a.def = spec.substr(eq + 1); a.hasDef = true; spec = spec.substr(0, eq); }
    size_t c = spec.find(':');
    if (c != std::string::npos) { a.type = spec.substr(c + 1); spec = spec.substr(0, c); }
    a.name = spec;
    if (d.args.size() > 1) a.help = d.args[1];
    if (!isIdent(a.name)) { err = "arg: اسم غير صالح '" + a.name + "'"; return false; }
    if (a.type != "int" && a.type != "float" && a.type != "bool" && a.type != "str") { err = "arg " + a.name + ": نوع غير معروف '" + a.type + "' (int|float|bool|str)"; return false; }
    if (a.hasDef) {
        bool ok = a.type == "str" || (a.type == "int" && isIntStr(a.def)) || (a.type == "float" && isFloatStr(a.def)) || (a.type == "bool" && (a.def == "true" || a.def == "false"));
        if (!ok) { err = "arg " + a.name + ": القيمة الافتراضية '" + a.def + "' ليست من نوع " + a.type; return false; }
    }
    return true;
}

// يتحقق من كل التوجيهات؛ يعيد "" إن سليمة وإلا رسالة برقم السطر.
static std::string validateHeader(const rin::Header& h) {
    if (!h.error.empty()) return "سطر " + std::to_string(h.errorLine) + ": " + h.error;
    for (auto& d : h.dirs) {
        std::string e, at = "سطر " + std::to_string(d.line) + ": ";
        const std::string& n = d.name; auto arg0 = [&]() { return d.args.empty() ? std::string() : d.args[0]; };
        if (n == "require") { if (arg0().empty() || !isFloatStr(arg0().substr(0, arg0().find('.', arg0().find('.') == std::string::npos ? 0 : arg0().find('.') + 1)))) e = "require: صيغة الإصدار مثل 1.0 أو 1.2.3"; }
        else if (n == "budget") { if (!isIntStr(arg0()) || arg0()[0] == '-') e = "budget: عدد صحيح موجب"; }
        else if (n == "depth") { if (!isIntStr(arg0()) || std::atoll(arg0().c_str()) < 1 || std::atoll(arg0().c_str()) > 50000) e = "depth: بين 1 و50000"; }
        else if (n == "retry") { if (!isIntStr(arg0()) || std::atoi(arg0().c_str()) < 1 || std::atoi(arg0().c_str()) > 100) e = "retry: بين 1 و100"; }
        else if (n == "engine") { if (arg0() != "vm" && arg0() != "interp") e = "engine: vm أو interp"; }
        else if (n == "timeout") { if (rin::parseDuration(arg0()) <= 0) e = "timeout: مدّة مثل 500ms أو 5s أو 2m"; }
        else if (n == "cwd") { if (arg0() != "script") e = "cwd: القيمة المدعومة script"; }
        else if (n == "env") { if (arg0().find('=') == std::string::npos || arg0()[0] == '=') e = "env: الصيغة  env NAME=VALUE"; }
        else if (n == "needs") { if (arg0() != "native") e = "needs: القيمة المدعومة native"; }
        else if (n == "help") { if (d.args.empty()) e = "help: نص مطلوب"; }
        else if (n == "arg") { rin::ArgDecl a; parseArgDecl(d, a, e); }
        else if (n == "once" || n == "watch") { if (!d.args.empty()) e = n + ": لا يأخذ وسائط"; }
        else if (n == "seal") { if (arg0().compare(0, 7, "sha256:") != 0 || arg0().size() != 71) e = "seal: الصيغة sha256:<64 hex> (أنشئه بـ rin shebang seal)"; }
        else e = "توجيه غير معروف '" + n + "' (require budget depth engine timeout cwd env needs help arg once retry watch seal)";
        if (!e.empty()) return at + e;
    }
    return "";
}

static std::string sealStatus(const std::string& src, const rin::Header& h) {   // "none" | "ok" | "BROKEN"
    for (auto& d : h.dirs) if (d.name == "seal") return ("sha256:" + rin::sealOf(src)) == (d.args.empty() ? "" : d.args[0]) ? "ok" : "BROKEN";
    return "none";
}

static void onTimeoutSignal(int) {
    static const char m[] = "\n[rin] انتهت المهلة (#!rin timeout) — أُوقف البرنامج\n";
    ssize_t r = write(2, m, sizeof(m) - 1); (void)r;
    _exit(124);
}

static std::string rinLit(const rin::ArgDecl& a, const std::string& v) {
    if (a.type == "int" || a.type == "float" || a.type == "bool") return v;
    std::string o = "\"";
    for (char c : v) { if (c == '\\') o += "\\\\"; else if (c == '"') o += "\\\""; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t"; else o += c; }
    return o + "\"";
}

static bool versionAtLeast(const std::string& have, const std::string& need) {
    auto parts = [](const std::string& v) { std::vector<int> r; size_t i = 0; while (i <= v.size()) { size_t e = v.find('.', i); if (e == std::string::npos) e = v.size(); r.push_back(std::atoi(v.substr(i, e - i).c_str())); i = e + 1; } return r; };
    auto a = parts(have), b = parts(need);
    for (size_t i = 0; i < std::max(a.size(), b.size()); ++i) { int x = i < a.size() ? a[i] : 0, y = i < b.size() ? b[i] : 0; if (x != y) return x > y; }
    return true;
}

// مُشرف: watch / retry — يشغّل نفسه ابناً ويراقبه (RIN_SUPERVISED=1 يمنع التداخل).
static int superviseRun(const std::string& scriptPath, bool watch, int retries) {
    std::vector<std::string> av; { std::ifstream f("/proc/self/cmdline", std::ios::binary); std::string c; while (std::getline(f, c, '\0')) av.push_back(c); }
    ::setenv("RIN_SUPERVISED", "1", 1);
    auto mt = [&]() { struct stat st; return stat(scriptPath.c_str(), &st) == 0 ? (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec : 0LL; };
    int attempt = 0;
    for (;;) {
        long long m0 = mt();
        pid_t pid = fork();
        if (pid == 0) { std::vector<char*> cv; for (auto& x : av) cv.push_back(const_cast<char*>(x.c_str())); cv.push_back(nullptr); execv("/proc/self/exe", cv.data()); _exit(127); }
        int st = 0; bool restarted = false;
        for (;;) {
            pid_t r = waitpid(pid, &st, WNOHANG);
            if (r == pid) break;
            if (watch && mt() != m0) { kill(pid, SIGTERM); waitpid(pid, &st, 0); restarted = true; break; }
            usleep(100000);
        }
        if (restarted) { std::cerr << "[rin] تغيّر الملف — إعادة التشغيل\n"; attempt = 0; continue; }
        int code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0);
        if (code == 0 && !watch) return 0;
        if (watch) {
            std::cerr << "[rin] انتهى (" << code << ") — بانتظار تغيّر الملف (watch)…\n";
            while (mt() == m0) usleep(150000);
            std::cerr << "[rin] تغيّر الملف — إعادة التشغيل\n"; attempt = 0; continue;
        }
        if (attempt < retries) { ++attempt; std::cerr << "[rin] فشل (" << code << ") — محاولة " << attempt << "/" << retries << " بعد ثانية\n"; sleep(1); continue; }
        return code;
    }
}

// يطبّق ترويسة الملف قبل التشغيل. يعيد -1 للمتابعة أو رمز خروج. rest = وسائط البرنامج (تُعاد مُصفّاة من الخيارات المعرَّفة).
static int shebangPrepare(const std::string& raw, const std::string& path, std::vector<std::string>& rest, std::string& prelude) {
    rin::Header h = rin::parseHeader(raw);
    if (!h.present || h.dirs.empty()) return -1;
    std::string err = validateHeader(h);
    if (!err.empty()) { std::cerr << "rin: ترويسة غير صالحة في " << path << " — " << err << "\n"; return 2; }
    if (sealStatus(raw, h) == "BROKEN") { std::cerr << "rin: ختم السلامة (#!rin seal) لا يطابق محتوى " << path << " — عُدِّل الملف بعد ختمه. لن يُشغَّل.\n      إن كان التعديل مقصوداً:  rin shebang seal " << path << "\n"; return 126; }
    std::vector<rin::ArgDecl> decls; std::string helpText; double timeoutS = 0; bool watch = false, once = false; int retries = 0;
    for (auto& d : h.dirs) {
        const std::string a0 = d.args.empty() ? "" : d.args[0];
        if (d.name == "require") { if (!versionAtLeast(kVersion, a0)) { std::cerr << "rin: " << path << " يتطلب Rin >= " << a0 << " (الإصدار الحالي " << kVersion << ")\n"; return 3; } }
        else if (d.name == "needs") { const char* n = getenv("RIN_ALLOW_NATIVE"); if (!n || std::string(n) != "1") { std::cerr << "rin: " << path << " يتطلب جسر C++ الأصلي (needs native). شغّله صراحةً:  rin --allow-native " << path << "\n"; return 77; } }
        else if (d.name == "arg") { rin::ArgDecl a; std::string e; parseArgDecl(d, a, e); decls.push_back(a); }
        else if (d.name == "help") helpText = a0;
        else if (d.name == "timeout") timeoutS = rin::parseDuration(a0);
        else if (d.name == "watch") watch = true;
        else if (d.name == "once") once = true;
        else if (d.name == "retry") retries = std::atoi(a0.c_str());
    }
    // ---- الوسائط المعرَّفة → متغيّرات Rin + --help تلقائي ----
    if (!decls.empty() || !helpText.empty()) {
        std::string base = path; size_t k = base.find_last_of('/'); if (k != std::string::npos) base = base.substr(k + 1);
        std::map<std::string, std::string> val; std::vector<std::string> pos; bool endOpts = false;
        for (size_t i = 0; i < rest.size(); ++i) {
            const std::string& t = rest[i];
            if (endOpts || t.size() < 2 || t[0] != '-') { pos.push_back(t); continue; }
            if (t == "--") { endOpts = true; continue; }
            if (t == "-h" || t == "--help") {
                std::cout << "الاستعمال: " << base << " [خيارات] [وسائط]\n";
                if (!helpText.empty()) std::cout << helpText << "\n";
                if (!decls.empty()) std::cout << "\nالخيارات:\n";
                for (auto& a : decls) {
                    std::string lhs = "  --" + a.name + (a.type == "bool" ? "" : " <" + a.type + ">");
                    std::cout << lhs << std::string(lhs.size() < 26 ? 26 - lhs.size() : 2, ' ') << a.help << (a.hasDef ? "  (الافتراضي: " + a.def + ")" : "  (مطلوب)") << "\n";
                }
                std::cout << "  -h, --help              هذه الرسالة\n";
                return 0;
            }
            std::string nm = t.substr(2), v; bool hasV = false; size_t e = nm.find('=');
            if (e != std::string::npos) { v = nm.substr(e + 1); nm = nm.substr(0, e); hasV = true; }
            bool neg = false; rin::ArgDecl* d = nullptr;
            for (auto& a : decls) if (a.name == nm) d = &a;
            if (!d && nm.compare(0, 3, "no-") == 0) for (auto& a : decls) if (a.type == "bool" && a.name == nm.substr(3)) { d = &a; neg = true; }
            if (!d) { std::cerr << "rin: خيار غير معروف '" << t << "' — جرّب --help\n"; return 2; }
            if (d->type == "bool") { if (!hasV) v = neg ? "false" : "true"; }
            else if (!hasV) { if (i + 1 >= rest.size()) { std::cerr << "rin: --" << d->name << " يحتاج قيمة (" << d->type << ")\n"; return 2; } v = rest[++i]; }
            bool ok = d->type == "str" || (d->type == "int" && isIntStr(v)) || (d->type == "float" && isFloatStr(v)) || (d->type == "bool" && (v == "true" || v == "false"));
            if (!ok) { std::cerr << "rin: --" << d->name << ": '" << v << "' ليست من نوع " << d->type << "\n"; return 2; }
            val[d->name] = v;
        }
        for (auto& a : decls) {
            std::string v;
            if (val.count(a.name)) v = val[a.name]; else if (a.hasDef) v = a.def;
            else { std::cerr << "rin: الخيار المطلوب --" << a.name << " غير موجود — جرّب --help\n"; return 2; }
            prelude += "let " + a.name + " = " + rinLit(a, v) + "; ";
        }
        rest = pos;
    }
    // ---- مُشرف (watch/retry) ----
    char rp[PATH_MAX]; std::string real = realpath(path.c_str(), rp) ? rp : path;
    bool supervised = getenv("RIN_SUPERVISED") != nullptr;
    if (!supervised && (watch || retries > 0)) {
        if (once) {
            std::string lp = "/tmp/rin-once-" + rin::sha256Hex(real).substr(0, 16) + ".lock";
            int fd = open(lp.c_str(), O_CREAT | O_RDWR, 0644);
            if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB) != 0) { std::cerr << "rin: " << path << " يعمل بالفعل (#!rin once)\n"; return 75; }
        }
        return superviseRun(path, watch, retries);
    }
    if (once && !supervised) {
        std::string lp = "/tmp/rin-once-" + rin::sha256Hex(real).substr(0, 16) + ".lock";
        int fd = open(lp.c_str(), O_CREAT | O_RDWR, 0644);
        if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB) != 0) { std::cerr << "rin: " << path << " يعمل بالفعل (#!rin once)\n"; return 75; }
    }
    // ---- بيئة التشغيل ----
    for (auto& d : h.dirs) {
        const std::string a0 = d.args.empty() ? "" : d.args[0];
        if (d.name == "env") { size_t e = a0.find('='); ::setenv(a0.substr(0, e).c_str(), a0.substr(e + 1).c_str(), 0); }
        else if (d.name == "engine") { if (a0 == "vm") ::setenv("RIN_ENGINE", "vm", 0); else ::unsetenv("RIN_ENGINE"); }
        else if (d.name == "budget") { if (g_runtimeBudget == 0) g_runtimeBudget = std::atoll(a0.c_str()); }
        else if (d.name == "depth") { if (!g_depthFlag) rin::Interpreter::setDefaultMaxCallDepth(std::atoi(a0.c_str())); }
        else if (d.name == "cwd") { size_t k = real.find_last_of('/'); if (k != std::string::npos && k > 0) { if (chdir(real.substr(0, k).c_str()) != 0) std::cerr << "rin: تعذّر cwd=script\n"; } }
    }
    if (timeoutS > 0) {
        struct sigaction sa; std::memset(&sa, 0, sizeof sa); sa.sa_handler = onTimeoutSignal; sigaction(SIGALRM, &sa, nullptr);
        struct itimerval it; std::memset(&it, 0, sizeof it); it.it_value.tv_sec = (time_t)timeoutS; it.it_value.tv_usec = (suseconds_t)((timeoutS - (time_t)timeoutS) * 1e6);
        setitimer(ITIMER_REAL, &it, nullptr);
    }
    return -1;
}

// ---- المعالج المسبق (rin_preproc.h): -D NAME[=قيمة] · -U NAME · -I dir · -E (اطبع الناتج فقط) · --no-preprocess ----
static bool g_ppOnly = false;
static void ppOption(char kind, const std::string& v) {
    auto& o = rin::pp::global().opts;
    if (kind == 'D') { size_t q = v.find('='); if (q == std::string::npos) o.defines[v] = "1"; else o.defines[v.substr(0, q)] = v.substr(q + 1); }
    else if (kind == 'U') { o.defines.erase(v); o.undefs.push_back(v); }
    else o.includeDirs.push_back(v);
}

static int realMain(int argc, char** argv) {
    // RIN_AVA: إن كان هذا الملف التنفيذي ناتجاً عن rin_ava (برنامج Rin مُلحَق في نهايته) فشغّله
    // مباشرة، وكل وسائط سطر الأوامر تذهب للبرنامج كما هي (دون تفسير خيارات rin).
    // الحمولة نوعان: مصدر ← المفسّر (rin_interpreter.cpp)، أو بايتكود ← آلة toolchain/BytecodeVM.
    // الملف التنفيذي العادي لا يحمل المقطع الختامي فيتجاوز هذا الفرع دون أي تغيير في السلوك.
    {
        rin_ava::Payload pl;
        if (rin_ava::readSelfPayloadEx(argc > 0 ? argv[0] : nullptr, pl)) {
            if (pl.kind == rin_ava::kKindBytecode) {
                rin::toolchain::Chunk chunk;
                if (!rin::toolchain::readBytecodeFromMemory(chunk, pl.data)) {
                    std::cerr << "[rin_ava] بايتكود مُضمَّن تالف: " << pl.name << "\n";
                    return 1;
                }
                rin::toolchain::BytecodeVM vm;
                auto r = vm.run(chunk);
                std::cout << r.output;
                if (!r.ok) { std::cerr << r.diagnostics.renderText(); return 1; }
                return 0;
            }
            std::vector<std::string> avaArgs;
            for (int i = 1; i < argc; ++i) avaArgs.emplace_back(argv[i]);
            if (pl.kind == rin_ava::kKindImage) return runImageBytes(pl.data, avaArgs);
            rin::Interpreter interp;
            interp.setProgramArgs(avaArgs);
            return runSource(pl.data, pl.name, interp) ? 0 : 1;
        }
    }
    while (argc >= 2) {
        std::string a = argv[1];
        long long n = 0;
        if (parseRuntimeLimit(a, "--max-depth", 1, 50000, n)) { rin::Interpreter::setDefaultMaxCallDepth(static_cast<int>(n)); g_depthFlag = true; }
        else if (parseRuntimeLimit(a, "--budget", 0, 1000000000000LL, n)) g_runtimeBudget = n;
        else if (a == "--vm" || a == "--engine=vm") ::setenv("RIN_ENGINE", "vm", 1);
        else if (a == "--interp" || a == "--engine=interp") ::unsetenv("RIN_ENGINE");
        else if (a == "--no-preprocess") rin::pp::global().disabled = true;
        else if (a == "-E") g_ppOnly = true;
        else if ((a == "-D" || a == "-U" || a == "-I") && argc >= 3) {
            ppOption(a[1], argv[2]);
            for (int i = 1; i + 1 < argc; ++i) argv[i] = argv[i + 1];
            --argc;
        }
        else if (a.size() > 2 && a[0] == '-' && (a[1] == 'D' || a[1] == 'U' || a[1] == 'I')) ppOption(a[1], a.substr(2));
        else break;
        for (int i = 1; i + 1 < argc; ++i) argv[i] = argv[i + 1];
        --argc;
    }
    // --allow-native: يفعّل جسر C++ (cpp.*) لهذا التشغيل فقط (Rin 1.0). قرار المستخدم لا الكود.
    {
        int w = 1;
        for (int i = 1; i < argc; ++i) {
            if (std::strcmp(argv[i], "--allow-native") == 0) { ::setenv("RIN_ALLOW_NATIVE", "1", 1); continue; }
            argv[w++] = argv[i];
        }
        argc = w;
    }
    if (argc >= 2) {
        std::string cmd = argv[1];
        std::vector<std::string> rest(argv + 2, argv + argc);

        if (cmd == "--version" || cmd == "-v") {
            // تقرير إصدار مركّب حقيقي: يستدعي rinc فعلياً لمعرفة إصداره الفعلي بدل افتراضه.
            std::string rinc = findRinc();
            std::string rincVersion = "غير مثبَّت";
            {
                std::string tmpOut = "/tmp/.rin_version_probe";
                std::string cmdline = "\"" + rinc + "\" --version > " + tmpOut + " 2>/dev/null";
                if (std::system(cmdline.c_str()) == 0) {
                    std::string content;
                    if (readFile(tmpOut, content) && !content.empty()) {
                        rincVersion = trim(content);
                    }
                    ::remove(tmpOut.c_str());
                }
            }
#if defined(__x86_64__)
            std::string target = "x86_64-linux";
#elif defined(__aarch64__)
            std::string target = "aarch64-linux";
#else
            std::string target = "unknown-linux";
#endif
            std::cout << "Rin " << kVersion << "\n"
                      << rincVersion << "\n"
                      << "Runtime " << kVersion << "\n"
                      << "Edition 2026\n"
                      << "Target " << target << "\n";
            return 0;
        }
        if (cmd == "--help" || cmd == "-h") { printUsage(); return 0; }

        if (cmd == "pkg") return rinpm::cli::run(rest, kVersion);

        // rin indsin <file.rin> [--width N] [--dump|--plain]: واجهة indsin تُعرَض داخل الطرفية نفسها
        // (نصف-كتل ملوّنة + فأرة + تحميل حيّ) — لا نافذة ولا Android.
        if (cmd == "indsin") return rin::terminal::runIndsinCommand(rest);

        // rin img <image> [...]: يعرض صورة في الطرفية بحروف Unicode (نصف-كتل ▀ / براي ⣿ / ظلال ░▒▓█).
        if (cmd == "img" || cmd == "image") return rin::terminal::runImgCommand(rest);

        if (cmd == "terminal" || cmd == "repl" || cmd == "shell") {
            rin::terminal::Options topt;
            topt.version = kVersion;
            std::string terr;
            bool thelp = false;
            if (!rin::terminal::parseArgs(rest, topt, terr, thelp)) {
                std::cerr << "rin " << cmd << ": " << terr << "\n";
                return 2;
            }
            if (thelp) { rin::terminal::printUsage(); return 0; }
            return rin::terminal::run(topt);
        }

        if (cmd == "shebang") return cmdShebang(rest);   // #!/bin/rin (docs/shebang.md)
        if (cmd == "new") return cmdNew(rest.empty() ? "" : rest[0]);
        if (cmd == "build") return cmdBuild(rest);
        if (cmd == "run") return cmdRun(rest);
        if (cmd == "test") return cmdTest(rest.empty() ? "" : rest[0]);
        if (cmd == "fmt") return cmdFmt(rest);
        if (cmd == "clean") return cmdClean();
        if (cmd == "doctor") return cmdDoctor();
        if (cmd == "lib") return cmdLib(rest);
        if (cmd == "app") return cmdApp(rest);   // هوية التطبيق/الموقع: container.app/site (docs/container_app.md)
        if (cmd == "analyze") return cmdAnalyze(rest);
        if (cmd == "bytecode") return cmdBytecode(rest, false);
        if (cmd == "vm") return cmdRealVM(rest);
        if (cmd == "vm-legacy") return cmdBytecode(rest, true);
        if (cmd == "toolchain-new") return cmdToolchainNew(rest);
        if (cmd == "image") {   // rin image prog.rvm [args…]  — ينفّذ صورة VM
            if (rest.empty()) { std::cerr << "rin image: يلزم ملف .rvm (أنشئه بـ rin_vm pack أو rin_ava -fvm -c)\n"; return 2; }
            std::string bytes;
            if (!readFile(rest[0], bytes)) { std::cerr << "rin image: تعذّر فتح '" << rest[0] << "'\n"; return 2; }
            return runImageBytes(bytes, std::vector<std::string>(rest.begin() + 1, rest.end()));
        }

        if (cmd == "explain") {   // rin explain [E0001] [--ar|--en]  — شرح كود خطأ: الأسباب الشائعة + الإصلاح + مثال
            rin::diag::RenderStyle st = rin::diag::defaultStyle();
            std::string codeArg;
            for (const auto& a : rest) {
                if (a == "--ar" || a == "--lang=ar") st.arabic = true;
                else if (a == "--en" || a == "--lang=en") st.arabic = false;
                else codeArg = a;
            }
            if (codeArg.empty()) { std::cout << rin::diag::renderExplainIndex(st); return 0; }
            for (auto& ch : codeArg) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            rin::diag::Code code;
            if (!rin::diag::codeFromString(codeArg, code)) {
                std::cerr << "rin explain: كود غير معروف '" << codeArg << "' (rin explain بلا وسائط يعرض كل الأكواد)\n";
                return 2;
            }
            std::cout << rin::diag::renderExplain(code, st);
            return 0;
        }

        if (cmd == "check" && !rest.empty()) {
            rin::diag::OutputFormat fmt = rin::diag::OutputFormat::Plain;
            std::string filePath = rest[0];
            for (size_t i = 1; i < rest.size(); ++i) {
                if (rest[i] == "--format=json") fmt = rin::diag::OutputFormat::Json;
                else if (rest[i] == "--format=short") fmt = rin::diag::OutputFormat::Short;
                else if (rest[i] == "--format=lsp") fmt = rin::diag::OutputFormat::Lsp;
                else if (rest[i] == "--format=plain") fmt = rin::diag::OutputFormat::Plain;
            }
            return runCheck(filePath, fmt);
        }
    }

    // توافقية خلفية كاملة: rin file.rin / rin -c "..." / rin < file / REPL
    std::string source;
    std::string sourceName = "<stdin>";
    // أي وسائط إضافية بعد اسم الملف (rin file.rin arg1 arg2 ...) تُمرَّر كما هي إلى الجسم عبر
    // setProgramArgs() -- انظر شرح "args" الكامل في rin_ast.h (ProgramStmt) وrin_interpreter.h.
    // لا تُستخدَم في وضع '-c'/REPL/stdin (rest تبقى فارغة هناك، فـ "args" تكون [] كما كانت دائماً).
    std::vector<std::string> rest;

    if (argc >= 3 && std::strcmp(argv[1], "-c") == 0) {
        source = argv[2];
        sourceName = "<inline>";
    } else if (argc >= 2) {
        if (!readFile(argv[1], source)) {
            std::cerr << "rin: تعذّر فتح الملف '" << argv[1] << "'\n";
            return 2;
        }
        sourceName = argv[1];
        if (rin::terminal::isIndsinTagSource(source)) return rin::terminal::runIndsinCommand({argv[1], "--plain"});
        { int rrc = runRoleFile(argv[1], source); if (rrc >= 0) return rrc; }   // .rinh/.rinm/.rind
        for (int i = 2; i < argc; i++) rest.emplace_back(argv[i]);
    } else if (isatty(fileno(stdin))) {
        return runRepl();
    } else {
        source = readAll(std::cin);
    }

    if (g_ppOnly) {   // rin -E file.rin : اطبع الناتج بعد المعالجة المسبقة ثم اخرج
        rin::pp::Result r = rin::pp::process(source, sourceName, rin::pp::global().opts);
        for (auto& m : r.messages) std::cerr << rin::pp::format(m) << "\n";
        std::cout << r.text;
        return r.ok ? 0 : 1;
    }
    std::string headerPrelude;
    if (sourceName != "<stdin>" && sourceName != "<inline>") {
        int hrc = shebangPrepare(source, sourceName, rest, headerPrelude);   // ترويسة #!rin: عقد التنفيذ
        if (hrc >= 0) return hrc;
    }
    rin::Interpreter interp;
    if (g_runtimeBudget > 0) interp.setExecutionBudget(g_runtimeBudget);
    if (sourceName != "<stdin>" && sourceName != "<inline>") { rin::stripShebang(source); source = rin::ft::wrapSource(sourceName, headerPrelude + rinzPrelude(sourceName, interp) + source); }
    interp.setProgramArgs(rest);
    bool ok = runSource(source, sourceName, interp);
    return ok ? 0 : 1;
}
