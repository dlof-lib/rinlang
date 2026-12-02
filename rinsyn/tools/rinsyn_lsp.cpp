// rinsyn-lsp — خادم LSP عبر stdio: semanticTokens/full+range، documentSymbol، foldingRange، publishDiagnostics،
// تزايدي (didChange بنطاقات UTF-16). يعمل مع VS Code (editors/vscode-rin) وNeovim وHelix وEmacs وSublime LSP…
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <iostream>
#include "rinsyn/rinsyn.h"
using namespace rinsyn;

// ───── JSON مصغّر ─────
struct J {
    enum T { Nul, Bool, Num, Str, Arr, Obj } t = Nul; bool b = false; double n = 0; std::string s;
    std::vector<J> a; std::vector<std::pair<std::string, J>> o;
    const J& operator[](const char* k) const { static J nul; for (auto& p : o) if (p.first == k) return p.second; return nul; }
    int i() const { return (int)n; }
};
static void putUtf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += (char)cp; else if (cp < 0x800) { o += (char)(0xC0 | cp >> 6); o += (char)(0x80 | (cp & 63)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | cp >> 12); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    else { o += (char)(0xF0 | cp >> 18); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
}
struct P {
    const std::string& s; size_t p = 0; bool ok = true;
    void ws() { while (p < s.size() && (s[p] == ' ' || s[p] == '\n' || s[p] == '\r' || s[p] == '\t')) ++p; }
    J val(int depth = 0) {
        J v; ws(); if (p >= s.size() || depth > 64) { ok = false; return v; }
        char c = s[p];
        if (c == '{') { v.t = J::Obj; ++p; ws(); if (s[p] == '}') { ++p; return v; }
            while (ok) { ws(); J k = val(depth + 1); ws(); if (p >= s.size() || s[p] != ':') { ok = false; break; } ++p; J x = val(depth + 1); v.o.emplace_back(k.s, std::move(x)); ws();
                if (p < s.size() && s[p] == ',') { ++p; continue; } if (p < s.size() && s[p] == '}') { ++p; break; } ok = false; } }
        else if (c == '[') { v.t = J::Arr; ++p; ws(); if (s[p] == ']') { ++p; return v; }
            while (ok) { v.a.push_back(val(depth + 1)); ws(); if (p < s.size() && s[p] == ',') { ++p; continue; } if (p < s.size() && s[p] == ']') { ++p; break; } ok = false; } }
        else if (c == '"') { v.t = J::Str; ++p;
            while (p < s.size() && s[p] != '"') {
                if (s[p] == '\\' && p + 1 < s.size()) { ++p; char e = s[p++];
                    switch (e) { case 'n': v.s += '\n'; break; case 't': v.s += '\t'; break; case 'r': v.s += '\r'; break; case 'b': v.s += '\b'; break; case 'f': v.s += '\f'; break;
                        case 'u': { unsigned cp = std::strtoul(s.substr(p, 4).c_str(), nullptr, 16); p += 4;
                            if (cp >= 0xD800 && cp < 0xDC00 && s.compare(p, 2, "\\u") == 0) { unsigned lo = std::strtoul(s.substr(p + 2, 4).c_str(), nullptr, 16); p += 6; cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); }
                            putUtf8(v.s, cp); break; }
                        default: v.s += e; } }
                else v.s += s[p++]; }
    if (p >= s.size()) ok = false;
            ++p; }
        else if (s.compare(p, 4, "true") == 0) { v.t = J::Bool; v.b = true; p += 4; }
        else if (s.compare(p, 5, "false") == 0) { v.t = J::Bool; p += 5; }
        else if (s.compare(p, 4, "null") == 0) { p += 4; }
        else { v.t = J::Num; char* e; v.n = std::strtod(s.c_str() + p, &e); if (e == s.c_str() + p) ok = false; p = e - s.c_str(); }
        return v;
    }
};
static std::string esc(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) { switch (c) { case '"': o += "\\\""; break; case '\\': o += "\\\\"; break; case '\n': o += "\\n"; break; case '\r': o += "\\r"; break; case '\t': o += "\\t"; break;
        default: if (c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; } else o += (char)c; } }
    return o + "\"";
}

static void send(const std::string& body) { std::cout << "Content-Length: " << body.size() << "\r\n\r\n" << body << std::flush; }
static std::map<std::string, std::unique_ptr<Document>> docs;
static bool shutdownReq = false;

static std::string range(Document& d, int l0, int c0, int l1, int c1) {
    return "{\"start\":{\"line\":" + std::to_string(l0) + ",\"character\":" + std::to_string(d.utf16Col(l0, c0)) + "},\"end\":{\"line\":" + std::to_string(l1) + ",\"character\":" + std::to_string(d.utf16Col(l1, c1)) + "}}";
}
static void publish(const std::string& uri) {
    auto it = docs.find(uri); if (it == docs.end()) return;
    Document& d = *it->second; std::string a;
    for (auto& g : d.diagnostics()) {
        if (!a.empty()) a += ',';
        a += "{\"range\":" + range(d, g.line, g.startCol, g.endLine, g.endCol) + ",\"severity\":" + std::to_string((int)g.severity + 1) + ",\"code\":" + esc(g.code) + ",\"source\":\"rinsyn\",\"message\":" + esc(g.message) + "}";
    }
    send("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":" + esc(uri) + ",\"diagnostics\":[" + a + "]}}");
}
static std::string symTree(Document& d, const std::vector<Symbol>& S, int parent) {
    std::string o;
    for (size_t i = 0; i < S.size(); ++i) {
        if (S[i].parent != parent) continue;
        const Symbol& s = S[i]; if (!o.empty()) o += ',';
        o += "{\"name\":" + esc(s.name.empty() ? "?" : s.name) + ",\"detail\":" + esc(s.detail) + ",\"kind\":" + std::to_string(symKindToLsp(s.kind)) +
             ",\"range\":" + range(d, s.rangeStartLine, s.rangeStartCol, s.rangeEndLine, s.rangeEndCol) + ",\"selectionRange\":" + range(d, s.line, s.col, s.line, s.endCol) +
             ",\"children\":[" + symTree(d, S, (int)i) + "]}";
    }
    return o;
}
static std::string ids(const J& id) { return id.t == J::Str ? esc(id.s) : std::to_string(id.i()); }
static void reply(const J& id, const std::string& result) { send("{\"jsonrpc\":\"2.0\",\"id\":" + ids(id) + ",\"result\":" + result + "}"); }

