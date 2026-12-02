// rinsyn.cpp — Document: النص + الحالة التزايدية + الاستعلامات + مخرجات HTML/ANSI/JSON.
#include "rinsyn_semantic.h"
#include "rinsyn_tables.gen.h"
#include "vendor/rin_indsin_highlight.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

namespace rinsyn {

using namespace in;

const char* version() { return RINSYN_VERSION; }

const char* symKindName(SymKind k) {
    static const char* n[] = {"function", "method", "class", "struct", "enum", "interface", "variable", "constant", "property",
                              "container", "block", "template", "label", "import", "macro", "namespace", "program"};
    return n[(int)k];
}
int symKindToLsp(SymKind k) {   // LSP SymbolKind
    switch (k) {
        case SymKind::Function: return 12; case SymKind::Method: return 6; case SymKind::Class: return 5;
        case SymKind::Struct: return 23; case SymKind::Enum: return 10; case SymKind::Interface: return 11;
        case SymKind::Variable: return 13; case SymKind::Constant: return 14; case SymKind::Property: return 7;
        case SymKind::Container: return 3; case SymKind::Block: return 2; case SymKind::Template: return 12;
        case SymKind::Label: return 15; case SymKind::Import: return 2; case SymKind::Macro: return 12;
        case SymKind::Namespace: return 3; case SymKind::Program: return 2;
    }
    return 13;
}

const char* kindName(Kind k) { for (int i = 0; i < kKindInfoCount; ++i) if (kKindInfo[i].id == (int)k) return kKindInfo[i].name; return "Default"; }
const char* kindScope(Kind k) { for (int i = 0; i < kKindInfoCount; ++i) if (kKindInfo[i].id == (int)k) return kKindInfo[i].scope; return "source.rin"; }
Kind legacyKind(Kind k) { for (int i = 0; i < kLegacyMapCount; ++i) if (kLegacyMap[i].from == (int)k) return (Kind)kLegacyMap[i].to; return k; }
bool isReservedWord(std::string_view w) { return words().findReserved(w) != nullptr; }
bool isBuiltin(std::string_view w) { return words().has(words().builtins, w); }
std::vector<std::string> completionWords() {
    std::set<std::string> s; const Words& W = words();
    for (auto& r : W.reserved) s.insert(std::string(r.w));
    for (auto* v : {&W.contextual, &W.oop, &W.flow, &W.builtins, &W.namespaces, &W.hash}) for (auto w : *v) s.insert(std::string(w));
    return std::vector<std::string>(s.begin(), s.end());
}

struct Document::Impl {
    Options opt;
    std::vector<std::string> lines;
    std::vector<std::vector<Tok>> toks;
    std::vector<LState> states;           // حالة نهاية كل سطر
    Stats stats;
    bool dirty = true;
    std::vector<Tok> flat;
    SemResult sem;
    std::vector<Span> spans;
    std::vector<Diagnostic> diags;
    std::vector<Fold> folds;
    bool indsin = false;

    Impl() { lines.assign(1, ""); toks.assign(1, {}); states.assign(1, LState()); }

    // يعيد مسح [from, from+count) ثم يتابع حتى تتطابق الحالة (بما فيها مواضع فتح الأوضاع) مع القديمة.
    // sl/el: مدى التعديل القديم، shift: فرق عدد الأسطر؛ تُعدَّل مواضع الأسطر اللاحقة عند التوقف.
    void relexRange(int from, int count, LState prevOld, bool hasPrevOld, int sl = 0, int el = 0, int shift = 0) {
        int i = from;
        for (; i < from + count; ++i) lexOne(i);
        if (!hasPrevOld) { for (; i < (int)lines.size(); ++i) lexOne(i); return; }
        auto same = [&](const LState& n, const LState& o) {
            if (!(n == o)) return false;
            for (size_t k = 0; k < n.modes.size(); ++k) {
                int ol = o.modes[k].openLine;
                int mapped = ol > el ? ol + shift : (ol < sl ? ol : -1);
                if (mapped != n.modes[k].openLine || o.modes[k].openCol != n.modes[k].openCol) return false;
            }
            return true;
        };
        for (; i < (int)lines.size(); ++i) {
            if (same(states[i - 1], prevOld)) break;
            prevOld = states[i];
            lexOne(i);
        }
        if (shift != 0)
            for (int j = i; j < (int)lines.size(); ++j)
                for (Mode& m : states[j].modes) if (m.openLine > el) m.openLine += shift;
    }
    void lexOne(int i) {
        LState st = i > 0 ? states[i - 1] : LState();
        toks[i].clear();
        lexLine(lines[i], i, st, toks[i]);
        states[i] = std::move(st);
        ++stats.relexedLines;
    }

