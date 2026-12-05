// rin_message_natives.cpp — نظام الرسائل الموحّد
// docs/message.md · إضافة بحتة · يُفكَّك msg/msg!/... في المحلّل إلى نداءات message
#include "rin_message_natives.h"
#include "rin_interpreter.h"   // أو الرأس الذي يعرّف Interpreter و Value و diagErr
#include <chrono>
#include <sstream>
#include <unordered_map>
#include <deque>
#include <mutex>

namespace rin {

namespace msgimpl {

// ---- أدوات توافق مع Value الحالية (MapData = قائمة أزواج) ----
static const Value* msgFind(const MapData& m, const char* k) { return m.findValue(Value::string(k)); }
static bool msgHas(const MapData& m, const char* k) { return msgFind(m, k) != nullptr; }
static Value msgGet(const MapData& m, const char* k) { const Value* q = msgFind(m, k); return q ? *q : Value::nil(); }
static void msgPut(MapData& m, const char* k, Value v) { m.put(Value::string(k), v); }
static MapPtr msgNewMap() { return std::make_shared<MapData>(); }

using Args = std::vector<Value>;
using Clock = std::chrono::system_clock;

static int64_t msgNow() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        Clock::now().time_since_epoch()).count();
}

static std::string levelOf(const Value& v) {
    if (v.type == Value::Type::MAP && v.map) {
        const Value* it = msgFind(*v.map, "level");
        if (it && it->type == Value::Type::STRING)
            return it->str;
    }
    return "";
}

static bool isMessageValue(const Value& v) {
    if (v.type != Value::Type::MAP || !v.map) return false;
    const Value* k = msgFind(*v.map, "kind");
    if (k && k->type == Value::Type::STRING && k->str == "message")
        return true;
    // توافق مع أخطاء catch التي تحمل message/code
    return msgHas(*v.map, "level") && msgHas(*v.map, "body");
}

static int rankOf(const std::string& level) {
    if (level == "debug") return 0;
    if (level == "info") return 1;
    if (level == "success") return 2;
    if (level == "warning" || level == "warn") return 3;
    if (level == "error") return 4;
    return 1;
}

static std::string iconOf(const std::string& level) {
    if (level == "debug") return "🔍";
    if (level == "success") return "✅";
    if (level == "warning" || level == "warn") return "⚠️";
    if (level == "error") return "❌";
    return "ℹ️";
}

// سجل رسائل بسيط (حلقي)
static std::mutex g_msgMu;
static std::deque<Value> g_msgLog;
static size_t g_msgLimit = 200;
static std::string g_minLevel = "debug";
static std::string g_style = "pretty";

static void pushLog(const Value& m) {
    std::lock_guard<std::mutex> lock(g_msgMu);
    g_msgLog.push_front(m);
    while (g_msgLog.size() > g_msgLimit) g_msgLog.pop_back();
}

static Value makeMessage(const std::string& level, const std::string& body,
                         const Value& meta, const Value& code) {
    auto map = msgNewMap();
    msgPut(*map, "kind", Value::string("message"));
    msgPut(*map, "level", Value::string(level));
    msgPut(*map, "body", Value::string(body));
    msgPut(*map, "meta", (meta.type == Value::Type::MAP) ? meta : Value::makeMap(msgNewMap()));
    msgPut(*map, "code", (code.type == Value::Type::STRING) ? code : Value::nil());
    msgPut(*map, "ts", Value::num(static_cast<double>(msgNow())));
    msgPut(*map, "source", Value::nil());
    msgPut(*map, "tags", Value::makeArray(std::make_shared<ArrayData>()));
    return Value::makeMap(map);
}

// استبدال بسيط {key} من meta
static std::string msgStr(const Value& v);
static std::string applyTemplate(const std::string& tmpl, const Value& meta) {
    if (meta.type != Value::Type::MAP || !meta.map) return tmpl;
    std::string out = tmpl;
    for (auto& kv : *meta.map) {
        std::string placeholder = "{" + msgStr(kv.first) + "}";
        std::string repl;
        if (kv.second.type == Value::Type::STRING) repl = kv.second.str;
        else if (kv.second.type == Value::Type::NUMBER) {
            std::ostringstream oss; oss << kv.second.number; repl = oss.str();
        } else continue;
        size_t pos = 0;
        while ((pos = out.find(placeholder, pos)) != std::string::npos) {
            out.replace(pos, placeholder.size(), repl);
            pos += repl.size();
        }
    }
    return out;
}

