// rinsyn_c.cpp — تنفيذ واجهة C فوق rinsyn::Document.
#include "rinsyn/rinsyn_c.h"
#include "rinsyn/rinsyn.h"
#include <string>
#include <vector>

struct rinsyn_doc {
    rinsyn::Document d;
    std::vector<int32_t> spans;
    std::vector<uint32_t> lsp;
    std::string symJson, diagJson, foldJson;
    explicit rinsyn_doc(const rinsyn::Options& o) : d(o) {}
};

static void jstr(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        switch (c) { case '"': o += "\\\""; break; case '\\': o += "\\\\"; break; case '\n': o += "\\n"; break; case '\r': o += "\\r"; break; case '\t': o += "\\t"; break;
            default: if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c; }
    }
    o += '"';
}
static thread_local std::string g_tmp;

extern "C" {
const char* rinsyn_version(void) { return rinsyn::version(); }
rinsyn_doc* rinsyn_create(int flags) {
    rinsyn::Options o;
    o.legacyKinds = flags & RINSYN_LEGACY_KINDS; o.semantic = !(flags & RINSYN_NO_SEMANTIC); o.bracketColors = !(flags & RINSYN_NO_BRACKET_COL);
    o.language = (flags & RINSYN_LANG_INDSIN) ? rinsyn::Language::Indsin : (flags & RINSYN_LANG_RIN) ? rinsyn::Language::Rin : rinsyn::Language::Auto;
    try { return new rinsyn_doc(o); } catch (...) { return nullptr; }
}
void rinsyn_destroy(rinsyn_doc* d) { delete d; }
void rinsyn_set_text(rinsyn_doc* d, const char* t, size_t n) { if (d) try { d->d.setText(std::string_view(t ? t : "", n)); } catch (...) {} }
void rinsyn_apply_edit(rinsyn_doc* d, int sl, int sc, int el, int ec, const char* t, size_t n, int u16) {
    if (!d) return;
    try { std::string_view v(t ? t : "", n); if (u16) d->d.applyEditUtf16(sl, sc, el, ec, v); else d->d.applyEdit(sl, sc, el, ec, v); } catch (...) {}
}
int rinsyn_line_count(rinsyn_doc* d) { return d ? d->d.lineCount() : 0; }
int rinsyn_is_indsin(rinsyn_doc* d) { return d ? (int)d->d.isIndsin() : 0; }

const int32_t* rinsyn_spans(rinsyn_doc* d, int first, int last, int u16, int* count) {
    if (count) *count = 0;
    if (!d) return nullptr;
    try {
        if (last < 0 || last >= d->d.lineCount()) last = d->d.lineCount() - 1;
        if (first < 0) first = 0;
        std::vector<rinsyn::Span> v = d->d.spansInLines(first, last);
        d->spans.clear(); d->spans.reserve(v.size() * 5);
        for (const auto& s : v) {
            int a = s.startCol, b = s.endCol;
            if (u16) { a = d->d.utf16Col(s.line, a); b = d->d.utf16Col(s.line, b); }
            d->spans.push_back(s.line); d->spans.push_back(a); d->spans.push_back(b); d->spans.push_back((int)s.kind); d->spans.push_back(s.mods);
        }
        if (count) *count = (int)v.size();
        return d->spans.data();
    } catch (...) { return nullptr; }
}
const uint32_t* rinsyn_lsp_tokens(rinsyn_doc* d, int* n) {
    if (n) *n = 0; if (!d) return nullptr;
    try { d->lsp = d->d.lspSemanticTokens(); if (n) *n = (int)d->lsp.size(); return d->lsp.data(); } catch (...) { return nullptr; }
}
const char* rinsyn_symbols_json(rinsyn_doc* d) {
    if (!d) return "[]";
    try {
        std::string& o = d->symJson; o = "[";
        bool f = true;
        for (const auto& s : d->d.symbols()) {
            if (!f) o += ','; f = false;
            o += "{\"name\":"; jstr(o, s.name); o += ",\"detail\":"; jstr(o, s.detail);
            o += ",\"kind\":\""; o += rinsyn::symKindName(s.kind); o += "\",\"lspKind\":" + std::to_string(rinsyn::symKindToLsp(s.kind));
            int c0 = s.col, c1 = s.endCol;
            o += ",\"line\":" + std::to_string(s.line) + ",\"col\":" + std::to_string(d->d.utf16Col(s.line, c0)) + ",\"endCol\":" + std::to_string(d->d.utf16Col(s.line, c1));
            o += ",\"rangeStartLine\":" + std::to_string(s.rangeStartLine) + ",\"rangeStartCol\":" + std::to_string(d->d.utf16Col(s.rangeStartLine, s.rangeStartCol));
            o += ",\"rangeEndLine\":" + std::to_string(s.rangeEndLine) + ",\"rangeEndCol\":" + std::to_string(d->d.utf16Col(s.rangeEndLine, s.rangeEndCol));
            o += ",\"parent\":" + std::to_string(s.parent) + ",\"depth\":" + std::to_string(s.depth) + "}";
        }
        o += "]"; return o.c_str();
    } catch (...) { return "[]"; }
}
const char* rinsyn_diagnostics_json(rinsyn_doc* d) {
    if (!d) return "[]";
    try {
        std::string& o = d->diagJson; o = "[";
        bool f = true;
        for (const auto& s : d->d.diagnostics()) {
            if (!f) o += ','; f = false;
            o += "{\"line\":" + std::to_string(s.line) + ",\"col\":" + std::to_string(d->d.utf16Col(s.line, s.startCol)) + ",\"endLine\":" + std::to_string(s.endLine) + ",\"endCol\":" + std::to_string(d->d.utf16Col(s.endLine, s.endCol));
            o += ",\"severity\":" + std::to_string((int)s.severity) + ",\"code\":\"" + s.code + "\",\"message\":"; jstr(o, s.message); o += "}";
        }
        o += "]"; return o.c_str();
    } catch (...) { return "[]"; }
}
const char* rinsyn_folds_json(rinsyn_doc* d) {
    if (!d) return "[]";
    try {
        std::string& o = d->foldJson; o = "[";
        bool f = true;
        for (const auto& s : d->d.folds()) { if (!f) o += ','; f = false; o += "{\"start\":" + std::to_string(s.startLine) + ",\"end\":" + std::to_string(s.endLine) + ",\"kind\":" + std::to_string((int)s.kind) + "}"; }
        o += "]"; return o.c_str();
    } catch (...) { return "[]"; }
}
int rinsyn_match_bracket(rinsyn_doc* d, int line, int col, int32_t* out) {
    if (!d) return 0;
    try { auto m = d->d.matchBracket(line, col); if (!m.found) return 0; if (out) { out[0] = m.line; out[1] = m.col; out[2] = m.line0; out[3] = m.col0; } return 1; } catch (...) { return 0; }
}
int rinsyn_symbol_at(rinsyn_doc* d, int line, int col) { return d ? d->d.symbolAt(line, col) : -1; }

const char* rinsyn_to_html(const char* t, size_t n) { try { g_tmp = rinsyn::toHtml(std::string_view(t ? t : "", n)); } catch (...) { g_tmp.clear(); } return g_tmp.c_str(); }
const char* rinsyn_to_ansi(const char* t, size_t n) { try { g_tmp = rinsyn::toAnsi(std::string_view(t ? t : "", n)); } catch (...) { g_tmp.clear(); } return g_tmp.c_str(); }
const char* rinsyn_to_json(const char* t, size_t n) { try { g_tmp = rinsyn::toJson(std::string_view(t ? t : "", n)); } catch (...) { g_tmp.clear(); } return g_tmp.c_str(); }
const char* rinsyn_kind_name(int k) { return rinsyn::kindName((rinsyn::Kind)k); }
const char* rinsyn_kind_scope(int k) { return rinsyn::kindScope((rinsyn::Kind)k); }
const char* rinsyn_completion_words_json(void) {
    g_tmp = "[";
    bool f = true;
    for (auto& w : rinsyn::completionWords()) { if (!f) g_tmp += ','; f = false; jstr(g_tmp, w); }
    g_tmp += "]"; return g_tmp.c_str();
}
}
