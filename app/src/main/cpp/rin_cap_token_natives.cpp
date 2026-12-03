// rin_cap_token_natives.cpp — توكنات الصلاحيات (capability / session tokens)
#include "rin_cap_token_natives.h"
#include "rin_interpreter.h"
#include <chrono>
#include <sstream>
#include <random>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace rin {

namespace tokimpl {

// ---- أدوات توافق مع Value الحالية (MapData = قائمة أزواج) ----
static const Value* tokFind(const MapData& m, const char* k) { return m.findValue(Value::string(k)); }
static bool tokHas(const MapData& m, const char* k) { return tokFind(m, k) != nullptr; }
static Value tokGet(const MapData& m, const char* k) { const Value* p = tokFind(m, k); return p ? *p : Value::nil(); }
static void tokPut(MapData& m, const char* k, Value v) { m.put(Value::string(k), v); }
static MapPtr tokNewMap() { return std::make_shared<MapData>(); }

using Args = std::vector<Value>;
using Clock = std::chrono::system_clock;

static int64_t tokNow() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now().time_since_epoch()).count();
}

static std::string tokStr(const Value& v) {
    if (v.type == Value::Type::STRING) return v.str;
    if (v.type == Value::Type::NUMBER) { std::ostringstream o; o << v.number; return o.str(); }
    if (v.type == Value::Type::BOOL) return v.boolean ? "true" : "false";
    return "";
}

static std::string g_secret = "rin-default-token-secret";
static std::mutex g_tokMu;
static std::unordered_set<std::string> g_revoked;
static std::unordered_map<std::string, Value> g_store;

static std::string simpleSig(const std::string& data) {
    // توقيع بسيط غير مشفّر — للسلامة الداخلية فقط
    uint64_t h = 14695981039346656037ull;
    for (char c : g_secret) { h ^= static_cast<uint8_t>(c); h *= 1099511628211ull; }
    for (char c : data) { h ^= static_cast<uint8_t>(c); h *= 1099511628211ull; }
    std::ostringstream o; o << std::hex << h;
    return o.str();
}

static std::string genId() {
    static std::mt19937_64 rng{std::random_device{}()};
    std::ostringstream o;
    o << "tok_" << std::hex << rng() << rng();
    return o.str();
}

static bool isTokenValue(const Value& v) {
    if (v.type != Value::Type::MAP || !v.map) return false;
    const Value* k = tokFind(*v.map, "kind");
    return k && k->type == Value::Type::STRING && k->str == "token";
}

static Value makeToken(const std::string& subject, const std::vector<std::string>& scopes,
                       int64_t expires, const Value& meta, const std::string& issuer, const std::string& id) {
    auto map = tokNewMap();
    tokPut(*map, "kind", Value::string("token"));
    tokPut(*map, "id", Value::string(id));
    tokPut(*map, "subject", Value::string(subject));
    auto sc = std::make_shared<ArrayData>();
    for (auto& s : scopes) sc->push_back(Value::string(s));
    tokPut(*map, "scopes", Value::makeArray(sc));
    tokPut(*map, "meta", (meta.type == Value::Type::MAP) ? meta : Value::makeMap(tokNewMap()));
    tokPut(*map, "issued", Value::num(static_cast<double>(tokNow())));
    tokPut(*map, "expires", (expires > 0) ? Value::num(static_cast<double>(expires)) : Value::nil());
    tokPut(*map, "issuer", Value::string(issuer));
    tokPut(*map, "revoked", Value::boolean_(false));
    std::string payload = id + "|" + subject + "|";
    for (auto& s : scopes) payload += s + ",";
    payload += "|" + std::to_string(expires) + "|" + issuer;
    tokPut(*map, "sig", Value::string(simpleSig(payload)));
    return Value::makeMap(map);
}

