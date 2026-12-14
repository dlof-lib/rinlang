// indsin/rin_indsin_dom.h — «Rin هي JS لـ indsin» في المحرّك الأصلي (C++)
//
// يمنح شيفرة Rin وصولاً حيّاً إلى شجرة Strand للجلسة الجارية — كما يمنح DOM شيفرة JS وصولاً إلى HTML:
//
//   fun setup() {
//     let b = document.byId("inc");                     // مقبض عنصر (خريطة {id, kind}) أو nil
//     element.set(b, "label", "زيادة");                  // أو element.set(b, {bg: "#0a0", radius: 12})
//     element.on(b, "tap", fun(ev) { print(ev.x, ev.y); });
//     let row = element.append(document.byId("list"), ui("Text", {id: "row", text: "عنصر"}));
//     element.remove(row);
//   }
//   document.ready(setup);                              // بعد بناء الواجهة (كـ DOMContentLoaded)
//
// ما تكتبه الدوال يمرّ على نفس Fabric الذي يرسمه المحرّك: تغيّر الخاصية ⇒ إعادة تجزئة وتخطيط ⇒ رسم جديد
// على كل المضيفين (أندرويد/سطح المكتب/CLI/HTML) بلا شيفرة خاصة بكل منصّة.
// الحالة (State) تعيش في الجلسة، و«current()» يحدّد الجلسة التي تخاطبها الدوال أثناء نداء مضيف واحد (Scope).
#pragma once
#include "rin_indsin_strand.h"
#include "rin_indsin_eval.h"
#include "rin_indsin_rinbridge.h"
#include "../rin_interpreter.h"
#include <algorithm>
#include <functional>
#include <unordered_set>
#include <string>
#include <vector>

