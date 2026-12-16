// rin_editor_engine.cpp
#include "rin_editor_engine.h"
#include "../rin_lexer.h"
#include "../rin_parser.h"
#include "../rin_common.h"
#include "../diagnostics/diagnostic.h"
#include "../diagnostics/diagnostic_engine.h"
#include "rin_passkit_highlight.h"
#include "rin_indsin_highlight.h"
#include "rin_editor_tools.h"
#include "rinsyn/rinsyn.h"   // RinSyn — مسار rinsyn/include يُضاف من CMake/اختبارات المحرر
#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <unordered_set>
#include <cctype>

namespace rinedit {

static int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

static std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> out;
    size_t pos = 0;
    while (true) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) {
            out.push_back(text.substr(pos));
            break;
        }
        out.push_back(text.substr(pos, nl - pos));
        pos = nl + 1;
    }
    if (out.empty()) out.push_back("");
    return out;
}

EditorEngine::EditorEngine() { lines_.push_back(""); }

void EditorEngine::setLanguage(const std::string& extension) {
    std::string ext = extension;
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    for (auto& c : ext) c = (char)std::tolower((unsigned char)c);
    language_ = (ext == "passkit") ? EditorLanguage::Passkit : EditorLanguage::Rin;
    indsinExt_ = (ext == "indsin" || ext == "inss"); // .inss = مكتبة indsin (وسوم)
    syn_.reset();   // يُعاد إنشاء مستند RinSyn باللغة الصحيحة عند أول تلوين
    synText_.clear();
}

void EditorEngine::setText(const std::string& text) {
    lines_ = splitLines(text);
    if (lines_.empty()) lines_.push_back("");
    cursor_ = {0, 0};
    selAnchor_ = {0, 0};
    hasSel_ = false;
    undoStack_.clear();
    redoStack_.clear();
}

std::string EditorEngine::getText() const {
    std::string out;
    for (size_t i = 0; i < lines_.size(); ++i) {
        out += lines_[i];
        if (i + 1 < lines_.size()) out += '\n';
    }
    return out;
}

std::string EditorEngine::getLine(int line) const {
    if (line < 0 || line >= (int)lines_.size()) return "";
    return lines_[line];
}

int EditorEngine::clampLine(int line) const {
    return std::max(0, std::min(line, (int)lines_.size() - 1));
}

int EditorEngine::clampCol(int line, int col) const {
    int len = (int)lines_[clampLine(line)].size();
    return std::max(0, std::min(col, len));
}

void EditorEngine::clampCursor() {
    cursor_.line = clampLine(cursor_.line);
    cursor_.col = clampCol(cursor_.line, cursor_.col);
}

void EditorEngine::getSelection(int* sl, int* sc, int* el, int* ec) const {
    Position a = selAnchor_, b = cursor_;
    if (a.line > b.line || (a.line == b.line && a.col > b.col)) std::swap(a, b);
    *sl = a.line; *sc = a.col; *el = b.line; *ec = b.col;
}

void EditorEngine::setCursor(int line, int col, bool extendSelection) {
    line = clampLine(line);
    col = clampCol(line, col);
    if (!extendSelection) {
        selAnchor_ = {line, col};
        hasSel_ = false;
    } else {
        if (!hasSel_) { selAnchor_ = cursor_; }
        hasSel_ = true;
    }
    cursor_ = {line, col};
    if (hasSel_ && selAnchor_.line == cursor_.line && selAnchor_.col == cursor_.col) hasSel_ = false;
}

void EditorEngine::setSelection(int aLine, int aCol, int bLine, int bCol) {
    aLine = clampLine(aLine); aCol = clampCol(aLine, aCol);
    bLine = clampLine(bLine); bCol = clampCol(bLine, bCol);
    selAnchor_ = {aLine, aCol};
    cursor_ = {bLine, bCol};
    hasSel_ = !(aLine == bLine && aCol == bCol);
}

void EditorEngine::collapseSelectionToCursor() {
    selAnchor_ = cursor_;
    hasSel_ = false;
}

std::string EditorEngine::textOfRange(int sl, int sc, int el, int ec) const {
    if (sl == el) return lines_[sl].substr(sc, ec - sc);
    std::string out = lines_[sl].substr(sc);
    for (int i = sl + 1; i < el; ++i) { out += '\n'; out += lines_[i]; }
    out += '\n';
    out += lines_[el].substr(0, ec);
    return out;
}

void EditorEngine::applyRawReplace(int sl, int sc, int el, int ec, const std::string& text, Position* outEnd) {
    std::string prefix = lines_[sl].substr(0, sc);
    std::string suffix = lines_[el].substr(ec);
    std::vector<std::string> parts = splitLines(text);
    std::vector<std::string> newLines;
    if (parts.size() == 1) {
        newLines.push_back(prefix + parts[0] + suffix);
    } else {
        newLines.push_back(prefix + parts.front());
        for (size_t i = 1; i + 1 < parts.size(); ++i) newLines.push_back(parts[i]);
        newLines.push_back(parts.back() + suffix);
    }
    lines_.erase(lines_.begin() + sl, lines_.begin() + el + 1);
    lines_.insert(lines_.begin() + sl, newLines.begin(), newLines.end());
    if (lines_.empty()) lines_.push_back("");
    if (outEnd) {
        if (parts.size() == 1) {
            outEnd->line = sl;
            outEnd->col = sc + (int)parts[0].size();
        } else {
            outEnd->line = sl + (int)parts.size() - 1;
            outEnd->col = (int)parts.back().size();
        }
    }
}

void EditorEngine::pushUndo(EditRecord rec) {
    redoStack_.clear();
    if (rec.coalescable && !undoStack_.empty()) {
        EditRecord& top = undoStack_.back();
        bool contiguous = top.coalescable &&
            top.newEndLine == rec.startLine && top.newEndCol == rec.startCol &&
            top.removedText.empty() && rec.removedText.empty() && // فقط إدراج متتابع خالص
            (rec.timestampMs - top.timestampMs) <= kCoalesceWindowMs;
        // كذلك دعم تجميع حذف Backspace متتابع (removedText يكبر للخلف)
        bool contiguousBackspace = top.coalescable &&
            top.insertedText.empty() && rec.insertedText.empty() &&
            rec.origEndLine == top.startLine && rec.origEndCol == top.startCol &&
            (rec.timestampMs - top.timestampMs) <= kCoalesceWindowMs;
        if (contiguous) {
            top.insertedText += rec.insertedText;
            top.newEndLine = rec.newEndLine;
            top.newEndCol = rec.newEndCol;
            top.cursorAfter = rec.cursorAfter;
            top.timestampMs = rec.timestampMs;
            return;
        }
        if (contiguousBackspace) {
            // rec يحذف حرفًا يقع مباشرة قبل بداية top الحالية: وسّع الحذف يسارًا.
            // origEnd (الحافة اليمنى الأصلية قبل أي حذف من هذه السلسلة) تبقى كما هي في top.
            top.removedText = rec.removedText + top.removedText;
            top.startLine = rec.startLine;
            top.startCol = rec.startCol;
            top.newEndLine = top.startLine;
            top.newEndCol = top.startCol;
            top.cursorAfter = rec.cursorAfter;
            top.timestampMs = rec.timestampMs;
            return;
        }
    }
    undoStack_.push_back(std::move(rec));
    if (undoStack_.size() > kMaxHistory) undoStack_.pop_front();
}

