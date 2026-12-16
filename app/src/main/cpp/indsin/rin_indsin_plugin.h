/* indsin/rin_indsin_plugin.h — الواجهة العامة (C ABI) لكتابة مكتبات indsin الأصلية بلغة C/C++/C# (docs/indsin_libraries.md).
 *
 * ملف مستقل تماماً (لا يتضمّن شيئاً من المحرّك). الدوال الأصلية تُسجَّل باسم مكتبتها وتُستدعى من Rin ومن قيم السمات:
 *      <Use lib="acme" />      ثم       <Text>{acme.slug("Hello World")}</Text>
 *
 * العقد (ABI v1): الوسائط والنتيجة نصوص JSON — فتعمل نفس الواجهة من C وC++ وC# (P/Invoke) وأي لغة أخرى بلا مشاركة ذاكرة.
 *      const char* fn(void* user, int argc, const char* const* args_json, int* status)
 *   - args_json[i] قيمة JSON واحدة (رقم/نص/منطقي/null/مصفوفة/كائن).
 *   - النتيجة نص JSON يبقى صالحاً حتى الاستدعاء التالي لنفس الدالة (الـ plugin يملكه).
 *   - *status = 0 نجاح، وغير ذلك خطأ: النتيجة حينها رسالة الخطأ (نص عادي).
 *
 * طريقتان للتحميل:
 *   1) ساكنة (تُحزَم مع التطبيق؛ الوحيدة المسموحة على أندرويد):  INDSIN_PLUGIN_STATIC(acme) { ... }
 *   2) ديناميكية (سطح المكتب/CLI): مكتبة مشتركة تصدّر indsin_plugin_init، وتُحمَّل فقط إذا سُمح بالأصلي صراحةً
 *      (INDSIN_ALLOW_NATIVE=1 أو --allow-native) لأن تحميلها = تنفيذ شيفرة.
 */
#ifndef RIN_INDSIN_PLUGIN_H
#define RIN_INDSIN_PLUGIN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define INDSIN_PLUGIN_ABI 1

#if defined(_WIN32)
#define INDSIN_PLUGIN_EXPORT __declspec(dllexport)
#else
#define INDSIN_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

typedef struct IndsinHost IndsinHost; /* مُبهَم: يملكه المحرّك */
typedef const char* (*indsin_native_fn)(void* user, int argc, const char* const* args_json, int* status);

typedef struct IndsinHostApi {
    uint32_t abi;     /* يساوي INDSIN_PLUGIN_ABI */
    uint32_t size;    /* sizeof(IndsinHostApi) للتوافق المستقبلي */
    /* يسجّل lib.name؛ يعيد 0 عند النجاح */
    int (*register_fn)(IndsinHost* host, const char* lib, const char* name, indsin_native_fn fn, void* user);
    /* level: 0 info · 1 warn · 2 error */
    void (*log)(IndsinHost* host, int level, const char* message);
} IndsinHostApi;

/* نقطة الدخول التي تصدّرها المكتبة المشتركة (التحميل الديناميكي). تعيد 0 عند النجاح. */
typedef int (*indsin_plugin_init_t)(const IndsinHostApi* api, IndsinHost* host);
#define INDSIN_PLUGIN_INIT_SYMBOL "indsin_plugin_init"

/* سجلّ المكوّنات الساكنة (يطبّقه المحرّك). */
typedef int (*indsin_static_init_t)(const IndsinHostApi* api, IndsinHost* host);
INDSIN_PLUGIN_EXPORT void indsin_plugin_register_static(const char* lib, indsin_static_init_t init);

