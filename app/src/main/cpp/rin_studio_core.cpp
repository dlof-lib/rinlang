#include "rin_studio_core.h"
#include "rin_preproc.h"
#include "rin_container_processor.h"

#include <algorithm>
#include <mutex>

namespace rin_studio {

namespace { std::mutex g_mu; std::string g_lastBase; bool g_have = false; }

void beginRun(const std::string& baseDir) {
    if (baseDir.empty()) return;
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_have && g_lastBase == baseDir) return;   // لا نعيد كتابة الحالة العامة إن لم يتغيّر المجلد
    auto& dirs = rin::pp::global().opts.includeDirs;
    if (g_have) dirs.erase(std::remove(dirs.begin(), dirs.end(), g_lastBase), dirs.end());  // مجلد المشروع السابق
    if (std::find(dirs.begin(), dirs.end(), baseDir) == dirs.end()) dirs.push_back(baseDir);
    g_lastBase = baseDir;
    g_have = true;
}

std::string containerNotices(const std::vector<rin::StmtPtr>& program) {
    try { return rin::cproc::process(program).notices(); }
    catch (...) { return std::string(); }   // مرحلة استشارية: أي عطل داخلي فيها لا يُسقط التشغيل
}

} // namespace rin_studio