void EditorEngine::applyReplaceTracked(int sl, int sc, int el, int ec, const std::string& text, bool coalescable) {
    sl = clampLine(sl); el = clampLine(el);
    sc = clampCol(sl, sc); ec = clampCol(el, ec);
    if (sl > el || (sl == el && sc > ec)) { std::swap(sl, el); std::swap(sc, ec); }
    std::string removed = textOfRange(sl, sc, el, ec);
    Position before = cursor_;
    Position after;
    applyRawReplace(sl, sc, el, ec, text, &after);
    EditRecord rec;
    rec.startLine = sl; rec.startCol = sc;
    rec.origEndLine = el; rec.origEndCol = ec;
    rec.newEndLine = after.line; rec.newEndCol = after.col;
    rec.removedText = removed;
    rec.insertedText = text;
    rec.cursorBefore = before;
    rec.cursorAfter = after;
    rec.timestampMs = nowMs();
    rec.coalescable = coalescable;
    pushUndo(rec);
    cursor_ = after;
    selAnchor_ = after;
    hasSel_ = false;
}

void EditorEngine::replaceRange(int sl, int sc, int el, int ec, const std::string& text) {
    applyReplaceTracked(sl, sc, el, ec, text, false);
}

void EditorEngine::deleteSelectionIfAny() {
    if (!hasSel_) return;
    int sl, sc, el, ec;
    getSelection(&sl, &sc, &el, &ec);
    applyReplaceTracked(sl, sc, el, ec, "", false);
}

std::string EditorEngine::leadingWhitespace(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(0, i);
}

std::string EditorEngine::rtrim(const std::string& s) {
    size_t end = s.size();
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) --end;
    return s.substr(0, end);
}

static const std::unordered_map<char, char> kCloserOf = {{'(', ')'}, {'[', ']'}, {'{', '}'}};
static const std::unordered_map<char, char> kOpenerOf = {{')', '('}, {']', '['}, {'}', '{'}};

void EditorEngine::insertText(const std::string& text, bool smart) {
    if (hasSel_) {
        int sl, sc, el, ec;
        getSelection(&sl, &sc, &el, &ec);
        applyReplaceTracked(sl, sc, el, ec, text, false);
        return;
    }

    if (smart && text == "\n") {
        const std::string& curLine = lines_[cursor_.line];
        std::string before = curLine.substr(0, cursor_.col);
        std::string indent = leadingWhitespace(before);
        std::string trimmedBefore = rtrim(before);
        std::string toInsert = "\n" + indent;
        if (!trimmedBefore.empty() && trimmedBefore.back() == '{') toInsert += "    ";
        applyReplaceTracked(cursor_.line, cursor_.col, cursor_.line, cursor_.col, toInsert, false);
        return;
    }

    if (smart && text.size() == 1) {
        char c = text[0];
        const std::string& curLine = lines_[cursor_.line];
        char nextChar = (cursor_.col < (int)curLine.size()) ? curLine[cursor_.col] : '\0';
        bool isQuote = (c == '"' || c == '\'');

        // تخطٍّ فوق القوس/التنصيص المغلق الذي أُدرج تلقائيًا بالفعل
        bool typedIsCloser = kOpenerOf.count(c) > 0; // c هو قوس إغلاق مثل ) ] }
        if ((typedIsCloser || isQuote) && nextChar == c) {
            cursor_.col += 1;
            selAnchor_ = cursor_;
            hasSel_ = false;
            return;
        }

        if (kCloserOf.count(c) > 0) { // c هو قوس فتح مثل ( [ {
            std::string ins(1, c);
            ins += kCloserOf.at(c);
            applyReplaceTracked(cursor_.line, cursor_.col, cursor_.line, cursor_.col, ins, false);
            cursor_.col -= 1;
            selAnchor_ = cursor_;
            return;
        }

        if (isQuote) {
            bool nextIsWordChar = nextChar != '\0' &&
                (std::isalnum((unsigned char)nextChar) || nextChar == '_');
            if (!nextIsWordChar) {
                std::string ins(1, c);
                ins += c;
                applyReplaceTracked(cursor_.line, cursor_.col, cursor_.line, cursor_.col, ins, false);
                cursor_.col -= 1;
                selAnchor_ = cursor_;
                return;
            }
        }

        applyReplaceTracked(cursor_.line, cursor_.col, cursor_.line, cursor_.col, text, true);
        if (c == '}') applySmartDedentForClosingBrace();
        return;
    }

    applyReplaceTracked(cursor_.line, cursor_.col, cursor_.line, cursor_.col, text, false);
}

void EditorEngine::applySmartDedentForClosingBrace() {
    // المؤشر الآن مباشرة بعد '}' الذي أُدرج للتو.
    int line = cursor_.line;
    int closeCol = cursor_.col - 1;
    if (closeCol < 0) return;
    std::string beforeBrace = lines_[line].substr(0, closeCol);
    if (!rtrim(beforeBrace).empty()) return; // ليس القوس الوحيد على السطر

    // ابحث عن القوس '{' المطابق بالمسح للخلف عبر كامل النص
    int depth = 0;
    int ml = line, mc = closeCol;
    bool found = false;
    while (true) {
        if (mc == 0) {
            if (ml == 0) break;
            --ml;
            mc = (int)lines_[ml].size();
            continue;
        }
        --mc;
        char ch = lines_[ml][mc];
        if (ch == '}') ++depth;
        else if (ch == '{') {
            if (depth == 0) { found = true; break; }
            --depth;
        }
    }
    if (!found) return;
    std::string targetIndent = leadingWhitespace(lines_[ml]);
    std::string currentIndent = beforeBrace; // كله فراغات كما تحقّقنا أعلاه
    if (currentIndent == targetIndent) return;
    applyReplaceTracked(line, 0, line, closeCol, targetIndent, false);
}

void EditorEngine::deleteBackward() {
    if (hasSel_) { deleteSelectionIfAny(); return; }
    int line = cursor_.line, col = cursor_.col;
    if (col == 0 && line == 0) return;

    if (col > 0) {
        char deleted = lines_[line][col - 1];
        char next = (col < (int)lines_[line].size()) ? lines_[line][col] : '\0';
        bool isBracketPair = kCloserOf.count(deleted) && kCloserOf.at(deleted) == next;
        bool isQuotePair = (deleted == '"' || deleted == '\'') && next == deleted;
        if (isBracketPair || isQuotePair) {
            applyReplaceTracked(line, col - 1, line, col + 1, "", false);
            return;
        }
        applyReplaceTracked(line, col - 1, line, col, "", true);
        return;
    }
    // بداية سطر: دمج مع السطر السابق
    int prevLen = (int)lines_[line - 1].size();
    applyReplaceTracked(line - 1, prevLen, line, 0, "", false);
}

void EditorEngine::deleteForward() {
    if (hasSel_) { deleteSelectionIfAny(); return; }
    int line = cursor_.line, col = cursor_.col;
    int lineLen = (int)lines_[line].size();
    if (col >= lineLen) {
        if (line + 1 >= (int)lines_.size()) return;
        applyReplaceTracked(line, col, line + 1, 0, "", false);
        return;
    }
    applyReplaceTracked(line, col, line, col + 1, "", true);
}

bool EditorEngine::undo() {
    if (undoStack_.empty()) return false;
    EditRecord rec = undoStack_.back();
    undoStack_.pop_back();
    Position after;
    applyRawReplace(rec.startLine, rec.startCol, rec.newEndLine, rec.newEndCol, rec.removedText, &after);
    cursor_ = rec.cursorBefore;
    selAnchor_ = cursor_;
    hasSel_ = false;
    clampCursor();
    redoStack_.push_back(rec);
    return true;
}

bool EditorEngine::redo() {
    if (redoStack_.empty()) return false;
    EditRecord rec = redoStack_.back();
    redoStack_.pop_back();
    Position after;
    applyRawReplace(rec.startLine, rec.startCol, rec.origEndLine, rec.origEndCol, rec.insertedText, &after);
    cursor_ = rec.cursorAfter;
    selAnchor_ = cursor_;
    hasSel_ = false;
    clampCursor();
    undoStack_.push_back(rec);
    return true;
}