#ifdef __cplusplus
} /* extern "C" */

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace indsin {
namespace plugin {

/* واجهة C++ مريحة: الدالة تستلم وسائطها كنصوص JSON وتعيد نص JSON. */
using Args = std::vector<std::string>;
using Fn = std::function<std::string(const Args&)>;

struct Error {
    std::string message;
};

inline std::string jstr(const std::string& v) {
    std::string o = "\"";
    for (unsigned char c : v) {
        if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c;
    }
    return o + "\"";
}
inline std::string jnum(double d) {
    if (d == (long long)d && d > -1e15 && d < 1e15) return std::to_string((long long)d);
    char b[40]; snprintf(b, sizeof b, "%.15g", d); return b;
}
/* قراءة وسيط: رقم أو نص (النص يُفكّ عنه الاقتباس والهروب الأساسي). */
inline double argNum(const Args& a, size_t i, double dflt = 0) {
    return i < a.size() ? std::strtod(a[i].c_str(), nullptr) : dflt;
}
inline std::string argStr(const Args& a, size_t i) {
    if (i >= a.size()) return "";
    const std::string& s = a[i];
    if (s.size() < 2 || s[0] != '"') return s;
    std::string o;
    for (size_t k = 1; k + 1 < s.size(); ++k) {
        if (s[k] != '\\' || k + 2 >= s.size() + 0) { o += s[k]; continue; }
        char e = s[++k];
        o += e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e;
    }
    return o;
}

class Library {
public:
    Library(const IndsinHostApi* api, IndsinHost* host, std::string name) : api_(api), host_(host), name_(std::move(name)) {}
    /* lib.fn("slug", [](const Args& a){ return jstr(...); }); */
    Library& fn(const std::string& name, Fn f) {
        auto* slot = new Slot{std::move(f), {}};
        api_->register_fn(host_, name_.c_str(), name.c_str(), &Library::thunk, slot);
        return *this;
    }
    /* اختصارات للدوال الرقمية/النصية الشائعة */
    Library& num1(const std::string& name, double (*f)(double)) { return fn(name, [f](const Args& a) { return jnum(f(argNum(a, 0))); }); }
    Library& num2(const std::string& name, double (*f)(double, double)) { return fn(name, [f](const Args& a) { return jnum(f(argNum(a, 0), argNum(a, 1))); }); }
    Library& str1(const std::string& name, std::string (*f)(const std::string&)) { return fn(name, [f](const Args& a) { return jstr(f(argStr(a, 0))); }); }

private:
    struct Slot { Fn f; std::string out; };
    static const char* thunk(void* user, int argc, const char* const* args, int* status) {
        auto* sl = static_cast<Slot*>(user);
        Args a; for (int i = 0; i < argc; ++i) a.emplace_back(args[i]);
        try { sl->out = sl->f(a); *status = 0; }
        catch (const Error& e) { sl->out = e.message; *status = 1; }
        catch (const std::exception& e) { sl->out = e.what(); *status = 1; }
        return sl->out.c_str();
    }
    const IndsinHostApi* api_; IndsinHost* host_; std::string name_;
};

} // namespace plugin
} // namespace indsin

/* ديناميكي: يُكتب مرة واحدة في ملف .cpp يُبنى مكتبةً مشتركة.
 *   INDSIN_PLUGIN_MODULE("acme") { lib.fn("hello", [](const indsin::plugin::Args&) { return indsin::plugin::jstr("hi"); }); } */
#define INDSIN_PLUGIN_MODULE(LIBNAME)                                                                       \
    static void indsin_plugin_body_(indsin::plugin::Library& lib);                                         \
    extern "C" INDSIN_PLUGIN_EXPORT int indsin_plugin_init(const IndsinHostApi* api, IndsinHost* host) {    \
        if (!api || api->abi != INDSIN_PLUGIN_ABI) return 1;                                               \
        indsin::plugin::Library lib(api, host, LIBNAME);                                                   \
        indsin_plugin_body_(lib);                                                                           \
        return 0;                                                                                           \
    }                                                                                                       \
    static void indsin_plugin_body_(indsin::plugin::Library& lib)

/* ساكن: يُترجَم مع التطبيق (أندرويد/CLI) ويُسجَّل وقت بدء البرنامج. */
#define INDSIN_PLUGIN_STATIC(LIBNAME)                                                                       \
    static void indsin_static_body_##LIBNAME(indsin::plugin::Library& lib);                                \
    static int indsin_static_init_##LIBNAME(const IndsinHostApi* api, IndsinHost* host) {                  \
        indsin::plugin::Library lib(api, host, #LIBNAME);                                                  \
        indsin_static_body_##LIBNAME(lib);                                                                  \
        return 0;                                                                                           \
    }                                                                                                       \
    namespace { struct IndsinStaticReg_##LIBNAME {                                                          \
        IndsinStaticReg_##LIBNAME() { indsin_plugin_register_static(#LIBNAME, &indsin_static_init_##LIBNAME); } \
    } indsin_static_reg_##LIBNAME; }                                                                        \
    static void indsin_static_body_##LIBNAME(indsin::plugin::Library& lib)

#endif /* __cplusplus */
#endif /* RIN_INDSIN_PLUGIN_H */
