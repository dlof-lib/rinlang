// rin_audit_natives.cpp — تدقيق الصلاحيات
#include "rin_audit_natives.h"
#include "rin_interpreter.h"
#include <chrono>
#include <deque>
#include <mutex>
#include <sstream>

namespace rin {

namespace audimpl {

// ---- أدوات توافق مع Value الحالية (MapData = قائمة أزواج) ----
static const Value* audFind(const MapData& m, const char* k) { return m.findValue(Value::string(k)); }
static bool audHas(const MapData& m, const char* k) { return audFind(m, k) != nullptr; }
static Value audGet(const MapData& m, const char* k) { const Value* p = audFind(m, k); return p ? *p : Value::nil(); }
static void audPut(MapData& m, const char* k, Value v) { m.put(Value::string(k), v); }
static MapPtr audNewMap() { return std::make_shared<MapData>(); }

using Args = std::vector<Value>;
using Clock = std::chrono::system_clock;

static int64_t audNow() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now().time_since_epoch()).count();
}

static std::string audStr(const Value& v) {
    if (v.type == Value::Type::STRING) return v.str;
    if (v.type == Value::Type::NUMBER) { std::ostringstream o; o << v.number; return o.str(); }
    if (v.type == Value::Type::BOOL) return v.boolean ? "true" : "false";
    return "";
}

static std::mutex g_audMu;
static std::deque<Value> g_auditLog;
static size_t g_auditLimit = 500;
static bool g_auditEnabled = false;
static std::string g_auditLevel = "minimal"; // minimal | detailed | full
static bool g_emitDenies = false;

static bool isAuditValue(const Value& v) {
    if (v.type != Value::Type::MAP || !v.map) return false;
    const Value* k = audFind(*v.map, "kind");
    return k && k->type == Value::Type::STRING && k->str == "audit";
}

static Value makeAudit(const std::string& action, const std::string& result,
                       const std::string& subject, const std::string& scope,
                       const std::string& tokenId, const std::string& reason,
                       const Value& meta) {
    auto map = audNewMap();
    audPut(*map, "kind", Value::string("audit"));
    audPut(*map, "id", Value::string("aud_" + std::to_string(audNow())));
    audPut(*map, "ts", Value::num(static_cast<double>(audNow())));
    audPut(*map, "action", Value::string(action));
    audPut(*map, "result", Value::string(result));
    audPut(*map, "subject", Value::string(subject));
    audPut(*map, "scope", Value::string(scope));
    audPut(*map, "token_id", Value::string(tokenId));
    audPut(*map, "container", Value::nil());
    audPut(*map, "function", Value::nil());
    audPut(*map, "reason", Value::string(reason));
    audPut(*map, "meta", (meta.type == Value::Type::MAP) ? meta : Value::makeMap(audNewMap()));
    return Value::makeMap(map);
}

static void pushAudit(const Value& e) {
    if (!g_auditEnabled) return;
    std::lock_guard<std::mutex> lock(g_audMu);
    g_auditLog.push_front(e);
    while (g_auditLog.size() > g_auditLimit) g_auditLog.pop_back();
}

static std::string extractSubject(const Value& t) {
    if (t.type == Value::Type::MAP && t.map && audHas(*t.map, "subject"))
        return audStr(audGet(*t.map, "subject"));
    return "";
}

static std::string extractTokenId(const Value& t) {
    if (t.type == Value::Type::MAP && t.map && audHas(*t.map, "id"))
        return audStr(audGet(*t.map, "id"));
    return "";
}

} // namespace audimpl
using namespace audimpl;