// --- أوامر مستوى-السطر --------------------------------------------------

void EditorEngine::duplicateCurrentLine() {
    int line = cursor_.line;
    int col = cursor_.col;
    const std::string& content = lines_[line];
    applyReplaceTracked(line, (int)content.size(), line, (int)content.size(), "\n" + content, false);
    cursor_ = {line + 1, col};
    selAnchor_ = cursor_;
}

void EditorEngine::deleteCurrentLine() {
    int line = cursor_.line;
    int col = cursor_.col;
    if (lines_.size() == 1) {
        applyReplaceTracked(0, 0, 0, (int)lines_[0].size(), "", false);
        cursor_ = {0, 0};
        selAnchor_ = cursor_;
        return;
    }
    if (line + 1 < (int)lines_.size()) {
        applyReplaceTracked(line, 0, line + 1, 0, "", false);
        cursor_ = {line, std::min(col, (int)lines_[std::min(line, (int)lines_.size() - 1)].size())};
    } else {
        int prevEnd = (int)lines_[line - 1].size();
        applyReplaceTracked(line - 1, prevEnd, line, (int)lines_[line].size(), "", false);
        cursor_ = {line - 1, prevEnd};
    }
    selAnchor_ = cursor_;
}

void EditorEngine::moveLineUp() {
    int line = cursor_.line;
    if (line == 0) return;
    int col = cursor_.col;
    std::string cur = lines_[line];
    std::string prev = lines_[line - 1];
    applyReplaceTracked(line - 1, 0, line, (int)cur.size(), cur + "\n" + prev, false);
    cursor_ = {line - 1, col};
    selAnchor_ = cursor_;
}

void EditorEngine::moveLineDown() {
    int line = cursor_.line;
    if (line + 1 >= (int)lines_.size()) return;
    int col = cursor_.col;
    std::string cur = lines_[line];
    std::string next = lines_[line + 1];
    applyReplaceTracked(line, 0, line + 1, (int)next.size(), next + "\n" + cur, false);
    cursor_ = {line + 1, col};
    selAnchor_ = cursor_;
}

void EditorEngine::toggleLineComment() {
    int sl, sc, el, ec;
    if (hasSel_) getSelection(&sl, &sc, &el, &ec);
    else { sl = el = cursor_.line; sc = cursor_.col; ec = cursor_.col; }
    sl = clampLine(sl); el = clampLine(el);
    if (el < sl) std::swap(sl, el);

    if (language_ == EditorLanguage::Passkit) {
        // passkit لا يملك تعليق سطر: كل سطر يُغلَّف بـ <!-- ... --> ويُفكّ الغلاف بالعكس.
        auto isWrapped = [](const std::string& l) {
            size_t a = l.find_first_not_of(" \t");
            if (a == std::string::npos) return true; // السطر الفارغ لا يُحتسَب
            size_t b = l.find_last_not_of(" \t\r");
            return b >= a + 6 && l.compare(a, 4, "<!--") == 0 && l.compare(b - 2, 3, "-->") == 0;
        };
        bool all = true;
        for (int i = sl; i <= el; ++i) if (!isWrapped(lines_[i])) { all = false; break; }
        std::vector<std::string> out;
        for (int i = sl; i <= el; ++i) {
            const std::string& l = lines_[i];
            size_t a = l.find_first_not_of(" \t");
            if (a == std::string::npos) { out.push_back(l); continue; }
            size_t b = l.find_last_not_of(" \t\r");
            if (all) {
                std::string inner = l.substr(a + 4, b - 2 - (a + 4));
                if (!inner.empty() && inner.front() == ' ') inner.erase(0, 1);
                if (!inner.empty() && inner.back() == ' ') inner.pop_back();
                out.push_back(l.substr(0, a) + inner + l.substr(b + 1));
            } else {
                out.push_back(l.substr(0, a) + "<!-- " + l.substr(a, b + 1 - a) + " -->" + l.substr(b + 1));
            }
        }
        std::string block;
        for (size_t i = 0; i < out.size(); ++i) { block += out[i]; if (i + 1 < out.size()) block += '\n'; }
        applyReplaceTracked(sl, 0, el, (int)lines_[el].size(), block, false);
        return;
    }

    bool allCommented = true;
    for (int i = sl; i <= el; ++i) {
        std::string trimmed = lines_[i];
        size_t firstNonWs = trimmed.find_first_not_of(" \t");
        if (firstNonWs == std::string::npos) continue; // سطر فارغ لا يُحتسَب
        if (trimmed.compare(firstNonWs, 2, "//") != 0) { allCommented = false; break; }
    }

    std::vector<std::string> newLines;
    for (int i = sl; i <= el; ++i) {
        const std::string& l = lines_[i];
        size_t firstNonWs = l.find_first_not_of(" \t");
        if (firstNonWs == std::string::npos) { newLines.push_back(l); continue; }
        if (allCommented) {
            size_t idx = l.find("//");
            if (idx == std::string::npos) { newLines.push_back(l); continue; }
            std::string after = l.substr(idx + 2);
            if (!after.empty() && after[0] == ' ') after = after.substr(1);
            newLines.push_back(l.substr(0, idx) + after);
        } else {
            newLines.push_back(l.substr(0, firstNonWs) + "// " + l.substr(firstNonWs));
        }
    }
    std::string block;
    for (size_t i = 0; i < newLines.size(); ++i) { block += newLines[i]; if (i + 1 < newLines.size()) block += '\n'; }
    int origEc = (int)lines_[el].size();
    applyReplaceTracked(sl, 0, el, origEc, block, false);
}

void EditorEngine::indentSelection() {
    int sl, sc, el, ec;
    if (hasSel_) getSelection(&sl, &sc, &el, &ec);
    else { sl = el = cursor_.line; }
    std::vector<std::string> newLines;
    for (int i = sl; i <= el; ++i) {
        newLines.push_back(lines_[i].empty() ? lines_[i] : ("    " + lines_[i]));
    }
    std::string block;
    for (size_t i = 0; i < newLines.size(); ++i) { block += newLines[i]; if (i + 1 < newLines.size()) block += '\n'; }
    int origEc = (int)lines_[el].size();
    applyReplaceTracked(sl, 0, el, origEc, block, false);
}

void EditorEngine::unindentSelection() {
    int sl, sc, el, ec;
    if (hasSel_) getSelection(&sl, &sc, &el, &ec);
    else { sl = el = cursor_.line; }
    std::vector<std::string> newLines;
    for (int i = sl; i <= el; ++i) {
        const std::string& l = lines_[i];
        int removed = 0;
        if (l.compare(0, 4, "    ") == 0) removed = 4;
        else if (!l.empty() && l[0] == '\t') removed = 1;
        else { while (removed < (int)l.size() && removed < 4 && l[removed] == ' ') ++removed; }
        newLines.push_back(l.substr(std::min((size_t)removed, l.size())));
    }
    std::string block;
    for (size_t i = 0; i < newLines.size(); ++i) { block += newLines[i]; if (i + 1 < newLines.size()) block += '\n'; }
    int origEc = (int)lines_[el].size();
    applyReplaceTracked(sl, 0, el, origEc, block, false);
}

// --- فحص/بحث --------------------------------------------------------------

