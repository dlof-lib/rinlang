// acme_native.cpp — دوال C++ أصلية للمكتبة acme: تُستدعى من indsin/Rin كـ acme.slug(...) الخ.
// بناء ديناميكي:  g++ -std=c++17 -shared -fPIC -I<engine>/indsin acme_native.cpp -o acme_native.so
// أو ساكن: يُترجَم مع التطبيق بتعريف ACME_STATIC (INDSIN_PLUGIN_STATIC).
#include "rin_indsin_plugin.h"
#include <algorithm>
#include <cctype>

using namespace indsin::plugin;

static std::string slugify(const std::string& s) {
    std::string o; bool dash = false;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c >= 0x80) { o += (char)std::tolower(c); dash = false; }
        else if (!dash && !o.empty()) { o += '-'; dash = true; }
    }
    while (!o.empty() && o.back() == '-') o.pop_back();
    return o;
}
static double clamp01(double v) { return std::min(1.0, std::max(0.0, v)); }

#ifdef ACME_STATIC
INDSIN_PLUGIN_STATIC(acme) {
#else
INDSIN_PLUGIN_MODULE("acme") {
#endif
    lib.str1("slug", slugify)
       .num1("clamp01", clamp01)
       .fn("hash", [](const Args& a) {
           unsigned long h = 5381;
           for (unsigned char c : argStr(a, 0)) h = h * 33 + c;
           return jnum((double)(h % 1000000007UL));
       })
       .fn("fail", [](const Args&) -> std::string { throw Error{"boom"}; });
}
