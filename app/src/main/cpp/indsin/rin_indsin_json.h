// indsin/rin_indsin_json.h — محلّل/مُسلسِل JSON صغير ومستقل (header-only) لمكتبات indsin (.inson) وجسر الدوال الأصلية.
//
// يقبل JSON القياسي + امتدادات مريحة لملفات المكتبات المكتوبة يدوياً:
//   • تعليقات // و /* */      • فاصلة أخيرة قبل } أو ]      • مفاتيح بلا اقتباس (name: 1)
// ويحفظ ترتيب المفاتيح كما كُتبت. لا يعتمد على أي شيء من المحرّك.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace indsin {
namespace json {

struct ParseError : std::runtime_error {
    int line;
    ParseError(const std::string& m, int l) : std::runtime_error(m), line(l) {}
};

struct Value {
    enum class T { Null, Bool, Num, Str, Arr, Obj } t = T::Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Value> a;
    std::vector<std::pair<std::string, Value>> o;

    static Value null() { return Value(); }
    static Value boolean(bool v) { Value x; x.t = T::Bool; x.b = v; return x; }
    static Value num(double v) { Value x; x.t = T::Num; x.n = v; return x; }
    static Value str(std::string v) { Value x; x.t = T::Str; x.s = std::move(v); return x; }
    static Value arr() { Value x; x.t = T::Arr; return x; }
    static Value obj() { Value x; x.t = T::Obj; return x; }

    bool isNull() const { return t == T::Null; }
    bool isStr() const { return t == T::Str; }
    bool isNum() const { return t == T::Num; }
    bool isBool() const { return t == T::Bool; }
    bool isArr() const { return t == T::Arr; }
    bool isObj() const { return t == T::Obj; }

    const Value* get(const std::string& k) const {
        if (t != T::Obj) return nullptr;
        for (auto& kv : o) if (kv.first == k) return &kv.second;
        return nullptr;
    }
    std::string strOr(const std::string& k, const std::string& d = "") const {
        const Value* v = get(k);
        return v && v->t == T::Str ? v->s : d;
    }
    void set(const std::string& k, Value v) {
        for (auto& kv : o) if (kv.first == k) { kv.second = std::move(v); return; }
        o.emplace_back(k, std::move(v));
    }
    void push(Value v) { a.push_back(std::move(v)); }
};

class Parser {
public:
    explicit Parser(const std::string& src) : s(src) {}
    Value parse() {
        Value v = value();
        ws();
        if (i < s.size()) fail("unexpected trailing content");
        return v;
    }

private:
    const std::string& s;
    size_t i = 0;
    int line = 1;