int EditorEngine::checkBracketBalance() const {
    // في passkit تظهر الأقواس والتنصيص داخل النصوص والتعليقات بحرية؛ فحص الأقواس على طريقة Rin مضلِّل.
    if (language_ != EditorLanguage::Rin) return -1;
    if (looksLikeIndsinTags(lines_)) return -1; // الوسوم ونصوص الأبناء تحوي أقواساً حرّة
    struct Open { char ch; int line; };
    std::vector<Open> stack;
    for (int i = 0; i < (int)lines_.size(); ++i) {
        for (char c : lines_[i]) {
            if (kCloserOf.count(c)) stack.push_back({c, i + 1});
            else if (kOpenerOf.count(c)) {
                if (stack.empty() || kCloserOf.at(stack.back().ch) != c) return i + 1;
                stack.pop_back();
            }
        }
    }
    if (!stack.empty()) return stack.back().line;
    return -1;
}

std::vector<Match> EditorEngine::findAll(const std::string& query, bool caseSensitive) const {
    std::vector<Match> out;
    if (query.empty()) return out;
    auto norm = [&](std::string s) {
        if (!caseSensitive) for (auto& c : s) c = (char)std::tolower((unsigned char)c);
        return s;
    };
    std::string q = norm(query);
    for (int i = 0; i < (int)lines_.size(); ++i) {
        std::string hay = norm(lines_[i]);
        size_t pos = 0;
        while (true) {
            size_t idx = hay.find(q, pos);
            if (idx == std::string::npos) break;
            out.push_back({i, (int)idx, (int)(idx + q.size())});
            pos = idx + std::max<size_t>(q.size(), 1);
        }
    }
    return out;
}

Position EditorEngine::lineStartPosition(int oneBasedLine) const {
    int idx = clampLine(oneBasedLine - 1);
    return {idx, 0};
}

// --- تلوين نحوي حقيقي -------------------------------------------------------

static HighlightKind kindForToken(rin::TokenType t) {
    using TT = rin::TokenType;
    switch (t) {
        case TT::NUMBER: return HighlightKind::Number;
        case TT::STRING: return HighlightKind::String;
        case TT::IDENT: return HighlightKind::Ident;
        case TT::LPAREN: case TT::RPAREN: case TT::LBRACE: case TT::RBRACE:
        case TT::LBRACKET: case TT::RBRACKET:
            return HighlightKind::Bracket;
        case TT::AT: return HighlightKind::At;
        case TT::ERROR: return HighlightKind::Error;
        case TT::PLUS: case TT::MINUS: case TT::STAR: case TT::SLASH: case TT::PERCENT:
        case TT::EQUAL: case TT::EQUAL_EQUAL: case TT::BANG: case TT::BANG_EQUAL:
        case TT::LESS: case TT::LESS_EQUAL: case TT::GREATER: case TT::GREATER_EQUAL:
        case TT::COLON: case TT::COMMA: case TT::SEMICOLON: case TT::DOT: case TT::PIPE:
            return HighlightKind::Operator;
        case TT::END_OF_FILE:
            return HighlightKind::Default;
        // كلمات لغة الحاويات/الأنواع — هوية بنفسجية منفصلة عن الكلمات المفتاحية الأساسية
        // (let/if/while/fun...) التي تبقى زرقاء عبر الفرع default أدناه. بدون هذا الفرع
        // كانت كل هذه الكلمات تصل إلى default وتُلوَّن كـ Keyword خطأً (أزرق بدل بنفسجي).
        case TT::TEXT: case TT::CONTAINER: case TT::CONTAINERS: case TT::GROUP:
        case TT::VOLUME: case TT::SECTION: case TT::TRANSLATIONS: case TT::TRANSLATION:
        case TT::LINK: case TT::TYING: case TT::MERGE: case TT::INSTALLATION:
        case TT::SIMPLIFIED: case TT::SAVE: case TT::FILE_KW: case TT::END:
        case TT::PIPE_KW:
            return HighlightKind::Type;
        case TT::TRUE: case TT::FALSE: case TT::NIL:
            return HighlightKind::Constant;
        case TT::IF: case TT::ELSE: case TT::WHILE: case TT::FOR:
        case TT::RETURN: case TT::BREAK: case TT::CONTINUE:
            return HighlightKind::Control;
        default:
            // كل الكلمات المحجوزة الأخرى (let/if/while/fun/return/break/continue/...)
            return HighlightKind::Keyword;
    }
}

// rin::Lexer يُسقط تعليقات "//" بصمت أثناء المسح (لا يوجد TokenType لها إطلاقاً)، لذا لا
// يمكن استخراج مواضعها من التوكنز مباشرة. لكن بما أن scanTokens() (إن لم يرمِ استثناءً) يكون
// قد فسَّر *كل* حرف في المصدر كواحد من: مسافة/تبويب/سطر جديد، جزء من توكن حقيقي (بما فيها
// النصوص متعددة الأسطر)، أو تعليق — فإن أي "فجوة" متبقية على سطر ما بعد طرح كل نطاقات
// التوكنز منه، وليست فراغاً بيضاء بالكامل، يجب أن تكون تعليقاً (يبدأ حتماً بـ"//" وحتى نهاية
// السطر). هذه الدالة تستنتج تلك الفجوات دون أي حاجة لتعديل rin::Lexer نفسه.
static std::vector<HighlightSpan> computeCommentGaps(
    const std::vector<rin::Token>& tokens, const std::vector<std::string>& lines) {
    std::vector<HighlightSpan> comments;
    // occupied[line] = نطاقات [start,end) بايتيّة مُغطّاة بتوكن حقيقي على هذا السطر (قد يمتد
    // توكن نص واحد عبر عدة أسطر إن احتوى `\n` مُهرَّباً أو حرفياً).
    std::vector<std::vector<std::pair<int, int>>> occupied(lines.size());
    for (const rin::Token& tok : tokens) {
        if (tok.type == rin::TokenType::END_OF_FILE) continue;
        int startLine0 = tok.line - 1;
        // endLine غير متوفر مباشرة في Token (فقط line/col/endCol لسطر البداية)؛ التوكن الوحيد
        // القادر على امتداد أسطر متعددة فعلياً هو STRING، ونُقدّر امتداده بعدّ '\n' داخل lexeme.
        int spannedLines = 0;
        if (tok.type == rin::TokenType::STRING) {
            for (char c : tok.lexeme) if (c == '\n') spannedLines++;
        }
        int endLine0 = startLine0 + spannedLines;
        int startCol0 = std::max(0, tok.col - 1);
        if (startLine0 < 0 || startLine0 >= (int)lines.size()) continue;
        if (spannedLines == 0) {
            int endCol0 = tok.endCol - 1;
            occupied[startLine0].push_back({startCol0, std::max(startCol0, endCol0)});
        } else {
            // أول سطر: من startCol0 حتى نهاية نص السطر الفعلي (المُقتبس يستمر بعده).
            occupied[startLine0].push_back({startCol0, (int)lines[startLine0].size()});
            // الأسطر الوسطى بالكامل داخل السلسلة النصية.
            for (int l = startLine0 + 1; l < endLine0 && l < (int)lines.size(); ++l) {
                occupied[l].push_back({0, (int)lines[l].size()});
            }
            // آخر سطر: من بدايته حتى عمود الإغلاق endCol.
            if (endLine0 >= 0 && endLine0 < (int)lines.size()) {
                occupied[endLine0].push_back({0, std::max(0, tok.endCol - 1)});
            }
        }
    }

    for (size_t line = 0; line < lines.size(); ++line) {
        const std::string& text = lines[line];
        if (text.empty()) continue;
        auto& ranges = occupied[line];
        std::sort(ranges.begin(), ranges.end());
        int cursor = 0;
        for (const auto& r : ranges) {
            if (r.first > cursor) {
                // فجوة [cursor, r.first) غير مُغطّاة بأي توكن — تحقّق إن كانت تعليقاً حقيقياً.
                int gapEnd = r.first;
                int ws = cursor;
                while (ws < gapEnd && (text[ws] == ' ' || text[ws] == '\t' || text[ws] == '\r')) ws++;
                if (ws < gapEnd && ws + 1 < (int)text.size() && text[ws] == '/' && text[ws + 1] == '/') {
                    comments.push_back({(int)line, ws, gapEnd, HighlightKind::Comment});
                }
            }
            cursor = std::max(cursor, r.second);
        }
        // الفجوة الأخيرة بعد آخر توكن حتى نهاية السطر.
        int gapEnd = (int)text.size();
        if (cursor < gapEnd) {
            int ws = cursor;
            while (ws < gapEnd && (text[ws] == ' ' || text[ws] == '\t' || text[ws] == '\r')) ws++;
            if (ws < gapEnd && ws + 1 < (int)text.size() && text[ws] == '/' && text[ws + 1] == '/') {
                comments.push_back({(int)line, ws, gapEnd, HighlightKind::Comment});
            }
        }
    }
    return comments;
}

