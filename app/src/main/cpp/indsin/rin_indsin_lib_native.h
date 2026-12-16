// indsin/rin_indsin_lib_native.h — جسر الدوال الأصلية لمكتبات indsin إلى مفسّر Rin (docs/indsin_libraries.md §الدوال الأصلية).
//
// دوال المكتبة التي سجّلتها plugins (C/C++ ساكنة أو ديناميكية، أو C# عبر C API) تصير دوالَّ مضيف باسم "<lib>.<fn>"
// فتُستدعى من Rin ومن قيم السمات:   {acme.slug(title)}.
// الوسائط والنتيجة تُنقَل كـ JSON (ABI v1 في rin_indsin_plugin.h) فلا تتشارك اللغات ذاكرة.
#pragma once
#include "rin_indsin_lib.h"
#include "../rin_interpreter.h"

namespace indsin {
namespace lib {

inline std::string valueToJson(const rin::Value& v, int depth = 0) {
    using T = rin::Value::Type;
    if (depth > 32) return "null";
    switch (v.type) {
        case T::NUMBER: return json::numStr(v.number);
        case T::STRING: return json::quote(v.str);
        case T::BOOL: return v.boolean ? "true" : "false";
        case T::ARRAY: {
            std::string r = "[";
            if (v.array) { bool f = true; for (const auto& x : *v.array) { r += (f ? "" : ",") + valueToJson(x, depth + 1); f = false; } }
            return r + "]";
        }
        case T::MAP: {
            std::string r = "{";
            if (v.map) { bool f = true; for (const auto& kv : *v.map) { r += (f ? "" : ",") + json::quote(kv.first.toDisplayString()) + ":" + valueToJson(kv.second, depth + 1); f = false; } }
            return r + "}";
        }
        default: return "null";
    }
}

inline rin::Value jsonToValue(const json::Value& j) {
    using rin::Value;
    switch (j.t) {
        case json::Value::T::Num: return Value::num(j.n);
        case json::Value::T::Str: return Value::string(j.s);
        case json::Value::T::Bool: return Value::boolean_(j.b);
        case json::Value::T::Arr: {
            auto a = std::make_shared<rin::ArrayData>();
            for (auto& x : j.a) a->push_back(jsonToValue(x));
            return Value::makeArray(a);
        }
        case json::Value::T::Obj: {
            auto m = std::make_shared<rin::MapData>();
            for (auto& kv : j.o) m->push_back({Value::string(kv.first), jsonToValue(kv.second)});
            return Value::makeMap(m);
        }
        default: return Value::nil();
    }
}

// يسجّل كل دوال plugins المحمَّلة في المفسّر. آمن للتكرار.
inline void registerLibraryNatives(rin::Interpreter& interp) {
    std::vector<NativeFn> fns;
    { auto& s = state(); std::lock_guard<std::recursive_mutex> g(s.mu); fns = s.natives; }
    for (const NativeFn& nf : fns) {
        const std::string full = nf.lib + "." + nf.name;
        const indsin_native_fn fn = nf.fn;
        void* user = nf.user;
        interp.registerHostNative(full, [full, fn, user](std::vector<rin::Value>& args, int line) -> rin::Value {
            std::vector<std::string> js;
            js.reserve(args.size());
            for (auto& a : args) js.push_back(valueToJson(a));
            std::vector<const char*> ptrs;
            for (auto& s : js) ptrs.push_back(s.c_str());
            int status = 0;
            const char* res = fn(user, (int)ptrs.size(), ptrs.data(), &status);
            std::string out = res ? res : "null";
            if (status != 0) throw rin::RinError("'" + full + "': " + out, line);
            try { return jsonToValue(json::parse(out)); }
            catch (const json::ParseError& e) { throw rin::RinError("'" + full + "' أعادت JSON غير صالح (" + e.what() + "): " + out, line); }
        });
    }
}

} // namespace lib
} // namespace indsin
