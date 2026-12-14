// ============================================================================
//  rin_expr_host.cpp — واجهة التقييم المعزول لمحرّك indsin (Indsin <-> Rin)
// ----------------------------------------------------------------------------
//  كان indsin يقيّم قيم خصائص @view بمُقيِّم مصغَّر (indsin::evalAttrExpr: أرقام/نصوص + - * /). هذه
//  الدوال تتيح له تفويض أي تعبير Rin آخر إلى المفسّر الحقيقي: عوامل المقارنة والمنطق، النفي، الفهرسة،
//  `.member`، استدعاء الدوال الأصلية و`fun` المعرَّفة، Set/Array/Map ... بدلالات اللغة نفسها.
//  يُضمَّن في نهاية rin_interpreter.cpp (مثل rin_set.cpp) فلا تغيير في ملفات البناء.
// ============================================================================
#include "indsin/rin_indsin_dom.h"
#include "rin_interpreter.h"

namespace rin {

bool Interpreter::lookupGlobal(const std::string& name, Value& out, const std::string& containerName) const {
    if (!containerName.empty()) {
        auto it = containers.find(containerName);
        if (it != containers.end() && it->second) {
            auto v = it->second->values.find(name);
            if (v != it->second->values.end()) { out = v->second; return true; }
        }
    }
    if (!globals) return false;
    auto v = globals->values.find(name);
    if (v == globals->values.end()) return false;
    out = v->second;
    return true;
}

bool Interpreter::isCallableName(const std::string& name) const {
    if (natives.find(name) != natives.end()) return true;
    if (globals) {
        auto v = globals->values.find(name);
        if (v != globals->values.end() && v->second.type == Value::Type::FUNCTION) return true;
    }
    return false;
}

bool Interpreter::evalExpression(const ExprPtr& e, const std::unordered_map<std::string, Value>& locals, Value& out,
                                 std::string& err, const std::string& containerName) {
    if (!e) { err = "empty expression"; return false; }
    EnvPtr parent = globals;
    if (!containerName.empty()) {
        auto it = containers.find(containerName);
        if (it != containers.end() && it->second) parent = it->second;
    }
    if (!parent) { err = "interpreter has no global environment"; return false; }
    auto env = std::make_shared<Environment>(parent);
    for (auto& kv : locals) env->define(kv.first, kv.second);
    try {
        out = evaluate(e, env);
        return true;
    } catch (const RinError& ex) {
        err = ex.message;
    } catch (const std::exception& ex) {
        err = ex.what();
    } catch (...) {
        err = "unknown error";
    }
    return false;
}

} // namespace rin