// ترويسة التنفيذ (#!/bin/rin + #!rin ...): rin::Lexer يُفرِّغها فلا توكنز لها — نلوّنها هنا يدوياً (docs/shebang.md).
// السطر الأول = Preprocessor، "#!rin" = At، اسم التوجيه = Control، "نصوص" = String، أرقام/مدد = Number،
// name:type في arg = Parameter + Type، التوجيه المجهول = Error (الـ CLI يرفضه صراحةً).
static void computeShebangHighlights(const std::vector<std::string>& lines, std::vector<HighlightSpan>& out) {
    static const char* known[] = {"require","budget","depth","engine","timeout","cwd","env","needs","help","arg","once","retry","watch","seal"};
    for (size_t li = 0; li < lines.size(); ++li) {
        const std::string& t = lines[li];
        if (t.size() < 2 || t[0] != '#' || t[1] != '!') break;
        int L = (int)li, n = (int)t.size();
        while (n > 0 && t[n - 1] == '\r') --n;
        if (li == 0) { out.push_back({L, 0, n, HighlightKind::Preprocessor}); continue; }
        if (t.compare(0, 5, "#!rin") != 0 || (n > 5 && t[5] != ' ' && t[5] != '\t')) { out.push_back({L, 0, n, HighlightKind::Error}); continue; }
        out.push_back({L, 0, 5, HighlightKind::At});
        int i = 5;
        while (i < n && (t[i] == ' ' || t[i] == '\t')) ++i;
        int ns = i;
        while (i < n && t[i] != ' ' && t[i] != '\t' && t[i] != '=' && t[i] != '"') ++i;
        std::string name = t.substr(ns, i - ns);
        bool ok = false; for (auto k : known) if (name == k) ok = true;
        if (i > ns) out.push_back({L, ns, i, ok ? HighlightKind::Control : HighlightKind::Error});
        if (name == "seal") { if (i < n) out.push_back({L, i, n, HighlightKind::Comment}); continue; }
        bool first = true;
        while (i < n) {
            char c = t[i];
            if (c == ' ' || c == '\t') { ++i; continue; }
            if (c == '"') {
                int e = i + 1;
                while (e < n && t[e] != '"') { if (t[e] == '\\' && e + 1 < n) ++e; ++e; }
                if (e < n) ++e;
                out.push_back({L, i, e, HighlightKind::String}); i = e; first = false; continue;
            }
            if (c == '=') { out.push_back({L, i, i + 1, HighlightKind::Operator}); ++i; continue; }
            int s = i;
            while (i < n && t[i] != ' ' && t[i] != '\t' && t[i] != '"' && t[i] != '=') ++i;
            std::string w = t.substr(s, i - s);
            if (name == "arg" && first) {
                size_t col = w.find(':');
                if (col == std::string::npos) out.push_back({L, s, i, HighlightKind::Parameter});
                else {
                    out.push_back({L, s, s + (int)col, HighlightKind::Parameter});
                    out.push_back({L, s + (int)col, s + (int)col + 1, HighlightKind::Punct});
                    out.push_back({L, s + (int)col + 1, i, HighlightKind::Type});
                }
            } else if (!w.empty() && (isdigit((unsigned char)w[0]) || w[0] == '-')) out.push_back({L, s, i, HighlightKind::Number});
            else out.push_back({L, s, i, HighlightKind::Constant});
            first = false;
        }
    }
}

// ───────────────────────── RinSyn ─────────────────────────
// مستند RinSyn تزايدي: نحسب أصغر مدى تغيّر بين النص الذي يمثّله ومحتوى lines_ الحالي (بادئة/لاحقة مشتركة
// على حدود محارف UTF-8) ونمرّره لـ applyEdit فيُعاد مسح الأسطر المتأثرة فقط. هكذا تبقى كل عمليات التحرير في
// المحرر (إدراج/حذف/تراجع/إعادة/أوامر الأسطر…) متزامنة تلقائياً دون ربط كل واحدة منها بالمستند يدوياً.
rinsyn::Document& EditorEngine::syncRinSyn_() const {
    const std::string text = getText();
    if (!syn_) {
        rinsyn::Options o;
        o.language = indsinExt_ ? rinsyn::Language::Indsin : rinsyn::Language::Auto;
        o.legacyKinds = false;   // الأنواع الكاملة 0..56 (Kotlin يلوّن 48..56 — انظر RinSyntax.kt)
        syn_ = std::make_shared<rinsyn::Document>(o);
        syn_->setText(text);
        synText_ = text;
        return *syn_;
    }
    if (text == synText_) return *syn_;

    const std::string& a = synText_;
    size_t pre = 0;
    const size_t maxPre = std::min(a.size(), text.size());
    while (pre < maxPre && a[pre] == text[pre]) ++pre;
    auto isCont = [](unsigned char c) { return (c & 0xC0) == 0x80; };
    // لا نقطع محرفاً متعدد البايتات: نرجع للخلف حتى حدّ محرف في النصّين.
    while (pre > 0 && ((pre < a.size() && isCont((unsigned char)a[pre])) ||
                        (pre < text.size() && isCont((unsigned char)text[pre])))) --pre;
    size_t suf = 0;
    const size_t maxSuf = std::min(a.size(), text.size()) - pre;
    while (suf < maxSuf && a[a.size() - 1 - suf] == text[text.size() - 1 - suf]) ++suf;
    while (suf > 0 && ((a.size() - suf < a.size() && isCont((unsigned char)a[a.size() - suf])) ||
                        (text.size() - suf < text.size() && isCont((unsigned char)text[text.size() - suf])))) --suf;

    auto lineCol = [&](size_t off, int& line, int& col) {
        line = 0;
        size_t lastNl = std::string::npos;
        for (size_t i = 0; i < off; ++i) if (a[i] == '\n') { ++line; lastNl = i; }
        col = (int)(off - (lastNl == std::string::npos ? 0 : lastNl + 1));
    };
    int sl, sc, el, ec;
    lineCol(pre, sl, sc);
    lineCol(a.size() - suf, el, ec);
    syn_->applyEdit(sl, sc, el, ec, std::string_view(text).substr(pre, text.size() - suf - pre));
    synText_ = text;
    // حماية: لو اختلف عدد الأسطر لأي سبب غير متوقع نعيد البناء كاملاً بدل عرض تلوين منزاح.
    if (syn_->lineCount() != (int)lines_.size()) { syn_->setText(text); }
    return *syn_;
}