void Interpreter::registerNativesAudit() {

    natives["audit_on"] = [](Args&, int) -> Value {
        g_auditEnabled = true;
        return Value::boolean_(true);
    };
    natives["audit_off"] = [](Args&, int) -> Value {
        g_auditEnabled = false;
        return Value::boolean_(false);
    };
    natives["audit_enabled"] = [](Args&, int) -> Value {
        return Value::boolean_(g_auditEnabled);
    };

    natives["audit_level"] = [](Args& a, int line) -> Value {
        expectArgs("audit_level", a, 1, line);
        g_auditLevel = audStr(a[0]);
        return Value::nil();
    };

    natives["audit_limit"] = [](Args& a, int line) -> Value {
        expectArgs("audit_limit", a, 1, line);
        double n = asNumber(a[0], "audit_limit", line);
        if (n < 1) n = 1;
        g_auditLimit = static_cast<size_t>(n);
        return Value::nil();
    };

    natives["audit_log"] = [](Args& a, int line) -> Value {
        expectArgs("audit_log", a, 1, line);
        if (a[0].type != Value::Type::MAP || !a[0].map)
            throw diagErr(diag::Code::E0004_InvalidType, line, "audit_log expects a map");
        auto map = std::make_shared<MapData>(*a[0].map);
        audPut(*map, "kind", Value::string("audit"));
        if (!audHas(*map, "ts")) audPut(*map, "ts", Value::num(static_cast<double>(audNow())));
        if (!audHas(*map, "id")) audPut(*map, "id", Value::string("aud_" + std::to_string(audNow())));
        Value e = Value::makeMap(map);
        pushAudit(e);
        return e;
    };

    natives["audit_check"] = [this](Args& a, int line) -> Value {
        expectArgs("audit_check", a, 2, line);
        // يستدعي token_has إن وُجد
        bool ok = false;
        auto it = natives.find("token_has");
        if (it != natives.end()) {
            Args args = {a[0], a[1]};
            Value r = it->second(args, line);
            ok = (r.type == Value::Type::BOOL && r.boolean);
        }
        std::string result = ok ? "allow" : "deny";
        Value entry = makeAudit("check", result, extractSubject(a[0]), audStr(a[1]),
                                extractTokenId(a[0]), ok ? "" : "missing scope", Value::nil());
        pushAudit(entry);
        return Value::boolean_(ok);
    };

    natives["audit_require"] = [this](Args& a, int line) -> Value {
        expectArgs("audit_require", a, 2, line);
        auto it = natives.find("token_require");
        bool ok = true;
        std::string reason;
        try {
            if (it != natives.end()) {
                Args args = {a[0], a[1]};
                it->second(args, line);
            }
        } catch (...) {
            ok = false;
            reason = "missing scope or invalid token";
            Value entry = makeAudit("require", "deny", extractSubject(a[0]), audStr(a[1]),
                                    extractTokenId(a[0]), reason, Value::nil());
            pushAudit(entry);
            throw;
        }
        Value entry = makeAudit("require", "allow", extractSubject(a[0]), audStr(a[1]),
                                extractTokenId(a[0]), "", Value::nil());
        pushAudit(entry);
        return Value::boolean_(true);
    };

    natives["audit_entries"] = [](Args& a, int) -> Value {
        std::lock_guard<std::mutex> lock(g_audMu);
        auto out = std::make_shared<ArrayData>();
        std::string filterResult, filterSubject, filterScope;
        if (!a.empty() && a[0].type == Value::Type::MAP && a[0].map) {
            auto& f = *a[0].map;
            if (audHas(f, "result") && audGet(f, "result").type == Value::Type::STRING) filterResult = audGet(f, "result").str;
            if (audHas(f, "subject") && audGet(f, "subject").type == Value::Type::STRING) filterSubject = audGet(f, "subject").str;
            if (audHas(f, "scope") && audGet(f, "scope").type == Value::Type::STRING) filterScope = audGet(f, "scope").str;
        }
        for (auto& e : g_auditLog) {
            if (!e.map) continue;
            if (!filterResult.empty() && audStr(audGet(*e.map, "result")) != filterResult) continue;
            if (!filterSubject.empty() && audStr(audGet(*e.map, "subject")) != filterSubject) continue;
            if (!filterScope.empty() && audStr(audGet(*e.map, "scope")) != filterScope) continue;
            out->push_back(e);
        }
        return Value::makeArray(out);
    };

    natives["audit_last"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_audMu);
        if (g_auditLog.empty()) return Value::nil();
        return g_auditLog.front();
    };

    natives["audit_count"] = [](Args& a, int) -> Value {
        std::lock_guard<std::mutex> lock(g_audMu);
        if (a.empty()) return Value::num(static_cast<double>(g_auditLog.size()));
        std::string filterResult;
        if (a[0].type == Value::Type::MAP && a[0].map && audHas(*a[0].map, "result"))
            filterResult = audStr(audGet(*a[0].map, "result"));
        size_t n = 0;
        for (auto& e : g_auditLog) {
            if (!filterResult.empty() && e.map && audStr(audGet(*e.map, "result")) != filterResult) continue;
            ++n;
        }
        return Value::num(static_cast<double>(n));
    };

    natives["audit_summary"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_audMu);
        auto map = audNewMap();
        size_t allow = 0, deny = 0;
        auto byScope = audNewMap();
        auto bySubject = audNewMap();
        for (auto& e : g_auditLog) {
            if (!e.map) continue;
            std::string res = audStr(audGet(*e.map, "result"));
            if (res == "allow") ++allow; else if (res == "deny") ++deny;
            std::string sc = audStr(audGet(*e.map, "scope"));
            std::string sub = audStr(audGet(*e.map, "subject"));
            if (!sc.empty()) {
                double c = audGet(*byScope, sc.c_str()).number;
                audPut(*byScope, sc.c_str(), Value::num(c + 1));
            }
            if (!sub.empty()) {
                double c = audGet(*bySubject, sub.c_str()).number;
                audPut(*bySubject, sub.c_str(), Value::num(c + 1));
            }
        }
        audPut(*map, "total", Value::num(static_cast<double>(g_auditLog.size())));
        audPut(*map, "allow", Value::num(static_cast<double>(allow)));
        audPut(*map, "deny", Value::num(static_cast<double>(deny)));
        audPut(*map, "by_scope", Value::makeMap(byScope));
        audPut(*map, "by_subject", Value::makeMap(bySubject));
        return Value::makeMap(map);
    };

    natives["audit_clear"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_audMu);
        g_auditLog.clear();
        return Value::nil();
    };

    natives["audit_purge"] = [](Args& a, int line) -> Value {
        if (a.empty() || a[0].type != Value::Type::MAP) return Value::nil();
        double before = 0;
        if (audHas(*a[0].map, "before") && audGet(*a[0].map, "before").type == Value::Type::NUMBER)
            before = audGet(*a[0].map, "before").number;
        std::lock_guard<std::mutex> lock(g_audMu);
        std::deque<Value> kept;
        for (auto& e : g_auditLog) {
            if (e.map && audGet(*e.map, "ts").type == Value::Type::NUMBER && audGet(*e.map, "ts").number < before)
                continue;
            kept.push_back(e);
        }
        g_auditLog.swap(kept);
        return Value::nil();
    };

    natives["audit_emit_denies"] = [](Args& a, int line) -> Value {
        expectArgs("audit_emit_denies", a, 1, line);
        g_emitDenies = a[0].isTruthy();
        return Value::boolean_(g_emitDenies);
    };

    natives["is_audit"] = [](Args& a, int line) -> Value {
        expectArgs("is_audit", a, 1, line);
        return Value::boolean_(isAuditValue(a[0]));
    };

    // as_message على سجل تدقيق (إعادة استخدام منطق message إن وُجد)
    natives["__audit_as_message"] = [](Args& a, int line) -> Value {
        expectArgs("__audit_as_message", a, 1, line);
        if (!isAuditValue(a[0]) || !a[0].map) return Value::nil();
        auto& m = *a[0].map;
        std::string result = audStr(audGet(m, "result"));
        std::string level = (result == "deny") ? "warning" : "info";
        std::string body = "audit " + audStr(audGet(m, "action")) + " " + result;
        if (!audStr(audGet(m, "scope")).empty()) body += " scope=" + audStr(audGet(m, "scope"));
        auto map = audNewMap();
        audPut(*map, "kind", Value::string("message"));
        audPut(*map, "level", Value::string(level));
        audPut(*map, "body", Value::string(body));
        audPut(*map, "meta", a[0]);
        audPut(*map, "code", Value::string(result == "deny" ? "E_AUDIT_DENY" : "I_AUDIT"));
        audPut(*map, "ts", Value::num(static_cast<double>(audNow())));
        return Value::makeMap(map);
    };
}

} // namespace rin
