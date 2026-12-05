// rin_message_layer.cpp — message.layer ↔ @container.api  (docs/message-layer-container-api.md)
//
// يُضمَّن في نهاية rin_interpreter.cpp بعد rin_message_natives.cpp (أسلوب بقية ملفات natives)، ويسجَّل من
// Interpreter::registerNativesMessageLayer(). يحلّ محلّ الملف القديم rin_message_layer_api.cpp الذي كان مكتوباً على
// واجهة Value قديمة وبلا الدالة الأساسية message.layer نفسها.
//
// المنفَّذ:  message.layer · message.layer_info · message.layer_bind · message.from_callapi · message.unwrap
//           message.call/get/post/put/patch/delete (فوق callApi)
// خيارات layer: auth (token_ok قبل الطلب) · audit (audit_log لكل طلب) · emit (emit للرسالة الناتجة).
#include <map>
#include <set>

namespace rin {

namespace layimpl {

static const Value* layFind(const MapData& m, const char* k) { return m.findValue(Value::string(k)); }
static Value layGet(const MapData& m, const char* k) { const Value* q = layFind(m, k); return q ? *q : Value::nil(); }
static void layPut(MapData& m, const char* k, Value v) { m.put(Value::string(k), v); }
static MapPtr layNewMap() { return std::make_shared<MapData>(); }

// الطبقات المفعَّلة: اسم الحاوية ← خيارات layer (لكل مفسّر)
static std::map<std::string, Value>& layerRegistry() { static std::map<std::string, Value> r; return r; }

} // namespace layimpl
using namespace layimpl;

void Interpreter::registerNativesMessageLayer() {
    // message.layer(name, opts?) — يفعّل الطبقة على حاوية API ويحفظ خياراتها
    natives["message.layer"] = [](Args& a, int line) -> Value {
        if (a.empty() || a[0].type != Value::Type::STRING)
            throw diagErr(diag::Code::E0004_InvalidType, line, "message.layer expects the container.api name (string)");
        Value opts = (a.size() >= 2 && a[1].type == Value::Type::MAP) ? a[1] : Value::makeMap(layNewMap());
        layerRegistry()[a[0].str] = opts;
        return Value::boolean_(true);
    };

    // message.from_callapi(response, opts?) — نتيجة callApi → message
    natives["message.from_callapi"] = [](Args& a, int line) -> Value {
        if (a.empty() || a[0].type != Value::Type::MAP || !a[0].map)
            throw diagErr(diag::Code::E0004_InvalidType, line, "message.from_callapi expects the callApi result (map)");
        const MapData& r = *a[0].map;
        Value okV = layGet(r, "ok"), stV = layGet(r, "status");
        bool ok = okV.type == Value::Type::NIL ? true : okV.isTruthy();
        int status = stV.type == Value::Type::NUMBER ? static_cast<int>(stV.number) : 0;
        std::string level, code;
        if (!ok && status == 0) { level = "error"; code = "NET_FAIL"; }
        else {
            code = "HTTP_" + std::to_string(status);
            level = status >= 500 ? "error" : status >= 400 ? "warning" : ok ? "success" : "error";
        }
        Value body = layFind(r, "body") ? layGet(r, "body") : layGet(r, "json");
        // meta = حقول الاستجابة نفسها (status/ok/attempts/…) + api/method/path من opts
        auto meta = std::make_shared<MapData>(r);
        if (a.size() >= 2 && a[1].type == Value::Type::MAP && a[1].map)
            for (auto& kv : *a[1].map) meta->put(kv.first, kv.second);
        if (!layFind(*meta, "status")) layPut(*meta, "status", Value::num(status));
        auto msg = std::make_shared<MapData>();
        layPut(*msg, "kind", Value::string("message"));
        layPut(*msg, "level", Value::string(level));
        layPut(*msg, "body", body);
        layPut(*msg, "meta", Value::makeMap(meta));
        layPut(*msg, "code", Value::string(code));
        layPut(*msg, "ts", Value::num(static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::system_clock::now().time_since_epoch()).count())));
        layPut(*msg, "source", Value::nil());
        layPut(*msg, "tags", Value::makeArray(std::make_shared<ArrayData>()));
        return Value::makeMap(msg);
    };

    // message.unwrap(m) — الاستجابة الأصلية (meta) من رسالة؛ أي قيمة أخرى تُعاد كما هي
    natives["message.unwrap"] = [](Args& a, int line) -> Value {
        expectArgs("message.unwrap", a, 1, line);
        if (a[0].type == Value::Type::MAP && a[0].map && layGet(*a[0].map, "kind").type == Value::Type::STRING &&
            layGet(*a[0].map, "kind").str == "message") {
            Value meta = layGet(*a[0].map, "meta");
            if (meta.type == Value::Type::MAP) return meta;
        }
        return a[0];
    };

    // message.layer_info(name) = apiInfo(name) + حقول layer
    natives["message.layer_info"] = [this](Args& a, int line) -> Value {
        expectArgs("message.layer_info", a, 1, line);
        auto info = std::make_shared<MapData>();
        auto it = natives.find("apiInfo");
        if (it != natives.end()) {
            try { Args ia{a[0]}; Value v = it->second(ia, line); if (v.type == Value::Type::MAP && v.map) info = std::make_shared<MapData>(*v.map); }
            catch (...) {}
        }
        std::string nm = a[0].type == Value::Type::STRING ? a[0].str : std::string();
        auto lr = layerRegistry().find(nm);
        layPut(*info, "layer", Value::boolean_(lr != layerRegistry().end()));
        if (lr != layerRegistry().end()) layPut(*info, "layer_opts", lr->second);
        if (!layFind(*info, "name")) layPut(*info, "name", a[0]);
        return Value::makeMap(info);
    };

    // message.layer_bind(name) — يفعّل الطبقة بخيارات افتراضية
    natives["message.layer_bind"] = [](Args& a, int line) -> Value {
        expectArgs("message.layer_bind", a, 1, line);
        if (a[0].type != Value::Type::STRING) throw diagErr(diag::Code::E0004_InvalidType, line, "message.layer_bind expects a name");
        auto o = layNewMap();
        layPut(*o, "audit", Value::boolean_(false)); layPut(*o, "emit", Value::boolean_(false));
        if (!layerRegistry().count(a[0].str)) layerRegistry()[a[0].str] = Value::makeMap(o);
        return Value::boolean_(true);
    };

    // message.call(name, method, path, body?, opts?) · message.get/post/put/patch/delete — فوق callApi
    // callApi نفسه لا يأخذ جسماً (route وهمي بحسب method+path)؛ الجسم يُسجَّل في meta.request_body.
    // خيارات layer: auth (token → token_ok قبل الاستدعاء، وإلا رسالة AUTH_FAIL بلا استدعاء)،
    //               audit (audit_log لكل طلب) ، emit (emit للرسالة الناتجة).
    auto makeCaller = [this](const std::string& fixedMethod) {
        return [this, fixedMethod](Args& a, int line) -> Value {
            auto nat = [this, line](const char* n, Args args) -> Value {
                auto it = natives.find(n);
                if (it == natives.end()) return Value::nil();
                return it->second(args, line);
            };
            size_t i = 0;
            if (a.size() < 2) throw diagErr(diag::Code::E0004_InvalidType, line, "message.* expects (api, [method,] path, ...)");
            Value name = a[i++];
            std::string method = fixedMethod;
            if (method.empty()) { method = a[i].type == Value::Type::STRING ? a[i].str : std::string("GET"); i++; }
            if (i >= a.size()) throw diagErr(diag::Code::E0004_InvalidType, line, "message.* is missing the path");
            Value path = a[i++];
            bool hasBody = !(method == "GET" || method == "DELETE");
            Value body = Value::nil();
            if (hasBody && i < a.size()) body = a[i++];

            Value opts = Value::nil();
            if (name.type == Value::Type::STRING) { auto lr = layerRegistry().find(name.str); if (lr != layerRegistry().end()) opts = lr->second; }
            Value authV = Value::nil(); bool doAudit = false, doEmit = false;
            if (opts.type == Value::Type::MAP && opts.map) {
                authV = layGet(*opts.map, "auth");
                doAudit = layGet(*opts.map, "audit").isTruthy();
                doEmit = layGet(*opts.map, "emit").isTruthy();
            }
            auto meta = layNewMap();
            layPut(*meta, "api", name); layPut(*meta, "method", Value::string(method)); layPut(*meta, "path", path);
            if (hasBody && body.type != Value::Type::NIL) layPut(*meta, "request_body", body);

            Value subject = Value::nil();
            Value msg;
            bool authFailed = false;
            if (authV.type != Value::Type::NIL && nat("is_token", Args{authV}).isTruthy()) {
                subject = nat("token_subject", Args{authV});
                auto am = layNewMap();
                layPut(*am, "id", nat("token_id", Args{authV})); layPut(*am, "subject", subject);
                layPut(*meta, "auth", Value::makeMap(am));
                if (!nat("token_ok", Args{authV}).isTruthy()) authFailed = true;
            }
            if (authFailed) {
                auto r = layNewMap();
                layPut(*r, "ok", Value::boolean_(false)); layPut(*r, "status", Value::num(401));
                layPut(*r, "body", Value::string("auth failed"));
                Args fa{Value::makeMap(r), Value::makeMap(meta)};
                msg = natives["message.from_callapi"](fa, line);
                layPut(*msg.map, "code", Value::string("AUTH_FAIL"));
                layPut(*msg.map, "level", Value::string("error"));
            } else {
                auto callApi = natives.find("callApi");
                if (callApi == natives.end()) throw diagErr(diag::Code::E0004_InvalidType, line, "callApi is not available");
                Args ca{name, Value::string(method), path};
                Value raw = callApi->second(ca, line);
                Args fa{raw, Value::makeMap(meta)};
                msg = natives["message.from_callapi"](fa, line);
            }
            if (doAudit) {
                auto e = layNewMap();
                layPut(*e, "action", Value::string("api." + method));
                layPut(*e, "target", Value::string((name.type == Value::Type::STRING ? name.str : std::string()) + (path.type == Value::Type::STRING ? path.str : std::string())));
                layPut(*e, "ok", Value::boolean_(!authFailed && layGet(*msg.map, "level").str != "error"));
                layPut(*e, "code", layGet(*msg.map, "code"));
                if (subject.type != Value::Type::NIL) layPut(*e, "subject", subject);
                nat("audit_log", Args{Value::makeMap(e)});
            }
            if (doEmit) nat("emit", Args{msg});
            return msg;
        };
    };
    natives["message.call"]   = makeCaller("");
    natives["message.get"]    = makeCaller("GET");
    natives["message.post"]   = makeCaller("POST");
    natives["message.put"]    = makeCaller("PUT");
    natives["message.patch"]  = makeCaller("PATCH");
    natives["message.delete"] = makeCaller("DELETE");
}

} // namespace rin