std::vector<HighlightSpan> EditorEngine::computeHighlights() const {
    if (language_ == EditorLanguage::Passkit) return computePasskitHighlights(lines_);
#ifdef RINEDIT_LEGACY_HIGHLIGHT
    return computeHighlightsLegacy();
#else
    // RinSyn: Rin + مستندات indsin (.indsin أو ملف .rin بصياغة الوسوم — يكتشفه RinSyn تلقائياً) في مسار واحد.
    // لا يرمي أبداً: كود ناقص (نص غير مغلق، قوس مفقود…) يحتفظ بتلوينه بدل أن يفرغ كما كان يحدث مع rin::Lexer.
    std::vector<HighlightSpan> out;
    try {
        rinsyn::Document& doc = syncRinSyn_();
        const std::vector<rinsyn::Span>& sp = doc.spans();
        out.reserve(sp.size());
        for (const rinsyn::Span& s : sp) {
            if (s.kind == rinsyn::Kind::Default || s.endCol <= s.startCol) continue;
            if (s.line < 0 || s.line >= (int)lines_.size()) continue;
            out.push_back({s.line, s.startCol, s.endCol, static_cast<HighlightKind>(static_cast<int>(s.kind))});
        }
    } catch (...) {
        syn_.reset();                       // حالة غير متوقعة: نرجع للمسار القديم هذه المرة فقط
        return computeHighlightsLegacy();
    }
    return out;
#endif
}

// المسار القديم (rin::Lexer + مصنِّفات rin_editor_tools.h) — يبقى كاحتياط ولمقارنة الاختبارات.
std::vector<HighlightSpan> EditorEngine::computeHighlightsLegacy() const {
    if (language_ == EditorLanguage::Passkit) return computePasskitHighlights(lines_);
    if (indsinExt_ || looksLikeIndsinTags(lines_)) return computeIndsinHighlights(lines_);
    std::vector<HighlightSpan> out;
    std::string source = getText();
    try {
        rin::Lexer lexer(source);
        std::vector<rin::Token> tokens = lexer.scanTokens();
        // الكلمات السياقية للحلقات (each/repeat/where/yield/...) تصل من rin::Lexer كمعرِّفات عادية؛
        // نحسب نوع كل توكن أولاً ثم نمرّر المصنِّف السياقي (rin_editor_tools.h) ليُعيد تصنيفها.
        std::vector<HighlightKind> kinds(tokens.size());
        for (size_t i = 0; i < tokens.size(); ++i) {
            kinds[i] = kindForToken(tokens[i].type);
            if (kinds[i] == HighlightKind::Ident && i + 1 < tokens.size() &&
                tokens[i + 1].type == rin::TokenType::LPAREN) {
                // معرِّف متبوع مباشرة بقوس فتح: نمط استدعاء دالة — يُلوَّن بلون مميّز
                // (نفس أسلوب المحررات الاحترافية مثل VS Code Dark+).
                kinds[i] = HighlightKind::Call;
            }
        }
        tools::classifyLoopContext(tokens, kinds);
        tools::classifyConcepts(tokens, kinds);
        tools::classifyTemplates(tokens, kinds);
        tools::classifyPunctuation(tokens, kinds);
        for (size_t i = 0; i < tokens.size(); ++i) {
            const rin::Token& tok = tokens[i];
            if (tok.type == rin::TokenType::END_OF_FILE) continue;
            HighlightKind kind = kinds[i];
            if (kind == HighlightKind::Default) continue;
            int line0 = tok.line - 1;
            if (line0 < 0 || line0 >= (int)lines_.size()) continue;
            int startCol0 = tok.col - 1;
            int endCol0 = tok.endCol - 1;
            if (startCol0 < 0) startCol0 = 0;
            if (endCol0 <= startCol0) continue;
            out.push_back({line0, startCol0, endCol0, kind});
        }
        std::vector<HighlightSpan> comments = computeCommentGaps(tokens, lines_);
        out.insert(out.end(), comments.begin(), comments.end());
        computeShebangHighlights(lines_, out);
    } catch (...) {
        // نص مؤقتًا غير صالح نحويًا أثناء الكتابة (مثل علامة تنصيص لم تُغلَق بعد): rin::Lexer
        // يرمي استثناءً من داخل scanTokens() ولا يُرجع رموزًا جزئية، لذا نُعيد قائمة فارغة
        // (بلا تلوين) بدل تعطّل الواجهة بالكامل، إلى أن يُصلَح النص.
    }
    return out;
}

std::vector<std::string> EditorEngine::collectSuggestions(const std::string& prefix, int maxResults) const {
    std::vector<std::string> result;
    if (maxResults <= 0) return result;
    std::string prefixLower = prefix;
    for (auto& c : prefixLower) c = (char)std::tolower((unsigned char)c);

    auto startsWithPrefix = [&](const std::string& word) {
        if (word.size() < prefixLower.size()) return false;
        for (size_t i = 0; i < prefixLower.size(); ++i) {
            if (std::tolower((unsigned char)word[i]) != prefixLower[i]) return false;
        }
        return true;
    };

    // 1) الكلمات المحجوزة الفعلية للغة
    std::vector<std::string> keywordMatches;
    std::vector<std::string> languageKeywords = (language_ == EditorLanguage::Passkit)
        ? passkit::tagNames() : rin::keywordList();
    for (const std::string& kw : languageKeywords) {
        if (!prefixLower.empty() && !startsWithPrefix(kw)) continue;
        if (kw == prefix) continue; // النص المطابق تمامًا لما كُتب بالفعل لا فائدة من اقتراحه
        keywordMatches.push_back(kw);
    }
    // أسماء النوع/المساحات الأساسية التي ليست كلمات محجوزة: Set (docs/set.md) و Env (docs/env.md)
    for (const char* ns : {"Set", "Env"}) {
        if (language_ != EditorLanguage::Rin) break; // أسماء Rin فقط
        std::string kw = ns;
        if (!prefixLower.empty() && !startsWithPrefix(kw)) continue;
        if (kw == prefix) continue;
        if (std::find(keywordMatches.begin(), keywordMatches.end(), kw) == keywordMatches.end()) keywordMatches.push_back(kw);
    }
    // الكلمات السياقية للحلقات (each/repeat/where/yield/...): ليست محجوزة في rin::Lexer لكنها
    // جزء من اللغة، فتُقترح للإكمال في ملفات Rin فقط.
    if (language_ == EditorLanguage::Rin) {
        for (const std::string& kw : tools::contextualCompletionWords()) {
            if (!prefixLower.empty() && !startsWithPrefix(kw)) continue;
            if (kw == prefix) continue;
            if (std::find(keywordMatches.begin(), keywordMatches.end(), kw) == keywordMatches.end()) keywordMatches.push_back(kw);
        }
    }
    // دوال Rin المدمجة وأسماء النطاقات (من spec/builtins.auto.json في RinSyn): مصدر واحد مع التلوين.
    if (language_ == EditorLanguage::Rin) {
        for (const std::string& kw : rinsyn::completionWords()) {
            if (!prefixLower.empty() && !startsWithPrefix(kw)) continue;
            if (kw == prefix) continue;
            if (std::find(keywordMatches.begin(), keywordMatches.end(), kw) == keywordMatches.end()) keywordMatches.push_back(kw);
        }
    }
    std::sort(keywordMatches.begin(), keywordMatches.end());

    // 2) المعرِّفات (IDENT) الفريدة الظاهرة فعلاً في المستند الحالي
    std::unordered_set<std::string> identSet;
    if (language_ == EditorLanguage::Passkit) {
        // passkit ليس Rin: مسح بسيط للمعرِّفات (أسماء السمات/المتغيّرات) بدل rin::Lexer.
        for (const std::string& ln : lines_) {
            size_t i = 0;
            while (i < ln.size()) {
                size_t before = i;
                if (passkit::isIdentStart((unsigned char)ln[i])) {
                    size_t j = i;
                    while (j < ln.size() && passkit::isIdentChar((unsigned char)ln[j])) ++j;
                    std::string w = ln.substr(i, j - i);
                    if (w != prefix && w.size() > 1 && (prefixLower.empty() || startsWithPrefix(w))) identSet.insert(w);
                    i = j;
                } else {
                    ++i;
                }
                if (i <= before) i = before + 1;
            }
        }
    } else try {
        rin::Lexer lexer(getText());
        for (const rin::Token& tok : lexer.scanTokens()) {
            if (tok.type != rin::TokenType::IDENT) continue;
            if (tok.lexeme == prefix) continue;
            if (!prefixLower.empty() && !startsWithPrefix(tok.lexeme)) continue;
            identSet.insert(tok.lexeme);
        }
    } catch (...) {
        // مستند غير صالح نحويًا مؤقتًا أثناء الكتابة: نكتفي باقتراحات الكلمات المحجوزة أعلاه.
    }
    std::vector<std::string> identMatches(identSet.begin(), identSet.end());
    std::sort(identMatches.begin(), identMatches.end());

    for (const auto& kw : keywordMatches) {
        if ((int)result.size() >= maxResults) return result;
        result.push_back(kw);
    }
    for (const auto& id : identMatches) {
        if ((int)result.size() >= maxResults) return result;
        // لا نكرّر اقتراحاً موجوداً أصلاً ضمن الكلمات المحجوزة (مثل وسم email المكتوب في المستند)
        if (std::find(keywordMatches.begin(), keywordMatches.end(), id) != keywordMatches.end()) continue;
        result.push_back(id);
    }
    return result;
}