static std::string msgStr(const Value& v) {
    if (v.type == Value::Type::STRING) return v.str;
    if (v.type == Value::Type::NUMBER) {
        std::ostringstream oss; oss << v.number; return oss.str();
    }
    if (v.type == Value::Type::BOOL) return v.boolean ? "true" : "false";
    if (v.type == Value::Type::NIL) return "nil";
    return "<value>";
}

} // namespace msgimpl
using namespace msgimpl;

void Interpreter::registerNativesMessage() {

    // message(body) | message(level, body) | message(level, body, meta) | message(level, body, meta, code)
    natives["message"] = [](Args& a, int line) -> Value {
        if (a.empty()) throw diagErr(diag::Code::E0004_InvalidType, line, "'message' expects at least 1 argument");
        std::string level = "info";
        std::string body;
        Value meta = Value::nil();
        Value code = Value::nil();

        if (a.size() == 1) {
            body = msgStr(a[0]);
        } else if (a[1].type == Value::Type::MAP) {
            // message(body, {meta}) أو message(body, {meta}, code): المستوى info (قالب {key} يُملأ من meta)
            body = msgStr(a[0]);
            meta = a[1];
            if (a.size() >= 3) code = a[2];
        } else {
            level = msgStr(a[0]);
            body = msgStr(a[1]);
            if (a.size() >= 3) meta = a[2];
            if (a.size() >= 4) code = a[3];
        }
        if (meta.type == Value::Type::MAP)
            body = applyTemplate(body, meta);
        return makeMessage(level, body, meta, code);
    };

    natives["is_message"] = [](Args& a, int line) -> Value {
        expectArgs("is_message", a, 1, line);
        return Value::boolean_(isMessageValue(a[0]));
    };

    natives["message_level"] = [](Args& a, int line) -> Value {
        expectArgs("message_level", a, 1, line);
        if (!isMessageValue(a[0])) return Value::nil();
        return Value::string(levelOf(a[0]));
    };

    natives["message_body"] = [](Args& a, int line) -> Value {
        expectArgs("message_body", a, 1, line);
        if (!isMessageValue(a[0]) || !a[0].map) return Value::nil();
        const Value* it = msgFind(*a[0].map, "body");
        return (it ? *it : Value::nil());
    };

    natives["message_meta"] = [](Args& a, int line) -> Value {
        expectArgs("message_meta", a, 1, line);
        if (!isMessageValue(a[0]) || !a[0].map) return Value::nil();
        const Value* it = msgFind(*a[0].map, "meta");
        return (it ? *it : Value::nil());
    };

    natives["message_code"] = [](Args& a, int line) -> Value {
        expectArgs("message_code", a, 1, line);
        if (!isMessageValue(a[0]) || !a[0].map) return Value::nil();
        const Value* it = msgFind(*a[0].map, "code");
        return (it ? *it : Value::nil());
    };

    natives["message_ts"] = [](Args& a, int line) -> Value {
        expectArgs("message_ts", a, 1, line);
        if (!isMessageValue(a[0]) || !a[0].map) return Value::nil();
        const Value* it = msgFind(*a[0].map, "ts");
        return (it ? *it : Value::nil());
    };

    natives["message_rank"] = [](Args& a, int line) -> Value {
        expectArgs("message_rank", a, 1, line);
        return Value::num(static_cast<double>(rankOf(levelOf(a[0]))));
    };

    natives["as_message"] = [](Args& a, int line) -> Value {
        expectArgsRange("as_message", a, 1, 3, line);
        // as_message(value, level, body): تغليف أي قيمة (مثلاً توكن) كرسالة بمستوى ونص صريحين؛ القيمة الأصلية تُحفظ في meta
        if (a.size() >= 2 && !isMessageValue(a[0])) {
            std::string body = (a.size() >= 3) ? msgStr(a[2]) : (a[0].type == Value::Type::STRING ? a[0].str : std::string());
            return makeMessage(msgStr(a[1]), body, a[0], Value::nil());
        }
        if (isMessageValue(a[0])) return a[0];
        if (a[0].type == Value::Type::STRING)
            return makeMessage("info", a[0].str, Value::nil(), Value::nil());
        // خطأ ملتقط: {message, code, line}
        if (a[0].type == Value::Type::MAP && a[0].map) {
            std::string body = "error";
            Value code = Value::nil();
            const Value* mit = msgFind(*a[0].map, "message");
            if (mit) body = msgStr(*mit);
            const Value* cit = msgFind(*a[0].map, "code");
            if (cit) code = *cit;
            return makeMessage("error", body, a[0], code);
        }
        return makeMessage("info", msgStr(a[0]), Value::nil(), Value::nil());
    };

    natives["as_error"] = [](Args& a, int line) -> Value {
        expectArgs("as_error", a, 1, line);
        Value m = isMessageValue(a[0]) ? a[0] : makeMessage("error", msgStr(a[0]), Value::nil(), Value::nil());
        // شكل متوافق مع catch: message / code / line / kind
        auto map = msgNewMap();
        if (m.map) *map = *m.map;
        msgPut(*map, "message", msgGet(*map, "body"));
        if (!msgHas(*map, "code") || msgGet(*map, "code").type == Value::Type::NIL)
            msgPut(*map, "code", Value::string("E_MESSAGE"));
        return Value::makeMap(map);
    };

    // banner(m) — يختار حسب المستوى (يعتمد على وجود bannerInfo/... الأصلي)
    natives["banner"] = [this](Args& a, int line) -> Value {
        expectArgs("banner", a, 1, line);
        Value m = a[0];
        if (!isMessageValue(m)) m = makeMessage("info", msgStr(m), Value::nil(), Value::nil());
        std::string level = levelOf(m);
        std::string body = msgStr(msgGet(*m.map, "body"));
        const Value* cit = msgFind(*m.map, "code");
        if (cit && cit->type == Value::Type::STRING && !cit->str.empty())
            body = "[" + cit->str + "] " + body;

        std::string fn = "bannerInfo";
        if (level == "success") fn = "bannerSuccess";
        else if (level == "warning" || level == "warn") fn = "bannerWarning";
        else if (level == "error") fn = "bannerError";

        auto it = natives.find(fn);
        if (it != natives.end()) {
            Args args = { Value::string(body) };
            return it->second(args, line);
        }
        // إن لم توجد دوال banner، اطبع فقط
        return Value::nil();
    };

    natives["emit"] = [](Args& a, int line) -> Value {
        if (a.empty()) throw diagErr(diag::Code::E0004_InvalidType, line, "'emit' expects a message");
        Value m = isMessageValue(a[0]) ? a[0] : makeMessage("info", msgStr(a[0]), Value::nil(), Value::nil());
        if (rankOf(levelOf(m)) >= rankOf(g_minLevel))
            pushLog(m);
        return m;
    };

    natives["messages"] = [](Args& a, int line) -> Value {
        std::lock_guard<std::mutex> lock(g_msgMu);
        auto out = std::make_shared<ArrayData>();
        std::string filterLevel;
        if (!a.empty() && a[0].type == Value::Type::MAP && a[0].map) {
            const Value* it = msgFind(*a[0].map, "level");
            if (it && it->type == Value::Type::STRING)
                filterLevel = it->str;
        }
        for (auto& m : g_msgLog) {
            if (!filterLevel.empty() && levelOf(m) != filterLevel) continue;
            out->push_back(m);
        }
        return Value::makeArray(out);
    };

    natives["clear_messages"] = [](Args&, int) -> Value {
        std::lock_guard<std::mutex> lock(g_msgMu);
        g_msgLog.clear();
        return Value::nil();
    };

    natives["message_min_level"] = [](Args& a, int line) -> Value {
        expectArgs("message_min_level", a, 1, line);
        g_minLevel = msgStr(a[0]);
        return Value::nil();
    };

    natives["message_style"] = [](Args& a, int line) -> Value {
        expectArgs("message_style", a, 1, line);
        g_style = msgStr(a[0]);
        return Value::nil();
    };

    natives["message_log_limit"] = [](Args& a, int line) -> Value {
        expectArgs("message_log_limit", a, 1, line);
        double n = asNumber(a[0], "message_log_limit", line);
        if (n < 1) n = 1;
        g_msgLimit = static_cast<size_t>(n);
        return Value::nil();
    };

    // تنسيق جميل للاستخدام من مسار print إن رُبط لاحقاً
    natives["__message_format"] = [](Args& a, int line) -> Value {
        expectArgs("__message_format", a, 1, line);
        if (!isMessageValue(a[0]) || !a[0].map) return Value::string(msgStr(a[0]));
        if (g_style == "plain") {
            return msgGet(*a[0].map, "body");
        }
        std::string level = levelOf(a[0]);
        std::string body = msgStr(msgGet(*a[0].map, "body"));
        std::string code;
        const Value* cit = msgFind(*a[0].map, "code");
        if (cit && cit->type == Value::Type::STRING && !cit->str.empty())
            code = " [" + cit->str + "]";
        std::string s = iconOf(level) + "  [" + level + "]" + code + " " + body;
        return Value::string(s);
    };
}

} // namespace rin
