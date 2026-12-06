// panda_main.cpp — نقطة الدخول
//
// وضعان في ملف تنفيذي واحد:
//   1) أداة البناء `panda`: تحمّل سكربتات rin من <home>/rin/*.rin وتشغّلها بمحرّك rin المضمَّن
//   2) تطبيق Panda: إن وُجدت حمولة PANDAPK1 في آخر الملف يشغّل برنامج rin المُلحَق

#include <pthread.h>

#include <algorithm>
#include <cstdio>
#include <iostream>

#include "diagnostics/diagnostic_renderer.h"
#include "diagnostics/source_manager.h"
#include "panda_host.h"
#include "panda_payload.h"
#include "panda_util.h"
#include "rin_lexer.h"
#include "rin_parser.h"

using namespace panda;

namespace {

// المحرّك يكتب سطر "📥 import: تم استيراد ..." في المخرجات عند كل import؛ نحجبه (ضجيج في التطبيقات).
bool isImportNoise(const std::string& line) {
    return line.rfind("\xF0\x9F\x93\xA5 import: ", 0) == 0 || line.rfind("\xF0\x9F\x93\xA6 import: ", 0) == 0;
}

size_t g_sent = 0;  // بايتات المخرجات التي بُثّت فعلاً عبر الـ sink في التشغيل الحالي

void emitFiltered(const std::string& chunk) {
    size_t pos = 0;
    while (pos < chunk.size()) {
        size_t nl = chunk.find('\n', pos);
        size_t end = nl == std::string::npos ? chunk.size() : nl + 1;
        std::string line = chunk.substr(pos, end - pos);
        if (!isImportNoise(line)) std::fwrite(line.data(), 1, line.size(), stdout);
        pos = end;
    }
    std::fflush(stdout);
}

void liveSink(const std::string& chunk) {
    g_sent += chunk.size();
    emitFiltered(chunk);
}

// يشغّل مصدر rin على مفسّر قائم (الحالة العامة تبقى بين الاستدعاءات). false عند خطأ.
bool runSource(rin::Interpreter& in, const std::string& src, const std::string& name) {
    try {
        rin::Lexer lx(src, name);
        auto toks = lx.scanTokens();
        rin::Parser ps(toks, name);
        auto stmts = ps.parse();
        in.setSourceFile(name);
        g_sent = 0;
        std::string all = in.run(stmts);  // الناتج يُبثّ عبر StreamSink
        // عند exit() يضيع ناتج العبارة الجارية من البث؛ نُكمل ما لم يُبَثّ من الناتج الكامل
        if (all.size() > g_sent) emitFiltered(all.substr(g_sent));
        return !in.hadError();
    } catch (rin::RinError& e) {
        if (e.diagnostic) std::cerr << "\n" << rin::diag::renderPlain(*e.diagnostic, rin::diag::globalSourceManager());
        else std::cerr << "\n[" << name << ":" << e.line << "] " << e.message << "\n";
        return false;
    } catch (std::exception& e) {
        std::cerr << "\n[internal] " << e.what() << "\n";
        return false;
    }
}

int runApp(const Payload& p, const std::vector<std::string>& args) {
    rin::Interpreter in;
    in.setStreamSink(liveSink);
    in.setImportUIMode(rin::loaderui::Mode::Quiet);
    in.setProgramArgs(args);
    // جذر ملفات rin (import / readFile) = مجلد بيانات التطبيق المُثبَّت، وإلا مجلد العمل
    in.setBasePath(isDir(p.dataDir) ? p.dataDir : cwd());
    AppContext ctx{p.name, p.version, isDir(p.dataDir) ? p.dataDir : cwd(), args};
    registerAppNatives(in, ctx);
    // exit(n) داخل البرنامج: نلتقط الرمز عبر @end دون تغيير ترقيم الأسطر
    std::string src = "@end { app_set_exit(programExitCode()); } " + p.source;
    bool ok = runSource(in, src, p.entry.empty() ? p.name : p.entry);
    if (hostExitCode() != 0) return hostExitCode();
    return ok ? 0 : 1;
}

// panda app-run <datadir> [args...]  — يشغّل تطبيقاً مثبَّتاً بوضع "script" (حزمة deb لا تحوي ملفاً تنفيذياً):
// يقرأ <datadir>/panda-app.conf (name= / version= / entry=) ثم يشغّل ملف الدخول بنفس دوال app_*.
int runInstalledApp(const std::vector<std::string>& args) {
    if (args.size() < 2) { std::cerr << "الاستعمال: panda app-run <datadir> [وسائط...]\n"; return 2; }
    std::string dir = absPath(args[1]);
    std::string conf;
    if (!readFile(dir + "/panda-app.conf", conf)) {
        std::cerr << "panda: لا يوجد panda-app.conf في " << dir << "\n";
        return 2;
    }
    Payload p;
    p.dataDir = dir;
    size_t pos = 0;
    while (pos < conf.size()) {
        size_t nl = conf.find('\n', pos);
        std::string line = conf.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = nl == std::string::npos ? conf.size() : nl + 1;
        size_t eq = line.find('=');
        if (eq == std::string::npos || line[0] == '#') continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
        if (k == "name") p.name = v;
        else if (k == "version") p.version = v;
        else if (k == "entry") p.entry = v;
    }
    if (p.name.empty() || p.entry.empty()) { std::cerr << "panda: panda-app.conf ناقص (name/entry)\n"; return 2; }
    // لا نسمح بمسار ملف دخول خارج مجلد البيانات
    if (p.entry[0] == '/' || p.entry.find("..") != std::string::npos) { std::cerr << "panda: entry غير آمن\n"; return 2; }
    if (!readFile(dir + "/" + p.entry, p.source)) { std::cerr << "panda: تعذّرت قراءة " << p.entry << "\n"; return 2; }
    std::vector<std::string> rest(args.begin() + 2, args.end());
    return runApp(p, rest);
}

std::string findHome(const std::string& exe) {
    auto good = [](const std::string& d) { return !d.empty() && isFile(d + "/rin/main.rin"); };
    std::string env = getEnv("PANDA_HOME");
    if (good(env)) return env;
    std::string bin = dirName(exe);
    for (const char* rel : {"/../share/panda-rin", "/..", "/../.."}) {
        std::string c = absPath(bin + rel);
        if (good(c)) return c;
    }
    return good("/usr/share/panda-rin") ? "/usr/share/panda-rin" : "";
}

int runTool(const std::vector<std::string>& args) {
    if (!args.empty() && args[0] == "app-run") return runInstalledApp(args);
    std::string exe = selfExe();
    std::string home = findHome(exe);
    if (home.empty()) {
        std::cerr << "panda: لم أجد مجلد الموارد (rin/main.rin). اضبط PANDA_HOME أو ثبّت حزمة panda-rin.\n";
        return 2;
    }
    rin::Interpreter in;
    in.setStreamSink(liveSink);
    in.setImportUIMode(rin::loaderui::Mode::Quiet);
    in.setProgramArgs(args);
    in.setBasePath(cwd());
    HostConfig cfg{home, args, exe};
    registerBuildNatives(in, cfg);

    std::vector<std::string> files;
    for (const auto& n : listDir(home + "/rin"))
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".rin") == 0) files.push_back(n);
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        std::string src;
        if (!readFile(home + "/rin/" + f, src)) { std::cerr << "panda: تعذّرت قراءة " << f << "\n"; return 2; }
        if (!runSource(in, src, "rin/" + f)) return hostExitCode() ? hostExitCode() : 1;
        if (hostExitCode() != 0) return hostExitCode();
    }
    return hostExitCode();
}

}  // namespace

namespace {
struct MainArgs { int argc; char** argv; int rc; };

int realMain(int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
    Payload p;
    if (readSelfPayload(p)) return runApp(p, args);
    return runTool(args);
}

void* mainThreadEntry(void* a) {
    auto* m = static_cast<MainArgs*>(a);
    m->rc = realMain(m->argc, m->argv);
    return nullptr;
}
}  // namespace

int main(int argc, char** argv) {
    // مثل مفسّر rin الرسمي: خيط بمكدّس كبير (1GB مساحة افتراضية، تُحجَز عند الاستعمال فقط) يسمح بعمق استدعاء 10000
    MainArgs args{argc, argv, 0};
    pthread_attr_t attr;
    pthread_t th;
    rin::Interpreter::setDefaultMaxCallDepth(10000);
    if (pthread_attr_init(&attr) == 0 && pthread_attr_setstacksize(&attr, static_cast<size_t>(1) << 30) == 0 &&
        pthread_create(&th, &attr, mainThreadEntry, &args) == 0) {
        pthread_join(th, nullptr);
        return args.rc;
    }
    rin::Interpreter::setDefaultMaxCallDepth(300);  // لا خيط كبير => الحدّ الآمن للمكدّس العادي
    return realMain(argc, argv);
}
