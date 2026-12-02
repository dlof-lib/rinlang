// rinbbr.cpp — bin/rinBBR : Betaforce Bytecode Rin
// طبقة ضغط شفّافة فوق مترجمات Rin وأدواتها (rin / rinc / rin_ava / rinvm ...).
//   pack|unpack|cat|info|test|bench|sweep|unsweep|auto|exec|shim|doctor
#include "../../app/src/main/cpp/bbr/rin_bbr_file.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <regex>
#include <set>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>

namespace fs = std::filesystem;
using namespace rin::bbr;
using clk = std::chrono::steady_clock;
namespace F = rin::bbr::file;

static std::atomic<bool> g_stop{false};
static void onStop(int) { g_stop = true; }
static void installStop() {
    struct sigaction sa{}; sa.sa_handler = onStop; sigemptyset(&sa.sa_mask);
    for (int s : {SIGINT, SIGTERM, SIGHUP}) sigaction(s, &sa, nullptr);
}

static std::string human(uint64_t n) {
    char b[32]; double v = double(n); const char* u[] = {"B", "KB", "MB", "GB"}; int i = 0;
    while (v >= 1024 && i < 3) { v /= 1024; ++i; }
    std::snprintf(b, sizeof b, i ? "%.1f %s" : "%.0f %s", v, u[i]); return b;
}
static std::string humanTime(double s) {
    char b[32]; if (s < 0 || s > 359999) return "--";
    if (s < 60) std::snprintf(b, sizeof b, "%.0fs", s); else if (s < 3600) std::snprintf(b, sizeof b, "%dm%02ds", int(s) / 60, int(s) % 60); else std::snprintf(b, sizeof b, "%dh%02dm", int(s) / 3600, (int(s) % 3600) / 60);
    return b;
}
static const char* kindName(Kind k) { return k == KRbc ? "rbc" : k == KRvm ? "rvm" : "raw"; }

static int usage() {
    std::puts(
"rinBBR — Betaforce Bytecode Rin (transparent compression layer)\n\n"
"  rinBBR pack   <file> [-o out] [-l 1..9] [--force]   compress (default level: adaptive)\n"
"  rinBBR unpack <file> [-o out]                       decompress\n"
"  rinBBR cat    <file>                                decompress to stdout\n"
"  rinBBR info   <file>...                             show container info\n"
"  rinBBR test   <file>...                             verify roundtrip\n"
"  rinBBR bench  <file>                                try all levels\n"
"  rinBBR sweep  <dir> [options]                       compress .rbc/.rvm in place (same name)\n"
"      --all             also compress sources/other files\n"
"      --gentle          comfortable mode: lowest CPU/IO priority, 1 thread, 30% duty,\n"
"                        pauses when the battery is low, live progress + ETA\n"
"      --duty N          max CPU duty cycle in percent (default 30 with --gentle)\n"
"      --idle 10m        only touch files not modified for this long (s/m/h/d)\n"
"      --budget 5m       stop after this long; run again to continue (safe to rerun)\n"
"      --dry-run  -l N  --quiet  --ignore-battery\n"
"  rinBBR auto   <dir> [--once] [--interval 15m] [--idle 10m] [--duty 25] [--budget 2m] [--all]\n"
"                                                      background gradual compaction (one pass per interval)\n"
"  rinBBR unsweep <dir>                                restore every BBR file under <dir>\n"
"  rinBBR exec [--keep] [--lazy|--full] [-l N] <tool> [args...]\n"
"                                                      run a tool transparently; BBR inputs are expanded\n"
"                                                      progressively in a private temp dir (--lazy: only the\n"
"                                                      import closure; automatic for large directories)\n"
"  rinBBR shim <tool>... [-d dir] [--force]            wrappers so `tool` always goes via exec\n"
"  rinBBR doctor [path]                                device info + suggested level\n\n"
"Environment: RINBBR_TMP=<dir> temp location, RINBBR_LEVEL=1..9 fixed level, RINBBR_OFF=1 disable.");
    return 0;
}