static bool tokenOk(const Value& t) {
    if (!isTokenValue(t) || !t.map) return false;
    auto& m = *t.map;
    if (tokHas(m, "revoked") && tokGet(m, "revoked").type == Value::Type::BOOL && tokGet(m, "revoked").boolean)
        return false;
    {
        std::lock_guard<std::mutex> lock(g_tokMu);
        const Value* idit = tokFind(m, "id");
        if (idit && idit->type == Value::Type::STRING &&
            g_revoked.count(idit->str)) return false;
    }
    const Value* exp = tokFind(m, "expires");
    if (exp && exp->type == Value::Type::NUMBER) {
        if (tokNow() >= static_cast<int64_t>(exp->number)) return false;
    }
    // تحقق توقيع مبسّط
    auto id = tokStr(tokGet(m, "id"));
    auto subject = tokStr(tokGet(m, "subject"));
    auto issuer = tokStr(tokGet(m, "issuer"));
    int64_t expires = 0;
    if (tokGet(m, "expires").type == Value::Type::NUMBER) expires = static_cast<int64_t>(tokGet(m, "expires").number);
    std::string payload = id + "|" + subject + "|";
    if (tokGet(m, "scopes").type == Value::Type::ARRAY && tokGet(m, "scopes").array)
        for (auto& s : *tokGet(m, "scopes").array) payload += tokStr(s) + ",";
    payload += "|" + std::to_string(expires) + "|" + issuer;
    const Value* sigit = tokFind(m, "sig");
    if (!sigit || sigit->type != Value::Type::STRING) return false;
    return sigit->str == simpleSig(payload);
}

static bool hasScope(const Value& t, const std::string& scope) {
    if (!isTokenValue(t) || !t.map) return false;
    const Value* it = tokFind(*t.map, "scopes");
    if (!it || it->type != Value::Type::ARRAY || !it->array) return false;
    for (auto& s : *it->array)
        if (tokStr(s) == scope) return true;
    return false;
}

static Value tokenError(const std::string& code, const std::string& body, int line) {
    auto map = tokNewMap();
    tokPut(*map, "kind", Value::string("message"));
    tokPut(*map, "level", Value::string("error"));
    tokPut(*map, "body", Value::string(body));
    tokPut(*map, "code", Value::string(code));
    tokPut(*map, "meta", Value::makeMap(tokNewMap()));
    tokPut(*map, "ts", Value::num(static_cast<double>(tokNow())));
    tokPut(*map, "message", Value::string("[" + code + "] " + body));
    tokPut(*map, "line", Value::num(static_cast<double>(line)));
    return Value::makeMap(map);
}

} // namespace tokimpl
using namespace tokimpl;