namespace {

DiagnosticSeverity toEditorSeverity(rin::diag::Severity s) {
    switch (s) {
        case rin::diag::Severity::Error:   return DiagnosticSeverity::Error;
        case rin::diag::Severity::Warning: return DiagnosticSeverity::Warning;
        case rin::diag::Severity::Note:    return DiagnosticSeverity::Note;
        case rin::diag::Severity::Help:    return DiagnosticSeverity::Help;
    }
    return DiagnosticSeverity::Error;
}

} // namespace

// يحوّل rin::diag::Diagnostic واحد (سطر/عمود 1-based من نظام Diagnostics) إلى EditorDiagnostic
// صفري القاعدة مُقيَّد ضمن حدود lines_ الفعلية، ويضيفه إلى out إن كان الموقع صالحًا.
void EditorEngine::appendEditorDiagnostic_(std::vector<EditorDiagnostic>& out,
                                            const rin::diag::Diagnostic& d) const {
    const auto& loc = d.location;
    if (!loc.isValid()) return;
    int line0 = loc.startLine - 1;
    if (line0 < 0 || line0 >= (int)lines_.size()) return;
    int lineLen = (int)lines_[line0].size();
    int startCol0 = std::max(0, loc.startCol - 1);
    // مدى متعدّد الأسطر أو عمود نهاية غير منطقي: نكتفي بتغطية بقية السطر الحالي من نقطة البداية،
    // حتى يبقى الخط المتعرّج ظاهرًا دومًا ولو بطول تقريبي بدل اختفائه كليًا.
    int endCol0 = (loc.endLine == loc.startLine) ? std::max(0, loc.endCol - 1) : lineLen;
    startCol0 = std::min(startCol0, lineLen);
    endCol0 = std::min(std::max(endCol0, startCol0 + 1), std::max(lineLen, startCol0 + 1));
    std::string message = d.message;
    if (d.reason) message += " — " + *d.reason;
    out.push_back({line0, startCol0, endCol0, toEditorSeverity(d.severity),
                    rin::diag::codeString(d.code), std::move(message)});
}

std::vector<EditorDiagnostic> EditorEngine::computeDiagnostics() const {
    std::vector<EditorDiagnostic> out;
    // ملف passkit ليس Rin: تشغيل rin::Parser عليه يُنتج أخطاء حمراء كاذبة على كل وسم.
    if (language_ != EditorLanguage::Rin) return out;
    // صياغة الوسوم ليست Rin خاماً (تُترجَم قبل التحليل): تشغيل rin::Parser عليها يُنتج أخطاء حمراء كاذبة.
    if (looksLikeIndsinTags(lines_)) return out;
    std::string source = getText();
    std::vector<rin::Token> tokens;
    try {
        rin::Lexer lexer(source);
        tokens = lexer.scanTokens();
    } catch (const rin::RinError& e) {
        // خطأ Lexer غير قابل للاستمرار (مثال: علامة تنصيص لم تُغلَق) — تشخيص واحد فقط، ولا نصل
        // أبدًا إلى مرحلة Parser على توكنز غير مكتملة.
        if (e.diagnostic) {
            appendEditorDiagnostic_(out, *e.diagnostic);
        } else if (e.line >= 1 && e.line - 1 < (int)lines_.size()) {
            int line0 = e.line - 1;
            int lineLen = (int)lines_[line0].size();
            out.push_back({line0, 0, std::max(1, lineLen), DiagnosticSeverity::Error, "E0010", e.message});
        }
        return out;
    } catch (...) {
        return out;
    }

    try {
        rin::diag::DiagnosticEngine engine;
        rin::Parser parser(tokens);
        parser.parseCollectingDiagnostics(engine);
        for (const auto& d : engine.all()) {
            appendEditorDiagnostic_(out, d);
        }
    } catch (const rin::RinError& e) {
        // Parser رمى خطأً غير قابل للاستمرار (نادر مع parseCollectingDiagnostics، لكن ممكن نظريًا
        // عند فشل التزامن). نضيفه كتشخيص واحد بدل فقدانه بصمت.
        if (e.diagnostic) {
            appendEditorDiagnostic_(out, *e.diagnostic);
        } else if (e.line >= 1 && e.line - 1 < (int)lines_.size()) {
            int line0 = e.line - 1;
            int lineLen = (int)lines_[line0].size();
            out.push_back({line0, 0, std::max(1, lineLen), DiagnosticSeverity::Error, "E0010", e.message});
        }
    } catch (...) {
        // نص غير صالح نحويًا مؤقتًا أثناء الكتابة بطريقة لم نتوقّعها — لا نُعطِّل الواجهة.
    }
    return out;
}

// --- أدوات احترافية ------------------------------------------------------------------------

namespace {
bool scanTokensSafe(const std::string& src, std::vector<rin::Token>& out) {
    try {
        rin::Lexer lexer(src);
        out = lexer.scanTokens();
        return true;
    } catch (...) {
        return false; // نص غير صالح مؤقتاً أثناء الكتابة
    }
}
} // namespace

std::vector<std::pair<int, int>> EditorEngine::computeFoldRanges() const {
    std::vector<std::pair<int, int>> out;
    if (language_ != EditorLanguage::Rin) return out;
    std::vector<rin::Token> toks;
    if (!scanTokensSafe(getText(), toks)) {
        // rin::Lexer رمى (نص غير مغلق أثناء الكتابة): نكمل بطيّ RinSyn بدل أن يختفي الطيّ كلياً.
        try {
            for (const rinsyn::Fold& f : syncRinSyn_().folds()) {
                if (f.startLine >= 0 && f.endLine > f.startLine && f.endLine < (int)lines_.size())
                    out.push_back({f.startLine, f.endLine});
            }
        } catch (...) {}
        return out;
    }
    for (const auto& r : tools::computeFoldRanges(toks)) {
        if (r.startLine >= 0 && r.endLine < (int)lines_.size()) out.push_back({r.startLine, r.endLine});
    }
    return out;
}