struct Args {
    std::vector<std::string> pos; std::string out, idle, budget, interval;
    int level = 0, duty = 0; bool force = false, all = false, dry = false, keep = false, gentle = false, quiet = false, noBattery = false, once = false, lazy = false, full = false;
};
static Args parse(int argc, char** argv, int from, bool stopAtPositional = false) {
    Args a;
    auto val = [&](int& i) -> std::string { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
    for (int i = from; i < argc; ++i) {
        std::string s = argv[i];
        if (stopAtPositional && !a.pos.empty()) { a.pos.push_back(s); continue; }
        if (s == "-o" || s == "-d") a.out = val(i);
        else if (s == "-l") a.level = std::atoi(val(i).c_str());
        else if (s.size() == 3 && s[0] == '-' && s[1] == 'l' && isdigit((unsigned char)s[2])) a.level = s[2] - '0';
        else if (s == "--duty") a.duty = std::atoi(val(i).c_str());
        else if (s == "--idle") a.idle = val(i);
        else if (s == "--budget") a.budget = val(i);
        else if (s == "--interval") a.interval = val(i);
        else if (s == "--force") a.force = true;
        else if (s == "--all") a.all = true;
        else if (s == "--dry-run") a.dry = true;
        else if (s == "--keep") a.keep = true;
        else if (s == "--gentle") a.gentle = true;
        else if (s == "--quiet") a.quiet = true;
        else if (s == "--ignore-battery") a.noBattery = true;
        else if (s == "--once") a.once = true;
        else if (s == "--lazy") a.lazy = true;
        else if (s == "--full") a.full = true;
        else if (s == "--") stopAtPositional = true;
        else a.pos.push_back(s);
    }
    return a;
}
static int pickLevel(int requested, const std::string& data, const fs::path& where) {
    if (requested >= 1 && requested <= 9) return requested;
    if (const char* e = std::getenv("RINBBR_LEVEL")) { int v = std::atoi(e); if (v >= 1 && v <= 9) return v; }
    return autoLevel(data.size(), F::freeRatio(where));
}
static std::string compressWith(const std::string& data, int lv) { Options o; o.level = lv; return compress(data, o); }

static int cmdPack(const Args& a) {
    if (a.pos.size() != 1) return usage(), 2;
    std::string in; if (!F::read(a.pos[0], in)) { std::cerr << "cannot read " << a.pos[0] << "\n"; return 1; }
    if (isBBR(in)) { std::cerr << a.pos[0] << ": already BBR\n"; return 1; }
    std::string c = compressWith(in, pickLevel(a.level, in, a.pos[0]));
    if (c.size() >= in.size() && !a.force) { std::cerr << a.pos[0] << ": not compressible (" << human(in.size()) << "); skipped (use --force)\n"; return 3; }
    std::string out = a.out.empty() ? a.pos[0] + ".bbr" : a.out;
    if (!F::writeAtomic(out, c)) { std::cerr << "cannot write " << out << "\n"; return 1; }
    std::printf("%s: %s -> %s (%.1f%%) [%s]\n", a.pos[0].c_str(), human(in.size()).c_str(), human(c.size()).c_str(), in.empty() ? 0.0 : 100.0 * c.size() / in.size(), kindName(inspect(c).kind));
    return 0;
}
static int cmdUnpack(const Args& a, bool toStdout) {
    if (a.pos.size() != 1) return usage(), 2;
    std::string in; if (!F::read(a.pos[0], in)) { std::cerr << "cannot read " << a.pos[0] << "\n"; return 1; }
    std::string o;
    try { o = decompress(in); } catch (std::exception& e) { std::cerr << a.pos[0] << ": " << e.what() << "\n"; return 1; }
    if (toStdout) { std::fwrite(o.data(), 1, o.size(), stdout); return 0; }
    std::string out = a.out;
    if (out.empty()) { fs::path p = a.pos[0]; if (p.extension() == ".bbr") out = p.replace_extension("").string(); else { std::cerr << "use -o <out>\n"; return 2; } }
    if (!F::writeAtomic(out, o)) { std::cerr << "cannot write " << out << "\n"; return 1; }
    std::printf("%s -> %s (%s)\n", a.pos[0].c_str(), out.c_str(), human(o.size()).c_str());
    return 0;
}
static int cmdInfo(const Args& a) {
    int rc = 0;
    for (auto& f : a.pos) {
        std::string in; if (!F::read(f, in)) { std::cerr << f << ": cannot read\n"; rc = 1; continue; }
        Info i = inspect(in);
        if (!i.valid) { std::printf("%s: not a (valid) BBR container\n", f.c_str()); rc = 1; continue; }
        std::printf("%s: kind=%s original=%s stored=%s (%.1f%%) blocks=%u crc32=%08x\n", f.c_str(), kindName(i.kind), human(i.origLen).c_str(), human(i.compLen).c_str(), i.origLen ? 100.0 * i.compLen / i.origLen : 0.0, i.blocks, i.crc);
    }
    return rc;
}
static int cmdTest(const Args& a) {
    int rc = 0;
    for (auto& f : a.pos) {
        std::string in; if (!F::read(f, in)) { std::cerr << f << ": cannot read\n"; rc = 1; continue; }
        try {
            if (isBBR(in)) { decompress(in); std::printf("%s: OK (container valid)\n", f.c_str()); }
            else { std::string c = compressWith(in, pickLevel(a.level, in, f)); bool ok = decompress(c) == in; std::printf("%s: %s (%.1f%%)\n", f.c_str(), ok ? "OK" : "FAIL", in.empty() ? 0.0 : 100.0 * c.size() / in.size()); if (!ok) rc = 1; }
        } catch (std::exception& e) { std::printf("%s: FAIL (%s)\n", f.c_str(), e.what()); rc = 1; }
    }
    return rc;
}
static int cmdBench(const Args& a) {
    if (a.pos.size() != 1) return usage(), 2;
    std::string in; if (!F::read(a.pos[0], in)) return 1;
    std::printf("%s: %s\n level   size      ratio   compress  decompress\n", a.pos[0].c_str(), human(in.size()).c_str());
    for (int lv : {1, 3, 5, 7, 9}) {
        auto t0 = clk::now(); std::string c = compressWith(in, lv);
        auto t1 = clk::now(); decompress(c); auto t2 = clk::now();
        auto ms = [](auto d) { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(d).count(); };
        std::printf("   %d   %9s  %6.1f%%  %6lldms  %6lldms\n", lv, human(c.size()).c_str(), in.empty() ? 0.0 : 100.0 * c.size() / in.size(), ms(t1 - t0), ms(t2 - t1));
    }
    return 0;
}

// ------------------------------------------------------------------ sweep (مع التشغيل التدريجي المريح)
struct SweepStats { uint64_t seen = 0, done = 0, saved = 0, left = 0; bool stoppedEarly = false; std::string why; };

static SweepStats runSweep(const fs::path& dir, const Args& a, bool quiet) {
    SweepStats st; std::error_code ec;
    const bool gentle = a.gentle;
    int64_t idle = F::parseDuration(a.idle, 0), budget = F::parseDuration(a.budget, 0);
    int duty = a.duty > 0 ? std::min(a.duty, 100) : (gentle ? 30 : 100);
    if (gentle) F::lowPriority();

    struct Item { fs::path p; uint64_t sz; };
    std::vector<Item> items;
    for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        const fs::path& p = it->path();
        std::string n = p.filename().string();
        if (!n.empty() && n[0] == '.' && it->is_directory(ec)) { it.disable_recursion_pending(); continue; }   // .git وأخواتها
        if (!it->is_regular_file(ec)) continue;
        ++st.seen;
        uint64_t sz = 0;
        if (F::candidate(p, a.all, &sz) && F::idleEnough(p, idle)) items.push_back({p, sz});
    }
    std::sort(items.begin(), items.end(), [](const Item& x, const Item& y) { return x.sz > y.sz; });   // الأكبر توفيراً أولاً

    uint64_t totalBytes = 0, doneBytes = 0; for (auto& i : items) totalBytes += i.sz;
    const bool tty = isatty(2) && !quiet;
    auto t0 = clk::now(); F::Pacer pacer; pacer.duty = duty;
    F::SqueezeOpts so; so.level = a.level; so.all = a.all; so.dry = a.dry; so.idleSec = idle; so.threads = gentle ? 1 : 0;
    size_t idx = 0;
    for (; idx < items.size(); ++idx) {
        if (g_stop) { st.stoppedEarly = true; st.why = "interrupted (safe to rerun)"; break; }
        double el = std::chrono::duration<double>(clk::now() - t0).count();
        if (budget > 0 && el >= double(budget)) { st.stoppedEarly = true; st.why = "time budget reached (rerun to continue)"; break; }
        if (gentle && !a.noBattery && F::batteryLow()) { st.stoppedEarly = true; st.why = "battery low (rerun when charging)"; break; }
        pacer.begin();
        long long s = F::squeeze(items[idx].p, so);
        doneBytes += items[idx].sz;
        if (s > 0) { st.saved += (uint64_t)s; ++st.done; if (!quiet && !tty) std::printf("%s  -%s\n", items[idx].p.c_str(), human((uint64_t)s).c_str()); }
        if (tty) {
            double el2 = std::chrono::duration<double>(clk::now() - t0).count();
            double eta = doneBytes ? el2 * double(totalBytes - doneBytes) / double(doneBytes) : -1;
            std::fprintf(stderr, "\r\033[K[%zu/%zu] %3d%%  saved %s  ETA %s  %s", idx + 1, items.size(), totalBytes ? int(100.0 * doneBytes / totalBytes) : 100, human(st.saved).c_str(), humanTime(eta).c_str(), items[idx].p.filename().c_str());
        }
        pacer.end(&g_stop);
    }
    st.left = items.size() - std::min(idx, items.size());
    if (tty) std::fprintf(stderr, "\r\033[K");
    return st;
}
static int cmdSweep(const Args& a) {
    if (a.pos.size() != 1) return usage(), 2;
    installStop();
    SweepStats st = runSweep(a.pos[0], a, a.quiet);
    std::printf("%s%llu of %llu files compressed, saved %s%s%s\n", a.dry ? "[dry-run] " : "", (unsigned long long)st.done, (unsigned long long)st.seen, human(st.saved).c_str(),
                st.stoppedEarly ? " — stopped: " : "", st.stoppedEarly ? st.why.c_str() : "");
    if (st.stoppedEarly && st.left) std::printf("%llu file(s) remaining\n", (unsigned long long)st.left);
    return 0;
}
static int cmdAuto(Args a) {
    if (a.pos.size() != 1) return usage(), 2;
    installStop();
    a.gentle = true; if (a.idle.empty()) a.idle = "10m"; if (a.budget.empty()) a.budget = "2m"; if (!a.duty) a.duty = 25;
    int64_t interval = F::parseDuration(a.interval, 15 * 60);
    std::error_code ec; fs::path abs = fs::weakly_canonical(a.pos[0], ec);
    std::string lockName = "/tmp/rinbbr-" + std::to_string(std::hash<std::string>{}(abs.string())) + ".lock";
    int lfd = open(lockName.c_str(), O_CREAT | O_RDWR, 0600);
    if (lfd >= 0 && flock(lfd, LOCK_EX | LOCK_NB) != 0) { std::cerr << "rinBBR auto: already running for " << abs << "\n"; return 1; }
    do {
        SweepStats st = runSweep(abs, a, true);
        if (st.done) std::printf("[rinBBR auto] %llu file(s), saved %s%s\n", (unsigned long long)st.done, human(st.saved).c_str(), st.stoppedEarly ? (" (" + st.why + ")").c_str() : "");
        std::fflush(stdout);
        if (a.once) break;
        for (int64_t s = 0; s < interval && !g_stop; ++s) std::this_thread::sleep_for(std::chrono::seconds(1));
    } while (!g_stop);
    return 0;
}
static int cmdUnsweep(const Args& a) {
    if (a.pos.size() != 1) return usage(), 2;
    uint64_t n = 0, bad = 0; std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(a.pos[0], fs::directory_options::skip_permission_denied, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec) || it->is_symlink(ec) || !F::isBBRFile(it->path())) continue;
        if (F::expand(it->path())) ++n; else { ++bad; std::cerr << it->path() << ": corrupt, left untouched\n"; }
    }
    std::printf("restored %llu files%s\n", (unsigned long long)n, bad ? " (some failed)" : "");
    return bad ? 1 : 0;
}

