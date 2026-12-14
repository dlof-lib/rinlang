#include <cstring>
#include "rin_parser.h"
#include "rin_lexer.h"
#include "diagnostics/diagnostic_engine.h"
#include "diagnostics/source_manager.h"
#include <algorithm>
#include <cctype>
#include <unordered_set>
#include <unordered_map>
#include <cstdlib>
#include <functional>
#include <filesystem>
#include <set>

namespace rin {

Parser::Parser(std::vector<Token> toks, std::string filename) : tokens(std::move(toks)), file(std::move(filename)) {}

bool Parser::isAtEnd() const { return peek().type == TokenType::END_OF_FILE; }
const Token& Parser::peek() const { return tokens[current]; }
const Token& Parser::previous() const { return tokens[current - 1]; }
const Token& Parser::advance() { if (!isAtEnd()) current++; return previous(); }
bool Parser::check(TokenType type) const { return !isAtEnd() && peek().type == type; }

// Rin For+: هل عند الموضع i معامل مركّب `op=` أو `++`/`--` ملتصقان (يُعالَجان في assignment() لا في term/factor)؟
// kind: 1 = op=  ، 2 = ++/-- متبوعة بنهاية تعبير ( ) ; , } { أو نهاية الملف ). المعامل التالي المسافة (a - -b) لا يُلتقط.
static int rinCompoundAhead(const std::vector<Token>& t, size_t i) {
    if (i + 1 >= t.size()) return 0;
    const Token& a = t[i]; const Token& b = t[i + 1];
    if (a.line != b.line || a.endCol != b.col) return 0;
    if (b.type == TokenType::EQUAL &&
        (a.type == TokenType::PLUS || a.type == TokenType::MINUS || a.type == TokenType::STAR || a.type == TokenType::SLASH || a.type == TokenType::PERCENT))
        return 1;
    if (a.type == b.type && (a.type == TokenType::PLUS || a.type == TokenType::MINUS)) {
        TokenType n = i + 2 < t.size() ? t[i + 2].type : TokenType::END_OF_FILE;
        if (n == TokenType::RPAREN || n == TokenType::SEMICOLON || n == TokenType::COMMA || n == TokenType::RBRACE || n == TokenType::LBRACE || n == TokenType::END_OF_FILE) return 2;
    }
    return 0;
}

// Rin null-safe: `??` (قيمة افتراضية) و`??=` و`?.` (سلسلة اختيارية). كلها رموز ملتصقة بلا مسافات، فلا تتعارض مع الشرط الثلاثي `c ? a : b`.
// هل عند الموضع i الرمزان `??` ملتصقان؟
static bool rinNullishAhead(const std::vector<Token>& t, size_t i) {
    if (i + 1 >= t.size()) return false;
    const Token& a = t[i]; const Token& b = t[i + 1];
    return a.type == TokenType::QUESTION && b.type == TokenType::QUESTION && a.line == b.line && a.endCol == b.col;
}
// هل عند الموضع i الرموز `??=` ملتصقة (وليست `??==`)؟
static bool rinNullishAssignAhead(const std::vector<Token>& t, size_t i) {
    if (!rinNullishAhead(t, i) || i + 2 >= t.size()) return false;
    const Token& b = t[i + 1]; const Token& c = t[i + 2];
    return c.type == TokenType::EQUAL && c.line == b.line && b.endCol == c.col;
}
// هل عند الموضع i الرمزان `?.` ملتصقان ويتبعهما اسم أو `[` أو `(` ملتصق؟  kind: 1 = اسم، 2 = `[`، 3 = `(`
static int rinOptChainAhead(const std::vector<Token>& t, size_t i) {
    if (i + 2 >= t.size()) return 0;
    const Token& q = t[i]; const Token& d = t[i + 1]; const Token& n = t[i + 2];
    if (q.type != TokenType::QUESTION || d.type != TokenType::DOT) return 0;
    if (q.line != d.line || q.endCol != d.col || d.line != n.line || d.endCol != n.col) return 0;
    if (n.type == TokenType::LBRACKET) return 2;
    if (n.type == TokenType::LPAREN) return 3;
    if (n.type == TokenType::IDENT || n.type == TokenType::TEXT || n.type == TokenType::FILE_KW) return 1;
    return 0;
}
static int g_optChainSeq = 0;

// عناصر لغوية إضافية: السهم `=>` (رمزان ملتصقان = >)، وتطبيق القيم الافتراضية للمعاملات.
static bool rinFatArrowAt(const std::vector<Token>& t, size_t i) {
    if (i + 1 >= t.size()) return false;
    const Token& a = t[i]; const Token& b = t[i + 1];
    return a.type == TokenType::EQUAL && b.type == TokenType::GREATER && a.line == b.line && a.endCol == b.col;
}
// `**` رمزان STAR ملتصقان ولا يتبعهما `=`
static bool rinStarStarAt(const std::vector<Token>& t, size_t i) {
    if (i + 1 >= t.size()) return false;
    const Token& a = t[i]; const Token& b = t[i + 1];
    if (a.type != TokenType::STAR || b.type != TokenType::STAR || a.line != b.line || a.endCol != b.col) return false;
    if (i + 2 < t.size() && t[i + 2].type == TokenType::EQUAL && t[i + 2].line == b.line && t[i + 2].col == b.endCol) return false;
    return true;
}
// fun f(a, b = 2): يُحقن في أول الجسم  if (b == nil) { b = 2; }  ويُسجَّل أدنى عدد وسائط.
static void rinApplyParamDefaults(FunctionStmt& fn, const std::vector<ExprPtr>& defs, int line) {
    int first = -1;
    std::vector<StmtPtr> pro;
    for (size_t i = 0; i < defs.size() && i < fn.params.size(); ++i) {
        if (!defs[i]) continue;
        if (first < 0) first = static_cast<int>(i);
        auto var = std::make_shared<VariableExpr>(); var->name = fn.params[i]; var->line = line;
        auto nilLit = std::make_shared<LiteralExpr>(); nilLit->kind = LiteralExpr::Kind::NIL; nilLit->line = line;
        auto cmp = std::make_shared<BinaryExpr>(); cmp->left = var; cmp->op = TokenType::EQUAL_EQUAL; cmp->right = nilLit; cmp->line = line;
        auto asg = std::make_shared<AssignExpr>(); asg->name = fn.params[i]; asg->value = defs[i]; asg->line = line;
        auto es = std::make_shared<ExpressionStmt>(); es->expr = asg; es->line = line;
        auto blk = std::make_shared<BlockStmt>(); blk->statements.push_back(es); blk->line = line;
        auto ifs = std::make_shared<IfStmt>(); ifs->condition = cmp; ifs->thenBranch = blk; ifs->line = line;
        pro.push_back(ifs);
    }
    if (first < 0) return;
    fn.minArgs = first;
    fn.body->statements.insert(fn.body->statements.begin(), pro.begin(), pro.end());
}

bool Parser::checkNext(TokenType type) const {
    if (isAtEnd()) return false;
    if (current + 1 >= tokens.size()) return false;
    return tokens[current + 1].type == type;
}

bool Parser::match(std::initializer_list<TokenType> types) {
    for (auto t : types) {
        if (check(t)) { advance(); return true; }
    }
    return false;
}

diag::SourceLocation Parser::locOf(const Token& tok) const {
    int col = tok.col > 0 ? tok.col : 1;
    int endCol = tok.endCol > col ? tok.endCol
                 : col + std::max<int>(1, static_cast<int>(tok.lexeme.size()));
    return diag::SourceLocation(file, tok.line, col, tok.line, endCol);
}

RinError Parser::err(diag::Code code, const Token& tok, std::string message) const {
    diag::Diagnostic d(code, message, locOf(tok));
    return RinError(std::move(d));
}

RinError Parser::errAtLine(diag::Code code, int line, std::string message) const {
    diag::Diagnostic d(code, message, diag::SourceLocation::point(file, line, 1));
    return RinError(std::move(d));
}

RinError Parser::errRich(diag::Code code, const Token& tok, std::string message, std::string reason,
                          std::string hint, std::string expected, std::string found) const {
    diag::Diagnostic d(code, std::move(message), locOf(tok));
    if (!reason.empty()) d.withReason(std::move(reason));
    if (!hint.empty()) d.withHint(std::move(hint));
    if (!expected.empty()) d.expected = std::move(expected);
    if (!found.empty()) d.found = std::move(found);
    else d.found = (tok.type == TokenType::END_OF_FILE) ? "end of file"
                   : (tok.lexeme.empty() ? "an unexpected token" : ("`" + tok.lexeme + "`"));
    return RinError(std::move(d));
}

// يستخرج النص بين أول علامتي اقتباس مفردتين من رسائل مثل "Expected ')' after ..." -> ")"
// لملء الحقل expected: تلقائياً في consume() دون حاجة لإعادة صياغة كل رسالة قديمة يدوياً.
std::string Parser::extractQuoted(const std::string& message) {
    auto first = message.find('\'');
    if (first == std::string::npos) return "";
    auto second = message.find('\'', first + 1);
    if (second == std::string::npos) return "";
    return message.substr(first + 1, second - first - 1);
}

const Token& Parser::consume(TokenType type, const std::string& message) {
    if (check(type)) return advance();
    const Token& bad = peek();
    diag::Diagnostic d(diag::Code::E0012_MissingToken, message, locOf(bad));
    std::string quoted = extractQuoted(message);
    if (!quoted.empty()) d.expected = "`" + quoted + "`";
    d.found = (bad.type == TokenType::END_OF_FILE) ? "end of file" : ("`" + bad.lexeme + "`");
    d.withReason("the parser reached this point while still expecting the token above");
    // ملاحظة: حتى في وضع parseCollectingDiagnostics() نرمي دائماً هنا (بدل محاولة "التزييف" بإرجاع
    // bad كأنه استُهلك بنجاح) — الاسترداد (recovery) يحدث على مستوى العبارة كاملة في
    // parseCollectingDiagnostics() نفسها عبر synchronize()، ما يتجنّب تسلسل أخطاء وهمية لاحقة
    // ناتجة عن استخدام توكن لم يُستهلك فعلياً كأنه صحيح.
    throw RinError(std::move(d));
}

// نقاط التزامن: ';' / '}' / ')' / بداية '.end/...' — بعدها يُستأنف تحليل عبارات جديدة بأمان.
// يضمن التقدّم للأمام دائماً (على الأقل توكن واحد يُستهلَك) حتى لو كان checkClosingTag() صحيحاً
// فوراً (مثل وسم '.end/...' يتيماً بلا '@' مطابق في المستوى الأعلى) — بدون هذا الضمان يستدعي
// المستوى الأعلى declaration() على نفس التوكنات يتيمة إلى ما لا نهاية (حلقة لا تتقدّم أبداً).
void Parser::synchronize() {
    if (!isAtEnd()) advance();
    while (!isAtEnd()) {
        if (previous().type == TokenType::SEMICOLON) return;
        if (check(TokenType::RBRACE) || check(TokenType::RPAREN)) { advance(); return; }
        if (checkClosingTag()) return;
        advance();
    }
}

// ---- defer: اختزال وقت التحليل ----
// `defer S; rest...`  =>  `try { rest... } finally { S }`  (التنفيذ المتأخر LIFO ينتج طبيعياً من التعشيش).
// عبارة defer تُنتَج من statement() كعلامة: TryCatchStmt{fromDefer=true, tryBranch=null, finallyBranch={S}}.
// هذه الدالة تلفّ ما بعد كل علامة داخل tryBranch. تُستدعى من block() ومن المستوى الأعلى (parse()).
static bool isDeferMarker(const StmtPtr& st) {
    auto t = std::dynamic_pointer_cast<TryCatchStmt>(st);
    return t && t->fromDefer && !t->tryBranch;
}
static void applyDefers(std::vector<StmtPtr>& stmts) {
    for (size_t i = stmts.size(); i-- > 0;) {
        if (!isDeferMarker(stmts[i])) continue;
        auto marker = std::static_pointer_cast<TryCatchStmt>(stmts[i]);
        auto body = std::make_shared<BlockStmt>();
        body->line = marker->line;
        body->statements.assign(stmts.begin() + i + 1, stmts.end());
        marker->tryBranch = body;
        marker->needsInterp = true;
        stmts.erase(stmts.begin() + i + 1, stmts.end());
    }
}

// ---- @start { } / @end { } : بداية ونهاية الكود (docs/shorthand.md) ----
// عبارات @start تُنقل لأول البرنامج (بترتيبها)، وعبارات @end لآخره (بترتيبها). تُدمَج عباراتها مباشرة في النطاق
// الأعلى بلا كتلة، فتبقى متغيراتها ودوالها مرئية لبقية البرنامج. @end تعمل عند انتهاء الملف طبيعياً.
static thread_local std::vector<StmtPtr> g_startStmts;
static thread_local std::vector<StmtPtr> g_endFns;   // دوال __end_N (تُرفَع hoisting فتُعرَّف أولاً)
static thread_local std::vector<StmtPtr> g_endRegs;  // استدعاءات __atexit("__end_N") — تُسجَّل بعد @start وقبل الجسم
static thread_local int g_endCounter = 0;            // فريد عبر الملفات المستوردة فلا تتصادم أسماء __end_N
static thread_local int g_declDepth = 0;
struct DeclDepthGuard { DeclDepthGuard() { ++g_declDepth; } ~DeclDepthGuard() { --g_declDepth; } };

static void applyStartEnd(std::vector<StmtPtr>& statements) {
    if (g_startStmts.empty() && g_endFns.empty()) return;
    std::vector<StmtPtr> out;
    out.reserve(statements.size() + g_startStmts.size() + g_endFns.size() * 2);
    for (auto& st : g_endFns) out.push_back(st);
    for (auto& st : g_startStmts) out.push_back(st);
    for (auto& st : g_endRegs) out.push_back(st);
    for (auto& st : statements) out.push_back(st);
    statements = std::move(out);
    g_startStmts.clear(); g_endFns.clear(); g_endRegs.clear();
}

std::vector<StmtPtr> Parser::parseCollectingDiagnostics(diag::DiagnosticEngine& engine) {
    std::vector<StmtPtr> statements;
    g_startStmts.clear(); g_endFns.clear(); g_endRegs.clear();
    try {
        expandLoopTemplates();
    } catch (RinError& e) {
        if (e.diagnostic) engine.emit(*e.diagnostic);
        else engine.emit(diag::Diagnostic(diag::Code::E0010_ParserError, e.message,
                                           diag::SourceLocation::point(file, e.line, 1)));
        return statements;
    }
    while (!isAtEnd()) {
        try {
            statements.push_back(declaration());
        } catch (RinError& e) {
            if (e.diagnostic) engine.emit(*e.diagnostic);
            else engine.emit(diag::Diagnostic(diag::Code::E0010_ParserError, e.message,
                                               diag::SourceLocation::point(file, e.line, 1)));
            synchronize();
        }
    }
    applyDefers(statements);
    applyStartEnd(statements);
    return statements;
}

std::vector<StmtPtr> Parser::parse() {
    std::vector<StmtPtr> statements;
    g_startStmts.clear(); g_endFns.clear(); g_endRegs.clear();
    expandLoopTemplates();
    while (!isAtEnd()) statements.push_back(declaration());
    applyDefers(statements);
    applyStartEnd(statements);
    return statements;
}

// مكدّس بنود catch الجاري تحليلها (لـ `rethrow;` وتعليم needsInterp) -- محلي للخيط، بلا تغيير في rin_parser.h.
static thread_local std::vector<TryCatchStmt*> g_catchStack;
// > 0 أثناء قراءة عنصر داخل [ ] أو { } حرفية: `[` تسبقها مسافة تبدأ عنصراً جديداً لا فهرسة (فاصلة اختيارية، docs/shorthand.md)
static thread_local int g_litItemDepth = 0;

// مقارنة بلا حساسية لحالة الأحرف (ASCII) — لـ @Container.TB / @container.tb
static bool tbIeq(const std::string& a, const char* b) {
    size_t n = std::strlen(b); if (a.size() != n) return false;
    for (size_t i = 0; i < n; ++i) if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
    return true;
}

StmtPtr Parser::declaration() {
    DeclDepthGuard declDepthGuard_;
    if (auto lv2 = loopsV2Statement()) return lv2; // each / repeat / loop / retry / name: loop
    // Modules: 'export let/fun/class/struct/enum ...' -- 'export' كلمة سياقية غير محجوزة (نفس
    // أسلوب class/struct/enum أدناه بالضبط)، مُميَّزة بالنظر خطوة إضافية للأمام: يجب أن يتبعها
    // مباشرة LET أو FUN أو IDENT("class"/"struct"/"enum") تحديداً، وإلا فهي مجرد اسم متغيّر/دالة
    // عادي اسمه "export" في أي سياق آخر (نداء `export(x)`، إسناد `export = 5;`، إلخ) فلا نتدخّل.
    // إعادة التصدير: export { a, b as c } from "path";  -> يستورد الأسماء ويُصدّرها من هذه الوحدة (واجهة تجميعية)
    // export * from "path";  -> يعيد تصدير كل أسماء تلك الوحدة المُصدَّرة
    if (check(TokenType::IDENT) && peek().lexeme == "export" && checkNext(TokenType::STAR)) {
        Token kw = advance(); advance(); // 'export' '*'
        if (!(check(TokenType::IDENT) && peek().lexeme == "from"))
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'from' after 'export *'",
                          "`export * from \"path\";` re-exports everything another module exports",
                          "add `from \"path\";`", "'from'");
        advance(); // 'from'
        Token pathTok = consumeStaticText("Expected a string path after 'from'");
        consume(TokenType::SEMICOLON, "Expected ';' after export statement");
        auto pathExpr = std::make_shared<LiteralExpr>();
        pathExpr->kind = LiteralExpr::Kind::STRING; pathExpr->str = pathTok.lexeme; pathExpr->line = pathTok.line;
        auto st = std::make_shared<ImportStmt>();
        st->path = pathExpr; st->line = kw.line; st->reexportAll = true; st->exported = true;
        return st;
    }
    if (check(TokenType::IDENT) && peek().lexeme == "export" && checkNext(TokenType::LBRACE)) {
        advance(); // 'export'
        StmtPtr re = importSelectedStatement();
        re->exported = true;
        return re;
    }
    if (check(TokenType::IDENT) && peek().lexeme == "export" && current + 1 < tokens.size()) {
        const Token& after = tokens[current + 1];
        bool followedByDeclaration =
            after.type == TokenType::LET || after.type == TokenType::FUN ||
            (after.type == TokenType::IDENT &&
             (after.lexeme == "class" || after.lexeme == "struct" || after.lexeme == "enum" ||
              after.lexeme == "interface" || after.lexeme == "trait" ||
              after.lexeme == "abstract" || after.lexeme == "final"));
        if (followedByDeclaration) {
            advance(); // 'export'
            StmtPtr inner = declaration();
            inner->exported = true;
            // `export let a, b from "p";` / `export let * from "p";` => إعادة تصدير (نفس `export { a, b } from` / `export * from`)
            if (inner->stmtKind == StmtKind::ImportStmt) {
                auto is = std::static_pointer_cast<ImportStmt>(inner);
                if (!is->alias.empty())
                    throw errRich(diag::Code::E0013_InvalidExpression, tokens[current > 0 ? current - 1 : 0], "`export let * as ns from` is not supported",
                                  "a namespace is a local handle, not a list of names a module can re-export",
                                  "write `export let * from \"p\";` or `export let a, b from \"p\";`", "a re-export form");
                is->reexportAll = true;
            }
            return inner;
        }
    }
    if (match({TokenType::LET})) return letDeclaration();
    if (match({TokenType::FUN})) return functionDeclaration();
    // OOP: 'class'/'struct'/'enum' كلمات سياقية غير محجوزة (بنفس أسلوب route/row/document/warp/
    // state أعلاه بالضبط)، مُميَّزة بالنظر خطوة إضافية للأمام (IDENT — اسم الصنف/التعداد — مباشرة
    // بعدها) حتى لا تصطدم باستخدام أي منها اسم متغيّر عادي في أي سياق آخر.
    // Rin 1.0: 'abstract class X' / 'final class X' / 'abstract final class X' (المعدِّلات قبل 'class' فقط).
    // نمسح للأمام فوق كلمات abstract/final المتتالية، ثم يجب أن نجد IDENT("class") يتبعها اسم الصنف،
    // وإلا فهي مجرد اسم متغيّر/دالة عادي (مثلاً نداء `final(x)`) فلا نتدخّل.
    if (check(TokenType::IDENT) && (peek().lexeme == "abstract" || peek().lexeme == "final")) {
        size_t k = current;
        bool abs = false, fin = false;
        while (k < tokens.size() && tokens[k].type == TokenType::IDENT &&
               (tokens[k].lexeme == "abstract" || tokens[k].lexeme == "final")) {
            if (tokens[k].lexeme == "abstract") abs = true; else fin = true;
            k++;
        }
        if (k + 1 < tokens.size() && tokens[k].type == TokenType::IDENT && tokens[k].lexeme == "class" &&
            tokens[k + 1].type == TokenType::IDENT) {
            if (abs && fin) {
                throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                              "a class cannot be both 'abstract' and 'final'",
                              "an abstract class exists only to be extended, while a final class can never be extended",
                              "remove one of the two modifiers", "'abstract' or 'final'");
            }
            current = k + 1; // تجاوز المعدِّلات و'class'
            return classDeclarationEx(false, ClassKind::Class, abs, fin);
        }
    }
    if (check(TokenType::IDENT) && peek().lexeme == "interface" && checkNext(TokenType::IDENT)) {
        advance(); // 'interface'
        return classDeclarationEx(false, ClassKind::Interface, false, false);
    }
    if (check(TokenType::IDENT) && peek().lexeme == "trait" && checkNext(TokenType::IDENT)) {
        advance(); // 'trait'
        return classDeclarationEx(false, ClassKind::Trait, false, false);
    }
    if (check(TokenType::IDENT) && peek().lexeme == "class" && checkNext(TokenType::IDENT)) {
        advance(); // 'class'
        return classDeclaration(false);
    }
    if (check(TokenType::IDENT) && peek().lexeme == "struct" && checkNext(TokenType::IDENT)) {
        advance(); // 'struct'
        return classDeclaration(true);
    }
    if (check(TokenType::IDENT) && peek().lexeme == "enum" && checkNext(TokenType::IDENT)) {
        advance(); // 'enum'
        return enumDeclaration();
    }
    // ---- المتغيرات الحيّة (Living Variables) — كلمات سياقية غير محجوزة بنفس أسلوب make/class/enum ----
    // كل كلمة تُميَّز بشكل ما يليها تحديداً، فتبقى أسماء عادية في أي سياق آخر (نداء `tape(x)`، إسناد
    // `fuse = 1;`، إلخ): stone/gauge/tape/lens/fuse/bell + IDENT (اسم)، trial + '{'، undo/redo/rearm/unbell
    // + IDENT، abort + ';'. التفاصيل الكاملة في docs/living-variables.md.
    if (check(TokenType::IDENT) && checkNext(TokenType::IDENT)) {
        const std::string& kw = peek().lexeme;
        if (kw == "stone" || kw == "gauge" || kw == "tape" || kw == "lens" || kw == "fuse") return liveDeclaration();
        // val (docs/val.md): قيمة تفاعلية — كلمة سياقية بنفس القاعدة (val + IDENT)؛ touch/unval أفعالها.
        if (kw == "val") return liveDeclaration();
        // عائلة الشروط (docs/base-accept.md): base/accept + inc/dec/rebase/rewind — كلها كلمات سياقية بنفس القاعدة.
        if (kw == "base" || kw == "accept") return liveDeclaration();
        // pre/post (docs/pre-post.md): ما قبل / ما بعد — عقد انتقال حول الإسناد، كلمتان سياقيتان بنفس القاعدة.
        if (kw == "pre" || kw == "post") return liveDeclaration();
        // label/define (docs/label-define.md): تسمية وتعريف — كلمتان سياقيتان بنفس القاعدة.
        if (kw == "label" || kw == "define") return liveDeclaration();
        // dialog (docs/dialog.md): حوار متغيّر للحاوية — dialog/open/close/ask/reply كلمات سياقية بنفس القاعدة (كلمة + IDENT)
        if (kw == "dialog") return liveDeclaration();
        if (kw == "reply") return bellDeclaration();
        if (kw == "open" || kw == "close" || kw == "ask") return liveActionStatement();
        if (kw == "bell") return bellDeclaration();
        // timer (docs/TIMER.md): مؤقّت حيّ — timer/tick/ring/start/pause/resume/stop/reset/restart/lap/extend كلمات سياقية بنفس القاعدة (كلمة + IDENT)
        if (kw == "timer") return liveDeclaration();
        if (kw == "tick" || kw == "ring") return bellDeclaration();
        if (kw == "start" || kw == "pause" || kw == "resume" || kw == "stop" || kw == "reset" || kw == "restart" || kw == "lap" || kw == "extend") return liveActionStatement();
        if (kw == "undo" || kw == "redo" || kw == "rearm" || kw == "unbell" ||
            kw == "inc" || kw == "dec" || kw == "rebase" || kw == "rewind" ||
            kw == "touch" || kw == "unval") return liveActionStatement();
    }
    if (check(TokenType::IDENT) && peek().lexeme == "trial" && checkNext(TokenType::LBRACE)) return trialStatement();
    if (check(TokenType::IDENT) && peek().lexeme == "abort" && checkNext(TokenType::SEMICOLON)) return liveActionStatement();

    // 'make name = expr;' / 'make name;' -> صيغة إنجليزية مبسّطة سهلة التعلّم، مرادف كامل لِـ
    // 'let name = expr;' (يفوّض مباشرة إلى letDeclaration() نفسها، فيرث كل سلوكها بلا أي فرق).
    // 'make' كلمة سياقية غير محجوزة (تُقرأ IDENT عادي، بنفس أسلوب route/row/style/document/warp
    // أدناه)، فلا تتعارض مع استخدامها اسماً لحاوية عبر '@make=...' (انظر atBlock()/readTagKeyword())
    // ولا مع استخدامها اسم دالة عادية `make(...)`: الشرط أدناه لا يتحقق إلا حين تُتبَع مباشرة باسم
    // متغيّر (IDENT)، أي بالضبط شكل إعلان متغيّر.
    if (check(TokenType::IDENT) && peek().lexeme == "make" && checkNext(TokenType::IDENT)) {
        advance();
        return letDeclaration();
    }

    // مفاهيم لغة الحاويات/البيانات
    if (match({TokenType::TEXT})) return textDeclaration();
    // KEY_TERMS: declarative vocabulary registry.
    // `.KEY_TERMS = { "when": "if", ... };` registers semantic names without reserving them globally.
    // `.KEY_TERMS == { ... };` validates the current registry against the supplied map.
    // Both forms are parsed into ordinary native calls so execution stays inside the existing runtime.
    if (check(TokenType::DOT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "KEY_TERMS") {
        Token keyTok = advance(); // '.'
        advance();                // KEY_TERMS
        bool validate = false;
        if (match({TokenType::EQUAL_EQUAL})) validate = true;
        else consume(TokenType::EQUAL, "Expected '=' or '==' after '.KEY_TERMS'");
        auto value = expression();
        consume(TokenType::SEMICOLON, "Expected ';' after .KEY_TERMS declaration");
        auto call = std::make_shared<CallExpr>();
        call->callee = validate ? "__key_terms.check" : "__key_terms.set";
        call->args.push_back(value);
        call->line = keyTok.line;
        auto stmt = std::make_shared<ExpressionStmt>();
        stmt->expr = call;
        stmt->line = keyTok.line;
        return stmt;
    }
    if (check(TokenType::DOT) && checkNext(TokenType::IDENT) && current + 2 < tokens.size() && tokens[current + 1].lexeme == "object") return objectFieldStatement();
    // '@start { ... }' / '@end { ... }' — بداية ونهاية الكود (انظر applyStartEnd أعلاه). مستوى الملف الأعلى فقط.
    if (check(TokenType::AT) && current + 2 < tokens.size() && tokens[current + 2].type == TokenType::LBRACE &&
        ((tokens[current + 1].type == TokenType::IDENT &&
          (tokens[current + 1].lexeme == "start" || tokens[current + 1].lexeme == "ok" || tokens[current + 1].lexeme == "fail")) ||
         tokens[current + 1].type == TokenType::END)) {
        Token atT = peek();
        // @start | @end (دائماً) | @ok (عند النجاح فقط) | @fail (عند الفشل فقط) — الثلاث الأخيرة كتل نهاية
        const std::string endKind = tokens[current + 1].type == TokenType::END ? "end" : tokens[current + 1].lexeme;
        bool isStart = endKind == "start";
        const int endMode = endKind == "ok" ? 1 : endKind == "fail" ? 2 : 0;
        if (g_declDepth != 1) {
            throw err(diag::Code::E0011_UnexpectedToken, atT,
                      std::string("`@") + endKind + " { }` must be at the top level of the file");
        }
        advance(); advance(); advance(); // '@' 'start|end' '{'
        StmtPtr blk = block();
        if (auto bs = std::dynamic_pointer_cast<BlockStmt>(blk)) {
            if (isStart) {
                for (auto& st : bs->statements) g_startStmts.push_back(st);
            } else {
                // @end -> دالة __end_N (تقرأ/تكتب متغيرات الملف العلوي عبر الإغلاق) + تسجيلها بـ __atexit؛ ينفّذها المفسّر
                // في آخر run() حتى عند الخطأ، بترتيب عكسي (LIFO). انظر Interpreter::run.
                auto fn = std::make_shared<FunctionStmt>();
                fn->name = "__end_" + std::to_string(++g_endCounter);
                fn->body = bs;
                fn->line = atT.line;
                g_endFns.push_back(fn);
                auto lit = std::make_shared<LiteralExpr>();
                lit->kind = LiteralExpr::Kind::STRING;
                lit->str = fn->name;
                lit->line = atT.line;
                auto call = std::make_shared<CallExpr>();
                call->callee = "__atexit";
                call->args.push_back(lit);
                auto modeLit = std::make_shared<LiteralExpr>();
                modeLit->kind = LiteralExpr::Kind::NUMBER;
                modeLit->number = endMode;
                modeLit->line = atT.line;
                call->args.push_back(modeLit);
                call->line = atT.line;
                auto es = std::make_shared<ExpressionStmt>();
                es->expr = call;
                es->line = atT.line;
                g_endRegs.push_back(es);
            }
        }
        if (check(TokenType::SEMICOLON) && peek().line == previous().line) advance();
        auto empty = std::make_shared<BlockStmt>();
        empty->line = atT.line;
        return empty;
    }
    // '@tx [أسماء حاويات] { ... }' — معاملة موحَّدة تدمج: مستندات docStore + حقول الحاويات المسمّاة + try/finally + `!?`:
    // عند أي خطأ (`!?` أو خطأ تنفيذ) تُستعاد المستندات والحقول معاً ثم يُعاد رمي الخطأ نفسه؛ عند النجاح تُعتمد.
    // تُختزل إلى عقد موجودة (دالات __tx_* + TryCatchStmt بـ finally) فلا مسار تنفيذ جديد. docs/merge_concepts.md
    if (check(TokenType::AT) && current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT &&
        tokens[current + 1].lexeme == "tx" && current + 2 < tokens.size() &&
        (tokens[current + 2].type == TokenType::LBRACE || tokens[current + 2].type == TokenType::STRING ||
         (tokens[current + 2].type == TokenType::IDENT))) {
        Token atT = advance(); // '@'
        advance();             // 'tx'
        auto names = std::make_shared<ArrayExpr>();
        names->line = atT.line;
        while (!check(TokenType::LBRACE) && !isAtEnd()) {
            Token nt = advance();
            if (nt.type != TokenType::IDENT && nt.type != TokenType::STRING)
                throw err(diag::Code::E0011_UnexpectedToken, nt, "`@tx` expects container names (identifiers or strings) before '{'");
            auto lit = std::make_shared<LiteralExpr>();
            lit->kind = LiteralExpr::Kind::STRING;
            lit->str = nt.type == TokenType::STRING ? nt.lexeme : nt.lexeme;
            lit->line = nt.line;
            names->elements.push_back(lit);
            match({TokenType::COMMA});
        }
        consume(TokenType::LBRACE, "Expected '{' after `@tx`");
        auto body = block();
        auto mkCall = [&](const char* fnName, ExprPtr arg) {
            auto call = std::make_shared<CallExpr>();
            call->callee = fnName;
            call->line = atT.line;
            if (arg) call->args.push_back(arg);
            auto es = std::make_shared<ExpressionStmt>();
            es->expr = call; es->line = atT.line;
            return es;
        };
        auto tc = std::make_shared<TryCatchStmt>();
        tc->line = atT.line;
        tc->tryBranch = body;
        tc->catchName = "__tx_err";
        auto cb = std::make_shared<BlockStmt>(); cb->line = atT.line;
        cb->statements.push_back(mkCall("__tx_fail", nullptr));
        auto rt = std::make_shared<ThrowStmt>(); rt->rethrow = true; rt->line = atT.line;
        cb->statements.push_back(rt);
        tc->catchBranch = cb;
        auto fb = std::make_shared<BlockStmt>(); fb->line = atT.line;
        fb->statements.push_back(mkCall("__tx_end", nullptr));
        tc->finallyBranch = fb;
        tc->needsInterp = true;
        auto outer = std::make_shared<BlockStmt>(); outer->line = atT.line;
        outer->statements.push_back(mkCall("__tx_begin", names));
        outer->statements.push_back(tc);
        if (check(TokenType::SEMICOLON) && peek().line == previous().line) advance();
        return outer;
    }
    // '@import "..."' هو عبارة مستقلة وأبسط من كتل '@container...': نتحقق من الشكل قبل تفويض
    // الأمر لـ atBlock() (الذي يتعامل حصراً مع container/Containers.Group/Volume). 'import' هنا
    // كلمة سياقية غير محجوزة (تُقرأ IDENT عادي)، فنميّزها بالنظر خطوتين للأمام: '@' ثم IDENT("import").
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "import") {
        advance(); // '@'
        advance(); // 'import'
        return importStatement();
    }
    // Modules: 'import { a, b, c } from "path";' -- بلا '@' إطلاقاً، صياغة مستقلة تماماً عن
    // '@import' أعلاه (لا تصادم: تلك تبدأ بـ '@'، هذه تبدأ بـ IDENT("import") مباشرة تتبعه '{').
    // 'import' هنا أيضاً كلمة سياقية غير محجوزة كسابقتها بالضبط.
    // import * as ns from "path";  -> مكافئ لـ @import "path" as ns; (نطاق معزول باسم ns، يُصل إليه عبر ns.name)
    if (check(TokenType::IDENT) && peek().lexeme == "import" && checkNext(TokenType::STAR)) {
        Token kw = advance(); // 'import'
        advance();            // '*'
        if (!(check(TokenType::IDENT) && peek().lexeme == "as"))
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'as' after 'import *'",
                          "a namespace import needs a name: `import * as ns from \"path\";`",
                          "write `import * as name from \"path\";`", "'as'");
        advance(); // 'as'
        Token nameTok = consume(TokenType::IDENT, "Expected a namespace name after 'as'");
        if (!(check(TokenType::IDENT) && peek().lexeme == "from"))
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'from' after namespace name",
                          "`import * as ns` must be followed by `from \"path\";`",
                          "add `from \"path\";`", "'from'");
        advance(); // 'from'
        Token pathTok = consumeStaticText("Expected a string path after 'from'");
        consume(TokenType::SEMICOLON, "Expected ';' after import statement");
        auto pathExpr = std::make_shared<LiteralExpr>();
        pathExpr->kind = LiteralExpr::Kind::STRING;
        pathExpr->str = pathTok.lexeme;
        pathExpr->line = pathTok.line;
        auto st = std::make_shared<ImportStmt>();
        st->path = pathExpr; st->alias = nameTok.lexeme; st->line = kw.line;
        return st;
    }
    if (check(TokenType::IDENT) && peek().lexeme == "import" && checkNext(TokenType::LBRACE)) {
        advance(); // 'import'
        return importSelectedStatement();
    }
    // '@view.<Kind>=name ... .end/view' -> Indsintime rendering engine (امتداد إضافي، نفس أسلوب
    // '@import' أعلاه بالضبط: نتحقق من الشكل قبل تفويض الأمر لـ atBlock() العام).
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "view") {
        advance(); // '@'
        advance(); // 'view'
        return viewDeclaration();
    }
    // @element.<Kind>=name ... .end/element -> جاهز وظيفي بلا Style.
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "element") {
        advance(); advance();
        return elementDeclaration();
    }
    // @loop.<Kind>=name ... .end/loop / @loop=name ... -> قماش المظهر والتخطيط.
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "loop") {
        advance(); advance();
        return loopCanvasDeclaration();
    }
    // RCS-1.0 §3.6 Events (Phase 2): 'on.event' STRING '(' params ')' '{' body '}' -- يُميَّز عن
    // on.<element>.<event> أدناه بالنظر ثلاث خطوات للأمام: هنا IDENT("event") ثم STRING مباشرة،
    // بينما on.<element>.<event> يكون IDENT(اسم العنصر) ثم DOT ثم IDENT(اسم الحدث). يجب فحص هذا
    // *قبل* on.<element>.<event> أدناه (كلاهما يبدأ بـ on '.') حتى لا يُبتلَع خطأً كربط عنصر عادي.
    if (check(TokenType::IDENT) && peek().lexeme == "on" && checkNext(TokenType::DOT) &&
        current + 2 < tokens.size() && tokens[current + 2].type == TokenType::IDENT &&
        tokens[current + 2].lexeme == "event" &&
        current + 3 < tokens.size() && (tokens[current + 3].type == TokenType::STRING || atTemplate(3))) {
        advance(); // 'on'
        advance(); // '.'
        advance(); // 'event'
        return eventHandlerDeclaration();
    }
    // on.<element>.<event>=handler(...); is behavior owned by the surrounding container.
    if (check(TokenType::IDENT) && peek().lexeme == "on" && checkNext(TokenType::DOT)) {
        return uiBindingStatement();
    }
    // RCS-1.0 §3.2 Lifecycle: 'on' IDENT('init'/'mount'/'update'/'destroy'/'error') '(' ... — يُميَّز
    // عن on.<element>.<event> أعلاه بالنظر التالي مباشرة: هنا التالي IDENT (اسم الخُطّاف) لا DOT.
    // 'on' كلمة سياقية غير محجوزة (بنفس أسلوب route/row/document/warp)، فلا تتعارض مع استخدامها
    // اسم متغيّر عادي في أي سياق آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "on" && checkNext(TokenType::IDENT)) {
        advance(); // 'on'
        return lifecycleHookDeclaration();
    }
    // قناع: mask = expr; داخل الحاويات/المجموعات/Volume. داخل @view/@element/@loop
    // يبقى Attribute عادياً ويُلتقط هناك، لذلك لا يوجد تعارض بين الشكلين.
    if (check(TokenType::IDENT) && peek().lexeme == "easy_key" && checkNext(TokenType::EQUAL)) {
        advance();
        return easyKeyDeclaration();
    }
    if (check(TokenType::IDENT) && peek().lexeme == "mask" && checkNext(TokenType::EQUAL)) {
        advance();
        return maskDeclaration();
    }
    // RCS-1.0 §3.3 State: 'state' IDENT '=' expr ';' -- كلمة سياقية غير محجوزة أيضاً (بنفس أسلوب
    // 'route'/'row'/'document'/'warp' أعلاه)، مُميَّزة بالنظر خطوة إضافية للأمام (IDENT مباشرة
    // بعدها) حتى لا تصطدم باستخدام "state" اسم متغيّر عادي في أي سياق آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "state" && checkNext(TokenType::IDENT)) {
        advance(); // 'state'
        return stateDeclaration();
    }
    // RCS-1.0 §3.5 Tree (Phase 2): 'slot' IDENT ';' -- كلمة سياقية غير محجوزة أيضاً (بنفس أسلوب
    // 'state' أعلاه)، مُميَّزة بالنظر خطوة إضافية للأمام حتى لا تصطدم باستخدام "slot" اسم متغيّر
    // عادي في أي سياق آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "slot" && checkNext(TokenType::IDENT)) {
        advance(); // 'slot'
        return slotDeclaration();
    }
    // RCS-1.0 §3.6 Events (Phase 2): 'emit' STRING (',' expr)? ('bubbles')? ';' -- كلمة سياقية
    // غير محجوزة أيضاً، مُميَّزة بالنظر خطوة إضافية للأمام (STRING مباشرة بعدها، لا أي شيء آخر)
    // حتى لا تصطدم باستخدام "emit" اسم متغيّر/دالة عادية في أي سياق آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "emit" && (checkNext(TokenType::STRING) || atTemplate(1))) {
        advance(); // 'emit'
        return emitStatement();
    }
    // RCS-1.0 §3.14 Dependency (Phase 3): 'requires' IDENT (',' IDENT)* ';' -- كلمة سياقية غير
    // محجوزة أيضاً (بنفس أسلوب 'state'/'slot' أعلاه بالضبط)، مُميَّزة بالنظر خطوة إضافية للأمام
    // (IDENT مباشرة بعدها) حتى لا تصطدم باستخدام "requires" اسم متغيّر/دالة عادية في أي سياق آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "requires" && checkNext(TokenType::IDENT)) {
        advance(); // 'requires'
        return dependencyDeclaration();
    }
    // '@theme=Name key=expr; ... .end/theme' -> Rin Indsin Theme (Pattern Book) declaration, نفس
    // أسلوب فحص '@import'/'@view' أعلاه بالضبط.
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "theme") {
        advance(); // '@'
        advance(); // 'theme'
        return themeDeclaration();
    }
    // '@effect=Name key=expr; ... .end/effect' -> تعريف تأثير حركي (Effects Studio) بنفس بنية @theme.
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "effect") {
        advance(); // '@'
        advance(); // 'effect'
        return themeDeclaration(1);
    }
    // '@font=Family src=...; .end/font' -> تعريف خط مخصّص (CustomFont/FontLoad) بنفس بنية @theme.
    if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
        current + 1 < tokens.size() && tokens[current + 1].lexeme == "font") {
        advance(); // '@'
        advance(); // 'font'
        return themeDeclaration(2);
    }
    // 'view.print/object(expr);' -> معاينة حيّة لكائن في الكونسول (امتداد إضافي، لا علاقة بـ
    // '@view.<Kind>' أعلاه رغم تشابه الاسم). كلمة سياقية غير محجوزة: 'view' تُقرأ IDENT عادي، فلا
    // تتحوّل لعبارة خاصة إلا عند ظهورها بالضبط بصيغة 'view' '.' 'print' في بداية عبارة (نفس أسلوب
    // فحص route/row/style/document/warp أعلاه) — 'print' نفسها كلمة محجوزة (TokenType::PRINT).
    if (check(TokenType::IDENT) && peek().lexeme == "view" &&
        checkNext(TokenType::DOT) &&
        current + 2 < tokens.size() && tokens[current + 2].type == TokenType::PRINT) {
        advance(); // 'view'
        advance(); // '.'
        advance(); // 'print'
        return viewPrintObjectStatement();
    }
    // @Container.TB( ... ) — منشئ الأدوات والقوالب الكاملة (docs/CONTAINER_TB.md). يجب أن يكون أول عبارة في الملف.
    if (check(TokenType::AT) && current + 4 < tokens.size() &&
        (tokens[current + 1].type == TokenType::IDENT || tokens[current + 1].type == TokenType::CONTAINER) &&
        tbIeq(tokens[current + 1].lexeme, "container") &&
        tokens[current + 2].type == TokenType::DOT && tokens[current + 3].type == TokenType::IDENT &&
        tbIeq(tokens[current + 3].lexeme, "tb") &&
        tokens[current + 4].type == TokenType::LPAREN) {
        return containerTBBlock();
    }
    // Make Unit الحقيقي: @make.(name) ... .end/make[=name]
    // نميّزه قبل atBlock() لأن @make القديمة (بدون .(...)) تبقى ContainerKind::EVERYTHING للتوافق.
    if (check(TokenType::AT) && current + 5 < tokens.size() &&
        tokens[current + 1].type == TokenType::IDENT && tokens[current + 1].lexeme == "make" &&
        tokens[current + 2].type == TokenType::DOT &&
        tokens[current + 3].type == TokenType::LPAREN) {
        return makeUnitBlock();
    }
    if (match({TokenType::AT})) return atBlock();
    if (match({TokenType::SECTION})) return sectionBlock();
    if (match({TokenType::TRANSLATIONS})) return translationsBlock();
    if (match({TokenType::TRANSLATION})) return translationStatement();
    if (match({TokenType::LINK})) return linkStatement();
    if (check(TokenType::IDENT) && peek().lexeme == "unlink" && checkNext(TokenType::IDENT)) { advance(); return unlinkStatement(); }
    if (match({TokenType::TYING})) return tyingStatement();
    if (match({TokenType::MERGE})) return mergeStatement();
    if (match({TokenType::SIMPLIFIED})) return simplifiedStatement();
    if (match({TokenType::INSTALLATION})) return installationStatement(false);
    if (match({TokenType::SAVE})) return saveStatement(false);
    if (match({TokenType::FILE_KW})) return fileStatement();
    // 'route' كلمة سياقية غير محجوزة عالمياً: تُعامَل كعبارة route فقط عند ظهورها أول عبارة،
    // وإلا فهي مجرّد معرّف (IDENT) عادي كأي اسم متغير آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "route") { advance(); return routeStatement(); }
    // 'row' / 'style' كلمتان سياقيتان غير محجوزتان أيضاً (مفهوم الجدول: container.table / table)،
    // بنفس أسلوب 'route' أعلاه: لا تتحوّلان إلى عبارة خاصة إلا عند ظهورهما أول عبارة.
    if (check(TokenType::IDENT) && peek().lexeme == "row") { advance(); return rowStatement(); }
    if (check(TokenType::IDENT) && peek().lexeme == "style") { advance(); return styleStatement(); }
    // 'document' كلمة سياقية غير محجوزة أيضاً (مفهوم قاعدة البيانات اللاعلاقية: container.doc / doc)
    // `document.byId(...)` (DOM لـ Rin) ليس بيان `document id=...`: النقطة بعد الكلمة تعني استدعاء عادياً
    if (check(TokenType::IDENT) && peek().lexeme == "document" && !(current + 1 < tokens.size() && tokens[current + 1].type == TokenType::DOT)) { advance(); return documentStatement(); }
    // 'warp' كلمة سياقية غير محجوزة أيضاً (Indsintime: خلية حالة تفاعلية يستخدمها محرّك العرض)
    // `warp.set("n", 1)` (جسر Rin ⇄ warp) استدعاء عادي، لا إعلان `warp n = …`
    if (check(TokenType::IDENT) && peek().lexeme == "warp" && !(current + 1 < tokens.size() && tokens[current + 1].type == TokenType::DOT)) { advance(); return warpDeclaration(); }
    // 'reckon name(collection) [where cond] |> fn() ...;' -> انظر docs/RECKON.md و ReckonStmt في
    // rin_ast.h. كلمة سياقية غير محجوزة (بنفس أسلوب route/row/document/warp أعلاه بالضبط)، مُميَّزة
    // هنا بالنظر خطوة إضافية للأمام (IDENT مباشرة بعدها) حتى لا تصطدم باستخدام "reckon" اسم متغيّر
    // عادي في أي سياق آخر.
    if (check(TokenType::IDENT) && peek().lexeme == "reckon" && checkNext(TokenType::IDENT)) {
        advance(); // 'reckon'
        return reckonDeclaration();
    }
    // 'plus.condition' كلمة مفتاحية مركّبة سياقية (شرط ثلاثي عام: plus.condition(cond) {..} / {..}).
    // تُفحَص هنا (declaration()) وليس في statement() حتى تعمل بنفس المستوى فوق أي إعلان حاوية
    // (@container...) بداخل كتلتيها، تماماً كأسلوب فحص '@import'/'@view' أعلاه: ننظر 3 خطوات
    // للأمام (IDENT("plus") ثم DOT ثم IDENT("condition")) قبل الاستهلاك.
    if (check(TokenType::IDENT) && peek().lexeme == "plus" &&
        checkNext(TokenType::DOT) &&
        current + 2 < tokens.size() && tokens[current + 2].type == TokenType::IDENT &&
        tokens[current + 2].lexeme == "condition") {
        advance(); // 'plus'
        advance(); // '.'
        advance(); // 'condition'
        return plusConditionStatement();
    }
    // 'when' (condition) thenBranch ['otherwise' elseBranch] -> صياغة إنجليزية مبسّطة (sugar) لِـ
    // if/else، مطابقة تماماً من ناحية الدلالة (تُبنى داخلياً كـ IfStmt نفسها تماماً، انظر
    // whenStatement() أدناه) — راجع docs/control-flow.md §1.1. 'when' كلمة سياقية غير محجوزة،
    // مُميَّزة فقط عند ظهورها IDENT("when") متبوعة مباشرة بـ '(' في بداية عبارة (تماماً كأسلوب
    // فحص plus.condition أعلاه)، فلا تتعارض مع استخدامها اسم متغيّر/دالة عادية (when(x) نداء دالة
    // عادي لأنه لا يظهر في بداية عبارة بهذا الفحص إطلاقاً... في الواقع الفحص هنا لا يميّز موضع بداية
    // العبارة من موضع آخر، لكنه يطابق تماماً أسلوب فحص match/route/document الأخرى في هذا الملف).
    if (check(TokenType::IDENT) && peek().lexeme == "when" && checkNext(TokenType::LPAREN)) {
        advance(); // 'when'
        return whenStatement();
    }
    // unless (c) { ... } [else ...] — عكس when/if؛ تُميَّز عن نداء دالة اسمها unless بأن يلي القوسَ المطابق '{'
    if (check(TokenType::IDENT) && peek().lexeme == "unless" && checkNext(TokenType::LPAREN)) {
        size_t rp = current + 1; int dp = 0;
        for (; rp < tokens.size(); ++rp) {
            if (tokens[rp].type == TokenType::LPAREN) dp++;
            else if (tokens[rp].type == TokenType::RPAREN && --dp == 0) break;
            else if (tokens[rp].type == TokenType::END_OF_FILE) break;
        }
        bool startsStmt = false;
        if (rp + 1 < tokens.size() && tokens[rp].type == TokenType::RPAREN) {
            const TokenType nt = tokens[rp + 1].type;
            startsStmt = nt == TokenType::LBRACE || nt == TokenType::PRINT || nt == TokenType::RETURN || nt == TokenType::BREAK ||
                         nt == TokenType::CONTINUE || nt == TokenType::LET || nt == TokenType::IF || nt == TokenType::FOR || nt == TokenType::WHILE ||
                         (nt == TokenType::IDENT && tokens[rp + 1].line == tokens[rp].line);
        }
        if (startsStmt) {
            Token kw = advance(); // 'unless'
            advance();            // '('
            auto cond = expression();
            consume(TokenType::RPAREN, "Expected ')' after 'unless' condition");
            auto neg = std::make_shared<UnaryExpr>();
            neg->op = TokenType::BANG; neg->right = cond; neg->line = cond->line;
            auto st = std::make_shared<IfStmt>();
            st->condition = neg; st->thenBranch = thenStatement(); st->line = kw.line;
            if (match({TokenType::ELSE})) st->elseBranch = elseBranchStatement();
            else if (check(TokenType::IDENT) && peek().lexeme == "otherwise") { advance(); st->elseBranch = elseBranchStatement(); }
            return st;
        }
    }
    // 'match' (subject) { case v1, v2 { .. } ... [else { .. }] } -> مطابقة أنماط (pattern
    // matching)، امتداد إضافي فوق if/else (انظر MatchStmt في rin_ast.h للشرح الكامل). 'match'
    // كلمة سياقية غير محجوزة، مُميَّزة عند ظهورها IDENT("match") متبوعة مباشرة بـ '('.
    if (check(TokenType::IDENT) && peek().lexeme == "match" && (checkNext(TokenType::LPAREN) || checkNext(TokenType::LBRACE))) {
        advance(); // 'match'
        return matchStatement();
    }
    // 'achieve' expr; / 'achieve';  -> ينهي أقرب كتلة goal {..} محيطة (انظر GoalExpr/AchieveStmt
    // في rin_ast.h). 'achieve' كلمة سياقية غير محجوزة؛ الشرط الوحيد لتمييزها عن استخدام "achieve"
    // اسم متغيّر عادي هو ألا يتبعها مباشرة '=' (حتى لا نصطدم بإسناد 'achieve = 5;' لمتغيّر بهذا
    // الاسم) -- بنفس روح فحص 'mask'/'state' أعلاه لكن بالعكس (هناك EQUAL شرط الدخول، هنا شرط الاستبعاد).
    if (check(TokenType::IDENT) && peek().lexeme == "achieve" && !checkNext(TokenType::EQUAL)) {
        advance(); // 'achieve'
        return achieveStatement();
    }

    return statement();
}

// match (subject) { case v1, v2 { .. } case v3 { .. } [else { .. }] }
StmtPtr Parser::matchStatement() {
    // match { case (c1) { ... } case (c2) { ... } else { ... } }
    // Subject-less form: the first case whose condition is truthy runs (desugars to an if / else-if chain).
    if (check(TokenType::LBRACE)) return conditionMatchStatement();
    consume(TokenType::LPAREN, "Expected '(' after 'match'");
    auto subject = expression();
    consume(TokenType::RPAREN, "Expected ')' after 'match' subject");
    consume(TokenType::LBRACE, "Expected '{' before 'match' body");

    auto stmt = std::make_shared<MatchStmt>();
    stmt->subject = subject;
    bool sawElse = false;
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        if (sawElse) {
            throw err(diag::Code::E0013_InvalidExpression, peek(),
                      "'else' must be the last branch inside a 'match' block");
        }
        if (check(TokenType::IDENT) && peek().lexeme == "case") {
            Token caseTok = advance(); // 'case'
            MatchCase mc;
            mc.line = caseTok.line;
            do { mc.values.push_back(expression()); } while (match({TokenType::COMMA}));
            mc.guard = trailingGuard(); // case A, B when (cond) { ... } : also needs cond to be truthy
            consume(TokenType::LBRACE, "Expected '{' to start 'case' body");
            mc.body = block(); // يستهلك '}' المطابقة بنفسه
            stmt->cases.push_back(std::move(mc));
            continue;
        }
        if (check(TokenType::ELSE)) {
            advance(); // 'else'
            consume(TokenType::LBRACE, "Expected '{' to start 'match' else body");
            stmt->elseBranch = block();
            sawElse = true;
            continue;
        }
        throw err(diag::Code::E0013_InvalidExpression, peek(),
                  "expected 'case' or 'else' inside a 'match' block");
    }
    consume(TokenType::RBRACE, "Expected '}' after 'match' body");
    if (stmt->cases.empty()) {
        throw err(diag::Code::E0013_InvalidExpression, previous(),
                  "'match' must have at least one 'case'");
    }
    return stmt;
}


StmtPtr Parser::conditionMatchStatement() {
    Token open = advance(); // '{'
    struct Arm { ExprPtr cond; std::shared_ptr<BlockStmt> body; };
    std::vector<Arm> arms;
    std::shared_ptr<BlockStmt> elseBody;
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        if (elseBody) {
            throw err(diag::Code::E0013_InvalidExpression, peek(),
                      "'else' must be the last branch inside a 'match' block");
        }
        if (check(TokenType::IDENT) && peek().lexeme == "case") {
            advance();
            consume(TokenType::LPAREN, "Expected '(' after 'case' in a subject-less 'match'");
            auto cond = expression();
            consume(TokenType::RPAREN, "Expected ')' after 'case' condition");
            consume(TokenType::LBRACE, "Expected '{' to start 'case' body");
            arms.push_back({cond, block()});
            continue;
        }
        if (check(TokenType::ELSE)) {
            advance();
            consume(TokenType::LBRACE, "Expected '{' to start 'match' else body");
            elseBody = block();
            continue;
        }
        throw err(diag::Code::E0013_InvalidExpression, peek(), "expected 'case' or 'else' inside a 'match' block");
    }
    consume(TokenType::RBRACE, "Expected '}' after 'match' body");
    if (arms.empty()) {
        throw err(diag::Code::E0013_InvalidExpression, previous(), "'match' must have at least one 'case'");
    }
    StmtPtr tail = elseBody;
    for (size_t i = arms.size(); i-- > 0;) {
        auto st = std::make_shared<IfStmt>();
        st->condition = arms[i].cond;
        st->thenBranch = arms[i].body;
        st->elseBranch = tail;
        st->line = arms[i].body->line ? arms[i].body->line : open.line;
        tail = st;
    }
    return tail;
}

// achieve expr; / achieve;
// achieve expr; / achieve;  -> يجب أن تظهر فقط داخل جسم 'goal { ... }' (مباشرة أو متداخلة عبر
// if/match/block)؛ وإلا فهي خطأ وقت التحليل (نفس قيد break/continue خارج حلقة تماماً).
StmtPtr Parser::achieveStatement() {
    Token tok = previous(); // 'achieve'
    if (goalDepth == 0)
        throw errRich(diag::Code::E0011_UnexpectedToken, tok, "'achieve' used outside of a 'goal' block",
                       "`achieve` ends the innermost enclosing `goal { ... }` block and becomes its "
                       "value, so the parser only allows it while it is currently inside a `goal` "
                       "block body; this `achieve` appears at a point where no `goal` block is open",
                       "move this `achieve` inside a `goal { ... }` block, or use `return` instead if "
                       "you meant to exit the enclosing function");
    auto stmt = std::make_shared<AchieveStmt>();
    stmt->line = tok.line;
    if (!check(TokenType::SEMICOLON) && !check(TokenType::IF)) stmt->value = expression();
    ExprPtr guard = trailingGuard(); // achieve x when (c);
    consume(TokenType::SEMICOLON, "Expected ';' after 'achieve'");
    return guarded(stmt, guard);
}

// ============================================================================
// `from` مع `let` (docs/from.md) — مصدر واحد، وأسماء تُسحب منه:
//   let a, b as c from "p";            ملف: يتحوّل إلى ImportSelectedStmt   (كما كان)
//   let * from "p";  let * as ns from "p";   ملف: ImportStmt                  (كما كان)
//   let name, age from user;           قيمة (قاموس/كائن): LetPatternStmt بنمط Map
//   let name as n, age = 0, ...rest from user else { return; };
//   let [x, y = 0, ...r] from pair;    قيمة (مصفوفة): LetPatternStmt بنمط Array
// كلها تُحوَّل لعقد موجودة (Import/ImportSelected/LetPattern) فلا تغيير في المُفسِّر أو VM أو rinc.
// 'from' كلمة سياقية: تُعدّ مفهوماً فقط إن جاءت على المستوى الأعلى بعد نهاية عنصر (اسم/رقم/نص/قوس مغلق/*)
// وقبل أول ';'، فـ `let from = 5;` و`let x = from;` و`let x = f(from);` تبقى كما هي.
// ============================================================================
static bool atEllipsis(const std::vector<Token>& t, size_t i);
bool Parser::atLetFrom() const {
    int depth = 0;
    for (size_t k = current; k < tokens.size() && k < current + 600; ++k) {
        const Token& t = tokens[k];
        switch (t.type) {
            case TokenType::LBRACE: case TokenType::LBRACKET: case TokenType::LPAREN: ++depth; continue;
            case TokenType::RBRACE: case TokenType::RBRACKET: case TokenType::RPAREN: --depth; if (depth < 0) return false; continue;
            case TokenType::SEMICOLON: if (depth == 0) return false; continue;
            case TokenType::END_OF_FILE: return false;
            default: break;
        }
        if (depth == 0 && t.type == TokenType::IDENT && t.lexeme == "from" && k > current) {
            const TokenType pt = tokens[k - 1].type;
            if (pt == TokenType::IDENT || pt == TokenType::NUMBER || pt == TokenType::STRING || pt == TokenType::STAR ||
                pt == TokenType::RBRACE || pt == TokenType::RBRACKET || pt == TokenType::RPAREN ||
                pt == TokenType::TRUE || pt == TokenType::FALSE || pt == TokenType::NIL)
                return true;
        }
    }
    return false;
}

StmtPtr Parser::letFromStatement() {
    const int line = peek().line;
    struct Item { std::string key, local; bool strKey = false; bool hasSub = false; LetPattern sub; ExprPtr def; int line = 0; };
    std::vector<Item> items;
    bool star = false, hasRest = false; std::string restName, nsAlias;
    LetPattern arrayPattern; bool arrayMode = false;
    Token startTok = peek();
    auto isFromKw = [&]() { return check(TokenType::IDENT) && peek().lexeme == "from"; };

    if (match({TokenType::STAR})) {                                   // let * [as ns] from "p";
        star = true;
        if (check(TokenType::IDENT) && peek().lexeme == "as") { advance(); nsAlias = consume(TokenType::IDENT, "Expected a namespace name after 'as'").lexeme; }
    } else if (check(TokenType::LBRACKET)) {                          // let [a, b = 0, ...r] from arr;
        arrayMode = true;
        arrayPattern = letPattern();
    } else {
        const bool braced = match({TokenType::LBRACE});               // الأقواس اختيارية: let { a, b } from x;  =  let a, b from x;
        while (true) {
            if (braced ? check(TokenType::RBRACE) : isFromKw()) break; // فاصلة أخيرة مسموحة
            if (atEllipsis(tokens, current)) {
                advance(); advance(); advance();
                hasRest = true;
                restName = consume(TokenType::IDENT, "Expected a name after '...'").lexeme;
                if (restName == "_") restName.clear();
                if (!(braced ? check(TokenType::RBRACE) : isFromKw()))
                    throw errRich(diag::Code::E0013_InvalidExpression, peek(), "'...rest' must be the last item before `from`",
                                  "the rest collects every remaining key, so nothing can come after it",
                                  "move the `...name` item to the end of the list", "`from`");
                break;
            }
            Item it; Token k = peek();
            if (k.type != TokenType::IDENT && k.type != TokenType::STRING)
                throw errRich(diag::Code::E0013_InvalidExpression, k, "expected a name to take `from` the source",
                              "`let a, b from source;` lists the names (keys) to pull out",
                              "write a name, e.g. `let name, age from user;`", "a name");
            advance();
            it.key = k.lexeme; it.strKey = (k.type == TokenType::STRING); it.line = k.line;
            if (check(TokenType::IDENT) && peek().lexeme == "as") {      // key as local
                advance();
                it.local = consume(TokenType::IDENT, "Expected a local name after 'as'").lexeme;
            } else if (match({TokenType::COLON})) {                       // key: {nested} | key: local
                it.sub = letPatternPrimary(); it.hasSub = true;
            } else if (it.strKey) {
                throw errRich(diag::Code::E0013_InvalidExpression, k, "a quoted key needs a name to bind to",
                              "`\"my key\"` has no variable name", "write `\"my key\" as name`", "`as`");
            } else it.local = it.key;
            if (match({TokenType::EQUAL})) it.def = expression();       // key = default
            items.push_back(std::move(it));
            if (!match({TokenType::COMMA})) break;
        }
        if (braced) consume(TokenType::RBRACE, "Expected '}' to close the list before `from`");
    }
    if (!isFromKw()) {
        throw errRich(diag::Code::E0012_MissingToken, peek(), "expected `from` after the list of names",
                      "`let a, b from source;` needs `from` between the names and where they come from",
                      "add `from <path or value>` before the `;`", "`from`");
    }
    advance(); // 'from'

    // مصدر ملف: (1) نص حرفي ثم ';' أو 'else' => استيراد وحدة بمسار ثابت، (2) `file(<تعبير>)` => مسار يُحسب وقت التشغيل
    // (ImportSelected/Import يقيّمان path كتعبير أصلاً)، (3) أي تعبير آخر => قيمة تُفكَّك.
    const bool litPath = check(TokenType::STRING) && current + 1 < tokens.size() &&
        (tokens[current + 1].type == TokenType::SEMICOLON || tokens[current + 1].type == TokenType::ELSE);
    const bool dynPath = check(TokenType::FILE_KW) && current + 1 < tokens.size() &&   // 'file' كلمة محجوزة: لا تعارض مع دوال المستخدم
        tokens[current + 1].type == TokenType::LPAREN;
    const bool pathSource = litPath || dynPath;
    if (pathSource) {
        ExprPtr pathExpr;
        if (litPath) {
            Token pathTok = consumeStaticText("Expected a string path after 'from'");
            auto lit = std::make_shared<LiteralExpr>();
            lit->kind = LiteralExpr::Kind::STRING; lit->str = pathTok.lexeme; lit->line = pathTok.line;
            pathExpr = lit;
        } else {
            advance(); advance();                                       // 'file' '('
            pathExpr = expression();
            consume(TokenType::RPAREN, "Expected ')' after the path inside file(...)");
        }
        ExprPtr fallbackExpr;
        if (check(TokenType::ELSE)) {                                   // else <قيم بديلة> (قاموس) إن غابت الوحدة
            Token e = advance();
            if (star)
                throw errRich(diag::Code::E0013_InvalidExpression, e, "`else` needs a name list, not `*`",
                              "the fallback is a map that supplies a value for each listed name",
                              "list the names: `let a, b from \"p\" else {\"a\": 1, \"b\": 2};`", "a name list");
            ++noElseExpr;
            fallbackExpr = expression();
            --noElseExpr;
        }
        consume(TokenType::SEMICOLON, "Expected ';' after let ... from statement");
        auto bad = [&](const char* what) {
            throw errRich(diag::Code::E0013_InvalidExpression, startTok, std::string(what) + " is not available when importing from a file path",
                          "a module import only picks exported names (`let a, b as c from \"p\";`); defaults, `...rest` and nested patterns work on values",
                          "remove it, or take the names from a value instead of a path", "a plain name list");
        };
        if (arrayMode) bad("an array pattern");
        if (hasRest) bad("`...rest`");
        if (star) {
            auto st = std::make_shared<ImportStmt>();
            st->path = pathExpr; st->alias = nsAlias; st->line = line;
            return st;
        }
        auto st = std::make_shared<ImportSelectedStmt>();
        for (auto& it : items) {
            if (it.def || it.hasSub) bad(it.def ? "a default value" : "a nested pattern");
            st->names.push_back(it.key);
            st->aliases.push_back(it.local == it.key ? std::string() : it.local);
        }
        if (st->names.empty())
            throw errRich(diag::Code::E0012_MissingToken, startTok, "expected at least one name before `from`",
                          "`let ... from \"p\";` needs a name, `*`, or `* as ns`", "write `let a, b from \"p\";`", "a name");
        st->path = pathExpr; st->fallback = fallbackExpr; st->line = line;
        return st;
    }
    if (star)
        throw errRich(diag::Code::E0013_InvalidExpression, startTok, "`let * from` needs a file path",
                      "`*` imports everything a module exports, so the source must be a string path like \"./util.rin\"",
                      "write `let * from \"./file.rin\";` or list the names to take from a value", "a string path");

    auto st = std::make_shared<LetPatternStmt>();
    st->line = line;
    if (arrayMode) st->pattern = std::move(arrayPattern);
    else {
        LetPattern p; p.kind = LetPattern::Kind::Map; p.line = line;
        for (auto& it : items) {
            LetPattern sub;
            if (it.hasSub) sub = std::move(it.sub);
            else { sub.kind = (it.local == "_") ? LetPattern::Kind::Skip : LetPattern::Kind::Name; sub.name = it.local; }
            sub.line = it.line; sub.key = it.key; sub.defaultValue = it.def;
            p.items.push_back(std::move(sub));
        }
        p.hasRest = hasRest; p.restName = restName;
        if (p.items.empty() && !hasRest)
            throw errRich(diag::Code::E0012_MissingToken, startTok, "expected at least one name before `from`",
                          "`let ... from value;` needs the names to pull out", "write `let name, age from user;`", "a name");
        st->pattern = std::move(p);
    }
    checkPatternDuplicates(st->pattern, startTok);
    ++noElseExpr;
    st->initializer = expression();
    --noElseExpr;
    while (check(TokenType::ELSE)) {                                  // else { حارس } أو else <قيمة بديلة>
        Token e = advance();
        if (match({TokenType::LBRACE})) { st->elseBlock = block(); break; }
        ++noElseExpr;
        auto fb = pipeline();
        --noElseExpr;
        st->initializer = makeElseExpr(st->initializer, fb, e.line);
    }
    consume(TokenType::SEMICOLON, "Expected ';' after let ... from statement");
    return st;
}

StmtPtr Parser::letDeclaration() {
    if (atLetFrom()) return letFromStatement();   // let ... from <مصدر>;  (docs/from.md)
    // let+ (docs/let-plus.md): عنصر واحد أو أكثر مفصولة بفاصلة؛ كل عنصر اسم بسيط أو نمط تفكيك.
    // الشكل القديم `let x = 5;` يمرّ هنا بنفس رسائل الخطأ السابقة حرفيًا ويُرجع LetStmt كما كان.
    int firstLine = peek().line;
    std::vector<StmtPtr> items;
    items.push_back(letDeclarator());
    while (match({TokenType::COMMA})) items.push_back(letDeclarator());
    consume(TokenType::SEMICOLON, "Expected ';' after variable declaration");
    if (items.size() == 1) return items[0];
    auto group = std::make_shared<LetGroupStmt>();
    group->items = std::move(items);
    group->line = firstLine;
    return group;
}

StmtPtr Parser::letDeclarator() {
    if (atLockRef()) {   // let <<main.lock["NAME"]>> = value;   |   let <<main.lock[]>>;  (تقرير)
        bool hasName = false, eq = false; int ln = 0;
        ExprPtr nm = lockRefName(hasName, eq, ln);
        auto es = std::make_shared<ExpressionStmt>(); es->line = ln;
        auto c = std::make_shared<CallExpr>(); c->line = ln;
        if (!hasName) {
            if (eq || check(TokenType::EQUAL)) throw errRich(diag::Code::E0013_InvalidExpression, peek(), "`<<main.lock[]>>` has no name to seal into",
                                                             "put the secret name inside the brackets", "write `let <<main.lock[\"API_KEY\"]>> = \"…\";`", "a secret name");
            c->callee = "main.lock.report";
        } else {
            if (!eq) consume(TokenType::EQUAL, "Expected '=' after `<<main.lock[\"NAME\"]>>` (to read a secret write `let v = <<main.lock[\"NAME\"]>>;`)");
            ++noElseExpr;
            ExprPtr val = expression();
            --noElseExpr;
            c->callee = "main.lock.set"; c->args = {nm, val};
        }
        es->expr = c;
        return es;
    }
    if (check(TokenType::LBRACKET) || check(TokenType::LBRACE)) {
        Token startTok = peek();
        auto st = std::make_shared<LetPatternStmt>();
        st->line = startTok.line;
        st->pattern = letPattern();
        checkPatternDuplicates(st->pattern, startTok);
        consume(TokenType::EQUAL, "Expected '=' after a destructuring pattern (a pattern needs a value to take apart)");
        ++noElseExpr;
        st->initializer = expression();
        --noElseExpr;
        while (check(TokenType::ELSE)) {
            Token e = advance();
            if (match({TokenType::LBRACE})) { st->elseBlock = block(); break; }
            ++noElseExpr;
            auto fb = pipeline();
            --noElseExpr;
            st->initializer = makeElseExpr(st->initializer, fb, e.line);
        }
        return st;
    }
    auto name = consume(TokenType::IDENT, "Expected variable name after 'let'");
    // Type System: 'let name: Type = expr;' — ':' اختيارية بالكامل (additive صرف؛ أي برنامج Rin
    // صالح سابقاً لا يحتوي ':' هنا أصلاً فيبقى يعمل حرفياً بلا أي تغيير). التحقق الفعلي وقت التشغيل
    // فقط (انظر Interpreter::checkDeclaredType) -- لا تحليل ساكن، لا استدلال، هذا كل ما في الأمر.
    std::string typeName;
    if (match({TokenType::COLON})) {
        typeName = typeExpr();
    }
    ExprPtr initializer = nullptr;
    std::shared_ptr<BlockStmt> elseBlock;
    ExprPtr ttlExpr;
    if (match({TokenType::EQUAL})) {
        ++noElseExpr;                                    // else بعد قيمة let: كتلة حارس (`else { }`) أو قيمة بديلة (`else 5`) — تُحسم أدناه
        initializer = expression();
        --noElseExpr;
        // timer ✕ let: `ttl` كلمة سياقية (IDENT) بعد القيمة؛ تُقرأ المدّة بـ durationExpr (30s · 1h30m · متغيّر)
        if (check(TokenType::IDENT) && peek().lexeme == "ttl") { advance(); ttlExpr = durationExpr(); }
        while (check(TokenType::ELSE)) {
            Token e = advance();
            if (match({TokenType::LBRACE})) { elseBlock = block(); break; }   // let v = x else { ... }  (حارس، كما كان)
            ++noElseExpr;
            auto fb = pipeline();                                              // let v = x else 5;  (قيمة بديلة)
            --noElseExpr;
            initializer = makeElseExpr(initializer, fb, e.line);
        }
    }
    auto stmt = std::make_shared<LetStmt>();
    stmt->name = name.lexeme;
    stmt->initializer = initializer;
    stmt->typeName = typeName;
    stmt->elseBlock = elseBlock;
    stmt->ttl = ttlExpr;
    stmt->line = name.line;
    return stmt;
}

// ---- let+ patterns ----
static bool atEllipsis(const std::vector<Token>& t, size_t i) {
    return i + 2 < t.size() && t[i].type == TokenType::DOT && t[i + 1].type == TokenType::DOT && t[i + 2].type == TokenType::DOT;
}

LetPattern Parser::letPatternPrimary() {
    LetPattern p;
    p.line = peek().line;
    if (check(TokenType::IDENT)) {
        Token n = advance();
        p.kind = (n.lexeme == "_") ? LetPattern::Kind::Skip : LetPattern::Kind::Name;
        p.name = n.lexeme;
        return p;
    }
    if (check(TokenType::LBRACKET) || check(TokenType::LBRACE)) return letPattern();
    throw errRich(diag::Code::E0013_InvalidExpression, peek(), "expected a name or a nested pattern inside a destructuring pattern",
                  "a pattern is made of names, `_` (skip), and nested `[...]` / `{...}` patterns",
                  "write a variable name, e.g. `let [first, second] = pair;`", "a name");
}

LetPattern Parser::letPattern() {
    LetPattern p;
    p.line = peek().line;
    auto parseRest = [&](TokenType closer, const char* closerText) {
        advance(); advance(); advance(); // '...'
        p.hasRest = true;
        p.restName = consume(TokenType::IDENT, "Expected a name after '...'").lexeme;
        if (p.restName == "_") p.restName.clear();
        if (!check(closer))
            throw errRich(diag::Code::E0013_InvalidExpression, peek(), "'...rest' must be the last item of a pattern",
                          "the rest collects everything that is left, so nothing can come after it",
                          std::string("move `...") + p.restName + "` to the end, before `" + closerText + "`", closerText);
    };
    if (match({TokenType::LBRACKET})) {
        p.kind = LetPattern::Kind::Array;
        while (!check(TokenType::RBRACKET) && !isAtEnd()) {
            if (atEllipsis(tokens, current)) { parseRest(TokenType::RBRACKET, "]"); break; }
            if (check(TokenType::COMMA)) { // خانة فارغة: [a, , c]
                LetPattern skip; skip.kind = LetPattern::Kind::Skip; skip.name = "_"; skip.line = peek().line;
                p.items.push_back(skip); advance(); continue;
            }
            LetPattern sub = letPatternPrimary();
            if (match({TokenType::EQUAL})) sub.defaultValue = expression();
            p.items.push_back(std::move(sub));
            if (!match({TokenType::COMMA})) break;
        }
        consume(TokenType::RBRACKET, "Expected ']' to close the destructuring pattern");
        return p;
    }
    consume(TokenType::LBRACE, "Expected '[' or '{' to start a destructuring pattern");
    p.kind = LetPattern::Kind::Map;
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        if (atEllipsis(tokens, current)) { parseRest(TokenType::RBRACE, "}"); break; }
        Token k = peek();
        if (k.type != TokenType::IDENT && k.type != TokenType::STRING)
            throw errRich(diag::Code::E0013_InvalidExpression, k, "expected a key name inside a `{ ... }` pattern",
                          "a map pattern lists the keys to pull out, e.g. `{name, age}` or `{city: town}`",
                          "write a key name", "a key");
        advance();
        LetPattern sub;
        if (match({TokenType::COLON})) {
            sub = letPatternPrimary();
        } else {
            if (k.type != TokenType::IDENT)
                throw errRich(diag::Code::E0013_InvalidExpression, k, "a quoted key needs a name to bind to",
                              "`{\"my key\"}` has no variable name", "write `{\"my key\": name}`", "':'");
            sub.kind = LetPattern::Kind::Name; sub.name = k.lexeme; sub.line = k.line;
        }
        if (match({TokenType::EQUAL})) sub.defaultValue = expression();
        sub.key = k.lexeme;
        p.items.push_back(std::move(sub));
        if (!match({TokenType::COMMA})) break;
    }
    consume(TokenType::RBRACE, "Expected '}' to close the destructuring pattern");
    return p;
}

void Parser::checkPatternDuplicates(const LetPattern& p, const Token& at) const {
    std::vector<std::string> names;
    letPatternNames(p, names);
    std::unordered_set<std::string> seen;
    for (auto& n : names) {
        if (!seen.insert(n).second)
            throw errRich(diag::Code::E0002_DuplicateVariable, at, "`" + n + "` appears twice in the same pattern",
                          "each name in a pattern becomes one variable, so it can only be used once",
                          "rename one of them, or use `_` to skip a position", "a unique name");
    }
}

// ============================================================================
// مدّة مكتوبة مباشرة (docs/TIMER.md): `30s` · `1.5h` · `1h30m` · `500ms` · `2d` · `5 minutes`؛ وإلا فأي تعبير عادي
// (رقم = ميلي ثانية، أو نص مدّة مثل "1h30m" يفهمه المفسّر). الصيغة المباشرة تُحوَّل هنا إلى رقم ثابت (ms).
// ============================================================================
static bool rinDurUnitMs(const std::string& u, double& ms) {
    static const std::unordered_map<std::string, double> t = {
        {"ms", 1}, {"msec", 1}, {"msecs", 1}, {"millisecond", 1}, {"milliseconds", 1},
        {"s", 1000}, {"sec", 1000}, {"secs", 1000}, {"second", 1000}, {"seconds", 1000},
        {"m", 60000}, {"min", 60000}, {"mins", 60000}, {"minute", 60000}, {"minutes", 60000},
        {"h", 3600000}, {"hr", 3600000}, {"hrs", 3600000}, {"hour", 3600000}, {"hours", 3600000},
        {"d", 86400000}, {"day", 86400000}, {"days", 86400000},
        {"w", 604800000}, {"wk", 604800000}, {"week", 604800000}, {"weeks", 604800000}};
    auto it = t.find(u);
    if (it == t.end()) return false;
    ms = it->second; return true;
}
// ident بعد الرقم الأول: وحدة ثم (رقم وحدة)*؛ مثل "h30m" بعد الرقم 1 => 1h + 30m.
static bool rinParseDurChain(double first, const std::string& id, double& total) {
    size_t i = 0; double sum = 0, amount = first;
    while (true) {
        size_t j = i;
        while (j < id.size() && std::isalpha(static_cast<unsigned char>(id[j]))) ++j;
        if (j == i) return false;
        double um;
        if (!rinDurUnitMs(id.substr(i, j - i), um)) return false;
        sum += amount * um;
        if (j == id.size()) break;
        size_t k = j;
        while (k < id.size() && (std::isdigit(static_cast<unsigned char>(id[k])) || id[k] == '.')) ++k;
        if (k == j || k == id.size()) return false;   // رقم بلا وحدة بعده
        amount = std::strtod(id.substr(j, k - j).c_str(), nullptr);
        i = k;
    }
    total = sum; return true;
}
ExprPtr Parser::durationExpr() {
    if (check(TokenType::NUMBER) && current + 1 < tokens.size()) {
        const Token& n = tokens[current]; const Token& u = tokens[current + 1];
        if (u.type == TokenType::IDENT && u.line == n.line) {
            const bool adjacent = u.col == n.endCol;
            double um = 0, total = 0;
            // ملتصقة: `30s` `1h30m`؛ مفصولة بمسافة: فقط أسماء الوحدات الكاملة (`5 minutes`) كي لا تُبتلع كلمة عادية
            const bool fullWord = u.lexeme.size() > 2 && rinDurUnitMs(u.lexeme, um);
            if ((adjacent || fullWord) && rinParseDurChain(n.number, u.lexeme, total)) {
                advance(); advance();
                auto lit = std::make_shared<LiteralExpr>();
                lit->kind = LiteralExpr::Kind::NUMBER; lit->number = total; lit->line = n.line;
                return lit;
            }
        }
    }
    return expression();
}

// ============================================================================
// المتغيرات الحيّة (Living Variables) — انظر الشرح الكامل في rin_ast.h (LiveDeclStmt) وdocs/living-variables.md
// ============================================================================
// stone|gauge|tape|lens|fuse  NAME = expr [modifiers] ;
// المُعدِّلات (كلمات سياقية بعد التهيئة، بأي ترتيب): within A to B | strict | wrap | keep N | burns N
StmtPtr Parser::liveDeclaration() {
    Token kw = advance(); // الكلمة المفتاحية (stone/gauge/...)
    const std::string kind = kw.lexeme;
    Token name = consume(TokenType::IDENT, "Expected a variable name after '" + kind + "'");
    auto st = std::make_shared<LiveDeclStmt>();
    st->name = name.lexeme;
    st->line = name.line;
    st->kind = kind == "stone" ? LiveKind::Stone : kind == "gauge" ? LiveKind::Gauge
             : kind == "tape" ? LiveKind::Tape : kind == "lens" ? LiveKind::Lens
             : kind == "base" ? LiveKind::Base : kind == "accept" ? LiveKind::Accept
             : kind == "pre" ? LiveKind::Pre : kind == "post" ? LiveKind::Post
             : kind == "label" ? LiveKind::Label : kind == "define" ? LiveKind::Define : kind == "val" ? LiveKind::Val : kind == "dialog" ? LiveKind::Dialog : kind == "timer" ? LiveKind::Timer : LiveKind::Fuse;
    const bool isMeta = st->kind == LiveKind::Label || st->kind == LiveKind::Define;
    const bool isGate = st->kind == LiveKind::Pre || st->kind == LiveKind::Post;
    const bool isDialog = st->kind == LiveKind::Dialog;
    const bool isVal = st->kind == LiveKind::Val;
    const bool isRx = isVal || isDialog;   // يشتركان في lazy/when/keep (الرسالة قيمة تفاعلية)
    const bool isTimer = st->kind == LiveKind::Timer;

    if (match({TokenType::EQUAL})) {
        st->initializer = isTimer ? durationExpr() : expression();   // timer: `30s` / `1h30m` / رقم ms / نص مدّة
    } else if (st->kind != LiveKind::Tape && !isTimer) {
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "'" + kind + " " + name.lexeme + "' needs an initial value",
                      kind == "lens" ? "a lens is defined by the expression it is computed from"
                                     : "a " + kind + " variable must start with a value",
                      "write `" + kind + " " + name.lexeme + " = <value>;`", "'='");
    }

    bool sawWithin = false;
    // accept يستعمل 'if' و'else' (كلمتان محجوزتان) كمُعدِّلين، فيُسمح بهما هنا لهذا النوع فقط.
    auto atModifier = [&]() {
        if (check(TokenType::IDENT)) return true;
        if (st->kind == LiveKind::Pre || st->kind == LiveKind::Post) return check(TokenType::IF);
        return st->kind == LiveKind::Accept && (check(TokenType::IF) || check(TokenType::ELSE));
    };
    while (atModifier()) {
        const std::string mod = peek().lexeme;
        const Token modTok = peek();
        auto reject = [&](const std::string& why) {
            return errRich(diag::Code::E0013_InvalidExpression, modTok,
                           "'" + mod + "' cannot be used with '" + kind + "'", why,
                           "remove `" + mod + "` or pick the variable kind that supports it", "");
        };
        if (isTimer && (mod == "every" || mod == "after" || mod == "times" || mod == "until")) {
            ExprPtr& slot = mod == "every" ? st->tEvery : mod == "after" ? st->tAfter : mod == "times" ? st->tTimes : st->tUntil;
            if (slot) throw reject("`" + mod + "` is given twice");
            advance();
            slot = (mod == "every" || mod == "after") ? durationExpr() : expression();
        } else if (isTimer && (mod == "up" || mod == "loop" || mod == "idle")) {
            bool& flag = mod == "up" ? st->tUp : mod == "loop" ? st->tLoop : st->tIdle;
            if (flag) throw reject("`" + mod + "` is given twice");
            advance(); flag = true;
        } else if (isDialog && mod == "timeout") {   // timeout DUR: إغلاق تلقائي (بلا اختيار) بعد هذه المدّة من الفتح
            if (st->dTimeout) throw reject("`timeout` is given twice");
            advance(); st->dTimeout = durationExpr();
        } else if (isVal && (mod == "as" || mod == "about" || mod == "unit")) {   // val يحمل تسمية/وصفاً/وحدة (كـ label/define) بلا تغيير سلوكه
            ExprPtr& slot = mod == "as" ? st->metaLabel : mod == "about" ? st->metaAbout : st->metaUnit;
            if (slot) throw reject("`" + mod + "` is given twice");
            advance();
            slot = expression();
        } else if (isDialog && (mod == "title" || mod == "buttons" || mod == "tone" || mod == "focus")) {
            ExprPtr& slot = mod == "title" ? st->dTitle : mod == "buttons" ? st->dButtons : mod == "tone" ? st->dTone : st->dFocus;
            if (slot) throw reject("`" + mod + "` is given twice");
            advance();
            slot = expression();
        } else if (isDialog && mod == "opens") {   // opens when COND: فتح تلقائي عند انتقال الشرط من كاذب إلى صادق
            if (st->dTrigger) throw reject("a dialog takes only one `opens when` condition; join conditions with `and` / `or`");
            advance();
            if (!(check(TokenType::IDENT) && peek().lexeme == "when"))
                throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'when' after 'opens'", "the automatic opening condition is written `opens when COND`",
                              "e.g. `dialog low = \"..\" opens when stock < 5;`", "'when'");
            advance();
            st->dTrigger = expression();
        } else if (isRx && mod == "lazy") {
            if (st->lazy) throw reject("`lazy` is given twice");
            advance(); st->lazy = true;
        } else if (isRx && mod == "when") {
            if (st->when) throw reject("a val takes only one `when` condition; join conditions with `and` / `or`");
            advance(); st->when = expression();
        } else if (isMeta && (mod == "as" || mod == "label" || mod == "about" || mod == "unit")) {
            // as: الحقل الأساسي لنوعه (label ← التسمية، define ← الوصف)؛ والباقي حقول مساعدة من الجهة الأخرى
            const bool isLabel = st->kind == LiveKind::Label;
            ExprPtr* slot = nullptr;
            if (mod == "as") slot = isLabel ? &st->metaLabel : &st->metaAbout;
            else if (mod == "label") { if (isLabel) throw reject("`label x = v as TITLE` already takes the title with `as`"); slot = &st->metaLabel; }
            else if (mod == "about") { if (!isLabel) throw reject("`define x = v as TEXT` already takes the description with `as`"); slot = &st->metaAbout; }
            else slot = &st->metaUnit;
            if (*slot) throw reject("`" + mod + "` is given twice");
            advance();
            *slot = expression();
        } else if (mod == "within") {
            if (st->kind != LiveKind::Gauge && !isVal) throw reject("only `gauge` (and `val`) has a range (`within A to B`)");
            advance();
            st->lo = expression();
            Token to = peek();
            if (!(to.type == TokenType::IDENT && to.lexeme == "to"))
                throw errRich(diag::Code::E0012_MissingToken, to, "expected 'to' in `within A to B`",
                              "a gauge range is written with two ends separated by `to`",
                              "e.g. `gauge hp = 80 within 0 to 100;`", "'to'");
            advance();
            st->hi = expression();
            sawWithin = true;
        } else if ((mod == "strict" && st->kind != LiveKind::Accept && !isGate) || mod == "wrap") {
            if (st->kind != LiveKind::Gauge && !isVal) throw reject("only `gauge` (and `val`) has an out-of-range policy (strict/wrap)");
            if (!st->rangeMode.empty()) throw reject("a gauge takes only one of `strict` / `wrap`");
            advance();
            st->rangeMode = mod;
        } else if (mod == "keep") {
            if (st->kind != LiveKind::Tape && st->kind != LiveKind::Gauge && !isRx)
                throw reject("only `tape`, `gauge`, `val` and `dialog` keep a history");
            advance();
            st->keep = expression();
        } else if (mod == "burns") {
            if (st->kind != LiveKind::Fuse) throw reject("only `fuse` burns after a number of reads");
            advance();
            st->burns = expression();
        } else if (mod == "to") {
            if (st->kind != LiveKind::Base) throw reject("only `base` has a goal (`to GOAL`); a gauge range is written `within A to B`");
            if (st->goal) throw reject("a base takes only one goal");
            advance();
            st->goal = expression();
        } else if (mod == "step") {
            if (st->kind != LiveKind::Base) throw reject("only `base` has a default step for `inc` / `dec`");
            if (st->step) throw reject("a base takes only one `step`");
            advance();
            st->step = expression();
        } else if (mod == "if" && isGate) { // pre/post: `if` يكتب شرط نوعه (pre → قبل، post → بعد)
            ExprPtr& slot = st->kind == LiveKind::Pre ? st->preRule : st->postRule;
            if (slot) throw reject("a " + kind + " takes only one `if` rule; join conditions with `and` / `or`");
            advance();
            slot = expression();
        } else if ((mod == "pre" || mod == "post") && isGate) { // الشرط الثاني: الجهة المقابلة
            const bool isPreMod = mod == "pre";
            if ((isPreMod && st->kind == LiveKind::Pre) || (!isPreMod && st->kind == LiveKind::Post))
                throw reject("`" + kind + " ... if RULE` already is the " + mod + " rule; the extra clause must be the opposite side (`" + (isPreMod ? "post" : "pre") + " RULE`)");
            ExprPtr& slot = isPreMod ? st->preRule : st->postRule;
            if (slot) throw reject("this declaration already has a `" + mod + "` rule");
            advance();
            slot = expression();
        } else if (mod == "if") {
            if (st->kind != LiveKind::Accept) throw reject("only `accept`, `pre` and `post` have a rule (`if RULE`)");
            if (st->rule) throw reject("an accept takes only one rule; join conditions with `and` / `or`");
            advance();
            ++noElseExpr;                                // `accept x = v if RULE else FALLBACK`: else هنا بديل accept لا معامل
            st->rule = expression();
            --noElseExpr;
        } else if (mod == "else") {
            if (st->kind != LiveKind::Accept) throw reject("only `accept` has a fallback (`else VALUE`)");
            if (st->fallback) throw reject("an accept takes only one fallback");
            advance();
            st->fallback = expression();
        } else if (mod == "strict") {
            if (st->kind != LiveKind::Accept && !isGate) throw reject("only `gauge`, `accept`, `pre` and `post` have a strict mode");
            advance();
            st->strictAccept = true;
        } else {
            break; // ليس مُعدِّلاً: اتركه لـ consume(';') ليُبلِّغ الخطأ الطبيعي
        }
    }
    (void)sawWithin;
    if (st->kind == LiveKind::Gauge && !sawWithin)
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "gauge '" + name.lexeme + "' needs a range", "a gauge exists to keep a value inside a range",
                      "add `within <min> to <max>`, e.g. `gauge " + name.lexeme + " = 50 within 0 to 100;`", "'within'");
    if (st->kind == LiveKind::Accept) {
        if (!st->rule)
            throw errRich(diag::Code::E0012_MissingToken, peek(),
                          "accept '" + name.lexeme + "' needs an acceptance rule", "an accept exists to let in only the values its rule approves",
                          "add `if <condition>` (the name `" + name.lexeme + "` stands for the candidate value), e.g. `accept " + name.lexeme + " = 20 if " + name.lexeme + " >= 0;`", "'if'");
        if (st->strictAccept && st->fallback)
            throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                          "accept '" + name.lexeme + "' cannot be both `strict` and have an `else` fallback",
                          "`strict` turns a rejection into an error, while `else` replaces the rejected value",
                          "keep only one of them", "");
    }
    if (isMeta && !(st->kind == LiveKind::Label ? st->metaLabel : st->metaAbout))
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      kind + " '" + name.lexeme + "' needs " + (st->kind == LiveKind::Label ? "a title" : "a description"),
                      st->kind == LiveKind::Label ? "a `label` gives the variable a display name (its real identifier stays `" + name.lexeme + "`)"
                                                  : "a `define` records what the variable means",
                      "add `as \"...\"`, e.g. `" + kind + " " + name.lexeme + " = 0 as \"...\";`", "'as'");
    if (isGate) {
        const bool isPre = st->kind == LiveKind::Pre;
        if (!(isPre ? st->preRule : st->postRule))
            throw errRich(diag::Code::E0012_MissingToken, peek(),
                          std::string(isPre ? "pre" : "post") + " '" + name.lexeme + "' needs a rule",
                          isPre ? "a `pre` variable asks a question BEFORE every write: may the value change at all?"
                                : "a `post` variable asks a question AFTER every write: is the new state acceptable?",
                          "add `if <condition>` (inside it `old` is the previous value, `new` the written one, and `" + name.lexeme + "` is the " +
                          (isPre ? "old" : "new") + " one), e.g. `" + kind + " " + name.lexeme + " = 0 if " + (isPre ? "old" : "new") + " >= 0;`", "'if'");
    }
    if (isTimer) {
        if (!st->initializer && !st->tUp)
            throw errRich(diag::Code::E0012_MissingToken, peek(), "timer '" + name.lexeme + "' needs a duration", "a countdown timer counts down from a length of time (a stopwatch counts up: `timer " + name.lexeme + " up;`)",
                          "write `timer " + name.lexeme + " = 30s;` (units: ms s m h d w, e.g. `1h30m`)", "'='");
        if (st->tLoop && st->tTimes) throw errRich(diag::Code::E0013_InvalidExpression, peek(), "a timer cannot be both `loop` and `times N`", "`loop` repeats forever, `times N` repeats N cycles", "keep only one of them", "");
        if (st->tLoop && !st->initializer) throw errRich(diag::Code::E0013_InvalidExpression, peek(), "`loop` needs a duration to restart from", "an open-ended stopwatch has no end to loop at", "give it a duration: `timer " + name.lexeme + " = 10s up loop;`", "");
    }
    if (isDialog && st->dTrigger && st->lazy) throw errRich(diag::Code::E0013_InvalidExpression, peek(), "a dialog cannot be both `lazy` and `opens when`", "`opens when` must watch its condition all the time, a lazy dialog only recomputes when read", "remove `lazy`", "");
    if (isDialog && st->lo) throw errRich(diag::Code::E0013_InvalidExpression, peek(), "a dialog has no range", "a dialog holds a message, not a number", "remove `within`", "");
    if (isVal && (st->lo != nullptr) != (st->hi != nullptr)) throw errRich(diag::Code::E0012_MissingToken, peek(), "val '" + name.lexeme + "' has an incomplete range", "a range has two ends", "write `within <min> to <max>`", "'to'");
    if (st->rangeMode.empty()) st->rangeMode = "clamp";
    consume(TokenType::SEMICOLON, "Expected ';' after '" + kind + "' declaration");
    return st;
}

// bell NAME [ (old, new) ] { body }  — 0 وسائط، أو 1 (= القيمة الجديدة)، أو 2 (= القديمة ثم الجديدة).
StmtPtr Parser::bellDeclaration() {
    const std::string role = peek().lexeme;                    // bell | reply | tick | ring
    const bool isReply = role == "reply";
    const bool isTimerRole = role == "tick" || role == "ring";
    advance(); // 'bell' | 'reply' | 'tick' | 'ring'
    Token target = consume(TokenType::IDENT, isReply ? "Expected the dialog after 'reply'" : isTimerRole ? "Expected the timer after '" + role + "'" : "Expected the variable to watch after 'bell'");
    if (isReply || isTimerRole) while (check(TokenType::DOT) && checkNext(TokenType::IDENT)) { advance(); target.lexeme += "." + advance().lexeme; }
    std::vector<std::string> params;
    if (match({TokenType::LPAREN})) {
        if (!check(TokenType::RPAREN)) {
            do { params.push_back(consume(TokenType::IDENT, "Expected parameter name").lexeme); }
            while (match({TokenType::COMMA}));
        }
        consume(TokenType::RPAREN, "Expected ')' after bell parameters");
    }
    if (isReply && params.size() > 1)
        throw errRich(diag::Code::E0013_InvalidExpression, target, "a reply takes at most one parameter (the result)",
                      "a reply is told which button closed the dialog", "use `reply d (result) { ... }`", "");
    if (role == "ring" && params.size() > 1)
        throw errRich(diag::Code::E0013_InvalidExpression, target, "a ring takes at most one parameter (the info map)",
                      "a ring is told how the timer ended: its name, cycle, reason", "use `ring t (info) { ... }`", "");
    if (role == "tick" && params.size() > 2)
        throw errRich(diag::Code::E0013_InvalidExpression, target, "a tick takes at most two parameters (n, value)",
                      "a tick is told its number and the timer value at that moment", "use `tick t (n, value) { ... }`", "");
    if (!isTimerRole && params.size() > 2)
        throw errRich(diag::Code::E0013_InvalidExpression, target, "a bell takes at most two parameters (old, new)",
                      "a bell is told what the value was and what it became", "use `bell x (old, new) { ... }`", "");
    consume(TokenType::LBRACE, "Expected '{' before bell body");
    int savedLoopDepth = loopDepth, savedGoalDepth = goalDepth;
    auto savedLS_ = std::move(loopStack); auto savedLB_ = std::move(labels); loopStack.clear(); labels.clear();
    loopDepth = 0; goalDepth = 0;
    auto body = block();
    loopDepth = savedLoopDepth; goalDepth = savedGoalDepth; loopStack = std::move(savedLS_); labels = std::move(savedLB_);
    auto fn = std::make_shared<FunctionStmt>();
    fn->name = role + " " + target.lexeme;
    fn->params = params;
    fn->body = body;
    fn->line = target.line;
    auto st = std::make_shared<BellStmt>();
    st->target = target.lexeme;
    st->reply = isReply;
    st->role = role;
    st->handler = fn;
    st->line = target.line;
    return st;
}

// trial { ... } [else { ... }]
StmtPtr Parser::trialStatement() {
    Token kw = advance(); // 'trial'
    consume(TokenType::LBRACE, "Expected '{' after 'trial'");
    auto st = std::make_shared<TrialStmt>();
    st->line = kw.line;
    st->body = block();
    if (match({TokenType::ELSE})) {
        consume(TokenType::LBRACE, "Expected '{' after 'else' of a trial");
        st->elseBranch = block();
    }
    return st;
}

// undo x [n]; | redo x [n]; | rearm x; | unbell x; | abort;
StmtPtr Parser::liveActionStatement() {
    Token kw = advance();
    auto st = std::make_shared<LiveActionStmt>();
    st->action = kw.lexeme;
    st->line = kw.line;
    if (kw.lexeme != "abort") {
        st->target = consume(TokenType::IDENT, "Expected a variable name after '" + kw.lexeme + "'").lexeme;
        // dialog: مسار مؤهَّل `shop.confirm` (حاوية.حوار) للأفعال open/close/ask
        const bool isTimerVerb = kw.lexeme == "start" || kw.lexeme == "pause" || kw.lexeme == "resume" || kw.lexeme == "stop" ||
                                 kw.lexeme == "reset" || kw.lexeme == "restart" || kw.lexeme == "lap" || kw.lexeme == "extend";
        if (isTimerVerb) {   // timer: مسار مؤهَّل `shop.promo`؛ extend يأخذ مدّة
            while (check(TokenType::DOT) && checkNext(TokenType::IDENT)) { advance(); st->target += "." + advance().lexeme; }
            if (kw.lexeme == "extend") {
                if (check(TokenType::SEMICOLON)) throw errRich(diag::Code::E0012_MissingToken, peek(), "`extend " + st->target + "` needs a duration", "extend adds time to a running timer", "write `extend " + st->target + " 10s;`", "a duration");
                st->count = durationExpr();
            }
        }
        if (kw.lexeme == "open" || kw.lexeme == "close" || kw.lexeme == "ask") {
            while (check(TokenType::DOT) && checkNext(TokenType::IDENT)) { advance(); st->target += "." + advance().lexeme; }
            // close x [RESULT]: رقم الزر أو نصه؛ ask/open لا يأخذان وسيطاً
            if (kw.lexeme == "close" && !check(TokenType::SEMICOLON)) st->count = expression();
        }
        if ((kw.lexeme == "undo" || kw.lexeme == "redo") && !check(TokenType::SEMICOLON)) st->count = expression();
        // inc/dec: `inc x;` | `inc x by 5;` | `inc x 5;` — الخطوة اختيارية (الافتراضي: step الخاص بـ base أو 1).
        if ((kw.lexeme == "inc" || kw.lexeme == "dec") && !check(TokenType::SEMICOLON)) {
            if (check(TokenType::IDENT) && peek().lexeme == "by") advance();
            st->count = expression();
        }
    }
    consume(TokenType::SEMICOLON, "Expected ';' after '" + kw.lexeme + "'");
    return st;
}

// RCS-1.0 §3.2 Lifecycle: on init/mount/update/destroy/error(params) { body }  (يُستدعى بعد
// استهلاك 'on' من declaration()). الجسم يُبنى داخلياً كـ FunctionStmt عادي (اسمه "on <hook>")
// حتى يُنفَّذ لاحقاً عبر Interpreter::callFunction الموجودة فعلاً بلا أي آلية استدعاء موازية.
StmtPtr Parser::lifecycleHookDeclaration() {
    Token hookTok = consume(TokenType::IDENT,
        "Expected a lifecycle hook name after 'on' (init/mount/update/destroy/error)");
    static const std::unordered_set<std::string> validHooks = {"init", "mount", "update", "destroy", "error",
                                                                "get", "set", "has", "drop", "call", "invoke",
                                                                "index", "store", "count", "each"}; // الستة الأخيرة: docs/container_magic.md
    if (!validHooks.count(hookTok.lexeme)) {
        auto d = err(diag::Code::E0012_MissingToken, hookTok,
                     "unknown lifecycle hook 'on " + hookTok.lexeme + "'");
        d.diagnostic->withReason("RCS-1.0 §3.2 Lifecycle hooks + the six member hooks (get/set/has/drop/call/invoke) are the only `on <name>` forms")
         .withHint("expected one of: on init(), on mount(), on update(prevState), on destroy(), on error(err), "
                   "on get(name), on set(name, value), on has(name), on drop(name), on call(name, args), on invoke(args), "
                   "on index(key), on store(key, value), on count(), on each()");
        throw d;
    }
    consume(TokenType::LPAREN, "Expected '(' after lifecycle hook name 'on " + hookTok.lexeme + "'");
    std::vector<std::string> params;
    if (!check(TokenType::RPAREN)) {
        do {
            params.push_back(consume(TokenType::IDENT, "Expected parameter name").lexeme);
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RPAREN, "Expected ')' after lifecycle hook parameters");
    consume(TokenType::LBRACE, "Expected '{' before lifecycle hook body 'on " + hookTok.lexeme + "'");
    // نفس حماية loopDepth/goalDepth الموجودة في functionDeclaration(): جسم الخُطّاف يبدأ سياق حلقة/هدف
    // جديداً من الصفر (break/continue/achieve بداخله لا تُعتبر صالحة إلا بحلقة/goal داخل الخُطّاف نفسه).
    int savedLoopDepth = loopDepth;
    auto savedLS_ = std::move(loopStack); auto savedLB_ = std::move(labels); loopStack.clear(); labels.clear();
    int savedGoalDepth = goalDepth;
    loopDepth = 0;
    goalDepth = 0;
    auto body = block();
    loopDepth = savedLoopDepth; loopStack = std::move(savedLS_); labels = std::move(savedLB_);
    goalDepth = savedGoalDepth;

    auto fn = std::make_shared<FunctionStmt>();
    fn->name = "on " + hookTok.lexeme; // لأغراض رسائل الخطأ فقط (عدد الوسائط في callFunction)
    fn->params = params;
    fn->body = body;
    fn->line = hookTok.line;

    auto s = std::make_shared<LifecycleHookStmt>();
    s->hook = hookTok.lexeme;
    s->asFunction = fn;
    s->line = hookTok.line;
    return s;
}

// RCS-1.0 §3.3 State: state IDENT = expr;  (يُستدعى بعد استهلاك 'state' من declaration()).
// التهيئة إلزامية دائماً (مطابقة تماماً للـ EBNF: state_stmt ::= "state" IDENT "=" expr ";").
StmtPtr Parser::stateDeclaration() {
    // `state fixed x = v;` — 'fixed' كلمة سياقية: تُعامَل معدِّلاً فقط إن تبعها اسم (IDENT)، فيبقى `state fixed = 1;` اسماً عادياً.
    bool isFixed = false;
    if (check(TokenType::IDENT) && peek().lexeme == "fixed" && current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT) { advance(); isFixed = true; }
    auto name = consume(TokenType::IDENT, "Expected state field name after 'state'");
    consume(TokenType::EQUAL, "Expected '=' after state field name ('state' fields must be initialized)");
    ExprPtr initializer = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after state field declaration");
    auto stmt = std::make_shared<StateDeclStmt>();
    stmt->name = name.lexeme;
    stmt->initializer = initializer;
    stmt->fixed = isFixed;
    stmt->line = name.line;
    return stmt;
}

// RCS-1.0 §3.5 Tree (Phase 2): slot IDENT;  (يُستدعى بعد استهلاك 'slot' من declaration()).
StmtPtr Parser::slotDeclaration() {
    Token name = consume(TokenType::IDENT, "Expected a slot name after 'slot'");
    consume(TokenType::SEMICOLON, "Expected ';' after slot declaration");
    auto stmt = std::make_shared<SlotDeclStmt>();
    stmt->name = name.lexeme;
    stmt->line = name.line;
    return stmt;
}

bool Parser::atTemplate(size_t offset) const {
    size_t i = current + offset;
    return i < tokens.size() && tokens[i].type == TokenType::LPAREN && tokens[i].tpl;
}

ExprPtr Parser::templateNameExpr() {
    consume(TokenType::LPAREN, "Expected a template string");
    ExprPtr e = expression();
    consume(TokenType::RPAREN, "Expected the end of the template string");
    return e;
}

Token Parser::consumeStaticText(const std::string& msg) {
    if (atTemplate()) {
        throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                      "`${}` interpolation is not allowed here",
                      "this position is read when the file is parsed, so it needs fixed text — a template string with `${...}` is only known when the program runs",
                      "write plain text here (a template without `${}` is fine), or compute the value in a variable and use it where an expression is allowed",
                      "a fixed text");
    }
    return consume(TokenType::STRING, msg);
}

// RCS-1.0 §3.6 Events (Phase 2): emit STRING ("," expr)? ("bubbles")? ";"  (يُستدعى بعد استهلاك
// 'emit' من declaration()). 'bubbles' كلمة سياقية اختيارية بلا وسائط: تُقرأ IDENT عادي، لا تتعارض
// مع أي استخدام آخر لهذا الاسم لأنها تُفحَص فقط في هذا الموضع الدقيق (بين payload اختياري و';').
StmtPtr Parser::emitStatement() {
    auto stmt = std::make_shared<EmitStmt>();
    if (atTemplate()) {
        stmt->line = peek().line;
        stmt->nameExpr = templateNameExpr();
    } else {
        Token nameTok = consume(TokenType::STRING, "Expected an event name string after 'emit'");
        stmt->eventName = nameTok.lexeme;
        stmt->line = nameTok.line;
    }
    if (match({TokenType::COMMA})) {
        stmt->payload = expression();
    }
    if (check(TokenType::IDENT) && peek().lexeme == "bubbles") {
        advance(); // 'bubbles'
        stmt->bubbles = true;
    }
    consume(TokenType::SEMICOLON, "Expected ';' after 'emit' statement");
    return stmt;
}

// RCS-1.0 §3.6 Events (Phase 2): on.event STRING '(' params ')' '{' body '}'  (يُستدعى بعد
// استهلاك 'on' '.' 'event' من declaration()). نفس أسلوب lifecycleHookDeclaration() تماماً: الجسم
// يُبنى كـ FunctionStmt عادي جاهز للاستدعاء عبر Interpreter::callFunction الموجودة فعلاً بلا أي
// آلية استدعاء موازية جديدة.
StmtPtr Parser::eventHandlerDeclaration() {
    Token nameTok;
    ExprPtr nameExpr;
    if (atTemplate()) { nameTok = peek(); nameTok.lexeme = "<template>"; nameExpr = templateNameExpr(); }
    else nameTok = consume(TokenType::STRING, "Expected an event name string after 'on.event'");
    consume(TokenType::LPAREN, "Expected '(' after event name in 'on.event \"" + nameTok.lexeme + "\"'");
    std::vector<std::string> params;
    if (!check(TokenType::RPAREN)) {
        do {
            params.push_back(consume(TokenType::IDENT, "Expected parameter name").lexeme);
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RPAREN, "Expected ')' after event handler parameters");
    consume(TokenType::LBRACE, "Expected '{' before event handler body 'on.event \"" + nameTok.lexeme + "\"'");
    int savedLoopDepth = loopDepth;
    auto savedLS_ = std::move(loopStack); auto savedLB_ = std::move(labels); loopStack.clear(); labels.clear();
    int savedGoalDepth = goalDepth;
    loopDepth = 0;
    goalDepth = 0;
    auto body = block();
    loopDepth = savedLoopDepth; loopStack = std::move(savedLS_); labels = std::move(savedLB_);
    goalDepth = savedGoalDepth;

    auto fn = std::make_shared<FunctionStmt>();
    fn->name = "on.event " + nameTok.lexeme; // لأغراض رسائل الخطأ فقط (عدد الوسائط في callFunction)
    fn->params = params;
    fn->body = body;
    fn->line = nameTok.line;

    auto s = std::make_shared<EventHandlerStmt>();
    s->eventName = nameTok.lexeme;
    s->nameExpr = nameExpr;
    s->asFunction = fn;
    s->line = nameTok.line;
    return s;
}

// RCS-1.0 §3.14 Dependency (Phase 3): requires IDENT (',' IDENT)* ';'  (يُستدعى بعد استهلاك
// 'requires' من declaration()). قائمة أسماء حاويات مطلوبة، فاصلة بينها فاصلة (,)، بلا أي أنواع أو
// تعبيرات -- مطابقة حرفية لـ EBNF: dependency_stmt ::= "requires" IDENT ("," IDENT)* ";".
StmtPtr Parser::dependencyDeclaration() {
    auto stmt = std::make_shared<DependencyStmt>();
    Token first = consume(TokenType::IDENT, "Expected a container name after 'requires'");
    stmt->line = first.line;
    stmt->names.push_back(first.lexeme);
    while (match({TokenType::COMMA})) {
        stmt->names.push_back(consume(TokenType::IDENT, "Expected a container name after ',' in 'requires' list").lexeme);
    }
    consume(TokenType::SEMICOLON, "Expected ';' after 'requires' statement");
    return stmt;
}

// reckon <name>(<collection>)
//     [where <condition>] |> <function>() [|> <function>() ...];
// Always exactly two lines in source (no semicolon after the header -- only one, at the very
// end); see docs/RECKON.md. `where`/`item` are contextual (never reserved), matching every other
// contextual keyword in this parser.
StmtPtr Parser::reckonDeclaration() {
    Token nameTok = consume(TokenType::IDENT, "Expected a result name after 'reckon'");
    consume(TokenType::LPAREN, "Expected '(' after the reckon result name, e.g. reckon name(collection)");
    auto stmt = std::make_shared<ReckonStmt>();
    stmt->name = nameTok.lexeme;
    stmt->line = nameTok.line;
    stmt->collection = expression();
    consume(TokenType::RPAREN, "Expected ')' after the reckon collection expression");

    if (check(TokenType::IDENT) && peek().lexeme == "where") {
        advance(); // 'where'
        // logicOr(), not pipeline(): a `where` condition is a plain boolean expression over
        // `item` and must not itself try to swallow the reckon body's own '|>' chain.
        stmt->whereCond = logicOr();
    }

    consume(TokenType::PIPE, "Expected '|>' to start the reckon pipeline body (after the optional 'where' clause)");
    do {
        Token fnTok = consume(TokenType::IDENT, "Expected a function name after '|>' in a reckon body");
        auto stage = std::make_shared<CallExpr>();
        stage->callee = fnTok.lexeme;
        stage->line = fnTok.line;
        consume(TokenType::LPAREN, "Expected '(' after function name '" + fnTok.lexeme + "' in reckon body");
        if (!check(TokenType::RPAREN)) {
            do { stage->args.push_back(expression()); } while (match({TokenType::COMMA}));
        }
        consume(TokenType::RPAREN, "Expected ')' after arguments for '" + fnTok.lexeme + "' in reckon body");
        stmt->stages.push_back(stage);
    } while (match({TokenType::PIPE}));

    consume(TokenType::SEMICOLON, "Expected ';' after the reckon pipeline body");
    return stmt;
}

// ============================ Generics (docs/generics.md) ============================
// typeExpr: Name | Name<A, B<C>> | Name?  -> نص موحَّد بلا فراغات ("Map<String,List<Int>>").
// '>>' تُقرأ GREATER GREATER من المحلّل المعجمي فتتداخل الأقواس بلا حيل. ('>=' تُكتب '> =' بفراغ.)
std::string Parser::typeExpr() {
    Token head = consume(TokenType::IDENT, "Expected a type name after ':'");
    std::string s = head.lexeme;
    // Generics بلا <>: Array of T / Set of Int / Map of String to Int / Array of Array of Int
    if (check(TokenType::IDENT) && peek().lexeme == "of" && current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT) {
        advance();
        std::string a = typeExpr();
        std::string b;
        if (check(TokenType::IDENT) && peek().lexeme == "to" && current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT) {
            advance();
            b = typeExpr();
        }
        s += "<" + a + (b.empty() ? "" : "," + b) + ">";
    }
    if (check(TokenType::QUESTION) && !(current + 1 < tokens.size() && (tokens[current + 1].type == TokenType::QUESTION || tokens[current + 1].type == TokenType::DOT))) {
        advance(); s += "?";
    }
    return s;
}

std::vector<std::string> Parser::typeArgList() {
    std::vector<std::string> out;
    consume(TokenType::LESS, "Expected '<'");
    do { out.push_back(typeExpr()); } while (match({TokenType::COMMA}));
    consume(TokenType::GREATER, "Expected '>' to close the type arguments");
    return out;
}

// Generics بلا <>: معاملات النوع تُعلَنها حاوية بنفس اسم الصنف/الدالة قبلها:
//     @container=Box
//         types T;                 // أو types K, V: Shape;  (القيد بعد النقطتين)
//     .end/container
//     class Box { let value: T = nil; ... }
// أي class/fun يحمل اسم حاوية فيها types يصبح عاماً بهذه المعاملات.
std::vector<TypeParam> Parser::typeParamsFor(const std::string& name) {
    auto it = containerTypes_.find(name);
    return it == containerTypes_.end() ? std::vector<TypeParam>() : it->second;
}

// types T, K is Bound;  — داخل جسم @container. يعيد false (ويستعيد الموضع) إن لم يطابق الشكل.
bool Parser::tryParseTypesDirective(std::vector<TypeParam>& out) {
    if (!check(TokenType::IDENT) || peek().lexeme != "types") return false;
    size_t saved = current;
    advance();
    std::vector<TypeParam> got;
    do {
        if (!check(TokenType::IDENT)) { current = saved; return false; }
        TypeParam tp; tp.name = advance().lexeme;
        if (check(TokenType::IDENT) && peek().lexeme == "is") {   // types T is Shape;  (القيد بالكلمة is بدل ':')
            advance();
            if (!check(TokenType::IDENT)) { current = saved; return false; }
            tp.bound = typeExpr();
        }
        for (auto& e : got) if (e.name == tp.name)
            throw errRich(diag::Code::E0002_DuplicateVariable, previous(), "type parameter `" + tp.name + "` is declared twice",
                          "each name in `types` must be unique", "rename one of them", "a unique name");
        got.push_back(std::move(tp));
    } while (match({TokenType::COMMA}));
    if (!check(TokenType::SEMICOLON)) { current = saved; return false; }
    advance();
    for (auto& g : got) out.push_back(std::move(g));
    return true;
}

// هل نحن عند `name < ...type args... > (`؟ مسح محدود للأمام: يقبل فقط IDENT , < > ? ثم '(' مباشرة بعد '>' المغلِقة.
// وللتفريق عن المقارنة `a < b, c > (d)`: الاسم يجب أن يكون مُعلَناً عاماً في هذا الملف (fun f<T> / class C<T>)
// أو يبدأ بحرف كبير (أسلوب أسماء الأصناف).
bool Parser::genericCallAhead(const std::string& name) {
    return false;   // لا صياغة <> في Rin: الأنواع العامة تُعلَن في @container (types ...)
    if (!check(TokenType::LESS)) return false;
    if (!genericScanned_) {
        genericScanned_ = true;
        for (size_t i = 0; i + 2 < tokens.size(); ++i) {
            bool declKw = tokens[i].type == TokenType::FUN ||
                          (tokens[i].type == TokenType::IDENT && (tokens[i].lexeme == "class" || tokens[i].lexeme == "struct" ||
                                                                   tokens[i].lexeme == "interface" || tokens[i].lexeme == "trait"));
            if (declKw && tokens[i + 1].type == TokenType::IDENT && tokens[i + 2].type == TokenType::LESS)
                genericNames_.insert(tokens[i + 1].lexeme);
        }
    }
    const bool declared = genericNames_.count(name) > 0;
    bool nameOk = declared || (!name.empty() && name[0] >= 'A' && name[0] <= 'Z');
    if (!nameOk) return false;
    // اسم غير مُعلَن عاماً في هذا الملف (مستورَد مثلاً): نقبل فقط وسائط نوع بأسلوب أسماء الأنواع (أول حرف كبير)،
    // فلا يُفسَّر `A < b, c > (d)` بين متغيّرات عادية كنداء عام.
    auto typeLike = [&](const std::string& w) { return !w.empty() && w[0] >= 'A' && w[0] <= 'Z'; };
    size_t i = current;
    if (i + 1 >= tokens.size() || tokens[i + 1].type != TokenType::IDENT) return false;
    int depth = 0;
    for (size_t steps = 0; i < tokens.size() && steps < 96; ++i, ++steps) {
        switch (tokens[i].type) {
            case TokenType::LESS: depth++; break;
            case TokenType::GREATER:
                if (--depth == 0) return i + 1 < tokens.size() && tokens[i + 1].type == TokenType::LPAREN;
                break;
            case TokenType::IDENT: if (!declared && !typeLike(tokens[i].lexeme)) return false; break;
            case TokenType::COMMA: case TokenType::QUESTION: break;
            default: return false;
        }
    }
    return false;
}

StmtPtr Parser::functionDeclaration() {
    auto name = consume(TokenType::IDENT, "Expected function name after 'fun'");
    auto fnTypeParams = typeParamsFor(name.lexeme);   // Generics: @container=f + types T;
    consume(TokenType::LPAREN, "Expected '(' after function name");
    std::vector<std::string> params;
    std::vector<std::string> paramTypes;
    std::vector<ExprPtr> paramDefaults;
    if (!check(TokenType::RPAREN)) {
        do {
            params.push_back(consume(TokenType::IDENT, "Expected parameter name").lexeme);
            // Type System: 'fun f(a: Type, b) { ... }' — كل وسيط يقبل ': Type' اختيارية بشكل
            // مستقل (يمكن خلط وسائط مُنوَّعة مع أخرى غير مُنوَّعة بحرّية).
            std::string paramType;
            if (match({TokenType::COLON})) {
                paramType = typeExpr();
            }
            paramTypes.push_back(paramType);
            { ExprPtr dv; if (match({TokenType::EQUAL})) dv = assignment(); paramDefaults.push_back(dv); }
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RPAREN, "Expected ')' after parameters");
    // Type System: 'fun f(...): ReturnType { ... }' — نوع الإرجاع اختياري أيضاً.
    std::string returnType;
    if (match({TokenType::COLON})) {
        returnType = typeExpr();
    }
    consume(TokenType::LBRACE, "Expected '{' before function body");
    // جسم الدالة يبدأ سياق "حلقة"/"هدف" جديداً من الصفر: break/continue/achieve داخل دالة معرَّفة
    // نصياً داخل حلقة while أو goal خارجية لا يجب أن تُعتبر صالحة إلا إذا كانت هناك حلقة/goal أخرى
    // داخل الدالة نفسها.
    int savedLoopDepth = loopDepth;
    auto savedLS_ = std::move(loopStack); auto savedLB_ = std::move(labels); loopStack.clear(); labels.clear();
    int savedGoalDepth = goalDepth;
    loopDepth = 0;
    goalDepth = 0;
    auto body = block();
    loopDepth = savedLoopDepth; loopStack = std::move(savedLS_); labels = std::move(savedLB_);
    goalDepth = savedGoalDepth;
    auto fn = std::make_shared<FunctionStmt>();
    fn->name = name.lexeme;
    fn->params = params;
    fn->paramTypes = paramTypes;
    fn->returnType = returnType;
    fn->typeParams = fnTypeParams;
    fn->usesGenerics = !fnTypeParams.empty();
    fn->body = body;
    fn->line = name.line;
    rinApplyParamDefaults(*fn, paramDefaults, name.line);
    return fn;
}

// class Name [extends Base] { let field = expr; ... fun method(...) { ... } ... }
// struct Name { ... }  -> نفس الصياغة بالضبط (isStruct يفرّق بينهما دلالياً وقت التشغيل فقط).
StmtPtr Parser::classDeclaration(bool isStruct) {
    return classDeclarationEx(isStruct, ClassKind::Class, false, false);
}

// 'fun name(params)[: T] { body }'  أو، حين allowBodyless، 'fun name(params)[: T];' (توقيع بلا جسم:
// دالة abstract أو توقيع داخل interface). يُستدعى بعد استهلاك 'fun' (أو 'get'/'set').
std::shared_ptr<FunctionStmt> Parser::memberFunction(bool allowBodyless) {
    if (!allowBodyless) return std::dynamic_pointer_cast<FunctionStmt>(functionDeclaration());
    auto name = consume(TokenType::IDENT, "Expected method name after 'fun'");
    std::vector<TypeParam> mTypeParams;
    consume(TokenType::LPAREN, "Expected '(' after method name");
    std::vector<std::string> params;
    std::vector<std::string> paramTypes;
    if (!check(TokenType::RPAREN)) {
        do {
            params.push_back(consume(TokenType::IDENT, "Expected parameter name").lexeme);
            std::string paramType;
            if (match({TokenType::COLON})) paramType = typeExpr();
            paramTypes.push_back(paramType);
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RPAREN, "Expected ')' after parameters");
    std::string returnType;
    if (match({TokenType::COLON})) returnType = typeExpr();
    consume(TokenType::SEMICOLON, "Expected ';' after an abstract method signature (a signature has no body)");
    auto fn = std::make_shared<FunctionStmt>();
    fn->name = name.lexeme;
    fn->params = params;
    fn->paramTypes = paramTypes;
    fn->returnType = returnType;
    fn->typeParams = mTypeParams;
    fn->usesGenerics = !mTypeParams.empty();
    fn->body = std::make_shared<BlockStmt>();
    fn->isAbstract = true;
    fn->line = name.line;
    return fn;
}

// صيغة موسَّعة (Rin 1.0):
//   [abstract|final] class Name [extends Base] [implements A, B] [uses T1, T2] { ... }
//   interface Name [extends A, B] { fun sig(a, b); ... }
//   trait Name [uses T1] { let f = 1; fun m() { ... } ... }
// وداخل الجسم تسبق let/fun المعدِّلات: public private protected static abstract final override،
// ودوال الخصائص:  get name() { ... }   set name(v) { ... }
StmtPtr Parser::classDeclarationEx(bool isStruct, ClassKind kind, bool isAbstract, bool isFinal) {
    const char* what = kind == ClassKind::Interface ? "interface" : kind == ClassKind::Trait ? "trait"
                       : isStruct ? "struct" : "class";
    auto name = consume(TokenType::IDENT, std::string("Expected ") + what + " name after '" + what + "'");
    auto cls = std::make_shared<ClassStmt>();
    cls->name = name.lexeme;
    cls->isStruct = isStruct;
    cls->kind = kind;
    cls->isAbstract = isAbstract;
    cls->isFinal = isFinal;
    cls->line = name.line;
    cls->typeParams = typeParamsFor(name.lexeme);   // Generics: @container=Box + types T;

    auto readNameList = [&](std::vector<std::string>& out, const char* clause) {
        do {
            out.push_back(consume(TokenType::IDENT, std::string("Expected a name after '") + clause + "'").lexeme);
        } while (match({TokenType::COMMA}));
    };

    // عبارات الترويسة: extends / implements / uses — كلمات سياقية غير محجوزة (يجب أن يتبعها IDENT).
    while (check(TokenType::IDENT) && checkNext(TokenType::IDENT) &&
           (peek().lexeme == "extends" || peek().lexeme == "implements" || peek().lexeme == "uses")) {
        std::string clause = advance().lexeme;
        if (clause == "extends") {
            if (kind == ClassKind::Interface) {
                readNameList(cls->interfaces, "extends");          // interface A extends B, C
            } else if (kind == ClassKind::Trait) {
                throw errRich(diag::Code::E0013_InvalidExpression, previous(),
                              "a trait cannot use 'extends'", "traits are composed with 'uses', not inheritance",
                              "write `trait Name uses Other { ... }` instead", "'uses'");
            } else {
                cls->superclass = advance().lexeme;                 // class B extends A
            }
        } else if (clause == "implements") {
            if (kind != ClassKind::Class) {
                throw errRich(diag::Code::E0013_InvalidExpression, previous(),
                              std::string("'implements' is only valid on a class or struct, not on a ") + what,
                              "an interface extends other interfaces; a class implements them",
                              "use 'extends' for interfaces", "'extends'");
            }
            readNameList(cls->interfaces, "implements");
        } else { // uses
            if (kind == ClassKind::Interface) {
                throw errRich(diag::Code::E0013_InvalidExpression, previous(),
                              "an interface cannot use traits", "interfaces only declare signatures",
                              "move 'uses' to the implementing class", "'extends'");
            }
            readNameList(cls->traits, "uses");
        }
    }

    consume(TokenType::LBRACE, std::string("Expected '{' before ") + what + " body");
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        // ---- المعدِّلات ----
        std::string access;
        bool mStatic = false, mAbstract = false, mFinal = false, mOverride = false;
        int modCount = 0;
        Token modTok = peek();
        auto isModifierWord = [](const std::string& w) {
            return w == "public" || w == "private" || w == "protected" || w == "static" ||
                   w == "abstract" || w == "final" || w == "override";
        };
        while (check(TokenType::IDENT) && isModifierWord(peek().lexeme) && current + 1 < tokens.size() &&
               (tokens[current + 1].type == TokenType::LET || tokens[current + 1].type == TokenType::FUN ||
                tokens[current + 1].type == TokenType::IDENT)) {
            Token m = advance();
            modCount++;
            if (m.lexeme == "public" || m.lexeme == "private" || m.lexeme == "protected") {
                access = (m.lexeme == "public") ? std::string() : m.lexeme;
            } else if (m.lexeme == "static") mStatic = true;
            else if (m.lexeme == "abstract") mAbstract = true;
            else if (m.lexeme == "final") mFinal = true;
            else mOverride = true;
        }

        // ---- دوال الخصائص: get name() { } / set name(v) { } ----
        if (check(TokenType::IDENT) && (peek().lexeme == "get" || peek().lexeme == "set") &&
            checkNext(TokenType::IDENT) && current + 2 < tokens.size() &&
            tokens[current + 2].type == TokenType::LPAREN) {
            if (kind != ClassKind::Class && kind != ClassKind::Trait) {
                throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                              std::string("property accessors are not allowed inside a ") + what,
                              "'get'/'set' define computed properties with a body",
                              "move the accessor into a class or trait", "'fun'");
            }
            Token kw = advance();
            auto fn = memberFunction(mAbstract);
            fn->accessorKind = (kw.lexeme == "get") ? 1 : 2;
            if (fn->accessorKind == 1 && !fn->params.empty())
                throw errRich(diag::Code::E0013_InvalidExpression, kw, "a getter takes no parameters",
                              "`get " + fn->name + "()` is read as `obj." + fn->name + "`", "remove the parameters", "')'");
            if (fn->accessorKind == 2 && fn->params.size() != 1)
                throw errRich(diag::Code::E0013_InvalidExpression, kw, "a setter takes exactly one parameter",
                              "`set " + fn->name + "(v)` is called by `obj." + fn->name + " = v`", "declare one parameter", "')'");
            if (mStatic)
                throw errRich(diag::Code::E0013_InvalidExpression, modTok, "static properties are not supported",
                              "'get'/'set' work on instances", "use a `static fun` instead", "'fun'");
            fn->access = access; fn->isFinal = mFinal; fn->isOverride = mOverride; fn->isAbstract = mAbstract;
            cls->methods.push_back(fn);
            continue;
        }

        if (match({TokenType::FUN})) {
            bool bodyless = mAbstract || kind == ClassKind::Interface;
            auto fn = memberFunction(bodyless);
            fn->access = access; fn->isStatic = mStatic; fn->isFinal = mFinal; fn->isOverride = mOverride;
            if (kind == ClassKind::Interface) {
                if (modCount > 0 && (mStatic || mFinal || mOverride || !access.empty()))
                    throw errRich(diag::Code::E0013_InvalidExpression, modTok,
                                  "interface methods are always public abstract signatures",
                                  "an interface only lists the methods an implementing class must provide",
                                  "remove the modifiers", "'fun'");
                fn->isAbstract = true;
            } else if (mAbstract) {
                if (kind == ClassKind::Class && !isAbstract)
                    throw errRich(diag::Code::E0013_InvalidExpression, modTok,
                                  "abstract method `" + fn->name + "` declared in non-abstract class `" + cls->name + "`",
                                  "only an abstract class (or a trait) may declare abstract methods",
                                  "write `abstract class " + cls->name + " { ... }`", "'abstract class'");
                if (mStatic || mFinal)
                    throw errRich(diag::Code::E0013_InvalidExpression, modTok,
                                  "an abstract method cannot be static or final",
                                  "abstract methods exist to be overridden by subclasses", "remove the modifier", "'fun'");
                fn->isAbstract = true;
            }
            if (kind == ClassKind::Trait && mStatic)
                throw errRich(diag::Code::E0013_InvalidExpression, modTok, "static members are not supported inside a trait",
                              "a trait is mixed into instances", "declare the static member in the class itself", "'fun'");
            cls->methods.push_back(fn);
            continue;
        }
        if (match({TokenType::LET})) {
            if (kind == ClassKind::Interface)
                throw errRich(diag::Code::E0013_InvalidExpression, previous(), "an interface cannot declare fields",
                              "an interface is a contract of methods only",
                              "declare the field in the implementing class", "'fun'");
            if (mAbstract || mOverride)
                throw errRich(diag::Code::E0013_InvalidExpression, modTok, "'abstract'/'override' apply to methods, not fields",
                              "fields have no body to override", "remove the modifier", "'let'");
            if (kind == ClassKind::Trait && mStatic)
                throw errRich(diag::Code::E0013_InvalidExpression, modTok, "static members are not supported inside a trait",
                              "a trait is mixed into instances", "declare the static member in the class itself", "'let'");
            auto letStmt = std::dynamic_pointer_cast<LetStmt>(letDeclaration());
            if (!letStmt || letStmt->elseBlock)
                throw errRich(diag::Code::E0013_InvalidExpression, previous(),
                              "a class field takes exactly one plain `let name = value;`",
                              "destructuring patterns, several names in one `let`, and `let ... else` apply to code, not to field declarations",
                              "declare each field on its own line", "'let name = value;'");
            ClassFieldDecl fd;
            fd.name = letStmt->name;
            fd.initializer = letStmt->initializer;
            fd.typeName = letStmt->typeName;
            fd.access = access; fd.isStatic = mStatic; fd.isFinal = mFinal;
            cls->fields.push_back(std::move(fd));
            continue;
        }
        throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                      std::string("expected a field ('let') or method ('fun') inside ") + what + " body",
                      "only field declarations (`let name = value;`), method declarations "
                      "(`fun name(...) { ... }`) and property accessors (`get name() { ... }`) are allowed directly "
                      "inside a class/struct/trait body (modifiers: public private protected static abstract final override)",
                      "add 'let' before a field or 'fun' before a method",
                      "'let' or 'fun'");
    }
    consume(TokenType::RBRACE, std::string("Expected '}' after ") + what + " body");
    if (!cls->typeParams.empty())
        for (auto& m : cls->methods) m->usesGenerics = true;   // دوال الصنف العام تُنفَّذ بربط أنواع الكائن
    return cls;
}

// enum Name { CaseA, CaseB = expr, ... }
StmtPtr Parser::enumDeclaration() {
    auto name = consume(TokenType::IDENT, "Expected enum name after 'enum'");
    auto en = std::make_shared<EnumStmt>();
    en->name = name.lexeme;
    en->line = name.line;

    consume(TokenType::LBRACE, "Expected '{' before enum body");
    if (!check(TokenType::RBRACE)) {
        do {
            if (check(TokenType::RBRACE)) break; // يسمح بفاصلة زائدة قبل '}'
            auto caseTok = consume(TokenType::IDENT, "Expected enum case name");
            EnumCase c;
            c.name = caseTok.lexeme;
            c.line = caseTok.line;
            if (match({TokenType::EQUAL})) {
                c.value = expression();
            }
            en->cases.push_back(std::move(c));
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RBRACE, "Expected '}' after enum body");
    return en;
}

StmtPtr Parser::statement() {
    // print.log(...) / print.log.info/warn/error/debug(...) -> نظام Log منظَّم (انظر LogStmt في
    // rin_ast.h). يُفحَص قبل match({TokenType::PRINT}) العادي أدناه: PRINT '.' IDENT("log") هو
    // الشكل الوحيد الذي يُحوَّل لعبارة Log خاصة؛ أي 'print' أخرى (بلا '.' IDENT("log") تالياً
    // مباشرة) تبقى عبارة print العادية تماماً كما كانت، بلا أي تغيير في سلوكها.
    if (check(TokenType::PRINT) && checkNext(TokenType::DOT) &&
        current + 2 < tokens.size() && tokens[current + 2].type == TokenType::IDENT &&
        tokens[current + 2].lexeme == "log") {
        Token printTok = peek();
        advance(); // 'print'
        advance(); // '.'
        advance(); // 'log'
        return logStatement(printTok);
    }
    // print.image(...) -> صورة فعلية مُضمَّنة في الكونسول (انظر PrintImageStmt في rin_ast.h)، بنفس
    // أسلوب فحص print.log أعلاه بالضبط: PRINT '.' IDENT("image") هو الشكل الوحيد الذي يُحوَّل لعبارة
    // PrintImageStmt؛ أي 'print' أخرى تبقى كما كانت بلا أي تغيير.
    if (check(TokenType::PRINT) && checkNext(TokenType::DOT) &&
        current + 2 < tokens.size() && tokens[current + 2].type == TokenType::IDENT &&
        tokens[current + 2].lexeme == "image") {
        Token printTok = peek();
        advance(); // 'print'
        advance(); // '.'
        advance(); // 'image'
        return imageStatement(printTok);
    }
    // Key-condition forms (`=if=(c) stmt`, `=unless=(c) stmt`, `=while=(c) stmt`, `=all=(a, b) stmt`, ...).
    // All of them are syntax sugar over the existing IfStmt / WhileStmt nodes — see keyConditionStatement().
    {
        std::string keyTerm;
        if (atKeyCondition(current, keyTerm)) return keyConditionStatement();
        if (check(TokenType::EQUAL) && current + 3 < tokens.size() &&
            tokens[current + 2].type == TokenType::EQUAL && tokens[current + 3].type == TokenType::LPAREN &&
            tokens[current + 1].type != TokenType::STRING && tokens[current + 1].type != TokenType::NUMBER &&
            (tokens[current + 1].lexeme == "elif" || tokens[current + 1].lexeme == "elseif")) {
            throw errRich(diag::Code::E0012_MissingToken, tokens[current + 1],
                          "'=" + tokens[current + 1].lexeme + "=' has no key condition to continue",
                          "=elif= only continues the chain of a preceding =if= / =when= / =unless= statement",
                          "start the chain with `=if=(cond) { ... }`, or use `=if=` here instead of `=" + tokens[current + 1].lexeme + "=`");
        }
    }
    if (check(TokenType::IDENT) && !peek().lexeme.empty() && peek().lexeme[0] == '#') {
        if (auto hs = hashStatement()) return hs; // عائلة #: #do #done #ban #ignorance #swap
    }
    if (match({TokenType::PRINT})) return printStatement();
    if (match({TokenType::IF})) return ifStatement();
    if (match({TokenType::WHILE})) return whileStatement();
    if (match({TokenType::FOR})) return forStatement();
    if (match({TokenType::RETURN})) return returnStatement();
    if (match({TokenType::BREAK})) return breakStatement();
    if (match({TokenType::CONTINUE})) return continueStatement();
    if (check(TokenType::IDENT) && peek().lexeme == "try" && checkNext(TokenType::LBRACE)) {
        advance();
        auto st = std::make_shared<TryCatchStmt>();
        consume(TokenType::LBRACE, "Expected '{' after 'try'");
        st->tryBranch = block();
        const bool hasCatch = check(TokenType::IDENT) && peek().lexeme == "catch";
        const bool hasFinally0 = check(TokenType::IDENT) && peek().lexeme == "finally";
        if (!hasCatch && !hasFinally0)
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'catch' or 'finally' after 'try' block",
                          "a try block must be followed by a catch block, a finally block, or both",
                          "write `try { ... } catch (error) { ... }` or `try { ... } finally { ... }`");
        // ---- بنود catch (واحد أو أكثر): catch [(name)] [when (cond)] { ... } ----
        bool first = true;
        while (check(TokenType::IDENT) && peek().lexeme == "catch") {
            advance();
            CatchClause cc;
            if (match({TokenType::LPAREN})) {
                cc.name = consume(TokenType::IDENT, "Expected catch variable name").lexeme;
                consume(TokenType::RPAREN, "Expected ')' after catch variable");
            }
            if (check(TokenType::IDENT) && peek().lexeme == "when") {
                advance();
                if (cc.name.empty())
                    throw errRich(diag::Code::E0010_ParserError, previous(), "`catch when` needs a catch variable",
                                  "the `when (...)` guard reads the error through the catch variable",
                                  "write `catch (e) when (e.code == \"E0021\") { ... }`");
                consume(TokenType::LPAREN, "Expected '(' after 'when'");
                cc.guard = expression();
                consume(TokenType::RPAREN, "Expected ')' after catch guard");
            }
            consume(TokenType::LBRACE, "Expected '{' before catch body");
            g_catchStack.push_back(st.get());
            cc.body = block();
            g_catchStack.pop_back();
            if (first) { st->catchName = cc.name; st->catchGuard = cc.guard; st->catchBranch = cc.body; first = false; }
            else st->moreCatches.push_back(std::move(cc));
        }
        // try { T } catch { C } else { E } finally { F } — E تُنفَّذ إن اكتملت T دون خطأ (ولا return/break/continue)، خارج حماية catch.
        // اختزال بلا عقدة جديدة:  try { let ok=false; try { T; ok=true } catch { C }  if (ok) { E } } finally { F }
        std::shared_ptr<BlockStmt> tryElse;
        if (check(TokenType::ELSE)) {
            if (!hasCatch)
                throw errRich(diag::Code::E0013_InvalidExpression, peek(), "`else` after `try` needs a `catch` block",
                              "`try { } else { }` has no failure path to be the alternative of; `else` runs only when the try body finished without an error",
                              "write `try { ... } catch (e) { ... } else { ... }`", "'catch'");
            advance(); // else
            consume(TokenType::LBRACE, "Expected '{' after 'else' of a `try`");
            tryElse = block();
        }
        if (check(TokenType::IDENT) && peek().lexeme == "finally") {
            advance();
            consume(TokenType::LBRACE, "Expected '{' after 'finally'");
            st->finallyBranch = block();
        }
        if (tryElse) {
            const int ln = st->line ? st->line : previous().line;
            const std::string okName = "__try_ok" + std::to_string(++tryElseSeq);
            auto inner = std::make_shared<TryCatchStmt>();
            inner->line = ln;
            inner->tryBranch = st->tryBranch;
            inner->catchName = st->catchName; inner->catchGuard = st->catchGuard;
            inner->catchBranch = st->catchBranch; inner->moreCatches = st->moreCatches;
            auto tr = std::make_shared<LiteralExpr>(); tr->kind = LiteralExpr::Kind::BOOL; tr->boolean = true; tr->line = ln;
            auto setOk = std::make_shared<AssignExpr>(); setOk->name = okName; setOk->value = tr; setOk->line = ln;
            auto setOkStmt = std::make_shared<ExpressionStmt>(); setOkStmt->expr = setOk; setOkStmt->line = ln;
            auto newTry = std::make_shared<BlockStmt>();
            newTry->statements = inner->tryBranch->statements;
            newTry->statements.push_back(setOkStmt);
            inner->tryBranch = newTry;
            inner->needsInterp = true;
            auto fl = std::make_shared<LiteralExpr>(); fl->kind = LiteralExpr::Kind::BOOL; fl->boolean = false; fl->line = ln;
            auto decl = std::make_shared<LetStmt>(); decl->name = okName; decl->initializer = fl; decl->line = ln;
            auto okVar = std::make_shared<VariableExpr>(); okVar->name = okName; okVar->line = ln;
            auto runElse = std::make_shared<IfStmt>(); runElse->condition = okVar; runElse->thenBranch = tryElse; runElse->line = ln;
            auto body = std::make_shared<BlockStmt>();
            body->line = ln;
            body->statements = {decl, inner, runElse};
            if (st->finallyBranch) {
                auto outer = std::make_shared<TryCatchStmt>();
                outer->line = ln;
                outer->tryBranch = body;
                outer->finallyBranch = st->finallyBranch;
                outer->needsInterp = true;
                return outer;
            }
            return body;
        }
        if (st->catchGuard || !st->moreCatches.empty() || st->finallyBranch || !st->catchBranch)
            st->needsInterp = true;
        st->line = previous().line;
        return st;
    }
    // defer <stmt>;  /  defer { ... }  -- تنظيف مضمون عند مغادرة النطاق (انظر applyDefers).
    // 'defer' كلمة سياقية: لا تُعدّ عبارة defer إذا تبعها = أو ( أو . أو [ ... (أي اسم متغيّر/دالة عادي).
    if (check(TokenType::IDENT) && peek().lexeme == "defer" && current + 1 < tokens.size()) {
        const TokenType nt = tokens[current + 1].type;
        const bool plainName = nt == TokenType::EQUAL || nt == TokenType::LPAREN || nt == TokenType::DOT ||
                               nt == TokenType::LBRACKET || nt == TokenType::SEMICOLON || nt == TokenType::COMMA ||
                               nt == TokenType::RPAREN || nt == TokenType::RBRACE;
        if (!plainName) {
            Token t = advance();
            auto marker = std::make_shared<TryCatchStmt>();
            marker->fromDefer = true;
            marker->needsInterp = true;
            marker->line = t.line;
            auto fin = std::make_shared<BlockStmt>();
            fin->line = t.line;
            if (check(TokenType::LBRACE)) { advance(); fin = block(); }
            else fin->statements.push_back(statement());
            marker->finallyBranch = fin;
            return marker;
        }
    }
    // rethrow;  -- يعيد رمي الخطأ الذي يعالجه أقرب catch (يحفظ code/message/line الأصلية)
    if (check(TokenType::IDENT) && peek().lexeme == "rethrow" && checkNext(TokenType::SEMICOLON)) {
        Token t = advance();
        advance(); // ';'
        if (g_catchStack.empty())
            throw errRich(diag::Code::E0010_ParserError, t, "`rethrow` outside a catch block",
                          "`rethrow;` re-raises the error handled by the nearest enclosing catch",
                          "use it inside `catch (e) { ... }`, or use `throw value;` elsewhere");
        for (auto* c : g_catchStack) c->needsInterp = true;
        auto st = std::make_shared<ThrowStmt>();
        st->rethrow = true;
        st->line = t.line;
        return st;
    }
    if (check(TokenType::IDENT) && peek().lexeme == "throw") {
        Token t = advance();
        auto st = std::make_shared<ThrowStmt>();
        st->value = expression();
        ExprPtr guard = trailingGuard(); // throw err when (c);
        consume(TokenType::SEMICOLON, "Expected ';' after throw value");
        st->line = t.line;
        return guarded(st, guard);
    }
    if (match({TokenType::RINOPEN})) return rinopenStatement();
    if (check(TokenType::DOT) && checkNext(TokenType::IDENT) && current + 2 < tokens.size() && tokens[current + 1].lexeme == "object") return objectFieldStatement();
    if (check(TokenType::LBRACE)) {
        // `{a <=> b}` : تبديل بين قوسين (بلا `;` داخلية) — وإلا فهي كتلة عادية.
        { int depth = 0; bool swap = false, semi = false;
          for (size_t k = current + 1; k < tokens.size() && !semi; ++k) {
              TokenType t = tokens[k].type;
              if (t == TokenType::LPAREN || t == TokenType::LBRACKET || t == TokenType::LBRACE) depth++;
              else if (t == TokenType::RPAREN || t == TokenType::RBRACKET) depth--;
              else if (t == TokenType::RBRACE) { if (depth == 0) break; depth--; }
              else if (depth == 0 && t == TokenType::SEMICOLON) semi = true;
              else if (depth == 0 && t == TokenType::SWAP) swap = true;
              else if (t == TokenType::END_OF_FILE) break; }
          if (swap && !semi) {
              advance();
              auto st = std::make_shared<ExpressionStmt>(); st->expr = expression();
              consume(TokenType::RBRACE, "Expected '}' after swap `{a <=> b}`");
              match({TokenType::SEMICOLON});
              return st;
          } }
        advance(); return block();
    }
    return expressionStatement();
}

// print expr1, expr2, ... [sep=expr] [end=expr] [if=expr] [level=expr] [label=expr]
//       [repeat=expr] [pretty=expr] [upper=expr] [lower=expr] [width=expr] [align=expr];
// كل السمات اختيارية، بأي ترتيب بينها، كل واحدة مرة واحدة على الأكثر (تكرار نفس السمة خطأ صريح).
// ملاحظتان عن نوع التوكن:
//   - 'end' و'if' كلمتان محجوزتان في اللغة (TokenType::END / TokenType::IF)، فتحقّقهما هنا يكون
//     عبر نوع التوكن مباشرة، وليس عبر IDENT كبقية السمات (سلوك موروث من end، طُبِّق أيضاً على if).
//   - بقية السمات (sep/level/label/repeat/pretty/upper/lower/width/align) أسماء عادية غير محجوزة،
//     تُقرأ كـ IDENT ويُطابَق نصّها ضمن printAttrs أدناه، تماماً كسمات key=value الأخرى في اللغة.
StmtPtr Parser::rinopenStatement() {
    Token tok = previous();
    consume(TokenType::LPAREN, "Expected '(' after 'rinopen'");
    ExprPtr condition = expression();
    consume(TokenType::RPAREN, "Expected ')' after rinopen condition");
    consume(TokenType::LBRACE, "Expected '{' before rinopen body");
    const size_t bodyFrom = current;
    enterLoop();
    StmtPtr body = block();
    exitLoop();
    const std::string ici = implicitIBegin(body, bodyFrom, current, tok.line);
    auto st = std::make_shared<WhileStmt>();
    st->condition = condition;
    st->body = body;
    st->line = tok.line;
    return implicitIEnd(finishLoop(st), ici, tok.line);
}

StmtPtr Parser::objectFieldStatement() {
    consume(TokenType::DOT, "Expected '.' before '.object'");
    Token object = consume(TokenType::IDENT, "Expected 'object' after '.'");
    if (object.lexeme != "object")
        throw errRich(diag::Code::E0016_InvalidProperty, object,
                       "expected `.object=type` or `.object(\"id\")`",
                       "an object-field statement must start with the literal keyword `object` right "
                       "after the leading '.', either as `.object=type` (typed field) or "
                       "`.object(\"id\")` (object literal by id)",
                       "replace `" + object.lexeme + "` with `object`",
                       "the literal word `object`");
    // '.object("id") ... .end/object' -> شكل جديد بأسلوب استدعاء دوال (انظر ObjectLiteralStmt في
    // rin_ast.h)؛ يُميَّز عن الشكل القديم '.object=type' بالتوكن التالي مباشرة: '(' هنا مقابل '='.
    if (check(TokenType::LPAREN)) return objectLiteralStatement(object);
    consume(TokenType::EQUAL, "Expected '=' after '.object'");
    if (match({TokenType::TEXT})) return textDeclaration();
    if (check(TokenType::DOT) && checkNext(TokenType::IDENT) && current + 2 < tokens.size() && tokens[current + 1].lexeme == "object") return objectFieldStatement();
    if (match({TokenType::LET})) return letDeclaration();
    if (match({TokenType::FUN})) return functionDeclaration();
    throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                  "expected an object member type after `.object=` (`text`, `let`, or `fun`), or an id after `.object(`",
                  "after `.object=` the parser only recognizes three member forms: `text` (a text "
                  "field), `let` (a typed value field), or `fun` (a method) — nothing else is a valid "
                  "continuation here",
                  "pick one of `.object=text`, `.object=let`, or `.object=fun`, or switch to the "
                  "id-based form `.object(\"id\") ... .end/object` if you meant an object literal",
                  "`text`, `let`, or `fun`");
}

// .object("id")
//     field(value);      -> field:(value);  (typed، مطابق وظيفياً)     field();  (بلا وسيطة => nil)
//     container.();       -> اختياري: يربط الكائن بسجل عام قابل للوصول من أي مكان عبر نفس المعرّف
// .end/object
// يُستدعى بعد أن يكون objectFieldStatement() قد استهلك بالفعل '.' 'object' ورأى '(' التالية (لم
// تُستهلَك بعد). objectTok هو توكن 'object' نفسه (لتحديد سطر الفتح في رسائل الخطأ/consumeEndTag).
StmtPtr Parser::objectLiteralStatement(const Token& objectTok) {
    consume(TokenType::LPAREN, "Expected '(' after '.object'");
    Token idTok = consumeStaticText( "Expected a quoted id, e.g. .object(\"user01\")");
    consume(TokenType::RPAREN, "Expected ')' after the object id");
    auto stmt = std::make_shared<ObjectLiteralStmt>();
    stmt->id = idTok.lexeme;
    stmt->line = objectTok.line;
    FrameGuard frame(*this, openBraceIfSameLine(), objectTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        // container.();  -> يربط الكائن الحالي بسجل عام (لا يُضيف حقلاً باسم "container")
        if (check(TokenType::CONTAINER) && checkNext(TokenType::DOT) &&
            current + 2 < tokens.size() && tokens[current + 2].type == TokenType::LPAREN) {
            advance(); // 'container'
            advance(); // '.'
            advance(); // '('
            consume(TokenType::RPAREN, "Expected ')' after 'container.('");
            consume(TokenType::SEMICOLON, "Expected ';' after 'container.();'");
            stmt->linkToContainer = true;
            continue;
        }
        Token fieldTok = consume(TokenType::IDENT,
            "Expected a field call (e.g. `name(\"...\");`) or `container.();` inside `.object(...)`");
        ObjectFieldCall field;
        field.name = fieldTok.lexeme;
        field.line = fieldTok.line;
        if (match({TokenType::COLON})) field.typed = true; // field:(value);  -> شكل مُنمَّط اختياري
        consume(TokenType::LPAREN, "Expected '(' after field name '" + fieldTok.lexeme + "'");
        if (!check(TokenType::RPAREN)) field.value = expression();
        consume(TokenType::RPAREN, "Expected ')' after value for field '" + fieldTok.lexeme + "'");
        consume(TokenType::SEMICOLON, "Expected ';' after field '" + fieldTok.lexeme + "'");
        stmt->fields.push_back(std::move(field));
    }
    consumeEndTag("object", objectTok.line, stmt->id);
    return stmt;
}

// view.print/object(expr);  -> انظر ViewPrintObjectStmt في rin_ast.h
// يُستدعى بعد أن يكون المستدعي (declaration()) قد استهلك بالفعل 'view' '.' 'print'.
StmtPtr Parser::viewPrintObjectStatement() {
    Token tok = previous(); // 'print'
    consume(TokenType::SLASH, "Expected '/' after 'view.print'");
    Token objTok = consume(TokenType::IDENT, "Expected 'object' after 'view.print/'");
    if (objTok.lexeme != "object")
        throw errRich(diag::Code::E0016_InvalidProperty, objTok, "expected 'object' after 'view.print/'",
                       "`view.print/` only supports one form, `view.print/object(expr)`, which prints "
                       "an object literal's fields; the word right after the '/' must be the literal "
                       "`object`",
                       "replace `" + objTok.lexeme + "` with `object`", "the literal word `object`");
    consume(TokenType::LPAREN, "Expected '(' after 'view.print/object'");
    auto stmt = std::make_shared<ViewPrintObjectStmt>();
    stmt->target = expression();
    stmt->line = tok.line;
    consume(TokenType::RPAREN, "Expected ')' after 'view.print/object(...)'");
    consume(TokenType::SEMICOLON, "Expected ';' after 'view.print/object(...)' statement");
    return stmt;
}

StmtPtr Parser::printStatement() {
    Token tok = previous(); // 'print'
    auto stmt = std::make_shared<PrintStmt>();
    // ملاحظة مهمة: القيم المفصولة بفواصل تُقرأ عبر pipeline() (مستوى أسفل assignment() مباشرة في
    // ترتيب الأسبقية)، وليس عبر expression() الكاملة. السبب: expression() تسمح بتعبير إسناد كامل
    // (IDENT = value)، وبما أن كل سمات print (sep=/end=/level=/... إلخ) هي بالضبط بصيغة
    // "IDENT = value"، فلو استُخدمت expression() هنا لَقرأ الحلقة "sep=\"-\"" كتعبير إسناد كامل
    // ضمن قائمة القيم بدل تركه للحلقة اللاحقة التي تتعرّف على سمات print — فتُبتلع السمة بأكملها
    // كقيمة يُحاول تنفيذها وقت التشغيل (وتفشل: "Undefined variable 'sep'"), ولا تصل أبداً لتُفعَّل
    // كسمة فعلية. إسناد صريح كقيمة print ما زال ممكناً عبر أقواس: print (x = 5);
    static const std::unordered_set<std::string> printAttrs = {
        "sep", "level", "label", "repeat", "pretty", "upper", "lower", "width", "align",
        "bold", "italic", "underline", "strike", "dim", "reverse", "blink", "color", "bg",   // تنسيق الخط (docs/print-fonts.md)
        // مسافات/تنسيق/تعليم/تخطيط (docs/print-layout.md) — تُفكَّك إلى نداء __pfx
        "indent", "gap", "pad", "before", "after", "visible", "squeeze", "trim", "fmt", "case", "wrap", "cut",
        "mark", "hl", "hlwrap", "box", "title", "cols", "colgap", "page", "place",
        "leader", "justify", "inalign", "rule", "numbers", "beside", "table", "shadow", "cutat",
        "tabs", "dedent", "maxlines", "ends", "ruler", "hlcase", "focus", "tree", "bars", "diff",
        "article", "toc", "stats", "notes", "byline", "parindent", "excerpt", "newspaper", "quote", "heading"
    };
    static const char* layoutNames[50] = {"indent", "gap", "pad", "before", "after", "visible", "squeeze", "trim",
        "fmt", "case", "wrap", "cut", "mark", "hl", "hlwrap", "box", "title", "cols", "colgap", "page", "place",
        "leader", "justify", "inalign", "rule", "numbers", "beside", "table", "shadow", "cutat",
        "tabs", "dedent", "maxlines", "ends", "ruler", "hlcase", "focus", "tree", "bars", "diff",
        "article", "toc", "stats", "notes", "byline", "parindent", "excerpt", "newspaper", "quote", "heading"};
    std::unordered_map<std::string, ExprPtr> layoutArgs;
    // لهجة الاستدعاء (docs/print_dialects.md):  print(a, b, sep="-");  — بجانب اللهجة الكلاسيكية  print a, b sep="-";
    // نجرّب الاستدعاء أولاً: '(' [قيم وسمات key=value بفواصل] ')' ثم ';' أو سمة كلاسيكية. إن لم يتطابق الشكل
    // (مثل print (a + b) * 2;) نعيد المؤشّر ونقرأ بالطريقة الكلاسيكية بلا أي تغيير في السلوك القديم.
    bool callDialect = false;
    std::vector<std::pair<std::string, ExprPtr>> callAttrs;
    if (check(TokenType::LPAREN)) {
        const size_t saved = current;
        try {
            advance(); // '('
            std::vector<ExprPtr> items;
            std::vector<std::pair<std::string, ExprPtr>> attrs;
            std::unordered_set<std::string> seenCall;
            bool okShape = true;
            if (!check(TokenType::RPAREN)) {
                for (;;) {
                    std::string attr;
                    if (check(TokenType::END) && checkNext(TokenType::EQUAL)) attr = "end";
                    else if (check(TokenType::IF) && checkNext(TokenType::EQUAL)) attr = "if";
                    else if (check(TokenType::IDENT) && printAttrs.count(peek().lexeme) && checkNext(TokenType::EQUAL)) attr = peek().lexeme;
                    if (!attr.empty()) {
                        advance(); advance(); // اسم السمة و'='
                        if (seenCall.count(attr)) { okShape = false; break; }
                        seenCall.insert(attr);
                        attrs.push_back({attr, expression()});
                    } else {
                        items.push_back(pipelineElse());
                    }
                    if (!match({TokenType::COMMA})) break;
                    if (check(TokenType::RPAREN)) break; // فاصلة أخيرة مسموحة
                }
            }
            if (okShape && match({TokenType::RPAREN})) {
                bool attrNext = check(TokenType::END) || check(TokenType::IF) ||
                                (check(TokenType::IDENT) && printAttrs.count(peek().lexeme) && checkNext(TokenType::EQUAL));
                if (check(TokenType::SEMICOLON) || attrNext) {
                    callDialect = true;
                    stmt->exprs = std::move(items);
                    callAttrs = std::move(attrs);
                }
            }
        } catch (...) { callDialect = false; }
        if (!callDialect) current = saved;
    }
    if (!callDialect) {
        stmt->exprs.push_back(pipelineElse());
        while (match({TokenType::COMMA})) {
            stmt->exprs.push_back(pipelineElse());
        }
    }
    static const char* fxNames[9] = {"bold", "italic", "underline", "strike", "dim", "reverse", "blink", "color", "bg"};
    ExprPtr fxArgs[9];
    bool anyFx = false;
    std::unordered_set<std::string> seen;
    for (;;) {
        std::string attr;
        if (check(TokenType::END)) {
            attr = "end";
        } else if (check(TokenType::IF)) {
            attr = "if";
        } else if (check(TokenType::IDENT) && printAttrs.count(peek().lexeme)) {
            attr = peek().lexeme;
        } else {
            break;
        }
        advance(); // استهلاك توكن اسم السمة
        if (seen.count(attr)) {
            auto d = err(diag::Code::E0016_InvalidProperty, tok, "'print': `" + attr + "` attribute repeated");
            throw d;
        }
        seen.insert(attr);
        consume(TokenType::EQUAL, "Expected '=' after '" + attr + "' in print statement");
        ExprPtr value = expression();
        if (attr == "sep") stmt->sep = value;
        else if (attr == "end") stmt->end = value;
        else if (attr == "if") stmt->ifCond = value;
        else if (attr == "level") stmt->level = value;
        else if (attr == "label") stmt->label = value;
        else if (attr == "repeat") stmt->repeatN = value;
        else if (attr == "pretty") stmt->pretty = value;
        else if (attr == "upper") stmt->upper = value;
        else if (attr == "lower") stmt->lower = value;
        else if (attr == "width") stmt->width = value;
        else if (attr == "align") stmt->align = value;
        else { bool lay = false; for (int li = 0; li < 50; li++) if (attr == layoutNames[li]) { layoutArgs[attr] = value; lay = true; }
               if (!lay) for (int fi = 0; fi < 9; fi++) if (attr == fxNames[fi]) { fxArgs[fi] = value; anyFx = true; } }
    }
    if (anyFx) {   // تنسيق الخط: يُجمَّع في استدعاء واحد لـ __fxcode (يُطبَّق بعد upper/width/align، فلا يُفسد الحشو)
        auto call = std::make_shared<CallExpr>();
        call->callee = "__fxcode"; call->line = tok.line;
        for (int fi = 0; fi < 9; fi++) {
            if (fxArgs[fi]) call->args.push_back(fxArgs[fi]);
            else { auto nl = std::make_shared<LiteralExpr>(); nl->kind = LiteralExpr::Kind::NIL; nl->line = tok.line; call->args.push_back(nl); }
        }
        stmt->fx = call;
    }
    if (callDialect) {   // سمات داخل القوسين: print(a, b, sep="-", end="")
        for (auto& ca : callAttrs) {
            const std::string& attr = ca.first; ExprPtr value = ca.second;
            if (seen.count(attr)) throw err(diag::Code::E0016_InvalidProperty, tok, "'print': `" + attr + "` attribute repeated");
            seen.insert(attr);
            if (attr == "sep") stmt->sep = value;
            else if (attr == "end") stmt->end = value;
            else if (attr == "if") stmt->ifCond = value;
            else if (attr == "level") stmt->level = value;
            else if (attr == "label") stmt->label = value;
            else if (attr == "repeat") stmt->repeatN = value;
            else if (attr == "pretty") stmt->pretty = value;
            else if (attr == "upper") stmt->upper = value;
            else if (attr == "lower") stmt->lower = value;
            else if (attr == "width") stmt->width = value;
            else if (attr == "align") stmt->align = value;
            else { bool lay = false; for (int li = 0; li < 50; li++) if (attr == layoutNames[li]) { layoutArgs[attr] = value; lay = true; }
               if (!lay) for (int fi = 0; fi < 9; fi++) if (attr == fxNames[fi]) { fxArgs[fi] = value; anyFx = true; } }
        }
        if (anyFx) {
            auto call = std::make_shared<CallExpr>();
            call->callee = "__fxcode"; call->line = tok.line;
            for (int fi = 0; fi < 9; fi++) {
                if (fxArgs[fi]) call->args.push_back(fxArgs[fi]);
                else { auto nl = std::make_shared<LiteralExpr>(); nl->kind = LiteralExpr::Kind::NIL; nl->line = tok.line; call->args.push_back(nl); }
            }
            stmt->fx = call;
        }
    }
    if (!layoutArgs.empty()) {   // مسافات/تنسيق/تعليم/تخطيط: كل القيم + السمات ← نداء __pfx واحد (المفسّر وRinVM بلا تعديل)
        auto call = std::make_shared<CallExpr>();
        call->callee = "__pfx"; call->line = tok.line;
        auto nilLit = [&]() { auto nl = std::make_shared<LiteralExpr>(); nl->kind = LiteralExpr::Kind::NIL; nl->line = tok.line; return nl; };
        call->args.push_back(stmt->sep ? stmt->sep : nilLit());
        call->args.push_back(stmt->pretty ? stmt->pretty : nilLit());
        for (int li = 0; li < 50; li++) { auto it = layoutArgs.find(layoutNames[li]); call->args.push_back(it != layoutArgs.end() ? it->second : nilLit()); }
        for (auto& e : stmt->exprs) call->args.push_back(e);
        stmt->exprs.clear(); stmt->exprs.push_back(call);
        stmt->sep = nullptr; stmt->pretty = nullptr;
    }
    consume(TokenType::SEMICOLON, "Expected ';' after print statement");
    stmt->line = tok.line;
    return stmt;
}

// print.log(...) / print.log.info(...) / print.log.warn(...) / print.log.error(...) / print.log.debug(...);
// كل ما بين القوسين (رسائل + سمات) مفصول بفواصل، بأي ترتيب بينها:
//   print.log.info("Server started");
//   print.log.info("multi", "values", sep="-", label="AUTH");
// السمات الاختيارية المدعومة (كل واحدة مرة على الأكثر): sep=expr | if=expr | label=expr | source=expr.
// يُستدعى بعد أن يكون statement() قد استهلك بالفعل 'print' '.' 'log'. printTok هو توكن 'print'
// نفسه (لتحديد سطر بداية العبارة في stmt->line — أدقّ من سطر '(' التالية عند تعدّد الأسطر).
// ملاحظة مهمة (نفس ملاحظة printStatement() أعلاه بالضبط): كل عنصر بين القوسين إما رسالة (قيمة
// عادية تُقرأ عبر pipeline() لا expression() الكاملة، لنفس السبب: تجنّب ابتلاع "sep=..." كتعبير
// إسناد كامل) أو سمة key=value — نميّز بينهما بالنظر خطوتين للأمام: IDENT (أو 'if' المحجوزة) تليها
// '=' مباشرة تُعتبر سمة، وإلا فهي رسالة عادية.
StmtPtr Parser::logStatement(const Token& printTok) {
    auto stmt = std::make_shared<LogStmt>();
    stmt->level = "log"; // افتراضي: print.log(...) العام بلا مستوى مسبق
    static const std::unordered_set<std::string> logLevels = {"info", "warn", "error", "debug"};
    // print.log.info/warn/error/debug(...) : '.' IDENT(level) إضافية قبل '(' — اختيارية تماماً.
    if (check(TokenType::DOT) && checkNext(TokenType::IDENT) && logLevels.count(tokens[current + 1].lexeme)) {
        advance(); // '.'
        stmt->level = advance().lexeme; // IDENT(level)
    }
    consume(TokenType::LPAREN, "Expected '(' after 'print.log" + (stmt->level == "log" ? std::string() : ("." + stmt->level)) + "'");
    static const std::unordered_set<std::string> logAttrs = {"sep", "label", "source"};
    std::unordered_set<std::string> seenAttrs;
    if (!check(TokenType::RPAREN)) {
        for (;;) {
            std::string attr;
            if (check(TokenType::IF) && checkNext(TokenType::EQUAL)) {
                attr = "if"; // 'if' كلمة محجوزة (TokenType::IF)، تماماً كما في printStatement() أعلاه
            } else if (check(TokenType::IDENT) && logAttrs.count(peek().lexeme) && checkNext(TokenType::EQUAL)) {
                attr = peek().lexeme;
            }
            if (!attr.empty()) {
                advance(); // استهلاك توكن اسم السمة
                if (seenAttrs.count(attr)) {
                    throw errRich(diag::Code::E0016_InvalidProperty, printTok,
                                   "'print.log': `" + attr + "` attribute repeated",
                                   "each attribute (`sep`, `label`, `source`, `if`) may only be set "
                                   "once per `print.log(...)` call; the parser found `" + attr +
                                   "=` a second time in the same call",
                                   "remove the duplicate `" + attr + "=...` — keep only the first "
                                   "occurrence, or the last one if that's the value you actually want");
                }
                seenAttrs.insert(attr);
                advance(); // '='
                ExprPtr value = expression();
                if (attr == "sep") stmt->sep = value;
                else if (attr == "if") stmt->ifCond = value;
                else if (attr == "label") stmt->label = value;
                else if (attr == "source") stmt->source = value;
            } else {
                stmt->exprs.push_back(pipeline());
            }
            if (!match({TokenType::COMMA})) break;
        }
    }
    consume(TokenType::RPAREN, "Expected ')' after 'print.log' arguments");
    consume(TokenType::SEMICOLON, "Expected ';' after 'print.log' statement");
    stmt->line = printTok.line;
    return stmt;
}

// print.image(path [, caption=expr] [, width=expr] [, if=expr]);
// نفس أسلوب logStatement() أعلاه تماماً: عنصر موضعي واحد (مسار الصورة، إلزامي) مقروء عبر pipeline()
// (وليس expression()، لنفس سبب تجنّب ابتلاع "caption=..." كتعبير إسناد كامل)، بالإضافة لسمات
// key=value اختيارية بأي ترتيب، كل واحدة مرة على الأكثر. يُستدعى بعد أن يكون statement() قد استهلك
// بالفعل 'print' '.' 'image'.
StmtPtr Parser::imageStatement(const Token& printTok) {
    auto stmt = std::make_shared<PrintImageStmt>();
    consume(TokenType::LPAREN, "Expected '(' after 'print.image'");
    static const std::unordered_set<std::string> imgAttrs = {"caption", "width", "mode", "cols", "invert", "color"};
    ExprPtr tMode, tCols, tInvert, tColor;
    std::unordered_set<std::string> seenAttrs;
    bool havePath = false;
    if (!check(TokenType::RPAREN)) {
        for (;;) {
            std::string attr;
            if (check(TokenType::IF) && checkNext(TokenType::EQUAL)) {
                attr = "if"; // 'if' كلمة محجوزة (TokenType::IF)، تماماً كما في logStatement() أعلاه
            } else if (check(TokenType::IDENT) && imgAttrs.count(peek().lexeme) && checkNext(TokenType::EQUAL)) {
                attr = peek().lexeme;
            }
            if (!attr.empty()) {
                advance(); // استهلاك توكن اسم السمة
                if (seenAttrs.count(attr)) {
                    throw errRich(diag::Code::E0016_InvalidProperty, printTok,
                                   "'print.image': `" + attr + "` attribute repeated",
                                   "each attribute (`caption`, `width`, `if`) may only be set once "
                                   "per `print.image(...)` call; the parser found `" + attr +
                                   "=` a second time in the same call",
                                   "remove the duplicate `" + attr + "=...` — keep only the first "
                                   "occurrence, or the last one if that's the value you actually want");
                }
                seenAttrs.insert(attr);
                advance(); // '='
                ExprPtr value = expression();
                if (attr == "if") stmt->ifCond = value;
                else if (attr == "caption") stmt->caption = value;
                else if (attr == "width") stmt->width = value;
                else if (attr == "mode") tMode = value;
                else if (attr == "cols") tCols = value;
                else if (attr == "invert") tInvert = value;
                else if (attr == "color") tColor = value;
            } else {
                if (havePath) {
                    throw errRich(diag::Code::E0016_InvalidProperty, printTok,
                                   "'print.image': only one image path is allowed per call",
                                   "`print.image(...)` takes exactly one positional value (the image "
                                   "path) — a second bare value was found where an attribute "
                                   "(`caption=`/`width=`/`if=`) or ')' was expected",
                                   "remove the extra value, or move it into `caption=\"...\"` if you "
                                   "meant it as a label for the image");
                }
                stmt->path = pipeline();
                havePath = true;
            }
            if (!match({TokenType::COMMA})) break;
        }
    }
    if (!havePath) {
        throw errRich(diag::Code::E0012_MissingToken, printTok,
                       "'print.image' requires an image path",
                       "the image file to display is mandatory — there is nothing to print without it",
                       "call it as `print.image(\"path/to/file.png\")`, optionally with "
                       "`caption=\"...\"` and/or `width=...`");
    }
    consume(TokenType::RPAREN, "Expected ')' after 'print.image' arguments");
    consume(TokenType::SEMICOLON, "Expected ';' after 'print.image' statement");
    stmt->line = printTok.line;
    if (tMode || tCols || tInvert || tColor) {
        // طباعة الصورة كنص في الطرفية (docs/print-image-terminal.md): تُفكَّك إلى print عادي لنداء imageText —
        // فتعمل على المفسّر وRinVM بلا عقدة جديدة. التعليق (caption) يُطبع في سطر تحتها.
        auto nilLit = [&]() { auto l = std::make_shared<LiteralExpr>(); l->kind = LiteralExpr::Kind::NIL; l->line = printTok.line; return ExprPtr(l); };
        auto call = std::make_shared<CallExpr>();
        call->callee = "imageText"; call->line = printTok.line;
        call->args = {stmt->path, tCols ? tCols : nilLit(), tMode ? tMode : nilLit(), tInvert ? tInvert : nilLit(), tColor ? tColor : nilLit()};
        auto ps = std::make_shared<PrintStmt>();
        ps->line = printTok.line;
        ps->exprs.push_back(call);
        if (stmt->caption) {
            ps->exprs.push_back(stmt->caption);
            auto nl = std::make_shared<LiteralExpr>(); nl->kind = LiteralExpr::Kind::STRING; nl->str = "\n"; nl->line = printTok.line;
            ps->sep = nl;
        }
        ps->ifCond = stmt->ifCond;
        return ps;
    }
    return stmt;
}


// ============================================================================
// Trailing guards: `<statement> when (c);` / `unless (c);` / `if (c);`
// Applies to return / break / continue / achieve / throw. Pure sugar: the statement is wrapped in an IfStmt.
//     break when (i > 10);        ==>  if (i > 10) { break; }
//     return x unless (empty(x)); ==>  if (!empty(x)) { return x; }
// `when` / `unless` must be followed by '(' ; after `return` they only count as a guard when a value precedes
// them, so `return when(x);` keeps its old meaning (a call to `when`).
// ============================================================================
ExprPtr Parser::trailingGuard() {
    bool isIf = check(TokenType::IF);
    bool isWhen = check(TokenType::IDENT) && (peek().lexeme == "when" || peek().lexeme == "unless") && checkNext(TokenType::LPAREN);
    if (!isIf && !isWhen) return nullptr;
    Token kw = advance();
    consume(TokenType::LPAREN, "Expected '(' after '" + kw.lexeme + "' guard");
    auto cond = expression();
    consume(TokenType::RPAREN, "Expected ')' after guard condition");
    if (kw.lexeme == "unless") {
        auto neg = std::make_shared<UnaryExpr>();
        neg->op = TokenType::BANG; neg->right = cond; neg->line = cond->line;
        return neg;
    }
    return cond;
}

StmtPtr Parser::guarded(StmtPtr inner, ExprPtr guard) {
    if (!guard) return inner;
    auto st = std::make_shared<IfStmt>();
    st->condition = guard;
    st->thenBranch = inner;
    st->line = inner ? inner->line : guard->line;
    return st;
}

// ============================================================================
// Key conditions: `=term=(...) statement` — compact condition forms (docs/key_terms_and_builtins.md)
//
//   branch  : =if= =when=                  if (c)
//             =unless= =ifnot=             if (!c)
//             =elif= =elseif=              continuation of a key-condition chain (else if (c))
//   loops   : =while=                      while (c)
//             =until=                      while (!c)
//   multi   : =all=(a, b, ...)             a and b and ...      (short-circuit)
//             =any=(a, b, ...)             a or b or ...        (short-circuit)
//             =none=(a, b, ...)            !(a or b or ...)
//   value   : =nil=(x)  =notnil=(x)        x == nil / x != nil
//             =empty=(x)  =present=(x)     empty(x) / present(x)
//
// Every branch form accepts an optional tail: `else stmt`, `=else= stmt`, or `=elif=(c) stmt ...`.
// Nothing here touches the lexer keyword table: a statement can never legally start with '=',
// so the leading `= word =` shape is unambiguous.
// ============================================================================
static bool isKeyConditionTerm(const std::string& t, bool& startsStatement) {
    static const char* starters[] = {"if", "when", "unless", "ifnot", "while", "until",
                                     "all", "any", "none", "nil", "notnil", "empty", "present"};
    static const char* continuers[] = {"elif", "elseif"};
    for (const char* x : starters) if (t == x) { startsStatement = true; return true; }
    for (const char* x : continuers) if (t == x) { startsStatement = false; return true; }
    return false;
}

bool Parser::atKeyCondition(size_t at, std::string& term) const {
    if (at + 3 >= tokens.size()) return false;
    if (tokens[at].type != TokenType::EQUAL || tokens[at + 2].type != TokenType::EQUAL) return false;
    TokenType mid = tokens[at + 1].type;
    if (mid == TokenType::STRING || mid == TokenType::NUMBER) return false; // '= "if" =' is not a key term
    bool starts = false;
    if (!isKeyConditionTerm(tokens[at + 1].lexeme, starts)) return false;
    if (tokens[at + 3].type != TokenType::LPAREN) return false;
    term = tokens[at + 1].lexeme;
    return starts; // =elif= alone is only valid as a continuation (handled inside keyConditionStatement)
}

StmtPtr Parser::keyConditionStatement(bool asElseIf) {
    advance(); // =
    std::string term = advance().lexeme;
    if (asElseIf) term = "if"; // =elif= / =elseif= behave exactly like =if= (and chain further)
    advance(); // =
    const int line = previous().line;
    consume(TokenType::LPAREN, "Expected '(' after key condition '=" + term + "='");

    auto makeNot = [&](ExprPtr e) -> ExprPtr {
        auto neg = std::make_shared<UnaryExpr>();
        neg->op = TokenType::BANG; neg->right = e; neg->line = e->line;
        return neg;
    };
    auto makeCall = [&](const std::string& fn, ExprPtr arg) -> ExprPtr {
        auto call = std::make_shared<CallExpr>();
        call->callee = fn; call->args.push_back(arg); call->line = arg->line;
        return call;
    };
    auto makeNilCmp = [&](ExprPtr e, TokenType op) -> ExprPtr {
        auto lit = std::make_shared<LiteralExpr>();
        lit->kind = LiteralExpr::Kind::NIL; lit->line = e->line;
        auto b = std::make_shared<BinaryExpr>();
        b->left = e; b->op = op; b->right = lit; b->line = e->line;
        return b;
    };

    ExprPtr condition;
    if (term == "all" || term == "any" || term == "none") {
        std::vector<ExprPtr> parts;
        do { parts.push_back(expression()); } while (match({TokenType::COMMA}));
        consume(TokenType::RPAREN, "Expected ')' after key condition");
        condition = parts[0];
        for (size_t i = 1; i < parts.size(); ++i) {
            auto l = std::make_shared<LogicalExpr>();
            l->left = condition; l->right = parts[i];
            l->op = (term == "all") ? TokenType::AND : TokenType::OR;
            l->line = parts[i]->line;
            condition = l;
        }
        if (term == "none") condition = makeNot(condition);
    } else {
        condition = expression();
        consume(TokenType::RPAREN, "Expected ')' after key condition");
        if (term == "unless" || term == "ifnot" || term == "until") condition = makeNot(condition);
        else if (term == "nil")     condition = makeNilCmp(condition, TokenType::EQUAL_EQUAL);
        else if (term == "notnil")  condition = makeNilCmp(condition, TokenType::BANG_EQUAL);
        else if (term == "empty")   condition = makeCall("empty", condition);
        else if (term == "present") condition = makeCall("present", condition);
    }

    // ---- loops ----
    if (term == "while" || term == "until") {
        const size_t bodyFrom = current;
        enterLoop();
        StmtPtr body = statement();
        exitLoop();
        const std::string ici = implicitIBegin(body, bodyFrom, current, line);
        auto w = std::make_shared<WhileStmt>();
        w->condition = condition;
        w->body = body;
        attachDoneBlock(w->doneBlock);
        w->line = line;
        return implicitIEnd(finishLoop(w), ici, line);
    }

    // ---- branches ----
    auto thenBranch = thenStatement();
    StmtPtr elseBranch = nullptr;
    if (check(TokenType::ELSE)) {
        advance();
        elseBranch = elseBranchStatement();
    } else if (check(TokenType::EQUAL) && current + 3 < tokens.size() &&
               tokens[current + 1].lexeme == "else" && tokens[current + 2].type == TokenType::EQUAL) {
        advance(); advance(); advance(); // = else =
        elseBranch = statement();
    } else if (check(TokenType::EQUAL) && current + 3 < tokens.size() &&
               tokens[current + 2].type == TokenType::EQUAL && tokens[current + 3].type == TokenType::LPAREN &&
               tokens[current + 1].type != TokenType::STRING && tokens[current + 1].type != TokenType::NUMBER &&
               (tokens[current + 1].lexeme == "elif" || tokens[current + 1].lexeme == "elseif")) {
        // =elif=(c) stmt ... : the rest of the chain becomes the else-branch (nested IfStmt)
        elseBranch = keyConditionStatement(true);
    }
    auto st = std::make_shared<IfStmt>();
    st->condition = condition;
    st->thenBranch = thenBranch;
    st->elseBranch = elseBranch;
    st->line = thenBranch ? thenBranch->line : line;
    return st;
}

StmtPtr Parser::ifStatement() {
    consume(TokenType::LPAREN, "Expected '(' after 'if'");
    auto condition = expression();
    consume(TokenType::RPAREN, "Expected ')' after if condition");
    StmtPtr thenBranch = thenStatement();
    StmtPtr elseBranch = nullptr;
    if (match({TokenType::ELSE})) elseBranch = elseBranchStatement();
    auto stmt = std::make_shared<IfStmt>();
    stmt->condition = condition;
    stmt->thenBranch = thenBranch;
    stmt->elseBranch = elseBranch;
    return stmt;
}

// الفرع الأول لـ if: إن لم يبدأ بـ '{' فهو «مجرَّد» ⇒ else التالية تخصّ الـ if لا حلقة بداخله (انظر attachDoneBlock).
StmtPtr Parser::thenStatement() {
    const bool saved = bareIfThen;
    bareIfThen = !check(TokenType::LBRACE);
    StmtPtr st = statement();
    bareIfThen = saved;
    return st;
}

// بعد else: `else when (c) S [else ...]` و`else unless (c) S [else ...]` = else if بحارس مقروء (سلسلة مسطّحة).
StmtPtr Parser::elseBranchStatement() {
    if (check(TokenType::IDENT) && (peek().lexeme == "when" || peek().lexeme == "unless") && checkNext(TokenType::LPAREN)) {
        Token kw = advance();
        consume(TokenType::LPAREN, "Expected '(' after 'else " + kw.lexeme + "'");
        auto cond = expression();
        consume(TokenType::RPAREN, "Expected ')' after 'else " + kw.lexeme + "' condition");
        if (kw.lexeme == "unless") {
            auto neg = std::make_shared<UnaryExpr>();
            neg->op = TokenType::BANG; neg->right = cond; neg->line = cond->line;
            cond = neg;
        }
        auto st = std::make_shared<IfStmt>();
        st->condition = cond;
        st->thenBranch = thenStatement();
        st->line = kw.line;
        if (match({TokenType::ELSE})) st->elseBranch = elseBranchStatement();
        else if (check(TokenType::IDENT) && peek().lexeme == "otherwise") { advance(); st->elseBranch = elseBranchStatement(); }
        return st;
    }
    return statement();
}

// when (condition) thenBranch ['otherwise' elseBranch] -> مطابقة تماماً لـ if/else، انظر التعليق
// أعلى موقع الاستدعاء في declaration() وdocs/control-flow.md §1.1. 'otherwise' كلمة سياقية غير
// محجوزة أيضاً (بنفس أسلوب 'else' لكن غير محجوزة عالمياً)، فلا تتعارض مع استخدامها اسم متغيّر عادي.
StmtPtr Parser::whenStatement() {
    consume(TokenType::LPAREN, "Expected '(' after 'when'");
    auto condition = expression();
    consume(TokenType::RPAREN, "Expected ')' after 'when' condition");
    auto thenBranch = thenStatement();
    StmtPtr elseBranch = nullptr;
    // otherwise / else (مترادفتان بعد when) وتدعمان السلسلة: otherwise when (c) {...} otherwise unless (c) {...}
    if (check(TokenType::IDENT) && peek().lexeme == "otherwise") {
        advance(); // 'otherwise'
        elseBranch = elseBranchStatement();
    } else if (check(TokenType::ELSE)) {
        advance(); // 'else'
        elseBranch = elseBranchStatement();
    }
    auto stmt = std::make_shared<IfStmt>();
    stmt->condition = condition;
    stmt->thenBranch = thenBranch;
    stmt->elseBranch = elseBranch;
    return stmt;
}

StmtPtr Parser::whileStatement() {
    consume(TokenType::LPAREN, "Expected '(' after 'while'");
    auto condition = expression();
    consume(TokenType::RPAREN, "Expected ')' after while condition");
    ExprPtr lim = limitClause();
    const size_t bodyFrom = current;
    enterLoop();
    StmtPtr body = statement();
    exitLoop();
    const std::string ici = implicitIBegin(body, bodyFrom, current, condition ? condition->line : 0);
    auto stmt = std::make_shared<WhileStmt>();
    stmt->condition = condition;
    stmt->body = body;
    attachDoneBlock(stmt->doneBlock);
    return implicitIEnd(finishLoop(stmt, lim), ici, stmt->line);
}

// for (initializer; condition; increment) body
// الأجزاء الثلاثة اختيارية تماماً كما في C:
//   - initializer: 'let x = ...;' أو 'x = ...;' (عبارة تعبير) أو فارغة (';' فقط)
//   - condition: تعبير منطقي؛ إن غاب يُعتبر true دائماً
//   - increment: تعبير عادي (يُنفَّذ بعد كل تكرار، حتى بعد continue)؛ اختياري
// desugaring داخلياً: نبني ForStmt مستقلة (بدل تحويلها فوراً إلى WhileStmt) حتى يبقى initializer
// محصوراً ضمن بيئة (Environment) خاصة بالحلقة كلها، تماماً كسلوك for القياسي في اللغات المشابهة.
// for (let x in xs) MODS { }  ⇒  each x in xs MODS { }  — توحيد: كل مُعدِّلات each (where/skip/take/until/reversed/sorted/unique/
// flat/chain/by/window/every/zip/pairs/from/cross/limit) تعمل على صيغة for بأقواس أيضاً، بإعادة كتابة التوكنات قبل التحليل.
void Parser::rewriteParenForIn() {
    if (!check(TokenType::LPAREN) || current + 3 >= tokens.size() || tokens[current + 1].type != TokenType::LET) return;
    size_t i = current + 2;
    if (tokens[i].type == TokenType::IDENT) i += 1;
    else if (tokens[i].type == TokenType::LBRACKET || tokens[i].type == TokenType::LBRACE) {
        int d = 0;
        for (; i < tokens.size(); ++i) {
            if (tokens[i].type == TokenType::LBRACKET || tokens[i].type == TokenType::LBRACE) d++;
            else if ((tokens[i].type == TokenType::RBRACKET || tokens[i].type == TokenType::RBRACE) && --d == 0) { ++i; break; }
        }
    } else return;
    if (i >= tokens.size() || !(tokens[i].type == TokenType::IDENT && tokens[i].lexeme == "in")) return;
    int d = 0; size_t rp = current;
    for (; rp < tokens.size(); ++rp) {
        if (tokens[rp].type == TokenType::LPAREN) d++;
        else if (tokens[rp].type == TokenType::RPAREN && --d == 0) break;
    }
    if (rp + 1 >= tokens.size() || tokens[rp].type != TokenType::RPAREN || tokens[rp + 1].type != TokenType::IDENT) return;
    static const std::set<std::string> mods = {"where", "skip", "take", "until", "reversed", "sorted", "unique", "flat", "chain",
                                               "by", "window", "every", "zip", "pairs", "from", "cross", "limit", "tail", "cycle"};
    if (!mods.count(tokens[rp + 1].lexeme)) return;
    const TokenType nx = rp + 2 < tokens.size() ? tokens[rp + 2].type : TokenType::END_OF_FILE;
    if (nx == TokenType::EQUAL || nx == TokenType::DOT) return;           // عبارة جسم باسم كهذا، لا مُعدِّل
    for (size_t j = rp + 1; j < tokens.size(); ++j) {                      // يجب أن تأتي '{' قبل أي ';'
        if (tokens[j].type == TokenType::LBRACE) break;
        if (tokens[j].type == TokenType::SEMICOLON || tokens[j].type == TokenType::END_OF_FILE) return;
    }
    tokens.erase(tokens.begin() + rp);            // ')'
    tokens.erase(tokens.begin() + current + 1);   // 'let'
    tokens.erase(tokens.begin() + current);       // '('
}

StmtPtr Parser::forStatement() {
    Token forTok = previous(); // 'for'
    rewriteParenForIn();
    if (!check(TokenType::LPAREN) && atEachForm(current - 1, true)) { // for x in xs { }  — صياغة بلا أقواس = each
        EachHdr h = parseEachHdr();
        ExprPtr lim = limitClause();
        const size_t bodyFrom = current;
        enterLoop();
        auto body = statement();
        exitLoop();
        return buildEachImplicit(h, body, forTok.line, lim, bodyFrom, current);
    }
    // Rin For+: for let i = 0; i < n; i++ { ... }  — C-style بلا أقواس (الجسم كتلة { })
    const size_t scanFrom = current;
    bool parenless = false;
    if (!check(TokenType::LPAREN)) {
        if (check(TokenType::SEMICOLON)) parenless = true;
        else if (check(TokenType::LET) && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::IDENT &&
                 (tokens[current + 2].type == TokenType::EQUAL || tokens[current + 2].type == TokenType::COMMA || tokens[current + 2].type == TokenType::COLON)) parenless = true;
        else if (check(TokenType::IDENT) && checkNext(TokenType::EQUAL)) parenless = true;
    }
    if (!parenless) consume(TokenType::LPAREN, "Expected '(' after 'for'");

    // for (let NAME in iterable) { body } -> ForInStmt (انظر rin_ast.h). يجب فحصه *قبل* مسار
    // C-style أدناه: 'let' + IDENT + IDENT("in") تحديداً (نظرة ثلاث خطوات للأمام) يُميِّزه عن
    // `for (let i = 0; ...)` العادية بلا أي غموض -- 'in' كلمة سياقية غير محجوزة (بنفس أسلوب
    // extends/try/catch أعلاه)، فاستخدامها اسم متغيّر عادي في أي سياق آخر يبقى يعمل بلا تغيير.
    // let+: for (let [k, v] in pairs) / for (let {name} in rows) — نمط تفكيك لكل عنصر. إن لم يتبع النمطَ
    // 'in' (مثلاً `for (let [a, b] = pair; ...)`) نرجع إلى مسار C-style العادي.
    if (check(TokenType::LET) && current + 1 < tokens.size() &&
        (tokens[current + 1].type == TokenType::LBRACKET || tokens[current + 1].type == TokenType::LBRACE)) {
        size_t save = current;
        Token letTok = advance(); // 'let'
        LetPattern pat = letPattern();
        if (check(TokenType::IDENT) && peek().lexeme == "in") {
            advance(); // 'in'
            checkPatternDuplicates(pat, letTok);
            auto iterable = maybeHashRange(expression());
            consume(TokenType::RPAREN, "Expected ')' after 'for...in' iterable");
            ExprPtr lim = limitClause();
            const size_t bodyFrom = current;
            enterLoop();
            StmtPtr body = statement();
            exitLoop();
            const std::string ici = implicitIBegin(body, bodyFrom, current, forTok.line);
            auto stmt = std::make_shared<ForInStmt>();
            stmt->pattern = std::make_shared<LetPattern>(std::move(pat));
            stmt->iterable = iterable;
            stmt->body = body;
            stmt->line = forTok.line;
            attachDoneBlock(stmt->doneBlock);
            return implicitIEnd(finishLoop(stmt, lim), ici, forTok.line);
        }
        current = save;
    }
    if (check(TokenType::LET) && current + 2 < tokens.size() &&
        tokens[current + 1].type == TokenType::IDENT &&
        tokens[current + 2].type == TokenType::IDENT && tokens[current + 2].lexeme == "in") {
        advance(); // 'let'
        Token nameTok = advance(); // NAME
        advance(); // 'in'
        auto iterable = maybeHashRange(expression());
        consume(TokenType::RPAREN, "Expected ')' after 'for...in' iterable");
        ExprPtr lim = limitClause();
        const size_t bodyFrom = current;
        enterLoop();
        StmtPtr body = statement();
        exitLoop();
        const std::string ici = (nameTok.lexeme == "i") ? std::string() : implicitIBegin(body, bodyFrom, current, forTok.line);
        auto stmt = std::make_shared<ForInStmt>();
        stmt->varName = nameTok.lexeme;
        stmt->iterable = iterable;
        stmt->body = body;
        stmt->line = forTok.line;
        attachDoneBlock(stmt->doneBlock);
        return implicitIEnd(finishLoop(stmt, lim), ici, forTok.line);
    }

    StmtPtr initializer = nullptr;
    if (match({TokenType::SEMICOLON})) {
        initializer = nullptr; // for (;;) -> لا مُهيّئ
    } else if (match({TokenType::LET})) {
        initializer = letDeclaration(); // letDeclaration() يستهلك ';' بنفسه
    } else {
        initializer = expressionStatement(); // يستهلك ';' بنفسه أيضاً
    }

    ExprPtr condition = nullptr;
    if (!check(TokenType::SEMICOLON)) condition = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after 'for' loop condition");

    ExprPtr increment = nullptr;
    if (!check(TokenType::RPAREN) && !(parenless && check(TokenType::LBRACE))) {
        increment = expression();
        if (check(TokenType::COMMA)) { // for (...; ...; i++, j--)  — عدّة خطوات تزايد تُنفَّذ بالترتيب
            auto many = std::make_shared<ArrayExpr>(); many->line = forTok.line;
            many->elements.push_back(increment);
            while (match({TokenType::COMMA})) many->elements.push_back(expression());
            increment = many;
        }
    }
    if (!parenless) consume(TokenType::RPAREN, "Expected ')' after 'for' clauses");

    ExprPtr lim = limitClause();
    const size_t bodyFrom = current;
    enterLoop();
    StmtPtr body = statement();
    exitLoop();
    const std::string ici = implicitIBegin(body, bodyFrom, current, forTok.line);

    auto stmt = std::make_shared<ForStmt>();
    stmt->initializer = initializer;
    stmt->condition = condition;
    stmt->increment = increment;
    stmt->body = body;
    stmt->line = forTok.line;
    stmt->freshIterScope = tokensMayCapture(scanFrom, current); // بلا closures => مسار سريع في المفسّر
    attachDoneBlock(stmt->doneBlock);
    return implicitIEnd(finishLoop(stmt, lim), ici, forTok.line);
}

// plus.condition (condition) { trueBranch } / { falseBranch }
// كلتا الكتلتين إلزاميتان (بخلاف else الاختيارية في if) — إن غابت إحداهما فهو خطأ نحوي صريح.
// يُستدعى بعد أن يكون declaration() قد استهلك بالفعل 'plus' '.' 'condition'.
StmtPtr Parser::plusConditionStatement() {
    Token tok = previous(); // آخر توكن مُستهلَك ('condition')
    consume(TokenType::LPAREN, "Expected '(' after 'plus.condition'");
    auto condition = expression();
    consume(TokenType::RPAREN, "Expected ')' after 'plus.condition' condition");

    consume(TokenType::LBRACE, "Expected '{' to start 'plus.condition' true-branch");
    auto trueBranch = block(); // يستهلك '}' المطابقة بنفسه

    consume(TokenType::SLASH, "Expected '/' between 'plus.condition' true-branch and false-branch");

    consume(TokenType::LBRACE, "Expected '{' to start 'plus.condition' false-branch");
    auto falseBranch = block();

    auto stmt = std::make_shared<PlusConditionStmt>();
    stmt->condition = condition;
    stmt->trueBranch = trueBranch;
    stmt->falseBranch = falseBranch;
    stmt->line = tok.line;
    return stmt;
}

// ============================================================================
// عائلة # — انظر docs/hash-family.md
// ============================================================================

// #done { ... } اختيارية بعد while/for/for-in/#do: تُنفَّذ إن انتهت الحلقة طبيعياً (دون break/#done;).
void Parser::attachDoneBlock(StmtPtr& done) {
    if (check(TokenType::IDENT) && (peek().lexeme == "#done" || peek().lexeme == "nobreak") && checkNext(TokenType::LBRACE)) {
        advance(); // #done / nobreak (بديل مقروء، مثل else في for..else بلغة Python)
        advance(); // {
        done = block();
        return;
    }
    // else { ... } بعد حلقة = نفس nobreak (for..else في Python). لا تُفعَّل إن كانت الحلقة هي الفرع المجرَّد (بلا أقواس)
    // لـ if، كي لا تُسرَق else من الـ if (else المعلّقة): `if (a) while (c) { } else { }` تبقى else لـ if كما كانت.
    if (check(TokenType::ELSE) && !bareIfThen && checkNext(TokenType::LBRACE)) {
        advance(); // else
        advance(); // {
        done = block();
    }
}

// A #to B [step C] داخل for (let i in ...) -> نداء #to(A, B[, C]) (مدى شامل للطرفين).
ExprPtr Parser::maybeHashRange(ExprPtr first) {
    if (!(check(TokenType::IDENT) && (peek().lexeme == "to" || peek().lexeme == "#to" || peek().lexeme == "downto"))) return first;
    Token toTok = advance();
    auto call = std::make_shared<CallExpr>();
    call->callee = toTok.lexeme == "downto" ? "#downto" : "#to"; // downto: عدّ تنازلي فقط (فارغ إن كان الطرف الأول أصغر)
    call->line = toTok.line;
    call->args.push_back(first);
    call->args.push_back(expression());
    if (check(TokenType::IDENT) && peek().lexeme == "step") {
        advance();
        call->args.push_back(expression());
    }
    return call;
}

StmtPtr Parser::hashStatement() {
    const std::string kw = peek().lexeme;
    if (kw == "#do") return hashDoStatement();
    if (kw == "#ban") return hashBanStatement();
    if (kw == "#ignorance") return hashIgnoranceStatement();
    if (kw == "#swap") return hashSwapStatement();
    if (kw == "#done") {
        Token tok = advance();
        if (check(TokenType::LBRACE))
            throw errRich(diag::Code::E0011_UnexpectedToken, tok, "'#done { ... }' must directly follow a loop",
                          "a `#done` block runs when a loop finishes normally, so it belongs right after the loop body",
                          "write `#while (c) { ... } #done { ... }` or `for (...) { ... } #done { ... }`");
        if (loopDepth == 0)
            throw errRich(diag::Code::E0011_UnexpectedToken, tok, "'#done;' used outside of a loop",
                          "`#done;` leaves the innermost enclosing loop (like `break`) and marks the loop as finished early",
                          "move this `#done;` inside a loop body");
        consume(TokenType::SEMICOLON, "Expected ';' after '#done'");
        auto st = std::make_shared<BreakStmt>(); // #done; = خروج مبكّر من الحلقة (بلا تشغيل كتلة #done)
        st->line = tok.line;
        return st;
    }
    return nullptr;
}

// #do body #while (cond);  — تنفّذ الجسم مرة واحدة على الأقل ثم تكرر ما دام الشرط صحيحاً.
// تُفكَّك إلى ForStmt بمتغيّر "أول مرة" مخفي:  for (let #first = true; #first or cond; #first = false) body
// (فتعمل continue بالضبط كما في do-while الحقيقية: تنتقل إلى فحص الشرط، لا إلى أول الجسم).
StmtPtr Parser::hashDoStatement() {
    Token doTok = advance(); // #do
    const size_t bodyFrom = current;
    enterLoop();
    StmtPtr body = statement();
    exitLoop();
    const std::string ici = implicitIBegin(body, bodyFrom, current, doTok.line);
    if (!check(TokenType::WHILE))
        throw errRich(diag::Code::E0012_MissingToken, peek(), "expected '#while' after the '#do' body",
                      "a do-loop is written `#do { ... } #while (condition);`",
                      "add `#while (condition);` right after the body", "'#while'");
    advance(); // #while (أو while)
    consume(TokenType::LPAREN, "Expected '(' after '#while'");
    auto cond = expression();
    consume(TokenType::RPAREN, "Expected ')' after '#while' condition");
    if (!(check(TokenType::ELSE) && checkNext(TokenType::LBRACE) && !bareIfThen))
        consume(TokenType::SEMICOLON, "Expected ';' after '#do ... #while (...)'");
    else if (false) {}

    const std::string flag = "#first" + std::to_string(hashCounter++);
    auto lit = [&](bool b) { auto l = std::make_shared<LiteralExpr>(); l->kind = LiteralExpr::Kind::BOOL; l->boolean = b; l->line = doTok.line; return l; };
    auto var = [&]() { auto v = std::make_shared<VariableExpr>(); v->name = flag; v->line = doTok.line; return v; };
    auto init = std::make_shared<LetStmt>();
    init->name = flag; init->initializer = lit(true); init->line = doTok.line;
    auto orExpr = std::make_shared<LogicalExpr>();
    orExpr->left = var(); orExpr->op = TokenType::OR; orExpr->right = cond; orExpr->line = doTok.line;
    auto inc = std::make_shared<AssignExpr>();
    inc->name = flag; inc->value = lit(false); inc->line = doTok.line;
    auto st = std::make_shared<ForStmt>();
    st->initializer = init; st->condition = orExpr; st->increment = inc; st->body = body; st->line = doTok.line;
    attachDoneBlock(st->doneBlock);
    return implicitIEnd(finishLoop(st), ici, doTok.line);
}

// #ban x;  #ban x, y;  -> يمنع الكتابة على متغيّرات موجودة (E0043) | #ban x = expr; -> يعلن متغيّراً ممنوع التعديل.
StmtPtr Parser::hashBanStatement() {
    Token kw = advance(); // #ban
    std::vector<StmtPtr> items;
    do {
        Token name = consume(TokenType::IDENT, "Expected a variable name after '#ban'");
        if (match({TokenType::EQUAL})) {
            auto st = std::make_shared<LiveDeclStmt>();
            st->kind = LiveKind::Stone;
            st->name = name.lexeme;
            st->initializer = expression();
            st->line = name.line;
            items.push_back(st);
        } else {
            auto st = std::make_shared<LiveActionStmt>();
            st->action = "ban";
            st->target = name.lexeme;
            st->line = name.line;
            items.push_back(st);
        }
    } while (match({TokenType::COMMA}));
    consume(TokenType::SEMICOLON, "Expected ';' after '#ban'");
    if (items.size() == 1) return items[0];
    auto group = std::make_shared<LetGroupStmt>();
    group->items = std::move(items);
    group->line = kw.line;
    return group;
}

// #ignorance { ... } أو #ignorance stmt — يتجاهل أي خطأ وقت التشغيل داخلها ويكمل البرنامج بصمت
// (try { ... } catch { } مختصر). break/continue/return تعمل عبرها كالمعتاد.
StmtPtr Parser::hashIgnoranceStatement() {
    Token kw = advance(); // #ignorance
    auto st = std::make_shared<TryCatchStmt>();
    st->line = kw.line;
    if (match({TokenType::LBRACE})) {
        st->tryBranch = block();
    } else {
        auto blk = std::make_shared<BlockStmt>();
        blk->statements.push_back(statement());
        st->tryBranch = blk;
    }
    st->catchBranch = std::make_shared<BlockStmt>();
    return st;
}

// #swap a, b;  أو  #swap(a, b);  -> تبديل هدفين قابلين للإسناد (متغيّر، arr[i]، obj.f) فعلاً.
// تُفكَّك على مستوى التوكنات إلى الإسناد التفكيكي الموجود أصلاً:  [a, b] = [b, a];
// (فتعمل مع المتغيرات الحيّة وstone/#ban كأي إسناد عادي). #swap(arr, i, j) بثلاث وسائط = الدالة الأصلية.
StmtPtr Parser::hashSwapStatement() {
    const size_t at = current;
    const Token swapTok = tokens[at];
    size_t i = at + 1;
    bool paren = i < tokens.size() && tokens[i].type == TokenType::LPAREN;
    if (paren) i++;
    const size_t argStart = i;
    int depth = 0;
    std::vector<size_t> commas;
    size_t end = tokens.size();
    for (; i < tokens.size(); ++i) {
        TokenType t = tokens[i].type;
        if (t == TokenType::END_OF_FILE) break;
        if (t == TokenType::LPAREN || t == TokenType::LBRACKET || t == TokenType::LBRACE) depth++;
        else if (t == TokenType::RPAREN || t == TokenType::RBRACKET || t == TokenType::RBRACE) {
            if (depth == 0) { if (paren && t == TokenType::RPAREN) { end = i; break; } break; }
            depth--;
        } else if (t == TokenType::COMMA && depth == 0) commas.push_back(i);
        else if (t == TokenType::SEMICOLON && depth == 0) { if (!paren) { end = i; } break; }
    }
    size_t semi = end;
    if (paren) {
        if (end >= tokens.size() || tokens[end].type != TokenType::RPAREN) return nullptr;
        semi = end + 1;
        if (!(semi < tokens.size() && tokens[semi].type == TokenType::SEMICOLON)) return nullptr; // جزء من تعبير أكبر
        if (commas.size() != 1) return nullptr; // 3 وسائط (arr, i, j) -> الدالة الأصلية
    } else {
        if (end >= tokens.size() || tokens[end].type != TokenType::SEMICOLON || commas.size() != 1)
            throw errRich(diag::Code::E0012_MissingToken, swapTok, "'#swap' needs exactly two targets",
                          "the statement form swaps two variables (or elements) with each other",
                          "write `#swap a, b;` or `#swap arr[i], arr[j];`");
    }
    const size_t comma = commas[0];
    const size_t aEnd = comma, bStart = comma + 1, bEnd = paren ? end : end;
    if (aEnd <= argStart || bEnd <= bStart)
        throw errRich(diag::Code::E0013_InvalidExpression, swapTok, "'#swap' has an empty target",
                      "both sides of the comma must be something that can be assigned to",
                      "write `#swap a, b;`");
    std::vector<Token> A(tokens.begin() + argStart, tokens.begin() + aEnd);
    std::vector<Token> B(tokens.begin() + bStart, tokens.begin() + bEnd);
    auto mk = [&](TokenType t, const char* lex) { Token x = swapTok; x.type = t; x.lexeme = lex; return x; };
    std::vector<Token> out;
    out.push_back(mk(TokenType::LBRACKET, "["));
    out.insert(out.end(), A.begin(), A.end());
    out.push_back(mk(TokenType::COMMA, ","));
    out.insert(out.end(), B.begin(), B.end());
    out.push_back(mk(TokenType::RBRACKET, "]"));
    out.push_back(mk(TokenType::EQUAL, "="));
    out.push_back(mk(TokenType::LBRACKET, "["));
    out.insert(out.end(), B.begin(), B.end());
    out.push_back(mk(TokenType::COMMA, ","));
    out.insert(out.end(), A.begin(), A.end());
    out.push_back(mk(TokenType::RBRACKET, "]"));
    size_t replaceEnd = paren ? semi : end; // الفاصلة المنقوطة تبقى لتُستهلك من expressionStatement
    tokens.erase(tokens.begin() + at, tokens.begin() + replaceEnd);
    tokens.insert(tokens.begin() + at, out.begin(), out.end());
    return expressionStatement();
}

StmtPtr Parser::returnStatement() {
    ExprPtr value = nullptr;
    // `return if (c);` حارس (قديم) ، أما `return if (c) a else b;` فتعبير شرطي: نميّزهما بما يلي القوس المطابق (';' = حارس)
    bool ifIsGuard = false;
    if (check(TokenType::IF)) {
        size_t i = current + 1; int depth = 0;
        for (; i < tokens.size(); ++i) {
            if (tokens[i].type == TokenType::LPAREN) depth++;
            else if (tokens[i].type == TokenType::RPAREN && --depth == 0) { ++i; break; }
            else if (tokens[i].type == TokenType::END_OF_FILE) break;
        }
        ifIsGuard = !(i < tokens.size() && tokens[i].type != TokenType::SEMICOLON && tokens[i].type != TokenType::END_OF_FILE);
    }
    if (!check(TokenType::SEMICOLON) && (!check(TokenType::IF) || !ifIsGuard)) value = expression();
    ExprPtr guard = trailingGuard(); // return x when (c);  /  return if (c);
    consume(TokenType::SEMICOLON, "Expected ';' after return value");
    auto stmt = std::make_shared<ReturnStmt>();
    stmt->value = value;
    return guarded(stmt, guard);
}

// break; -> يجب أن تظهر فقط داخل جسم حلقة while (مباشرة أو متداخلة عبر if/block)؛
// وإلا فهي خطأ وقت التحليل (رسالة واضحة بدل فشل صامت وقت التنفيذ).
StmtPtr Parser::breakStatement() {
    Token tok = previous();
    if (loopDepth == 0)
        throw errRich(diag::Code::E0011_UnexpectedToken, tok, "'break' used outside of a loop",
                       "`break` exits the innermost enclosing loop, so the parser only allows it "
                       "while it is currently inside a `while`/`for`/`rinopen` loop body; this "
                       "`break` appears at a point where no loop is open",
                       "move this `break` inside a loop body, or remove it if it was left over from "
                       "refactoring");
    if (check(TokenType::IDENT) && checkNext(TokenType::SEMICOLON) ) return labeledJump(true, tok);
    if (check(TokenType::IDENT) && !labels.empty() && peek().lexeme != "when" && peek().lexeme != "unless") return labeledJump(true, tok);
    ExprPtr guard = trailingGuard(); // break when (c);
    consume(TokenType::SEMICOLON, "Expected ';' after 'break'");
    auto stmt = std::make_shared<BreakStmt>();
    stmt->line = tok.line;
    return guarded(stmt, guard);
}

// continue; -> نفس قيد break: صالحة فقط داخل جسم حلقة while.
StmtPtr Parser::continueStatement() {
    Token tok = previous();
    if (loopDepth == 0)
        throw errRich(diag::Code::E0011_UnexpectedToken, tok, "'continue' used outside of a loop",
                       "`continue` skips to the next iteration of the innermost enclosing loop, so "
                       "the parser only allows it while it is currently inside a `while`/`for`/"
                       "`rinopen` loop body; this `continue` appears at a point where no loop is open",
                       "move this `continue` inside a loop body, or remove it if it was left over "
                       "from refactoring");
    if (check(TokenType::IDENT) && checkNext(TokenType::SEMICOLON) ) return labeledJump(false, tok);
    if (check(TokenType::IDENT) && !labels.empty() && peek().lexeme != "when" && peek().lexeme != "unless") return labeledJump(false, tok);
    ExprPtr guard = trailingGuard(); // continue unless (c);
    consume(TokenType::SEMICOLON, "Expected ';' after 'continue'");
    auto stmt = std::make_shared<ContinueStmt>();
    stmt->line = tok.line;
    return guarded(stmt, guard);
}

std::shared_ptr<BlockStmt> Parser::block() {
    auto blk = std::make_shared<BlockStmt>();
    const bool savedBare = bareIfThen; const int savedNoElse = noElseExpr;
    bareIfThen = false; noElseExpr = 0;                 // داخل الأقواس: else الحلقات والتعبيرات تعود مفعَّلة
    while (!check(TokenType::RBRACE) && !isAtEnd()) {
        blk->statements.push_back(declaration());
    }
    bareIfThen = savedBare; noElseExpr = savedNoElse;
    consume(TokenType::RBRACE, "Expected '}' after block");
    applyDefers(blk->statements);
    return blk;
}

StmtPtr Parser::expressionStatement() {
    exprStmtStart = true;
    auto expr = expression();
    exprStmtStart = false;
    consume(TokenType::SEMICOLON, "Expected ';' after expression");
    auto stmt = std::make_shared<ExpressionStmt>();
    stmt->expr = expr;
    return stmt;
}

// ============ لغة الحاويات/البيانات ============

std::string Parser::readTagKeyword() {
    Token first = advance();
    std::string tag = first.lexeme;
    if (first.type == TokenType::CONTAINERS) {
        consume(TokenType::DOT, "Expected '.' after 'Containers'");
        consume(TokenType::GROUP, "Expected 'Group' after 'Containers.'");
        tag = "Containers.Group";
    } else if (first.type == TokenType::CONTAINER && check(TokenType::DOT)) {
        // بعد 'container.' قد تأتي 'pipe' (كلمة محجوزة عالمياً تاريخياً) أو إحدى الكلمات السياقية
        // غير المحجوزة: data / api / import (تُقرأ كمعرّف IDENT عادي، ولا تتعارض مع متغيرات
        // المستخدم في أي مكان آخر من البرنامج، تماماً كما تُقرأ 'to'/'with' في link/tying/merge).
        bool nextIsPipe = checkNext(TokenType::PIPE_KW);
        bool nextIsContextualWord = false;
        if (!nextIsPipe && current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT) {
            const std::string& w = tokens[current + 1].lexeme;
            nextIsContextualWord = (w == "data" || w == "api" || w == "import" || w == "table" || w == "doc" ||
                                     w == "object" || w == "portal" || w == "block" || w == "aukt" || w == "open" ||
                                     w == "chatbot" || w == "everything" || w == "make" || w == "sql" || w == "datalist" || w == "list" ||
                                     w == "app" || w == "site" || w == "storage");
        }
        // لا نستهلك '.' إلا إذا كانت متبوعة مباشرة بإحدى هذه الكلمات، وإلا فقد تكون في الحقيقة
        // بداية وسم إغلاق آخر مجاور مثل '.end/container' تلاه '.end/Containers.Group'
        if (nextIsPipe || nextIsContextualWord) {
            advance(); // consume '.'
            Token sub = advance(); // consume 'pipe' / 'data' / 'api' / 'import'
            tag = "container." + sub.lexeme;
            if (sub.lexeme == "open" && match({TokenType::SLASH})) {
                Token kind = consume(TokenType::IDENT, "Expected 'object' after 'container.open/'");
                if (kind.lexeme != "object")
                    throw errRich(diag::Code::E0016_InvalidProperty, kind,
                                   "expected 'object' after 'container.open/'",
                                   "`container.open/` currently only supports one kind, "
                                   "`container.open/object`, for opening an object-backed container",
                                   "replace `" + kind.lexeme + "` with `object`",
                                   "the literal word `object`");
                tag = "container.open/object";
            }
        }
    } else if (first.type == TokenType::IDENT && first.lexeme == "Rin" && check(TokenType::DOT) &&
               current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT &&
               tokens[current + 1].lexeme == "make") {
        // 'Rin.make' -> شكل مساحة-اسم (namespace) اختياري لنفس @make/@Everything (انظر ContainerKind::
        // EVERYTHING في rin_ast.h)، بنفس أسلوب 'Containers.Group' أعلاه لكن بلا كلمة محجوزة عالمياً:
        // 'Rin' تبقى معرّفاً عادياً في أي مكان آخر (اسم متغير مثلاً)، ولا تتحوّل لهذا الشكل الخاص إلا
        // عند ظهورها بالضبط كـ 'Rin' '.' 'make' مباشرة بعد '@' أو '.end'.
        advance(); // consume '.'
        advance(); // consume 'make'
        tag = "Rin.make";
    }
    return tag;
}

std::string Parser::readOptionalName(const std::string& context) {
    if (!match({TokenType::EQUAL})) return "";
    if (check(TokenType::IDENT) || check(TokenType::STRING)) return advance().lexeme;

    // الاسم بعد '=' اختياري بالكامل — أي أن '=' نفسه لم يكن مُجبَراً على الظهور هنا. لذا وصول
    // القارئ إلى هذه النقطة يعني أن المبرمج كتب '=' فعلاً وقصد إعطاء اسماً، لكن ما تبعه ليس
    // معرّفاً (IDENT) ولا سلسلة نصية (STRING) — أشهر سبب: نسي كتابة الاسم فانتقل مباشرة لبقية
    // الجملة (';' أو نهاية السطر)، أو وضع رقماً/رمزاً بدل اسم صريح.
    const Token& bad = peek();
    std::string ctx = context.empty() ? "this" : context;
    diag::Diagnostic d(diag::Code::E0012_MissingToken,
                        "expected a name after '=' in " + ctx, locOf(bad));
    d.expected = "an identifier (e.g. `MyName`) or a string literal (e.g. `\"My Name\"`)";
    d.found = (bad.type == TokenType::END_OF_FILE) ? "end of file"
              : (bad.lexeme.empty() ? "an empty token" : ("`" + bad.lexeme + "`"));
    d.withReason("here '=' is being used to give a name to " + ctx +
                 "; once the parser sees '=' in this position it must be followed immediately "
                 "by exactly one identifier or one quoted string that becomes the name — "
                 "nothing else is a valid name token");
    if (bad.type == TokenType::SEMICOLON) {
        d.withHint("either remove the trailing '=' if " + ctx + " does not need a name, "
                   "or put the name right after it, e.g. `=MyName;` instead of `=;`");
    } else if (bad.type == TokenType::DOT || bad.type == TokenType::AT || bad.type == TokenType::END_OF_FILE) {
        d.withHint("either remove the trailing '=' if " + ctx + " does not need a name, "
                   "or add a name directly after it (no space issue — the token itself is "
                   "missing), e.g. `=MyName`");
    } else if (bad.type == TokenType::NUMBER) {
        d.withHint("names cannot start with a digit — wrap it in quotes to use it as a string "
                   "name instead, e.g. `=\"" + bad.lexeme + "\"`, or start the identifier with a "
                   "letter, e.g. `=Item" + bad.lexeme + "`");
    } else {
        d.withHint("a name after '=' must be a plain identifier (letters, digits, '_' — not "
                   "starting with a digit) or a double-quoted string; `" + bad.lexeme +
                   "` is neither, so wrap it in quotes if it's meant to be a literal name, e.g. "
                   "`=\"" + bad.lexeme + "\"`");
    }
    throw RinError(std::move(d));
}

bool Parser::openBraceIfSameLine() {
    // '{' تُعدّ فتحاً للكتلة فقط إن وقعت على نفس سطر نهاية الترويسة (K&R). '{' على سطر جديد تبقى
    // عبارة عادية (كتلة محلية) داخل الشكل القديم — فلا يتغيّر معنى أي كود قديم.
    if (current == 0 || !check(TokenType::LBRACE)) return false;
    if (peek().line != previous().line) return false;
    advance();
    return true;
}

bool Parser::checkClosingTag() const {
    if (current >= tokens.size()) return false;
    bool dotEnd = tokens[current].type == TokenType::DOT && current + 1 < tokens.size() &&
                  tokens[current + 1].type == TokenType::END;
    if (!frames.empty()) {
        // داخل كتلة: نُنهي الحلقة عند أي من الإغلاقين، ويقرّر consumeEndTag إن كان مطابقاً لأسلوب الفتح،
        // فيُعطي المبرمج رسالة دقيقة بدل خطأ "Expected expression" عامّ حين يخلط الأسلوبين.
        if (tokens[current].type == TokenType::RBRACE) return true;
        return dotEnd;
    }
    return dotEnd;
}

void Parser::consumeEndTag(const std::string& expectedTag, int openLine, const std::string& openName) {
    if (!frames.empty() && frames.back().brace) {
        // كتلة أقواس: '@tag ... {  ...  }'  — الإغلاق '}' حصراً، مع تسمية تحقّق اختيارية '}=name'.
        if (isAtEnd()) {
            auto d = err(diag::Code::E0012_MissingToken, peek(),
                         "`@" + expectedTag + "` opened with `{` at line " + std::to_string(openLine) +
                         " was never closed");
            d.diagnostic->withReason("the file ended while this block was still open")
             .withHint("add a closing `}` for the `@" + expectedTag + "` block that starts at line " + std::to_string(openLine));
            throw d;
        }
        if (!check(TokenType::RBRACE)) {
            Token bad = peek();
            auto d = err(diag::Code::E0011_UnexpectedToken, bad,
                         "`@" + expectedTag + "` opened with `{` at line " + std::to_string(openLine) +
                         " must be closed with `}`, not a `.end` tag");
            d.diagnostic->withReason("a block opened with `{` and one opened without it use different closers; "
                                     "mixing them is rejected so a block can never be closed by the wrong marker")
             .withHint("replace the `.end/...` tag with `}`");
            throw d;
        }
        advance(); // '}'
        // ذيل C++ القياسي '};' (مثل class/struct): ';' اختيارية وتُستهلك فقط إن وقعت على نفس سطر '}'.
        // الشكل الموصى به '};' ويبقى '}' وحدها صالحاً. تُعالَج بعد '=name' الاختياري أدناه أيضاً.
        auto eatTrailingSemicolon = [&]() {
            if (check(TokenType::SEMICOLON) && peek().line == previous().line) advance();
        };
        if (check(TokenType::EQUAL) && peek().line == previous().line) {
            Token afterBrace = peek();
            std::string closingName = readOptionalName("a closing brace (`}=name`)");
            if (openName.empty() && !closingName.empty()) {
                auto d = err(diag::Code::E0011_UnexpectedToken, afterBrace,
                             "closing `}=" + closingName + "` specifies a name, but the opening `@" + expectedTag + "` has none");
                d.diagnostic->withReason("`@" + expectedTag + "` was opened at line " + std::to_string(openLine) + " with no name")
                 .withHint("remove `=" + closingName + "` or name the opening block");
                throw d;
            }
            if (!closingName.empty() && closingName != openName) {
                auto d = err(diag::Code::E0011_UnexpectedToken, afterBrace,
                             "closing `}=" + closingName + "` does not match the opening name `" + openName + "`");
                d.diagnostic->withReason("`@" + expectedTag + "=" + openName + "` was opened at line " + std::to_string(openLine))
                 .withHint("use `}=" + openName + "` instead");
                throw d;
            }
        }
        eatTrailingSemicolon();
        return;
    }
    if (check(TokenType::RBRACE)) {
        Token bad = peek();
        auto d = err(diag::Code::E0011_UnexpectedToken, bad,
                     "`@" + expectedTag + "` opened at line " + std::to_string(openLine) +
                     " without `{` must be closed with `.end/" + expectedTag + "` (or `.end;`), not `}`");
        d.diagnostic->withReason("the block was opened in the `.end` style (no `{` on its header line)")
         .withHint("either add `{` at the end of the `@" + expectedTag + "` header line, or close it with `.end/" + expectedTag + "`");
        throw d;
    }
    // كل رسائل الخطأ أدناه تذكر صراحةً السطر الذي فُتحت فيه الكتلة (openLine)، حتى في ملف كبير
    // بتعشيش عميق يعرف المبرمج فوراً أي '@' بالضبط لم يُغلق أو أُغلق بوسم خاطئ، بدل الاضطرار للبحث
    // يدوياً بين عشرات أسطر '.end/...' المتشابهة.
    consume(TokenType::DOT, "Expected '.' to start a closing tag like '.end/" + expectedTag +
                             "' (matches '@" + expectedTag + "' opened at line " + std::to_string(openLine) + ")");
    consume(TokenType::END, "Expected 'end' after '.' in closing tag (matches '@" + expectedTag +
                             "' opened at line " + std::to_string(openLine) + ")");
    // اختصار '.end;' : يغلق الكتلة الحالية أياً كان نوعها/اسمها دون الحاجة لتكرار كتابة الاثنين —
    // مفيد خصوصاً عند تعشيش عميق (container داخل Containers.Group داخل Volume...) حيث تكرار
    // '.end/container.pipe' في كل مستوى متعب ومصدر أخطاء نسخ/لصق شائع. الصحة البنيوية (أي كتلة
    // تُغلق فعلياً هي الصحيحة) مضمونة بالكامل بمعزل عن هذا الاختصار، لأن ترتيب الإغلاق يحدّده هيكل
    // النزول التكراري (recursive descent) نفسه في المحلل النحوي وليس ما يكتبه المبرمج بعد '.end'.
    if (match({TokenType::SEMICOLON})) return;
    consume(TokenType::SLASH, "Expected '/' after 'end' in closing tag (or ';' for the short form '.end;'), "
                               "matching '@" + expectedTag + "' opened at line " + std::to_string(openLine));
    Token beforeTag = peek();
    std::string closingTag = readTagKeyword();
    if (closingTag != expectedTag && "container." + closingTag != expectedTag) { // '.end/doc' تُقبل لـ container.doc (اختصار الاسم.النوع)
        auto d = err(diag::Code::E0011_UnexpectedToken, beforeTag,
                     "closing tag `.end/" + closingTag + "` does not match the opening `@" + expectedTag + "`");
        d.diagnostic->withReason("`@" + expectedTag + "` was opened at line " + std::to_string(openLine) +
                                  " and must be closed with a matching `.end/" + expectedTag + "`")
         .withHint("replace `.end/" + closingTag + "` with `.end/" + expectedTag + "`");
        throw d;
    }
    // تحقق اختياري من الاسم: '.end/tag=name' — إن كُتب، يجب أن يطابق حرفياً اسم الفتح '@tag=name'
    // (مفيد كوسيلة أمان إضافية اختيارية في الحاويات المتداخلة الكبيرة، تماماً كتعليق
    // '} // namespace Foo' في لغات أخرى، لكن هنا يُتحقَّق منه فعلياً وقت التحليل النحوي بدل أن يكون
    // مجرد تعليق يمكن أن يفوت المبرمج تحديثه). كتابته اختيارية بالكامل ولا تُغيّر أي سلوك قديم.
    Token afterTag = peek();
    std::string closingName = readOptionalName("a closing tag (`.end/" + expectedTag + "=name`)");
    if (!closingName.empty()) {
        if (openName.empty()) {
            auto d = err(diag::Code::E0011_UnexpectedToken, afterTag,
                         "closing tag `.end/" + expectedTag + "=" + closingName + "` specifies a name, but the "
                         "opening `@" + expectedTag + "` has none");
            d.diagnostic->withReason("`@" + expectedTag + "` was opened at line " + std::to_string(openLine) + " with no name")
             .withHint("remove `=" + closingName + "` from the closing tag, or add a name to the opening `@" + expectedTag + "`");
            throw d;
        }
        if (closingName != openName) {
            auto d = err(diag::Code::E0011_UnexpectedToken, afterTag,
                         "closing tag `.end/" + expectedTag + "=" + closingName + "` does not match the opening name `" + openName + "`");
            d.diagnostic->withReason("`@" + expectedTag + "=" + openName + "` was opened at line " + std::to_string(openLine))
             .withHint("use `.end/" + expectedTag + "=" + openName + "` instead");
            throw d;
        }
    }
}

StmtPtr Parser::textDeclaration() {
    Token tok = previous();
    Token name = consume(TokenType::IDENT, "Expected a name after 'text'");
    consume(TokenType::EQUAL, "Expected '=' after text name");
    ExprPtr init = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after text declaration");
    auto s = std::make_shared<TextStmt>();
    s->name = name.lexeme;
    s->initializer = init;
    s->line = tok.line;
    return s;
}

// Indsintime rendering engine: view strands + reactive state -----------------------------
// @view.<Kind>=name  key=expr; ...  [<@view متداخلة>]  .end/view
// يُستدعى بعد أن يكون المستدعي (declaration()) قد استهلك بالفعل '@' و'view'، تماماً كما
// يفعل مع '@import'. نعيد استخدام readOptionalName()/checkClosingTag()/consumeEndTag()
// الموجودة أصلاً — readTagKeyword() تتعامل مع 'view' تلقائياً عبر مسارها العام (IDENT عادي)
// فتُرجع "view" كما هي، فتعمل consumeEndTag("view") بلا أي تعديل إضافي عليها.
std::shared_ptr<ViewStmt> Parser::viewDeclaration() {
    Token viewTok = previous(); // 'view'
    consume(TokenType::DOT, "Expected '.' after '@view' (did you mean '@view.Column=...'?)");
    Token kindTok = consume(TokenType::IDENT, "Expected a strand kind after '@view.' (e.g. Column, Text, Button)");
    std::string name = readOptionalName("a `@view." + kindTok.lexeme + "` strand");

    auto s = std::make_shared<ViewStmt>();
    s->name = name;
    s->kindTag = kindTok.lexeme;
    s->line = viewTok.line;

    FrameGuard frame(*this, openBraceIfSameLine(), viewTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        // كتلة @view متداخلة -> ابن Strand
        if (check(TokenType::AT) && checkNext(TokenType::IDENT) &&
            current + 1 < tokens.size() && tokens[current + 1].lexeme == "view") {
            advance(); // '@'
            advance(); // 'view'
            s->children.push_back(viewDeclaration());
            continue;
        }
        // سمة key=expr;  — المفتاح قد يكون IDENT عادياً أو أحد الكلمات المحجوزة في اللغة (مثل
        // 'text' أو 'file') التي تتصادف كونها اسم سمة طبيعياً هنا؛ لذا نعتمد على النظر للأمام
        // (وجود '=' مباشرة بعده) بدل اشتراط IDENT فقط — كما لا يوجد أي غموض مع كتلة متداخلة
        // (تبدأ بـ '@') أو وسم الإغلاق (يبدأ بـ '.'، مُستبعَد أصلاً عبر checkClosingTag أعلاه).
        if (!check(TokenType::AT) && checkNext(TokenType::EQUAL)) {
            Token key = advance();
            consume(TokenType::EQUAL, "Expected '=' after attribute key '" + key.lexeme +
                                       "' inside @view." + s->kindTag);
            ExprPtr val = expression(); // أي تعبير RIN عادي: نص/رقم/متغيّر warp/عملية/نداء دالة
            consume(TokenType::SEMICOLON, "Expected ';' after value for attribute '" + key.lexeme + "'");
            ViewAttr a;
            a.key = key.lexeme; a.value = val; a.line = key.line;
            s->attrs.push_back(a);
            continue;
        }
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected an attribute (key=value;), a nested '@view...', or '.end/view' inside @view." + s->kindTag,
                      "inside an `@view." + s->kindTag + "` body, the parser only accepts an "
                      "`attribute=value;` line, a nested `@view...` strand, or the closing "
                      "`.end/view` tag; the current token starts none of these",
                      "add an `attribute=value;` line, open a nested `@view.<kind>`, or close this "
                      "strand with `.end/view;`",
                      "an attribute, '@view', or '.end/view'");
    }
    consumeEndTag("view", viewTok.line, name);
    return s;
}

std::shared_ptr<ViewStmt> Parser::elementDeclaration() {
    Token openTok = previous();
    consume(TokenType::DOT, "Expected '.' after '@element'");
    if (isAtEnd() || peek().lexeme.empty() || peek().type == TokenType::DOT || peek().type == TokenType::EQUAL || peek().type == TokenType::SEMICOLON)
        throw errRich(diag::Code::E0012_MissingToken, peek(), "Expected an element kind after '@element.'",
                      "`@element.` must be followed immediately by the kind of UI element being "
                      "declared (e.g. `text`, `button`, `file`) — the parser found something else "
                      "(or nothing) right after the '.'",
                      "add an element kind after the '.', e.g. `@element.text` or `@element.button`",
                      "an element kind identifier");
    Token kindTok = advance(); // accepts reserved Rin words such as `text`/`file` as element kinds
    auto s = std::make_shared<ViewStmt>();
    s->name = readOptionalName("an `@element." + kindTok.lexeme + "`");
    s->kindTag = kindTok.lexeme;
    s->role = UiRole::ELEMENT;
    s->line = openTok.line;
    FrameGuard frame(*this, openBraceIfSameLine(), openTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        if (check(TokenType::AT) && checkNext(TokenType::IDENT) && tokens[current + 1].lexeme == "element") {
            advance(); advance(); s->children.push_back(elementDeclaration()); continue;
        }
        if (!check(TokenType::AT) && checkNext(TokenType::EQUAL)) {
            Token key = advance(); consume(TokenType::EQUAL, "Expected '=' after element attribute");
            ExprPtr val = expression(); consume(TokenType::SEMICOLON, "Expected ';' after element attribute");
            s->attrs.push_back({key.lexeme, val, key.line}); continue;
        }
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected an element attribute, nested '@element...', or '.end/element'",
                      "inside an `@element` body, the parser only accepts three things: an "
                      "`attribute=value;` line, a nested `@element...` child, or the closing "
                      "`.end/element` tag; the current token starts none of these",
                      "add an `attribute=value;` line, open a nested `@element.<kind>`, or close "
                      "this element with `.end/element;`",
                      "an attribute, '@element', or '.end/element'");
    }
    consumeEndTag("element", openTok.line, s->name);
    return s;
}

std::shared_ptr<ViewStmt> Parser::loopCanvasDeclaration() {
    Token openTok = previous();
    auto s = std::make_shared<ViewStmt>();
    s->role = UiRole::LOOP; s->line = openTok.line;
    if (check(TokenType::DOT)) {
        advance();
        Token kindTok = consume(TokenType::IDENT, "Expected a canvas layout kind after '@loop.'");
        s->kindTag = kindTok.lexeme;
        s->name = readOptionalName("a `@loop." + kindTok.lexeme + "` canvas");
    } else {
        s->kindTag = "Column";
        s->name = readOptionalName("a `@loop` canvas");
    }
    FrameGuard frame(*this, openBraceIfSameLine(), openTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        if (check(TokenType::AT) && checkNext(TokenType::IDENT) && tokens[current + 1].lexeme == "element") {
            advance(); advance(); s->children.push_back(elementDeclaration()); continue;
        }
        if (check(TokenType::AT) && checkNext(TokenType::IDENT) && tokens[current + 1].lexeme == "loop") {
            advance(); advance(); s->children.push_back(loopCanvasDeclaration()); continue;
        }
        if (!check(TokenType::AT) && checkNext(TokenType::EQUAL)) {
            Token key = advance(); consume(TokenType::EQUAL, "Expected '=' after loop attribute");
            ExprPtr val = expression(); consume(TokenType::SEMICOLON, "Expected ';' after loop attribute");
            s->attrs.push_back({key.lexeme, val, key.line}); continue;
        }
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected a loop canvas attribute, nested element/loop, or '.end/loop'",
                      "inside an `@loop` body, the parser only accepts an `attribute=value;` line, "
                      "a nested `@element...`/`@loop...` child, or the closing `.end/loop` tag; the "
                      "current token starts none of these",
                      "add an `attribute=value;` line, open a nested `@element`/`@loop`, or close "
                      "this loop canvas with `.end/loop;`",
                      "an attribute, '@element'/'@loop', or '.end/loop'");
    }
    consumeEndTag("loop", openTok.line, s->name);
    return s;
}

StmtPtr Parser::uiBindingStatement() {
    Token onTok = advance();
    consume(TokenType::DOT, "Expected '.' after 'on'");
    Token target = consume(TokenType::IDENT, "Expected element name after 'on.'");
    consume(TokenType::DOT, "Expected '.' before event name");
    Token event = consume(TokenType::IDENT, "Expected event name after element name");
    consume(TokenType::EQUAL, "Expected '=' after event binding");
    ExprPtr handler = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after event binding");
    auto s = std::make_shared<UiBindingStmt>();
    s->target = target.lexeme; s->event = event.lexeme; s->handler = handler; s->line = onTok.line;
    return s;
}

// easy_key = "key";   (Easy_key المكتوب لحاوية؛ الافتراضي يُعيَّن تلقائياً)
StmtPtr Parser::easyKeyDeclaration() {
    Token tok = previous();
    consume(TokenType::EQUAL, "Expected '=' after easy_key");
    ExprPtr value = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after easy_key declaration");
    auto s = std::make_shared<MaskStmt>();
    s->value = value; s->line = tok.line; s->easyKey = true;
    return s;
}

// mask = expr;
StmtPtr Parser::maskDeclaration() {
    Token tok = previous();
    consume(TokenType::EQUAL, "Expected '=' after mask");
    ExprPtr value = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after mask declaration");
    auto s = std::make_shared<MaskStmt>();
    s->value = value; s->line = tok.line;
    return s;
}

// warp name = expr;
StmtPtr Parser::warpDeclaration() {
    Token tok = previous(); // 'warp'
    Token name = consume(TokenType::IDENT, "Expected a name after 'warp'");
    consume(TokenType::EQUAL, "Expected '=' after warp name");
    ExprPtr init = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after warp declaration");
    auto s = std::make_shared<WarpStmt>();
    s->name = name.lexeme;
    s->initializer = init;
    s->line = tok.line;
    return s;
}

// Rin Indsin: Theme (Pattern Book) declaration -------------------------------------------
// @theme=<Name>  key=expr; ...  .end/theme
// يُستدعى بعد أن يكون declaration() قد استهلك بالفعل '@' و'theme'، بنفس أسلوب viewDeclaration()
// أعلاه تماماً لكن بلا كتل متداخلة (Theme مسطّح: أدوار لونية + العلم الاختياري 'active' فقط).
StmtPtr Parser::themeDeclaration(int kind) {
    const bool isEffect = kind == 1;
    Token themeTok = previous(); // 'theme' | 'effect'
    const std::string kw = kind == 2 ? "font" : (isEffect ? "effect" : "theme");
    consume(TokenType::EQUAL, "Expected '=' after '@" + kw + "' (e.g. @" + kw + "=Name ... .end/" + kw + ")");
    Token nameTok = consume(TokenType::IDENT, "Expected a name after '@" + kw + "='");

    std::shared_ptr<ThemeStmt> s = kind == 2 ? std::make_shared<FontStmt>() : (isEffect ? std::make_shared<EffectStmt>() : std::make_shared<ThemeStmt>());
    s->name = nameTok.lexeme;
    s->line = themeTok.line;

    FrameGuard frame(*this, openBraceIfSameLine(), themeTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        if (!check(TokenType::AT) && checkNext(TokenType::EQUAL)) {
            Token key = advance();
            consume(TokenType::EQUAL, "Expected '=' after attribute key '" + key.lexeme +
                                       "' inside @theme=" + s->name);
            ExprPtr val = expression();
            consume(TokenType::SEMICOLON, "Expected ';' after value for attribute '" + key.lexeme + "'");
            ViewAttr a; a.key = key.lexeme; a.value = val; a.line = key.line;
            s->attrs.push_back(a);
            continue;
        }
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected an attribute (key=value;) or '.end/theme' inside @theme=" + s->name,
                      "the body of a `@theme` block may only contain `key=value;` attribute lines "
                      "until it is closed; the parser found a token here that starts neither an "
                      "attribute (an identifier followed by '=') nor the closing tag",
                      "add `key=value;` for the attribute you meant, or close the block with "
                      "`.end/theme" + (s->name.empty() ? "" : ("=" + s->name)) + ";` if you're done",
                      "an identifier followed by '=', or '.end/theme'");
    }
    consumeEndTag(kw, themeTok.line, s->name);
    return s;
}

static bool isMakeWord(const std::string& w) {
    return w == "kind" || w == "use" || w == "need" || w == "allow" || w == "deny" ||
           w == "input" || w == "output" || w == "public" || w == "private" ||
           w == "version" || w == "description" || w == "strict";
}

static void pushUnique(std::vector<std::string>& v, const std::string& x) {
    if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(x);
}

// RCS-1.0 §3.13 Security — الكلمات الأربع + strict/version/description معمَّمة الآن لأي
// @container (لا فقط @make.(name)). عمداً بلا "kind"/"input"/"output"/"public"/"private":
// تلك تبقى خاصة بـ Make Unit فقط في هذه المرحلة (Phase 0 لا تغيّر إلا Security).
static bool isGeneralPolicyWord(const std::string& w) {
    return w == "use" || w == "need" || w == "allow" || w == "deny" ||
           w == "strict" || w == "version" || w == "description";
}

bool Parser::tryParsePolicyDirective(PolicyAccumulator& s) {
    if (!check(TokenType::IDENT)) return false;
    std::string word = peek().lexeme;
    if (!isGeneralPolicyWord(word)) return false;

    size_t savedPos = current; // نقطة رجوع كاملة إن لم يطابق الشكل المتوقع بالضبط
    advance(); // استهلاك كلمة التوجيه نفسها

    if (word == "strict") {
        if (!check(TokenType::SEMICOLON)) { current = savedPos; return false; }
        advance();
        s.strict = true;
        s.hasPolicy = true;
        return true;
    }
    if (word == "version" || word == "description") {
        if (!check(TokenType::STRING)) { current = savedPos; return false; }
        Token v = advance();
        if (!check(TokenType::SEMICOLON)) { current = savedPos; return false; }
        advance();
        if (word == "version") s.version = v.lexeme; else s.description = v.lexeme;
        s.hasPolicy = true;
        return true;
    }
    // use/need/allow/deny <capability-name> ; — نفس الاستثناء الموجود في makeUnitBlock: اسم
    // القدرة قد يكون كلمة محجوزة في Rin (container/loop/function...) لا معرِّفاً عادياً.
    bool okTok = check(TokenType::IDENT) || check(TokenType::CONTAINER) || check(TokenType::FOR) ||
                 check(TokenType::WHILE) || check(TokenType::FUN) || check(TokenType::RETURN) ||
                 check(TokenType::PRINT) || check(TokenType::TEXT) || check(TokenType::PIPE_KW);
    if (!okTok) { current = savedPos; return false; }
    Token value = advance();
    if (!check(TokenType::SEMICOLON)) { current = savedPos; return false; }
    advance();
    std::vector<std::string>* dst = nullptr;
    if (word == "use") dst = &s.uses;
    else if (word == "need") dst = &s.needs;
    else if (word == "allow") dst = &s.allows;
    else dst = &s.denies;
    pushUnique(*dst, value.lexeme);
    s.hasPolicy = true;
    return true;
}

// نفس مجموعة الوسوم التي تُنتج ContainerStmt أدناه (container/pipe/data/api/.../make) —
// فقط هذه (+ Containers.Group بشكل مستقل، انظر groupTag في atBlock()) تخضع لتوجيهات
// policy_block؛ Volume يبقى كما هو (خارج نطاق هذه المرحلة، لا حاجة/طلب له حالياً).
static bool isContainerFamilyTag(const std::string& tag) {
    static const std::unordered_set<std::string> s = {
        "container", "container.pipe", "pipe", "container.data", "data",
        "container.api", "api", "container.import",
        "container.table", "table", "container.doc", "doc", "container.datalist", "datalist", "container.list",
        "container.object", "Object", "container.open/object",
        "container.portal", "portal", "container.block", "block",
        "container.sticker", "sticker", "container.aukt", "AUKT",
        "container.chatbot", "chatbot",
        // RIN CONTAINER SQL (RCSQL): استعلام مُسمّى/قابل لإعادة الاستخدام عبر مسك — انظر
        // rin_container_sql.h وContainerKind::SQL أعلى ContainerStmt في rin_ast.h.
        "container.sql", "sql",
        "container.storage", "storage",
        "container.app", "container.site",
        "container.everything", "Everything", "container.make", "make", "Rin.make"
    };
    return s.count(tag) != 0;
}

StmtPtr Parser::makeUnitBlock() {
    Token atTok = consume(TokenType::AT, "Expected '@' before '@make.(name)'");
    Token makeTok = consume(TokenType::IDENT, "Expected 'make' after '@'");
    if (makeTok.lexeme != "make")
        throw errRich(diag::Code::E0015_UnknownContainer, makeTok, "expected `make` in `@make.(name)`",
                       "a Make Unit block always opens with the literal word `make` right after '@', "
                       "as in `@make.(UnitName)` — this token is not that keyword",
                       "replace `" + makeTok.lexeme + "` with `make`", "the literal word `make`");
    consume(TokenType::DOT, "Expected '.' after '@make'");
    consume(TokenType::LPAREN, "Expected '(' after '@make.'");
    Token nameTok = consume(TokenType::IDENT, "Expected a unit name inside '@make.(name)'");
    consume(TokenType::RPAREN, "Expected ')' after Make Unit name");

    auto s = std::make_shared<MakeStmt>();
    s->name = nameTok.lexeme;
    s->line = atTok.line;
    s->kind = ContainerKind::EVERYTHING;

    FrameGuard frame(*this, openBraceIfSameLine(), atTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        if (check(TokenType::IDENT)) {
            std::string word = peek().lexeme;
            if (isMakeWord(word)) {
                advance();
                if (word == "strict") {
                    consume(TokenType::SEMICOLON, "Expected ';' after 'strict'");
                    s->strict = true;
                    continue;
                }
                if (word == "kind") {
                    Token v = consume(TokenType::IDENT, "Expected a Make type after 'kind'");
                    s->makeType = v.lexeme;
                    consume(TokenType::SEMICOLON, "Expected ';' after 'kind'");
                    continue;
                }
                if (word == "version" || word == "description") {
                    Token v = consumeStaticText( "Expected a string after Make metadata field");
                    if (word == "version") s->version = v.lexeme;
                    else s->description = v.lexeme;
                    consume(TokenType::SEMICOLON, "Expected ';' after Make metadata");
                    continue;
                }
                // Capability names may themselves be Rin keywords (e.g. `container`, `loop`, `function`).
                // Accept their lexeme without reserving these words globally.
                if (!(check(TokenType::IDENT) || check(TokenType::CONTAINER) || check(TokenType::FOR) ||
                      check(TokenType::WHILE) || check(TokenType::FUN) || check(TokenType::RETURN) ||
                      check(TokenType::PRINT) || check(TokenType::TEXT) || check(TokenType::PIPE_KW))) {
                    throw errRich(diag::Code::E0012_MissingToken, peek(),
                                  "Expected a capability or name after Make directive",
                                  "`" + word + "` inside a `@make` block must be followed by exactly "
                                  "one capability/name token (an identifier, or one of the reserved "
                                  "words that are also valid capability names, e.g. `container`, "
                                  "`loop`, `function`)",
                                  "add a single capability or name token right after `" + word + "`",
                                  "a capability or name token");
                }
                Token value = advance();
                std::vector<std::string>* dst = nullptr;
                if (word == "use") dst = &s->uses;
                else if (word == "need") dst = &s->needs;
                else if (word == "allow") dst = &s->allows;
                else if (word == "deny") dst = &s->denies;
                else if (word == "input") dst = &s->inputs;
                else if (word == "output") dst = &s->outputs;
                else if (word == "public") dst = &s->publics;
                else if (word == "private") dst = &s->privates;
                pushUnique(*dst, value.lexeme);
                consume(TokenType::SEMICOLON, "Expected ';' after Make directive");
                continue;
            }
        }
        s->body.push_back(declaration());
    }

    consumeEndTag("make", atTok.line, s->name);
    return s;
}

// ============================================================================
//  @Container.TB( ... )  — Tool/Template Builder (docs/CONTAINER_TB.md)
//  سكّر نحوي يُحوَّل هنا إلى بنى موجودة (حاوية make + link + import + let) فلا يتغيّر سلوك أي برنامج قديم.
//    @import key;                 -> link to=key;           (استدعاء مكتبة بمفتاحها السهل easy_key)
//    @import "./x.rin";           -> @import "./x.rin";     (مسار ملف)
//    #token.name = expr;          -> let name = expr;       (رمز/ثابت قالب، يُسجَّل أيضاً في __tb.tokens)
//    [[ #import ./a.rin; #import ./b.cpp ]];   -> استيراد ملفات rin (تُنفَّذ) / ملفات C++ (تُسجَّل في __tb.native)
//    @make.Name                   -> اسم الأداة (= اسم الحاوية الناتجة)
//    let / for / from / fun ...   -> كما هي
//  القاعدة: يجب أن يكون الاستدعاء أول عبارة في الملف (لا في آخره ولا بعد الأداة ولا داخل كتلة).
// ============================================================================
StmtPtr Parser::containerTBBlock() {
    const size_t startIdx = current;
    Token atTok = consume(TokenType::AT, "Expected '@' before 'Container.TB('");
    advance(); advance(); advance(); // Container . TB
    if (startIdx != 0) {
        throw errRich(diag::Code::E0015_UnknownContainer, atTok,
                      "`@Container.TB(` must be the first statement in the file",
                      "a Tool/Template Builder defines the whole tool, so it has to be called on the very first line "
                      "(only comments may come before it) — not at the end, not after the tool, and not inside another block",
                      "move `@Container.TB( ... )` to the top of the file",
                      "`@Container.TB(` as the first statement");
    }
    consume(TokenType::LPAREN, "Expected '(' after '@Container.TB'");

    auto lower = [](std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; };
    auto endsWith = [&](const std::string& s, const std::string& suf) {
        return s.size() >= suf.size() && lower(s.substr(s.size() - suf.size())) == suf;
    };
    auto isNativeSrc = [&](const std::string& p) {
        for (const char* e : {".cpp", ".cc", ".cxx", ".c", ".hpp", ".h"}) if (endsWith(p, e)) return true;
        return false;
    };
    auto isHashWord = [&](const Token& t, const char* w) {
        return t.type == TokenType::IDENT && t.lexeme.size() == std::strlen(w) + 1 && t.lexeme[0] == '#' && lower(t.lexeme.substr(1)) == w;
    };
    // مسار بلا اقتباس (./a/b.rin): الرموز المتلاصقة (نفس السطر وبلا مسافات) حتى ; , ] ) — أو نص بين علامتي اقتباس
    auto readPath = [&](const Token& kw) -> std::string {
        if (check(TokenType::STRING)) return consumeStaticText("Expected a path string").lexeme;
        std::string path;
        const Token* prev = nullptr;
        while (!isAtEnd()) {
            const Token& t = peek();
            if (t.type == TokenType::SEMICOLON || t.type == TokenType::COMMA || t.type == TokenType::RBRACKET || t.type == TokenType::RPAREN) break;
            if (t.line != kw.line) break;
            if (prev && (t.line != prev->line || t.col != prev->endCol)) break;
            path += t.lexeme; prev = &t; advance();
        }
        if (path.empty())
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected a file path after `#import`",
                          "`#import ./file.rin;` names a Rin file (or a C++ source such as `./logic.cpp`) to bring into the tool",
                          "write the path right after `#import`, e.g. `#import ./main.rin;`", "a file path");
        return path;
    };

    std::vector<StmtPtr> front, rest;
    std::vector<std::string> tokenNames, libKeys, rinFiles, nativeFiles;
    std::string toolName, easyKey, mask;
    int makeLine = atTok.line;
    bool userCallHook = false;
    std::vector<std::pair<std::string, std::string>> metaVars, cppVars;   // (المفتاح، اسم المتغيّر المؤقت)
    std::vector<std::string> testNames, benchNames;
    std::vector<std::pair<std::string, std::string>> docVars;   // #doc.key = "..." → (المفتاح، المتغيّر المؤقت)
    std::vector<std::pair<std::string, std::string>> typeVars;   // #type.name = ""|()|[]|{}|bool|any → (الاسم، النوع: text/number/bool/array/map/any)
    std::vector<Token> typeToks;
    std::vector<std::pair<std::string, std::string>> tplVars;   // #template.name = "... {{x}} ..." → (الاسم، المتغيّر المؤقت)
    std::vector<std::string> linkInfos;   // وصف كل #link كحرفية خريطة Rin → __tb["links"]
    std::string inlineVar;   // #cpp.inline = "..." (مصدر C++ مضمَّن)

    auto addFile = [&](const std::string& path, int line) {
        if (isNativeSrc(path)) { nativeFiles.push_back(path); return; }
        auto lit = std::make_shared<LiteralExpr>();
        lit->kind = LiteralExpr::Kind::STRING; lit->str = path; lit->line = line;
        auto st = std::make_shared<ImportStmt>();
        st->path = lit; st->line = line;
        front.push_back(st);
        rinFiles.push_back(path);
    };


    // ---- globs: * ? ** في #import (تُوسَّع وقت التحليل نسبةً لمجلد الملف الحالي) ----
    auto wildMatch = [](const std::string& pat, const std::string& str) {
        size_t p = 0, t = 0, star = std::string::npos, mark = 0;
        while (t < str.size()) {
            if (p < pat.size() && (pat[p] == '?' || pat[p] == str[t])) { ++p; ++t; }
            else if (p < pat.size() && pat[p] == '*') { star = p++; mark = t; }
            else if (star != std::string::npos) { p = star + 1; t = ++mark; }
            else return false;
        }
        while (p < pat.size() && pat[p] == '*') ++p;
        return p == pat.size();
    };
    auto expandGlob = [&](const std::string& pattern) {
        namespace fs = std::filesystem;
        std::vector<std::string> segs, out;
        { std::string cur; for (char c : pattern) { if (c == '/') { if (!cur.empty()) segs.push_back(cur); cur.clear(); } else cur += c; } if (!cur.empty()) segs.push_back(cur); }
        bool abs = !pattern.empty() && pattern[0] == '/';
        fs::path base = abs ? fs::path("/") : (fs::path(file).has_parent_path() ? fs::path(file).parent_path() : fs::path("."));
        std::function<void(size_t, fs::path, std::string)> walk = [&](size_t si, fs::path real, std::string disp) {
            std::error_code ec;
            if (si == segs.size()) { if (fs::is_regular_file(real, ec)) out.push_back(disp); return; }
            const std::string& sg = segs[si];
            auto sub = [&](const std::string& nm) { return disp.empty() ? nm : (disp.back() == '/' ? disp + nm : disp + "/" + nm); };
            if (sg == "**") {
                walk(si + 1, real, disp);
                for (fs::directory_iterator it(real, ec), e; !ec && it != e; it.increment(ec))
                    if (it->is_directory(ec)) walk(si, it->path(), sub(it->path().filename().string()));
                return;
            }
            if (sg.find_first_of("*?") == std::string::npos) { walk(si + 1, real / sg, sub(sg)); return; }
            for (fs::directory_iterator it(real, ec), e; !ec && it != e; it.increment(ec)) {
                std::string nm = it->path().filename().string();
                if (wildMatch(sg, nm)) walk(si + 1, it->path(), sub(nm));
            }
        };
        walk(0, base, abs ? "/" : "");
        std::sort(out.begin(), out.end()); out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    };
    // علامات الاستيراد:  #import --optional ./x.rin;   (الملف المفقود يُتجاهَل بصمت)
    auto readFlags = [&](const Token& kw) {
        bool optional = false;
        while (!isAtEnd()) {
            Token t = peek();
            if (t.line != kw.line) break;
            bool dd = t.lexeme == "--";
            bool two = t.lexeme == "-" && current + 1 < tokens.size() && tokens[current + 1].lexeme == "-" && tokens[current + 1].line == t.line && tokens[current + 1].col == t.endCol;
            if (!dd && !two) break;
            advance(); if (two) advance();
            Token fl = peek();
            if (fl.line != kw.line || fl.type != TokenType::IDENT)
                throw errRich(diag::Code::E0012_MissingToken, fl, "expected a flag name after `--` in `#import`", "import flags are written `--name` before the path",
                              "write `#import --optional ./file.rin;`", "a flag name");
            advance();
            if (lower(fl.lexeme) == "optional") optional = true;
            else throw errRich(diag::Code::E0015_UnknownContainer, fl, "unknown `#import` flag `--" + fl.lexeme + "`", "the supported flag is `--optional` (skip the file if it does not exist)",
                               "use `--optional` or remove the flag", "`--optional`");
        }
        return optional;
    };
    auto importOne = [&](const Token& kw) {
        bool optional = readFlags(kw);
        std::string path = readPath(kw);
        if (path.find_first_of("*?") != std::string::npos) {
            auto matches = expandGlob(path);
            if (matches.empty() && !optional)
                throw errRich(diag::Code::E0015_UnknownContainer, kw, "`#import " + path + "` matched no files",
                              "a glob (`*`, `?`, `**`) is expanded relative to this file's folder when the tool is parsed",
                              "check the pattern, or write `#import --optional " + path + ";` to allow zero matches", "at least one matching file");
            for (auto& m : matches) addFile(m, kw.line);
            return;
        }
        if (optional) {
            namespace fs = std::filesystem; std::error_code ec;
            fs::path base = fs::path(file).has_parent_path() ? fs::path(file).parent_path() : fs::path(".");
            if (!fs::exists(path[0] == '/' ? fs::path(path) : base / path, ec)) return;
        }
        addFile(path, kw.line);
    };

    auto q0 = [](const std::string& x) { std::string o = "\""; for (char c : x) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\""; };
    auto parseSnippet = [&](const std::string& src) {
        auto sStart = g_startStmts; auto sFns = g_endFns; auto sRegs = g_endRegs;   // التحليل الفرعي يمسح هذه المتغيّرات العامة
        Lexer lx(src, file);
        Parser sub(lx.scanTokens(), file);
        auto out = sub.parse();
        g_startStmts = sStart; g_endFns = sFns; g_endRegs = sRegs;
        return out;
    };
    // علامة النوع: "" نص · () رقم · [] مصفوفة · {} خريطة · bool · any (أو كلمات) — تُستعمل في #type وفي `#token.x : TYPE = v`
    auto parseTypeMarker = [&](const Token& nm) -> std::string {
        std::string kind;
            if (check(TokenType::STRING)) {
            Token st = advance();
            if (!st.lexeme.empty()) throw errRich(diag::Code::E0015_UnknownContainer, st, "`#type." + nm.lexeme + "` expects the empty text marker \"\"",
                                                  "the type marker is the EMPTY literal of the type, not a default value", "use `#token." + nm.lexeme + " = ...;` for the default value", "\"\"");
            kind = "text";
        } else if (check(TokenType::LPAREN)) { advance(); consume(TokenType::RPAREN, "Expected ')' — the number marker is ()"); kind = "number"; }
        else if (check(TokenType::LBRACKET)) { advance(); consume(TokenType::RBRACKET, "Expected ']' — the array marker is []"); kind = "array"; }
        else if (check(TokenType::LBRACE)) { advance(); consume(TokenType::RBRACE, "Expected '}' — the map marker is {}"); kind = "map"; }
        else {
            Token w = advance();
            std::string lw = lower(w.lexeme);
            if (lw == "text" || lw == "string" || lw == "str") kind = "text";
            else if (lw == "number" || lw == "num" || lw == "int" || lw == "float") kind = "number";
            else if (lw == "bool" || lw == "boolean" || lw == "true" || lw == "false") kind = "bool";
            else if (lw == "array" || lw == "list") kind = "array";
            else if (lw == "map" || lw == "object") kind = "map";
            else if (lw == "any") kind = "any";
            else throw errRich(diag::Code::E0015_UnknownContainer, w, "unknown type marker `" + w.lexeme + "` in `#type." + nm.lexeme + "`",
                               "a token type is written as its empty literal or a word",
                               "use \"\" (text) · () (number) · [] (array) · {} (map) · bool · any", "a type marker");
        }
        return kind;
    };

    while (!check(TokenType::RPAREN) && !isAtEnd()) {
        // @import key[, key2];  أو  @import "path.rin";
        if (check(TokenType::AT) && checkNext(TokenType::IDENT) && tokens[current + 1].lexeme == "import") {
            Token kw = tokens[current + 1];
            advance(); advance();
            do {
                if (check(TokenType::STRING)) {
                    std::string v = consumeStaticText("Expected a key or path after '@import'").lexeme;
                    if (v.find('/') != std::string::npos || endsWith(v, ".rin") || endsWith(v, ".pia") || isNativeSrc(v)) addFile(v, kw.line);
                    else {
                        auto ln = std::make_shared<LinkStmt>(); ln->target = v; ln->line = kw.line; front.push_back(ln); libKeys.push_back(v);
                    }
                } else {
                    Token k = consume(TokenType::IDENT, "Expected an easy_key after '@import' inside @Container.TB");
                    auto ln = std::make_shared<LinkStmt>(); ln->target = k.lexeme; ln->line = kw.line; front.push_back(ln); libKeys.push_back(k.lexeme);
                }
            } while (match({TokenType::COMMA}));
            consume(TokenType::SEMICOLON, "Expected ';' after @import inside @Container.TB");
            continue;
        }
        // @make.<name>
        if (check(TokenType::AT) && checkNext(TokenType::IDENT) && tokens[current + 1].lexeme == "make" &&
            current + 3 < tokens.size() && tokens[current + 2].type == TokenType::DOT && tokens[current + 3].type == TokenType::IDENT) {
            Token mk = tokens[current + 1];
            advance(); advance(); advance();
            Token nm = advance();
            if (!toolName.empty())
                throw errRich(diag::Code::E0015_UnknownContainer, nm, "`@make.<name>` appears twice in @Container.TB",
                              "one Tool/Template Builder produces exactly one tool, so it has a single `@make.<name>`",
                              "remove the extra `@make." + nm.lexeme + "`", "a single `@make.<name>`");
            toolName = nm.lexeme; makeLine = mk.line;
            match({TokenType::SEMICOLON});
            continue;
        }
        // #token.<name> = expr;
        if (check(TokenType::IDENT) && isHashWord(peek(), "token") && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::DOT) {
            Token kw = advance(); advance();
            Token nm = consume(TokenType::IDENT, "Expected a token name after '#token.'");
            if (std::find(tokenNames.begin(), tokenNames.end(), nm.lexeme) != tokenNames.end())
                throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#token." + nm.lexeme + "` is defined twice in @Container.TB",
                              "each template token has one value, so a second definition would silently overwrite the first",
                              "remove or rename the duplicate `#token." + nm.lexeme + "`", "a unique token name");
            if (match({TokenType::COLON})) {   // #token.name : TYPE = value;
                for (auto& pr : typeVars)
                    if (pr.first == nm.lexeme)
                        throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#type." + nm.lexeme + "` is defined twice in @Container.TB",
                                      "the token already has a type from `#type." + nm.lexeme + "`", "keep one of the two", "a single type");
                typeVars.push_back({nm.lexeme, parseTypeMarker(nm)}); typeToks.push_back(nm);
            }
            consume(TokenType::EQUAL, "Expected '=' after '#token.<name>'");
            auto ls = std::make_shared<LetStmt>();
            ls->name = nm.lexeme; ls->initializer = expression(); ls->line = kw.line;
            consume(TokenType::SEMICOLON, "Expected ';' after '#token.<name> = value'");
            rest.push_back(ls); tokenNames.push_back(nm.lexeme);
            continue;
        }
        // #meta.key = expr;   (version / description / author / ... → __tb["meta"])
        // #cpp.key  = expr;   (std / opt / flags / libs / includes / compiler → خيارات ترجمة C++)
        if (check(TokenType::IDENT) && (isHashWord(peek(), "meta") || isHashWord(peek(), "cpp")) &&
            current + 2 < tokens.size() && tokens[current + 1].type == TokenType::DOT) {
            bool isMeta = isHashWord(peek(), "meta");
            Token kw = advance(); advance();
            Token nm = consume(TokenType::IDENT, isMeta ? "Expected a key after '#meta.'" : "Expected an option after '#cpp.'");
            if (!isMeta) {
                static const char* ok[] = {"std", "opt", "flags", "libs", "includes", "compiler", "inline"};
                bool good = false; for (const char* o : ok) if (nm.lexeme == o) good = true;
                if (!good)
                    throw errRich(diag::Code::E0015_UnknownContainer, nm, "unknown C++ option `#cpp." + nm.lexeme + "`",
                                  "`#cpp.<key>` sets how the tool's C++ sources are compiled",
                                  "use one of: std, opt, flags, libs, includes, compiler, inline", "a known C++ option");
            }
            auto& vec = isMeta ? metaVars : cppVars;
            if (!isMeta && nm.lexeme == "inline" && !inlineVar.empty())
                throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#cpp.inline` is defined twice in @Container.TB",
                              "a second definition would silently overwrite the first", "join the sources into one string", "a single #cpp.inline");
            for (auto& pr : vec)
                if (pr.first == nm.lexeme)
                    throw errRich(diag::Code::E0015_UnknownContainer, nm, std::string("`") + (isMeta ? "#meta." : "#cpp.") + nm.lexeme + "` is defined twice in @Container.TB",
                                  "a second definition would silently overwrite the first", "remove the duplicate", "a unique key");
            consume(TokenType::EQUAL, "Expected '=' after the key");
            auto ls = std::make_shared<LetStmt>();
            ls->name = std::string(isMeta ? "__tbm_" : "__tbc_") + nm.lexeme; ls->initializer = expression(); ls->line = kw.line;
            consume(TokenType::SEMICOLON, "Expected ';' after the value");
            rest.push_back(ls);
            if (!isMeta && nm.lexeme == "inline") inlineVar = ls->name;   // مصدر مضمَّن لا خيار ترجمة
            else vec.push_back({nm.lexeme, ls->name});
            continue;
        }
        // #type.name = "" | () | [] | {} | bool | any   → يقيّد نوع الرمز: "" نص · () رقم · [] مصفوفة · {} خريطة · bool منطقي · any بلا قيد
        if (check(TokenType::IDENT) && isHashWord(peek(), "type") && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::DOT) {
            advance(); advance();
            Token nm = consume(TokenType::IDENT, "Expected a token name after '#type.'");
            for (auto& pr : typeVars)
                if (pr.first == nm.lexeme)
                    throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#type." + nm.lexeme + "` is defined twice in @Container.TB",
                                  "a second type would silently replace the first", "remove the duplicate", "a unique #type name");
            consume(TokenType::EQUAL, "Expected '=' after '#type.<name>'");
            std::string kind = parseTypeMarker(nm);
            consume(TokenType::SEMICOLON, "Expected ';' after the type marker");
            typeVars.push_back({nm.lexeme, kind}); typeToks.push_back(nm);
            continue;
        }
        // #env.name [: TYPE] = $VAR [?? default];   |   #env.name = !$VAR;  (إلزامي: خطأ إن لم يُضبط)
        if (check(TokenType::IDENT) && isHashWord(peek(), "env") && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::DOT) {
            Token kw = advance(); advance();
            Token nm = consume(TokenType::IDENT, "Expected a token name after '#env.'");
            if (std::find(tokenNames.begin(), tokenNames.end(), nm.lexeme) != tokenNames.end())
                throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#env." + nm.lexeme + "` is defined twice in @Container.TB",
                              "each template token has one value", "remove or rename the duplicate", "a unique token name");
            std::string kind;
            if (match({TokenType::COLON})) { kind = parseTypeMarker(nm); typeVars.push_back({nm.lexeme, kind}); typeToks.push_back(nm); }
            consume(TokenType::EQUAL, "Expected '=' after '#env.<name>'");
            bool required = match({TokenType::BANG});
            if (!check(TokenType::PRINT))
                throw errRich(diag::Code::E0012_MissingToken, peek(), "expected `$NAME` after `#env." + nm.lexeme + " =`",
                              "`$NAME` reads the environment variable NAME; `!$NAME` makes it required",
                              "write `#env." + nm.lexeme + " = $NAME ?? default;` or `= !$NAME;`", "`$NAME`");
            advance();
            Token var = consume(TokenType::IDENT, "Expected an environment variable name after '$'");
            bool hasDefault = false;
            auto ls = std::make_shared<LetStmt>();
            ls->name = nm.lexeme; ls->line = kw.line;
            if (!required && ((check(TokenType::QUESTION) && checkNext(TokenType::QUESTION)) || peek().lexeme == "??")) {
                if (peek().lexeme == "??") advance(); else { advance(); advance(); }
                ls->initializer = expression(); hasDefault = true;
            } else {
                auto nl = std::make_shared<LiteralExpr>(); nl->kind = LiteralExpr::Kind::NIL; nl->line = kw.line; ls->initializer = nl;
            }
            consume(TokenType::SEMICOLON, "Expected ';' after the #env value");
            rest.push_back(ls); tokenNames.push_back(nm.lexeme);
            // تعيين القيمة من البيئة (بعد الافتراضي): التحويل بحسب النوع المعلَن أو نوع الافتراضي
            std::string conv = kind == "number" ? "v = toNumber(v);" : kind == "bool" ? "v = (v == \"true\" or v == \"1\");" :
                               (kind.empty() && hasDefault) ? "if (type(" + nm.lexeme + ") == \"number\") { v = toNumber(v); } if (type(" + nm.lexeme + ") == \"bool\") { v = (v == \"true\" or v == \"1\"); }" : "";
            std::string src = required
                ? "if (Env.has(" + q0(var.lexeme) + ") == false) { fail(\"@Container.TB: required environment variable " + var.lexeme + " (#env." + nm.lexeme + ") is not set\"); }\n"
                : "";
            src += "if (Env.has(" + q0(var.lexeme) + ")) { let v = Env.get(" + q0(var.lexeme) + "); " + conv + " " + nm.lexeme + " = v; }\n";
            for (auto& st : parseSnippet(src)) rest.push_back(st);
            continue;
        }
        // #link Target [--readonly] [--only a,b] [--except a,b] [--prefix p_] [--rename local=name,...];
        // #link --id "ident";    #link --file "./x.rin" [--as ns];     — ربط حاوية (عادية/Group/Volume/...) حياً بالأداة
        if (check(TokenType::IDENT) && isHashWord(peek(), "link")) {
            Token kw = advance();
            auto ln = std::make_shared<LinkStmt>(); ln->line = kw.line;
            std::string target, fileAlias; bool hasTarget = false;
            auto isDD = [&]() { return peek().lexeme == "--" || (peek().lexeme == "-" && current + 1 < tokens.size() && tokens[current + 1].lexeme == "-" && tokens[current + 1].line == peek().line && tokens[current + 1].col == peek().endCol); };
            auto word = [&](const char* what) -> Token {
                Token t = advance();
                bool ok = !t.lexeme.empty() && (std::isalpha((unsigned char)t.lexeme[0]) || t.lexeme[0] == '_' || t.type == TokenType::STRING);
                if (!ok) throw errRich(diag::Code::E0012_MissingToken, t, std::string("expected ") + what + " in `#link`", "a link option needs a name or value", "check the `#link` syntax", what);
                return t;
            };
            auto nameList = [&](std::vector<std::string>& dst) {
                dst.push_back(word("a member name").lexeme);
                while (check(TokenType::COMMA)) { advance(); dst.push_back(word("a member name").lexeme); }
            };
            while (!check(TokenType::SEMICOLON) && !check(TokenType::RPAREN) && !isAtEnd()) {
                if (isDD()) {
                    if (peek().lexeme == "--") advance(); else { advance(); advance(); }
                    Token fl = word("an option name"); std::string f = lower(fl.lexeme);
                    if (f == "readonly") ln->readOnly = true;
                    else if (f == "id") ln->byId = word("an id string").lexeme;
                    else if (f == "file") ln->filePath = word("a file path string").lexeme;
                    else if (f == "as") fileAlias = word("a namespace name").lexeme;
                    else if (f == "only") nameList(ln->only);
                    else if (f == "except") nameList(ln->except);
                    else if (f == "prefix") ln->prefix = word("a prefix").lexeme;
                    else if (f == "rename") {
                        do { if (check(TokenType::COMMA)) advance();
                             std::string loc = word("a local name").lexeme; consume(TokenType::EQUAL, "Expected '=' in --rename local=name");
                             ln->rename.push_back({loc, word("a target member name").lexeme}); } while (check(TokenType::COMMA));
                    } else throw errRich(diag::Code::E0015_UnknownContainer, fl, "unknown `#link` option `--" + fl.lexeme + "`",
                                         "supported: --readonly --only --except --prefix --rename --id --file --as",
                                         "use one of the supported options", "a `#link` option");
                } else if (!hasTarget && (check(TokenType::IDENT) || check(TokenType::STRING))) {
                    Token t = advance(); target = t.lexeme; hasTarget = true;
                    while (check(TokenType::DOT)) { advance(); target += "." + word("a name after '.'").lexeme; }
                } else {
                    throw errRich(diag::Code::E0012_MissingToken, peek(), "unexpected `" + peek().lexeme + "` in `#link`", "a link names one target and `--options`",
                                  "write `#link Name --readonly;`", "a container name or `--option`");
                }
            }
            consume(TokenType::SEMICOLON, "Expected ';' after #link");
            int kinds = (hasTarget ? 1 : 0) + (!ln->byId.empty() ? 1 : 0) + (!ln->filePath.empty() ? 1 : 0);
            if (kinds != 1)
                throw errRich(diag::Code::E0015_UnknownContainer, kw, "`#link` needs exactly one of: a container name, `--id`, or `--file`",
                              "it links one thing", "write `#link Name;` or `#link --id \"x\";` or `#link --file \"./x.rin\";`", "one link target");
            ln->target = target; ln->alias = fileAlias;
            front.push_back(ln);
            auto qq = [&](const std::string& x) { return q0(x); };
            auto arrOf = [&](const std::vector<std::string>& v) { std::string o = "["; for (size_t i = 0; i < v.size(); ++i) o += (i ? ", " : "") + qq(v[i]); return o + "]"; };
            linkInfos.push_back("{\"target\": " + qq(target) + ", \"id\": " + qq(ln->byId) + ", \"file\": " + qq(ln->filePath) + ", \"readonly\": " + (ln->readOnly ? "true" : "false") +
                                ", \"only\": " + arrOf(ln->only) + ", \"except\": " + arrOf(ln->except) + ", \"prefix\": " + qq(ln->prefix) + "}");
            continue;
        }
        // #template.name = "... {{token}} ..." ;   قالب نصي يُعرض بقيم الرموز: Tool.render_template("name")
        if (check(TokenType::IDENT) && (isHashWord(peek(), "template") || isHashWord(peek(), "tmpl")) && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::DOT) {
            Token kw = advance(); advance();
            Token nm = consume(TokenType::IDENT, "Expected a template name after '#template.'");
            for (auto& pr : tplVars)
                if (pr.first == nm.lexeme)
                    throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#template." + nm.lexeme + "` is defined twice in @Container.TB",
                                  "a second template would silently replace the first", "remove the duplicate", "a unique template name");
            consume(TokenType::EQUAL, "Expected '=' after '#template.<name>'");
            auto ls = std::make_shared<LetStmt>();
            ls->name = "__tbt_" + nm.lexeme; ls->initializer = expression(); ls->line = kw.line;
            consume(TokenType::SEMICOLON, "Expected ';' after the template text");
            rest.push_back(ls); tplVars.push_back({nm.lexeme, ls->name});
            continue;
        }
        // #doc.key = "text";   (key = tool | اسم رمز | اسم دالة Rin | اسم دالة C++)  → __tb["docs"] وأدوات docs()/lint()
        if (check(TokenType::IDENT) && isHashWord(peek(), "doc") && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::DOT) {
            Token kw = advance(); advance();
            Token nm = consume(TokenType::IDENT, "Expected a name after '#doc.'");
            for (auto& pr : docVars)
                if (pr.first == nm.lexeme)
                    throw errRich(diag::Code::E0015_UnknownContainer, nm, "`#doc." + nm.lexeme + "` is defined twice in @Container.TB",
                                  "a second definition would silently overwrite the first", "remove the duplicate", "a unique #doc key");
            consume(TokenType::EQUAL, "Expected '=' after '#doc.<name>'");
            auto ls = std::make_shared<LetStmt>();
            ls->name = "__tbd_" + nm.lexeme; ls->initializer = expression(); ls->line = kw.line;
            consume(TokenType::SEMICOLON, "Expected ';' after the doc text");
            rest.push_back(ls); docVars.push_back({nm.lexeme, ls->name});
            continue;
        }
        // #bench "name" { ... }  → قياس زمن؛ يُشغَّل بـ Tool.bench(rounds)
        if (check(TokenType::IDENT) && isHashWord(peek(), "bench")) {
            Token kw = advance();
            std::string bn = consumeStaticText("Expected a bench name string after '#bench'").lexeme;
            consume(TokenType::LBRACE, "Expected '{' to open the #bench body");
            auto fn = std::make_shared<FunctionStmt>();
            fn->name = "__tbbench_" + std::to_string(benchNames.size() + 1); fn->line = kw.line;
            fn->body = block();
            rest.push_back(fn); benchNames.push_back(bn);
            continue;
        }
        // #test "name" { ... }  → دالة اختبار تُشغَّل بـ Tool.selftest()
        if (check(TokenType::IDENT) && isHashWord(peek(), "test")) {
            Token kw = advance();
            std::string tn = consumeStaticText("Expected a test name string after '#test'").lexeme;
            consume(TokenType::LBRACE, "Expected '{' to open the #test body");
            auto fn = std::make_shared<FunctionStmt>();
            fn->name = "__tbtest_" + std::to_string(testNames.size() + 1); fn->line = kw.line;
            fn->body = block();
            rest.push_back(fn); testNames.push_back(tn);
            continue;
        }
        // #import ./file;   (مفرد)
        if (check(TokenType::IDENT) && isHashWord(peek(), "import")) {
            Token kw = advance();
            importOne(kw);
            match({TokenType::SEMICOLON});
            continue;
        }
        // [[ #import ./a.rin; #import ./b.cpp ]];
        if (check(TokenType::LBRACKET) && checkNext(TokenType::LBRACKET) && current + 2 < tokens.size() && isHashWord(tokens[current + 2], "import")) {
            advance(); advance();
            while (!isAtEnd() && !(check(TokenType::RBRACKET) && checkNext(TokenType::RBRACKET))) {
                if (!(check(TokenType::IDENT) && isHashWord(peek(), "import")))
                    throw errRich(diag::Code::E0011_UnexpectedToken, peek(), "only `#import ...;` entries are allowed inside `[[ ... ]]`",
                                  "the double-bracket list in @Container.TB holds the tool's files: Rin files (executed) and C++ sources (registered)",
                                  "write `#import ./file.rin;` (or `./file.cpp`)", "`#import <path>`");
                Token kw = advance();
                importOne(kw);
                match({TokenType::SEMICOLON, TokenType::COMMA});
            }
            consume(TokenType::RBRACKET, "Expected ']]' to close the import list");
            consume(TokenType::RBRACKET, "Expected ']]' to close the import list");
            match({TokenType::SEMICOLON});
            continue;
        }
        if (check(TokenType::IDENT) && peek().lexeme == "on" && current + 1 < tokens.size() && tokens[current + 1].lexeme == "call") userCallHook = true;
        auto st = declaration();
        if (auto m = std::dynamic_pointer_cast<MaskStmt>(st); m && m->easyKey) {
            auto lit = std::dynamic_pointer_cast<LiteralExpr>(m->value);
            if (!lit || lit->kind != LiteralExpr::Kind::STRING || lit->str.empty())
                throw err(diag::Code::E0013_InvalidExpression, previous(), "easy_key يجب أن يكون نصاً حرفياً غير فارغ، مثال: easy_key = \"main\";");
            easyKey = lit->str;
        } else if (auto m = std::dynamic_pointer_cast<MaskStmt>(st)) {
            if (auto lit = std::dynamic_pointer_cast<LiteralExpr>(m->value); lit && lit->kind == LiteralExpr::Kind::STRING) mask = lit->str;
            else rest.push_back(st);
        } else rest.push_back(st);
    }
    consume(TokenType::RPAREN, "Expected ')' to close @Container.TB(");
    match({TokenType::SEMICOLON});

    if (toolName.empty())
        throw errRich(diag::Code::E0015_UnknownContainer, atTok, "@Container.TB has no `@make.<name>`",
                      "the tool needs a name — it becomes the container you call, e.g. `@make.Tool` then `Tool.go()`",
                      "add `@make.<name>` inside the parentheses", "`@make.<name>`");

    // بيانات وصفية قابلة للقراءة: __tb = {name, tokens, libs, imports, native}
    // أسماء خاصة: ما يبدأ أو ينتهي بـ __ (مثل __secret أو cache__) لا يظهر في docs/describe/fn_names/token_map/save_tokens/lint
    auto isPrivate = [](const std::string& n) { return n.size() >= 2 && (n.compare(0, 2, "__") == 0 || n.compare(n.size() - 2, 2, "__") == 0); };
    std::vector<std::string> allTokens = tokenNames, privNames;
    tokenNames.clear();
    for (auto& t : allTokens) { if (isPrivate(t)) privNames.push_back(t); else tokenNames.push_back(t); }
    auto q = [](const std::string& s) {
        std::string o = "\"";
        for (char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += c; } else if (c == '\n') o += "\\n"; else o += c; }
        return o + "\"";
    };
    auto arr = [&](const std::vector<std::string>& v) {
        std::string o = "[";
        for (size_t i = 0; i < v.size(); ++i) { if (i) o += ", "; o += q(v[i]); }
        return o + "]";
    };
    // ملفات C++ فعّالة: تحميل (اكتشاف الدوال) أولاً ليُملأ __tb["functions"]، ثم خُطّاف on call يحوّل Tool.fn(...) غير المعرَّفة إلى C++
    // (ما لم يعرّف المستخدم on call بنفسه)
    std::string metaSrc;
    for (auto& nf : nativeFiles) metaSrc += "__tbCppLoad(" + q(toolName) + ", " + q(nf) + ");\n";
    metaSrc += "let __tb = {\"name\": " + q(toolName) + ", \"tokens\": " + arr(tokenNames) + ", \"libs\": " + arr(libKeys) +
               ", \"imports\": " + arr(rinFiles) + ", \"native\": " + arr(nativeFiles) +
               ", \"functions\": " + (nativeFiles.empty() ? std::string("[]") : "__tbCppFns(" + q(toolName) + ")") +
               ", \"signatures\": " + (nativeFiles.empty() ? std::string("{}") : "__tbCppSigs(" + q(toolName) + ")") +
               ", \"bench\": " + arr(benchNames) +
               ", \"tests\": " + arr(testNames) + ", \"meta\": {}, \"links\": [" + [&]{ std::string j; for (size_t i = 0; i < linkInfos.size(); ++i) j += (i ? ", " : "") + linkInfos[i]; return j; }() + "]};\n";
    if ((!nativeFiles.empty() || !inlineVar.empty()) && !userCallHook)
        metaSrc += "on call(name, args) { return __tbCppCall(" + q(toolName) + ", name, args); }\n";
    // ذيل الأداة (بعد تنفيذ بقية الجسم): قيم #meta و#cpp + الدوال المولَّدة help/tokens/selftest ما لم يعرّفها المستخدم
    std::unordered_set<std::string> userFns;
    for (auto& st : rest) if (auto f = std::dynamic_pointer_cast<FunctionStmt>(st)) userFns.insert(f->name);
    for (size_t i = 0; i < typeVars.size(); ++i)
        if (std::find(allTokens.begin(), allTokens.end(), typeVars[i].first) == allTokens.end())
            throw errRich(diag::Code::E0015_UnknownContainer, typeToks[i], "`#type." + typeVars[i].first + "` refers to no `#token." + typeVars[i].first + "`",
                          "a type constrains a declared template token", "declare `#token." + typeVars[i].first + " = ...;` or fix the name", "an existing token name");
    auto typeKind = [&](const std::string& tn) -> std::string { for (auto& tv : typeVars) if (tv.first == tn && tv.second != "any") return tv.second; return ""; };
    auto rinType = [](const std::string& k) -> std::string { return k == "text" ? "string" : k; };   // اسم النوع كما يُرجعه type()
    std::string tailSrc;
    if (!metaVars.empty()) {
        tailSrc += "__tb[\"meta\"] = {";
        for (size_t i = 0; i < metaVars.size(); ++i) tailSrc += (i ? ", " : "") + q(metaVars[i].first) + ": " + metaVars[i].second;
        tailSrc += "};\n";
    }
    if (!inlineVar.empty())
        tailSrc += "__tbCppInline(" + q(toolName) + ", " + inlineVar + ");\n__tb[\"functions\"] = __tbCppFns(" + q(toolName) + ");\n__tb[\"signatures\"] = __tbCppSigs(" + q(toolName) + ");\n__tb[\"native\"] = " + arr(nativeFiles) + ";\n";
    if (!cppVars.empty()) {
        tailSrc += "__tbCppOpts(" + q(toolName) + ", {";
        for (size_t i = 0; i < cppVars.size(); ++i) tailSrc += (i ? ", " : "") + q(cppVars[i].first) + ": " + cppVars[i].second;
        tailSrc += "});\n";
    }
    {
        auto hasDoc = [&](const std::string& k) { for (auto& d : docVars) if (d.first == k) return true; return false; };
        std::vector<std::string> ruleFns;   // دوال Rin المعرَّفة من المستخدم (بلا المولَّدة/الداخلية)
        for (auto& st : rest) if (auto f = std::dynamic_pointer_cast<FunctionStmt>(st))
            if (f->name.rfind("__tb", 0) != 0) { if (isPrivate(f->name)) privNames.push_back(f->name); else ruleFns.push_back(f->name); }
        auto line = [&](const std::string& l) { tailSrc += l + "\n"; };
        // فحص القيم الافتراضية مقابل #type عند بناء الأداة
        for (auto& tv : typeVars) {
            if (tv.second == "any") continue;
            line("if (type(" + tv.first + ") != " + q(rinType(tv.second)) + ") { fail(\"@Container.TB: token `" + tv.first + "` must be " + tv.second +
                 " (#type." + tv.first + ") but its value is \" + type(" + tv.first + ")); }");
        }
        // خريطة التوثيق
        {
            std::string m = "__tb[\"docs\"] = {";
            for (size_t i = 0; i < docVars.size(); ++i) m += (i ? ", " : "") + q(docVars[i].first) + ": " + docVars[i].second;
            line(m + "};");
        }
        line("fun __tbHas(a, x) { for v in a { if (v == x) { return true; } } return false; }");
        // describe() / describe_json() / docs_save()
        if (!userFns.count("describe")) {
            line("fun describe() { return {\"name\": __tb[\"name\"], \"meta\": __tb[\"meta\"], \"docs\": __tb[\"docs\"], \"tokens\": token_map(), \"types\": token_types(), \"rin_functions\": " + arr(ruleFns) +
                 ", \"cpp_functions\": __tb[\"signatures\"], \"links\": __tb[\"links\"], \"templates\": templates(), \"libs\": __tb[\"libs\"], \"imports\": __tb[\"imports\"], \"tests\": __tb[\"tests\"], \"bench\": __tb[\"bench\"]}; }");
        }
        if (!userFns.count("describe_json")) line("fun describe_json() { return json.stringify(describe()); }");
        // docs(): Markdown كامل
        if (!userFns.count("docs")) {
            line("fun docs() {");
            line("  let nl = \"\\n\";");
            line("  let d = __tb[\"docs\"];");
            line("  let o = \"# \" + __tb[\"name\"] + nl + nl;");
            line("  if (has(d, \"tool\")) { o += d[\"tool\"] + nl + nl; }");
            line("  let mk = keys(__tb[\"meta\"]);");
            line("  for k in mk { o += \"- **\" + k + \"**: \" + __tb[\"meta\"][k] + nl; }");
            line("  if (len(mk) > 0) { o += nl; }");
            if (!tokenNames.empty()) {
                line("  o += \"## Tokens\" + nl + nl;");
                for (auto& t : tokenNames) {
                    { std::string k = typeKind(t);
                      line("  o += \"- `" + t + (k.empty() ? std::string() : ": " + k) + "` = \" + " + t + ";"); }
                    if (hasDoc(t)) line("  o += \" — \" + d[" + q(t) + "];");
                    line("  o += nl;");
                }
                line("  o += nl;");
            }
            if (!ruleFns.empty()) {
                line("  o += \"## Functions\" + nl + nl;");
                for (auto& fn : ruleFns) {
                    line("  o += \"- `" + fn + "()`\";");
                    if (hasDoc(fn)) line("  o += \" — \" + d[" + q(fn) + "];");
                    line("  o += nl;");
                }
                line("  o += nl;");
            }
            line("  let sg = __tb[\"signatures\"];");
            line("  let sk = keys(sg);");
            line("  if (len(sk) > 0) {");
            line("    o += \"## C++\" + nl + nl;");
            line("    for k in sk { o += \"- `\" + k + \"`: `\" + sg[k] + \"`\"; if (has(d, k)) { o += \" — \" + d[k]; } o += nl; }");
            line("    o += nl;");
            line("  }");
            line("  if (len(__tb[\"tests\"]) > 0) { o += \"## Tests\" + nl + nl; for t in __tb[\"tests\"] { o += \"- \" + t + nl; } o += nl; }");
            line("  if (len(__tb[\"bench\"]) > 0) { o += \"## Bench\" + nl + nl; for t in __tb[\"bench\"] { o += \"- \" + t + nl; } o += nl; }");
            line("  return o;");
            line("}");
        }
        if (!userFns.count("docs_save")) line("fun docs_save(path) { writeFile(path, docs()); return path; }");
        // lint(): تحذيرات جودة الأداة
        if (!userFns.count("lint")) {
            line("fun lint() {");
            line("  let w = [];");
            line("  let d = __tb[\"docs\"];");
            if (!hasDoc("tool")) line("  push(w, \"no #doc.tool (describe what the tool is for)\");");
            bool hasVer = false; for (auto& m : metaVars) if (m.first == "version") hasVer = true;
            if (!hasVer) line("  push(w, \"no #meta.version\");");
            for (auto& t : tokenNames) if (!hasDoc(t)) line("  push(w, \"token `" + t + "` has no #doc." + t + "\");");
            for (auto& fn : ruleFns) if (!hasDoc(fn)) line("  push(w, \"function `" + fn + "` has no #doc." + fn + "\");");
            if (testNames.empty()) line("  push(w, \"no #test (add tests, run with selftest())\");");
            std::vector<std::string> known = tokenNames; known.insert(known.end(), ruleFns.begin(), ruleFns.end()); known.push_back("tool");
            line("  let known = " + arr(known) + ";");
            line("  let sk = keys(__tb[\"signatures\"]);");
            line("  for k in sk { if (has(d, k) == false) { push(w, \"C++ function `\" + k + \"` has no #doc.\" + k); } }");
            line("  for k in keys(d) { if (__tbHas(known, k) == false and __tbHas(sk, k) == false) { push(w, \"#doc.\" + k + \" matches no token or function\"); } }");
            line("  for x in w { print \"WARN \" + x; }");
            line("  print \"lint: \" + len(w) + \" warning(s)\";");
            line("  return w;");
            line("}");
        }
        // ---- أدوات الرموز: get/set/with/reset/diff/snapshot/restore ----
        if (!userFns.count("get_token")) {
            line("fun get_token(name) {");
            for (auto& t : allTokens) line("  if (name == " + q(t) + ") { return " + t + "; }");
            line("  return nil;\n}");
        }
        if (!userFns.count("set_token")) {
            line("fun set_token(name, value) {");
            for (auto& t : allTokens) {
                std::string k = typeKind(t);
                line("  if (name == " + q(t) + ") { " + (k.empty() ? std::string() : "if (type(value) != " + q(rinType(k)) + ") { return false; } ") + t + " = value; return true; }");
            }
            line("  return false;\n}");
        }
        if (!userFns.count("with_tokens"))
            line("fun with_tokens(m) { let bad = []; for k in keys(m) { if (set_token(k, m[k]) == false) { push(bad, k); } } return bad; }");
        if (!userFns.count("reset_tokens")) line("fun reset_tokens() { return with_tokens(__tbDefaults); }");
        if (!userFns.count("diff_tokens"))
            line("fun diff_tokens() { let cur = token_map(); let out = {}; for k in keys(cur) { if (cur[k] != __tbDefaults[k]) { out[k] = cur[k]; } } return out; }");
        if (!userFns.count("snapshot")) line("fun snapshot() { return token_map(); }");
        if (!userFns.count("restore")) line("fun restore(snap) { return with_tokens(snap); }");
        // ---- حفظ/تحميل الرموز: JSON وملفات ومتغيّرات البيئة ----
        if (!userFns.count("tokens_json")) line("fun tokens_json() { return json.stringify(token_map()); }");
        if (!userFns.count("save_tokens")) line("fun save_tokens(path) { writeFile(path, tokens_json()); return path; }");
        if (!userFns.count("load_tokens_json")) {
            line("fun load_tokens_json(blob) {");
            line("  let m = nil;");
            line("  try { m = json.parse(blob); } catch (e) { return {\"ok\": false, \"error\": e[\"message\"], \"unknown\": [], \"rejected\": []}; }");
            line("  if (type(m) != \"map\") { return {\"ok\": false, \"error\": \"expected a JSON object\", \"unknown\": [], \"rejected\": []}; }");
            line("  let bad = with_tokens(m);");
            line("  let cur = token_map();");
            line("  let unknown = [];");
            line("  let rejected = [];");
            line("  for k in bad { if (has(cur, k)) { push(rejected, k); } else { push(unknown, k); } }");
            line("  return {\"ok\": true, \"error\": nil, \"unknown\": unknown, \"rejected\": rejected};");
            line("}");
        }
        if (!userFns.count("load_tokens")) {
            line("fun load_tokens(path) {");
            line("  if (fileExists(path) == false) { return {\"ok\": false, \"error\": \"file not found: \" + path, \"unknown\": [], \"rejected\": []}; }");
            line("  return load_tokens_json(readFile(path));");
            line("}");
        }
        if (!userFns.count("load_env")) {
            line("fun load_env(prefix) {");
            line("  let applied = [];");
            for (auto& t : tokenNames) {
                std::string up; for (char c : t) up += (char)std::toupper((unsigned char)c);
                line("  if (Env.has(prefix + " + q(up) + ")) {");
                line("    let v = Env.get(prefix + " + q(up) + ");");
                line("    if (type(" + t + ") == \"number\") { v = toNumber(v); }");
                line("    if (type(" + t + ") == \"bool\") { v = (v == \"true\" or v == \"1\"); }");
                line("    if (type(v) == type(" + t + ")) { " + t + " = v; push(applied, " + q(t) + "); }");
                line("  }");
            }
            line("  return applied;");
            line("}");
        }
        // ---- القوالب {{ }}: tpl / tpl_with / tpl_strict / render_template / templates / render_all ----
        line("fun __tbVars() { let v = token_map(); v[\"meta\"] = __tb[\"meta\"]; v[\"tool\"] = __tb[\"name\"]; return v; }");
        if (!userFns.count("tpl")) line("fun tpl(s) { return __tbRender(s, __tbVars(), false, templates()); }");
        if (!userFns.count("tpl_strict")) line("fun tpl_strict(s) { return __tbRender(s, __tbVars(), true, templates()); }");
        if (!userFns.count("tpl_with"))
            line("fun tpl_with(s, extra) { let v = __tbVars(); for k in keys(extra) { v[k] = extra[k]; } return __tbRender(s, v, false, templates()); }");
        {
            std::string m = "fun templates() { return {";
            for (size_t i = 0; i < tplVars.size(); ++i) m += (i ? ", " : "") + q(tplVars[i].first) + ": " + tplVars[i].second;
            if (!userFns.count("templates")) line(m + "}; }");
        }
        if (!userFns.count("render_template"))
            line("fun render_template(name) { let t = templates(); if (has(t, name) == false) { fail(\"@Container.TB: no #template.\" + name); } return tpl_strict(t[name]); }");
        if (!userFns.count("render_template_with"))
            line("fun render_template_with(name, extra) { let t = templates(); if (has(t, name) == false) { fail(\"@Container.TB: no #template.\" + name); } return tpl_with(t[name], extra); }");
        if (!userFns.count("render_all"))
            line("fun render_all() { let t = templates(); let o = {}; for k in keys(t) { o[k] = tpl(t[k]); } return o; }");
        // ---- tmpl: مرادفات tpl + عرض من/إلى ملفات ----
        if (!userFns.count("tmpl")) line("fun tmpl(s) { return tpl(s); }");
        if (!userFns.count("tmpl_strict")) line("fun tmpl_strict(s) { return tpl_strict(s); }");
        if (!userFns.count("tmpl_with")) line("fun tmpl_with(s, extra) { return tpl_with(s, extra); }");
        if (!userFns.count("tmpl_file"))
            line("fun tmpl_file(path) { if (fileExists(path) == false) { fail(\"@Container.TB: template file not found: \" + path); } return tpl_strict(readFile(path)); }");
        if (!userFns.count("tmpl_file_with"))
            line("fun tmpl_file_with(path, extra) { if (fileExists(path) == false) { fail(\"@Container.TB: template file not found: \" + path); } return tpl_with(readFile(path), extra); }");
        if (!userFns.count("render_to"))
            line("fun render_to(name, path) { writeFile(path, render_template(name)); return path; }");
        // ---- الروابط: links / linked ----
        if (!userFns.count("link_list")) line("fun link_list() { return __tb[\"links\"]; }");
        if (!userFns.count("linked"))
            line("fun linked(name) { for l in __tb[\"links\"] { if (l[\"target\"] == name or l[\"id\"] == name) { return true; } } return false; }");
        // ---- الرسم بـ piano / indsin: يتطلب @import "piano"; في البرنامج ----
        if (!userFns.count("draw")) line("fun draw(w, theme) { return pn_tool_scene([describe()], w, {\"theme\": theme, \"title\": __tb[\"name\"]}); }");
        if (!userFns.count("draw_graph")) line("fun draw_graph(w, theme) { return pn_tool_scene([describe()], w, {\"theme\": theme, \"title\": __tb[\"name\"], \"graph\": true}); }");
        if (!userFns.count("draw_uri")) line("fun draw_uri(w, theme) { return pn_data_uri(draw(w, theme)); }");
        if (!userFns.count("draw_graph_uri")) line("fun draw_graph_uri(w, theme) { return pn_data_uri(draw_graph(w, theme)); }");
        if (!userFns.count("draw_save")) line("fun draw_save(path) { pn_save(draw_graph(460, \"dark\"), path); return path; }");
        if (!userFns.count("draw_text")) line("fun draw_text() { return pn_tool_text(describe(), {}); }");
        if (!userFns.count("draw_print")) line("fun draw_print() { return pn_tool_print([describe()], {}); }");
        // ---- أنواع الرموز: token_type / token_types / validate ----
        if (!userFns.count("token_types")) {
            std::string m = "fun token_types() { return {";
            for (size_t i = 0; i < tokenNames.size(); ++i) { std::string k = typeKind(tokenNames[i]); m += (i ? ", " : "") + q(tokenNames[i]) + ": " + q(k.empty() ? "any" : k); }
            line(m + "}; }");
        }
        if (!userFns.count("token_type")) line("fun token_type(name) { return token_types()[name]; }");
        if (!userFns.count("validate")) {
            line("fun validate() {");
            line("  let w = [];");
            for (auto& tv : typeVars) {
                if (tv.second == "any") continue;
                line("  if (type(" + tv.first + ") != " + q(rinType(tv.second)) + ") { push(w, \"token `" + tv.first + "` must be " + tv.second + " but is \" + type(" + tv.first + ")); }");
            }
            line("  for x in w { print \"INVALID \" + x; }");
            line("  return w;");
            line("}");
        }
        if (!userFns.count("private_names")) line("fun private_names() { return " + arr(privNames) + "; }");
        // ---- أدوات الاستكشاف ----
        if (!userFns.count("fn_names"))
            line("fun fn_names() { let o = []; for n in " + arr(ruleFns) + " { push(o, n); } for k in keys(__tb[\"signatures\"]) { push(o, k); } return o; }");
        if (!userFns.count("tool_version")) line("fun tool_version() { return __tb[\"meta\"][\"version\"]; }");
        if (!userFns.count("tool_info")) {
            line("fun tool_info() {");
            line("  let v = __tb[\"meta\"][\"version\"];");
            line("  if (v == nil) { v = \"?\"; }");
            line("  return __tb[\"name\"] + \" v\" + v + \" — \" + len(__tb[\"tokens\"]) + \" tokens, \" + " + std::to_string(ruleFns.size()) +
                 " + \" functions, \" + len(keys(__tb[\"signatures\"])) + \" C++, \" + len(__tb[\"tests\"]) + \" tests\";");
            line("}");
        }
        // ---- ci(): اختبارات + lint في نداء واحد (تُرجع خريطة، ok=false إن فشل اختبار) ----
        if (!userFns.count("ci")) {
            line("fun ci() {");
            line("  let ok = true;");
            line("  let tr = nil;");
            if (!testNames.empty() || userFns.count("selftest")) {
                line("  tr = selftest();");
                line("  if (tr[\"failed\"] > 0) { ok = false; }");
            }
            line("  let vp = validate();");
            line("  if (len(vp) > 0) { ok = false; }");
            line("  let w = lint();");
            line("  print \"ci: \" + (ok ? \"PASS\" : \"FAIL\");");
            line("  return {\"ok\": ok, \"tests\": tr, \"warnings\": len(w)};");
            line("}");
        }
    }
    if (!userFns.count("token_map")) {
        tailSrc += "fun token_map() { return {";
        for (size_t i = 0; i < tokenNames.size(); ++i) tailSrc += (i ? ", " : "") + q(tokenNames[i]) + ": " + tokenNames[i];
        tailSrc += "}; }\n";
    }
    if (!benchNames.empty() && !userFns.count("bench")) {
        tailSrc += "fun bench(rounds) {\n  let out = {};\n";
        for (size_t i = 0; i < benchNames.size(); ++i) {
            std::string fn = "__tbbench_" + std::to_string(i + 1);
            tailSrc += "  let t" + std::to_string(i) + " = time.ms();\n  let i" + std::to_string(i) + " = 0;\n  while (i" + std::to_string(i) + " < rounds) { " + fn + "(); i" +
                       std::to_string(i) + " += 1; }\n  out[" + q(benchNames[i]) + "] = time.ms() - t" + std::to_string(i) + ";\n  print \"BENCH \" + " +
                       q(benchNames[i]) + " + \": \" + out[" + q(benchNames[i]) + "] + \" ms / \" + rounds + \" rounds\";\n";
        }
        tailSrc += "  return out;\n}\n";
    }
    if (!userFns.count("help")) {
        tailSrc += "fun help() {\n  print \"tool \" + __tb[\"name\"];\n"
                   "  for k in keys(__tb[\"meta\"]) { print \"  \" + k + \": \" + __tb[\"meta\"][k]; }\n"
                   "  let t = token_map();\n  for k in keys(t) { print \"  #token.\" + k + \" = \" + t[k]; }\n"
                   "  if (len(__tb[\"libs\"]) > 0) { print \"  libs: \" + join(__tb[\"libs\"], \", \"); }\n"
                   "  if (len(__tb[\"imports\"]) > 0) { print \"  files: \" + join(__tb[\"imports\"], \", \"); }\n"
                   "  for k in keys(__tb[\"signatures\"]) { print \"  C++ \" + k + \": \" + __tb[\"signatures\"][k]; }\n"
                   "  if (len(__tb[\"bench\"]) > 0) { print \"  bench: \" + join(__tb[\"bench\"], \", \"); }\n"
                   "  if (len(__tb[\"tests\"]) > 0) { print \"  tests: \" + join(__tb[\"tests\"], \", \"); }\n"
                   "  return nil;\n}\n";
    }
    if (!testNames.empty() && !userFns.count("selftest")) {
        tailSrc += "fun selftest() {\n  let passed = 0;\n  let failures = [];\n";
        for (size_t i = 0; i < testNames.size(); ++i) {
            std::string fn = "__tbtest_" + std::to_string(i + 1);
            tailSrc += "  try { " + fn + "(); passed += 1; print \"OK   \" + " + q(testNames[i]) + "; } "
                       "catch (e) { push(failures, " + q(testNames[i]) + "); print \"FAIL \" + " + q(testNames[i]) + " + \": \" + e[\"message\"]; }\n";
        }
        tailSrc += "  print \"tests: \" + passed + \"/\" + " + std::to_string(testNames.size()) + " + \" passed\";\n";
        tailSrc += "  return {\"total\": " + std::to_string(testNames.size()) + ", \"passed\": passed, \"failed\": len(failures), \"failures\": failures};\n}\n";
    }
    {   // حقول وصفية إضافية لـ __tb (تقرؤها وسوم indsin مثل <ToolView> عبر container.get(name, "__tb"))
        std::string ty = "{";
        bool firstTy = true;
        for (auto& t : tokenNames) { std::string k = typeKind(t); ty += std::string(firstTy ? "" : ", ") + q(t) + ": " + q(k.empty() ? "any" : k); firstTy = false; }
        ty += "}";
        std::vector<std::string> pubFns;
        for (auto& st : rest) if (auto f = std::dynamic_pointer_cast<FunctionStmt>(st))
            if (f->name.rfind("__tb", 0) != 0 && !isPrivate(f->name)) pubFns.push_back(f->name);
        tailSrc += "__tb[\"types\"] = " + ty + ";\n__tb[\"rin_functions\"] = " + arr(pubFns) + ";\n";
        if (!userFns.count("templates") || true) tailSrc += "__tb[\"template_names\"] = keys(templates());\n";
    }
    tailSrc += "let __tbDefaults = token_map();\n";   // آخر الذيل: بعد تعريف كل الدوال المولَّدة
    std::vector<StmtPtr> metaStmts, tailStmts;
    {
        auto sStart = g_startStmts; auto sFns = g_endFns; auto sRegs = g_endRegs; // التحليل الفرعي يمسح هذه المتغيّرات العامة
        Lexer lx(metaSrc, file);
        Parser sub(lx.scanTokens(), file);
        metaStmts = sub.parse();
        if (!tailSrc.empty()) {
            Lexer lx2(tailSrc, file);
            Parser sub2(lx2.scanTokens(), file);
            tailStmts = sub2.parse();
        }
        g_startStmts = sStart; g_endFns = sFns; g_endRegs = sRegs;
    }

    auto s = std::make_shared<ContainerStmt>();
    s->name = toolName; s->mask = mask; s->easyKey = easyKey; s->line = makeLine;
    s->kind = ContainerKind::EVERYTHING;
    for (auto& x : front) s->body.push_back(x);
    for (auto& x : metaStmts) s->body.push_back(x);
    for (auto& x : rest) s->body.push_back(x);
    for (auto& x : tailStmts) s->body.push_back(x);
    return s;
}

StmtPtr Parser::atBlock() {
    Token atTok = previous(); // '@'
    // اختصار الاسم والنوع (docs/shorthand.md): '@app.doc' ≡ '@container.doc=app' — الاسم أولاً ثم '.' ثم النوع، بلا مسافات.
    // الأنواع: doc table data api pipe sql list datalist object portal block sticker aukt chatbot make · container (عامة).
    // لا يُفعَّل إن كان الاسم نفسه كلمة وسم معروفة (doc/table/make/Rin/...) كي لا يتغيّر معنى '@Rin.make' و'@table.doc' القديمة؛
    // لاسم يطابق كلمة وسم اكتبه نصاً: '@"data".doc'.
    std::string tag;
    std::string shortName;
    bool shortForm = false;
    if ((check(TokenType::IDENT) || check(TokenType::STRING)) && current + 2 < tokens.size() &&
        tokens[current + 1].type == TokenType::DOT) {
        static const std::unordered_set<std::string> shortTypes = {
            "doc", "table", "data", "api", "sql", "list", "datalist", "object", "portal", "block",
            "sticker", "aukt", "chatbot", "make", "app", "site", "storage"};
        static const std::unordered_set<std::string> reservedNames = {
            "Rin", "import", "view", "doc", "table", "data", "api", "sql", "list", "datalist", "object", "portal",
            "block", "sticker", "aukt", "chatbot", "make", "Object", "AUKT", "Everything", "Volume", "element", "storage"};
        const Token& a = tokens[current];
        const Token& dot = tokens[current + 1];
        const Token& b = tokens[current + 2];
        bool tight = a.line == dot.line && dot.line == b.line && a.endCol == dot.col && dot.endCol == b.col;
        bool typeOk = (b.type == TokenType::IDENT && shortTypes.count(b.lexeme)) ||
                      b.type == TokenType::PIPE_KW || b.type == TokenType::CONTAINER;
        bool nameOk = a.type == TokenType::STRING || !reservedNames.count(a.lexeme);
        if (tight && typeOk && nameOk) {
            shortForm = true;
            shortName = a.lexeme;
            tag = b.type == TokenType::CONTAINER ? "container" : "container." + b.lexeme;
            advance(); advance(); advance(); // الاسم . النوع
        }
    }
    // حاوية من نوع عرّفه المستخدم (docs/container_types.md): `@sara.Employee;` · `@sara.Employee { name: "سارة" salary: 5 }`
    // ≡ `newContainer("Employee", "sara", {...});` — تُفحَص الحقول عند الإنشاء كما في newContainer.
    // لا تعارض: `@اسم.كلمة` حيث الكلمة ليست نوعاً مبنياً كانت خطأ بناء.
    if (!shortForm && (check(TokenType::IDENT) || check(TokenType::STRING)) && current + 2 < tokens.size() &&
        tokens[current + 1].type == TokenType::DOT && tokens[current + 2].type == TokenType::IDENT) {
        static const std::unordered_set<std::string> builtinTypes = {
            "doc", "table", "data", "api", "sql", "list", "datalist", "object", "portal", "block", "sticker", "aukt",
            "chatbot", "make", "pipe", "import", "open", "everything", "container", "Group", "make", "app", "site", "storage"};
        static const std::unordered_set<std::string> builtinNames = {
            "Rin", "import", "view", "doc", "table", "data", "api", "sql", "list", "datalist", "object", "portal",
            "block", "sticker", "aukt", "chatbot", "make", "Object", "AUKT", "Everything", "Volume", "element", "storage",
            "start", "end", "ok", "fail", "tx", "container", "Containers"};
        const Token& a = tokens[current];
        const Token& dot = tokens[current + 1];
        const Token& b = tokens[current + 2];
        bool tight = a.line == dot.line && dot.line == b.line && a.endCol == dot.col && dot.endCol == b.col;
        bool nameOk = a.type == TokenType::STRING || !builtinNames.count(a.lexeme);
        if (tight && nameOk && !builtinTypes.count(b.lexeme)) {
            advance(); advance(); advance();
            auto call = std::make_shared<CallExpr>();
            call->callee = "newContainer"; call->line = atTok.line;
            auto lt = std::make_shared<LiteralExpr>(); lt->kind = LiteralExpr::Kind::STRING; lt->str = b.lexeme; lt->line = b.line;
            auto ln = std::make_shared<LiteralExpr>(); ln->kind = LiteralExpr::Kind::STRING; ln->str = a.lexeme; ln->line = a.line;
            call->args.push_back(lt); call->args.push_back(ln);
            if (check(TokenType::LBRACE)) call->args.push_back(expression());
            match({TokenType::SEMICOLON});
            auto st = std::make_shared<ExpressionStmt>(); st->expr = call; st->line = atTok.line;
            return st;
        }
    }
    if (!shortForm) tag = readTagKeyword();
    static const std::vector<std::string> validTags = {
        "container", "container.pipe", "container.data", "container.api", "container.import", "container.table",
        "container.doc", "Containers.Group", "Volume", "table", "doc", "container.datalist", "datalist", "container.list",
        // مفاهيم التنسيق والستايل: كائن (Object) / بوابة تنسيق (portal) / كتلة واجهة جاهزة (block)
        "container.object", "Object", "container.open/object", "container.portal", "portal", "container.block", "block",
        "container.sticker", "sticker", "container.aukt", "AUKT", "container.chatbot", "chatbot",
        // RIN CONTAINER SQL: انظر ContainerKind::SQL في rin_ast.h ورين rin_container_sql.h للصياغة.
        "container.sql", "sql",
        // تخزين محلي للمتصفح: انظر ContainerKind::STORAGE في rin_ast.h وdocs/container_storage.md
        "container.storage", "storage",
        // هوية تطبيق/موقع: انظر ContainerKind::APP في rin_ast.h
        "container.app", "container.site",
        // make (اسمها الرسمي الحالي؛ سابقاً "Everything"): المفهوم الجامع — بلا أي قيود على الجسم
        // (تماماً كـ container/AUKT)، يستدعي/يفوّض إلى نفس آلية container القياسية حرفياً. ثلاث صيغ
        // مكافئة تماماً تُنتج نفس ContainerKind::EVERYTHING: "make" (الأقصر)، "Rin.make" (بمساحة اسم
        // صريحة)، و"container.make" (بنفس أسلوب بقية container.xxx). "Everything"/"container.everything"
        // ما زالتا مقبولتين كاسمين قديمين (alias) للتوافق العكسي فقط. انظر التوثيق الكامل أعلى
        // ContainerStmt في rin_ast.h.
        "container.everything", "Everything", "container.make", "make", "Rin.make",
        // اختصارات مستقلة (بلا بادئة container.) لبقية أنواع الحاويات، بنفس مبدأ table/doc/Object/portal/
        // block/sticker/AUKT أعلاه: @pipe / @data / @api تُنتج بالضبط نفس ContainerKind::PIPE/DATA/API
        // التي تُنتجها container.pipe/container.data/container.api، بلا أي فرق دلالي — مجرد كتابة أقصر.
        // container.import استُثنيت عمداً من هذا النمط: '@import' مستقلة أصلاً كعبارة مختلفة تماماً
        // (استيراد ملف فعلي وتنفيذه فوراً)، فإضافة '@import=name ... .end/import' بنفس المعنى القديم
        // كانت ستتصادم مع تلك العبارة وتُربك القارئ لا أن تختصر له شيئاً.
        "pipe", "data", "api"
    };
    if (std::find(validTags.begin(), validTags.end(), tag) == validTags.end()) {
        auto d = err(diag::Code::E0015_UnknownContainer, atTok, "unsupported block `@" + tag + "`");
        d.diagnostic->withReason("`" + tag + "` is not a recognized Rin container/block kind");
        std::string best = diag::bestMatch(tag, validTags, 3);
        if (!best.empty()) {
            d.diagnostic->withSuggestion(best);
            d.diagnostic->withHint("did you mean `@" + best + "`?");
        } else {
            d.diagnostic->withHint("expected one of: container, container.pipe, container.data, container.api, "
                                    "container.import, container.table, container.doc, container.datalist, container.object, "
                                    "container.portal, container.block, container.sticker, container.aukt, "
                                    "container.chatbot, container.sql, container.app, container.site, container.make (or make / Rin.make / the legacy "
                                    "container.everything / Everything), Containers.Group, or Volume");
        }
        throw d;
    }
    std::string name = shortForm ? shortName : readOptionalName("a `@" + tag + "` block");
    std::vector<StmtPtr> body;
    std::string mask;
    std::string easyKey;
    // RCS-1.0 §7 Phase 0/1: قبل كل عبارة عادية، نجرّب أولاً قراءتها كتوجيه سياسة (policy_block)
    // إن كانت هذه حاوية من عائلة container أو @Containers.Group (Volume تبقى خارج النطاق حالياً،
    // لا حاجة/طلب لها هناك). tryParsePolicyDirective يستعيد موضع القارئ بنفسه إن لم يطابق النمط،
    // فلا خطر على أي برنامج قديم يستخدم هذه الكلمات كأسماء عادية. الحقول المُجمَّعة هنا (في
    // PolicyAccumulator محايد النوع -- انظر rin_parser.h) تُنسَخ لاحقاً إلى ContainerStmt أو
    // ContainerGroupStmt الفعلية بعد إنشائها أدناه، حسب أيّهما ينطبق على هذا الوسم.
    PolicyAccumulator policyAccum;
    bool familyTag = isContainerFamilyTag(tag);
    bool groupTag = (tag == "Containers.Group");
    std::vector<TypeParam> ctypes;   // Generics: types T, K: Bound;
    FrameGuard frame(*this, openBraceIfSameLine(), atTok.line);
    while (!checkClosingTag() && !isAtEnd()) {
        if (familyTag && tryParseTypesDirective(ctypes)) continue;
        if ((familyTag || groupTag) && tryParsePolicyDirective(policyAccum)) continue;
        auto st = declaration();
        if (auto m = std::dynamic_pointer_cast<MaskStmt>(st); m && m->easyKey) {
            auto lit = std::dynamic_pointer_cast<LiteralExpr>(m->value);
            if (!lit || lit->kind != LiteralExpr::Kind::STRING || lit->str.empty())
                throw err(diag::Code::E0013_InvalidExpression, previous(), "easy_key يجب أن يكون نصاً حرفياً غير فارغ، مثال: easy_key = \"main\";");
            easyKey = lit->str;
        } else if (auto m = std::dynamic_pointer_cast<MaskStmt>(st)) {
            if (auto lit = std::dynamic_pointer_cast<LiteralExpr>(m->value); lit && lit->kind == LiteralExpr::Kind::STRING) mask = lit->str;
            else body.push_back(st);
        } else body.push_back(st);
    }
    consumeEndTag(tag, atTok.line, name);
    if (!ctypes.empty() && !name.empty()) {
        containerTypes_[name] = ctypes;
        // الصنف جزء من الحاوية: كل class/struct/interface/trait/fun مُعلَن داخل جسمها يرث معاملات types تلقائياً.
        for (auto& st : body) {
            if (auto cs = std::dynamic_pointer_cast<ClassStmt>(st)) {
                if (cs->typeParams.empty()) {
                    cs->typeParams = ctypes;
                    for (auto& m : cs->methods) m->usesGenerics = true;
                }
            } else if (auto fs = std::dynamic_pointer_cast<FunctionStmt>(st)) {
                if (fs->typeParams.empty()) { fs->typeParams = ctypes; fs->usesGenerics = true; }
            }
        }
        // حاوية تعلن types فقط (بلا جسم ولا سياسة): تصريح وقت التحليل لا غير — لا عبارة تنفيذ ولا طباعة.
        if (body.empty() && !policyAccum.hasPolicy && tag == "container") return std::make_shared<BlockStmt>();
    }

    if (tag == "container" || tag == "container.pipe" || tag == "pipe" || tag == "container.data" || tag == "data" ||
        tag == "container.api" || tag == "api" || tag == "container.import" ||
        tag == "container.table" || tag == "table" ||
        tag == "container.doc" || tag == "doc" || tag == "container.datalist" || tag == "datalist" || tag == "container.list" ||
        tag == "container.object" || tag == "Object" || tag == "container.open/object" ||
        tag == "container.portal" || tag == "portal" ||
        tag == "container.block" || tag == "block" ||
        tag == "container.sticker" || tag == "sticker" ||
        tag == "container.aukt" || tag == "AUKT" ||
        tag == "container.chatbot" || tag == "chatbot" ||
        tag == "container.sql" || tag == "sql" ||
        tag == "container.storage" || tag == "storage" ||
        tag == "container.app" || tag == "container.site" ||
        tag == "container.everything" || tag == "Everything" ||
        tag == "container.make" || tag == "make" || tag == "Rin.make") {
        // container.table/table (صفوف row + نمط style)، container.doc/doc (مستندات document)، وكذلك
        // container.object/Object، container.portal/portal، container.block/block، وأخيراً
        // container.sticker/sticker (بطاقة هوية بصرية جاهزة: أيقونة/ألوان/حواف/خلفية...) تشترك جميعاً
        // في نفس القيود: بيانات نقية، بلا دوال ولا حاويات متداخلة ولا route. عبارة 'style' مسموحة
        // بداخل أيٍّ منها (وليس فقط container.table) لضبط نمط العرض (مفهوم التنسيق/الستايل)، وكذلك
        // 'link'/'file' تعملان بداخلها بلا أي قيد إضافي (روابط links() وملف انتقال transition.file).
        if (tag != "container.open/object" && (tag == "container.data" || tag == "data" || tag == "container.table" || tag == "table" ||
            tag == "container.doc" || tag == "doc" || tag == "container.datalist" || tag == "datalist" || tag == "container.list" ||
            tag == "container.object" || tag == "Object" || tag == "container.open/object" ||
            tag == "container.portal" || tag == "portal" ||
            tag == "container.block" || tag == "block" ||
            tag == "container.sticker" || tag == "sticker" ||
            tag == "container.app" || tag == "container.site" ||
            tag == "container.storage" || tag == "storage" ||
            tag == "container.sql" || tag == "sql")) validateDataContainerBody(body);
        auto s = std::make_shared<ContainerStmt>();
        s->name = name; s->mask = mask; s->easyKey = easyKey; s->body = body; s->line = atTok.line;
        if (policyAccum.hasPolicy) {
            s->uses = policyAccum.uses; s->needs = policyAccum.needs;
            s->allows = policyAccum.allows; s->denies = policyAccum.denies;
            s->version = policyAccum.version; s->description = policyAccum.description;
            s->strict = policyAccum.strict; s->hasPolicy = true;
        }
        if (tag == "container.pipe" || tag == "pipe") s->kind = ContainerKind::PIPE;
        else if (tag == "container.data" || tag == "data") s->kind = ContainerKind::DATA;
        else if (tag == "container.api" || tag == "api") s->kind = ContainerKind::API;
        else if (tag == "container.import") s->kind = ContainerKind::IMPORT;
        else if (tag == "container.table" || tag == "table") s->kind = ContainerKind::TABLE;
        else if (tag == "container.doc" || tag == "doc") s->kind = ContainerKind::DOC;
        else if (tag == "container.datalist" || tag == "datalist" || tag == "container.list") s->kind = ContainerKind::DATALIST;
        else if (tag == "container.object" || tag == "Object" || tag == "container.open/object") s->kind = ContainerKind::OBJECT;
        else if (tag == "container.portal" || tag == "portal") s->kind = ContainerKind::PORTAL;
        else if (tag == "container.block" || tag == "block") s->kind = ContainerKind::BLOCK;
        else if (tag == "container.sticker" || tag == "sticker") s->kind = ContainerKind::STICKER;
        else if (tag == "container.aukt" || tag == "AUKT") s->kind = ContainerKind::AUKT;
        else if (tag == "container.chatbot" || tag == "chatbot") s->kind = ContainerKind::CHATBOT;
        else if (tag == "container.sql" || tag == "sql") s->kind = ContainerKind::SQL;
        else if (tag == "container.storage" || tag == "storage") s->kind = ContainerKind::STORAGE;
        else if (tag == "container.app" || tag == "container.site") { s->kind = ContainerKind::APP; s->isSite = (tag == "container.site"); }
        else if (tag == "container.everything" || tag == "Everything" ||
                 tag == "container.make" || tag == "make" || tag == "Rin.make") s->kind = ContainerKind::EVERYTHING;
        else s->kind = ContainerKind::PLAIN;
        return s;
    }
    if (tag == "Containers.Group") {
        auto s = std::make_shared<ContainerGroupStmt>();
        s->name = name; s->mask = mask; s->easyKey = easyKey; s->body = body; s->line = atTok.line;
        if (policyAccum.hasPolicy) {
            s->uses = policyAccum.uses; s->needs = policyAccum.needs;
            s->allows = policyAccum.allows; s->denies = policyAccum.denies;
            s->version = policyAccum.version; s->description = policyAccum.description;
            s->strict = policyAccum.strict; s->hasPolicy = true;
        }
        return s;
    }
    auto s = std::make_shared<VolumeStmt>();
    s->name = name; s->mask = mask; s->easyKey = easyKey; s->body = body; s->line = atTok.line;
    return s;
}

// @import "lib/data.og.rin";          -> يستدعيها declaration() بعد استهلاك '@' و'import' مسبقاً
// @import "lib/data.og.rin" as data;  -> 'as' كلمة سياقية غير محجوزة أيضاً، تُقرأ يدوياً هنا فقط.
StmtPtr Parser::importStatement() {
    Token kw = previous(); // 'import' (للحصول على رقم السطر)
    Token pathTok = consumeStaticText(
        "Expected a string path after '@import', e.g. @import \"lib/data.og.rin\";");
    auto pathExpr = std::make_shared<LiteralExpr>();
    pathExpr->kind = LiteralExpr::Kind::STRING;
    pathExpr->str = pathTok.lexeme;
    pathExpr->line = pathTok.line;

    std::string alias;
    if (check(TokenType::IDENT) && peek().lexeme == "as") {
        advance(); // 'as'
        Token aliasTok = consume(TokenType::IDENT, "Expected an alias name after 'as'");
        alias = aliasTok.lexeme;
    }
    consume(TokenType::SEMICOLON, "Expected ';' after @import statement");

    auto s = std::make_shared<ImportStmt>();
    s->path = pathExpr;
    s->alias = alias;
    s->line = kw.line;
    return s;
}

// import { a, b, c } from "path";  (يُستدعى بعد استهلاك 'import' فقط، من declaration())
StmtPtr Parser::importSelectedStatement() {
    Token kw = previous(); // 'import' (للحصول على رقم السطر)
    consume(TokenType::LBRACE, "Expected '{' after 'import'");
    std::vector<std::string> names, aliases;
    if (!check(TokenType::RBRACE)) {
        do {
            if (check(TokenType::RBRACE)) break; // فاصلة أخيرة مسموحة: import { a, b, } from ...
            names.push_back(consume(TokenType::IDENT, "Expected a name to import").lexeme);
            // 'as' كلمة سياقية: import { a as b } -> يُدرَج المُصدَّر a في النطاق الحالي باسم b
            if (check(TokenType::IDENT) && peek().lexeme == "as") {
                advance();
                aliases.push_back(consume(TokenType::IDENT, "Expected a local name after 'as'").lexeme);
            } else {
                aliases.push_back("");
            }
        } while (match({TokenType::COMMA}));
    }
    consume(TokenType::RBRACE, "Expected '}' after import list");
    if (!(check(TokenType::IDENT) && peek().lexeme == "from")) {
        throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'from' after import list",
                      "'import { ... }' must be followed by 'from \"path\";' naming the module to "
                      "import those names from",
                      "add `from \"path\";` after the closing '}', e.g. `import { a, b } from \"lib/x.og.rin\";`",
                      "'from'");
    }
    advance(); // 'from'
    Token pathTok = consumeStaticText( "Expected a string path after 'from'");
    consume(TokenType::SEMICOLON, "Expected ';' after import statement");

    auto pathExpr = std::make_shared<LiteralExpr>();
    pathExpr->kind = LiteralExpr::Kind::STRING;
    pathExpr->str = pathTok.lexeme;
    pathExpr->line = pathTok.line;

    auto s = std::make_shared<ImportSelectedStmt>();
    s->names = std::move(names);
    s->aliases = std::move(aliases);
    s->path = pathExpr;
    s->line = kw.line;
    return s;
}
// متداخلة، وبلا route (المخصصة لـ container.api فقط) — ما يضمن أن أي حاوية بيانات (أو جدول) تبقى قابلة
// للتسلسل (serializable) بسهولة ولا تحمل منطقاً إجرائياً مخفياً بداخلها.
void Parser::validateDataContainerBody(const std::vector<StmtPtr>& body) {
    for (auto& st : body) {
        if (std::dynamic_pointer_cast<FunctionStmt>(st)) {
            auto d = errAtLine(diag::Code::E0014_InvalidContainer, st->line,
                               "functions (`fun`) are not allowed inside `container.data`/`container.table`/`table`");
            d.diagnostic->withReason("`container.data` containers must stay pure data (serializable)")
             .withHint("use `container` or `container.pipe` for logic instead");
            throw d;
        }
        // RCS-1.0 §3.2/§3.3: خُطّافات دورة الحياة (`on init/mount/update/destroy/error`) وحقول
        // الحالة (`state`) هما سلوك، لا بيانات نقية — نفس منطق حظر `fun` أعلاه بالضبط، ونفس
        // السبب: `container.data`/`container.table`/`table`/... يجب أن تبقى قابلة للتسلسل
        // (serializable) بالكامل بلا أي دوال مرفقة.
        if (std::dynamic_pointer_cast<LifecycleHookStmt>(st)) {
            auto d = errAtLine(diag::Code::E0014_InvalidContainer, st->line,
                               "lifecycle hooks ('on init/mount/update/destroy/error') are not allowed inside `container.data`/`container.table`/`table`");
            d.diagnostic->withReason("`container.data` containers must stay pure data (serializable)")
             .withHint("use `container` or `container.pipe` for logic instead");
            throw d;
        }
        if (std::dynamic_pointer_cast<StateDeclStmt>(st)) {
            auto d = errAtLine(diag::Code::E0014_InvalidContainer, st->line,
                               "'state' fields are not allowed inside `container.data`/`container.table`/`table`");
            d.diagnostic->withReason("`container.data` containers must stay pure data (serializable)")
             .withHint("use `container` or `container.pipe` for reactive state instead");
            throw d;
        }
        if (std::dynamic_pointer_cast<ContainerStmt>(st) || std::dynamic_pointer_cast<ContainerGroupStmt>(st) ||
            std::dynamic_pointer_cast<VolumeStmt>(st)) {
            auto d = errAtLine(diag::Code::E0014_InvalidContainer, st->line,
                               "nested containers/groups/volumes are not allowed inside `container.data`/`container.table`/`table`");
            d.diagnostic->withReason("`object` containers cannot contain `route`, `container`, `Containers.Group`, or `Volume`");
            throw d;
        }
        if (std::dynamic_pointer_cast<RouteStmt>(st)) {
            auto d = errAtLine(diag::Code::E0014_InvalidContainer, st->line, "'route' is only valid inside `container.api`");
            d.diagnostic->withReason("`" + std::string("route") + "` defines an HTTP endpoint and only makes sense inside an API container")
             .withHint("move this `route` into a `container.api` block");
            throw d;
        }
    }
}

StmtPtr Parser::sectionBlock() {
    Token secTok = previous();
    std::string name = readOptionalName("a `Section` block");
    std::vector<StmtPtr> body;
    FrameGuard frame(*this, openBraceIfSameLine(), secTok.line);
    while (!checkClosingTag() && !isAtEnd()) body.push_back(declaration());
    consumeEndTag("Section", secTok.line, name);
    auto s = std::make_shared<SectionStmt>();
    s->name = name; s->body = body; s->line = secTok.line;
    return s;
}

StmtPtr Parser::translationsBlock() {
    Token tTok = previous();
    std::vector<StmtPtr> body;
    FrameGuard frame(*this, openBraceIfSameLine(), tTok.line);
    while (!checkClosingTag() && !isAtEnd()) body.push_back(declaration());
    consumeEndTag("Translations", tTok.line, "");
    auto s = std::make_shared<TranslationsStmt>();
    s->body = body; s->line = tTok.line;
    return s;
}

StmtPtr Parser::translationStatement() {
    Token tok = previous();
    Token langKey = consume(TokenType::IDENT, "Expected 'lang' after 'translation'");
    if (langKey.lexeme != "lang")
        throw errRich(diag::Code::E0016_InvalidProperty, langKey,
                       "expected 'lang' attribute after 'translation'",
                       "a `translation` statement always starts with `lang=\"...\"` followed by "
                       "`text=\"...\"`; the first attribute name must be the literal word `lang`",
                       "replace `" + langKey.lexeme + "` with `lang`, e.g. "
                       "`translation lang=\"en\" text=\"Hello\";`",
                       "the literal word `lang`");
    consume(TokenType::EQUAL, "Expected '=' after 'lang'");
    auto s = std::make_shared<TranslationStmt>();
    Token langVal;
    if (atTemplate()) { s->langExpr = templateNameExpr(); }
    else { langVal = consume(TokenType::STRING, "Expected a text value for 'lang'"); s->lang = langVal.lexeme; }
    consume(TokenType::TEXT, "Expected 'text' attribute after 'lang=\"...\"'");
    consume(TokenType::EQUAL, "Expected '=' after 'text'");
    Token textVal;
    if (atTemplate()) { s->textExpr = templateNameExpr(); }
    else { textVal = consume(TokenType::STRING, "Expected a text value for 'text'"); s->text = textVal.lexeme; }
    consume(TokenType::SEMICOLON, "Expected ';' after translation statement");
    s->line = tok.line;
    return s;
}

StmtPtr Parser::linkStatement() {
    Token tok = previous();

    // link.id="X";  -> تسجيل معرّف ربط عام (container.link.id) للحاوية الحالية
    if (check(TokenType::DOT)) {
        advance(); // '.'
        Token idKw = consume(TokenType::IDENT, "Expected 'id' after 'link.'");
        if (idKw.lexeme != "id") {
            auto d = err(diag::Code::E0016_InvalidProperty, idKw, "unknown attribute `link." + idKw.lexeme + "`");
            d.diagnostic->withSuggestion("id").withHint("did you mean `link.id=`?");
            throw d;
        }
        consume(TokenType::EQUAL, "Expected '=' after 'link.id'");
        Token val = consumeStaticText( "Expected a text value after 'link.id='");
        consume(TokenType::SEMICOLON, "Expected ';' after link.id statement");
        auto s = std::make_shared<LinkIdDeclStmt>();
        s->id = val.lexeme; s->line = tok.line;
        return s;
    }

    // خيارات اختيارية بأي ترتيب (كلمات سياقية): readonly | only=a,b | except=a,b | prefix=p_ | as=ns (للملفات)
    // وفي قوائم only يمكن إعادة التسمية: only=theme as appTheme,size  (الاسم المحلي appTheme يشير إلى theme في الهدف)
    auto parseLinkOptions = [&](const std::shared_ptr<LinkStmt>& s) {
        while (check(TokenType::IDENT)) {
            const std::string opt = peek().lexeme;
            if (opt == "readonly") { advance(); s->readOnly = true; continue; }
            if (opt == "as" && !s->filePath.empty()) {
                advance();
                consume(TokenType::EQUAL, "Expected '=' after 'as'");
                s->alias = consume(TokenType::IDENT, "Expected a namespace name after 'as='").lexeme;
                continue;
            }
            if (opt == "prefix") {
                advance();
                consume(TokenType::EQUAL, "Expected '=' after 'prefix'");
                if (!check(TokenType::IDENT) && !check(TokenType::STRING))
                    throw errRich(diag::Code::E0012_MissingToken, peek(), "expected a prefix after 'prefix='",
                                  "`prefix=cfg_` makes every name of the target appear locally as `cfg_<name>`",
                                  "e.g. `link to=Config prefix=cfg_;`", "an identifier or string literal");
                s->prefix = advance().lexeme;
                continue;
            }
            if (opt == "only" || opt == "except") {
                advance();
                consume(TokenType::EQUAL, "Expected '=' after '" + opt + "'");
                auto& list = (opt == "only") ? s->only : s->except;
                do {
                    if (!check(TokenType::IDENT) && !check(TokenType::STRING))
                        throw errRich(diag::Code::E0012_MissingToken, peek(), "expected a name after '" + opt + "='",
                                      "`" + opt + "=` takes a comma-separated list of names",
                                      "e.g. `link to=Config " + opt + "=theme,size;`", "an identifier or string literal");
                    std::string nm = advance().lexeme;
                    if (opt == "only" && check(TokenType::IDENT) && peek().lexeme == "as" && !checkNext(TokenType::EQUAL)) {
                        advance(); // as
                        std::string local = consume(TokenType::IDENT, "Expected a local name after 'as'").lexeme;
                        s->rename.push_back({local, nm});
                        list.push_back(local);
                    } else list.push_back(nm);
                } while (match({TokenType::COMMA}));
                continue;
            }
            break;
        }
    };

    // صيغة from (نفس روح `let a, b from ...`): الأسماء أولاً ثم المصدر:
    //   link theme as appTheme, size from Config;        -> حاوية (اسم مجرّد)
    //   link a, b from "./settings.rin" as=cfg readonly; -> ملف (نص حرفي)
    //   link * from Config prefix=cfg_;                  -> كل الأسماء بالبادئة
    // تُميَّز عن link to=/id=/file= بأن أول عنصر ليس يتبعه '='.
    if (check(TokenType::STAR) || (check(TokenType::IDENT) && !checkNext(TokenType::EQUAL))) {
        auto s = std::make_shared<LinkStmt>();
        s->line = tok.line;
        bool star = false;
        std::vector<std::string> listed;
        if (match({TokenType::STAR})) star = true;
        else {
            do {
                if (!check(TokenType::IDENT) && !check(TokenType::STRING))
                    throw errRich(diag::Code::E0012_MissingToken, peek(), "expected a name before `from`",
                                  "`link a, b from Source;` lists the names to expose", "e.g. `link theme, size from Config;`", "a name");
                std::string nm = advance().lexeme;
                if (check(TokenType::IDENT) && peek().lexeme == "as") {
                    advance();
                    std::string local = consume(TokenType::IDENT, "Expected a local name after 'as'").lexeme;
                    s->rename.push_back({local, nm});
                    listed.push_back(local);
                } else listed.push_back(nm);
            } while (match({TokenType::COMMA}));
        }
        if (!(check(TokenType::IDENT) && peek().lexeme == "from"))
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected `from` after the list of names",
                          "`link a, b from Source;` needs `from` between the names and the container or file",
                          "add `from <Container>` or `from \"./file.rin\"`", "`from`");
        advance(); // from
        if (check(TokenType::STRING)) s->filePath = consumeStaticText("Expected a text path after 'from'").lexeme;
        else if (check(TokenType::IDENT)) s->target = advance().lexeme;
        else throw errRich(diag::Code::E0012_MissingToken, peek(), "expected a container name or a file path after `from`",
                           "the source of a link is a container (`from Config`) or a file (`from \"./f.rin\"`)",
                           "e.g. `link theme from Config;`", "a name or string path");
        s->only = listed;   // أسماء محلية (تحوي إعادة التسمية)
        parseLinkOptions(s);
        if (star && !s->only.empty()) s->only.clear();
        if (!s->prefix.empty() && !s->rename.empty())
            throw errRich(diag::Code::E0016_InvalidProperty, previous(), "`prefix` cannot be combined with `as` renames",
                          "a prefix renames every name at once, and `as` renames chosen names one by one",
                          "use one of them", "prefix or as");
        if (!s->only.empty() && !s->except.empty())
            throw errRich(diag::Code::E0016_InvalidProperty, previous(), "`only` and `except` cannot be combined",
                          "use either an allow-list or a deny-list on one link", "remove one of them", "only or except");
        consume(TokenType::SEMICOLON, "Expected ';' after link statement");
        return s;
    }

    Token key = check(TokenType::FILE_KW) ? advance() : consume(TokenType::IDENT, "Expected 'to', 'id' or 'file' after 'link'"); // 'file' كلمة محجوزة
    if (key.lexeme != "to" && key.lexeme != "id" && key.lexeme != "file")
        throw errRich(diag::Code::E0016_InvalidProperty, key,
                       "expected 'to' or 'id' attribute after 'link'",
                       "a `link` statement takes exactly one attribute: `to=name` (link by container "
                       "name) or `id=\"...\"` (link by global id) — `" + key.lexeme + "` is neither",
                       "replace `" + key.lexeme + "` with `to` or `id`, e.g. `link to=Other;` or "
                       "`link id=\"other-id\";`",
                       "`to` or `id`");
    consume(TokenType::EQUAL, "Expected '=' after '" + key.lexeme + "'");

    auto s = std::make_shared<LinkStmt>();
    s->line = tok.line;
    if (key.lexeme == "file") {
        // link file="./x.rin" [as=ns] [readonly] [only=..];  -> ربط ملف كامل
        s->filePath = consumeStaticText("Expected a text path after 'file='").lexeme;
    } else if (key.lexeme == "id") {
        // link id="X";  -> ربط بمعرّف عام بدل اسم الحاوية (يعمل عبر الملفات)
        Token val = consumeStaticText( "Expected a text value after 'id='");
        s->byId = val.lexeme;
    } else {
        // link to=name;  -> ربط باسم الحاوية (كما كان)
        if (!check(TokenType::IDENT) && !check(TokenType::STRING))
            throw errRich(diag::Code::E0012_MissingToken, peek(),
                          "expected a container name after 'to='",
                          "`link to=` must be followed by the target container's name — either a "
                          "plain identifier or a quoted string",
                          "add the target container's name right after 'to=', e.g. `link to=Other;`",
                          "an identifier or string literal");
        s->target = advance().lexeme;
    }
    parseLinkOptions(s);
    if (!s->only.empty() && !s->except.empty())
        throw errRich(diag::Code::E0016_InvalidProperty, previous(), "`only` and `except` cannot be combined",
                      "use either an allow-list (`only=`) or a deny-list (`except=`) on one link",
                      "remove one of them", "only or except");
    if (!s->prefix.empty() && !s->rename.empty())
        throw errRich(diag::Code::E0016_InvalidProperty, previous(), "`prefix` cannot be combined with `as` renames",
                      "a prefix renames every name at once, and `as` renames chosen names one by one",
                      "use one of them", "prefix or as");
    consume(TokenType::SEMICOLON, "Expected ';' after link statement");
    return s;
}

// unlink to=X;  /  unlink id="X";   (كلمة سياقية، تُستدعى بعد استهلاك 'unlink')
StmtPtr Parser::unlinkStatement() {
    Token tok = previous();
    Token key = consume(TokenType::IDENT, "Expected 'to' or 'id' after 'unlink'");
    if (key.lexeme != "to" && key.lexeme != "id")
        throw errRich(diag::Code::E0016_InvalidProperty, key, "expected 'to' or 'id' attribute after 'unlink'",
                      "`unlink` takes `to=name` or `id=\"...\"`, like `link`",
                      "write `unlink to=Other;`", "`to` or `id`");
    consume(TokenType::EQUAL, "Expected '=' after '" + key.lexeme + "'");
    auto s = std::make_shared<LinkStmt>();
    s->line = tok.line; s->unlink = true;
    if (key.lexeme == "id") s->byId = consumeStaticText("Expected a text value after 'id='").lexeme;
    else {
        if (!check(TokenType::IDENT) && !check(TokenType::STRING))
            throw errRich(diag::Code::E0012_MissingToken, peek(), "expected a container name after 'to='",
                          "`unlink to=` needs the container name", "e.g. `unlink to=Other;`", "an identifier or string literal");
        s->target = advance().lexeme;
    }
    consume(TokenType::SEMICOLON, "Expected ';' after unlink statement");
    return s;
}

StmtPtr Parser::tyingStatement() {
    Token tok = previous();
    Token key = consume(TokenType::IDENT, "Expected 'with' after 'tying'");
    if (key.lexeme != "with")
        throw errRich(diag::Code::E0016_InvalidProperty, key,
                       "expected 'with' attribute after 'tying'",
                       "a `tying` statement only takes the attribute `with=name`, naming the "
                       "container it ties to",
                       "replace `" + key.lexeme + "` with `with`, e.g. `tying with=Other;`",
                       "the literal word `with`");
    consume(TokenType::EQUAL, "Expected '=' after 'with'");
    if (!check(TokenType::IDENT) && !check(TokenType::STRING))
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected a container name after 'with='",
                      "`tying with=` must be followed by the target container's name — either a "
                      "plain identifier or a quoted string",
                      "add the target container's name right after 'with=', e.g. `tying with=Other;`",
                      "an identifier or string literal");
    std::string target = advance().lexeme;
    consume(TokenType::SEMICOLON, "Expected ';' after tying statement");
    auto s = std::make_shared<TyingStmt>();
    s->target = target; s->line = tok.line;
    return s;
}

StmtPtr Parser::mergeStatement() {
    Token tok = previous();
    Token key = consume(TokenType::IDENT, "Expected 'with' after 'merge'");
    if (key.lexeme != "with") {
        auto d = err(diag::Code::E0016_InvalidProperty, key, "invalid attribute `" + key.lexeme + "`");
        d.diagnostic->withReason("`merge` expects the attribute `with`");
        if (key.lexeme == "from") {
            d.diagnostic->withHint("replace `from` with `with`");
        } else {
            d.diagnostic->withSuggestion("with").withHint("did you mean `with`?");
        }
        throw d;
    }
    consume(TokenType::EQUAL, "Expected '=' after 'with'");
    if (!check(TokenType::IDENT) && !check(TokenType::STRING))
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected a container name after 'with='",
                      "`merge with=` must be followed by the container's name to merge with — "
                      "either a plain identifier or a quoted string",
                      "add the target container's name right after 'with=', e.g. `merge with=Other;`",
                      "an identifier or string literal");
    std::string target = advance().lexeme;
    consume(TokenType::SEMICOLON, "Expected ';' after merge statement");
    auto s = std::make_shared<MergeStmt>();
    s->target = target; s->line = tok.line;
    return s;
}

// يقرأ "format=IDENT" اختيارياً (مثال: format=png; أو format=zip;) — تُستخدم من save/installation.
// القيمة تُقرأ كمعرّف (IDENT) لا كنص، تماشياً مع بقية أسماء الصيغ في اللغة (pipe/data/api/import).
// تُرجع سلسلة فارغة إن لم يظهر 'format' إطلاقاً (الصيغة النصية .rin الافتراضية تبقى كما هي).
std::string Parser::readOptionalFormatAttr() {
    if (!(check(TokenType::IDENT) && peek().lexeme == "format")) return "";
    advance(); // 'format'
    consume(TokenType::EQUAL, "Expected '=' after 'format'");
    if (!check(TokenType::IDENT))
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected a format name after 'format=' (e.g. png, zip)",
                      "`format=` must be followed by a plain identifier naming the output format — "
                      "it is not quoted like other names in this language",
                      "add a format name right after 'format=', e.g. `format=zip;` "
                      "(remove any quotes if you wrote `format=\"zip\"`)",
                      "an identifier (unquoted format name)");
    return advance().lexeme;
}

StmtPtr Parser::installationStatement(bool simplifiedFlag) {
    Token tok = previous();
    if (!check(TokenType::IDENT) && !check(TokenType::STRING))
        throw errRich(diag::Code::E0012_MissingToken, peek(),
                      "expected a name after 'installation'",
                      "an `installation` statement must name its target right after the keyword — "
                      "either a plain identifier or a quoted string",
                      "add the target name right after 'installation', e.g. `installation MyApp;`",
                      "an identifier or string literal");
    std::string target = advance().lexeme;
    std::string format = readOptionalFormatAttr();
    consume(TokenType::SEMICOLON, "Expected ';' after installation statement");
    auto s = std::make_shared<InstallationStmt>();
    s->target = target; s->simplified = simplifiedFlag; s->format = format; s->line = tok.line;
    return s;
}

StmtPtr Parser::saveStatement(bool simplifiedFlag) {
    Token tok = previous();
    ExprPtr pathExpr = nullptr;
    if (check(TokenType::IDENT) && peek().lexeme == "path") {
        advance();
        consume(TokenType::EQUAL, "Expected '=' after 'path'");
        pathExpr = expression();
    }
    std::string format = readOptionalFormatAttr();
    consume(TokenType::SEMICOLON, "Expected ';' after save statement");
    auto s = std::make_shared<SaveStmt>();
    s->path = pathExpr; s->simplified = simplifiedFlag; s->format = format; s->line = tok.line;
    return s;
}

// row cells=[v1, v2, ...];  -> صف واحد داخل الجدول الحالي (container.table / table)
StmtPtr Parser::rowStatement() {
    Token tok = previous(); // 'row'
    Token key = consume(TokenType::IDENT, "Expected 'cells' after 'row'");
    if (key.lexeme != "cells")
        throw errRich(diag::Code::E0016_InvalidProperty, key,
                       "expected 'cells' attribute after 'row' (e.g. row cells=[1, 2, 3];)",
                       "a `row` statement only takes the attribute `cells=[...]`, listing the row's "
                       "values",
                       "replace `" + key.lexeme + "` with `cells`, e.g. `row cells=[1, 2, 3];`",
                       "the literal word `cells`");
    consume(TokenType::EQUAL, "Expected '=' after 'cells'");
    ExprPtr cellsExpr = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after row statement");
    auto s = std::make_shared<RowStmt>();
    s->cells = cellsExpr; s->line = tok.line;
    return s;
}

// style value="style://theme";  -> نمط عرض الجدول الحالي (container.table / table)
StmtPtr Parser::styleStatement() {
    Token tok = previous(); // 'style'
    Token key = consume(TokenType::IDENT, "Expected 'value' after 'style'");
    if (key.lexeme != "value")
        throw errRich(diag::Code::E0016_InvalidProperty, key,
                       "expected 'value' attribute after 'style' (e.g. style value=\"style://dark\";)",
                       "a `style` statement only takes the attribute `value=...`, naming the style "
                       "to apply",
                       "replace `" + key.lexeme + "` with `value`, e.g. `style value=\"style://dark\";`",
                       "the literal word `value`");
    consume(TokenType::EQUAL, "Expected '=' after 'value'");
    ExprPtr valueExpr = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after style statement");
    auto s = std::make_shared<StyleStmt>();
    s->value = valueExpr; s->line = tok.line;
    return s;
}

// document id="u1" fields={ name: "Ali", age: 30 };  -> مستند واحد داخل حاوية NoSQL الحالية (container.doc / doc)
StmtPtr Parser::documentStatement() {
    Token tok = previous(); // 'document'
    Token idKey = consume(TokenType::IDENT, "Expected 'id' after 'document'");
    if (idKey.lexeme == "fields") { // document fields={...};  -> معرّف تلقائي (container.datalist فقط)
        consume(TokenType::EQUAL, "Expected '=' after 'fields'");
        ExprPtr fe = expression();
        consume(TokenType::SEMICOLON, "Expected ';' after document statement");
        auto ds = std::make_shared<DocumentStmt>();
        ds->id = nullptr; ds->fields = fe; ds->line = tok.line;
        return ds;
    }
    if (idKey.lexeme != "id")
        throw errRich(diag::Code::E0016_InvalidProperty, idKey,
                       "expected 'id' attribute after 'document' (e.g. document id=\"u1\" fields={...};)",
                       "a `document` statement must start with `id=...` naming the document's id, "
                       "followed by `fields={...}`",
                       "replace `" + idKey.lexeme + "` with `id`, e.g. `document id=\"u1\" fields={...};`",
                       "the literal word `id`");
    consume(TokenType::EQUAL, "Expected '=' after 'id'");
    ExprPtr idExpr = expression();
    Token fieldsKey = consume(TokenType::IDENT, "Expected 'fields' after 'document id=...'");
    if (fieldsKey.lexeme != "fields")
        throw errRich(diag::Code::E0016_InvalidProperty, fieldsKey,
                       "expected 'fields' attribute after 'document id=...' (e.g. document id=\"u1\" fields={...};)",
                       "after `document id=...`, the next attribute must be `fields={...}` giving "
                       "the document's field/value map",
                       "replace `" + fieldsKey.lexeme + "` with `fields`, e.g. "
                       "`document id=\"u1\" fields={ name: \"Ali\" };`",
                       "the literal word `fields`");
    consume(TokenType::EQUAL, "Expected '=' after 'fields'");
    ExprPtr fieldsExpr = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after document statement");
    auto s = std::make_shared<DocumentStmt>();
    s->id = idExpr; s->fields = fieldsExpr; s->line = tok.line;
    return s;
}

StmtPtr Parser::fileStatement() {
    Token tok = previous();
    Token key = consume(TokenType::IDENT, "Expected 'path' after 'file'");
    if (key.lexeme != "path")
        throw errRich(diag::Code::E0016_InvalidProperty, key,
                       "expected 'path' attribute after 'file'",
                       "a `file` statement only takes the attribute `path=...`, naming the file path",
                       "replace `" + key.lexeme + "` with `path`, e.g. `file path=\"data.txt\";`",
                       "the literal word `path`");
    consume(TokenType::EQUAL, "Expected '=' after 'path'");
    ExprPtr pathExpr = expression();
    consume(TokenType::SEMICOLON, "Expected ';' after file statement");
    auto s = std::make_shared<FileStmt>();
    s->path = pathExpr; s->line = tok.line;
    return s;
}

StmtPtr Parser::routeStatement() {
    Token tok = previous();
    auto attr = [&](const std::string& expected) -> ExprPtr {
        Token key = consume(TokenType::IDENT, "Expected '" + expected + "' attribute in route statement");
        if (key.lexeme != expected) {
            auto d = err(diag::Code::E0016_InvalidProperty, key, "expected '" + expected + "' attribute in route statement, found `" + key.lexeme + "`");
            d.diagnostic->withSuggestion(expected);
            throw d;
        }
        consume(TokenType::EQUAL, "Expected '=' after '" + expected + "'");
        return expression();
    };
    ExprPtr method = attr("method");
    ExprPtr path = attr("path");
    ExprPtr status = attr("status");
    ExprPtr body = attr("body");
    consume(TokenType::SEMICOLON, "Expected ';' after route statement");
    auto s = std::make_shared<RouteStmt>();
    s->method = method; s->path = path; s->status = status; s->body = body; s->line = tok.line;
    return s;
}

StmtPtr Parser::simplifiedStatement() {
    Token tok = previous();
    if (match({TokenType::INSTALLATION})) return installationStatement(true);
    if (match({TokenType::SAVE})) return saveStatement(true);
    throw errRich(diag::Code::E0011_UnexpectedToken, peek(),
                  "'simplified' must be followed by 'installation' or 'save'",
                  "`simplified` is a modifier that only makes sense in front of `installation` or "
                  "`save`, selecting their shortened output form; it cannot stand before anything "
                  "else",
                  "follow `simplified` with `installation ...;` or `save ...;`, or remove "
                  "`simplified` if you didn't mean to use the shortened form",
                  "'installation' or 'save'");
}

// ============ التعبيرات (expressions) ============

ExprPtr Parser::expression() { return assignment(); }

// let+: يحوّل تعبير مصفوفة (الطرف الأيسر من `=`) إلى LetPattern لإسناد تفكيكي.
static bool exprToAssignPattern(const ExprPtr& e, LetPattern& out, std::string& why) {
    if (auto v = std::dynamic_pointer_cast<VariableExpr>(e)) {
        out.kind = (v->name == "_") ? LetPattern::Kind::Skip : LetPattern::Kind::Name;
        out.name = v->name; out.line = v->line; return true;
    }
    if (auto a = std::dynamic_pointer_cast<AssignExpr>(e)) { // [a = 1] -> قيمة افتراضية
        out.kind = LetPattern::Kind::Name; out.name = a->name; out.defaultValue = a->value; out.line = a->line; return true;
    }
    if (auto arr = std::dynamic_pointer_cast<ArrayExpr>(e)) {
        out.kind = LetPattern::Kind::Array; out.line = arr->line;
        for (auto& el : arr->elements) {
            LetPattern sub;
            if (!exprToAssignPattern(el, sub, why)) return false;
            out.items.push_back(std::move(sub));
        }
        return true;
    }
    if (auto ix = std::dynamic_pointer_cast<IndexExpr>(e)) { // [arr[0], arr[1]] = [arr[1], arr[0]];
        auto set = std::make_shared<IndexSetExpr>();
        set->object = ix->object; set->index = ix->index; set->line = ix->line;
        auto tmp = std::make_shared<VariableExpr>(); tmp->name = "__pa_value"; tmp->line = ix->line;
        set->value = tmp;
        out.kind = LetPattern::Kind::Name; out.assignExpr = set; out.line = ix->line; return true;
    }
    if (auto ge = std::dynamic_pointer_cast<GetExpr>(e)) {   // [p.x, p.y] = [p.y, p.x];
        auto set = std::make_shared<SetExpr>();
        set->object = ge->object; set->name = ge->name; set->line = ge->line;
        auto tmp = std::make_shared<VariableExpr>(); tmp->name = "__pa_value"; tmp->line = ge->line;
        set->value = tmp;
        out.kind = LetPattern::Kind::Name; out.assignExpr = set; out.line = ge->line; return true;
    }
    why = "only existing variables, `arr[i]`, `obj.field`, and nested `[...]` lists of them can be assigned this way";
    return false;
}

// ==> و <=> (docs/arrows.md): بناء كتابة إلى هدف (متغيّر / arr[i] / obj.field) من قيمة جاهزة؛ nullptr إن لم يصلح الهدف.
static ExprPtr rinMakeStore(const ExprPtr& target, const ExprPtr& value, int line) {
    if (auto var = std::dynamic_pointer_cast<VariableExpr>(target)) {
        auto a = std::make_shared<AssignExpr>(); a->name = var->name; a->value = value; a->line = line; return a;
    }
    if (auto idx = std::dynamic_pointer_cast<IndexExpr>(target)) {
        auto s = std::make_shared<IndexSetExpr>(); s->object = idx->object; s->index = idx->index; s->value = value; s->line = line; return s;
    }
    if (auto get = std::dynamic_pointer_cast<GetExpr>(target)) {
        auto s = std::make_shared<SetExpr>(); s->object = get->object; s->name = get->name; s->value = value; s->line = line; return s;
    }
    return nullptr;
}

// عنصر print: pipeline + `else` (print a else b;) — يبقى عند مستوى pipeline كي لا تُبتلع سمات sep=/end=
ExprPtr Parser::pipelineElse() {
    auto expr = pipeline();
    while (noElseExpr == 0 && check(TokenType::ELSE)) {
        Token e = advance();
        auto rhs = pipeline();
        expr = makeElseExpr(expr, rhs, e.line);
    }
    return expr;
}

ExprPtr Parser::makeThunk(ExprPtr value, int line) {      // fun() { return value; } — للتقييم الكسول
    auto ret = std::make_shared<ReturnStmt>(); ret->value = value; ret->line = line;
    auto body = std::make_shared<BlockStmt>(); body->statements.push_back(ret); body->line = line;
    auto fn = std::make_shared<FunctionStmt>(); fn->name = ""; fn->body = body; fn->line = line;
    auto lam = std::make_shared<LambdaExpr>(); lam->decl = fn; lam->line = line;
    return lam;
}

ExprPtr Parser::argExpression() {                       // وسيط نداء: داخل الأقواس `a else b` مفعَّلة دائماً
    const int saved = noElseExpr; noElseExpr = 0;
    auto e = expression();
    noElseExpr = saved;
    return e;
}

// a else b  ⇒  a إن لم تكن nil وإلا b (b لا تُقيَّم إلا عند الحاجة). تعبير بسيط: a != nil ? a : b ؛ غير ذلك: __else(a, fun() { return b; })
ExprPtr Parser::makeElseExpr(ExprPtr left, ExprPtr right, int line) {
    if (isSimpleTarget(left)) {
        auto nilLit = std::make_shared<LiteralExpr>(); nilLit->kind = LiteralExpr::Kind::NIL; nilLit->line = line;
        auto cmp = std::make_shared<BinaryExpr>(); cmp->left = left; cmp->op = TokenType::BANG_EQUAL; cmp->right = nilLit; cmp->line = line;
        auto c = std::make_shared<ConditionalExpr>(); c->condition = cmp; c->whenTrue = left; c->whenFalse = right; c->line = line;
        return c;
    }
    auto ret = std::make_shared<ReturnStmt>(); ret->value = right; ret->line = line;
    auto body = std::make_shared<BlockStmt>(); body->statements.push_back(ret); body->line = line;
    auto fn = std::make_shared<FunctionStmt>(); fn->name = ""; fn->body = body; fn->line = line;
    auto lam = std::make_shared<LambdaExpr>(); lam->decl = fn; lam->line = line;
    auto call = std::make_shared<CallExpr>(); call->callee = "__else"; call->line = line;
    call->args.push_back(left); call->args.push_back(lam);
    return call;
}

// if (c) a else b — شرط كتعبير (≡ c ? a : b) بصياغة مقروءة؛ else إلزامية، وتتسلسل: if (a) 1 else if (b) 2 else 3
ExprPtr Parser::ifExpression(const Token& kw) {
    consume(TokenType::LPAREN, "Expected '(' after 'if' in an if-expression");
    auto cond = expression();
    consume(TokenType::RPAREN, "Expected ')' after if-expression condition");
    ++noElseExpr;                                       // else التالية تخصّ هذا الـ if لا معامِل else
    auto whenTrue = expression();
    --noElseExpr;
    if (!check(TokenType::ELSE))
        throw errRich(diag::Code::E0013_InvalidExpression, peek(), "an if-expression needs an `else` branch",
                      "`if (c) a else b` used as a value must produce a value on both paths; without `else` there is nothing to give back when c is false",
                      "add `else <value>`, or use the statement form `if (c) { ... }` (without `let x =`)", "'else'");
    advance(); // else
    auto whenFalse = expression();
    auto c = std::make_shared<ConditionalExpr>();
    c->condition = cond; c->whenTrue = whenTrue; c->whenFalse = whenFalse; c->line = kw.line;
    return c;
}

ExprPtr Parser::assignment() {
    const bool atStmtStart = exprStmtStart; exprStmtStart = false;
    auto expr = pipeline();
    // `x =[×]= e;` على مستوى العبارة: إسناد ضربي مشروط  x = positiveKeep(x * e, x)  (docs/positive.md)
    if (atStmtStart) {
        auto pc = std::dynamic_pointer_cast<CallExpr>(expr);
        if (pc && pc->callee == "__positive_cmp" && pc->args.size() == 2 && check(TokenType::SEMICOLON)) {
            ExprPtr tgt = pc->args[0];
            if (std::dynamic_pointer_cast<VariableExpr>(tgt) || std::dynamic_pointer_cast<IndexExpr>(tgt) || std::dynamic_pointer_cast<GetExpr>(tgt)) {
                if (!isSimpleTarget(tgt))
                    throw errRich(diag::Code::E0003_InvalidAssignment, peek(), "`=[×]=` assignment needs a simple target",
                                  "the target is read and written, so it must have no side effects (it is evaluated twice)",
                                  "use a variable, `arr[i]` or `obj.field` with plain names/numbers", "a variable, index or property");
                int ln = pc->line;
                auto prod = std::make_shared<BinaryExpr>(); prod->left = tgt; prod->op = TokenType::STAR; prod->right = pc->args[1]; prod->line = ln;
                auto keep = std::make_shared<CallExpr>(); keep->callee = "__positive_keep"; keep->args = {prod, tgt}; keep->line = ln;
                auto st = rinMakeStore(tgt, keep, ln);
                if (st) return st;
            }
        }
    }
    while (noElseExpr == 0 && check(TokenType::ELSE)) {      // a else b else c  (من اليسار: أول قيمة غير nil)
        Token e = advance();
        auto rhs = pipeline();
        expr = makeElseExpr(expr, rhs, e.line);
    }
    if (!rinNullishAssignAhead(tokens, current) && match({TokenType::QUESTION})) {
        Token q = previous();
        auto whenTrue = expression();
        consume(TokenType::COLON, "Expected ':' in conditional expression");
        auto whenFalse = assignment();
        auto c = std::make_shared<ConditionalExpr>();
        c->condition = expr; c->whenTrue = whenTrue; c->whenFalse = whenFalse; c->line = q.line;
        expr = c;
    }
    // Rin null-safe: x ??= e  ≡  x = x ?? e  (يُسنَد فقط إن كانت x هي nil؛ e كسولة). الهدف بسيط كما في `+=`.
    if (rinNullishAssignAhead(tokens, current) &&
        (std::dynamic_pointer_cast<VariableExpr>(expr) || std::dynamic_pointer_cast<IndexExpr>(expr) || std::dynamic_pointer_cast<GetExpr>(expr))) {
        Token opTok = advance(); advance(); advance();   // ? ? =
        if (!isSimpleTarget(expr))
            throw errRich(diag::Code::E0003_InvalidAssignment, opTok, "`?\?=` needs a simple target",
                          "`a ?\?= b` reads and writes the target, so the target must have no side effects (it is evaluated twice)",
                          "use a variable, `arr[i]`, or `obj.field` with plain names/numbers; otherwise write `t = f(); t ?\?= b;`");
        auto rhs = assignment();
        ExprPtr value = makeElseExpr(expr, rhs, opTok.line);
        if (auto var = std::dynamic_pointer_cast<VariableExpr>(expr)) {
            auto as = std::make_shared<AssignExpr>(); as->name = var->name; as->value = value; as->line = opTok.line; return as;
        }
        if (auto idx = std::dynamic_pointer_cast<IndexExpr>(expr)) {
            auto set = std::make_shared<IndexSetExpr>(); set->object = idx->object; set->index = idx->index; set->value = value; set->line = opTok.line; return set;
        }
        auto get = std::dynamic_pointer_cast<GetExpr>(expr);
        auto set = std::make_shared<SetExpr>(); set->object = get->object; set->name = get->name; set->value = value; set->line = opTok.line; return set;
    }
    // Rin For+: x += e  -= *= /= %=  و x++ / x--  (حلّ في المحلل إلى  x = x op e  — يعمل على المفسّر وRinVM)
    TokenType cOp = TokenType::EQUAL; bool isCompound = false, isIncDec = false;
    { int ck = rinCompoundAhead(tokens, current); if (ck == 1) { isCompound = true; cOp = tokens[current].type; } else if (ck == 2) { isIncDec = true; cOp = tokens[current].type; } }
    if ((isCompound || isIncDec) && (std::dynamic_pointer_cast<VariableExpr>(expr) || std::dynamic_pointer_cast<IndexExpr>(expr) || std::dynamic_pointer_cast<GetExpr>(expr))) {
        Token opTok = advance();
        if (!isSimpleTarget(expr))
            throw errRich(diag::Code::E0003_InvalidAssignment, opTok, "compound assignment needs a simple target",
                          "`a op= b` and `a++` read and write the target, so the target must have no side effects (it is evaluated twice)",
                          "use a variable, `arr[i]`, or `obj.field` with plain names/numbers; otherwise write `t = f(); t op= b;`");
        ExprPtr rhs;
        if (isIncDec) { advance(); { auto one = std::make_shared<LiteralExpr>(); one->kind = LiteralExpr::Kind::NUMBER; one->number = 1; one->line = opTok.line; rhs = one; } }
        else { advance(); rhs = assignment(); } // '='
        auto bin = std::make_shared<BinaryExpr>();
        bin->left = expr; bin->op = cOp; bin->right = rhs; bin->line = opTok.line;
        ExprPtr value = bin;
        if (auto var = std::dynamic_pointer_cast<VariableExpr>(expr)) {
            auto as = std::make_shared<AssignExpr>(); as->name = var->name; as->value = value; as->line = opTok.line; return as;
        }
        if (auto idx = std::dynamic_pointer_cast<IndexExpr>(expr)) {
            auto set = std::make_shared<IndexSetExpr>(); set->object = idx->object; set->index = idx->index; set->value = value; set->line = opTok.line; return set;
        }
        auto get = std::dynamic_pointer_cast<GetExpr>(expr);
        auto set = std::make_shared<SetExpr>(); set->object = get->object; set->name = get->name; set->value = value; set->line = opTok.line; return set;
    }
    // `a <=> b` تبديل (≡ [a, b] = [b, a]) · `expr ==> target` إسناد معكوس (≡ target = expr)، وتتسلسل: `1 ==> a ==> b`.
    if (check(TokenType::SWAP)) {
        Token sw = advance();
        auto rhs = pipeline();
        auto L = std::make_shared<ArrayExpr>(); L->elements = {expr, rhs}; L->line = sw.line;
        auto R = std::make_shared<ArrayExpr>(); R->elements = {rhs, expr}; R->line = sw.line;
        LetPattern pat; std::string why;
        if (!exprToAssignPattern(L, pat, why))
            throw errRich(diag::Code::E0003_InvalidAssignment, sw, "invalid swap target", why,
                          "swap variables, `arr[i]` or `obj.field`, e.g. `a <=> b;` or `{a <=> b}`", "a variable name, an index expression, or a property");
        checkPatternDuplicates(pat, sw);
        auto pa = std::make_shared<PatternAssignExpr>();
        pa->pattern = std::move(pat); pa->value = R; pa->line = sw.line;
        return pa;
    }
    while (check(TokenType::ARROW_R)) {
        Token ar = advance();
        auto target = pipeline();
        auto st = rinMakeStore(target, expr, ar.line);
        if (!st)
            throw errRich(diag::Code::E0003_InvalidAssignment, ar, "invalid target after `==>`",
                          "only a plain variable, an index expression (`x[i]`), or a property (`x.name`) can receive a value",
                          "write e.g. `5 ==> x;` or `a + 1 ==> arr[0];`", "a variable name, an index expression, or a property");
        expr = st;
    }
    if (match({TokenType::EQUAL})) {
        Token eq = previous();
        auto value = assignment();
        if (auto var = std::dynamic_pointer_cast<VariableExpr>(expr)) {
            auto assign = std::make_shared<AssignExpr>();
            assign->name = var->name;
            assign->value = value;
            assign->line = eq.line;
            return assign;
        }
        if (auto idx = std::dynamic_pointer_cast<IndexExpr>(expr)) {
            auto set = std::make_shared<IndexSetExpr>();
            set->object = idx->object;
            set->index = idx->index;
            set->value = value;
            set->line = eq.line;
            return set;
        }
        // OOP: object.name = value  ->  SetExpr (كتابة/تعديل حقل)، بنفس أسلوب IndexExpr->IndexSetExpr
        // أعلاه بالضبط: GetExpr التي بناها call() تُعاد صياغتها كهدف كتابة بدل هدف قراءة.
        if (auto get = std::dynamic_pointer_cast<GetExpr>(expr)) {
            auto set = std::make_shared<SetExpr>();
            set->object = get->object;
            set->name = get->name;
            set->value = value;
            set->line = eq.line;
            return set;
        }
        // let+: [a, b] = [b, a];  تفكيك على متغيّرات موجودة (تبديل القيم). الطرف الأيسر يُحوَّل من ArrayExpr
        // إلى LetPattern: أسماء، `_` للتخطّي، `[x = 1]` لقيمة افتراضية، وقوائم متداخلة.
        if (auto arr = std::dynamic_pointer_cast<ArrayExpr>(expr)) {
            LetPattern pat; std::string why;
            if (exprToAssignPattern(arr, pat, why)) {
                checkPatternDuplicates(pat, eq);
                auto pa = std::make_shared<PatternAssignExpr>();
                pa->pattern = std::move(pat);
                pa->value = value;
                pa->line = eq.line;
                return pa;
            }
            throw errRich(diag::Code::E0003_InvalidAssignment, eq, "invalid destructuring assignment target", why,
                          "use variables, `arr[i]`, `obj.field`, `_`, and nested `[...]` lists, e.g. `[a, b] = [b, a];`",
                          "a list of variable names");
        }
        throw errRich(diag::Code::E0003_InvalidAssignment, eq, "invalid assignment target",
                      "only a plain variable (`x = ...`), an index expression (`x[i] = ...`), or a "
                      "property (`x.name = ...`) can appear on the left of '='; the expression the "
                      "parser built for the left-hand side here is none of those",
                      "assign to a variable, an index expression, or a property instead, e.g. "
                      "`x = value;`, `x[0] = value;`, or `x.name = value;`",
                      "a variable name, an index expression, or a property");
    }
    return expr;
}

// مُشغّل الأنابيب |> : يسمح ببناء خطوط أنابيب بيانات/إحصاء بشكل قابل للقراءة
//   input |> step1() |> step2(arg)   يُكافئ   step2(step1(input), arg)
// القيمة الموجودة على يسار |> تُمرَّر دائماً كأول وسيط للنداء الموجود على اليمين.
// يمكن كتابة اسم دالة بدون أقواس على يمين |> فتُعامل كنداء بلا وسائط إضافية: data |> mean
// a ?? b  ⇒  a إن لم تكن nil وإلا b (كسولة؛ نفس دلالة `a else b`). أدنى من `or` وأعلى من `|>`. تتسلسل من اليسار.
ExprPtr Parser::nullish() {
    auto expr = logicOr();
    while (rinNullishAhead(tokens, current) && !rinNullishAssignAhead(tokens, current)) {
        Token q = advance(); advance();                 // ? ?
        auto rhs = logicOr();
        expr = makeElseExpr(expr, rhs, q.line);
    }
    return expr;
}

ExprPtr Parser::pipeline() {
    auto expr = nullish();
    int stageCount = 0; // عدد مراحل |> في هذه السلسلة (لأجل RinFlow -- انظر CallExpr::pipelineStageCount)
    while (match({TokenType::PIPE})) {
        Token opTok = previous();
        // `x |> $` / `x |> $ "وسم"` : `$` (print) كمصبّ داخل الأنبوب ≡ __tap(x[, "وسم"]) — يطبع ويمرّر القيمة كما هي
        // فتتابع السلسلة. (كانت `$` هنا خطأ بناء، فلا تعارض.)  docs/merge_concepts.md
        ExprPtr rhs;
        if (check(TokenType::PRINT)) {
            Token pt = advance();
            auto tapCall = std::make_shared<CallExpr>();
            tapCall->callee = "__tap";
            tapCall->line = pt.line;
            if (!check(TokenType::PIPE) && !check(TokenType::SEMICOLON) && !check(TokenType::RPAREN) &&
                !check(TokenType::COMMA) && !check(TokenType::RBRACKET) && !check(TokenType::RBRACE) && !isAtEnd())
                tapCall->args.push_back(logicOr());
            rhs = tapCall;
        } else {
            rhs = logicOr();
        }

        std::shared_ptr<CallExpr> callExpr = std::dynamic_pointer_cast<CallExpr>(rhs);
        if (!callExpr) {
            if (auto var = std::dynamic_pointer_cast<VariableExpr>(rhs)) {
                callExpr = std::make_shared<CallExpr>();
                callExpr->callee = var->name;
                callExpr->line = var->line;
            } else {
                throw errRich(diag::Code::E0013_InvalidExpression, opTok,
                              "expected a function call (e.g. 'step()') after '|>'",
                              "'|>' pipes its left-hand value into a function call on the right, so "
                              "the right side must be either a call like `step()` or a bare function "
                              "name like `step` (treated as a no-argument call); the expression here "
                              "is neither",
                              "put a function name or call on the right of '|>', e.g. `x |> step()` "
                              "or `x |> step`",
                              "a function call or function name");
            }
        }

        auto piped = std::make_shared<CallExpr>();
        piped->callee = callExpr->callee;
        piped->line = opTok.line;
        piped->args.push_back(expr); // القيمة القادمة من يسار |> تصبح أول وسيط
        for (auto& a : callExpr->args) piped->args.push_back(a);
        piped->isPipelineNode = true; // انظر rin_ast.h: CallExpr::isPipelineNode
        expr = piped;
        stageCount++;
    }
    // فقط الحلقة الأخيرة (جذر السلسلة الكاملة) تحمل isPipelineRoot/pipelineStageCount؛ هذا لا يغيّر
    // شيئاً في التنفيذ العادي (evaluate() العادية تتجاهل هذين الحقلين تماماً)، ويُستخدَم حصراً من
    // RinFlowEngine عند تشغيل البرنامج كـ Flow (انظر Interpreter::runProgramAsFlow في rin_interpreter.cpp).
    if (stageCount > 0) {
        if (auto rootCall = std::dynamic_pointer_cast<CallExpr>(expr)) {
            rootCall->isPipelineRoot = true;
            rootCall->pipelineStageCount = stageCount;
        }
    }
    return expr;
}

ExprPtr Parser::logicOr() {
    auto expr = logicAnd();
    while (match({TokenType::OR})) {
        auto op = previous().type;
        auto right = logicAnd();
        auto l = std::make_shared<LogicalExpr>();
        l->left = expr; l->op = op; l->right = right;
        expr = l;
    }
    return expr;
}

ExprPtr Parser::logicAnd() {
    auto expr = equality();
    while (match({TokenType::AND})) {
        auto op = previous().type;
        auto right = equality();
        auto l = std::make_shared<LogicalExpr>();
        l->left = expr; l->op = op; l->right = right;
        expr = l;
    }
    return expr;
}

ExprPtr Parser::equality() {
    auto expr = comparison();
    while (match({TokenType::EQUAL_EQUAL, TokenType::BANG_EQUAL, TokenType::NOT_SAME, TokenType::COPY_OF, TokenType::SAME_SHAPE, TokenType::POSITIVE})) {
        auto op = previous().type;
        if (op == TokenType::POSITIVE) { expr = positiveOperand(expr, previous()); continue; }   // =[×]= (docs/positive.md)
        auto right = comparison();
        auto b = std::make_shared<BinaryExpr>();
        b->left = expr; b->op = op; b->right = right;
        expr = b;
    }
    return expr;
}

// عوامل البتّات الكلمية (أسبقيتها بين الجمع والمقارنة كما في بايثون): a shl b ثم a band b ثم a bxor b ثم a bor b
// تُحوَّل إلى numberShl/numberShr/numberBitAnd/numberBitXor/numberBitOr — أعداد صحيحة غير سالبة حتى 2^53.
ExprPtr Parser::bitwise() {
    std::function<ExprPtr(int)> level = [&](int lv) -> ExprPtr {
        if (lv == 4) return term();
        ExprPtr e = level(lv + 1);
        for (;;) {
            if (!check(TokenType::IDENT)) break;
            const std::string& w = peek().lexeme;
            const char* fn = nullptr;
            if (lv == 0 && w == "bor") fn = "numberBitOr";
            else if (lv == 1 && w == "bxor") fn = "numberBitXor";
            else if (lv == 2 && w == "band") fn = "numberBitAnd";
            else if (lv == 3 && w == "shl") fn = "numberShl";
            else if (lv == 3 && w == "shr") fn = "numberShr";
            if (!fn) break;
            Token kw = advance();
            ExprPtr r = level(lv + 1);
            auto c = std::make_shared<CallExpr>(); c->callee = fn; c->line = kw.line;
            c->args.push_back(e); c->args.push_back(r);
            e = c;
        }
        return e;
    };
    return level(0);
}

ExprPtr Parser::comparison() {
    auto expr = bitwise();
    for (;;) {
        if (match({TokenType::LESS, TokenType::LESS_EQUAL, TokenType::GREATER, TokenType::GREATER_EQUAL, TokenType::COMPARE3})) {
            auto op = previous().type;
            auto right = bitwise();
            auto b = std::make_shared<BinaryExpr>();
            b->left = expr; b->op = op; b->right = right;
            expr = b;
            continue;
        }
        // `a in b` -> contains(b, a)  (عضوية في مصفوفة/نص)؛ كلمة سياقية لا تتعارض مع for ... in
        if (noInOp == 0 && check(TokenType::IDENT) && peek().lexeme == "in" && !check(TokenType::END_OF_FILE)) {
            Token kw = advance();
            auto rhs = bitwise();
            auto c = std::make_shared<CallExpr>(); c->callee = "contains"; c->line = kw.line;
            c->args.push_back(rhs); c->args.push_back(expr);
            expr = c;
            continue;
        }
        // Rin 1.0: `value instanceof ClassName` -> oop.isInstance(value, "ClassName")
        // كلمة سياقية (IDENT) يتبعها اسم نوع، فلا تتعارض مع أي متغيّر يحمل الاسم نفسه.
        if (check(TokenType::IDENT) && peek().lexeme == "instanceof" && checkNext(TokenType::IDENT)) {
            Token kw = advance();
            Token cls = advance();
            auto c = std::make_shared<CallExpr>();
            c->callee = "oop.isInstance";
            c->line = kw.line;
            auto lit = std::make_shared<LiteralExpr>();
            lit->kind = LiteralExpr::Kind::STRING;
            lit->str = cls.lexeme;
            c->args.push_back(expr);
            c->args.push_back(lit);
            expr = c;
            continue;
        }
        break;
    }
    return expr;
}

ExprPtr Parser::term() {
    auto expr = factor();
    while (!rinCompoundAhead(tokens, current) && match({TokenType::PLUS, TokenType::MINUS})) {
        auto op = previous().type;
        auto right = factor();
        auto b = std::make_shared<BinaryExpr>();
        b->left = expr; b->op = op; b->right = right;
        expr = b;
    }
    return expr;
}

ExprPtr Parser::factor() {
    auto expr = unary();
    while (!rinCompoundAhead(tokens, current) && match({TokenType::STAR, TokenType::SLASH, TokenType::PERCENT})) {
        auto op = previous().type;
        auto right = unary();
        auto b = std::make_shared<BinaryExpr>();
        b->left = expr; b->op = op; b->right = right;
        expr = b;
    }
    return expr;
}

ExprPtr Parser::unary() {
    if (match({TokenType::BANG, TokenType::MINUS})) {
        auto op = previous().type;
        auto right = unary();
        auto u = std::make_shared<UnaryExpr>();
        u->op = op; u->right = right;
        return u;
    }
    auto base = call();
    if (rinStarStarAt(tokens, current)) {            // a ** b  (يمين الترابط، أقوى من الضرب): pow(a, b)
        Token st = advance(); advance();
        auto exponent = unary();
        auto pw = std::make_shared<CallExpr>(); pw->callee = "pow"; pw->line = st.line;
        pw->args.push_back(base); pw->args.push_back(exponent);
        return pw;
    }
    return base;
}

ExprPtr Parser::call() {
    auto expr = primary();
    // سلسلة اختيارية `a?.b` `a?.[i]` `a?.(x)`: كل `?.` يقسم السلسلة؛ إن كان ما قبله nil تنتهي السلسلة كلها بـ nil
    // (يُختصر ما بعدها). تنفيذاً: __optchain(a, fun(__ocN) { return __ocN.b...; }) — a تُقيَّم مرة واحدة.
    std::vector<std::pair<ExprPtr, std::string>> optLinks;
    auto wrapOpt = [&](ExprPtr e) -> ExprPtr {
        for (size_t i = optLinks.size(); i-- > 0;) {
            int ln = optLinks[i].first ? optLinks[i].first->line : 0;
            auto ret = std::make_shared<ReturnStmt>(); ret->value = e; ret->line = ln;
            auto body = std::make_shared<BlockStmt>(); body->statements.push_back(ret); body->line = ln;
            auto fn = std::make_shared<FunctionStmt>(); fn->name = ""; fn->params = {optLinks[i].second}; fn->paramTypes = {""}; fn->body = body; fn->line = ln;
            auto lam = std::make_shared<LambdaExpr>(); lam->decl = fn; lam->line = ln;
            auto c = std::make_shared<CallExpr>(); c->callee = "__optchain"; c->line = ln;
            c->args.push_back(optLinks[i].first); c->args.push_back(lam);
            e = c;
        }
        optLinks.clear();
        return e;
    };
    for (;;) {
        if (int ok = rinOptChainAhead(tokens, current)) {
            Token q = advance();                                  // ?
            if (ok != 1) advance();                               // `.` قبل `[` أو `(` ؛ وللاسم تُترك لفرع DOT أدناه
            std::string tmp = "__oc" + std::to_string(++g_optChainSeq);
            optLinks.push_back({expr, tmp});
            auto v = std::make_shared<VariableExpr>(); v->name = tmp; v->line = q.line;
            expr = v;
            continue;
        }
        std::vector<std::string> tArgs;   // Generics: Name<Int>(...)
        if (check(TokenType::LESS)) {
            if (auto gv = std::dynamic_pointer_cast<VariableExpr>(expr))
                if (genericCallAhead(gv->name)) tArgs = typeArgList();
        }
        if (match({TokenType::LPAREN})) {
            auto var = std::dynamic_pointer_cast<VariableExpr>(expr);
            if (!var) {
                // Not a plain name -> call whatever VALUE this expression evaluates to instead of
                // the old hard error (see CallValueExpr in rin_ast.h): covers `arr[0]()`,
                // `(fun(x){...})(1)`, `getFn()()`, etc.
                auto cv = std::make_shared<CallValueExpr>();
                cv->callee = expr;
                cv->line = previous().line;
                if (!check(TokenType::RPAREN)) {
                    do {
                        cv->args.push_back(argExpression());
                    } while (match({TokenType::COMMA}));
                }
                consume(TokenType::RPAREN, "Expected ')' after arguments");
                expr = cv;
                continue;
            }
            auto c = std::make_shared<CallExpr>();
            c->callee = var->name;
            c->typeArgs = tArgs;
            c->line = previous().line;
            if (!check(TokenType::RPAREN)) {
                do {
                    c->args.push_back(argExpression());
                } while (match({TokenType::COMMA}));
            }
            consume(TokenType::RPAREN, "Expected ')' after arguments");
            expr = c;
        } else if (check(TokenType::LBRACKET) &&
                   !(g_litItemDepth > 0 && (peek().line != previous().line || peek().col > previous().endCol)) &&
                   match({TokenType::LBRACKET})) {
            Token bracket = previous();
            if (check(TokenType::COLON) || true) {
                ExprPtr lo, hi;
                bool isSlice = false;
                if (check(TokenType::COLON)) { isSlice = true; }
                else {
                    lo = expression();
                    if (check(TokenType::COLON)) isSlice = true;
                }
                if (isSlice) {                                      // a[i:j] / a[:j] / a[i:]  ->  slice(a, i, j)
                    advance(); // ':'
                    if (!check(TokenType::RBRACKET)) hi = expression();
                    consume(TokenType::RBRACKET, "Expected ']' after slice");
                    auto sc = std::make_shared<CallExpr>(); sc->callee = "__sliceRange"; sc->line = bracket.line;
                    auto nilLit = [&](){ auto n = std::make_shared<LiteralExpr>(); n->kind = LiteralExpr::Kind::NIL; n->line = bracket.line; return n; };
                    sc->args.push_back(expr); sc->args.push_back(lo ? lo : nilLit()); sc->args.push_back(hi ? hi : nilLit());
                    expr = sc;
                    continue;
                }
                consume(TokenType::RBRACKET, "Expected ']' after index");
                auto ie2 = std::make_shared<IndexExpr>();
                ie2->object = expr; ie2->index = lo; ie2->line = bracket.line;
                expr = ie2;
                continue;
            }
            auto index = expression();
            consume(TokenType::RBRACKET, "Expected ']' after index");
            auto ie = std::make_shared<IndexExpr>();
            ie->object = expr;
            ie->index = index;
            ie->line = bracket.line;
            expr = ie;
        } else if (match({TokenType::DOT})) {
            // Namespace calls: make.qr(), container.make.qr(), artifact.info() ...
            // تُحوَّل إلى Callee string قبل إنشاء GetExpr، حتى تصل مباشرة إلى natives.
            Token dot = previous();
            // TEXT مسموح أيضاً كاسم خاصية (r.text) -- ناتج make.ocr / make.image.text يحمل حقل "text"؛ كان
            // يُرفَض سابقاً لأن `text` كلمة مفتاحية. إضافي بحت: لم يكن أي برنامج صالح يصل إلى هنا بهذا الرمز.
            Token nameTok = check(TokenType::IDENT) ? advance() : (check(TokenType::TEXT) ? advance() : consume(TokenType::FILE_KW, "Expected property or method name after '.'"));
            std::vector<std::string> dotTArgs;   // Generics: obj.method<Int>(...)
            if (check(TokenType::LESS) && genericCallAhead(nameTok.lexeme)) dotTArgs = typeArgList();
            if (auto root = std::dynamic_pointer_cast<VariableExpr>(expr)) {
                std::string ns = root->name + "." + nameTok.lexeme;
                if (check(TokenType::LPAREN)) {
                    advance();
                    auto c = std::make_shared<CallExpr>();
                    c->callee = ns; c->line = dot.line; c->typeArgs = dotTArgs;
                    if (!check(TokenType::RPAREN)) {
                        do { c->args.push_back(argExpression()); } while (match({TokenType::COMMA}));
                    }
                    consume(TokenType::RPAREN, "Expected ')' after arguments");
                    expr = c;
                    continue;
                }
                // Keep walking the namespace: make.qr.render(...) and container.make.qr(...)
                // are handled by the next DOT iteration when there is no call yet.
                auto ge = std::make_shared<GetExpr>();
                ge->object = expr; ge->name = nameTok.lexeme; ge->line = dot.line;
                expr = ge;
            } else if (auto chain = std::dynamic_pointer_cast<GetExpr>(expr)) {
                // Namespace chain beyond two segments is represented as a GetExpr chain; if the
                // final segment is called, flatten it to the same native callee convention.
                auto callRoot = std::dynamic_pointer_cast<VariableExpr>(chain->object);
                (void)callRoot;
                if (match({TokenType::LPAREN})) {
                    std::function<std::string(const ExprPtr&)> namespaceName = [&](const ExprPtr& e) -> std::string {
                        if (auto v = std::dynamic_pointer_cast<VariableExpr>(e)) return v->name;
                        if (auto g = std::dynamic_pointer_cast<GetExpr>(e)) return namespaceName(g->object) + "." + g->name;
                        return std::string();
                    };
                    std::string ns = namespaceName(chain) + "." + nameTok.lexeme;
                    auto c = std::make_shared<CallExpr>(); c->callee = ns; c->line = dot.line; c->typeArgs = dotTArgs;
                    if (!check(TokenType::RPAREN)) { do { c->args.push_back(argExpression()); } while (match({TokenType::COMMA})); }
                    consume(TokenType::RPAREN, "Expected ')' after arguments");
                    expr = c; continue;
                }
                auto ge = std::make_shared<GetExpr>(); ge->object = expr; ge->name = nameTok.lexeme; ge->line = dot.line; expr = ge;
            } else if (match({TokenType::LPAREN})) {
                auto mc = std::make_shared<MethodCallExpr>();
                mc->object = expr;
                mc->method = nameTok.lexeme;
                mc->typeArgs = dotTArgs;
                mc->line = dot.line;
                if (!check(TokenType::RPAREN)) {
                    do {
                        mc->args.push_back(argExpression());
                    } while (match({TokenType::COMMA}));
                }
                consume(TokenType::RPAREN, "Expected ')' after method arguments");
                expr = mc;
            } else {
                auto ge = std::make_shared<GetExpr>();
                ge->object = expr;
                ge->name = nameTok.lexeme;
                ge->line = dot.line;
                expr = ge;
            }
        } else {
            break;
        }
    }
    return optLinks.empty() ? expr : wrapOpt(expr);
}

static bool startsLiteralItem(TokenType t); // تعريفها أدناه (فاصلة اختيارية في القوائم)

// msg / msg! / msg? / msg+ / msg# "نص" [{meta}] [code X]  ≡  message(level, "نص", meta?, code?)   (docs/message.md)
// سياقية فقط: لا تُفعَّل إلا إذا جاء نص مباشرة بعد `msg` (أو بعد علامة ملاصقة له)، فلا تمسّ المتغير `msg` ولا `msg + "x"`.
ExprPtr Parser::msgShorthand() {
    if (!check(TokenType::IDENT) || current + 1 >= tokens.size()) return nullptr;
    const Token& t0 = peek();
    std::string level; size_t bodyIdx = 0;
    if (t0.lexeme == "msg#" && tokens[current + 1].type == TokenType::STRING) { level = "debug"; bodyIdx = current + 1; }
    else if (t0.lexeme == "msg") {
        const Token& t1 = tokens[current + 1];
        if (t1.type == TokenType::STRING) { level = "info"; bodyIdx = current + 1; }
        else if ((t1.type == TokenType::BANG || t1.type == TokenType::QUESTION || t1.type == TokenType::PLUS) &&
                 t1.line == t0.line && t1.col == t0.endCol && current + 2 < tokens.size() &&
                 tokens[current + 2].type == TokenType::STRING) {
            level = t1.type == TokenType::BANG ? "error" : t1.type == TokenType::QUESTION ? "warning" : "success";
            bodyIdx = current + 2;
        }
    }
    if (level.empty()) return nullptr;
    Token kw = advance();
    while (current < bodyIdx) advance();
    auto call = std::make_shared<CallExpr>();
    call->callee = "message"; call->line = kw.line;
    auto lv = std::make_shared<LiteralExpr>(); lv->kind = LiteralExpr::Kind::STRING; lv->str = level; lv->line = kw.line;
    call->args.push_back(lv);
    call->args.push_back(primary());           // النص (يدعم القوالب كأي نص)
    ExprPtr meta, code;
    for (int guard = 0; guard < 2; guard++) {
        if (!meta && check(TokenType::LBRACE) && current + 2 < tokens.size() &&
            (tokens[current + 1].type == TokenType::RBRACE ||
             ((tokens[current + 1].type == TokenType::IDENT || tokens[current + 1].type == TokenType::STRING) &&
              tokens[current + 2].type == TokenType::COLON))) { meta = primary(); continue; }
        if (!code && check(TokenType::IDENT) && peek().lexeme == "code" && current + 1 < tokens.size() &&
            (tokens[current + 1].type == TokenType::STRING || tokens[current + 1].type == TokenType::IDENT ||
             tokens[current + 1].type == TokenType::NUMBER)) { advance(); code = primary(); continue; }
        break;
    }
    if (meta || code) {
        if (!meta) { auto n = std::make_shared<LiteralExpr>(); n->kind = LiteralExpr::Kind::NIL; n->line = kw.line; meta = n; }
        call->args.push_back(meta);
        if (code) call->args.push_back(code);
    }
    return call;
}

ExprPtr Parser::primary() {
    if (ExprPtr m = msgShorthand()) return m;
    if (atLockRef()) {   // `<<main.lock["NAME"]>>` = فتح السرّ ؛ `<<main.lock[]>>` = أسماء الأسرار
        bool hasName = false, eq = false; int ln = 0;
        ExprPtr nm = lockRefName(hasName, eq, ln);
        if (eq) throw errRich(diag::Code::E0013_InvalidExpression, previous(), "`<<main.lock[...]>>=` is a seal, not a value",
                              "sealing is a statement: `let <<main.lock[\"NAME\"]>> = value;`", "to read a secret write `let v = <<main.lock[\"NAME\"]>>;`", "an expression");
        auto c = std::make_shared<CallExpr>(); c->line = ln;
        if (hasName) { c->callee = "main.lock.get"; c->args = {nm}; } else { c->callee = "main.lock.names"; }
        return c;
    }
    if (check(TokenType::IF) && checkNext(TokenType::LPAREN)) { Token kw = advance(); return ifExpression(kw); }
    if (check(TokenType::ELSE))
        throw errRich(diag::Code::E0013_InvalidExpression, peek(), "`else` has nothing to attach to",
                      "`else` follows an `if`/`when` branch, a loop, `try`, `match`, `trial` or `let x = value`, or sits between two values (`a else b`); here it starts a statement or an operand",
                      "check the braces/`;` of the `if` above it, or write `value else fallback` if you meant a default", "an expression");
    if (atReducer(current)) return reduceComprehension(); // sum each x in xs yield e  (Loops v3)
    // @name / @"a.b" في موضع تعبير = عناصر الحاوية كمصدر للحلقات: each d in @users where .. { }  ≡ each d in #items("users")
    // (الحاوية المعلنة `@users.doc` عبارة لا تعبير، فلا تعارض: هنا `@` بعدها اسم/نص وليست بداية عبارة).
    if (check(TokenType::AT) && current + 1 < tokens.size() &&
        (tokens[current + 1].type == TokenType::IDENT || tokens[current + 1].type == TokenType::STRING)) {
        Token at = advance(); Token nm = advance();
        auto nameLit = std::make_shared<LiteralExpr>();
        nameLit->kind = LiteralExpr::Kind::STRING; nameLit->str = nm.lexeme; nameLit->line = at.line;
        auto call = std::make_shared<CallExpr>();
        call->callee = "#items"; call->args.push_back(nameLit); call->line = at.line;
        return call;
    }
    if (match({TokenType::FALSE})) {
        auto e = std::make_shared<LiteralExpr>();
        e->kind = LiteralExpr::Kind::BOOL; e->boolean = false; return e;
    }
    if (match({TokenType::TRUE})) {
        auto e = std::make_shared<LiteralExpr>();
        e->kind = LiteralExpr::Kind::BOOL; e->boolean = true; return e;
    }
    if (match({TokenType::NIL})) {
        auto e = std::make_shared<LiteralExpr>();
        e->kind = LiteralExpr::Kind::NIL; return e;
    }
    if (check(TokenType::NUMBER) && current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT &&
        tokens[current + 1].line == tokens[current].line && tokens[current + 1].col == tokens[current].endCol) {
        // مدّة مباشرة في أي تعبير (docs/TIMER.md): 30s · 500ms · 1.5h · 1h30m => رقم بالميلي ثانية. الالتصاق شرط، فلا يلتبس مع كود قائم.
        double total = 0;
        if (rinParseDurChain(tokens[current].number, tokens[current + 1].lexeme, total)) {
            int ln = tokens[current].line; advance(); advance();
            auto e = std::make_shared<LiteralExpr>();
            e->kind = LiteralExpr::Kind::NUMBER; e->number = total; e->line = ln; return e;
        }
    }
    if (match({TokenType::NUMBER})) {
        auto e = std::make_shared<LiteralExpr>();
        e->kind = LiteralExpr::Kind::NUMBER; e->number = previous().number; return e;
    }
    if (match({TokenType::STRING})) {
        auto e = std::make_shared<LiteralExpr>();
        e->kind = LiteralExpr::Kind::STRING; e->str = previous().lexeme; return e;
    }
    // دوال السهم:  x => expr   (a, b) => expr   () => expr   x => { ... }   — تُحوَّل إلى LambdaExpr عادية.
    {
        std::vector<std::string> aparams;
        bool isArrow = false;
        size_t after = current;
        if (check(TokenType::IDENT) && rinFatArrowAt(tokens, current + 1)) {
            aparams.push_back(peek().lexeme); isArrow = true; after = current + 3;
        } else if (check(TokenType::LPAREN)) {
            size_t j = current + 1; bool okList = true;
            if (j < tokens.size() && tokens[j].type == TokenType::RPAREN) { /* () */ }
            else {
                for (;;) {
                    if (j >= tokens.size() || tokens[j].type != TokenType::IDENT) { okList = false; break; }
                    aparams.push_back(tokens[j].lexeme); ++j;
                    if (j < tokens.size() && tokens[j].type == TokenType::COMMA) { ++j; continue; }
                    break;
                }
            }
            if (okList && j < tokens.size() && tokens[j].type == TokenType::RPAREN && rinFatArrowAt(tokens, j + 1)) {
                isArrow = true; after = j + 3;
            } else aparams.clear();
        }
        if (isArrow) {
            Token startTok = peek();
            current = after;                                   // نتجاوز المعاملات و `=>`
            auto fn = std::make_shared<FunctionStmt>();
            fn->name = ""; fn->params = aparams; fn->paramTypes.assign(aparams.size(), std::string()); fn->line = startTok.line;
            if (check(TokenType::LBRACE)) {
                advance();
                int savedLoopDepth = loopDepth;
                auto savedLS_ = std::move(loopStack); auto savedLB_ = std::move(labels); loopStack.clear(); labels.clear();
                int savedGoalDepth = goalDepth; loopDepth = 0; goalDepth = 0;
                fn->body = block();
                loopDepth = savedLoopDepth; loopStack = std::move(savedLS_); labels = std::move(savedLB_); goalDepth = savedGoalDepth;
            } else {
                const int savedElse = noElseExpr; noElseExpr = 0;
                auto bodyExpr = assignment();
                noElseExpr = savedElse;
                auto ret = std::make_shared<ReturnStmt>(); ret->value = bodyExpr; ret->line = startTok.line;
                auto body = std::make_shared<BlockStmt>(); body->statements.push_back(ret); body->line = startTok.line;
                fn->body = body;
            }
            auto lam = std::make_shared<LambdaExpr>(); lam->decl = fn; lam->line = startTok.line;
            return lam;
        }
    }
    // fun(params) { body } as an EXPRESSION -> anonymous function literal (see LambdaExpr in
    // rin_ast.h). primary() only runs where an expression is expected, so this can never fire for
    // a statement-starting `fun name(...) { ... }` (that is consumed by Parser::declaration()/
    // functionDeclaration() before statement/expression parsing is ever reached) -- purely
    // additive, no existing 'fun' parse path changes.
    if (check(TokenType::FUN)) {
        Token funTok = advance(); // 'fun'
        consume(TokenType::LPAREN, "Expected '(' after 'fun'");
        std::vector<std::string> params;
        std::vector<std::string> paramTypes;
        std::vector<ExprPtr> paramDefaults;
        if (!check(TokenType::RPAREN)) {
            do {
                params.push_back(consume(TokenType::IDENT, "Expected parameter name").lexeme);
                std::string paramType;
                if (match({TokenType::COLON})) {
                    paramType = typeExpr();
                }
                paramTypes.push_back(paramType);
                { ExprPtr dv; if (match({TokenType::EQUAL})) dv = assignment(); paramDefaults.push_back(dv); }
            } while (match({TokenType::COMMA}));
        }
        consume(TokenType::RPAREN, "Expected ')' after parameters");
        std::string returnType;
        if (match({TokenType::COLON})) {
            returnType = typeExpr();
        }
        consume(TokenType::LBRACE, "Expected '{' before function body");
        int savedLoopDepth = loopDepth;
    auto savedLS_ = std::move(loopStack); auto savedLB_ = std::move(labels); loopStack.clear(); labels.clear();
        int savedGoalDepth = goalDepth;
        loopDepth = 0;
        goalDepth = 0;
        auto body = block();
        loopDepth = savedLoopDepth; loopStack = std::move(savedLS_); labels = std::move(savedLB_);
        goalDepth = savedGoalDepth;
        auto fn = std::make_shared<FunctionStmt>();
        fn->name = ""; // anonymous
        fn->params = params;
        fn->paramTypes = paramTypes;
        fn->returnType = returnType;
        fn->body = body;
        fn->line = funTok.line;
        rinApplyParamDefaults(*fn, paramDefaults, funTok.line);
        auto lambda = std::make_shared<LambdaExpr>();
        lambda->decl = fn;
        lambda->line = funTok.line;
        return lambda;
    }
    // goal { ... } -> كتلة هدف تُقيَّم كتعبير (انظر GoalExpr/AchieveStmt في rin_ast.h للشرح
    // الكامل). يجب فحصها *قبل* IDENT العام أدناه وإلا لالتُقِطت "goal" كاسم متغيّر عادي. 'goal'
    // كلمة سياقية غير محجوزة، مُميَّزة فقط عند ظهورها IDENT("goal") متبوعة مباشرة بـ '{' — فاستخدام
    // "goal" اسم متغيّر عادي (goal + 1، goal(x)، let goal = 5، ...) يبقى يعمل بلا أي تغيير.
    // try EXPR [else FALLBACK] — تعبير: قيمة EXPR، أو عند أي خطأ FALLBACK (nil إن غابت). يدمج try + else + let/args/return.
    // يُميَّز عن try { } (جملة) بما يلي الكلمة؛ وعن نداء دالة اسمها try بأن لا يلي try القوس '('.
    if (check(TokenType::IDENT) && peek().lexeme == "try" && current + 1 < tokens.size()) {
        const TokenType nx = tokens[current + 1].type;
        if (nx == TokenType::IDENT || nx == TokenType::NUMBER || nx == TokenType::STRING || nx == TokenType::LBRACKET ||
            nx == TokenType::TRUE || nx == TokenType::FALSE || nx == TokenType::NIL || nx == TokenType::MINUS || nx == TokenType::BANG) {
            Token kw = advance(); // 'try'
            ++noElseExpr;
            auto operand = pipeline();
            ExprPtr fb;
            if (check(TokenType::ELSE) && !checkNext(TokenType::LBRACE)) { advance(); fb = pipeline(); }
            --noElseExpr;
            auto call = std::make_shared<CallExpr>(); call->callee = "__try"; call->line = kw.line;
            call->args.push_back(makeThunk(operand, kw.line));
            if (fb) call->args.push_back(makeThunk(fb, kw.line));
            else { auto nl = std::make_shared<LiteralExpr>(); nl->kind = LiteralExpr::Kind::NIL; nl->line = kw.line; call->args.push_back(nl); }
            return call;
        }
    }
    // حلقة كتعبير: let r = for (let x in xs) { if (c) { achieve x; } } else { achieve d; };  (for/while/loop/retry/repeat)
    // تُلفّ في goal: قيمتها قيمة أول achieve (وإلا nil) — «ابحث وإلا فبديل» بلا متغيّر وسيط ولا دالة.
    if (check(TokenType::FOR) || check(TokenType::WHILE) ||
        (check(TokenType::IDENT) && peek().lexeme == "each" && atEachForm(current)) ||
        (check(TokenType::IDENT) && (peek().lexeme == "loop" || peek().lexeme == "retry" || peek().lexeme == "repeat") && current + 1 < tokens.size() &&
         (tokens[current + 1].type == TokenType::LBRACE || tokens[current + 1].type == TokenType::NUMBER || tokens[current + 1].type == TokenType::IDENT))) {
        const int ln = peek().line;
        goalDepth++;
        auto lp = declaration();
        goalDepth--;
        auto g = std::make_shared<GoalExpr>(); g->line = ln;
        g->body = std::make_shared<BlockStmt>(); g->body->line = ln;
        g->body->statements.push_back(lp);
        return g;
    }
    // match (x) { case v { achieve a; } else { achieve b; } } كتعبير: يُلفّ في goal فيعيد قيمة أول achieve (وإلا nil)
    if (check(TokenType::IDENT) && peek().lexeme == "match" && (checkNext(TokenType::LPAREN) || checkNext(TokenType::LBRACE))) {
        Token kw = advance(); // 'match'
        goalDepth++;
        auto m = matchStatement();
        goalDepth--;
        auto g = std::make_shared<GoalExpr>(); g->line = kw.line;
        g->body = std::make_shared<BlockStmt>(); g->body->line = kw.line;
        g->body->statements.push_back(m);
        return g;
    }
    if (check(TokenType::IDENT) && peek().lexeme == "goal" && checkNext(TokenType::LBRACE)) {
        Token goalTok = advance(); // 'goal'
        advance(); // '{'
        auto e = std::make_shared<GoalExpr>();
        e->line = goalTok.line;
        goalDepth++;
        e->body = block(); // يستهلك '}' المطابقة بنفسه
        goalDepth--;
        return e;
    }
    // `show(x)` is lexed as PRINT (keyword synonym of print) but in EXPRESSION position followed by '('
    // it is the built-in indsin action show(warpCell) (onTap=show(dialogOpen);) -- treat as identifier.
    if (check(TokenType::PRINT) && peek().lexeme == "show" && checkNext(TokenType::LPAREN)) tokens[current].type = TokenType::IDENT;
    if (match({TokenType::IDENT, TokenType::CONTAINER})) {
        auto e = std::make_shared<VariableExpr>();
        e->name = previous().lexeme;
        e->line = previous().line;
        return e;
    }
    if (match({TokenType::LPAREN})) {
        const int savedNoElse = noElseExpr; noElseExpr = 0;   // الأقواس تعيد تفعيل `a else b` داخلها
        auto expr = expression();
        noElseExpr = savedNoElse;
        consume(TokenType::RPAREN, "Expected ')' after expression");
        return expr;
    }
    if (match({TokenType::LBRACKET})) {
        Token start = previous();
        auto arr = std::make_shared<ArrayExpr>();
        arr->line = start.line;
        if (atEachForm(current)) {
            auto comp = eachComprehension();
            consume(TokenType::RBRACKET, "Expected ']' after array comprehension");
            return comp;
        }
        if (!check(TokenType::RBRACKET)) {
            // الفاصلة اختيارية (docs/shorthand.md): [1 2 3] ≡ [1, 2, 3] — يبدأ عنصر جديد مباشرة بعد عنصر بلا فاصلة
            // إن كان التوكن التالي يبدأ قيمة (رقم/نص/معرّف/true/false/nil/[/{/!). بداية بـ - أو ( تُقرأ تتمّةً للعنصر السابق
            // كما كانت دائماً (a -b = طرح، f (x) = استدعاء) — لهذه الحالات اكتب فاصلة أو أقواساً.
            for (;;) {
                g_litItemDepth++;
                try { arr->elements.push_back(argExpression()); } catch (...) { g_litItemDepth--; throw; }
                g_litItemDepth--;
                if (match({TokenType::COMMA})) continue;
                if (!check(TokenType::RBRACKET) && startsLiteralItem(peek().type)) continue;
                break;
            }
        }
        consume(TokenType::RBRACKET, "Expected ']' after array elements");
        return arr;
    }
    if (match({TokenType::LBRACE})) {
        Token start = previous();
        auto map = std::make_shared<MapExpr>();
        map->line = start.line;
        if (atEachForm(current)) { // {each x in xs yield key: value}  (Loops v3)
            auto comp = mapComprehension();
            consume(TokenType::RBRACE, "Expected '}' after map comprehension");
            return comp;
        }
        if (!check(TokenType::RBRACE)) {
            do {
                if (check(TokenType::RBRACE)) break; // allow trailing comma
                // اختصار الخريطة: {X, A} ≡ {X: X, A: A} (اسم المتغيّر مفتاحاً وقيمة) — كان خطأ (ينقص ':')، فلا تعارض.
                if (check(TokenType::IDENT) && (checkNext(TokenType::COMMA) || checkNext(TokenType::RBRACE))) {
                    Token nm = advance();
                    auto kl = std::make_shared<LiteralExpr>(); kl->kind = LiteralExpr::Kind::STRING; kl->str = nm.lexeme; kl->line = nm.line;
                    auto vv = std::make_shared<VariableExpr>(); vv->name = nm.lexeme; vv->line = nm.line;
                    map->entries.push_back({kl, vv});
                    if (match({TokenType::COMMA})) continue;
                    break;
                }
                ExprPtr keyExpr;
                if (check(TokenType::STRING)) {
                    auto lit = std::make_shared<LiteralExpr>();
                    lit->kind = LiteralExpr::Kind::STRING;
                    lit->str = advance().lexeme;
                    keyExpr = lit;
                } else if (check(TokenType::IDENT)) {
                    auto lit = std::make_shared<LiteralExpr>();
                    lit->kind = LiteralExpr::Kind::STRING;
                    lit->str = advance().lexeme;
                    keyExpr = lit;
                } else {
                    throw errRich(diag::Code::E0013_InvalidExpression, peek(),
                                  "expected a key (name or string) in map literal",
                                  "each entry in a `{ ... }` map literal starts with a key, which "
                                  "must be a plain identifier or a quoted string, followed by ':' and "
                                  "the value",
                                  "use a plain identifier or a quoted string as the key, e.g. "
                                  "`{ name: \"Ali\" }` or `{ \"name\": \"Ali\" }`",
                                  "an identifier or string literal");
                }
                consume(TokenType::COLON, "Expected ':' after map key");
                g_litItemDepth++;
                ExprPtr valueExpr;
                try { valueExpr = expression(); } catch (...) { g_litItemDepth--; throw; }
                g_litItemDepth--;
                map->entries.push_back({keyExpr, valueExpr});
                if (match({TokenType::COMMA})) continue;
                // الفاصلة اختيارية: {a: 1 b: 2} ≡ {a: 1, b: 2} — المفتاح التالي (معرّف/نص) يلي قيمة مباشرة
                if ((check(TokenType::IDENT) || check(TokenType::STRING)) && checkNext(TokenType::COLON)) continue;
                break;
            } while (true);
        }
        consume(TokenType::RBRACE, "Expected '}' after map entries");
        return map;
    }
    throw errRich(diag::Code::E0013_InvalidExpression, peek(), "expected expression",
                  "the parser reached a point where a value is required (a literal, variable, "
                  "parenthesized expression, list `[...]`, or map `{...}`) but the current token "
                  "cannot start any of those",
                  "check for a missing operand — a stray operator, an extra comma, or an unmatched "
                  "closing bracket right before this token are the most common causes",
                  "a literal, variable, '(', '[', or '{'");
}


// هل يمكن لهذا التوكن أن يبدأ عنصراً جديداً في قائمة بلا فاصلة؟ (انظر docs/shorthand.md)
static bool startsLiteralItem(TokenType t) {
    switch (t) {
        case TokenType::NUMBER: case TokenType::STRING: case TokenType::IDENT:
        case TokenType::TRUE: case TokenType::FALSE: case TokenType::NIL:
        case TokenType::LBRACKET: case TokenType::LBRACE: case TokenType::BANG:
            return true;
        default: return false;
    }
}

// ============================================================================
// Loops v2 — each / repeat / loop / retry / labels (`outer:` + `break outer;`) / `limit N` / [each ... => e]
// كلها تفكيك (desugaring) إلى WhileStmt/ForStmt/ForInStmt/BlockStmt/IfStmt الموجودة، فتعمل بلا أي تعديل
// على المفسّر الشجري أو RinVM. انظر docs/loops.md.
// ============================================================================
namespace {
using SP = std::shared_ptr<Stmt>;
ExprPtr lNum(double v, int line) { auto l = std::make_shared<LiteralExpr>(); l->kind = LiteralExpr::Kind::NUMBER; l->number = v; l->line = line; return l; }
ExprPtr lStr(const std::string& v, int line) { auto l = std::make_shared<LiteralExpr>(); l->kind = LiteralExpr::Kind::STRING; l->str = v; l->line = line; return l; }
ExprPtr lBool(bool v, int line) { auto l = std::make_shared<LiteralExpr>(); l->kind = LiteralExpr::Kind::BOOL; l->boolean = v; l->line = line; return l; }
ExprPtr lVar(const std::string& n, int line) { auto v = std::make_shared<VariableExpr>(); v->name = n; v->line = line; return v; }
ExprPtr lBin(ExprPtr a, TokenType op, ExprPtr b, int line) { auto e = std::make_shared<BinaryExpr>(); e->left = a; e->op = op; e->right = b; e->line = line; return e; }
ExprPtr lAssign(const std::string& n, ExprPtr v, int line) { auto e = std::make_shared<AssignExpr>(); e->name = n; e->value = v; e->line = line; return e; }
ExprPtr lCall(const std::string& f, std::vector<ExprPtr> args, int line) { auto c = std::make_shared<CallExpr>(); c->callee = f; c->args = std::move(args); c->line = line; return c; }
StmtPtr lLet(const std::string& n, ExprPtr init, int line) { auto s = std::make_shared<LetStmt>(); s->name = n; s->initializer = init; s->line = line; return s; }
StmtPtr lExpr(ExprPtr e, int line) { auto s = std::make_shared<ExpressionStmt>(); s->expr = e; s->line = line; return s; }
StmtPtr lIf(ExprPtr c, StmtPtr t, StmtPtr e, int line) { auto s = std::make_shared<IfStmt>(); s->condition = c; s->thenBranch = t; s->elseBranch = e; s->line = line; return s; }
std::shared_ptr<BlockStmt> lBlock(std::vector<StmtPtr> v, int line) { auto b = std::make_shared<BlockStmt>(); b->statements = std::move(v); b->line = line; return b; }
StmtPtr lThrow(ExprPtr e, int line) { auto s = std::make_shared<ThrowStmt>(); s->value = e; s->line = line; return s; }
ExprPtr lUnaryNot(ExprPtr e, int line) { auto n = std::make_shared<UnaryExpr>(); n->op = TokenType::BANG; n->right = e; n->line = line; return n; }
[[maybe_unused]] std::shared_ptr<LogicalExpr> lLogicalAnd(ExprPtr a, ExprPtr b) { auto l = std::make_shared<LogicalExpr>(); l->left = a; l->op = TokenType::AND; l->right = b; l->line = a->line; return l; }
StmtPtr lBreak(int line) { auto s = std::make_shared<BreakStmt>(); s->line = line; return s; }
StmtPtr lContinue(int line) { auto s = std::make_shared<ContinueStmt>(); s->line = line; return s; }
[[maybe_unused]] StmtPtr asBlock(StmtPtr s, int line) {
    if (s && s->stmtKind == StmtKind::BlockStmt) return s;
    std::vector<StmtPtr> v; if (s) v.push_back(s);
    return lBlock(std::move(v), line);
}
// يُرجع مرجع جسم الحلقة القابل للتعديل (نفس الـ AST الذي بُني للتو)
StmtPtr* loopBodySlot(const StmtPtr& loop) {
    if (loop->stmtKind == StmtKind::WhileStmt) return &std::static_pointer_cast<WhileStmt>(loop)->body;
    if (loop->stmtKind == StmtKind::ForStmt) return &std::static_pointer_cast<ForStmt>(loop)->body;
    if (loop->stmtKind == StmtKind::ForInStmt) return &std::static_pointer_cast<ForInStmt>(loop)->body;
    return nullptr;
}
} // namespace

void Parser::enterLoop() {
    loopDepth++;
    LoopCtx c; c.depth = loopDepth;
    c.mods = std::move(pendingMods); pendingMods.clear();   // مُعدِّلات رأس الحلقة (where/skip/take/until) تنتقل إلى سياق هذه الحلقة بالذات
    if (!pendingLabel.empty()) {
        c.label = pendingLabel; c.flag = "#j" + std::to_string(loopSeq++);
        LabelInfo li; li.name = pendingLabel; li.flag = c.flag; li.depth = loopDepth;
        labels.push_back(li);
        pendingLabel.clear();
    }
    loopStack.push_back(c);
}

void Parser::exitLoop() {
    loopDepth--;
    if (loopStack.empty()) return;
    LoopCtx c = loopStack.back();
    loopStack.pop_back();
    if (!c.label.empty()) {
        for (size_t i = labels.size(); i-- > 0;) if (labels[i].flag == c.flag) { c.label = c.label; labels.erase(labels.begin() + i); break; }
    }
    doneStack.push_back(c);
}

// يُستدعى بعد اكتمال الحلقة (بما فيها #done): يضيف حدّ الأمان والعلامات ونقل break/continue ذوات الأسماء.
StmtPtr Parser::finishLoop(StmtPtr loop, ExprPtr limit) {
    if (doneStack.empty()) return loop;
    LoopCtx c = doneStack.back();
    doneStack.pop_back();
    int line = loop->line;
    std::vector<StmtPtr> out;
    if (!c.label.empty() && labelFlagUsed.count(c.flag)) out.push_back(lLet(c.flag, lNum(0, line), line));
    // مُعدِّلات موحَّدة لكل أشكال الحلقات (كما في each): تُطبَّق بالترتيب المكتوب في أول الجسم
    //   where c  ⇒ if (!c) continue;   until c ⇒ if (c) break;   skip N ⇒ تخطَّ أول N دورة (ممّا مرّ بما قبله)   take N ⇒ break بعد N دورة منفَّذة
    if (!c.mods.empty()) {
        if (auto* slot = loopBodySlot(loop)) {
            std::vector<StmtPtr> pre;
            for (auto& m : c.mods) {
                const int kind = m.first; ExprPtr e = m.second;
                if (kind == 0) pre.push_back(lIf(lUnaryNot(e, line), lBlock({lContinue(line)}, line), nullptr, line));
                else if (kind == 3) pre.push_back(lIf(e, lBlock({lBreak(line)}, line), nullptr, line));
                else {
                    const std::string cnt = "#im" + std::to_string(loopSeq++);
                    out.push_back(lLet(cnt, lNum(0, line), line));
                    auto bump = lExpr(lAssign(cnt, lBin(lVar(cnt, line), TokenType::PLUS, lNum(1, line), line), line), line);
                    if (kind == 1) { // skip N: الدورات 1..N تُتخطّى
                        pre.push_back(bump);
                        pre.push_back(lIf(lBin(lVar(cnt, line), TokenType::LESS_EQUAL, e, line), lBlock({lContinue(line)}, line), nullptr, line));
                    } else {         // take N: عند الدورة N+1 نتوقف (break ⇒ لا تُنفَّذ else/nobreak، كما في each take)
                        pre.push_back(lIf(lBin(lVar(cnt, line), TokenType::GREATER_EQUAL, e, line), lBlock({lBreak(line)}, line), nullptr, line));
                        pre.push_back(bump);
                    }
                }
            }
            pre.push_back(*slot);
            *slot = lBlock(std::move(pre), line);
        }
    }
    if (limit) {
        const std::string cnt = "#lc" + std::to_string(loopSeq++);
        out.push_back(lLet(cnt, lNum(0, line), line));
        if (auto* slot = loopBodySlot(loop)) {
            auto tick = lExpr(lAssign(cnt, lBin(lVar(cnt, line), TokenType::PLUS, lNum(1, line), line), line), line);
            auto msg = lBin(lStr("loop limit exceeded: more than ", line), TokenType::PLUS, limit, line);
            msg = lBin(msg, TokenType::PLUS, lStr(" iterations", line), line);
            auto guard = lIf(lBin(lVar(cnt, line), TokenType::GREATER, limit, line), lBlock({lThrow(msg, line)}, line), nullptr, line);
            *slot = lBlock({tick, guard, *slot}, line);
        }
    }
    out.push_back(loop);
    for (auto& p : c.props) {
        auto f = [&]() { return lVar(p.flag, line); };
        if (c.depth - 1 == p.targetDepth) { // الأب المباشر هو الحلقة المسمّاة
            if (p.kind & 1) out.push_back(lIf(lBin(f(), TokenType::EQUAL_EQUAL, lNum(1, line), line), lBlock({lBreak(line)}, line), nullptr, line));
            if (p.kind & 2) out.push_back(lIf(lBin(f(), TokenType::EQUAL_EQUAL, lNum(2, line), line),
                                              lBlock({lExpr(lAssign(p.flag, lNum(0, line), line), line), lContinue(line)}, line), nullptr, line));
        } else {
            out.push_back(lIf(lBin(f(), TokenType::BANG_EQUAL, lNum(0, line), line), lBlock({lBreak(line)}, line), nullptr, line));
        }
    }
    if (out.size() == 1) return loop;
    auto b = lBlock(std::move(out), line);
    return b;
}

// limit N  (بين رأس الحلقة وجسمها)، يُميَّز عن عبارة جسم تبدأ باسم limit.
ExprPtr Parser::limitClause() {
    // مُعدِّلات رأس الحلقة بأي ترتيب وتكرار: limit N · where c · skip N · take N · until c — تُجمَع لتُطبَّق في finishLoop.
    // تُقبل فقط إن تلاها '{' (جسم كتلة) كي لا تلتبس بعبارة جسم تبدأ باسم where/skip/take/until؛ وإلا يُرجَع كل شيء كما كان.
    const size_t startPos = current;
    ExprPtr limit;
    std::vector<std::pair<int, ExprPtr>> mods;
    auto numArg = [&]() -> ExprPtr {   // عدد: رقم | اسم | (تعبير)
        if (check(TokenType::NUMBER)) { Token t = advance(); return lNum(t.number, t.line); }
        if (check(TokenType::IDENT)) { Token t = advance(); return lVar(t.lexeme, t.line); }
        if (check(TokenType::LPAREN)) { advance(); auto e = expression(); consume(TokenType::RPAREN, "Expected ')' after modifier argument"); return e; }
        return nullptr;
    };
    for (;;) {
        if (!check(TokenType::IDENT)) break;
        const std::string kw = peek().lexeme;
        if (kw == "limit") {
            size_t k = current + 1;
            if (k >= tokens.size()) break;
            bool ok = false;
            if (tokens[k].type == TokenType::NUMBER) ok = true;
            else if (tokens[k].type == TokenType::IDENT && k + 1 < tokens.size() &&
                     (tokens[k + 1].type == TokenType::LBRACE || (tokens[k + 1].type == TokenType::IDENT && (tokens[k + 1].lexeme == "where" || tokens[k + 1].lexeme == "skip" || tokens[k + 1].lexeme == "take" || tokens[k + 1].lexeme == "until" || tokens[k + 1].lexeme == "limit")))) ok = true;
            else if (tokens[k].type == TokenType::LPAREN) {
                int d = 0; size_t j = k;
                for (; j < tokens.size(); ++j) {
                    if (tokens[j].type == TokenType::LPAREN) d++;
                    else if (tokens[j].type == TokenType::RPAREN && --d == 0) break;
                }
                ok = j + 1 < tokens.size() && (tokens[j + 1].type == TokenType::LBRACE || tokens[j + 1].type == TokenType::IDENT);
            }
            if (!ok) break;
            advance(); // limit
            limit = numArg();
            continue;
        }
        if (kw == "where" || kw == "until" || kw == "skip" || kw == "take") {
            if (current + 1 >= tokens.size()) break;
            const TokenType nx = tokens[current + 1].type;
            if (nx == TokenType::EQUAL || nx == TokenType::DOT || nx == TokenType::SEMICOLON || nx == TokenType::COMMA) break; // متغيّر/استدعاء بهذا الاسم
            const size_t save = current;
            advance();
            ExprPtr e;
            try { e = (kw == "where" || kw == "until") ? expression() : numArg(); } catch (...) { current = save; break; }
            if (!e) { current = save; break; }
            mods.push_back({kw == "where" ? 0 : kw == "skip" ? 1 : kw == "take" ? 2 : 3, e});
            continue;
        }
        break;
    }
    if (!mods.empty() && !check(TokenType::LBRACE)) { current = startPos; return nullptr; } // لم تكن مُعدِّلات: أعِد كل شيء
    pendingMods = std::move(mods);
    return limit;
}

// break L; / continue L;
StmtPtr Parser::labeledJump(bool isBreak, const Token& tok) {
    Token lab = advance();
    int idx = -1;
    for (size_t i = labels.size(); i-- > 0;) if (labels[i].name == lab.lexeme) { idx = (int)i; break; }
    if (idx < 0)
        throw errRich(diag::Code::E0011_UnexpectedToken, lab, "unknown loop label '" + lab.lexeme + "'",
                      "`" + std::string(isBreak ? "break" : "continue") + " " + lab.lexeme + "` can only name a loop that encloses it in the same function",
                      "label an enclosing loop first:  `" + lab.lexeme + ": for (...) { ... }`");
    ExprPtr guard = trailingGuard();
    consume(TokenType::SEMICOLON, std::string("Expected ';' after '") + (isBreak ? "break" : "continue") + " label'");
    LabelInfo li = labels[idx];
    StmtPtr jump;
    if (li.depth == loopDepth) {
        jump = isBreak ? lBreak(tok.line) : lContinue(tok.line);
    } else {
        labelFlagUsed.insert(li.flag);
        for (int k = li.depth; k < loopDepth; ++k) {
            auto& ps = loopStack[k].props;
            bool found = false;
            for (auto& p : ps) if (p.flag == li.flag) { p.kind |= (isBreak ? 1 : 2); found = true; }
            if (!found) ps.push_back({li.flag, li.depth, isBreak ? 1 : 2});
        }
        jump = lBlock({lExpr(lAssign(li.flag, lNum(isBreak ? 1 : 2, tok.line), tok.line), tok.line), lBreak(tok.line)}, tok.line);
    }
    return guarded(jump, guard);
}

// `(`...`)` متوازنة تبدأ عند at ويتبعها '{' أو كلمة سياقية من الحلقات
bool Parser::atLoopForm(size_t at) const {
    if (at >= tokens.size()) return false;
    if (tokens[at].type == TokenType::LBRACE) return true;
    if (tokens[at].type == TokenType::IDENT && (tokens[at].lexeme == "limit" || tokens[at].lexeme == "as" || tokens[at].lexeme == "where" || tokens[at].lexeme == "skip" || tokens[at].lexeme == "take" || tokens[at].lexeme == "until") && !(at + 1 < tokens.size() && (tokens[at + 1].type == TokenType::EQUAL || tokens[at + 1].type == TokenType::DOT))) return true;
    return false;
}

StmtPtr Parser::loopsV2Statement() {
    if (!check(TokenType::IDENT)) return nullptr;
    const Token kwTok = peek();
    const std::string& kw = kwTok.lexeme;
    int line = kwTok.line;
    auto closeParen = [&](size_t from) -> size_t { // index of matching ')' for '(' at from
        int d = 0;
        for (size_t j = from; j < tokens.size(); ++j) {
            if (tokens[j].type == TokenType::LPAREN) d++;
            else if (tokens[j].type == TokenType::RPAREN && --d == 0) return j;
        }
        return tokens.size();
    };

    // ---- label:  name: <loop> ----
    if (checkNext(TokenType::COLON) && current + 2 < tokens.size()) {
        const Token& nx = tokens[current + 2];
        bool loopish = nx.type == TokenType::FOR || nx.type == TokenType::WHILE || nx.type == TokenType::RINOPEN ||
                       (nx.type == TokenType::IDENT && (nx.lexeme == "each" || nx.lexeme == "repeat" || nx.lexeme == "loop" ||
                        nx.lexeme == "retry" || nx.lexeme == "#do" || nx.lexeme == "#while" || nx.lexeme == "#for"));
        if (loopish) {
            advance(); advance(); // name ':'
            pendingLabel = kw;
            StmtPtr st = declaration();
            pendingLabel.clear();
            return st;
        }
    }

    // ---- loop { } / loop (cond) { } / loop until (cond) { } ----
    if (kw == "loop") {
        if (checkNext(TokenType::LBRACE) || (current + 1 < tokens.size() && tokens[current + 1].type == TokenType::IDENT && (tokens[current + 1].lexeme == "limit" || tokens[current + 1].lexeme == "where" || tokens[current + 1].lexeme == "skip" || tokens[current + 1].lexeme == "take") && !(current + 2 < tokens.size() && (tokens[current + 2].type == TokenType::EQUAL || tokens[current + 2].type == TokenType::DOT)))) {
            advance();
            ExprPtr lim = limitClause();
            consume(TokenType::LBRACE, "Expected '{' after 'loop'");
            const size_t bodyFrom = current;
            enterLoop();
            StmtPtr body = block();
            exitLoop();
            const std::string ici = implicitIBegin(body, bodyFrom, current, line);
            auto w = std::make_shared<WhileStmt>();
            w->condition = lBool(true, line); w->body = body; w->line = line;
            attachDoneBlock(w->doneBlock);
            return implicitIEnd(finishLoop(w, lim), ici, line);
        }
        bool until = current + 2 < tokens.size() && tokens[current + 1].type == TokenType::IDENT && tokens[current + 1].lexeme == "until" && tokens[current + 2].type == TokenType::LPAREN;
        size_t lp = until ? current + 2 : current + 1;
        if (lp < tokens.size() && tokens[lp].type == TokenType::LPAREN) {
            size_t rp = closeParen(lp);
            if (rp + 1 < tokens.size() && atLoopForm(rp + 1) && tokens[rp + 1].lexeme != "as") {
                advance(); if (until) advance();
                consume(TokenType::LPAREN, "Expected '(' after 'loop'");
                auto cond = expression();
                consume(TokenType::RPAREN, "Expected ')' after loop condition");
                if (until) { auto n = std::make_shared<UnaryExpr>(); n->op = TokenType::BANG; n->right = cond; n->line = line; cond = n; }
                ExprPtr lim = limitClause();
                const size_t bodyFrom = current;
                enterLoop();
                StmtPtr body = statement();
                exitLoop();
                const std::string ici = implicitIBegin(body, bodyFrom, current, line);
                auto w = std::make_shared<WhileStmt>();
                w->condition = cond; w->body = body; w->line = line;
                attachDoneBlock(w->doneBlock);
                return implicitIEnd(finishLoop(w, lim), ici, line);
            }
        }
        return nullptr;
    }

    // ---- repeat N [as i] [limit M] { } ----
    if (kw == "repeat") {
        size_t k = current + 1;
        bool isForm = false;
        if (k < tokens.size()) {
            if (tokens[k].type == TokenType::NUMBER) isForm = k + 1 < tokens.size() && atLoopForm(k + 1);
            else if (tokens[k].type == TokenType::IDENT) isForm = k + 1 < tokens.size() && (tokens[k + 1].type == TokenType::LBRACE || (tokens[k + 1].type == TokenType::IDENT && (tokens[k + 1].lexeme == "as" || tokens[k + 1].lexeme == "times")));
            else if (tokens[k].type == TokenType::LPAREN) { size_t rp = closeParen(k); isForm = rp + 1 < tokens.size() && atLoopForm(rp + 1); }
        }
        if (!isForm) return nullptr;
        advance(); // repeat
        ExprPtr count;
        if (check(TokenType::NUMBER)) { Token t = advance(); count = lNum(t.number, t.line);
            if (t.number < 0 || t.number != (double)(long long)t.number)
                throw errRich(diag::Code::E0013_InvalidExpression, t, "`repeat` needs a non-negative integer count",
                              "the count of a `repeat` loop is the number of executions", "use a whole number such as `repeat 5 { ... }`"); }
        else if (check(TokenType::IDENT)) { Token t = advance(); count = lVar(t.lexeme, t.line); }
        else { consume(TokenType::LPAREN, "Expected '(' after 'repeat'"); count = expression(); consume(TokenType::RPAREN, "Expected ')' after repeat count"); }
        if (check(TokenType::IDENT) && peek().lexeme == "times") advance();
        std::string idx = "#ri" + std::to_string(loopSeq++);
        if (check(TokenType::IDENT) && peek().lexeme == "as") { advance(); idx = consume(TokenType::IDENT, "Expected index name after 'as'").lexeme; }
        ExprPtr lim = limitClause();
        if (idx.rfind("#ri", 0) == 0 && check(TokenType::LBRACE)) {
            size_t to = current; int d = 0;
            for (; to < tokens.size(); ++to) { if (tokens[to].type == TokenType::LBRACE) d++; else if (tokens[to].type == TokenType::RBRACE && --d == 0) break; }
            if (implicitWanted("i", current, to) && !nameDeclaredBefore("i", current)) idx = "i";
        } // repeat N { print i; }  — i = 0..N-1
        const std::string n = "#rn" + std::to_string(loopSeq++);
        enterLoop();
        auto body = statement();
        exitLoop();
        auto f = std::make_shared<ForStmt>();
        f->initializer = lLet(idx, lNum(0, line), line);
        f->condition = lBin(lVar(idx, line), TokenType::LESS, lVar(n, line), line);
        f->increment = lAssign(idx, lBin(lVar(idx, line), TokenType::PLUS, lNum(1, line), line), line);
        f->body = body; f->line = line;
        attachDoneBlock(f->doneBlock);
        StmtPtr loop = finishLoop(f, lim);
        std::vector<StmtPtr> out;
        out.push_back(lLet(n, count, line));
        auto badL = std::make_shared<LogicalExpr>(); badL->left = lUnaryNot(lCall("isInt", {lVar(n, line)}, line), line); badL->op = TokenType::OR; badL->right = lBin(lVar(n, line), TokenType::LESS, lNum(0, line), line); badL->line = line; ExprPtr bad = badL;
        out.push_back(lIf(bad, lBlock({lThrow(lStr("repeat count must be a non-negative integer", line), line)}, line), nullptr, line));
        out.push_back(loop);
        return lBlock(std::move(out), line);
    }

    // ---- retry N [as n] { body } [#done { }]  — يكرّر الجسم حتى ينجح (بلا throw)؛ بعد N محاولة يُعاد رمي الخطأ الأخير ----
    if (kw == "retry") {
        size_t k = current + 1;
        bool isForm = false;
        if (k < tokens.size()) {
            if (tokens[k].type == TokenType::NUMBER) isForm = k + 1 < tokens.size() && atLoopForm(k + 1);
            else if (tokens[k].type == TokenType::IDENT) isForm = k + 1 < tokens.size() && (tokens[k + 1].type == TokenType::LBRACE || (tokens[k + 1].type == TokenType::IDENT && tokens[k + 1].lexeme == "as"));
            else if (tokens[k].type == TokenType::LPAREN) { size_t rp = closeParen(k); isForm = rp + 1 < tokens.size() && atLoopForm(rp + 1); }
        }
        if (!isForm) return nullptr;
        advance();
        ExprPtr count;
        if (check(TokenType::NUMBER)) { Token t = advance(); count = lNum(t.number, t.line); }
        else if (check(TokenType::IDENT)) { Token t = advance(); count = lVar(t.lexeme, t.line); }
        else { consume(TokenType::LPAREN, "Expected '('"); count = expression(); consume(TokenType::RPAREN, "Expected ')'"); }
        std::string att = "#ra" + std::to_string(loopSeq++);
        bool namedAtt = false;
        if (check(TokenType::IDENT) && peek().lexeme == "as") { advance(); att = consume(TokenType::IDENT, "Expected attempt name after 'as'").lexeme; namedAtt = true; }
        const std::string id = std::to_string(loopSeq++);
        const std::string n = "#rn" + id, okv = "#rok" + id, err = "#rer" + id, cnt = "#rc" + id;
        ExprPtr rlim = limitClause();
        consume(TokenType::LBRACE, "Expected '{' after 'retry'");
        const size_t bodyFrom = current;
        enterLoop();
        auto body = block();
        exitLoop();
        // retry N { } else { } — else تُنفَّذ إن فشلت كل المحاولات (بدل إعادة رمي الخطأ الأخير)
        std::shared_ptr<BlockStmt> retryElse;
        if (check(TokenType::ELSE) && checkNext(TokenType::LBRACE)) { advance(); advance(); retryElse = block(); }
        const std::string exh = "#rx" + id;
        std::string ici;                       // retry 3 { ... i ... }  — i = رقم المحاولة من 0
        if (!namedAtt) {
            StmtPtr wrapped = body;
            ici = implicitIBegin(wrapped, bodyFrom, current, line);
            if (!ici.empty()) body = std::static_pointer_cast<BlockStmt>(wrapped);
        }
        // for (let att = 1; !ok; att = att + 1) { try { body; ok = true; } catch (e) { err = e; if (att >= n) throw e; } }
        auto tc = std::make_shared<TryCatchStmt>();
        tc->line = line;
        body->statements.push_back(lExpr(lAssign(okv, lBool(true, line), line), line));
        tc->tryBranch = body;
        tc->catchName = "#re" + id;
        if (retryElse) {
            // آخر محاولة فاشلة: لا رمي؛ علّم الاستنفاد وأنهِ الحلقة (ok = true) ثم نفّذ else بعدها
            tc->catchBranch = lBlock({lIf(lBin(lVar(att, line), TokenType::GREATER_EQUAL, lVar(n, line), line),
                                           lBlock({lExpr(lAssign(exh, lBool(true, line), line), line),
                                                   lExpr(lAssign(okv, lBool(true, line), line), line)}, line), nullptr, line)}, line);
        } else
        tc->catchBranch = lBlock({lIf(lBin(lVar(att, line), TokenType::GREATER_EQUAL, lVar(n, line), line),
                                       lBlock({lThrow(([&]() { auto ix = std::make_shared<IndexExpr>(); ix->object = lVar(tc->catchName, line); ix->index = lStr("value", line); ix->line = line; return ExprPtr(ix); })(), line)}, line), nullptr, line)}, line);
        auto f = std::make_shared<ForStmt>();
        f->initializer = lLet(att, lNum(1, line), line);
        f->condition = lUnaryNot(lVar(okv, line), line);
        f->increment = lAssign(att, lBin(lVar(att, line), TokenType::PLUS, lNum(1, line), line), line);
        f->body = lBlock({tc}, line); f->line = line;
        StmtPtr loop = implicitIEnd(finishLoop(f, rlim), ici, line);
        if (retryElse) {
            return lBlock({lLet(n, count, line), lLet(okv, lBool(false, line), line), lLet(exh, lBool(false, line), line), loop,
                           lIf([&]() { auto lg = std::make_shared<LogicalExpr>(); lg->left = lVar(exh, line); lg->op = TokenType::OR; lg->right = lUnaryNot(lVar(okv, line), line); lg->line = line; return ExprPtr(lg); }(), retryElse, nullptr, line)}, line);
        }
        return lBlock({lLet(n, count, line), lLet(okv, lBool(false, line), line), loop}, line);
    }

    // ---- each [let] x [, i] in ITER [where C] [reversed] [limit N] { }  /  each [a, b] in ... / each {k} in ... ----
    if (kw == "each") {
        if (!atEachForm(current)) return nullptr;
        advance(); // each
        EachHdr h = parseEachHdr();
        ExprPtr lim = limitClause();
        const size_t bodyFrom = current;
        enterLoop();
        auto body = statement();
        exitLoop();
        return buildEachImplicit(h, body, line, lim, bodyFrom, current);
    }
    return nullptr;
}

bool Parser::atEachForm(size_t at, bool forKw) const {
    size_t k = at + 1;
    if (at >= tokens.size() || k >= tokens.size()) return false;
    if (forKw ? tokens[at].type != TokenType::FOR : (tokens[at].type != TokenType::IDENT || tokens[at].lexeme != "each")) return false;
    if (tokens[k].type == TokenType::LET) k++;
    if (k < tokens.size() && tokens[k].type == TokenType::IDENT) {
        size_t j = k + 1;
        if (j + 2 < tokens.size() && tokens[j].type == TokenType::COMMA && tokens[j + 1].type == TokenType::IDENT) j += 2;
        return j < tokens.size() && tokens[j].type == TokenType::IDENT && tokens[j].lexeme == "in";
    }
    if (k < tokens.size() && (tokens[k].type == TokenType::LBRACKET || tokens[k].type == TokenType::LBRACE)) {
        int d = 0; size_t j = k;
        for (; j < tokens.size(); ++j) {
            auto t = tokens[j].type;
            if (t == TokenType::LBRACKET || t == TokenType::LBRACE) d++;
            else if ((t == TokenType::RBRACKET || t == TokenType::RBRACE) && --d == 0) break;
        }
        return j + 1 < tokens.size() && tokens[j + 1].type == TokenType::IDENT && tokens[j + 1].lexeme == "in";
    }
    return false;
}

// بعد 'each' (و'let' الاختيارية): الأسماء/النمط، in، المكرَّر، ثم معدِّلات بأي ترتيب (Loops v3):
//   تحويلات المصدر : reversed · sorted [by KEY] [desc] · unique · flat · chain XS
//   مرشّحات التيار : where C · skip N · take N · until C · while C   (تُطبَّق بالترتيب المكتوب)
//   أنماط (واحد فقط): by N · window N · every N · zip YS · cross YS · pairs
//   فهرس           : from N  (بداية الفهرس مع متغيّرين)
Parser::EachHdr Parser::parseEachHdr() {
    EachHdr h;
    if (check(TokenType::LET)) advance();
    if (check(TokenType::LBRACKET) || check(TokenType::LBRACE)) {
        Token open = peek();
        LetPattern pat = letPattern();
        checkPatternDuplicates(pat, open);
        h.pat = std::make_shared<LetPattern>(std::move(pat));
    } else {
        h.v1 = consume(TokenType::IDENT, "Expected loop variable after 'each'").lexeme;
        if (match({TokenType::COMMA})) h.v2 = consume(TokenType::IDENT, "Expected second loop variable").lexeme;
    }
    advance(); // 'in'
    h.iter = maybeHashRange(expression());
    // each x in xs, y in ys  — ضرب ديكارتي بحلقة واحدة (مثل itertools.product): break/continue تعمل كالمعتاد
    while (check(TokenType::COMMA) && current + 2 < tokens.size() && tokens[current + 1].type == TokenType::IDENT &&
           tokens[current + 2].type == TokenType::IDENT && tokens[current + 2].lexeme == "in") {
        advance();
        std::string nm = advance().lexeme;
        advance(); // in
        h.extra.push_back({nm, maybeHashRange(expression())});
    }
    // عدد/اسم/(تعبير) بعد كلمة المعدِّل — نفس قاعدة by/window/every القديمة
    auto countArg = [&](const std::string& kw) -> ExprPtr {
        if (check(TokenType::NUMBER)) { Token n = advance(); return lNum(n.number, n.line); }
        if (check(TokenType::IDENT)) { Token n = advance(); return lVar(n.lexeme, n.line); }
        consume(TokenType::LPAREN, "Expected a number, name or '(' after '" + kw + "'");
        ExprPtr e = expression();
        consume(TokenType::RPAREN, "Expected ')'");
        return e;
    };
    // الكلمة التالية معدِّل فعلاً لا بداية جسم/عبارة (مثل نداء take(...) أو إسناد)؟
    auto nextIsCountArg = [&]() {
        if (current + 1 >= tokens.size()) return false;
        auto t = tokens[current + 1].type;
        return t == TokenType::NUMBER || t == TokenType::IDENT || t == TokenType::LPAREN;
    };
    auto flagWordOk = [&]() { // sorted/unique/flat/pairs: ليست متبوعة بـ ( أو . أو =
        if (current + 1 >= tokens.size()) return true;
        auto t = tokens[current + 1].type;
        return t != TokenType::LPAREN && t != TokenType::DOT && t != TokenType::EQUAL;
    };
    auto oneMode = [&](const Token& t) {
        if (h.mode != 0)
            throw errRich(diag::Code::E0013_InvalidExpression, t, "only one of `by` / `window` / `every` / `zip` / `cross` / `pairs` per loop",
                          "each of them changes what one round hands you, so two cannot be combined",
                          "use one mode per loop (nest another `each` for the second one)");
    };
    for (;;) {
        const bool isWhileKw = check(TokenType::WHILE);
        if (!check(TokenType::IDENT) && !isWhileKw) break;
        const std::string w = peek().lexeme;
        if (!isWhileKw && w == "where") {
            advance();
            h.stages.push_back({0, expression()});
        } else if (!isWhileKw && w == "reversed") {
            Token t = advance();
            h.iter = lCall("reverse", {h.iter}, t.line);
        } else if (!isWhileKw && w == "sorted" && flagWordOk()) {
            Token t = advance();
            ExprPtr key;
            if (check(TokenType::IDENT) && peek().lexeme == "by") { advance(); key = expression(); }
            bool desc = false;
            if (check(TokenType::IDENT) && (peek().lexeme == "desc" || peek().lexeme == "descending")) { advance(); desc = true; }
            if (!key) {
                h.iter = lCall("#sorted", {h.iter, lBool(desc, t.line)}, t.line);
            } else {
                if (h.pat)
                    throw errRich(diag::Code::E0013_InvalidExpression, t, "`sorted by` needs a plain loop variable, not a pattern",
                                  "the key expression is evaluated once per item using the loop variable's name",
                                  "write `each p in people sorted by p[\"age\"] { ... }`");
                // iter := goal { let src = <iter>; let keys = []; for (v1 in src) push(keys, KEY); achieve #sortby(src, keys, desc); }
                const std::string id = std::to_string(loopSeq++);
                const std::string src = "#ss" + id, ks = "#sk" + id;
                auto fi = std::make_shared<ForInStmt>();
                fi->line = t.line; fi->varName = h.v1; fi->iterable = lVar(src, t.line);
                fi->body = lBlock({lExpr(lCall("push", {lVar(ks, t.line), key}, t.line), t.line)}, t.line);
                auto ach = std::make_shared<AchieveStmt>();
                ach->value = lCall("#sortby", {lVar(src, t.line), lVar(ks, t.line), lBool(desc, t.line)}, t.line); ach->line = t.line;
                auto g = std::make_shared<GoalExpr>(); g->line = t.line;
                g->body = lBlock({lLet(src, h.iter, t.line), lLet(ks, std::make_shared<ArrayExpr>(), t.line), fi, ach}, t.line);
                h.iter = g;
            }
        } else if (!isWhileKw && w == "distinct" && flagWordOk()) { // distinct  /  distinct on (expr)
            Token t = advance();
            ExprPtr key;
            if (check(TokenType::IDENT) && peek().lexeme == "on" && checkNext(TokenType::LPAREN)) {
                advance(); advance();
                key = expression();
                consume(TokenType::RPAREN, "Expected ')' after 'distinct on (...)'");
            }
            h.stages.push_back({5, key, t.line});
        } else if (!isWhileKw && w == "unique" && flagWordOk()) {
            Token t = advance();
            h.iter = lCall("#unique", {h.iter}, t.line);
        } else if (!isWhileKw && w == "flat" && flagWordOk()) {
            Token t = advance();
            h.iter = lCall("flatten", {h.iter}, t.line);
        } else if (!isWhileKw && w == "chain" && !checkNext(TokenType::LPAREN) && !checkNext(TokenType::EQUAL)) {
            Token t = advance();
            h.iter = lCall("concat", {h.iter, expression()}, t.line);
        } else if (!isWhileKw && w == "skip" && checkNext(TokenType::WHILE)) { // skip while C — يتجاوز العناصر الأولى ما دام C صحيحًا (dropwhile)
            Token t = advance();
            advance(); // 'while'
            h.stages.push_back({6, expression(), t.line});
        } else if (!isWhileKw && (w == "tail" || w == "cycle") && nextIsCountArg()) { // tail N: آخر N عنصر · cycle N: المصدر مكرَّرًا N مرة
            Token t = advance();
            h.iter = lCall(w == "tail" ? "#tail" : "#cycle", {h.iter, countArg(w)}, t.line);
        } else if (!isWhileKw && (w == "skip" || w == "take") && nextIsCountArg()) {
            Token t = advance();
            h.stages.push_back({w == "skip" ? 1 : 2, countArg(w), t.line});
        } else if (!isWhileKw && w == "until") {
            advance();
            h.stages.push_back({3, expression()});
        } else if (isWhileKw) {
            advance();
            h.stages.push_back({4, expression()});
        } else if (!isWhileKw && w == "from" && nextIsCountArg()) {
            Token t = advance();
            h.from = countArg(w); h.line = t.line;
        } else if (!isWhileKw && (w == "by" || w == "window" || w == "every")) {
            Token t = advance();
            oneMode(t);
            h.mode = t.lexeme == "by" ? 1 : (t.lexeme == "window" ? 3 : 4);
            h.line = t.line;
            h.arg = countArg(t.lexeme);
        } else if (!isWhileKw && (w == "zip" || w == "cross")) {
            Token t = advance();
            oneMode(t);
            h.mode = w == "zip" ? 2 : 5; h.line = t.line;
            h.iter2 = expression();
        } else if (!isWhileKw && w == "pairs" && flagWordOk()) {
            Token t = advance();
            oneMode(t);
            h.mode = 6; h.line = t.line;
        } else break;
    }
    for (const Stage& sg : h.stages)
        if (sg.kind == 5 && !sg.e && h.pat)
            throw errRich(diag::Code::E0013_InvalidExpression, peek(), "`distinct` needs a key when the loop variable is a pattern",
                          "a destructuring pattern has no single value to compare", "write `distinct on (a)` using one of the pattern names");
    if (!h.extra.empty() && (h.mode || h.pat || !h.v2.empty() || h.from))
        throw errRich(diag::Code::E0013_InvalidExpression, peek(), "a multi-source `each x in xs, y in ys` takes plain names only",
                      "the product form cannot be mixed with an index variable, patterns, `from` or by/window/every/zip/cross/pairs",
                      "use one name per source:  `each x in xs, y in ys { ... }`");
    if (h.mode && h.pat)
        throw errRich(diag::Code::E0013_InvalidExpression, peek(), "destructuring patterns cannot be combined with by/window/every/zip/cross/pairs",
                      "these modes hand out whole chunks or pairs of values", "use plain names:  `each a, b in xs zip ys { ... }`");
    if ((h.mode == 2 || h.mode == 5 || h.mode == 6) && h.v2.empty()) {
        const char* what = h.mode == 2 ? "zip" : h.mode == 5 ? "cross" : "pairs";
        throw errRich(diag::Code::E0012_MissingToken, peek(), std::string("`") + what + "` needs two loop variables",
                      h.mode == 6 ? "each round hands out two neighbouring items" : "each round takes one item from each side",
                      std::string("write `each a, b in xs ") + what + (h.mode == 6 ? "" : " ys") + " { ... }`", "second variable");
    }
    if (h.from && (h.v2.empty() || h.mode || h.pat))
        throw errRich(diag::Code::E0013_InvalidExpression, peek(), "`from` needs exactly two loop variables and no mode",
                      "it sets where the index (second variable) starts counting",
                      "write `each x, i in xs from 1 { ... }`");
    return h;
}

// يبني ForInStmt (+ تغليف العدّاد عند وجود متغيّرين) ثم يمرّرها عبر finishLoop
StmtPtr Parser::buildEach(EachHdr& h, StmtPtr body, int line, ExprPtr lim) {
    auto f = std::make_shared<ForInStmt>();
    f->line = line;
    std::vector<StmtPtr> pre;
    // ---- مراحل التيار (where/skip/take/until/while) بالترتيب المكتوب: تُلفّ من الأخيرة إلى الأولى ----
    std::vector<std::string> cntVar(h.stages.size()), nVar(h.stages.size());
    for (size_t i = 0; i < h.stages.size(); ++i) {
        if (h.stages[i].kind == 5) { // distinct: خريطة "المفاتيح المرئية" لكل حلقة
            const std::string id = std::to_string(loopSeq++);
            cntVar[i] = "#sd" + id; nVar[i] = "#dk" + id;
            pre.push_back(lLet(cntVar[i], std::make_shared<MapExpr>(), h.stages[i].line ? h.stages[i].line : line));
            continue;
        }
        if (h.stages[i].kind == 6) { // skip while: علم «ما زلنا في مرحلة التجاوز»
            const std::string id = std::to_string(loopSeq++);
            cntVar[i] = "#sw" + id;
            pre.push_back(lLet(cntVar[i], lBool(true, h.stages[i].line ? h.stages[i].line : line), h.stages[i].line ? h.stages[i].line : line));
            continue;
        }
        if (h.stages[i].kind != 1 && h.stages[i].kind != 2) continue;
        const std::string id = std::to_string(loopSeq++);
        nVar[i] = "#sn" + id; cntVar[i] = "#sc" + id;
        const int ln = h.stages[i].line ? h.stages[i].line : line;
        const char* nm = h.stages[i].kind == 1 ? "skip" : "take";
        pre.push_back(lLet(nVar[i], h.stages[i].e, ln));
        auto bad = std::make_shared<LogicalExpr>();
        bad->left = lUnaryNot(lCall("isInt", {lVar(nVar[i], ln)}, ln), ln); bad->op = TokenType::OR;
        bad->right = lBin(lVar(nVar[i], ln), TokenType::LESS, lNum(0, ln), ln); bad->line = ln;
        pre.push_back(lIf(bad, lBlock({lThrow(lStr(std::string("`") + nm + "` needs a non-negative integer", ln), ln)}, ln), nullptr, ln));
        pre.push_back(lLet(cntVar[i], lNum(0, ln), ln));
    }
    StmtPtr inner = body;
    for (size_t i = h.stages.size(); i-- > 0;) {
        const Stage& sg = h.stages[i];
        const int ln = sg.line ? sg.line : line;
        auto inc = [&]() { return lExpr(lAssign(cntVar[i], lBin(lVar(cntVar[i], ln), TokenType::PLUS, lNum(1, ln), ln), ln), ln); };
        switch (sg.kind) {
        case 0: inner = lIf(sg.e, inner, nullptr, ln); break;
        case 1: inner = lIf(lBin(lVar(cntVar[i], ln), TokenType::LESS, lVar(nVar[i], ln), ln), lBlock({inc()}, ln), inner, ln); break;
        case 2: inner = lBlock({lIf(lBin(lVar(cntVar[i], ln), TokenType::GREATER_EQUAL, lVar(nVar[i], ln), ln), lBlock({lBreak(ln)}, ln), nullptr, ln), inc(), inner}, ln); break;
        case 5: { // أول ظهور لكل مفتاح فقط؛ المفتاح الافتراضي type:str(قيمة) فيُميَّز 1 عن "1"
            ExprPtr key = sg.e;
            if (!key) key = lBin(lBin(lCall("type", {lVar(h.v1, ln)}, ln), TokenType::PLUS, lStr(":", ln), ln), TokenType::PLUS, lCall("str", {lVar(h.v1, ln)}, ln), ln);
            auto mark = std::make_shared<IndexSetExpr>(); mark->object = lVar(cntVar[i], ln); mark->index = lVar(nVar[i], ln); mark->value = lBool(true, ln); mark->line = ln;
            inner = lBlock({lLet(nVar[i], key, ln),
                            lIf(lCall("has", {lVar(cntVar[i], ln), lVar(nVar[i], ln)}, ln), lBlock({lContinue(ln)}, ln), nullptr, ln),
                            lExpr(mark, ln), inner}, ln);
            break; }
        case 6: { // if (#sw and C) { } else { #sw = false; inner }
            auto both = std::make_shared<LogicalExpr>();
            both->left = lVar(cntVar[i], ln); both->op = TokenType::AND; both->right = sg.e; both->line = ln;
            inner = lIf(both, lBlock({}, ln),
                        lBlock({lExpr(lAssign(cntVar[i], lBool(false, ln), ln), ln), inner}, ln), ln);
            break; }
        case 3: inner = lBlock({lIf(sg.e, lBlock({lBreak(ln)}, ln), nullptr, ln), inner}, ln); break;
        default: inner = lBlock({lIf(lUnaryNot(sg.e, ln), lBlock({lBreak(ln)}, ln), nullptr, ln), inner}, ln); break;
        }
    }
    if (!h.extra.empty()) { // ضرب ديكارتي لأي عدد من المصادر بحلقة for واحدة (آخر مصدر يدور أسرع)
        const std::string id = std::to_string(loopSeq++);
        const std::string k = "#ek" + id, tot = "#et" + id;
        std::vector<std::pair<std::string, ExprPtr>> srcs; srcs.push_back({h.v1, h.iter});
        for (auto& e : h.extra) srcs.push_back(e);
        size_t m = srcs.size();
        auto lenV = [&](size_t j) { return lCall("len", {lVar("#ei" + id + "_" + std::to_string(j), line)}, line); };
        for (size_t j = 0; j < m; ++j) {
            const std::string iv = "#ei" + id + "_" + std::to_string(j);
            pre.push_back(lLet(iv, srcs[j].second, line));
            auto o = std::make_shared<LogicalExpr>();
            o->left = lCall("isArray", {lVar(iv, line)}, line); o->op = TokenType::OR; o->right = lCall("isString", {lVar(iv, line)}, line); o->line = line;
            pre.push_back(lIf(lUnaryNot(o, line), lBlock({lThrow(lStr("`each x in xs, y in ys` needs arrays or strings", line), line)}, line), nullptr, line));
        }
        ExprPtr total = lenV(0);
        for (size_t j = 1; j < m; ++j) total = lBin(total, TokenType::STAR, lenV(j), line);
        pre.push_back(lLet(tot, total, line));
        std::vector<StmtPtr> bs;
        for (size_t j = 0; j < m; ++j) {
            ExprPtr stride = lNum(1, line);
            for (size_t q = j + 1; q < m; ++q) stride = lBin(stride, TokenType::STAR, lenV(q), line);
            ExprPtr pos = lBin(lCall("floor", {lBin(lVar(k, line), TokenType::SLASH, stride, line)}, line), TokenType::PERCENT, lenV(j), line);
            auto ix = std::make_shared<IndexExpr>(); ix->object = lVar("#ei" + id + "_" + std::to_string(j), line); ix->index = pos; ix->line = line;
            bs.push_back(lLet(srcs[j].first, ix, line));
        }
        bs.push_back(inner);
        auto fs = std::make_shared<ForStmt>();
        fs->initializer = lLet(k, lNum(0, line), line);
        fs->condition = lBin(lVar(k, line), TokenType::LESS, lVar(tot, line), line);
        fs->increment = lAssign(k, lBin(lVar(k, line), TokenType::PLUS, lNum(1, line), line), line);
        fs->body = lBlock(std::move(bs), line); fs->line = line;
        attachDoneBlock(fs->doneBlock);
        pre.push_back(finishLoop(fs, lim));
        return lBlock(std::move(pre), line);
    }
    if (h.mode) {
        const std::string id = std::to_string(loopSeq++);
        const std::string it = "#ei" + id, it2 = "#ej" + id, n = "#en" + id, k = "#ek" + id, st = "#es" + id;
        auto idx = [&](const std::string& o, const std::string& i) { auto x = std::make_shared<IndexExpr>(); x->object = lVar(o, line); x->index = lVar(i, line); x->line = line; return ExprPtr(x); };
        auto idxE = [&](const std::string& o, ExprPtr i) { auto x = std::make_shared<IndexExpr>(); x->object = lVar(o, line); x->index = i; x->line = line; return ExprPtr(x); };
        auto plus = [&](ExprPtr a, ExprPtr b) { return lBin(a, TokenType::PLUS, b, line); };
        auto isSeq = [&](const std::string& v) { auto o = std::make_shared<LogicalExpr>(); o->left = lCall("isArray", {lVar(v, line)}, line); o->op = TokenType::OR; o->right = lCall("isString", {lVar(v, line)}, line); o->line = line; return lUnaryNot(o, line); };
        const char* what = h.mode == 1 ? "by" : h.mode == 2 ? "zip" : h.mode == 3 ? "window" : h.mode == 4 ? "every" : h.mode == 5 ? "cross" : "pairs";
        std::string msg = std::string("`each ... ") + what + "` needs an array or a string";
        pre.push_back(lLet(it, h.iter, line));
        pre.push_back(lIf(isSeq(it), lBlock({lThrow(lStr(msg, line), line)}, line), nullptr, line));
        ExprPtr nExpr = lCall("len", {lVar(it, line)}, line);
        if (h.mode == 2 || h.mode == 5) {
            pre.push_back(lLet(it2, h.iter2, line));
            pre.push_back(lIf(isSeq(it2), lBlock({lThrow(lStr(msg, line), line)}, line), nullptr, line));
        }
        if (h.mode == 2) {
            auto cnd = std::make_shared<ConditionalExpr>();
            ExprPtr l2 = lCall("len", {lVar(it2, line)}, line);
            cnd->condition = lBin(nExpr, TokenType::LESS, l2, line); cnd->whenTrue = lCall("len", {lVar(it, line)}, line); cnd->whenFalse = lCall("len", {lVar(it2, line)}, line); cnd->line = line;
            nExpr = cnd;
        } else if (h.mode == 5) {
            pre.push_back(lLet(st, lCall("len", {lVar(it2, line)}, line), line)); // عرض الضرب الديكارتي
            nExpr = lBin(nExpr, TokenType::STAR, lVar(st, line), line);
        } else if (h.mode == 6) {
            nExpr = lBin(nExpr, TokenType::MINUS, lNum(1, line), line);
        }
        pre.push_back(lLet(n, nExpr, line));
        if (h.arg) {
            pre.push_back(lLet(st, h.arg, line));
            auto bad = std::make_shared<LogicalExpr>();
            bad->left = lUnaryNot(lCall("isInt", {lVar(st, line)}, line), line); bad->op = TokenType::OR; bad->right = lBin(lVar(st, line), TokenType::LESS, lNum(1, line), line); bad->line = line;
            pre.push_back(lIf(bad, lBlock({lThrow(lStr(std::string("`") + what + "` needs a positive integer", line), line)}, line), nullptr, line));
        }
        std::vector<StmtPtr> bodyStmts;
        ExprPtr cond, step;
        auto chunk = [&]() { return lCall("slice", {lVar(it, line), lVar(k, line), plus(lVar(k, line), lVar(st, line))}, line); };
        if (h.mode == 1) {
            cond = lBin(lVar(k, line), TokenType::LESS, lVar(n, line), line); step = lVar(st, line);
            bodyStmts.push_back(lLet(h.v1, chunk(), line));
            if (!h.v2.empty()) bodyStmts.push_back(lLet(h.v2, lBin(lVar(k, line), TokenType::SLASH, lVar(st, line), line), line));
        } else if (h.mode == 3) {
            cond = lBin(plus(lVar(k, line), lVar(st, line)), TokenType::LESS_EQUAL, lVar(n, line), line); step = lNum(1, line);
            bodyStmts.push_back(lLet(h.v1, chunk(), line));
            if (!h.v2.empty()) bodyStmts.push_back(lLet(h.v2, lVar(k, line), line));
        } else if (h.mode == 4) {
            cond = lBin(lVar(k, line), TokenType::LESS, lVar(n, line), line); step = lVar(st, line);
            bodyStmts.push_back(lLet(h.v1, idx(it, k), line));
            if (!h.v2.empty()) bodyStmts.push_back(lLet(h.v2, lVar(k, line), line));
        } else if (h.mode == 5) { // cross: k يمرّ على 0..(n1*n2)-1  ->  (xs[k div n2], ys[k mod n2])
            cond = lBin(lVar(k, line), TokenType::LESS, lVar(n, line), line); step = lNum(1, line);
            bodyStmts.push_back(lLet(h.v1, idxE(it, lCall("floor", {lBin(lVar(k, line), TokenType::SLASH, lVar(st, line), line)}, line)), line));
            bodyStmts.push_back(lLet(h.v2, idxE(it2, lBin(lVar(k, line), TokenType::PERCENT, lVar(st, line), line)), line));
        } else if (h.mode == 6) { // pairs: (xs[k], xs[k+1])
            cond = lBin(lVar(k, line), TokenType::LESS, lVar(n, line), line); step = lNum(1, line);
            bodyStmts.push_back(lLet(h.v1, idx(it, k), line));
            bodyStmts.push_back(lLet(h.v2, idxE(it, plus(lVar(k, line), lNum(1, line))), line));
        } else {
            cond = lBin(lVar(k, line), TokenType::LESS, lVar(n, line), line); step = lNum(1, line);
            bodyStmts.push_back(lLet(h.v1, idx(it, k), line));
            bodyStmts.push_back(lLet(h.v2, idx(it2, k), line));
        }
        bodyStmts.push_back(inner);
        auto fs = std::make_shared<ForStmt>();
        fs->initializer = lLet(k, lNum(0, line), line);
        fs->condition = cond;
        fs->increment = lAssign(k, plus(lVar(k, line), step), line);
        fs->body = lBlock(std::move(bodyStmts), line); fs->line = line;
        attachDoneBlock(fs->doneBlock);
        StmtPtr loop = finishLoop(fs, lim);
        pre.push_back(loop);
        return lBlock(std::move(pre), line);
    }
    if (!h.v2.empty()) {
        const std::string id = std::to_string(loopSeq++);
        const std::string it = "#ei" + id, n = "#en" + id, e = "#ee" + id;
        pre.push_back(lLet(it, h.iter, line));
        pre.push_back(lLet(n, h.from ? lBin(h.from, TokenType::MINUS, lNum(1, line), line) : lNum(-1, line), line));
        auto idxE = std::make_shared<IndexExpr>(); idxE->object = lVar(it, line); idxE->index = lVar(e, line); idxE->line = line;
        auto cond = std::make_shared<ConditionalExpr>();
        cond->condition = lCall("isMap", {lVar(it, line)}, line); cond->whenTrue = idxE; cond->whenFalse = lVar(n, line); cond->line = line;
        f->varName = e;
        f->iterable = lVar(it, line);
        f->body = lBlock({lExpr(lAssign(n, lBin(lVar(n, line), TokenType::PLUS, lNum(1, line), line), line), line),
                          lLet(h.v1, lVar(e, line), line), lLet(h.v2, cond, line), inner}, line);
    } else {
        f->varName = h.v1; f->pattern = h.pat; f->iterable = h.iter; f->body = inner;
    }
    attachDoneBlock(f->doneBlock);
    StmtPtr loop = finishLoop(f, lim);
    if (pre.empty()) return loop;
    pre.push_back(loop);
    return lBlock(std::move(pre), line);
}

// ---- i / y الضمنيان ----
// هل `nm` معرَّف قبل التوكن at في نطاق مرئي (let/var/const/as/each-for var/معامل دالة)؟ مسح عكسي يتخطّى الكتل المغلقة.
bool Parser::nameDeclaredBefore(const std::string& nm, size_t at) const {
    int skip = 0;
    for (size_t j = std::min(at, tokens.size()); j-- > 0;) {
        auto t = tokens[j].type;
        if (t == TokenType::RBRACE) { skip++; continue; }
        if (t == TokenType::LBRACE) { if (skip > 0) skip--; continue; }
        if (skip > 0 || t != TokenType::IDENT || tokens[j].lexeme != nm) continue;
        if (j > 0) {
            auto pt = tokens[j - 1].type;
            if (pt == TokenType::LET) return true;
            if (pt == TokenType::IDENT && (tokens[j - 1].lexeme == "as" || tokens[j - 1].lexeme == "var" || tokens[j - 1].lexeme == "const" ||
                                           tokens[j - 1].lexeme == "each")) return true;
        }
        if (j + 1 < tokens.size()) {
            auto nt = tokens[j + 1];
            if (nt.type == TokenType::IDENT && nt.lexeme == "in") return true;
            if ((nt.type == TokenType::COMMA || nt.type == TokenType::RPAREN) && j > 0 &&
                (tokens[j - 1].type == TokenType::LPAREN || tokens[j - 1].type == TokenType::COMMA)) { // معامل دالة؟ name(..nm..) {
                int d = 0; size_t lp = j, rp = j;
                for (size_t q = j; q-- > 0;) { if (tokens[q].type == TokenType::RPAREN) d++; else if (tokens[q].type == TokenType::LPAREN) { if (d == 0) { lp = q; break; } d--; } }
                d = 0;
                for (size_t q = j; q < tokens.size(); ++q) { if (tokens[q].type == TokenType::LPAREN) d++; else if (tokens[q].type == TokenType::RPAREN) { if (d == 0) { rp = q; break; } d--; } }
                if (lp < j && rp > j && lp > 0 && rp + 1 < tokens.size() && tokens[lp - 1].type == TokenType::IDENT && tokens[rp + 1].type == TokenType::LBRACE) return true;
            }
        }
    }
    return false;
}

// هل يذكر المدى [from,to) الاسم nm قراءةً فقط؟ (من يعرّفه أو يسنده بنفسه يبقى له: let/var/const/as/=/++/--/op=)
bool Parser::implicitWanted(const std::string& nm, size_t from, size_t to) const {
    bool used = false;
    for (size_t j = from; j < to && j < tokens.size(); ++j) {
        if (tokens[j].type != TokenType::IDENT || tokens[j].lexeme != nm) continue;
        if (j > 0) {
            auto pt = tokens[j - 1].type;
            if (pt == TokenType::LET) return false;
            if (pt == TokenType::DOT) continue; // obj.nm: خاصية لا متغيّر
            if (pt == TokenType::IDENT && (tokens[j - 1].lexeme == "as" || tokens[j - 1].lexeme == "var" || tokens[j - 1].lexeme == "const")) return false;
        }
        if (j + 1 < tokens.size()) {
            auto n = tokens[j + 1].type;
            if (n == TokenType::EQUAL) return false;
            if (j + 2 < tokens.size() && (n == TokenType::PLUS || n == TokenType::MINUS || n == TokenType::STAR || n == TokenType::PERCENT || n == TokenType::SLASH)) {
                auto n2 = tokens[j + 2].type;
                if (n2 == TokenType::EQUAL || (n2 == n && (n == TokenType::PLUS || n == TokenType::MINUS))) return false;
            }
        }
        used = true;
    }
    return used;
}

// i = رقم الدورة المنفَّذة من 0 ، y = قيمة متغيّر الحلقة في الدورة السابقة (nil في الأولى). يُفعَّلان فقط إن ذكرهما الجسم/التعبير
// ولم يكونا معرَّفين قبل الحلقة أو في ترويستها. بدونهما يطابق buildEach حرفياً.
StmtPtr Parser::buildEachImplicit(EachHdr& h, StmtPtr body, int line, ExprPtr lim, size_t from, size_t to) {
    auto freeName = [&](const std::string& nm) {
        if (h.v1 == nm || h.v2 == nm || h.pat) return false;
        for (auto& ex : h.extra) if (ex.first == nm) return false;
        return true;
    };
    const size_t hdrAt = from; // التصريحات تُفحَص قبل بداية الجسم (تشمل الترويسة نفسها)
    const bool wantI = freeName("i") && implicitWanted("i", from, to) && !nameDeclaredBefore("i", hdrAt);
    const bool wantY = !h.v1.empty() && freeName("y") && implicitWanted("y", from, to) && !nameDeclaredBefore("y", hdrAt);
    if (!wantI && !wantY) return buildEach(h, body, line, lim);
    const std::string cnt = "#ci" + std::to_string(loopSeq++), prv = "#cy" + std::to_string(loopSeq++);
    std::vector<StmtPtr> pre, out;
    if (wantI) {
        pre.push_back(lExpr(lAssign(cnt, lBin(lVar(cnt, line), TokenType::PLUS, lNum(1, line), line), line), line));
        pre.push_back(lLet("i", lVar(cnt, line), line));
        out.push_back(lLet(cnt, lNum(-1, line), line));
    }
    if (wantY) {
        pre.push_back(lLet("y", lVar(prv, line), line));
        pre.push_back(lExpr(lAssign(prv, lVar(h.v1, line), line), line));
        auto nil = std::make_shared<LiteralExpr>(); nil->kind = LiteralExpr::Kind::NIL; nil->line = line;
        out.push_back(lLet(prv, nil, line));
    }
    pre.push_back(body);
    out.push_back(buildEach(h, lBlock(std::move(pre), line), line, lim));
    return lBlock(std::move(out), line);
}

// ---- i الضمني لبقية الحلقات (while · until · loop · for(;;) · for(let x in ..) · #do/#while · retry · rinopen) ----
// القواعد نفسها تماماً في repeat/each: يُفعَّل فقط إن قرأ الجسم `i` ولم يعرّفه/يسنده، ولم يكن `i` معرَّفاً قبل الجسم في نطاق مرئي
// (بما فيه ترويسة الحلقة: for (let i ..)). i = رقم الدورة المنفَّذة من 0 ويُحسب عند بداية الجسم، فلا يكسره continue.
// لكل دورة `i` خاصة بها (let داخل الجسم) فتلتقطها الإغلاقات. بدونه لا يتغيّر شيء في الشجرة المولَّدة.
std::string Parser::implicitIBegin(StmtPtr& body, size_t from, size_t to, int line) {
    if (!body || !implicitWanted("i", from, to) || nameDeclaredBefore("i", from)) return "";
    // ترويسة الحلقة نفسها لا تذكر `i` (while (i < n) · for (let [i, v] in ..) · for (;i<3;)): حينها `i` للخارج لا للعدّاد.
    {
        int depth = 0;
        for (size_t j = std::min(from, tokens.size()); j-- > 0 && from - j < 400;) {
            const auto t = tokens[j].type;
            if (t == TokenType::RPAREN) { depth++; continue; }
            if (t == TokenType::LPAREN) { if (depth > 0) depth--; continue; }
            if (depth == 0 && (t == TokenType::SEMICOLON || t == TokenType::RBRACE || t == TokenType::LBRACE)) break;
            if (t == TokenType::IDENT && tokens[j].lexeme == "i" && !(j > 0 && tokens[j - 1].type == TokenType::DOT)) return "";
        }
    }
    const std::string cnt = "#ci" + std::to_string(loopSeq++);
    body = lBlock({lExpr(lAssign(cnt, lBin(lVar(cnt, line), TokenType::PLUS, lNum(1, line), line), line), line),
                   lLet("i", lVar(cnt, line), line), body}, line);
    return cnt;
}

StmtPtr Parser::implicitIEnd(StmtPtr loop, const std::string& cnt, int line) {
    if (cnt.empty()) return loop;
    return lBlock({lLet(cnt, lNum(-1, line), line), loop}, line);
}

// [each x in xs where c yield expr]  ->  goal { let acc = []; each ... { push(acc, expr); } achieve acc; }
ExprPtr Parser::eachComprehension() {
    Token kwTok = advance(); // each
    int line = kwTok.line;
    EachHdr h = parseEachHdr();
    if (!(check(TokenType::IDENT) && peek().lexeme == "yield"))
        throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'yield' in an `each` comprehension",
                      "an array comprehension is written `[each x in xs where cond yield expr]`",
                      "add `yield <expression>` before the closing `]`", "'yield'");
    advance();
    const size_t exprFrom = current;
    enterLoop();
    ExprPtr val = expression();
    exitLoop();
    const std::string acc = "#ac" + std::to_string(loopSeq++);
    auto push = lExpr(lCall("push", {lVar(acc, line), val}, line), line);
    StmtPtr loop = buildEachImplicit(h, push, line, nullptr, exprFrom, current);
    auto ach = std::make_shared<AchieveStmt>(); ach->value = lVar(acc, line); ach->line = line;
    auto g = std::make_shared<GoalExpr>(); g->line = line;
    g->body = lBlock({lLet(acc, std::make_shared<ArrayExpr>(), line), loop, ach}, line);
    return g;
}


// ---- Loops v3: تعابير الاختزال والقواميس — كلها تفكيك إلى goal { ...حلقة... achieve } كالفهم القديم ----
bool Parser::atReducer(size_t at) const {
    if (at + 1 >= tokens.size() || tokens[at].type != TokenType::IDENT) return false;
    const std::string& w = tokens[at].lexeme;
    if (!(w == "sum" || w == "product" || w == "count" || w == "avg" || w == "min" || w == "max" ||
          w == "any" || w == "all" || w == "first" || w == "last")) return false;
    return atEachForm(at + 1);
}

ExprPtr Parser::reduceComprehension() {
    Token kindTok = advance();
    const std::string kind = kindTok.lexeme;
    Token kwTok = advance(); // each
    int line = kwTok.line;
    EachHdr h = parseEachHdr();
    ExprPtr val;
    const bool hasYield = check(TokenType::IDENT) && peek().lexeme == "yield";
    const size_t exprFrom = current;
    enterLoop();
    if (hasYield) { advance(); ++noElseExpr; val = expression(); --noElseExpr; }   // `first each … yield e else d`: else للنتيجة لا للـ yield
    exitLoop();
    const size_t exprTo = current;
    const bool needsVal = kind != "count" && kind != "any";
    if (!val) {
        if (kind == "all")
            throw errRich(diag::Code::E0012_MissingToken, peek(), "`all each ...` needs `yield <condition>`",
                          "`all` checks a condition on every item", "write `all each x in xs yield x > 0`", "'yield'");
        if (needsVal) {
            if (!h.v2.empty() || h.pat)
                throw errRich(diag::Code::E0012_MissingToken, peek(), "`" + kind + " each ...` needs `yield <value>` here",
                              "with two variables or a pattern there is no single item to use",
                              "add `yield <expression>`", "'yield'");
            val = lVar(h.v1, line);
        }
    }
    const std::string id = std::to_string(loopSeq++);
    const std::string acc = "#rc" + id, has = "#rh" + id, tmp = "#rv" + id;
    auto nilLit = [&]() { auto l = std::make_shared<LiteralExpr>(); l->kind = LiteralExpr::Kind::NIL; l->line = line; return ExprPtr(l); };
    auto setAcc = [&](ExprPtr e) { return lExpr(lAssign(acc, e, line), line); };
    auto accV = [&]() { return lVar(acc, line); };
    auto inc = [&](const std::string& v) { return lExpr(lAssign(v, lBin(lVar(v, line), TokenType::PLUS, lNum(1, line), line), line), line); };
    std::vector<StmtPtr> head;
    StmtPtr bodyS;
    ExprPtr result = accV();
    if (kind == "sum")      { head.push_back(lLet(acc, lNum(0, line), line)); bodyS = setAcc(lBin(accV(), TokenType::PLUS, val, line)); }
    else if (kind == "product") { head.push_back(lLet(acc, lNum(1, line), line)); bodyS = setAcc(lBin(accV(), TokenType::STAR, val, line)); }
    else if (kind == "count") {
        head.push_back(lLet(acc, lNum(0, line), line));
        bodyS = val ? lIf(val, lBlock({inc(acc)}, line), nullptr, line) : inc(acc);
    } else if (kind == "avg") {
        head.push_back(lLet(acc, lNum(0, line), line)); head.push_back(lLet(has, lNum(0, line), line));
        bodyS = lBlock({setAcc(lBin(accV(), TokenType::PLUS, val, line)), inc(has)}, line);
        auto c = std::make_shared<ConditionalExpr>();
        c->condition = lBin(lVar(has, line), TokenType::EQUAL_EQUAL, lNum(0, line), line);
        c->whenTrue = nilLit(); c->whenFalse = lBin(accV(), TokenType::SLASH, lVar(has, line), line); c->line = line;
        result = c;
    } else if (kind == "min" || kind == "max") {
        head.push_back(lLet(acc, nilLit(), line)); head.push_back(lLet(has, lNum(0, line), line));
        auto better = std::make_shared<LogicalExpr>();
        better->left = lBin(lVar(has, line), TokenType::EQUAL_EQUAL, lNum(0, line), line); better->op = TokenType::OR;
        better->right = lBin(lVar(tmp, line), kind == "min" ? TokenType::LESS : TokenType::GREATER, accV(), line); better->line = line;
        bodyS = lBlock({lLet(tmp, val, line),
                        lIf(better, lBlock({setAcc(lVar(tmp, line)), lExpr(lAssign(has, lNum(1, line), line), line)}, line), nullptr, line)}, line);
    } else if (kind == "any") {
        head.push_back(lLet(acc, lBool(false, line), line));
        StmtPtr hit = lBlock({setAcc(lBool(true, line)), lBreak(line)}, line);
        bodyS = val ? lIf(val, hit, nullptr, line) : hit;
    } else if (kind == "all") {
        head.push_back(lLet(acc, lBool(true, line), line));
        bodyS = lIf(lUnaryNot(val, line), lBlock({setAcc(lBool(false, line)), lBreak(line)}, line), nullptr, line);
    } else if (kind == "first") {
        head.push_back(lLet(acc, nilLit(), line));
        bodyS = lBlock({setAcc(val), lBreak(line)}, line);
    } else { // last
        head.push_back(lLet(acc, nilLit(), line));
        bodyS = setAcc(val);
    }
    StmtPtr loop = buildEachImplicit(h, bodyS, line, nullptr, exprFrom, exprTo);
    auto ach = std::make_shared<AchieveStmt>(); ach->value = result; ach->line = line;
    auto g = std::make_shared<GoalExpr>(); g->line = line;
    head.push_back(loop); head.push_back(ach);
    g->body = lBlock(std::move(head), line);
    return g;
}

ExprPtr Parser::mapComprehension() {
    Token kwTok = advance(); // each
    int line = kwTok.line;
    EachHdr h = parseEachHdr();
    if (!(check(TokenType::IDENT) && peek().lexeme == "yield"))
        throw errRich(diag::Code::E0012_MissingToken, peek(), "expected 'yield' in a map comprehension",
                      "a map comprehension is written `{each x in xs where cond yield key: value}`",
                      "add `yield <key>: <value>` before the closing `}`", "'yield'");
    advance();
    const size_t exprFrom = current;
    enterLoop();
    ExprPtr key = expression();
    consume(TokenType::COLON, "Expected ':' between key and value in a map comprehension");
    ExprPtr value = expression();
    exitLoop();
    const std::string acc = "#mc" + std::to_string(loopSeq++);
    auto set = std::make_shared<IndexSetExpr>();
    set->object = lVar(acc, line); set->index = key; set->value = value; set->line = line;
    StmtPtr loop = buildEachImplicit(h, lExpr(set, line), line, nullptr, exprFrom, current);
    auto ach = std::make_shared<AchieveStmt>(); ach->value = lVar(acc, line); ach->line = line;
    auto g = std::make_shared<GoalExpr>(); g->line = line;
    g->body = lBlock({lLet(acc, std::make_shared<MapExpr>(), line), loop, ach}, line);
    return g;
}


// ============================================================================
// Rin For+ — i++ / i-- / += -= *= /= %= ، ‎for بلا أقواس، عدّة خطوات تزايد، وحلقة for سريعة بلا closures.
// ============================================================================
bool Parser::tokensMayCapture(size_t from, size_t to) const {
    for (size_t k = from; k < to && k < tokens.size(); ++k) {
        const Token& t = tokens[k];
        if (t.type == TokenType::FUN) return true;
        if (t.type == TokenType::IDENT) {
            const std::string& w = t.lexeme;
            if (w == "bell" || w == "on" || w == "hook" || w == "defer" || w == "spawn" || w == "async" || w == "thread" ||
                w == "after" || w == "watch" || w == "trial" || w == "onload" || w == "onunload")
                return true;
        }
    }
    return false;
}

// =[×]= داخل مستوى equality. بلا معامل أيمن → اختبار positive(x) ؛ ومعه → مقارنة __positive_cmp(a, b)
// (تتحوّل إلى إسناد ضربي مشروط فقط إن جاءت وحدها كعبارة — انظر assignment()).
// ---- main.lock: المرجع `<<main.lock[expr?]>>` (يُقبل `< <` و`> >` بمسافات) ----
bool Parser::atLockRef() const {
    if (current + 5 >= tokens.size()) return false;
    return tokens[current].type == TokenType::LESS && tokens[current + 1].type == TokenType::LESS &&
           tokens[current + 2].type == TokenType::IDENT && tokens[current + 2].lexeme == "main" &&
           tokens[current + 3].type == TokenType::DOT &&
           tokens[current + 4].type == TokenType::IDENT && tokens[current + 4].lexeme == "lock" &&
           tokens[current + 5].type == TokenType::LBRACKET;
}

ExprPtr Parser::lockRefName(bool& hasName, bool& eqConsumed, int& line) {
    line = peek().line;
    advance(); advance(); advance(); advance(); advance(); advance();   // < < main . lock [
    ExprPtr name;
    hasName = !check(TokenType::RBRACKET);
    if (hasName) name = expression();
    consume(TokenType::RBRACKET, "Expected ']' to close `<<main.lock[...]>>`");
    consume(TokenType::GREATER, "Expected '>>' to close `<<main.lock[...]>>` (write `> >` or `>>`)");
    eqConsumed = false;
    if (check(TokenType::GREATER_EQUAL)) { advance(); eqConsumed = true; }   // `>>=` بلا مسافة: الثانية `>` والـ `=` معاً
    else consume(TokenType::GREATER, "Expected '>>' to close `<<main.lock[...]>>` (write `> >` or `>>`)");
    return name;
}

ExprPtr Parser::positiveOperand(ExprPtr left, const Token& op) {
    switch (peek().type) {
        case TokenType::SEMICOLON: case TokenType::RPAREN: case TokenType::RBRACE: case TokenType::RBRACKET:
        case TokenType::COMMA: case TokenType::COLON: case TokenType::QUESTION: case TokenType::AND: case TokenType::OR:
        case TokenType::ELSE: case TokenType::END_OF_FILE:
        case TokenType::PIPE: {   // `|>` : `reckon r(xs) where item =[x]= |> sum();` (RinFlow/reckon)
            auto c = std::make_shared<CallExpr>(); c->callee = "positive"; c->args = {left}; c->line = op.line; return c;
        }
        default: break;
    }
    auto right = comparison();
    auto c = std::make_shared<CallExpr>(); c->callee = "__positive_cmp"; c->args = {left, right}; c->line = op.line; return c;
}

bool Parser::isSimpleTarget(const ExprPtr& e) const {
    if (!e) return false;
    if (std::dynamic_pointer_cast<VariableExpr>(e) || std::dynamic_pointer_cast<LiteralExpr>(e)) return true;
    if (auto g = std::dynamic_pointer_cast<GetExpr>(e)) return isSimpleTarget(g->object);
    if (auto ix = std::dynamic_pointer_cast<IndexExpr>(e)) return isSimpleTarget(ix->object) && isSimpleTarget(ix->index);
    if (auto b = std::dynamic_pointer_cast<BinaryExpr>(e)) return isSimpleTarget(b->left) && isSimpleTarget(b->right);
    return false;
}


// =====================================================================================
// @tmpl — قوالب الحلقات (docs/loop-templates.md)
//
//   @tmpl evens(xs) each x in xs where x % 2 == 0;          // قالب ترويسة: يُعرَّف مرة واحدة
//   @evens(nums) { print x; }                                // ويُستعمل مع أي مجموعة
//   @evens(nums) as n { print n; }                           // as = إعادة تسمية متغيّر الحلقة
//   @tmpl grid(r, c) as i, j { each i in 1 to r { each j in 1 to c { @body } } }   // قالب كتلة
//
// يُنفَّذ كمرحلة توكنات قبل Parser::declaration(): تُحذف تعريفات @tmpl من التيار وتُستبدل
// الاستعمالات @name(args) بتوكنات القالب بعد التعويض. لذلك يعمل مع كل أنواع الحلقات
// (each/for/while/loop/repeat/retry/limit/labels) وفي التعابير [@t(xs) yield e] و sum @t(xs) yield e،
// ولا يحتاج أي تعديل في المفسّر أو RinVM. برنامج بلا @tmpl لا يُمَسّ إطلاقاً.
// =====================================================================================
struct Parser::LoopTmpl {
    struct Param { std::string name; std::vector<Token> def; bool hasDef = false; };
    std::string name;
    std::vector<Param> params;
    std::vector<std::string> exposed;   // متغيّرات الحلقة القابلة لإعادة التسمية بـ `as`
    std::vector<Token> body;            // ترويسة الحلقة (قالب ترويسة) أو الكتلة كاملة {..} (قالب كتلة)
    std::vector<Token> defBody;         // جسم افتراضي {..} لقالب الترويسة (اختياري)
    bool block = false;
    // قوالب الطباعة (docs/print-templates.md): 0 = قالب حلقة · 1 = سطر print · 2 = أسطر متعددة print { }
    //                                           3 = style (سمات print) · 4 = text (تعبير نصي)
    int kind = 0;
    std::vector<std::vector<Token>> lines;  // kind 2: كل سطر = قيم print + سماتها (بلا ';')
    Token at;
};

namespace {
bool tIsWord(const Token& t, const char* w) { return t.type == TokenType::IDENT && t.lexeme == w; }
// اسم قالب: أي كلمة (حتى لو كانت كلمة محجوزة في سياق آخر مثل show)
bool tNameLike(const Token& t) {
    if (t.type == TokenType::STRING || t.type == TokenType::NUMBER || t.lexeme.empty()) return false;
    unsigned char c = (unsigned char)t.lexeme[0];
    return std::isalpha(c) || c == '_' || c >= 0x80;
}
bool tOpen(const Token& t) { return t.type == TokenType::LPAREN || t.type == TokenType::LBRACKET || t.type == TokenType::LBRACE; }
bool tClose(const Token& t) { return t.type == TokenType::RPAREN || t.type == TokenType::RBRACKET || t.type == TokenType::RBRACE; }
// فهرس القوس المقابل للقوس المفتوح عند open، أو npos.
size_t tMatch(const std::vector<Token>& v, size_t open) {
    int d = 0;
    for (size_t i = open; i < v.size(); i++) {
        if (v[i].type == TokenType::END_OF_FILE) return std::string::npos;
        if (tOpen(v[i])) d++;
        else if (tClose(v[i])) { d--; if (d == 0) return i; }
    }
    return std::string::npos;
}
Token tMake(const Token& like, TokenType ty, const char* lex) {
    Token t = like; t.type = ty; t.lexeme = lex; t.number = 0; t.tpl = false; return t;
}
bool tReserved(const std::string& n) {
    static const std::unordered_set<std::string> r = {"tmpl", "body", "import", "view", "element", "container",
        "Containers", "make", "loop", "Volume", "volume", "link", "portal", "route", "object", "install"};
    return r.count(n) > 0;
}
} // namespace

void Parser::expandLoopTemplates() {
    if (tmplDone) return;
    tmplDone = true;
    bool any = false;
    for (size_t i = 0; i + 1 < tokens.size(); i++)
        if (tokens[i].type == TokenType::AT && tIsWord(tokens[i + 1], "tmpl")) { any = true; break; }
    if (!any) return;
    std::vector<Token> in = tokens;
    tokens = expandTmplStream(in, 0);
    current = 0;
}

std::vector<Token> Parser::expandTmplStream(const std::vector<Token>& in, int depth) {
    if (depth > 64)
        throw errRich(diag::Code::E0010_ParserError, in.empty() ? Token{} : in.front(),
                      "loop template expansion is too deep",
                      "a @tmpl keeps expanding into a use of itself (directly or through another template)",
                      "remove the recursive @name(...) call from the template body");
    std::vector<Token> out;
    size_t i = 0;
    while (i < in.size()) {
        const Token& t = in[i];
        if (t.type == TokenType::AT && i + 1 < in.size() && tNameLike(in[i + 1])) {
            const std::string& nm = in[i + 1].lexeme;
            if (nm == "tmpl") { i = tmplParseDef(in, i); continue; }
            auto it = tmpls.find(nm);
            if (it != tmpls.end() && i + 2 < in.size() && in[i + 2].type == TokenType::LPAREN) {
                i = tmplExpandUse(*it->second, in, i, out, depth);
                continue;
            }
        }
        out.push_back(t);
        i++;
    }
    return out;
}

size_t Parser::tmplParseDef(const std::vector<Token>& in, size_t i) {
    const Token& atTok = in[i];
    size_t k = i + 2;
    const char* usage = "usage: @tmpl name(params) each x in xs where cond;   then   @name(args) { body }";
    if (k >= in.size() || !tNameLike(in[k]))
        throw errRich(diag::Code::E0010_ParserError, k < in.size() ? in[k] : atTok,
                      "Expected a template name after '@tmpl'", "", usage);
    auto tm = std::make_shared<LoopTmpl>();
    tm->name = in[k].lexeme; tm->at = atTok;
    const Token& nameTok = in[k];
    if (tReserved(tm->name))
        throw errRich(diag::Code::E0010_ParserError, nameTok, "'" + tm->name + "' cannot be used as a template name",
                      "it is already a Rin '@' keyword", "choose another name, e.g. @tmpl my" + tm->name + "(...)");
    if (tmpls.count(tm->name))
        throw errRich(diag::Code::E0010_ParserError, nameTok, "template '" + tm->name + "' is already defined", "", "use a different name");
    k++;
    if (k >= in.size() || in[k].type != TokenType::LPAREN)
        throw errRich(diag::Code::E0010_ParserError, k < in.size() ? in[k] : nameTok,
                      "Expected '(' after template name '" + tm->name + "'", "", usage);
    size_t pc = tMatch(in, k);
    if (pc == std::string::npos)
        throw err(diag::Code::E0010_ParserError, in[k], "Unterminated parameter list of template '" + tm->name + "'");
    // معاملات: name  |  name = default
    {
        std::vector<std::vector<Token>> segs; std::vector<Token> cur; int d = 0;
        for (size_t j = k + 1; j < pc; j++) {
            if (tOpen(in[j])) d++; else if (tClose(in[j])) d--;
            if (d == 0 && in[j].type == TokenType::COMMA) { segs.push_back(cur); cur.clear(); continue; }
            cur.push_back(in[j]);
        }
        if (!cur.empty() || !segs.empty()) segs.push_back(cur);
        bool seenDef = false;
        for (auto& s : segs) {
            if (s.empty() || s[0].type != TokenType::IDENT)
                throw err(diag::Code::E0010_ParserError, s.empty() ? in[k] : s[0], "Template parameters must be plain names");
            LoopTmpl::Param p; p.name = s[0].lexeme;
            for (auto& q : tm->params) if (q.name == p.name)
                throw err(diag::Code::E0010_ParserError, s[0], "Duplicate template parameter '" + p.name + "'");
            if (s.size() > 1) {
                if (s[1].type != TokenType::EQUAL || s.size() < 3)
                    throw err(diag::Code::E0010_ParserError, s[1], "Expected '= default' after template parameter '" + p.name + "'");
                p.hasDef = true; p.def.assign(s.begin() + 2, s.end()); seenDef = true;
            } else if (seenDef) {
                throw err(diag::Code::E0010_ParserError, s[0], "Parameter '" + p.name + "' without a default cannot follow one with a default");
            }
            tm->params.push_back(std::move(p));
        }
    }
    k = pc + 1;
    // ---- قوالب الطباعة: print / print { } / style / text (تُسجَّل ويُعاد بلا المرور بمسار قوالب الحلقات) ----
    if (k < in.size() && (in[k].type == TokenType::PRINT || in[k].lexeme == "style" || in[k].lexeme == "text")) {
        const Token& kw = in[k];
        const char* pusage = "usage: @tmpl name(p) print `..${p}..` [attrs];  |  @tmpl name(p) print { line; line; }  |  "
                             "@tmpl name(args) style width=40 align=\"center\";  |  @tmpl name(p) text expr;";
        tm->kind = kw.type == TokenType::PRINT ? 1 : (kw.lexeme == "style" ? 3 : 4);
        k++;
        auto scanEnd = [&](size_t from) {       // أول ';' على العمق 0 (يتخطّى الأقواس)
            size_t j = from;
            while (j < in.size()) {
                const Token& tk = in[j];
                if (tk.type == TokenType::END_OF_FILE) break;
                if (tOpen(tk)) {
                    size_t m = tMatch(in, j);
                    if (m == std::string::npos) throw err(diag::Code::E0010_ParserError, tk, "Unbalanced bracket in template '" + tm->name + "'");
                    j = m + 1; continue;
                }
                if (tk.type == TokenType::SEMICOLON) break;
                j++;
            }
            if (j >= in.size() || in[j].type != TokenType::SEMICOLON)
                throw errRich(diag::Code::E0010_ParserError, nameTok, "template '" + tm->name + "' is not terminated",
                              "a print/style/text template ends with ';'", pusage);
            return j;
        };
        if (tm->kind == 1 && k < in.size() && in[k].type == TokenType::LBRACE) {     // print { سطر; سطر; }
            size_t m = tMatch(in, k);
            if (m == std::string::npos) throw err(diag::Code::E0010_ParserError, in[k], "Unterminated body of template '" + tm->name + "'");
            tm->kind = 2;
            std::vector<Token> cur; int d = 0;
            for (size_t j = k + 1; j < m; j++) {
                if (tOpen(in[j])) d++; else if (tClose(in[j])) d--;
                if (d == 0 && in[j].type == TokenType::SEMICOLON) { if (!cur.empty()) tm->lines.push_back(cur); cur.clear(); continue; }
                cur.push_back(in[j]);
            }
            if (!cur.empty()) tm->lines.push_back(cur);
            if (tm->lines.empty())
                throw errRich(diag::Code::E0010_ParserError, nameTok, "template '" + tm->name + "' has no lines", "", pusage);
            k = m + 1;
            if (k < in.size() && in[k].type == TokenType::SEMICOLON) k++;
        } else {
            size_t j = scanEnd(k);
            if (j == k)
                throw errRich(diag::Code::E0010_ParserError, nameTok, "template '" + tm->name + "' has an empty body", "", pusage);
            tm->body.assign(in.begin() + k, in.begin() + j);
            k = j + 1;
        }
        tmpls[tm->name] = tm;
        return k;
    }
    // as x, i  — أسماء المتغيّرات المكشوفة صراحةً (اختياري؛ تُستنتج تلقائياً من ترويسة each/for/repeat/retry)
    bool explicitExposed = false;
    if (k < in.size() && tIsWord(in[k], "as")) {
        k++;
        while (true) {
            if (k >= in.size() || in[k].type != TokenType::IDENT)
                throw err(diag::Code::E0010_ParserError, k < in.size() ? in[k] : atTok, "Expected a variable name after 'as' in @tmpl");
            tm->exposed.push_back(in[k].lexeme); k++;
            if (k < in.size() && in[k].type == TokenType::COMMA) { k++; continue; }
            break;
        }
        explicitExposed = true;
    }
    if (k < in.size() && in[k].type == TokenType::LBRACE) {          // قالب كتلة
        size_t m = tMatch(in, k);
        if (m == std::string::npos) throw err(diag::Code::E0010_ParserError, in[k], "Unterminated body of template '" + tm->name + "'");
        tm->block = true;
        tm->body.assign(in.begin() + k, in.begin() + m + 1);
        k = m + 1;
        bool hasHole = false;
        for (size_t j = 0; j + 1 < tm->body.size(); j++)
            if (tm->body[j].type == TokenType::AT && tIsWord(tm->body[j + 1], "body")) hasHole = true;
        if (!hasHole)
            throw errRich(diag::Code::E0010_ParserError, nameTok, "block template '" + tm->name + "' has no @body hole",
                          "a template written as { ... } must say where the caller's body goes",
                          "put @body inside the innermost loop, e.g. @tmpl " + tm->name + "(xs) { each x in xs { @body } }");
    } else {                                                        // قالب ترويسة
        size_t j = k;
        while (j < in.size()) {
            const Token& tk = in[j];
            if (tk.type == TokenType::END_OF_FILE) break;
            if (tk.type == TokenType::LPAREN || tk.type == TokenType::LBRACKET) {
                size_t m = tMatch(in, j);
                if (m == std::string::npos) throw err(diag::Code::E0010_ParserError, tk, "Unbalanced bracket in template '" + tm->name + "'");
                j = m + 1; continue;
            }
            if (tk.type == TokenType::LBRACE || tk.type == TokenType::SEMICOLON) break;
            j++;
        }
        if (j >= in.size() || in[j].type == TokenType::END_OF_FILE)
            throw errRich(diag::Code::E0010_ParserError, nameTok, "template '" + tm->name + "' is not terminated",
                          "a header template ends with ';' or with a default body { ... }", usage);
        if (j == k)
            throw errRich(diag::Code::E0010_ParserError, nameTok, "template '" + tm->name + "' has an empty loop header", "", usage);
        tm->body.assign(in.begin() + k, in.begin() + j);
        if (in[j].type == TokenType::LBRACE) {
            size_t m = tMatch(in, j);
            if (m == std::string::npos) throw err(diag::Code::E0010_ParserError, in[j], "Unterminated default body of template '" + tm->name + "'");
            tm->defBody.assign(in.begin() + j, in.begin() + m + 1);
            k = m + 1;
        } else {
            k = j + 1;
        }
    }
    if (k < in.size() && in[k].type == TokenType::SEMICOLON) k++;
    // استنتاج المتغيّرات المكشوفة من ترويسة الحلقة
    if (!explicitExposed && !tm->block) {
        const auto& b = tm->body;
        size_t s = (b.size() >= 2 && b[0].type == TokenType::IDENT && b[1].type == TokenType::COLON) ? 2 : 0;  // label:
        bool forLike = s < b.size() && (tIsWord(b[s], "each") || b[s].lexeme == "for") &&
                       !(s + 1 < b.size() && b[s + 1].type == TokenType::LPAREN);
        if (forLike) {
            // each x, i in xs   |   each x in xs, y in ys  (مصادر متعددة)
            size_t j = s + 1;
            while (j < b.size()) {
                for (; j < b.size() && !tIsWord(b[j], "in"); j++)
                    if (b[j].type == TokenType::IDENT) tm->exposed.push_back(b[j].lexeme);
                if (j >= b.size()) break;
                j++;                                   // 'in'
                while (j < b.size() && b[j].type != TokenType::COMMA) {
                    if (b[j].type == TokenType::LPAREN || b[j].type == TokenType::LBRACKET) {
                        size_t m = tMatch(b, j); if (m == std::string::npos) { j = b.size(); break; } j = m;
                    }
                    j++;
                }
                if (j < b.size()) j++;                 // ','
            }
        } else {
            for (size_t j = s; j < b.size(); j++) {
                if (b[j].type == TokenType::LPAREN || b[j].type == TokenType::LBRACKET) {
                    size_t m = tMatch(b, j); if (m == std::string::npos) break; j = m; continue;
                }
                if (tIsWord(b[j], "as") && j + 1 < b.size() && b[j + 1].type == TokenType::IDENT) {
                    tm->exposed.push_back(b[j + 1].lexeme); break;
                }
            }
        }
    }
    tmpls[tm->name] = tm;
    return k;
}

size_t Parser::tmplExpandUse(const LoopTmpl& t, const std::vector<Token>& in, size_t i, std::vector<Token>& out, int depth) {
    const Token& atTok = in[i];
    size_t open = i + 2;
    size_t close = tMatch(in, open);
    if (close == std::string::npos)
        throw err(diag::Code::E0010_ParserError, in[open], "Unterminated argument list in @" + t.name + "(...)");
    // 1) الوسائط
    std::vector<std::vector<Token>> args; {
        std::vector<Token> cur; int d = 0; bool any = false;
        for (size_t j = open + 1; j < close; j++) {
            any = true;
            if (tOpen(in[j])) d++; else if (tClose(in[j])) d--;
            if (d == 0 && in[j].type == TokenType::COMMA) {
                if (cur.empty()) throw err(diag::Code::E0010_ParserError, in[j], "Empty argument in @" + t.name + "(...)");
                args.push_back(cur); cur.clear(); continue;
            }
            cur.push_back(in[j]);
        }
        if (any) {
            if (cur.empty()) throw err(diag::Code::E0010_ParserError, in[close], "Empty argument in @" + t.name + "(...)");
            args.push_back(cur);
        }
    }
    if (args.size() > t.params.size())
        throw err(diag::Code::E0010_ParserError, atTok, "template '" + t.name + "' takes " + std::to_string(t.params.size()) +
                  " argument(s) but " + std::to_string(args.size()) + " were given");
    for (size_t p = args.size(); p < t.params.size(); p++) {
        if (!t.params[p].hasDef)
            throw errRich(diag::Code::E0010_ParserError, atTok, "missing argument '" + t.params[p].name + "' for template '" + t.name + "'",
                          "", "give a value, or add a default in the definition: " + t.params[p].name + " = ...");
        args.push_back(t.params[p].def);
    }
    size_t k = close + 1;
    // ---- قوالب الطباعة (kind != 0) ----
    if (t.kind != 0) {
        static int printTmplSeq = 0;
        auto T = [&](TokenType ty, const char* lex) { return tMake(atTok, ty, lex); };
        std::vector<Token> E;
        if (t.kind == 3) {                       // style: استبدال المعاملات بالتوكنات ثم الإدراج داخل عبارة print
            std::map<std::string, size_t> pidx;
            for (size_t p = 0; p < t.params.size(); p++) pidx[t.params[p].name] = p;
            const auto& b = t.body;
            for (size_t j = 0; j < b.size(); j++) {
                const Token& tk = b[j];
                bool afterDot = j > 0 && b[j - 1].type == TokenType::DOT;
                auto pi = (tk.type == TokenType::IDENT && !afterDot) ? pidx.find(tk.lexeme) : pidx.end();
                if (pi != pidx.end()) {
                    const auto& a = args[pi->second];
                    bool raw = a.size() == 1;
                    if (!raw) E.push_back(T(TokenType::LPAREN, "("));
                    E.insert(E.end(), a.begin(), a.end());
                    if (!raw) E.push_back(T(TokenType::RPAREN, ")"));
                } else E.push_back(tk);
            }
        } else if (t.kind == 4) {                // text: ‎(fun(p..) { return EXPR; })(args..)  — معزول، ويدعم `${p}` داخل القوالب
            E.push_back(T(TokenType::LPAREN, "(")); E.push_back(T(TokenType::FUN, "fun")); E.push_back(T(TokenType::LPAREN, "("));
            for (size_t p = 0; p < t.params.size(); p++) {
                if (p) E.push_back(T(TokenType::COMMA, ","));
                Token pt = T(TokenType::IDENT, t.params[p].name.c_str()); E.push_back(pt);
            }
            E.push_back(T(TokenType::RPAREN, ")")); E.push_back(T(TokenType::LBRACE, "{")); E.push_back(T(TokenType::RETURN, "return"));
            E.insert(E.end(), t.body.begin(), t.body.end());
            E.push_back(T(TokenType::SEMICOLON, ";")); E.push_back(T(TokenType::RBRACE, "}")); E.push_back(T(TokenType::RPAREN, ")"));
            E.push_back(T(TokenType::LPAREN, "("));
            for (size_t p = 0; p < args.size(); p++) {
                if (p) E.push_back(T(TokenType::COMMA, ","));
                E.push_back(T(TokenType::LPAREN, "(")); E.insert(E.end(), args[p].begin(), args[p].end()); E.push_back(T(TokenType::RPAREN, ")"));
            }
            E.push_back(T(TokenType::RPAREN, ")"));
        } else {                                 // print / print { } : عبارات print داخل كتلة معزولة تربط المعاملات بـ let
            // سمات إضافية بعد الاستعمال (حتى ';') تُلحق بكل سطر: @t(a) upper=true @box();
            size_t j = k;
            while (j < in.size()) {
                const Token& tk = in[j];
                if (tk.type == TokenType::END_OF_FILE || tk.type == TokenType::SEMICOLON || tk.type == TokenType::RBRACE) break;
                if (tOpen(tk)) { size_t m = tMatch(in, j); if (m == std::string::npos) break; j = m + 1; continue; }
                j++;
            }
            std::vector<Token> extra(in.begin() + k, in.begin() + j);
            k = (j < in.size() && in[j].type == TokenType::SEMICOLON) ? j + 1 : j;
            bool bind = !t.params.empty();
            if (bind) {
                int id = printTmplSeq++;
                std::vector<std::string> tmp;
                E.push_back(T(TokenType::LBRACE, "{"));
                for (size_t p = 0; p < args.size(); p++) {
                    tmp.push_back("__ptmp" + std::to_string(id) + "_" + std::to_string(p));
                    E.push_back(T(TokenType::LET, "let")); E.push_back(T(TokenType::IDENT, tmp.back().c_str()));
                    E.push_back(T(TokenType::EQUAL, "="));
                    E.push_back(T(TokenType::LPAREN, "(")); E.insert(E.end(), args[p].begin(), args[p].end()); E.push_back(T(TokenType::RPAREN, ")"));
                    E.push_back(T(TokenType::SEMICOLON, ";"));
                }
                for (size_t p = 0; p < t.params.size(); p++) {
                    E.push_back(T(TokenType::LET, "let")); E.push_back(T(TokenType::IDENT, t.params[p].name.c_str()));
                    E.push_back(T(TokenType::EQUAL, "=")); E.push_back(T(TokenType::IDENT, tmp[p].c_str()));
                    E.push_back(T(TokenType::SEMICOLON, ";"));
                }
            }
            auto emitLine = [&](const std::vector<Token>& line) {
                E.push_back(T(TokenType::PRINT, "print"));
                E.insert(E.end(), line.begin(), line.end());
                E.insert(E.end(), extra.begin(), extra.end());
                E.push_back(T(TokenType::SEMICOLON, ";"));
            };
            if (t.kind == 1) emitLine(t.body); else for (auto& ln : t.lines) emitLine(ln);
            if (bind) E.push_back(T(TokenType::RBRACE, "}"));
        }
        auto res = expandTmplStream(E, depth + 1);
        out.insert(out.end(), res.begin(), res.end());
        return k;
    }
    // 2) as a, b
    std::map<std::string, std::string> rename;
    if (k < in.size() && tIsWord(in[k], "as")) {
        std::vector<std::string> names; k++;
        while (true) {
            if (k >= in.size() || in[k].type != TokenType::IDENT)
                throw err(diag::Code::E0010_ParserError, k < in.size() ? in[k] : atTok, "Expected a variable name after 'as'");
            names.push_back(in[k].lexeme); k++;
            if (k < in.size() && in[k].type == TokenType::COMMA) { k++; continue; }
            break;
        }
        if (names.size() > t.exposed.size()) {
            std::string have;
            for (size_t q = 0; q < t.exposed.size(); q++) have += (q ? ", " : "") + t.exposed[q];
            throw errRich(diag::Code::E0010_ParserError, atTok,
                          "template '" + t.name + "' exposes " + std::to_string(t.exposed.size()) + " loop variable(s) but 'as' names " + std::to_string(names.size()),
                          t.exposed.empty() ? "this template has no renamable loop variable" : "renamable variables: " + have,
                          t.exposed.empty() ? "declare them in the definition: @tmpl " + t.name + "(...) as x ..." : "");
        }
        for (size_t q = 0; q < names.size(); q++) rename[t.exposed[q]] = names[q];
    }
    // 3) جسم الاستعمال (قوالب الكتلة)
    std::vector<Token> useBody; bool hasUseBody = false;
    if (t.block) {
        if (k < in.size() && in[k].type == TokenType::LBRACE) {
            size_t m = tMatch(in, k);
            if (m == std::string::npos) throw err(diag::Code::E0010_ParserError, in[k], "Unterminated body after @" + t.name + "(...)");
            useBody.assign(in.begin() + k, in.begin() + m + 1); k = m + 1; hasUseBody = true;
        } else {
            useBody = {tMake(atTok, TokenType::LBRACE, "{"), tMake(atTok, TokenType::RBRACE, "}")};
            if (k < in.size() && in[k].type == TokenType::SEMICOLON) k++;
        }
    }
    (void)hasUseBody;
    // 4) التعويض
    std::map<std::string, size_t> pidx;
    for (size_t p = 0; p < t.params.size(); p++) pidx[t.params[p].name] = p;
    std::vector<Token> E;
    const auto& b = t.body;
    for (size_t j = 0; j < b.size(); j++) {
        const Token& tk = b[j];
        bool afterDot = j > 0 && b[j - 1].type == TokenType::DOT;
        if (t.block && tk.type == TokenType::AT && j + 1 < b.size() && tIsWord(b[j + 1], "body")) {
            E.insert(E.end(), useBody.begin(), useBody.end());
            j++;
            if (j + 1 < b.size() && b[j + 1].type == TokenType::SEMICOLON) j++;
            continue;
        }
        if (tk.type == TokenType::IDENT && !afterDot) {
            auto pi = pidx.find(tk.lexeme);
            if (pi != pidx.end()) {
                const auto& a = args[pi->second];
                bool raw = a.size() == 1 || (j > 0 && tIsWord(b[j - 1], "in"));
                if (!raw) E.push_back(tMake(a.front(), TokenType::LPAREN, "("));
                E.insert(E.end(), a.begin(), a.end());
                if (!raw) E.push_back(tMake(a.back(), TokenType::RPAREN, ")"));
                continue;
            }
            auto ri = rename.find(tk.lexeme);
            if (ri != rename.end()) { Token c = tk; c.lexeme = ri->second; E.push_back(c); continue; }
        }
        E.push_back(tk);
    }
    // 5) قالب الترويسة: الجسم الافتراضي إن لم يُكتب جسم
    if (!t.block) {
        size_t j = k; int stop = 0; // 1=جسم موجود  2=نهاية عبارة  3=سياق تعبير
        while (j < in.size()) {
            const Token& tk = in[j];
            if (tk.type == TokenType::END_OF_FILE) { stop = 2; break; }
            if (tk.type == TokenType::LPAREN || tk.type == TokenType::LBRACKET) {
                size_t m = tMatch(in, j); if (m == std::string::npos) break; j = m + 1; continue;
            }
            if (tk.type == TokenType::LBRACE) { stop = 1; break; }
            if (tIsWord(tk, "yield")) { stop = 3; break; }
            if (tk.type == TokenType::SEMICOLON || tk.type == TokenType::RBRACE) { stop = 2; break; }
            if (tk.type == TokenType::RPAREN || tk.type == TokenType::RBRACKET) { stop = 3; break; }
            j++;
        }
        // سياق التعبير (مثل `count @t(xs);` أو `[@t(xs)]`): لا جسم افتراضي ولا خطأ
        bool stmtStart = i == 0 || in[i - 1].type == TokenType::SEMICOLON || in[i - 1].type == TokenType::RBRACE ||
                         in[i - 1].type == TokenType::LBRACE || in[i - 1].type == TokenType::COLON ||
                         in[i - 1].type == TokenType::RPAREN;
        if (stop == 2 && stmtStart) {
            if (t.defBody.empty())
                throw errRich(diag::Code::E0010_ParserError, atTok, "template '" + t.name + "' needs a loop body",
                              "it has no default body", "write @" + t.name + "(...) { ... }  or give the template one: @tmpl " + t.name + "(...) each x in xs { ... }");
            E.insert(E.end(), in.begin() + k, in.begin() + j);
            E.insert(E.end(), t.defBody.begin(), t.defBody.end());
            k = (j < in.size() && in[j].type == TokenType::SEMICOLON) ? j + 1 : j;
        }
    }
    auto res = expandTmplStream(E, depth + 1);
    out.insert(out.end(), res.begin(), res.end());
    return k;
}


} // namespace rin