static void handle(const J& m) {
    const std::string& method = m["method"].s; const J& id = m["id"]; const J& pr = m["params"];
    bool isReq = id.t != J::Nul;
    if (method == "initialize") {
        std::string leg = "[";
        for (size_t i = 0; i < sizeof(kLspTypes) / sizeof(*kLspTypes); ++i) leg += (i ? "," : "") + esc(kLspTypes[i]);
        leg += "],\"tokenModifiers\":[";
        for (size_t i = 0; i < sizeof(kLspModifiers) / sizeof(*kLspModifiers); ++i) leg += (i ? "," : "") + esc(kLspModifiers[i]);
        leg += "]";
        reply(id, "{\"capabilities\":{\"textDocumentSync\":{\"openClose\":true,\"change\":2},\"documentSymbolProvider\":true,\"foldingRangeProvider\":true,"
                  "\"semanticTokensProvider\":{\"legend\":{\"tokenTypes\":" + leg + "},\"full\":true,\"range\":true}},\"serverInfo\":{\"name\":\"rinsyn-lsp\",\"version\":\"" RINSYN_VERSION "\"}}");
    } else if (method == "shutdown") { shutdownReq = true; reply(id, "null"); }
    else if (method == "exit") { std::exit(shutdownReq ? 0 : 1); }
    else if (method == "textDocument/didOpen") {
        const J& td = pr["textDocument"]; auto d = std::make_unique<Document>(); d->setText(td["text"].s); docs[td["uri"].s] = std::move(d); publish(td["uri"].s);
    } else if (method == "textDocument/didChange") {
        const std::string& uri = pr["textDocument"]["uri"].s; auto it = docs.find(uri); if (it == docs.end()) return;
        for (const J& c : pr["contentChanges"].a) {
            if (c["range"].t == J::Nul) it->second->setText(c["text"].s);
            else { const J& r = c["range"]; it->second->applyEditUtf16(r["start"]["line"].i(), r["start"]["character"].i(), r["end"]["line"].i(), r["end"]["character"].i(), c["text"].s); }
        }
        publish(uri);
    } else if (method == "textDocument/didClose") { docs.erase(pr["textDocument"]["uri"].s); send("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":" + esc(pr["textDocument"]["uri"].s) + ",\"diagnostics\":[]}}"); }
    else if (method == "textDocument/semanticTokens/full" || method == "textDocument/semanticTokens/range") {
        auto it = docs.find(pr["textDocument"]["uri"].s); if (it == docs.end()) { reply(id, "null"); return; }
        std::string a; auto v = it->second->lspSemanticTokens();
        // النطاق: نُرجع الكل (المحرر يقصّ)؛ آمن وسريع لأن الحساب تزايدي.
        for (size_t i = 0; i < v.size(); ++i) a += (i ? "," : "") + std::to_string(v[i]);
        reply(id, "{\"data\":[" + a + "]}");
    } else if (method == "textDocument/documentSymbol") {
        auto it = docs.find(pr["textDocument"]["uri"].s); if (it == docs.end()) { reply(id, "[]"); return; }
        reply(id, "[" + symTree(*it->second, it->second->symbols(), -1) + "]");
    } else if (method == "textDocument/foldingRange") {
        auto it = docs.find(pr["textDocument"]["uri"].s); if (it == docs.end()) { reply(id, "[]"); return; }
        std::string a; for (auto& f : it->second->folds()) { if (f.endLine <= f.startLine) continue; a += (a.empty() ? "" : ",") + std::string("{\"startLine\":") + std::to_string(f.startLine) + ",\"endLine\":" + std::to_string(f.endLine) + (f.kind == FoldKind::Comment ? ",\"kind\":\"comment\"" : f.kind == FoldKind::Preproc ? ",\"kind\":\"imports\"" : ",\"kind\":\"region\"") + "}"; }
        reply(id, "[" + a + "]");
    } else if (isReq) send("{\"jsonrpc\":\"2.0\",\"id\":" + ids(id) + ",\"error\":{\"code\":-32601,\"message\":\"method not found\"}}");
}

int main() {
    std::ios::sync_with_stdio(false);
    while (true) {
        std::string line; size_t len = 0; bool have = false;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) { if (have) break; continue; }
            if (line.rfind("Content-Length:", 0) == 0) { len = std::strtoul(line.c_str() + 15, nullptr, 10); have = true; }
        }
        if (!have) return 0;
        std::string body(len, '\0'); std::cin.read(&body[0], (std::streamsize)len); if ((size_t)std::cin.gcount() != len) return 0;
        P p{body}; J m = p.val(); if (p.ok && m.t == J::Obj) handle(m);
    }
}