// ------------------------------------------------------------------ exec: الطبقة الشفّافة
static pid_t g_child = 0;
static void fwd(int s) { if (g_child > 0) kill(g_child, s); }

static fs::path makeTemp() {
    const char* base = std::getenv("RINBBR_TMP"); if (!base) base = std::getenv("TMPDIR"); if (!base) base = "/tmp";
    std::string t = std::string(base) + "/rinbbr.XXXXXX"; std::vector<char> b(t.begin(), t.end()); b.push_back(0);
    if (!mkdtemp(b.data())) return {};
    return b.data();
}

// مرآة مجلد: أدلّة حقيقية + روابط رمزية لكل شيء (بلا فك). ثم يُفكّ ما يلزم فقط.
struct Mirror {
    fs::path src, dst; std::vector<fs::path> bbr;   // مسارات نسبية لملفات BBR
    uint64_t bbrBytes = 0; size_t entries = 0;
    void build(const fs::path& rel, int depth) {
        std::error_code ec;
        for (auto& e : fs::directory_iterator(src / rel, ec)) {
            fs::path r = rel / e.path().filename();
            if (++entries > 20000) { fs::create_symlink(fs::absolute(e.path(), ec), dst / r, ec); continue; }
            bool hidden = e.path().filename().string().rfind('.', 0) == 0;
            if (e.is_directory(ec) && !e.is_symlink(ec) && depth < 4 && !hidden) { fs::create_directory(dst / r, ec); build(r, depth + 1); continue; }
            if (e.is_regular_file(ec) && !e.is_symlink(ec) && F::isBBRFile(e.path())) { bbr.push_back(r); bbrBytes += e.file_size(ec); }
            fs::create_symlink(fs::absolute(e.path(), ec), dst / r, ec);   // يُستبدل لاحقاً عند الفك
        }
    }
    bool expandOne(const fs::path& rel, std::string& err) {
        std::error_code ec; fs::path from = src / rel, to = dst / rel;
        std::string in; if (!F::read(from, in)) { err = "cannot read " + from.string(); return false; }
        try {
            std::string o = decompress(in); fs::remove(to, ec);
            if (!F::writeAtomic(to, o)) { err = "cannot write " + to.string(); return false; }
            fs::permissions(to, fs::status(from, ec).permissions(), ec);
        } catch (std::exception& ex) { err = from.string() + ": " + ex.what(); return false; }
        return true;
    }
};
static std::vector<std::string> importsOf(const std::string& text) {
    static const std::regex re(R"((?:@import|import|include|use|from|require)\s*\(?\s*["']([^"'\n]+)["'])");
    std::vector<std::string> v;
    for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it) v.push_back((*it)[1]);
    return v;
}
// يفكّ الملف المطلوب ثم يتتبّع استيراداته تدريجياً (تشغيل تدريجي: لا يُفكّ إلا ما يُستورَد فعلاً).
static bool expandClosure(Mirror& m, const fs::path& startRel, std::string& err, size_t& count) {
    std::set<std::string> seen; std::vector<fs::path> work{startRel};
    std::set<std::string> isBbr; for (auto& r : m.bbr) isBbr.insert(r.string());
    while (!work.empty()) {
        fs::path rel = work.back(); work.pop_back();
        if (!seen.insert(rel.lexically_normal().string()).second) continue;
        std::string text; bool wasBbr = isBbr.count(rel.string());
        if (wasBbr) { if (!m.expandOne(rel, err)) return false; ++count; }
        if (!F::read(m.dst / rel, text) || text.size() > (4u << 20) || text.find('\0') != std::string::npos) continue;
        for (auto& imp : importsOf(text)) {
            if (imp.empty() || imp[0] == '/' ) continue;
            fs::path base = rel.parent_path();
            for (const char* ext : {"", ".rin"}) {
                fs::path cand = (base / (imp + ext)).lexically_normal();
                if (cand.empty() || *cand.begin() == "..") continue;
                std::error_code ec; if (fs::exists(m.dst / cand, ec) && fs::is_regular_file(m.dst / cand, ec)) { work.push_back(cand); break; }
            }
        }
    }
    return true;
}
static int cmdExec(const Args& a) {
    if (a.pos.empty()) return usage(), 2;
    if (std::getenv("RINBBR_OFF")) { std::vector<char*> v; for (auto& s : a.pos) v.push_back(const_cast<char*>(s.c_str())); v.push_back(nullptr); execvp(v[0], v.data()); return 127; }
    std::vector<std::string> args = a.pos;
    fs::path tmp; std::map<std::string, std::unique_ptr<Mirror>> mirrors;
    std::vector<fs::path> outputs; std::error_code ec;
    auto t0 = clk::now(); size_t expanded = 0;
    for (size_t i = 1; i < args.size(); ++i) {
        std::string& s = args[i];
        std::string pre, val = s;
        if (s == "-o" || s == "--out" || s == "--output") { if (i + 1 < args.size()) outputs.push_back(args[i + 1]); continue; }
        bool isOut = false;
        for (const char* o : {"--out=", "--output=", "-o="}) if (s.rfind(o, 0) == 0) { outputs.push_back(s.substr(std::strlen(o))); isOut = true; }
        if (isOut) continue;
        if (s.rfind("--", 0) == 0) { size_t eq = s.find('='); if (eq == std::string::npos) continue; pre = s.substr(0, eq + 1); val = s.substr(eq + 1); }
        else if (!s.empty() && s[0] == '-') continue;
        fs::path p = val;
        if (!F::isBBRFile(p)) continue;
        if (tmp.empty()) { tmp = makeTemp(); if (tmp.empty()) { std::cerr << "rinBBR: cannot create temp dir\n"; return 1; } }
        fs::path dir = fs::absolute(p, ec).parent_path();
        auto it = mirrors.find(dir.string());
        if (it == mirrors.end()) {
            auto m = std::make_unique<Mirror>(); m->src = dir; m->dst = tmp / std::to_string(mirrors.size());
            fs::create_directories(m->dst, ec); m->build({}, 0);
            std::string err; bool lazy = a.lazy || (!a.full && (m->bbr.size() > 64 || m->bbrBytes > (16u << 20)));
            bool ok = true;
            if (lazy) ok = expandClosure(*m, p.filename(), err, expanded);
            else for (auto& r : m->bbr) { if (!m->expandOne(r, err)) { ok = false; break; } ++expanded; }
            if (!ok) { std::cerr << "rinBBR: " << err << "\n"; fs::remove_all(tmp, ec); return 1; }
            it = mirrors.emplace(dir.string(), std::move(m)).first;
        } else {
            // مدخل ثانٍ من نفس المجلد في وضع lazy: تأكّد أنه (وما يستورده) مفكوك
            std::string err; size_t c = 0; Mirror& m = *it->second;
            if (!F::isBBRFile(m.dst / p.filename()) ) { /* مفكوك سلفاً */ } else if (!expandClosure(m, p.filename(), err, c)) { std::cerr << "rinBBR: " << err << "\n"; fs::remove_all(tmp, ec); return 1; }
            expanded += c;
        }
        s = pre + (it->second->dst / p.filename()).string();
    }
    double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    if (expanded && (ms > 400 || std::getenv("RINBBR_VERBOSE"))) std::fprintf(stderr, "[rinBBR] expanded %zu file(s) in %.0f ms\n", expanded, ms);
    pid_t pid = fork();
    if (pid < 0) { if (!tmp.empty()) fs::remove_all(tmp, ec); return 1; }
    if (pid == 0) {
        std::vector<char*> v; for (auto& x : args) v.push_back(const_cast<char*>(x.c_str())); v.push_back(nullptr);
        execvp(v[0], v.data()); std::perror(("rinBBR: " + args[0]).c_str()); _exit(127);
    }
    g_child = pid;
    struct sigaction sa{}; sa.sa_handler = fwd; sigemptyset(&sa.sa_mask);
    for (int s : {SIGINT, SIGTERM, SIGHUP}) sigaction(s, &sa, nullptr);
    int st = 0; while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    g_child = 0;
    if (!tmp.empty()) fs::remove_all(tmp, ec);
    int rc = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
    if (rc == 0 && !a.keep) {
        F::SqueezeOpts so; so.level = a.level;
        for (auto& o : outputs) { long long s = F::squeeze(o, so); if (s > 0) std::fprintf(stderr, "[rinBBR] %s: saved %s\n", o.c_str(), human((uint64_t)s).c_str()); }
    }
    return rc;
}