namespace indsin {
namespace dom {

struct State {
    StrandPtr root;                 // جذر Fabric الحالي (يُحدَّث عند كل نداء مضيف)
    bool ready = false;             // true بعد بناء الواجهة؛ قبلها لا يوجد document
    bool dirty = false;             // تغيّرت خاصية/بنية ⇒ يلزم recomputeHashes + relayout
    bool structural = false;        // أُضيف/حُذف عنصر ⇒ يلزم rebuildIndex أيضاً
    struct Handler { std::string target, event; rin::Value fn; };
    std::vector<Handler> handlers;  // element.on(el, ev, fn)
    std::vector<rin::Value> readyQ; // document.ready(fn) قبل جهوزية الواجهة
    std::unordered_set<std::string> pending; // أسماء عناصر قيد الإنشاء داخل append واحد
    WarpScope* warp = nullptr;      // خلايا warp للجلسة: warp.get/set من Rin (جسر Rin ⇄ warp)
    std::vector<std::string> warpChanged; // خلايا كتبتها Rin ولم تُطبَّق على الواجهة بعد
    std::string lastError;          // آخر خطأ من document.ready/مؤقّت/معالج — يصل إلى الغلاف كحقل domError
};
inline State*& current() { thread_local State* p = nullptr; return p; }
struct Scope {
    State* prev;
    explicit Scope(State* s) : prev(current()) { current() = s; }
    ~Scope() { current() = prev; }
};

inline State& need(int line = 0) {
    State* s = current();
    if (!s || !s->root || !s->ready)
        throw rin::RinError("indsin DOM is not ready yet: wrap this code in document.ready(fun() { … })", line);
    return *s;
}

// ---------------------------------------------------------------- قيم
inline rin::Value strv(const std::string& s) { return rin::Value::string(s); }
inline std::string tagOf(const StrandPtr& s) {
    if (!s->sourceTag.empty()) return s->sourceTag;
    if (!s->customTag.empty()) return s->customTag;
    return strandKindName(s->kind);
}
inline rin::Value handleOf(const StrandPtr& s) {
    auto m = std::make_shared<rin::MapData>();
    m->push_back({strv("id"), strv(s->name)});
    m->push_back({strv("kind"), strv(tagOf(s))});
    return rin::Value::makeMap(m);
}
inline rin::Value mapGet(const rin::Value& m, const std::string& key) {
    if (m.type != rin::Value::Type::MAP || !m.map) return rin::Value::nil();
    for (auto& kv : *m.map) if (kv.first.type == rin::Value::Type::STRING && kv.first.str == key) return kv.second;
    return rin::Value::nil();
}
inline StrandPtr strandOf(const rin::Value& h, int line) {
    State& st = need(line);
    std::string name;
    if (h.type == rin::Value::Type::STRING) name = h.str;
    else if (h.type == rin::Value::Type::MAP) { rin::Value id = mapGet(h, "id"); if (id.type == rin::Value::Type::STRING) name = id.str; }
    if (name.empty()) throw rin::RinError("element: expected an element handle from document.byId(...) / query(...)", line);
    StrandPtr s = findById(st.root, name);
    if (!s) throw rin::RinError("element `" + name + "` no longer exists", line);
    return s;
}
inline rin::Value toRin(const Value& v) { return indsinToRinValue(v); }
inline Value toIndsin(const rin::Value& v) { return rinToIndsinValue(v); }

// "text" على Button/MenuItem/TabItem هي label في الوسوم
inline std::string realKey(const StrandPtr& s, const std::string& key) {
    if (key == "text" && !s->attr("text") && s->attr("label")) return "label";
    if (key == "disabled") return "disabled";
    return key;
}
inline void setAttr(State& st, const StrandPtr& s, std::string key, const rin::Value& v) {
    key = realKey(s, key);
    Value nv = toIndsin(v);
    for (auto& a : s->attrs) if (a.key == key) { a.value = nv; a.rawExpr = nullptr; st.dirty = true; return; }   // rawExpr=nullptr ⇒ يثبت فوق ربط warp
    ResolvedAttr ra; ra.key = key; ra.value = nv; s->attrs.push_back(ra); st.dirty = true;
}
inline rin::Value getAttr(const StrandPtr& s, std::string key) {
    if (key == "id") return strv(s->name);
    if (key == "kind") return strv(tagOf(s));
    key = realKey(s, key);
    if (auto a = s->attr(key)) return toRin(*a);
    return rin::Value::nil();
}

// ---------------------------------------------------------------- محدّدات: #id · Kind · Kind#id · وصف بالمسافة (سليل)
struct SelPart { std::string kind, id; };
inline std::vector<SelPart> parseSel(const std::string& sel) {
    std::vector<SelPart> parts; std::string tok;
    auto flush = [&] {
        if (tok.empty()) return;
        SelPart p; size_t h = tok.find('#');
        if (h == std::string::npos) p.kind = tok; else { p.kind = tok.substr(0, h); p.id = tok.substr(h + 1); }
        if (p.kind == "*") p.kind.clear();
        parts.push_back(p); tok.clear();
    };
    for (char c : sel) { if (c == ' ' || c == '\t' || c == '>') flush(); else tok += c; }
    flush(); return parts;
}
inline bool lowerEq(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
    return true;
}
inline bool matchPart(const StrandPtr& s, const SelPart& p) {
    if (!p.id.empty() && s->name != p.id) return false;
    if (!p.kind.empty() && !lowerEq(tagOf(s), p.kind) && !lowerEq(strandKindName(s->kind), p.kind)) return false;
    return true;
}
inline void collect(const StrandPtr& s, const std::vector<SelPart>& parts, size_t idx, std::vector<StrandPtr>& out, bool first) {
    // DFS: idx = أول جزء لم يُطابَق بعد من أسلاف المحدّد؛ آخر جزء يُطابَق على العنصر نفسه
    for (auto& c : s->children) {
        size_t next = idx;
        if (matchPart(c, parts[idx])) { if (idx + 1 == parts.size()) { out.push_back(c); if (first) return; } else next = idx + 1; }
        collect(c, parts, next, out, first);
        if (first && !out.empty()) return;
    }
}
inline std::vector<StrandPtr> query(const StrandPtr& scope, const std::string& sel, bool first) {
    std::vector<StrandPtr> out; auto parts = parseSel(sel);
    if (parts.empty() || !scope) return out;
    if (scope && parts.size() == 1 && matchPart(scope, parts[0]) && scope->screenRoot) out.push_back(scope);
    if (first && !out.empty()) return out;
    collect(scope, parts, 0, out, first);
    return out;
}

// ---------------------------------------------------------------- بناء عناصر جديدة من ui(kind, props, children)
inline StrandPtr buildFromSpec(State& st, const rin::Value& spec, const std::string& parentName, int idx, int line) {
    if (spec.type == rin::Value::Type::STRING || spec.type == rin::Value::Type::NUMBER) {
        auto m = std::make_shared<rin::MapData>(); auto p = std::make_shared<rin::MapData>();
        p->push_back({strv("text"), spec});
        m->push_back({strv("kind"), strv("Text")}); m->push_back({strv("props"), rin::Value::makeMap(p)});
        return buildFromSpec(st, rin::Value::makeMap(m), parentName, idx, line);
    }
    rin::Value kindV = mapGet(spec, "kind");
    if (kindV.type != rin::Value::Type::STRING)
        throw rin::RinError("append: expected a node created with ui(kind, props, children)", line);
    auto s = std::make_shared<Strand>();
    s->kind = strandKindFromTag(kindV.str); s->sourceTag = kindV.str;
    if (s->kind == StrandKind::CUSTOM) s->customTag = kindV.str;
    rin::Value props = mapGet(spec, "props");
    std::string name;
    if (props.type == rin::Value::Type::MAP && props.map) {
        for (auto& kv : *props.map) {
            if (kv.first.type != rin::Value::Type::STRING) continue;
            if (kv.second.type == rin::Value::Type::FUNCTION) continue;      // معالجات الأحداث: element.on
            if (kv.first.str == "id") { name = kv.second.toDisplayString(); continue; }
            ResolvedAttr ra; ra.key = kv.first.str; ra.value = toIndsin(kv.second); s->attrs.push_back(ra);
        }
    }
    rin::Value idV = mapGet(spec, "id"); if (name.empty() && idV.type == rin::Value::Type::STRING) name = idV.str;
    if (name.empty()) name = "dom";
    if (findById(st.root, name) || st.pending.count(name)) {                  // مكرّر ⇒ لاحقة -2 -3… كما في نسخة المتصفح
        std::string base = name; int k = 2;
        do { name = base + "-" + std::to_string(k++); } while (findById(st.root, name) || st.pending.count(name));
    }
    st.pending.insert(name);
    s->name = name; s->id = deriveId(parentName, name, idx, s->kind);
    rin::Value kids = mapGet(spec, "children");
    if (kids.type == rin::Value::Type::ARRAY && kids.array) {
        int i = 0;
        for (auto& k : *kids.array) {
            if (k.type == rin::Value::Type::NIL) continue;
            if ((k.type == rin::Value::Type::STRING || k.type == rin::Value::Type::NUMBER) && !s->attr("text") && !s->attr("label") && s->children.empty()) {
                ResolvedAttr ra; ra.key = (s->kind == StrandKind::BUTTON ? "label" : "text"); ra.value = toIndsin(k); s->attrs.push_back(ra); continue;
            }
            s->children.push_back(buildFromSpec(st, k, s->name, i++, line));
        }
    }
    return s;
}
inline StrandPtr parentOf(const StrandPtr& root, const StrandPtr& target) {
    if (!root) return nullptr;
    for (auto& c : root->children) { if (c == target) return root; if (auto p = parentOf(c, target)) return p; }
    return nullptr;
}
inline void dropHandlers(State& st, const StrandPtr& s) {
    st.handlers.erase(std::remove_if(st.handlers.begin(), st.handlers.end(), [&](const State::Handler& h) { return h.target == s->name; }), st.handlers.end());
    for (auto& c : s->children) dropHandlers(st, c);
}

// ---------------------------------------------------------------- إطلاق معالجات element.on على مسار النقر
inline size_t arityOf(const rin::Value& fn) {
    if (fn.type == rin::Value::Type::FUNCTION && fn.function && fn.function->declaration) return fn.function->declaration->params.size();
    return 1;
}
/** يشغّل معالجات `event` المسجَّلة على عناصر path (من الورقة إلى الجذر، مع الفقاعة). يعيد عدد ما شُغِّل؛ error يحمل أول خطأ */
inline int fire(State& st, rin::Interpreter& interp, const std::string& event, const std::vector<StrandPtr>& path,
                double x, double y, std::string& error, const std::string* value = nullptr) {
    int ran = 0;
    for (auto& s : path) {
        // نسخة لأن المعالج قد يضيف/يحذف معالجات
        std::vector<rin::Value> fns;
        for (auto& h : st.handlers) if (h.target == s->name && h.event == event) fns.push_back(h.fn);
        for (auto& fn : fns) {
            auto m = std::make_shared<rin::MapData>();
            m->push_back({strv("type"), strv(event)});
            m->push_back({strv("target"), handleOf(path.empty() ? s : path.front())});
            m->push_back({strv("current"), handleOf(s)});
            m->push_back({strv("x"), rin::Value::num(x)});
            m->push_back({strv("y"), rin::Value::num(y)});
            if (value) m->push_back({strv("value"), strv(*value)});
            std::vector<rin::Value> args; if (arityOf(fn) >= 1) args.push_back(rin::Value::makeMap(m));
            try { interp.callValue(fn, args, 0); ran++; }
            catch (const rin::RinError& e) { if (error.empty()) error = e.message; }
        }
    }
    return ran;
}
inline void runReady(State& st, rin::Interpreter& interp, std::string& error) {
    st.ready = true;
    auto q = std::move(st.readyQ); st.readyQ.clear();
    for (auto& fn : q) {
        std::vector<rin::Value> args;
        try { interp.callValue(fn, args, 0); }
        catch (const rin::RinError& e) { if (error.empty()) error = e.message; }
    }
}

} // namespace dom
} // namespace indsin
