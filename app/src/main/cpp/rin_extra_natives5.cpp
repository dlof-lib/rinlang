// ============================================================================
//  rin_extra_natives5.cpp — عائلة `#`: الدوال الأصلية #sed #sum #diff #add #to #swap
// ----------------------------------------------------------------------------
//  دفعة خامسة فوق rin_extra_natives.cpp / 2 / 3 / 4 دون تعديل أي منها. تُسجَّل من
//  Interpreter::registerNativesExtra5() وتُضمَّن (#include) في نهاية rin_interpreter.cpp،
//  فتدخل كل أهداف البناء (APK / CLI / WASM / CI) تلقائياً بلا أي تعديل في ملفات البناء.
//
//  أسماؤها تبدأ بـ `#` (يقرؤها Lexer كـ IDENT يحتفظ بالعلامة)، فلا تتعارض مع أي دالة/متغيّر
//  موجود مسبقاً (مثل sum الأصلية التي بقيت كما هي). الشرح الكامل: docs/hash-family.md
//
//    #sed(text, "s/pat/repl/flags")        |  #sed(text, pattern, repl[, flags])
//    #sum(a, b, [c, d], {x: 1} ...)        |  مجموع أرقام/مصفوفات/قيم قواميس (متداخلة)
//    #diff(a, b)                           |  فرق أرقام / فرق مصفوفات / فروق قواميس
//    #add(target, ...)                     |  جمع أرقام / دمج نصوص / إضافة لمصفوفة أو قاموس
//    #to(from, to[, step])                 |  مدى شامل للطرفين (يغذّي for (let i in A to B))
//    #swap(arr, i, j) | #swap(a, b)        |  تبديل عنصرين في مكانهما / إرجاع [b, a]
// ============================================================================
#include "rin_interpreter.h"
#include "rin_termimg.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <regex>
#include <unordered_set>