static fs::path selfPath() { std::error_code ec; fs::path p = fs::read_symlink("/proc/self/exe", ec); return ec ? fs::path() : p; }
static int cmdShim(const Args& a) {
    if (a.pos.empty()) return usage(), 2;
    fs::path self = selfPath(); if (self.empty()) { std::cerr << "cannot locate rinBBR\n"; return 1; }
    fs::path dir = a.out.empty() ? self.parent_path() : fs::path(a.out);
    std::error_code ec; fs::create_directories(dir, ec);
    int failed = 0;
    for (auto& t : a.pos) {
        std::string real; const char* path = std::getenv("PATH"); std::string pp = path ? path : "";
        size_t st = 0;
        while (st <= pp.size()) {
            size_t en = pp.find(':', st); if (en == std::string::npos) en = pp.size();
            fs::path c = fs::path(pp.substr(st, en - st)) / t;
            if (fs::equivalent(c.parent_path(), dir, ec) == false && access(c.c_str(), X_OK) == 0 && fs::is_regular_file(c, ec)) { std::ifstream f(c); std::string l1, l2; std::getline(f, l1); std::getline(f, l2); if (l2.find("rinBBR shim") == std::string::npos) { real = c.string(); break; } }
            st = en + 1;
        }
        if (real.empty()) { std::cerr << t << ": real tool not found in PATH\n"; ++failed; continue; }
        fs::path out = dir / t;
        if (fs::exists(out, ec) && !a.force) { std::cerr << out << " exists (use --force)\n"; ++failed; continue; }
        std::string sh = "#!/bin/sh\n# generated by rinBBR shim\nexec \"" + self.string() + "\" exec \"" + real + "\" \"$@\"\n";
        if (!F::writeAtomic(out, sh)) { std::cerr << "cannot write " << out << "\n"; ++failed; continue; }
        fs::permissions(out, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, ec);
        std::printf("%s -> %s\n", out.c_str(), real.c_str());
    }
    std::printf("put %s first in PATH to make it transparent.\n", dir.c_str());
    return failed ? 1 : 0;
}
static int cmdDoctor(const Args& a) {
    fs::path p = a.pos.empty() ? fs::current_path() : fs::path(a.pos[0]);
    double fr = F::freeRatio(p);
    std::printf("cpus: %u\nfree space at %s: %s\nbattery low: %s\n", std::max(1u, std::thread::hardware_concurrency()), p.c_str(), fr < 0 ? "unknown" : (std::to_string(int(fr * 100)) + "%").c_str(), F::batteryLow() ? "yes (gentle runs will pause)" : "no");
    for (uint64_t s : {uint64_t(64) << 10, uint64_t(4) << 20, uint64_t(100) << 20}) std::printf("suggested level for %s: %d\n", human(s).c_str(), autoLevel(s, fr));
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) return usage();
    std::string c = argv[1];
    try {
        if (c == "exec") return cmdExec(parse(argc, argv, 2, true));
        Args a = parse(argc, argv, 2);
        if (c == "pack") return cmdPack(a);
        if (c == "unpack") return cmdUnpack(a, false);
        if (c == "cat") return cmdUnpack(a, true);
        if (c == "info") return cmdInfo(a);
        if (c == "test") return cmdTest(a);
        if (c == "bench") return cmdBench(a);
        if (c == "sweep") return cmdSweep(a);
        if (c == "auto") return cmdAuto(a);
        if (c == "unsweep") return cmdUnsweep(a);
        if (c == "shim") return cmdShim(a);
        if (c == "doctor") return cmdDoctor(a);
        if (c == "-h" || c == "--help" || c == "help") return usage();
    } catch (std::exception& e) { std::cerr << "rinBBR: " << e.what() << "\n"; return 1; }
    std::cerr << "unknown command: " << c << "\n"; return 2;
}