    void rebuild() {
        if (!dirty) return;
        indsin = opt.language == Language::Indsin || (opt.language == Language::Auto && rinedit::looksLikeIndsinTags(lines));
        if (indsin) {
            flat.clear(); sem = SemResult(); diags.clear(); folds.clear(); spans.clear();
            for (const auto& s : rinedit::computeIndsinHighlights(lines)) {
                Span x; x.line = s.line; x.startCol = s.startCol; x.endCol = s.endCol; x.kind = (Kind)(int)s.kind;
                if (opt.legacyKinds) x.kind = x.kind;   // 36..47 معروفة لمحرر أندرويد أصلاً
                spans.push_back(x);
            }
            stats.tokens = (int)spans.size(); stats.totalLines = (int)lines.size();
            dirty = false; return;
        }
        flat.clear();
        size_t total = 0; for (auto& t : toks) total += t.size();
        flat.reserve(total);
        for (auto& t : toks) flat.insert(flat.end(), t.begin(), t.end());
        sem = SemResult();
        analyze(flat, lines, opt, sem);
        stats.tokens = (int)flat.size(); stats.totalLines = (int)lines.size();

        // ─ spans ─
        spans.clear();
        for (const Tok& t : flat) {
            Kind k = t.k;
            if (k == Kind::Default) continue;
            if (opt.legacyKinds) k = legacyKind(k);
            if (t.e <= t.s) continue;
            if (!spans.empty()) {
                Span& b = spans.back();
                if (b.line == t.line && b.endCol == t.s && b.kind == k && b.mods == t.mods) { b.endCol = t.e; continue; }
            }
            Span s; s.line = t.line; s.startCol = t.s; s.endCol = t.e; s.kind = k; s.mods = t.mods;
            spans.push_back(s);
        }
        // الأسماء المعرِّفة تحمل modifier declaration
        for (Span& s : spans) {
            if (s.kind == Kind::FunctionDef || s.kind == Kind::Template || s.kind == Kind::Variable) s.mods |= 1;
            if (s.kind == Kind::Builtin || s.kind == Kind::Namespace) s.mods |= 2;
            if (s.kind == Kind::DocComment) s.mods |= 4;
            if (s.kind == Kind::Constant) s.mods |= 8;
        }

        // ─ diagnostics ─
        diags = sem.diags;
        const LState& fin = states.back();
        for (const Mode& m : fin.modes) {
            const char* msg = m.t == M_STR ? "نص \"…\" غير مغلق" : m.t == M_TPL ? "نص قالبي `…` غير مغلق" : m.t == M_EXPR ? "تعبير ${ … } غير مغلق" : m.t == M_FMT ? "تنسيق ${…:…} غير مغلق" : "كتلة piano غير مغلقة";
            Diagnostic d; d.line = m.openLine; d.startCol = m.openCol; d.endLine = m.openLine;
            d.endCol = std::min<int>((int)lines[m.openLine].size(), m.openCol + 1);
            d.severity = Severity::Error; d.code = "RS0100"; d.message = msg;
            diags.push_back(d);
        }
        std::stable_sort(diags.begin(), diags.end(), [](const Diagnostic& a, const Diagnostic& b) { return a.line != b.line ? a.line < b.line : a.startCol < b.startCol; });

        // ─ folds ─
        folds = sem.folds;
        {   // نصوص متعددة الأسطر
            int open = -1;
            for (const Tok& t : flat) {
                if (t.flags & F_STRSTART) open = t.line;
                if ((t.flags & F_STREND) && open >= 0) { if (t.line > open) folds.push_back({open, t.line, FoldKind::String}); open = -1; }
            }
        }
        {   // سلاسل تعليقات متتالية (سطر كامل)
            std::vector<char> onlyComment(lines.size(), 0);
            for (size_t i = 0; i < lines.size(); ++i) {
                bool c = false, other = false;
                for (const Tok& t : toks[i]) { if (t.t == TT::Comment || t.t == TT::DocComment) c = true; else other = true; }
                onlyComment[i] = c && !other;
            }
            for (size_t i = 0; i < lines.size();) {
                if (!onlyComment[i]) { ++i; continue; }
                size_t j = i; while (j + 1 < lines.size() && onlyComment[j + 1]) ++j;
                if (j > i) folds.push_back({(int)i, (int)j, FoldKind::Comment});
                i = j + 1;
            }
        }
        std::sort(folds.begin(), folds.end(), [](const Fold& a, const Fold& b) { return a.startLine != b.startLine ? a.startLine < b.startLine : a.endLine > b.endLine; });
        std::vector<Fold> uniq;
        for (const Fold& f : folds) if (f.endLine > f.startLine && (uniq.empty() || uniq.back().startLine != f.startLine)) uniq.push_back(f);
        folds = std::move(uniq);
        dirty = false;
    }
};

Document::Document(Options o) : d_(new Impl) { d_->opt = o; }
Document::~Document() { delete d_; }
const Options& Document::options() const { return d_->opt; }
void Document::setOptions(const Options& o) { d_->opt = o; d_->dirty = true; }
std::vector<Span> Document::rawTokens() {
    d_->rebuild();
    std::vector<Span> o;
    for (const Tok& t : d_->flat) if (t.flags & F_SIG) { Span s; s.line = t.line; s.startCol = t.s; s.endCol = t.e; s.kind = t.k; s.mods = t.mods; o.push_back(s); }
    return o;
}
bool Document::isIndsin() { d_->rebuild(); return d_->indsin; }
const Stats& Document::stats() const { return d_->stats; }
int Document::lineCount() const { return (int)d_->lines.size(); }
const std::string& Document::line(int i) const { static const std::string e; return (i >= 0 && i < (int)d_->lines.size()) ? d_->lines[i] : e; }
std::string Document::text() const {
    std::string o;
    for (size_t i = 0; i < d_->lines.size(); ++i) { if (i) o += '\n'; o += d_->lines[i]; }
    return o;
}

static std::vector<std::string> splitLines(std::string_view t) {
    std::vector<std::string> v; size_t b = 0;
    while (true) {
        size_t e = t.find('\n', b);
        if (e == std::string_view::npos) { v.emplace_back(t.substr(b)); break; }
        v.emplace_back(t.substr(b, e - b)); b = e + 1;
    }
    return v;
}

void Document::setText(std::string_view text) {
    Impl& d = *d_;
    d.lines = splitLines(text);
    d.toks.assign(d.lines.size(), {});
    d.states.assign(d.lines.size(), LState());
    d.stats.relexedLines = 0;
    d.relexRange(0, (int)d.lines.size(), LState(), false);
    d.dirty = true;
}

void Document::applyEdit(int sl, int sc, int el, int ec, std::string_view text) {
    Impl& d = *d_;
    int n = (int)d.lines.size();
    sl = std::max(0, std::min(sl, n - 1)); el = std::max(sl, std::min(el, n - 1));
    sc = std::max(0, std::min<int>(sc, (int)d.lines[sl].size())); ec = std::max(0, std::min<int>(ec, (int)d.lines[el].size()));
    if (sl == el && ec < sc) ec = sc;
    std::string combined = d.lines[sl].substr(0, sc);
    combined.append(text);
    combined.append(d.lines[el].substr(ec));
    std::vector<std::string> repl = splitLines(combined);
    LState prevOld = d.states[el];
    bool hasOld = el + 1 < n;
    d.lines.erase(d.lines.begin() + sl, d.lines.begin() + el + 1);
    d.toks.erase(d.toks.begin() + sl, d.toks.begin() + el + 1);
    d.states.erase(d.states.begin() + sl, d.states.begin() + el + 1);
    d.lines.insert(d.lines.begin() + sl, repl.begin(), repl.end());
    d.toks.insert(d.toks.begin() + sl, repl.size(), {});
    d.states.insert(d.states.begin() + sl, repl.size(), LState());
    // أرقام الأسطر داخل الرموز للأسطر اللاحقة المُزاحة تحتاج تحديثاً حتى لو لم يُعَد مسحها
    d.stats.relexedLines = 0;
    int shift = (int)repl.size() - (el - sl + 1);
    d.relexRange(sl, (int)repl.size(), prevOld, hasOld, sl, el, shift);
    if (shift != 0) {
        for (int i = sl + (int)repl.size(); i < (int)d.lines.size(); ++i)
            for (Tok& t : d.toks[i]) t.line = i;
    }
    d.dirty = true;
}

int Document::utf16Col(int line, int byteCol) const {
    const std::string& s = this->line(line);
    int u = 0; int n = std::min<int>(byteCol, (int)s.size());
    for (int i = 0; i < n; ++i) { unsigned char c = (unsigned char)s[i]; if ((c & 0xC0) == 0x80) continue; u += (c >= 0xF0) ? 2 : 1; }
    return u;
}
int Document::byteCol(int line, int col16) const {
    const std::string& s = this->line(line);
    int u = 0; size_t i = 0;
    while (i < s.size() && u < col16) { unsigned char c = (unsigned char)s[i]; int L = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4; u += (L == 4) ? 2 : 1; i += L; }
    return (int)std::min(i, s.size());
}
void Document::applyEditUtf16(int sl, int sc16, int el, int ec16, std::string_view text) {
    applyEdit(sl, byteCol(sl, sc16), el, byteCol(el, ec16), text);
}

const std::vector<Span>& Document::spans() { d_->rebuild(); return d_->spans; }
std::vector<Span> Document::spansInLines(int a, int b) {
    d_->rebuild();
    std::vector<Span> o;
    auto it = std::lower_bound(d_->spans.begin(), d_->spans.end(), a, [](const Span& s, int l) { return s.line < l; });
    for (; it != d_->spans.end() && it->line <= b; ++it) o.push_back(*it);
    return o;
}
const std::vector<Symbol>& Document::symbols() { d_->rebuild(); return d_->sem.symbols; }
const std::vector<Fold>& Document::folds() { d_->rebuild(); return d_->folds; }
const std::vector<Diagnostic>& Document::diagnostics() { d_->rebuild(); return d_->diags; }

BracketMatch Document::matchBracket(int line, int col) {
    d_->rebuild();
    BracketMatch m;
    auto& v = d_->sem.brackets;
    for (int probe : {col, col - 1}) {
        if (probe < 0) continue;
        auto it = std::lower_bound(v.begin(), v.end(), std::make_pair(line, probe), [](const BrEntry& e, const std::pair<int, int>& k) { return std::make_pair(e.line, e.col) < k; });
        if (it != v.end() && it->line == line && it->col == probe) {
            m.found = true; m.line0 = line; m.col0 = probe; m.line = it->pline; m.col = it->pcol;
            m.opening = std::make_pair(line, probe) < std::make_pair(it->pline, it->pcol);
            return m;
        }
    }
    return m;
}

int Document::symbolAt(int line, int col) {
    d_->rebuild();
    int best = -1;
    auto& s = d_->sem.symbols;
    for (int i = 0; i < (int)s.size(); ++i) {
        auto a = std::make_pair(s[i].rangeStartLine, s[i].rangeStartCol), b = std::make_pair(s[i].rangeEndLine, s[i].rangeEndCol), p = std::make_pair(line, col);
        if (a <= p && p <= b && (best < 0 || s[i].depth >= s[best].depth)) best = i;
    }
    return best;
}

std::string Document::wordAt(int line, int col, int* sc, int* ec) const {
    const std::string& s = this->line(line);
    int c = std::max(0, std::min<int>(col, (int)s.size()));
    auto isw = [&](int i) { return i >= 0 && i < (int)s.size() && (isIdChar((unsigned char)s[i]) || s[i] == '#'); };
    if (!isw(c) && isw(c - 1)) --c;
    if (!isw(c)) return "";
    int a = c, b = c;
    while (isw(a - 1)) --a;
    while (isw(b + 1)) ++b;
    if (sc) *sc = a;
    if (ec) *ec = b + 1;
    return s.substr(a, b + 1 - a);
}

std::vector<uint32_t> Document::lspSemanticTokens() {
    d_->rebuild();
    std::vector<uint32_t> out;
    int prevLine = 0, prevCol = 0;
    int typeIdx[256]; for (int& t : typeIdx) t = -1;
    for (int i = 0; i < kKindInfoCount; ++i) {
        if (!kKindInfo[i].lsp) continue;
        for (int t = 0; t < kLspTypeCount; ++t) if (std::string(kLspTypes[t]) == kKindInfo[i].lsp) { typeIdx[kKindInfo[i].id] = t; break; }
    }
    uint8_t baseMods[256] = {0}; for (int i = 0; i < kKindInfoCount; ++i) baseMods[kKindInfo[i].id] = kKindInfo[i].lspMods;
    for (const Span& s : d_->spans) {
        int ti = typeIdx[(int)(s.kind)];
        if (ti < 0) continue;
        int c0 = utf16Col(s.line, s.startCol), c1 = utf16Col(s.line, s.endCol);
        if (c1 <= c0) continue;
        int dl = s.line - prevLine;
        int dc = dl == 0 ? c0 - prevCol : c0;
        out.push_back((uint32_t)dl); out.push_back((uint32_t)dc); out.push_back((uint32_t)(c1 - c0));
        out.push_back((uint32_t)ti); out.push_back((uint32_t)(s.mods | baseMods[(int)s.kind]));
        prevLine = s.line; prevCol = c0;
    }
    return out;
}

// ───────────────────────── مساعدات أحادية الاستدعاء ─────────────────────────
std::vector<Span> highlight(std::string_view src, const Options& o) { Document d(o); d.setText(src); return d.spans(); }

static void jstr(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        switch (c) { case '"': o += "\\\""; break; case '\\': o += "\\\\"; break; case '\n': o += "\\n"; break; case '\r': o += "\\r"; break; case '\t': o += "\\t"; break;
            default: if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c; }
    }
    o += '"';
}