std::vector<EditorEngine::OutlineItem> EditorEngine::computeOutline() const {
    std::vector<OutlineItem> out;
    if (language_ != EditorLanguage::Rin) return out;
    std::vector<rin::Token> toks;
    if (!scanTokensSafe(getText(), toks)) {
        // احتياط RinSyn: هيكل الملف يبقى ظاهراً حتى والنص غير صالح مؤقتاً. kind: 0 دالة، 1 صنف، 2 متغير، 3 تسمية.
        try {
            for (const rinsyn::Symbol& sy : syncRinSyn_().symbols()) {
                if (sy.line < 0 || sy.line >= (int)lines_.size()) continue;
                int k;
                switch (sy.kind) {
                    case rinsyn::SymKind::Function: case rinsyn::SymKind::Method: k = 0; break;
                    case rinsyn::SymKind::Class: case rinsyn::SymKind::Struct:
                    case rinsyn::SymKind::Enum: case rinsyn::SymKind::Interface: k = 1; break;
                    case rinsyn::SymKind::Variable: case rinsyn::SymKind::Constant: k = 2; break;
                    case rinsyn::SymKind::Label: k = 3; break;
                    default: continue;
                }
                if (sy.depth > 0 && k == 2) continue;   // نفس سلوك المسار الأصلي: متغيرات المستوى العلوي فقط
                out.push_back({sy.line, sy.col, k, sy.name});
            }
        } catch (...) {}
        return out;
    }
    for (const auto& s : tools::computeOutline(toks)) {
        if (s.line < 0 || s.line >= (int)lines_.size()) continue;
        out.push_back({s.line, s.col, (int)s.kind, s.name});
    }
    return out;
}

bool EditorEngine::reindentDocument(int indentWidth) {
    if (language_ != EditorLanguage::Rin) return false;
    std::vector<rin::Token> toks;
    if (!scanTokensSafe(getText(), toks)) return false; // لا نُعيد المحاذاة على نص غير صالح
    int width = std::max(1, std::min(8, indentWidth));
    std::vector<std::string> next = tools::reindentLines(lines_, toks, std::string((size_t)width, ' '));
    if (next == lines_) return false;

    // يحفظ موضع المؤشر نسبةً لبداية نص سطره (وليس بالعمود الخام) ليبقى في نفس الكلمة.
    Position c = cursor_;
    auto lead = [](const std::string& s) { size_t i = 0; while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i; return (int)i; };
    int offsetInText = std::max(0, c.col - lead(lines_[c.line]));
    int newCol = lead(next[c.line]) + offsetInText;

    std::string joined;
    for (size_t i = 0; i < next.size(); ++i) { if (i) joined += '\n'; joined += next[i]; }
    int lastLine = (int)lines_.size() - 1;
    replaceRange(0, 0, lastLine, (int)lines_[lastLine].size(), joined); // سجلّ تراجع واحد
    setCursor(c.line, std::min(newCol, (int)lines_[c.line].size()), false);
    return true;
}

// ---------------------------------------------------------------------------------------
// IntelliSense
// ---------------------------------------------------------------------------------------

static const intel::Env& intelEnv() {
    static const intel::Env env = [] {
        intel::Env e;
        std::unordered_set<std::string> seen;
        for (const std::string& k : rin::keywordList()) if (seen.insert(k).second) e.keywords.push_back(k);
        // كلمات اللغة السياقية: كائنية + تحكّم + حلقات (ليست كلها محجوزة في rin::Lexer)
        for (const char* k : {"class", "struct", "interface", "trait", "enum", "extends", "implements", "uses", "instanceof",
                              "abstract", "final", "override", "static", "public", "private", "protected", "get", "set",
                              "self", "super", "try", "catch", "finally", "defer", "rethrow", "throw", "match", "case", "when", "otherwise", "unless",
                              "elif", "elseif", "ifnot", "until", "goal", "achieve"})
            if (seen.insert(k).second) e.contextual.push_back(k);
        for (const std::string& k : tools::contextualCompletionWords()) if (seen.insert(k).second) e.contextual.push_back(k);
        for (const tools::Snippet& s : tools::snippets()) e.snippets.push_back({s.trigger, s.title});
        return e;
    }();
    return env;
}

intel::CompletionResult EditorEngine::complete(bool explicitInvoke, int maxResults) const {
    intel::CompletionResult res;
    if (hasSel_) return res;
    if (language_ == EditorLanguage::Passkit) {
        // passkit ليس Rin: نلفّ الإكمال القديم (وسوم + معرّفات) في عناصر
        const std::string& ln = lines_[(size_t)cursor_.line];
        int ws = cursor_.col;
        while (ws > 0 && passkit::isIdentChar((unsigned char)ln[(size_t)ws - 1])) --ws;
        std::string prefix = ln.substr((size_t)ws, (size_t)(cursor_.col - ws));
        if (prefix.empty() && !explicitInvoke) return res;
        res.startCol = ws; res.endCol = cursor_.col;
        std::unordered_set<std::string> tags;
        for (const std::string& t : passkit::tagNames()) tags.insert(t);
        for (const std::string& s : collectSuggestions(prefix, maxResults)) {
            intel::CompletionItem it; it.label = s; it.insertText = s;
            it.kind = tags.count(s) ? intel::Kind::Tag : intel::Kind::Word;
            for (size_t i = 0; i < prefix.size() && i < s.size(); ++i) it.matchPos.push_back((int)i);
            res.items.push_back(std::move(it));
        }
        return res;
    }
    return intel::complete(lines_, cursor_.line, cursor_.col, intelEnv(), explicitInvoke, maxResults);
}

intel::SignatureHelp EditorEngine::signatureHelp() const {
    if (language_ == EditorLanguage::Passkit) return {};
    return intel::signatureHelp(lines_, cursor_.line, cursor_.col);
}

intel::SymbolInfo EditorEngine::describeAt(int line, int col) const {
    if (language_ == EditorLanguage::Passkit) return {};
    return intel::describe(lines_, line, col);
}

void EditorEngine::recordCompletionUse(const std::string& label) { intel::recordUse(label); }

bool EditorEngine::isSnippetTrigger(const std::string& word) { return tools::findSnippet(word) != nullptr; }

std::string EditorEngine::snippetTitle(const std::string& word) {
    const tools::Snippet* sn = tools::findSnippet(word);
    return sn ? std::string(sn->title) : std::string();
}

bool EditorEngine::expandSnippetAtCursor() {
    if (language_ != EditorLanguage::Rin || hasSel_) return false;
    const std::string& ln = lines_[cursor_.line];
    int end = cursor_.col, start = end;
    while (start > 0) {
        unsigned char ch = (unsigned char)ln[start - 1];
        if (std::isalnum(ch) || ch == '_') --start; else break;
    }
    if (start == end) return false;
    // لا نوسّع داخل كلمة أطول متصلة بنقطة (obj.each) ولا بعد let/fun (اسم متغير/دالة).
    if (start > 0 && ln[start - 1] == '.') return false;
    const tools::Snippet* sn = tools::findSnippet(ln.substr(start, end - start));
    if (!sn) return false;
    {
        std::string before = ln.substr(0, start);
        size_t e = before.find_last_not_of(" \t");
        if (e != std::string::npos) {
            size_t b = before.find_last_of(" \t", e);
            std::string prevWord = before.substr(b == std::string::npos ? 0 : b + 1, e - (b == std::string::npos ? 0 : b + 1) + 1);
            if (prevWord == "let" || prevWord == "fun") return false;
        }
    }
    std::string baseIndent = leadingWhitespace(ln);
    int relLine = 0, caretCol = 0;
    std::string body = tools::expandSnippetText(*sn, baseIndent, &relLine, &caretCol);
    int sl = cursor_.line;
    replaceRange(sl, start, sl, end, body);
    if (relLine == 0) caretCol += start; // أول سطر يبدأ من عمود بداية الكلمة
    setCursor(sl + relLine, std::min(caretCol, (int)lines_[sl + relLine].size()), false);
    return true;
}

} // namespace rinedit
