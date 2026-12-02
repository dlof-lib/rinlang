// ============================================================================
//  rin_bbr_file.h — عمليات الملفات فوق rin_bbr.h (مشتركة بين bin/rinBBR وجسر JNI لـ RinStudio)
//  • قراءة/كتابة ذرّية (ملف مؤقت + rename) مع حفظ الصلاحيات
//  • squeeze/expand في المكان بنفس اسم الملف (الصيغة تُعرف بالمحتوى)
//  • «التشغيل التدريجي المريح»: أولوية منخفضة، نسبة تشغيل (duty)، فلتر الخمول، فحص البطارية، إيقاف نظيف
// ============================================================================
#pragma once
#include "rin_bbr.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>
#include <unistd.h>
#if defined(__linux__)
#  include <sys/syscall.h>
#endif

namespace rin::bbr::file {
namespace fs = std::filesystem;

inline bool read(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary); if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf(); out = ss.str(); return true;
}
inline bool writeAtomic(const fs::path& dst, const std::string& data) {
    fs::path tmp = dst; tmp += ".bbr-tmp." + std::to_string(getpid());
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) return false;
        f.write(data.data(), std::streamsize(data.size())); f.flush();
        if (!f) { std::error_code e; fs::remove(tmp, e); return false; }
    }
    std::error_code ec;
    if (fs::exists(dst, ec)) fs::permissions(tmp, fs::status(dst, ec).permissions(), ec);
    fs::rename(tmp, dst, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}
inline double freeRatio(const fs::path& p) {
    struct statvfs s; std::error_code ec; fs::path q = fs::absolute(p, ec);
    if (statvfs(q.c_str(), &s) != 0) { q = q.parent_path(); if (statvfs(q.c_str(), &s) != 0) return -1; }
    return s.f_blocks ? double(s.f_bavail) / double(s.f_blocks) : -1;
}
inline bool headMagic(const fs::path& p, char (&m)[4]) {
    std::ifstream f(p, std::ios::binary); if (!f) return false;
    f.read(m, 4); return f.gcount() == 4;
}
inline bool isBBRFile(const fs::path& p) { char m[4]; return headMagic(p, m) && !std::memcmp(m, kMagic, 4); }

// مرشّح للضغط؟ (افتراضياً: RBC1/RVM1 فقط؛ all: أي ملف عادي صغير أو كبير ليس BBR)
inline bool candidate(const fs::path& p, bool all, uint64_t* sizeOut = nullptr) {
    std::error_code ec;
    if (fs::is_symlink(p, ec) || !fs::is_regular_file(p, ec)) return false;
    uint64_t sz = fs::file_size(p, ec); if (ec || sz < 64) return false;
    char m[4]; if (!headMagic(p, m) || !std::memcmp(m, kMagic, 4)) return false;
    if (!all && std::memcmp(m, "RBC1", 4) && std::memcmp(m, "RVM1", 4)) return false;
    if (sizeOut) *sizeOut = sz;
    return true;
}
// هل عُدِّل الملف قبل أكثر من idleSec ثانية؟ (لا نلمس ما يُحرَّر الآن)
inline bool idleEnough(const fs::path& p, int64_t idleSec) {
    if (idleSec <= 0) return true;
    std::error_code ec; auto t = fs::last_write_time(p, ec); if (ec) return false;
    return (fs::file_time_type::clock::now() - t) >= std::chrono::seconds(idleSec);
}

struct SqueezeOpts { int level = 0; bool all = false, dry = false; int threads = 0; int64_t idleSec = 0; };
// يُرجع البايتات الموفَّرة (>0)، 0 = تُرك (غير مجدٍ/غير مرشّح)، -1 = خطأ.
inline long long squeeze(const fs::path& p, const SqueezeOpts& o) {
    if (!candidate(p, o.all) || !idleEnough(p, o.idleSec)) return 0;
    std::string in; if (!read(p, in)) return -1;
    Options op; op.threads = o.threads;
    op.level = (o.level >= 1 && o.level <= 9) ? o.level : autoLevel(in.size(), freeRatio(p));
    std::string c;
    try { c = compress(in, op); } catch (...) { return -1; }
    if (c.size() + 16 >= in.size()) return 0;
    if (!o.dry && !writeAtomic(p, c)) return -1;
    return (long long)(in.size() - c.size());
}
inline bool expand(const fs::path& p) {
    std::string in; if (!read(p, in) || !isBBR(in)) return false;
    try { return writeAtomic(p, decompress(in)); } catch (...) { return false; }
}

// ---------------------------------------------------------------- راحة الجهاز
inline void lowPriority() {   // الخيط/العملية الحالية: أقل أولوية CPU وI/O
    (void)!nice(19);
#if defined(__linux__) && defined(SYS_ioprio_set)
    syscall(SYS_ioprio_set, 1 /*PROCESS*/, 0, (3 << 13) /*IDLE class*/);
#endif
}
// بطارية تفرغ وتحت minPct؟ (لا توجد بطارية/لا صلاحية قراءة ← false)
inline bool batteryLow(int minPct = 20) {
    std::error_code ec;
    for (auto& d : fs::directory_iterator("/sys/class/power_supply", ec)) {
        std::string type, status, cap;
        auto rd = [&](const char* n, std::string& v) { std::ifstream f(d.path() / n); if (f) std::getline(f, v); };
        rd("type", type); if (type != "Battery") continue;
        rd("status", status); rd("capacity", cap);
        if (status == "Discharging" && !cap.empty() && std::atoi(cap.c_str()) < minPct) return true;
    }
    return false;
}
inline int64_t parseDuration(const std::string& s, int64_t dflt = 0) {   // 30s / 10m / 2h / 1d / رقم = ثوانٍ
    if (s.empty()) return dflt;
    char* e = nullptr; double v = std::strtod(s.c_str(), &e); if (e == s.c_str()) return dflt;
    switch (*e) { case 'm': v *= 60; break; case 'h': v *= 3600; break; case 'd': v *= 86400; break; default: break; }
    return (int64_t)v;
}

// يحافظ على نسبة تشغيل ≤ duty% : بعد كل وحدة عمل ينام بما يلزم (على شرائح 50ms لسرعة الاستجابة للإيقاف).
struct Pacer {
    int duty = 100; std::chrono::steady_clock::time_point t0;
    void begin() { t0 = std::chrono::steady_clock::now(); }
    void end(const std::atomic<bool>* stop = nullptr) {
        if (duty >= 100 || duty < 1) return;
        auto w = std::chrono::steady_clock::now() - t0;
        auto sleepFor = std::min<std::chrono::steady_clock::duration>(w * (100 - duty) / duty, std::chrono::seconds(3));
        auto until = std::chrono::steady_clock::now() + sleepFor;
        while (std::chrono::steady_clock::now() < until) {
            if (stop && stop->load()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
};

}  // namespace rin::bbr::file