std::string toJson(std::string_view src, const Options& opt) {
    Document d(opt); d.setText(src);
    std::string o = "{\"version\":\"" RINSYN_VERSION "\",\"spans\":[";
    bool f = true;
    for (const Span& s : d.spans()) { if (!f) { o += ','; } f = false; o += "{\"line\":" + std::to_string(s.line) + ",\"start\":" + std::to_string(s.startCol) + ",\"end\":" + std::to_string(s.endCol) + ",\"kind\":" + std::to_string((int)s.kind) + ",\"name\":\"" + kindName(s.kind) + "\"}"; }
    o += "],\"symbols\":[";
    f = true;
    for (const Symbol& s : d.symbols()) {
        if (!f) { o += ','; } f = false;
        o += "{\"name\":"; jstr(o, s.name); o += ",\"kind\":\""; o += symKindName(s.kind); o += "\",\"detail\":"; jstr(o, s.detail);
        o += ",\"line\":" + std::to_string(s.line) + ",\"col\":" + std::to_string(s.col) + ",\"endLine\":" + std::to_string(s.rangeEndLine) + ",\"parent\":" + std::to_string(s.parent) + "}";
    }
    o += "],\"folds\":[";
    f = true;
    for (const Fold& s : d.folds()) { if (!f) { o += ','; } f = false; o += "{\"start\":" + std::to_string(s.startLine) + ",\"end\":" + std::to_string(s.endLine) + "}"; }
    o += "],\"diagnostics\":[";
    f = true;
    for (const Diagnostic& s : d.diagnostics()) {
        if (!f) { o += ','; } f = false;
        o += "{\"line\":" + std::to_string(s.line) + ",\"start\":" + std::to_string(s.startCol) + ",\"end\":" + std::to_string(s.endCol) + ",\"severity\":" + std::to_string((int)s.severity) + ",\"code\":\"" + s.code + "\",\"message\":"; jstr(o, s.message); o += "}";
    }
    o += "]}";
    return o;
}