void Interpreter::registerNativesCapToken() {

    // token(subject, scopes, opts?)
    natives["token"] = [](Args& a, int line) -> Value {
        if (a.size() < 2) throw diagErr(diag::Code::E0004_InvalidType, line, "'token' expects subject and scopes");
        std::string subject = tokStr(a[0]);
        std::vector<std::string> scopes;
        if (a[1].type == Value::Type::ARRAY && a[1].array) {
            for (auto& s : *a[1].array) scopes.push_back(tokStr(s));
        } else {
            scopes.push_back(tokStr(a[1]));
        }
        int64_t expires = 0;
        Value meta = Value::nil();
        std::string issuer = "app";
        std::string id = genId();
        if (a.size() >= 3 && a[2].type == Value::Type::MAP && a[2].map) {
            auto& o = *a[2].map;
            if (tokHas(o, "ttl") && tokGet(o, "ttl").type == Value::Type::NUMBER)
                expires = tokNow() + static_cast<int64_t>(tokGet(o, "ttl").number * 1000.0);
            if (tokHas(o, "expires") && tokGet(o, "expires").type == Value::Type::NUMBER)
                expires = static_cast<int64_t>(tokGet(o, "expires").number);
            if (tokHas(o, "meta")) meta = tokGet(o, "meta");
            if (tokHas(o, "issuer") && tokGet(o, "issuer").type == Value::Type::STRING) issuer = tokGet(o, "issuer").str;
            if (tokHas(o, "id") && tokGet(o, "id").type == Value::Type::STRING) id = tokGet(o, "id").str;
        }
        return makeToken(subject, scopes, expires, meta, issuer, id);
    };

    natives["is_token"] = [](Args& a, int line) -> Value {
        expectArgs("is_token", a, 1, line);
        return Value::boolean_(isTokenValue(a[0]));
    };

    natives["token_ok"] = [](Args& a, int line) -> Value {
        expectArgs("token_ok", a, 1, line);
        return Value::boolean_(tokenOk(a[0]));
    };

    natives["token_expired"] = [](Args& a, int line) -> Value {
        expectArgs("token_expired", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::boolean_(true);
        const Value* exp = tokFind(*a[0].map, "expires");
        if (!exp || exp->type != Value::Type::NUMBER) return Value::boolean_(false);
        return Value::boolean_(tokNow() >= static_cast<int64_t>(exp->number));
    };

    natives["token_revoked"] = [](Args& a, int line) -> Value {
        expectArgs("token_revoked", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::boolean_(true);
        if (tokHas(*a[0].map, "revoked") && tokGet(*a[0].map, "revoked").boolean) return Value::boolean_(true);
        std::lock_guard<std::mutex> lock(g_tokMu);
        auto id = tokStr(tokGet(*a[0].map, "id"));
        return Value::boolean_(g_revoked.count(id) > 0);
    };

    natives["token_has"] = [](Args& a, int line) -> Value {
        expectArgs("token_has", a, 2, line);
        return Value::boolean_(hasScope(a[0], tokStr(a[1])));
    };

    natives["token_has_all"] = [](Args& a, int line) -> Value {
        expectArgs("token_has_all", a, 2, line);
        if (a[1].type != Value::Type::ARRAY || !a[1].array) return Value::boolean_(false);
        for (auto& s : *a[1].array)
            if (!hasScope(a[0], tokStr(s))) return Value::boolean_(false);
        return Value::boolean_(true);
    };

    natives["token_has_any"] = [](Args& a, int line) -> Value {
        expectArgs("token_has_any", a, 2, line);
        if (a[1].type != Value::Type::ARRAY || !a[1].array) return Value::boolean_(false);
        for (auto& s : *a[1].array)
            if (hasScope(a[0], tokStr(s))) return Value::boolean_(true);
        return Value::boolean_(false);
    };

    natives["token_require"] = [](Args& a, int line) -> Value {
        expectArgs("token_require", a, 2, line);
        if (!tokenOk(a[0]))
            throw ThrowSignal{tokenError("E_TOKEN_INVALID", "token is not valid", line), line};
        if (!hasScope(a[0], tokStr(a[1])))
            throw ThrowSignal{tokenError("E_TOKEN_SCOPE", "missing scope: " + tokStr(a[1]), line), line};
        return Value::boolean_(true);
    };

    natives["token_require_ok"] = [](Args& a, int line) -> Value {
        expectArgs("token_require_ok", a, 1, line);
        if (!tokenOk(a[0]))
            throw ThrowSignal{tokenError("E_TOKEN_INVALID", "token is not valid or expired/revoked", line), line};
        return Value::boolean_(true);
    };

    natives["token_subject"] = [](Args& a, int line) -> Value {
        expectArgs("token_subject", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::nil();
        return tokGet(*a[0].map, "subject");
    };

    natives["token_scopes"] = [](Args& a, int line) -> Value {
        expectArgs("token_scopes", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::nil();
        return tokGet(*a[0].map, "scopes");
    };

    natives["token_meta"] = [](Args& a, int line) -> Value {
        expectArgs("token_meta", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::nil();
        return tokGet(*a[0].map, "meta");
    };

    natives["token_id"] = [](Args& a, int line) -> Value {
        expectArgs("token_id", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::nil();
        return tokGet(*a[0].map, "id");
    };

    natives["token_age"] = [](Args& a, int line) -> Value {
        expectArgs("token_age", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::nil();
        double issued = tokGet(*a[0].map, "issued").number;
        return Value::num((tokNow() - static_cast<int64_t>(issued)) / 1000.0);
    };

    natives["token_remaining"] = [](Args& a, int line) -> Value {
        expectArgs("token_remaining", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::nil();
        const Value* exp = tokFind(*a[0].map, "expires");
        if (!exp || exp->type != Value::Type::NUMBER) return Value::nil();
        double left = (exp->number - static_cast<double>(tokNow())) / 1000.0;
        return Value::num(left > 0 ? left : 0.0);
    };

    natives["token_revoke"] = [](Args& a, int line) -> Value {
        expectArgs("token_revoke", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::boolean_(false);
        tokPut(*a[0].map, "revoked", Value::boolean_(true));
        std::lock_guard<std::mutex> lock(g_tokMu);
        g_revoked.insert(tokStr(tokGet(*a[0].map, "id")));
        return Value::boolean_(true);
    };

    natives["token_refresh"] = [](Args& a, int line) -> Value {
        expectArgsRange("token_refresh", a, 1, 2, line);
        if (!isTokenValue(a[0]) || !a[0].map) throw diagErr(diag::Code::E0004_InvalidType, line, "token_refresh expects a token");
        auto& m = *a[0].map;
        std::vector<std::string> scopes;
        if (tokGet(m, "scopes").type == Value::Type::ARRAY && tokGet(m, "scopes").array)
            for (auto& s : *tokGet(m, "scopes").array) scopes.push_back(tokStr(s));
        int64_t expires = 0;
        if (a.size() >= 2 && a[1].type == Value::Type::NUMBER)
            expires = tokNow() + static_cast<int64_t>(a[1].number * 1000.0);
        else if (tokGet(m, "expires").type == Value::Type::NUMBER) {
            double issued = tokGet(m, "issued").number;
            double oldExp = tokGet(m, "expires").number;
            expires = tokNow() + static_cast<int64_t>(oldExp - issued);
        }
        return makeToken(tokStr(tokGet(m, "subject")), scopes, expires, tokGet(m, "meta"),
                         tokStr(tokGet(m, "issuer")), genId());
    };

    natives["token_narrow"] = [](Args& a, int line) -> Value {
        expectArgs("token_narrow", a, 2, line);
        if (!isTokenValue(a[0]) || !a[0].map) throw diagErr(diag::Code::E0004_InvalidType, line, "token_narrow expects a token");
        std::vector<std::string> scopes;
        if (a[1].type == Value::Type::ARRAY && a[1].array)
            for (auto& s : *a[1].array) {
                std::string sc = tokStr(s);
                if (hasScope(a[0], sc)) scopes.push_back(sc);
            }
        else {
            std::string sc = tokStr(a[1]);
            if (hasScope(a[0], sc)) scopes.push_back(sc);
        }
        auto& m = *a[0].map;
        int64_t expires = 0;
        if (tokGet(m, "expires").type == Value::Type::NUMBER) expires = static_cast<int64_t>(tokGet(m, "expires").number);
        return makeToken(tokStr(tokGet(m, "subject")), scopes, expires, tokGet(m, "meta"),
                         tokStr(tokGet(m, "issuer")), genId());
    };

    natives["token_secret"] = [](Args& a, int line) -> Value {
        expectArgs("token_secret", a, 1, line);
        g_secret = tokStr(a[0]);
        return Value::nil();
    };

    natives["token_store"] = [](Args& a, int line) -> Value {
        expectArgs("token_store", a, 1, line);
        if (!isTokenValue(a[0]) || !a[0].map) return Value::boolean_(false);
        std::lock_guard<std::mutex> lock(g_tokMu);
        g_store[tokStr(tokGet(*a[0].map, "id"))] = a[0];
        return Value::boolean_(true);
    };

    natives["token_load"] = [](Args& a, int line) -> Value {
        expectArgs("token_load", a, 1, line);
        std::lock_guard<std::mutex> lock(g_tokMu);
        auto it = g_store.find(tokStr(a[0]));
        return (it != g_store.end()) ? it->second : Value::nil();
    };

    natives["token_list"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_tokMu);
        auto out = std::make_shared<ArrayData>();
        for (auto& kv : g_store) out->push_back(kv.second);
        return Value::makeArray(out);
    };

    natives["token_clear"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_tokMu);
        g_store.clear();
        return Value::nil();
    };

    natives["token_purge_expired"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_tokMu);
        for (auto it = g_store.begin(); it != g_store.end(); ) {
            if (!tokenOk(it->second)) it = g_store.erase(it);
            else ++it;
        }
        return Value::nil();
    };

    natives["token_event"] = [](Args& a, int line) -> Value {
        if (a.size() < 2) throw diagErr(diag::Code::E0004_InvalidType, line, "token_event(token, action, meta?)");
        auto map = tokNewMap();
        tokPut(*map, "kind", Value::string("token-event"));
        tokPut(*map, "level", Value::string("info"));
        tokPut(*map, "action", Value::string(tokStr(a[1])));
        tokPut(*map, "token", a[0]);
        tokPut(*map, "meta", (a.size() >= 3) ? a[2] : Value::makeMap(tokNewMap()));
        tokPut(*map, "ts", Value::num(static_cast<double>(tokNow())));
        tokPut(*map, "body", Value::string("token " + tokStr(a[1])));
        return Value::makeMap(map);
    };
}

} // namespace rin