    [[noreturn]] void fail(const std::string& m) const { throw ParseError(m, line); }
    void ws() {
        while (i < s.size()) {
            char c = s[i];
            if (c == '\n') { ++line; ++i; }
            else if (c == ' ' || c == '\t' || c == '\r') ++i;
            else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') { while (i < s.size() && s[i] != '\n') ++i; }
            else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*') {
                i += 2;
                while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) { if (s[i] == '\n') ++line; ++i; }
                if (i + 1 >= s.size()) fail("unterminated /* comment");
                i += 2;
            } else if ((unsigned char)c == 0xEF && i + 2 < s.size() && (unsigned char)s[i + 1] == 0xBB && (unsigned char)s[i + 2] == 0xBF) i += 3; // BOM
            else break;
        }
    }
    static void putUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
    }
    unsigned hex4() {
        if (i + 4 > s.size()) fail("bad \\u escape");
        unsigned v = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s[i++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= c - '0';
            else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
            else fail("bad \\u escape");
        }
        return v;
    }
    std::string strLit(char q) {
        std::string out;
        ++i; // opening quote
        while (true) {
            if (i >= s.size()) fail("unterminated string");
            char c = s[i++];
            if (c == q) break;
            if (c == '\n') ++line;
            if (c != '\\') { out += c; continue; }
            if (i >= s.size()) fail("unterminated string");
            char e = s[i++];
            switch (e) {
                case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
                case 'b': out += '\b'; break; case 'f': out += '\f'; break; case '/': out += '/'; break;
                case '\\': out += '\\'; break; case '"': out += '"'; break; case '\'': out += '\''; break;
                case 'u': {
                    unsigned cp = hex4();
                    if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                        i += 2; unsigned lo = hex4();
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    putUtf8(out, cp); break;
                }
                default: fail(std::string("bad escape \\") + e);
            }
        }
        return out;
    }
    Value value() {
        ws();
        if (i >= s.size()) fail("unexpected end of JSON");
        char c = s[i];
        if (c == '{') return object();
        if (c == '[') return array();
        if (c == '"' || c == '\'') return Value::str(strLit(c));
        if (c == '-' || (c >= '0' && c <= '9') || c == '.') {
            size_t st = i; if (s[i] == '-') ++i;
            while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '.' || s[i] == 'e' || s[i] == 'E' || s[i] == '+' || s[i] == '-')) ++i;
            std::string tok = s.substr(st, i - st);
            char* end = nullptr; double v = std::strtod(tok.c_str(), &end);
            if (!end || *end) fail("bad number '" + tok + "'");
            return Value::num(v);
        }
        if (s.compare(i, 4, "true") == 0) { i += 4; return Value::boolean(true); }
        if (s.compare(i, 5, "false") == 0) { i += 5; return Value::boolean(false); }
        if (s.compare(i, 4, "null") == 0) { i += 4; return Value::null(); }
        fail(std::string("unexpected character '") + c + "'");
    }
    Value array() {
        Value r = Value::arr(); ++i;
        while (true) {
            ws();
            if (i < s.size() && s[i] == ']') { ++i; break; }
            r.a.push_back(value());
            ws();
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == ']') { ++i; break; }
            fail("expected ',' or ']'");
        }
        return r;
    }
    Value object() {
        Value r = Value::obj(); ++i;
        while (true) {
            ws();
            if (i < s.size() && s[i] == '}') { ++i; break; }
            std::string key;
            if (i < s.size() && (s[i] == '"' || s[i] == '\'')) key = strLit(s[i]);
            else {
                size_t st = i;
                while (i < s.size() && (std::isalnum((unsigned char)s[i]) || s[i] == '_' || s[i] == '-' || s[i] == '$' || s[i] == '.' || (unsigned char)s[i] >= 0x80)) ++i;
                if (st == i) fail("expected a key");
                key = s.substr(st, i - st);
            }
            ws();
            if (i >= s.size() || s[i] != ':') fail("expected ':' after key '" + key + "'");
            ++i;
            Value v = value();
            r.set(key, std::move(v));
            ws();
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == '}') { ++i; break; }
            fail("expected ',' or '}'");
        }
        return r;
    }
};

inline Value parse(const std::string& src) { return Parser(src).parse(); }

inline std::string quote(const std::string& v) {
    std::string o = "\"";
    for (unsigned char c : v) {
        switch (c) {
            case '"': o += "\\\""; break; case '\\': o += "\\\\"; break; case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break; case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c;
        }
    }
    return o + "\"";
}
inline std::string numStr(double d) {
    if (d == (long long)d && d > -1e15 && d < 1e15) return std::to_string((long long)d);
    char b[40]; std::snprintf(b, sizeof b, "%.15g", d); return b;
}
inline std::string dump(const Value& v) {
    switch (v.t) {
        case Value::T::Null: return "null";
        case Value::T::Bool: return v.b ? "true" : "false";
        case Value::T::Num: return numStr(v.n);
        case Value::T::Str: return quote(v.s);
        case Value::T::Arr: { std::string r = "["; for (size_t k = 0; k < v.a.size(); ++k) r += (k ? "," : "") + dump(v.a[k]); return r + "]"; }
        case Value::T::Obj: { std::string r = "{"; for (size_t k = 0; k < v.o.size(); ++k) r += (k ? "," : "") + quote(v.o[k].first) + ":" + dump(v.o[k].second); return r + "}"; }
    }
    return "null";
}

} // namespace json
} // namespace indsin
