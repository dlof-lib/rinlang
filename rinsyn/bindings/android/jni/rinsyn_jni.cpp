// rinsyn_jni.cpp — جسر JNI لمحرّك RinSyn. كل الأعمدة هنا UTF-16 (كما في Kotlin/EditText) والتحويل داخلي.
// الصنف: com.dlof.rinlang.RinSyn  (يمكن تغيير RINSYN_JNI_PKG عند الترجمة).
#include <jni.h>
#include <string>
#include <vector>
#include "rinsyn/rinsyn.h"

#ifndef RINSYN_JNI_PKG
#define RINSYN_JNI_PKG com_dlof_rinlang
#endif
#define CAT2(a, b, c) a##_##b##_##c
#define CAT(a, b, c) CAT2(a, b, c)
#define FN(name) CAT(Java, RINSYN_JNI_PKG, RinSyn_##name)
using rinsyn::Document;

static std::string toUtf8(JNIEnv* env, jstring js) {
    std::string o; if (!js) return o;
    const jchar* c = env->GetStringChars(js, nullptr); jsize n = env->GetStringLength(js);
    o.reserve((size_t)n);
    for (jsize i = 0; i < n; ++i) {
        unsigned cp = c[i];
        if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < n && c[i + 1] >= 0xDC00 && c[i + 1] < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (c[i + 1] - 0xDC00); ++i; }
        else if (cp >= 0xD800 && cp < 0xE000) cp = 0xFFFD;
        if (cp < 0x80) o += (char)cp;
        else if (cp < 0x800) { o += (char)(0xC0 | cp >> 6); o += (char)(0x80 | (cp & 63)); }
        else if (cp < 0x10000) { o += (char)(0xE0 | cp >> 12); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
        else { o += (char)(0xF0 | cp >> 18); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    }
    env->ReleaseStringChars(js, c);
    return o;
}
static jstring fromUtf8(JNIEnv* env, const std::string& s) {
    std::vector<jchar> u; u.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i]; unsigned cp; int L;
        if (c < 0x80) { cp = c; L = 1; } else if ((c >> 5) == 6) { cp = c & 31; L = 2; } else if ((c >> 4) == 14) { cp = c & 15; L = 3; } else if ((c >> 3) == 30) { cp = c & 7; L = 4; } else { cp = 0xFFFD; L = 1; }
        if (i + L > s.size()) { cp = 0xFFFD; L = 1; } else for (int k = 1; k < L; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 63);
        i += L;
        if (cp >= 0x10000) { cp -= 0x10000; u.push_back((jchar)(0xD800 + (cp >> 10))); u.push_back((jchar)(0xDC00 + (cp & 0x3FF))); } else u.push_back((jchar)cp);
    }
    return env->NewString(u.data(), (jsize)u.size());
}
static jintArray mkInts(JNIEnv* env, const std::vector<jint>& v) {
    jintArray a = env->NewIntArray((jsize)v.size()); if (a && !v.empty()) env->SetIntArrayRegion(a, 0, (jsize)v.size(), v.data()); return a;
}
static std::string jsonEsc(const std::string& s) {
    std::string o = "\""; for (unsigned char c : s) { if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t"; else if (c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; } else o += (char)c; } return o + "\"";
}
static Document* D(jlong h) { return reinterpret_cast<Document*>(h); }

extern "C" {
JNIEXPORT jlong JNICALL FN(nativeCreate)(JNIEnv*, jclass, jint flags) {
    rinsyn::Options o;
    if (flags & 1) o.legacyKinds = true;
    if (flags & 2) o.semantic = false;
    if (flags & 4) o.bracketColors = false;
    if (flags & 16) o.language = rinsyn::Language::Rin;
    if (flags & 32) o.language = rinsyn::Language::Indsin;
    return reinterpret_cast<jlong>(new Document(o));
}
JNIEXPORT void JNICALL FN(nativeDestroy)(JNIEnv*, jclass, jlong h) { delete D(h); }
JNIEXPORT void JNICALL FN(nativeSetText)(JNIEnv* env, jclass, jlong h, jstring t) { D(h)->setText(toUtf8(env, t)); }
JNIEXPORT void JNICALL FN(nativeApplyEdit)(JNIEnv* env, jclass, jlong h, jint sl, jint sc, jint el, jint ec, jstring t) { D(h)->applyEditUtf16(sl, sc, el, ec, toUtf8(env, t)); }
JNIEXPORT jint JNICALL FN(nativeLineCount)(JNIEnv*, jclass, jlong h) { return D(h)->lineCount(); }
JNIEXPORT jboolean JNICALL FN(nativeIsIndsin)(JNIEnv*, jclass, jlong h) { return D(h)->isIndsin(); }
// {line,startCol,endCol,kind,mods} × n بأعمدة UTF-16؛ [first,last] شاملة، last<0 = للنهاية
JNIEXPORT jintArray JNICALL FN(nativeSpans)(JNIEnv* env, jclass, jlong h, jint first, jint last) {
    Document* d = D(h); if (last < 0) last = d->lineCount() - 1;
    std::vector<jint> v; auto sp = d->spansInLines(first, last); v.reserve(sp.size() * 5);
    int cl = -1, cs = 0; // ذاكرة مؤقتة للسطر
    for (auto& s : sp) { (void)cl; (void)cs;
        v.push_back(s.line); v.push_back(d->utf16Col(s.line, s.startCol)); v.push_back(d->utf16Col(s.line, s.endCol)); v.push_back((jint)s.kind); v.push_back(s.mods); }
    return mkInts(env, v);
}
JNIEXPORT jintArray JNICALL FN(nativeLspTokens)(JNIEnv* env, jclass, jlong h) {
    auto t = D(h)->lspSemanticTokens(); std::vector<jint> v(t.begin(), t.end()); return mkInts(env, v);
}
// {line,col,line0,col0} بـ UTF-16 أو مصفوفة فارغة
JNIEXPORT jintArray JNICALL FN(nativeMatchBracket)(JNIEnv* env, jclass, jlong h, jint line, jint col16) {
    Document* d = D(h); auto m = d->matchBracket(line, d->byteCol(line, col16));
    if (!m.found) return mkInts(env, {});
    return mkInts(env, {m.line, d->utf16Col(m.line, m.col), m.line0, d->utf16Col(m.line0, m.col0), m.opening ? 1 : 0});
}
JNIEXPORT jstring JNICALL FN(nativeSymbolsJson)(JNIEnv* env, jclass, jlong h) {
    Document* d = D(h); std::string o = "["; bool f = true;
    for (auto& s : d->symbols()) {
        if (!f) o += ','; f = false;
        o += "{\"name\":" + jsonEsc(s.name) + ",\"detail\":" + jsonEsc(s.detail) + ",\"kind\":" + jsonEsc(rinsyn::symKindName(s.kind)) +
             ",\"line\":" + std::to_string(s.line) + ",\"col\":" + std::to_string(d->utf16Col(s.line, s.col)) + ",\"endCol\":" + std::to_string(d->utf16Col(s.line, s.endCol)) +
             ",\"startLine\":" + std::to_string(s.rangeStartLine) + ",\"endLine\":" + std::to_string(s.rangeEndLine) + ",\"parent\":" + std::to_string(s.parent) + ",\"depth\":" + std::to_string(s.depth) + "}";
    }
    return fromUtf8(env, o + "]");
}
JNIEXPORT jstring JNICALL FN(nativeDiagnosticsJson)(JNIEnv* env, jclass, jlong h) {
    Document* d = D(h); std::string o = "["; bool f = true;
    for (auto& g : d->diagnostics()) {
        if (!f) o += ','; f = false;
        o += "{\"line\":" + std::to_string(g.line) + ",\"col\":" + std::to_string(d->utf16Col(g.line, g.startCol)) + ",\"endLine\":" + std::to_string(g.endLine) + ",\"endCol\":" + std::to_string(d->utf16Col(g.endLine, g.endCol)) +
             ",\"severity\":" + std::to_string((int)g.severity) + ",\"code\":" + jsonEsc(g.code) + ",\"message\":" + jsonEsc(g.message) + "}";
    }
    return fromUtf8(env, o + "]");
}
JNIEXPORT jintArray JNICALL FN(nativeFolds)(JNIEnv* env, jclass, jlong h) {
    std::vector<jint> v; for (auto& f : D(h)->folds()) { v.push_back(f.startLine); v.push_back(f.endLine); v.push_back((jint)f.kind); } return mkInts(env, v);
}
JNIEXPORT jstring JNICALL FN(nativeVersion)(JNIEnv* env, jclass) { return fromUtf8(env, rinsyn::version()); }
JNIEXPORT jstring JNICALL FN(nativeKindName)(JNIEnv* env, jclass, jint k) { return fromUtf8(env, rinsyn::kindName((rinsyn::Kind)k)); }
}