// ============================================================================
//  التقاط ناتج الطباعة — الأساس الذي يقوم عليه جسر <<...>> في indsin (docs/indsin_bridge.md)
// ----------------------------------------------------------------------------
//  captureOutput(fn, ...args)  → نص: كل ما طبعته fn (print/println...) أثناء استدعائها.
//  capture(fn, ...args)        → map {ok, output, result, error}: لا يرمي أبداً؛ الخطأ يظهر في الحقول.
//  indsin.run(name, ...args)   → نص جاهز للعرض: ناتج الطباعة (بلا سطر جديد أخير)، وإن لم تطبع الدالة شيئاً
//                                 فقيمتها المُعادة. مُخزَّنة بمفتاح (الاسم + الوسائط) فتُنفَّذ مرة واحدة لكل
//                                 وسائط مختلفة فقط — لذا هي الآمنة داخل قيم خصائص @view (نتيجة <<run f(x)>>)،
//                                 وتُعاد عند تغيّر وسيط warp. أخطاؤها تُعاد كنص "⚠ …" بدل إسقاط الواجهة.
//  fn: قيمة دالة، أو اسم (نص) لـ fun معرَّفة في المستوى الأعلى أو لدالة أصلية.
//  تُستعمل كل واحدة وحدها في أي برنامج Rin، لا في indsin فقط.
// ============================================================================
namespace rin {

Value Interpreter::captureCall(const Value& callee, std::vector<Value>& args, int line, std::string& captured) {
    const std::streamoff mark = output.tellp();
    auto restore = [&]() {
        std::string all = output.str();
        captured = all.size() > static_cast<size_t>(mark) ? all.substr(static_cast<size_t>(mark)) : std::string();
        all.resize(std::min(all.size(), static_cast<size_t>(mark)));
        output.str(all);
        output.clear();
        output.seekp(0, std::ios_base::end);
        if (streamMark_ > mark) streamMark_ = mark;
    };
    Value ret;
    try {
        if (callee.type == Value::Type::FUNCTION && callee.function) {
            ret = callFunction(callee.function, args, line);
        } else if (callee.type == Value::Type::STRING) {
            const Value* target = nullptr;
            if (globals) {
                auto it = globals->values.find(callee.str);
                if (it != globals->values.end() && it->second.type == Value::Type::FUNCTION && it->second.function) target = &it->second;
            }
            if (target) {
                ret = callFunction(target->function, args, line);
            } else {
                auto nit = natives.find(callee.str);
                if (nit == natives.end())
                    throw errWithReason(diag::Code::E0007_InvalidArguments, line,
                                        "no function named `" + callee.str + "` to call",
                                        "define it with `fun " + callee.str + "(...) { ... }` at the top level, or pass the function value itself");
                ret = nit->second(args, line);
            }
        } else {
            throw errWithReason(diag::Code::E0007_InvalidArguments, line,
                                "the first argument must be a function or a function name",
                                "got a " + callee.typeName() + " instead");
        }
    } catch (...) {
        restore();
        throw;
    }
    restore();
    return ret;
}


// ---------------------------------------------------------------------------------------------------------
// DOM لـ Rin (indsin/rin_indsin_dom.h): Rin بالنسبة لـ indsin كما JS بالنسبة لـ HTML.
// الدوال تعمل على جلسة indsin الجارية (indsin::dom::current())، وتُعلِّم الحالة dirty فيعيد المضيف التخطيط.
// خارج جلسة (CLI عادي) تفشل بخطأ واضح بدل أن تتجاهل.
// ---------------------------------------------------------------------------------------------------------
void Interpreter::registerNativesDom() {
    using V = Value;
    auto argc = [](const char* fn, std::vector<Value>& a, size_t lo, size_t hi, int line) {
        if (a.size() < lo || a.size() > hi)
            throw RinError(std::string(fn) + "() expects " + std::to_string(lo) + (hi != lo ? ".." + std::to_string(hi) : std::string()) + " argument(s)", line);
    };
    auto strArg = [](const char* fn, std::vector<Value>& a, size_t i, int line) -> std::string {
        if (a[i].type != V::Type::STRING) throw RinError(std::string(fn) + "(): argument " + std::to_string(i + 1) + " must be a string", line);
        return a[i].str;
    };
    auto arr = [](const std::vector<indsin::StrandPtr>& v) {
        auto out = std::make_shared<ArrayData>();
        for (auto& s : v) out->push_back(indsin::dom::handleOf(s));
        return V::makeArray(out);
    };

    natives["ui"] = [argc](std::vector<Value>& a, int line) -> Value {      // ui(kind, props?, children?) — عقدة تُمرَّر إلى element.append
        argc("ui", a, 1, 3, line);
        auto m = std::make_shared<MapData>();
        m->push_back({V::string("kind"), a[0]});
        m->push_back({V::string("props"), a.size() > 1 ? a[1] : V::makeMap(std::make_shared<MapData>())});
        m->push_back({V::string("children"), a.size() > 2 ? a[2] : V::makeArray(std::make_shared<ArrayData>())});
        return V::makeMap(m);
    };
    natives["document.ready"] = [this, argc](std::vector<Value>& a, int line) -> Value {
        argc("document.ready", a, 1, 1, line);
        indsin::dom::State* st = indsin::dom::current();
        if (st && st->ready) { std::vector<Value> none; callValue(a[0], none, line); }
        else if (st) st->readyQ.push_back(a[0]);
        else throw RinError("document.ready(): no indsin session is running", line);
        return V::nil();
    };
    natives["document.byId"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("document.byId", a, 1, 1, line);
        auto& st = indsin::dom::need(line); std::string id = strArg("document.byId", a, 0, line);
        if (!id.empty() && id[0] == '#') id.erase(0, 1);
        auto s = indsin::findById(st.root, id);
        return s ? indsin::dom::handleOf(s) : V::nil();
    };
    natives["document.query"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("document.query", a, 1, 1, line);
        auto& st = indsin::dom::need(line);
        auto r = indsin::dom::query(st.root, strArg("document.query", a, 0, line), true);
        return r.empty() ? V::nil() : indsin::dom::handleOf(r[0]);
    };
    natives["document.queryAll"] = [argc, strArg, arr](std::vector<Value>& a, int line) -> Value {
        argc("document.queryAll", a, 1, 1, line);
        auto& st = indsin::dom::need(line);
        return arr(indsin::dom::query(st.root, strArg("document.queryAll", a, 0, line), false));
    };
    natives["element.get"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("element.get", a, 2, 2, line);
        return indsin::dom::getAttr(indsin::dom::strandOf(a[0], line), strArg("element.get", a, 1, line));
    };
    natives["element.set"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {   // element.set(el, key, value) | element.set(el, {k: v, …})
        argc("element.set", a, 2, 3, line);
        auto s = indsin::dom::strandOf(a[0], line); auto& st = indsin::dom::need(line);
        if (a.size() == 2) {
            if (a[1].type != V::Type::MAP || !a[1].map) throw RinError("element.set(el, map) expects a map of properties", line);
            for (auto& kv : *a[1].map) if (kv.first.type == V::Type::STRING) indsin::dom::setAttr(st, s, kv.first.str, kv.second);
        } else indsin::dom::setAttr(st, s, strArg("element.set", a, 1, line), a[2]);
        return a[0];
    };
    natives["element.children"] = [argc, arr](std::vector<Value>& a, int line) -> Value {
        argc("element.children", a, 1, 1, line);
        return arr(indsin::dom::strandOf(a[0], line)->children);
    };
    natives["element.query"] = [argc, strArg, arr](std::vector<Value>& a, int line) -> Value {
        argc("element.query", a, 2, 2, line);
        auto r = indsin::dom::query(indsin::dom::strandOf(a[0], line), strArg("element.query", a, 1, line), true);
        return r.empty() ? V::nil() : indsin::dom::handleOf(r[0]);
    };
    natives["element.queryAll"] = [argc, strArg, arr](std::vector<Value>& a, int line) -> Value {
        argc("element.queryAll", a, 2, 2, line);
        return arr(indsin::dom::query(indsin::dom::strandOf(a[0], line), strArg("element.queryAll", a, 1, line), false));
    };
    natives["element.on"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {   // element.on(el, "tap"|"longpress"|"doubletap", fn)
        argc("element.on", a, 3, 3, line);
        auto s = indsin::dom::strandOf(a[0], line); auto& st = indsin::dom::need(line);
        if (a[2].type != V::Type::FUNCTION) throw RinError("element.on(el, event, fn): fn must be a function", line);
        std::string ev = strArg("element.on", a, 1, line);
        if (ev == "click" || ev == "press") ev = "tap";
        st.handlers.push_back({s->name, ev, a[2]});
        return a[0];
    };
    natives["element.off"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("element.off", a, 1, 2, line);
        auto s = indsin::dom::strandOf(a[0], line); auto& st = indsin::dom::need(line);
        std::string ev = a.size() > 1 ? strArg("element.off", a, 1, line) : std::string();
        size_t before = st.handlers.size();
        st.handlers.erase(std::remove_if(st.handlers.begin(), st.handlers.end(), [&](const indsin::dom::State::Handler& h) { return h.target == s->name && (ev.empty() || h.event == ev); }), st.handlers.end());
        return V::num((double)(before - st.handlers.size()));
    };
    natives["element.append"] = [argc](std::vector<Value>& a, int line) -> Value {      // element.append(parent, ui(...)) → مقبض العنصر الجديد
        argc("element.append", a, 2, 2, line);
        auto parent = indsin::dom::strandOf(a[0], line); auto& st = indsin::dom::need(line);
        st.pending.clear();
        auto child = indsin::dom::buildFromSpec(st, a[1], parent->name, (int)parent->children.size(), line);
        st.pending.clear();
        parent->children.push_back(child); st.dirty = st.structural = true;
        return indsin::dom::handleOf(child);
    };
    natives["element.remove"] = [argc](std::vector<Value>& a, int line) -> Value {
        argc("element.remove", a, 1, 1, line);
        auto s = indsin::dom::strandOf(a[0], line); auto& st = indsin::dom::need(line);
        auto p = indsin::dom::parentOf(st.root, s);
        if (!p) throw RinError("element.remove(): cannot remove the root element", line);
        p->children.erase(std::remove(p->children.begin(), p->children.end(), s), p->children.end());
        indsin::dom::dropHandlers(st, s); st.dirty = st.structural = true;
        return V::nil();
    };
    // ---- جسر Rin ⇄ warp: دوال Rin تقرأ/تكتب خلايا warp (كانت الخلايا لا تُكتب إلا من معالجات الوسوم) ----
    natives["warp.has"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("warp.has", a, 1, 1, line);
        auto& st = indsin::dom::need(line); return V::boolean_(st.warp && st.warp->has(strArg("warp.has", a, 0, line)));
    };
    natives["warp.get"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("warp.get", a, 1, 1, line);
        auto* st = indsin::dom::current(); std::string n = strArg("warp.get", a, 0, line);
        if (!st || !st->warp || !st->warp->has(n)) throw RinError("warp.get(): `" + n + "` is not a warp cell", line);
        return indsin::dom::toRin(st->warp->get(n));
    };
    natives["warp.set"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {      // warp.set("n", 5) ⇒ تُحدَّث كل خاصية تقرأ n
        argc("warp.set", a, 2, 2, line);
        auto* st = indsin::dom::current(); std::string n = strArg("warp.set", a, 0, line);
        if (!st || !st->warp) throw RinError("warp.set(): no indsin session is running", line);
        if (!st->warp->has(n)) throw RinError("warp.set(): `" + n + "` is not a warp cell (declare <warp " + n + "={…} />)", line);
        st->warp->set(n, indsin::dom::toIndsin(a[1]));
        if (std::find(st->warpChanged.begin(), st->warpChanged.end(), n) == st->warpChanged.end()) st->warpChanged.push_back(n);
        return a[1];
    };
    natives["warp.toggle"] = [argc, strArg](std::vector<Value>& a, int line) -> Value {
        argc("warp.toggle", a, 1, 1, line);
        auto* st = indsin::dom::current(); std::string n = strArg("warp.toggle", a, 0, line);
        if (!st || !st->warp || !st->warp->has(n)) throw RinError("warp.toggle(): `" + n + "` is not a warp cell", line);
        rin::Value cur = indsin::dom::toRin(st->warp->get(n));
        bool b = !(cur.type == V::Type::BOOL ? cur.boolean : (cur.type != V::Type::NIL && cur.toDisplayString() != "0" && cur.toDisplayString() != "false" && !cur.toDisplayString().empty()));
        st->warp->set(n, indsin::dom::toIndsin(V::boolean_(b)));
        if (std::find(st->warpChanged.begin(), st->warpChanged.end(), n) == st->warpChanged.end()) st->warpChanged.push_back(n);
        return V::boolean_(b);
    };
    natives["warp.names"] = [](std::vector<Value>&, int line) -> Value {
        auto& st = indsin::dom::need(line); auto out = std::make_shared<ArrayData>();
        if (st.warp) { std::vector<std::string> ns; for (auto& kv : st.warp->cells) ns.push_back(kv.first); std::sort(ns.begin(), ns.end()); for (auto& n : ns) out->push_back(V::string(n)); }
        return V::makeArray(out);
    };
    // ---- مؤقّتات document.* = مجدوِل timers.* نفسه (يُنبَض مع tick المضيف؛ الدالة قد تستعمل warp.set وelement.*) ----
    natives["document.after"] = [this](std::vector<Value>& a, int line) -> Value { return natives["timers.after"](a, line); };
    natives["document.every"] = [this](std::vector<Value>& a, int line) -> Value { return natives["timers.every"](a, line); };
    natives["document.cancel"] = [this](std::vector<Value>& a, int line) -> Value { return natives["timers.cancel"](a, line); };
    natives["element.clear"] = [argc](std::vector<Value>& a, int line) -> Value {
        argc("element.clear", a, 1, 1, line);
        auto s = indsin::dom::strandOf(a[0], line); auto& st = indsin::dom::need(line);
        for (auto& c : s->children) indsin::dom::dropHandlers(st, c);
        s->children.clear(); st.dirty = st.structural = true;
        return a[0];
    };
}

void Interpreter::registerNativesCapture() {
    natives["captureOutput"] = [this](std::vector<Value>& a, int line) -> Value {
        if (a.empty()) throw errWithReason(diag::Code::E0007_InvalidArguments, line, "captureOutput() needs a function (or its name)", "usage: captureOutput(fn, arg1, arg2, ...)");
        std::vector<Value> rest(a.begin() + 1, a.end());
        std::string out;
        captureCall(a[0], rest, line, out);
        return Value::string(out);
    };
    natives["capture"] = [this](std::vector<Value>& a, int line) -> Value {
        if (a.empty()) throw errWithReason(diag::Code::E0007_InvalidArguments, line, "capture() needs a function (or its name)", "usage: capture(fn, arg1, arg2, ...)");
        std::vector<Value> rest(a.begin() + 1, a.end());
        std::string out, err;
        Value ret = Value::nil();
        bool ok = true;
        try { ret = captureCall(a[0], rest, line, out); }
        catch (const RinError& e) { ok = false; err = e.message; }
        auto m = std::make_shared<MapData>();
        m->push_back({Value::string("ok"), Value::boolean_(ok)});
        m->push_back({Value::string("output"), Value::string(out)});
        m->push_back({Value::string("result"), ret});
        m->push_back({Value::string("error"), Value::string(err)});
        return Value::makeMap(m);
    };
    natives["indsin.run"] = [this](std::vector<Value>& a, int line) -> Value {
        if (a.empty() || a[0].type != Value::Type::STRING)
            throw errWithReason(diag::Code::E0007_InvalidArguments, line, "indsin.run() needs a function name as a string", "usage: indsin.run(\"report\", arg1, ...)");
        std::string key = a[0].str;
        for (size_t i = 1; i < a.size(); ++i) key += std::string("\x1f") + a[i].typeName() + ":" + a[i].toDisplayString();
        auto hit = runCache_.find(key);
        if (hit != runCache_.end()) return Value::string(hit->second);
        std::vector<Value> rest(a.begin() + 1, a.end());
        std::string out, text;
        try {
            Value ret = captureCall(a[0], rest, line, out);
            while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
            text = out.empty() && ret.type != Value::Type::NIL ? ret.toDisplayString() : out;
        } catch (const RinError& e) {
            text = "\xE2\x9A\xA0 " + e.message;
        }
        runCache_[key] = text;
        return Value::string(text);
    };
}

} // namespace rin