static std::string kindClass(Kind k) {
    std::string n = kindName(k), r = "rs-";
    for (size_t i = 0; i < n.size(); ++i) { char c = n[i]; if (c >= 'A' && c <= 'Z') { if (i && n[i - 1] >= 'a' && n[i - 1] <= 'z') r += '-'; r += (char)(c + 32); } else r += c; }
    return r;
}

std::string toHtml(std::string_view src, const Options& opt) {
    Document d(opt); d.setText(src);
    auto spans = d.spans();
    std::string o = "<pre class=\"rinsyn\" dir=\"ltr\"><code>";
    size_t si = 0;
    auto esc = [&](const std::string& s, int a, int b) { for (int i = a; i < b; ++i) { char c = s[i]; if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else o += c; } };
    for (int l = 0; l < d.lineCount(); ++l) {
        const std::string& s = d.line(l);
        int pos = 0;
        while (si < spans.size() && spans[si].line == l) {
            const Span& sp = spans[si++];
            if (sp.startCol > pos) esc(s, pos, sp.startCol);
            o += "<span class=\"" + kindClass(sp.kind) + "\">"; esc(s, sp.startCol, sp.endCol); o += "</span>";
            pos = sp.endCol;
        }
        esc(s, pos, (int)s.size());
        if (l + 1 < d.lineCount()) o += '\n';
    }
    o += "</code></pre>";
    return o;
}