namespace rin {
namespace extra5 {

using Args = std::vector<Value>;

static Value A5(std::vector<Value> v) { return Value::makeArray(std::make_shared<ArrayData>(std::move(v))); }

static RinError err5(int line, const std::string& msg) {
    return diagErr(diag::Code::E0004_InvalidType, line, msg);
}
static void argc5(const char* fn, const Args& a, size_t lo, size_t hi, int line) {
    if (a.size() < lo || a.size() > hi)
        throw diagErr(diag::Code::E0007_InvalidArguments, line,
                      std::string("'") + fn + "' expects " + (lo == hi ? std::to_string(lo) : std::to_string(lo) + " to " + (hi == SIZE_MAX ? std::string("many") : std::to_string(hi))) +
                          " argument(s) but got " + std::to_string(a.size()));
}

// ---- #sed ------------------------------------------------------------------------------------
// استبدال على طريقة sed: الافتراضي أول تطابق فقط، والعلم g لكل التطابقات، والعلم i لتجاهل حالة الأحرف.
// في نص الاستبدال: & = التطابق كله، \1..\9 = مجموعات الالتقاط، \& = & حرفية، \n = سطر جديد، \\ = \ .
static std::string sedFormat(const std::string& repl) {
    std::string out;
    for (size_t i = 0; i < repl.size(); ++i) {
        char c = repl[i];
        if (c == '\\' && i + 1 < repl.size()) {
            char n = repl[++i];
            if (n >= '1' && n <= '9') { out += '$'; out += n; }
            else if (n == '&') out += '&';
            else if (n == 'n') out += '\n';
            else if (n == 't') out += '\t';
            else if (n == '\\') out += '\\';
            else out += n;
        } else if (c == '&') out += "$&";
        else if (c == '$') out += "$$";
        else out += c;
    }
    return out;
}

static std::string sedApply(const std::string& text, const std::string& pattern, const std::string& repl,
                            const std::string& flags, int line) {
    bool global = false, icase = false;
    for (char f : flags) {
        if (f == 'g' || f == 'G') global = true;
        else if (f == 'i' || f == 'I') icase = true;
        else throw diagErr(diag::Code::E0007_InvalidArguments, line,
                           std::string("'#sed': علم غير معروف '") + f + "' — المتاح: g (كل التطابقات) و i (تجاهل حالة الأحرف)");
    }
    std::string pat = icase && !(pattern.size() >= 2 && pattern[1] == ':') ? "i:" + pattern : pattern;
    std::regex re = compileRinRegex(pat, "#sed", line);
    auto fl = std::regex_constants::format_default;
    if (!global) fl |= std::regex_constants::format_first_only;
    return std::regex_replace(text, re, sedFormat(repl), fl);
}

// يفكّ سكربت sed مثل  s/a/b/g  أو  s|a|b|  أو  s#a#b#i  (الفاصل أي حرف بعد s؛ \فاصل = حرفي).
static bool sedParseScript(const std::string& script, std::string& pat, std::string& repl, std::string& flags) {
    if (script.size() < 4 || script[0] != 's') return false;
    char d = script[1];
    if (std::isalnum(static_cast<unsigned char>(d)) || d == '\\' || d == ' ') return false;
    std::vector<std::string> parts(1);
    for (size_t i = 2; i < script.size(); ++i) {
        char c = script[i];
        if (c == '\\' && i + 1 < script.size() && script[i + 1] == d) { parts.back() += d; ++i; continue; }
        if (c == '\\' && i + 1 < script.size()) { parts.back() += c; parts.back() += script[++i]; continue; }
        if (c == d && parts.size() < 3) { parts.emplace_back(); continue; }
        parts.back() += c;
    }
    if (parts.size() != 3) return false;
    pat = parts[0]; repl = parts[1]; flags = parts[2];
    return true;
}

static Value sedValue(const Value& v, const std::string& pat, const std::string& repl, const std::string& flags, int line) {
    if (v.type == Value::Type::STRING) return Value::string(sedApply(v.str, pat, repl, flags, line));
    if (v.type == Value::Type::ARRAY) {
        std::vector<Value> out;
        out.reserve(v.array->size());
        for (auto& e : *v.array) out.push_back(sedValue(e, pat, repl, flags, line));
        return A5(std::move(out));
    }
    throw err5(line, "'#sed' expects text (or an array of text), found `" + v.typeName() + "`");
}

// ---- #sum ------------------------------------------------------------------------------------
static void sumInto(const Value& v, double& total, int depth, int line) {
    if (depth > 64) throw err5(line, "'#sum': nesting is too deep");
    switch (v.type) {
        case Value::Type::NUMBER: total += v.number; return;
        case Value::Type::ARRAY: for (auto& e : *v.array) sumInto(e, total, depth + 1, line); return;
        case Value::Type::MAP: for (auto& kv : *v.map) sumInto(kv.second, total, depth + 1, line); return;
        default:
            throw err5(line, "'#sum' can only add numbers (also inside arrays/maps), found `" + v.typeName() + "`");
    }
}

// ---- #diff -----------------------------------------------------------------------------------
static Value diffValues(const Value& a, const Value& b, int line) {
    if (a.type == Value::Type::NUMBER && b.type == Value::Type::NUMBER) return Value::num(a.number - b.number);
    if (a.type == Value::Type::ARRAY && b.type == Value::Type::ARRAY) {
        std::vector<Value> out;
        for (auto& x : *a.array) {
            bool found = false;
            for (auto& y : *b.array) if (valuesEqual(x, y)) { found = true; break; }
            if (!found) out.push_back(x);
        }
        return A5(std::move(out));
    }
    if (a.type == Value::Type::MAP && b.type == Value::Type::MAP) {
        // كل مفتاح تختلف قيمته أو يغيب من أحد الطرفين -> مفتاح: [قيمة_a, قيمة_b] (nil للغائب)
        auto out = std::make_shared<MapData>();
        auto find = [](const MapData& m, const Value& k) -> const Value* {
            for (auto& kv : m) if (valuesEqual(kv.first, k)) return &kv.second;
            return nullptr;
        };
        for (auto& kv : *a.map) {
            const Value* other = find(*b.map, kv.first);
            if (!other || !valuesEqual(kv.second, *other))
                out->push_back({kv.first, A5({kv.second, other ? *other : Value::nil()})});
        }
        for (auto& kv : *b.map)
            if (!find(*a.map, kv.first)) out->push_back({kv.first, A5({Value::nil(), kv.second})});
        return Value::makeMap(out);
    }
    throw err5(line, "'#diff' compares two numbers, two arrays or two maps; found `" + a.typeName() + "` and `" + b.typeName() + "`");
}

// ---- #swap -----------------------------------------------------------------------------------
static size_t swapIndex(const Value& idx, size_t n, int line) {
    if (idx.type != Value::Type::NUMBER || idx.number != std::floor(idx.number))
        throw err5(line, "'#swap': an index must be a whole number");
    long i = static_cast<long>(idx.number);
    if (i < 0) i += static_cast<long>(n);
    if (i < 0 || i >= static_cast<long>(n))
        throw diagErr(diag::Code::E0035_RuntimeError, line, "'#swap': index " + std::to_string(static_cast<long>(idx.number)) +
                                                             " is out of range for an array of " + std::to_string(n));
    return static_cast<size_t>(i);
}

} // namespace extra5

void Interpreter::registerNativesExtra5() {
    using namespace extra5;

    // imageText(path [, cols=60 [, mode="blocks" [, invert=false [, color=nil]]]]) -> نص الصورة (أسطر مفصولة بـ \n) للطباعة في الطرفية.
    // mode: blocks (= half، كما في `:img`) | ansi256 | shade | ascii | braille . color: true/false/nil(تلقائي: طرفية أو FORCE_COLOR).
    // docs/print-image-terminal.md
    natives["imageText"] = [this](Args& a, int line) -> Value {
        argc5("imageText", a, 1, 5, line);
        if (a[0].type != Value::Type::STRING) throw err5(line, "'imageText': image path must be text");
        int cols = 60;
        if (a.size() > 1 && a[1].type != Value::Type::NIL) {
            if (a[1].type != Value::Type::NUMBER || a[1].number < 1) throw err5(line, "'imageText': cols must be a number >= 1");
            cols = (int)a[1].number;
        }
        std::string mode = "blocks";
        if (a.size() > 2 && a[2].type != Value::Type::NIL) {
            if (a[2].type != Value::Type::STRING) throw err5(line, "'imageText': mode must be text");
            mode = a[2].str;
            if (mode == "half") mode = "blocks";
            if (mode != "blocks" && mode != "ansi256" && mode != "shade" && mode != "ascii" && mode != "braille")
                throw err5(line, "'imageText': unknown mode \"" + mode + "\" (blocks/half, ansi256, shade, ascii, braille)");
        }
        bool invert = a.size() > 3 && a[3].type != Value::Type::NIL && a[3].isTruthy();
        int color = -1;
        if (a.size() > 4 && a[4].type != Value::Type::NIL) color = a[4].isTruthy() ? 1 : 0;
        termimg::Img img; std::string e;
        if (!termimg::decodeFile(resolvePath(a[0].str, line), img, e))
            throw diagErr(diag::Code::E0036_IOFailure, line, "'imageText': " + e + " (" + a[0].str + ")");
        return Value::string(termimg::render(img, cols, mode, invert, color));
    };

    natives["#sed"] = [](Args& a, int line) -> Value {
        argc5("#sed", a, 2, 4, line);
        std::string pat, repl, flags;
        if (a.size() == 2) {
            if (a[1].type != Value::Type::STRING || !sedParseScript(a[1].str, pat, repl, flags))
                throw diagErr(diag::Code::E0007_InvalidArguments, line,
                              "'#sed' with two arguments needs a sed script such as \"s/old/new/g\"; "
                              "or call it as #sed(text, pattern, replacement[, flags])");
        } else {
            if (a[1].type != Value::Type::STRING || a[2].type != Value::Type::STRING)
                throw err5(line, "'#sed': the pattern and the replacement must be text");
            pat = a[1].str; repl = a[2].str;
            if (a.size() == 4) {
                if (a[3].type != Value::Type::STRING) throw err5(line, "'#sed': flags must be text, e.g. \"g\" or \"gi\"");
                flags = a[3].str;
            }
        }
        return sedValue(a[0], pat, repl, flags, line);
    };

    natives["#sum"] = [](Args& a, int line) -> Value {
        double total = 0.0;
        for (auto& v : a) sumInto(v, total, 0, line);
        return Value::num(total);
    };

    natives["#diff"] = [](Args& a, int line) -> Value {
        argc5("#diff", a, 2, 2, line);
        return diffValues(a[0], a[1], line);
    };

    natives["#add"] = [](Args& a, int line) -> Value {
        argc5("#add", a, 2, SIZE_MAX, line);
        const Value& t = a[0];
        if (t.type == Value::Type::NUMBER) {
            double total = t.number;
            for (size_t i = 1; i < a.size(); ++i) {
                if (a[i].type != Value::Type::NUMBER)
                    throw err5(line, "'#add' on a number needs numbers; found `" + a[i].typeName() + "`");
                total += a[i].number;
            }
            return Value::num(total);
        }
        if (t.type == Value::Type::STRING) {
            std::string out = t.str;
            for (size_t i = 1; i < a.size(); ++i) out += a[i].toDisplayString();
            return Value::string(out);
        }
        if (t.type == Value::Type::ARRAY) { // يُعدِّل المصفوفة في مكانها (مثل push) ويُرجعها للتسلسل
            for (size_t i = 1; i < a.size(); ++i) t.array->push_back(a[i]);
            return t;
        }
        if (t.type == Value::Type::MAP) {
            auto setKey = [&](const Value& k, const Value& v) {
                for (auto& kv : *t.map) if (valuesEqual(kv.first, k)) { kv.second = v; return; }
                t.map->push_back({k, v});
            };
            if (a.size() == 2 && a[1].type == Value::Type::MAP) { // #add(map, other) = دمج
                for (auto& kv : *a[1].map) setKey(kv.first, kv.second);
            } else if (a.size() == 3) {                           // #add(map, key, value)
                setKey(a[1], a[2]);
            } else {
                throw diagErr(diag::Code::E0007_InvalidArguments, line,
                              "'#add' on a map takes #add(map, key, value) or #add(map, otherMap)");
            }
            return t;
        }
        throw err5(line, "'#add' works on numbers, text, arrays and maps; found `" + t.typeName() + "`");
    };

    natives["#to"] = [](Args& a, int line) -> Value {
        argc5("#to", a, 2, 3, line);
        for (auto& v : a)
            if (v.type != Value::Type::NUMBER || std::isnan(v.number))
                throw err5(line, "'#to' (A to B [step C]) needs numbers; found `" + v.typeName() + "`");
        double from = a[0].number, to = a[1].number;
        // الخطوة مقدار فقط: الاتجاه يُستنتج من الطرفين (10 #to 4 step 3 => 10, 7, 4)
        double mag = a.size() == 3 ? std::fabs(a[2].number) : 1.0;
        if (mag == 0.0) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'#to': the step cannot be 0");
        double step = from <= to ? mag : -mag;
        double count = std::floor((to - from) / step + 1e-9) + 1.0;
        if (count > 10000000.0)
            throw diagErr(diag::Code::E0035_RuntimeError, line, "'#to': the range would hold more than 10,000,000 items");
        std::vector<Value> out;
        out.reserve(static_cast<size_t>(count));
        for (long i = 0; i < static_cast<long>(count); ++i) out.push_back(Value::num(from + step * static_cast<double>(i)));
        return A5(std::move(out));
    };

    // ------------------------------------------------------------------------------------------
    //  دوال الحلقات (Loops v3 — docs/loops.md): يستدعيها المحلل النحوي عند تفكيك صيغ each الجديدة
    //  (downto / sorted / sorted by / unique). تعمل على نسخة: لا تعدّل المصفوفة الأصلية أبداً.
    // ------------------------------------------------------------------------------------------
    // #downto(from, to[, step]) — عدّ تنازلي شامل للطرفين؛ فارغ إن كان from < to (بخلاف #to الذي يعكس الاتجاه)
    natives["#downto"] = [](Args& a, int line) -> Value {
        argc5("#downto", a, 2, 3, line);
        for (auto& v : a)
            if (v.type != Value::Type::NUMBER || std::isnan(v.number))
                throw err5(line, "'downto' (A downto B [step C]) needs numbers; found `" + v.typeName() + "`");
        double from = a[0].number, to = a[1].number;
        double mag = a.size() == 3 ? std::fabs(a[2].number) : 1.0;
        if (mag == 0.0) throw diagErr(diag::Code::E0007_InvalidArguments, line, "'downto': the step cannot be 0");
        if (from < to) return A5({});
        double count = std::floor((from - to) / mag + 1e-9) + 1.0;
        if (count > 10000000.0)
            throw diagErr(diag::Code::E0035_RuntimeError, line, "'downto': the range would hold more than 10,000,000 items");
        std::vector<Value> out;
        out.reserve(static_cast<size_t>(count));
        for (long i = 0; i < static_cast<long>(count); ++i) out.push_back(Value::num(from - mag * static_cast<double>(i)));
        return A5(std::move(out));
    };

    // عناصر أي مكرَّر مدعوم كنسخة جديدة (مصفوفة / نص -> حروف / قاموس -> مفاتيح / مجموعة)
    static auto loopItems = [](const char* fn, const Value& v, int line) -> std::vector<Value> {
        std::vector<Value> out;
        if (v.type == Value::Type::ARRAY) out = *v.array;
        else if (v.type == Value::Type::STRING) { for (char c : v.str) out.push_back(Value::string(std::string(1, c))); }
        else if (v.type == Value::Type::MAP) { for (auto& kv : *v.map) out.push_back(kv.first); }
        else if (v.type == Value::Type::SET) { if (v.set) out = v.set->items; }
        else throw err5(line, std::string("`each ... ") + fn + "` needs an array, string, map or set; found `" + v.typeName() + "`");
        return out;
    };
    // تحقّق أن كل المفاتيح أرقام أو كلها نصوص (لا خلط) — يُرجع 1=أرقام 2=نصوص 0=فارغ
    static auto keyKind = [](const char* fn, const std::vector<Value>& ks, int line) -> int {
        int kind = 0;
        for (auto& k : ks) {
            int c = k.type == Value::Type::NUMBER ? 1 : k.type == Value::Type::STRING ? 2 : -1;
            if (c < 0 || (kind && c != kind))
                throw diagErr(diag::Code::E0035_RuntimeError, line,
                              std::string("`") + fn + "` needs every item/key to be a number or every one a string (no mixing, no other types)");
            kind = c;
        }
        return kind;
    };
    // #sorted(items[, desc]) — ترتيب ثابت (stable) على نسخة
    natives["#sorted"] = [](Args& a, int line) -> Value {
        argc5("#sorted", a, 1, 2, line);
        auto items = loopItems("sorted", a[0], line);
        bool desc = a.size() == 2 && a[1].isTruthy();
        int kind = keyKind("sorted", items, line);
        if (kind == 1) std::stable_sort(items.begin(), items.end(), [desc](const Value& x, const Value& y) { return desc ? x.number > y.number : x.number < y.number; });
        else if (kind == 2) std::stable_sort(items.begin(), items.end(), [desc](const Value& x, const Value& y) { return desc ? x.str > y.str : x.str < y.str; });
        return A5(std::move(items));
    };
    // #sortby(items, keys[, desc]) — ترتيب العناصر بحسب مصفوفة مفاتيح موازية (key = تعبير بعد sorted by)
    natives["#sortby"] = [](Args& a, int line) -> Value {
        argc5("#sortby", a, 2, 3, line);
        auto items = loopItems("sorted by", a[0], line);
        if (a[1].type != Value::Type::ARRAY || a[1].array->size() != items.size())
            throw err5(line, "'sorted by' internal error: keys do not match items");
        const auto& ks = *a[1].array;
        bool desc = a.size() == 3 && a[2].isTruthy();
        int kind = keyKind("sorted by", ks, line);
        std::vector<size_t> idx(items.size());
        for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
        if (kind == 1) std::stable_sort(idx.begin(), idx.end(), [&](size_t x, size_t y) { return desc ? ks[x].number > ks[y].number : ks[x].number < ks[y].number; });
        else if (kind == 2) std::stable_sort(idx.begin(), idx.end(), [&](size_t x, size_t y) { return desc ? ks[x].str > ks[y].str : ks[x].str < ks[y].str; });
        std::vector<Value> out;
        out.reserve(items.size());
        for (size_t i : idx) out.push_back(items[i]);
        return A5(std::move(out));
    };
    // #unique(items) — يحذف التكرار ويحفظ ترتيب أول ظهور (أرقام/نصوص بتجزئة O(n)، وغيرها بـ valuesEqual)
    natives["#unique"] = [](Args& a, int line) -> Value {
        argc5("#unique", a, 1, 1, line);
        auto items = loopItems("unique", a[0], line);
        std::vector<Value> out;
        std::unordered_set<double> seenNum;
        std::unordered_set<std::string> seenStr;
        for (auto& v : items) {
            if (v.type == Value::Type::NUMBER) { if (seenNum.insert(v.number).second) out.push_back(v); }
            else if (v.type == Value::Type::STRING) { if (seenStr.insert(v.str).second) out.push_back(v); }
            else {
                bool dup = false;
                for (auto& o : out) if (valuesEqual(o, v)) { dup = true; break; }
                if (!dup) out.push_back(v);
            }
        }
        return A5(std::move(out));
    };

    // #tail(items, n) — آخر n عنصر (n أكبر من الطول ⇒ الكل)
    natives["#tail"] = [](Args& a, int line) -> Value {
        argc5("#tail", a, 2, 2, line);
        auto items = loopItems("tail", a[0], line);
        if (a[1].type != Value::Type::NUMBER || a[1].number < 0 || a[1].number != std::floor(a[1].number))
            throw diagErr(diag::Code::E0035_RuntimeError, line, "`tail` needs a non-negative integer");
        size_t n = (size_t)a[1].number;
        if (n >= items.size()) return A5(std::move(items));
        return A5(std::vector<Value>(items.end() - (std::ptrdiff_t)n, items.end()));
    };
    // #cycle(items, n) — المصدر مكرَّرًا n مرة (سقف أمان 50 مليون عنصر)
    natives["#cycle"] = [](Args& a, int line) -> Value {
        argc5("#cycle", a, 2, 2, line);
        auto items = loopItems("cycle", a[0], line);
        if (a[1].type != Value::Type::NUMBER || a[1].number < 0 || a[1].number != std::floor(a[1].number))
            throw diagErr(diag::Code::E0035_RuntimeError, line, "`cycle` needs a non-negative integer");
        double total = a[1].number * (double)items.size();
        if (total > 50000000.0)
            throw diagErr(diag::Code::E0035_RuntimeError, line, "`cycle` would create more than 50,000,000 items");
        std::vector<Value> out;
        out.reserve((size_t)total);
        for (size_t r = 0; r < (size_t)a[1].number; ++r) out.insert(out.end(), items.begin(), items.end());
        return A5(std::move(out));
    };

    natives["#swap"] = [](Args& a, int line) -> Value {
        argc5("#swap", a, 2, 3, line);
        if (a.size() == 2) return A5({a[1], a[0]}); // #swap(a, b) -> [b, a]  (لتبديل متغيّرين فعلاً: `#swap a, b;`)
        if (a[0].type == Value::Type::ARRAY) {
            size_t i = swapIndex(a[1], a[0].array->size(), line), j = swapIndex(a[2], a[0].array->size(), line);
            std::swap((*a[0].array)[i], (*a[0].array)[j]);
            return a[0];
        }
        if (a[0].type == Value::Type::MAP) {
            Value *p = nullptr, *q = nullptr;
            for (auto& kv : *a[0].map) {
                if (!p && valuesEqual(kv.first, a[1])) p = &kv.second;
                if (!q && valuesEqual(kv.first, a[2])) q = &kv.second;
            }
            if (!p || !q) throw diagErr(diag::Code::E0035_RuntimeError, line, "'#swap': both keys must exist in the map");
            std::swap(*p, *q);
            return a[0];
        }
        throw err5(line, "'#swap' with 3 arguments works on an array or a map; found `" + a[0].typeName() + "`");
    };
}

} // namespace rin