static void ansiColor(Kind k, int& r, int& g, int& b) {
    switch (k) {
        case Kind::Keyword: case Kind::Control: case Kind::TemplateKw: r = 86; g = 156; b = 214; break;
        case Kind::String: case Kind::Embedded: case Kind::FormatSpec: r = 206; g = 145; b = 120; break;
        case Kind::Number: case Kind::Constant: r = 181; g = 206; b = 168; break;
        case Kind::Comment: case Kind::DocComment: r = 106; g = 153; b = 85; break;
        case Kind::Call: case Kind::FunctionDef: case Kind::Template: r = 220; g = 220; b = 170; break;
        case Kind::Builtin: case Kind::Namespace: r = 78; g = 201; b = 176; break;
        case Kind::Type: case Kind::Class: r = 78; g = 201; b = 176; break;
        case Kind::Parameter: case Kind::Variable: case Kind::Property: r = 156; g = 220; b = 254; break;
        case Kind::Escape: case Kind::Interp: r = 215; g = 186; b = 125; break;
        case Kind::Preprocessor: case Kind::Macro: case Kind::At: r = 197; g = 134; b = 192; break;
        case Kind::Error: r = 244; g = 71; b = 71; break;
        case Kind::Modifier: case Kind::Label: r = 197; g = 134; b = 192; break;
        case Kind::Compare: case Kind::Operator: case Kind::Flow: r = 212; g = 212; b = 212; break;
        case Kind::Bracket0: r = 255; g = 215; b = 0; break; case Kind::Bracket1: r = 218; g = 112; b = 214; break; case Kind::Bracket2: r = 23; g = 159; b = 255; break;
        default: r = 212; g = 212; b = 212; break;
    }
}
std::string toAnsi(std::string_view src, const Options& opt) {
    Document d(opt); d.setText(src);
    auto spans = d.spans(); size_t si = 0; std::string o;
    for (int l = 0; l < d.lineCount(); ++l) {
        const std::string& s = d.line(l); int pos = 0;
        while (si < spans.size() && spans[si].line == l) {
            const Span& sp = spans[si++];
            if (sp.startCol > pos) o.append(s, pos, sp.startCol - pos);
            int r, g, b; ansiColor(sp.kind, r, g, b);
            char buf[40]; std::snprintf(buf, sizeof buf, "\x1b[38;2;%d;%d;%dm", r, g, b);
            o += buf; o.append(s, sp.startCol, sp.endCol - sp.startCol); o += "\x1b[0m";
            pos = sp.endCol;
        }
        o.append(s, pos, std::string::npos);
        if (l + 1 < d.lineCount()) o += '\n';
    }
    return o;
}

} // namespace rinsyn
