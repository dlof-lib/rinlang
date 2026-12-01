// ============================================================================
//  rin_mir.h — RinMIR: التمثيل الوسيط المتوسط (Mid-level Intermediate Representation)
// ============================================================================
//
//  طبقة مستقلة عن آلة الهدف تقع بين AST ومحركات التنفيذ:
//
//      AST  ──►  MirBuilder  ──►  MirUnit
//                                  │
//                    ┌─────────────┼─────────────┐
//                    ▼             ▼             ▼
//                 RinVM         RinFast         rinc/C
//               (مكدّس)        (سجلات)       (أصلي)
//
//  الشكل: ثلاثي العناوين + كتل أساسية + قفزات صريحة.
//  انظر docs/mir.md للتصميم الكامل والحدود.
// ============================================================================
#pragma once

#include "rin_ast.h"
#include "rin_common.h"

#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace rin {
namespace mir {

// ---------------------------------------------------------------------------
// أنواع خفيفة (اختيارية — تُستنتج عند الإمكان، وإلا Any)
// ---------------------------------------------------------------------------
enum class MirType : uint8_t {
    Nil,
    Bool,
    Num,
    Str,
    Any
};

const char* typeName(MirType t);

// ---------------------------------------------------------------------------
// معامل (مصدر أو وجهة): خانة مؤقتة، اسم متغير مصدر، أو ثابت مضمّن
// ---------------------------------------------------------------------------
enum class OpKind : uint8_t {
    Temp,     // Tn
    Name,     // %ident (متغير مصدر)
    ConstNum,
    ConstStr,
    ConstBool,
    ConstNil,
    None      // لا معامل
};

struct Operand {
    OpKind kind = OpKind::None;
    int32_t    temp  = -1;     // لـ Temp
    std::string name;          // لـ Name / ConstStr
    double     num   = 0.0;    // لـ ConstNum
    bool       boolean = false;// لـ ConstBool
    MirType    type  = MirType::Any;

    static Operand makeTemp(int32_t id, MirType ty = MirType::Any) {
        Operand o; o.kind = OpKind::Temp; o.temp = id; o.type = ty; return o;
    }
    static Operand makeName(std::string n, MirType ty = MirType::Any) {
        Operand o; o.kind = OpKind::Name; o.name = std::move(n); o.type = ty; return o;
    }
    static Operand cnum(double v) {
        Operand o; o.kind = OpKind::ConstNum; o.num = v; o.type = MirType::Num; return o;
    }
    static Operand cstr(std::string s) {
        Operand o; o.kind = OpKind::ConstStr; o.name = std::move(s); o.type = MirType::Str; return o;
    }
    static Operand cbool(bool b) {
        Operand o; o.kind = OpKind::ConstBool; o.boolean = b; o.type = MirType::Bool; return o;
    }
    static Operand cnil() {
        Operand o; o.kind = OpKind::ConstNil; o.type = MirType::Nil; return o;
    }
    static Operand none() { return Operand{}; }

    bool isNone() const { return kind == OpKind::None; }
    std::string toString() const;
};

// ---------------------------------------------------------------------------
// رموز العمليات
// ---------------------------------------------------------------------------
enum class MirOp : uint16_t {
    // ثوابت / نقل
    Nop,
    Move,           // dst = src
    LoadConst,      // dst = const (معلومات الثابت في src1)

    // حساب
    Add, Sub, Mul, Div, Mod, Neg,

    // مقارنة → Bool
    CmpEq, CmpNe, CmpLt, CmpLe, CmpGt, CmpGe,

    // منطق
    And, Or, Not,

    // نصوص / عامة خفيفة
    Concat,         // dst = src1 + src2  (نصوص أو عام)

    // ذاكرة منطقية
    LoadVar,        // dst = %name
    StoreVar,       // %name = src1
    IndexGet,       // dst = src1[src2]
    IndexSet,       // src1[src2] = src3
    FieldGet,       // dst = src1.field   (اسم الحقل في str_arg)
    FieldSet,       // src1.field = src2

    // نداءات
    Call,           // dst = call name(args…)   — name في str_arg، args في extra
    CallValue,      // dst = callval src1(args…)
    InvokeNative,   // dst = native name(args…) — للطباعة والدوال الأصلية الساخنة

    // تحكم (تظهر عادة في نهاية الكتلة)
    Br,             // if src1 then label_true else label_false
    Jmp,            // jmp label_true
    Ret,            // ret src1  (أو ret بدون قيمة)
    RetVoid,

    // تفويض للعبارات التصريحية الكبيرة (مرجع AST)
    ExecStmt,       // تنفيذ عبارة AST كما هي (view/route/… غير المغطاة)

    // حاويات (containers) — تمثيل هيكلي أوضح من ExecStmt العام
    ContainerBegin, // str_arg=name؛ extra[0]=kind نصاً إن وُجد
    ContainerEnd,   // نهاية جسم الحاوية
    ContainerBody,  // علامة منطقية (اختياري) لبداية الجسم
    NsCall,         // نداء مساحة أسماء: str_arg="container.fn" أو "Name.fn"

    // علامات / تصحيح
    Label,
    Comment,

    kCount
};

const char* opName(MirOp op);

// ---------------------------------------------------------------------------
// تعليمة واحدة
// ---------------------------------------------------------------------------
struct Instr {
    MirOp    op   = MirOp::Nop;
    Operand  dst;
    Operand  src1;
    Operand  src2;
    Operand  src3;
    std::string str_arg;              // اسم دالة / حقل / رسالة
    std::vector<Operand> extra;       // وسائط النداء الإضافية
    int32_t  label_true  = -1;        // فهرس كتلة
    int32_t  label_false = -1;
    int      line = 0;
    // مرجع اختياري لعقدة AST (لتفويض ExecStmt أو التشخيص)
    StmtPtr  stmt_ref;
    ExprPtr  expr_ref;
};

// ---------------------------------------------------------------------------
// كتلة أساسية
// ---------------------------------------------------------------------------
struct Block {
    int32_t id = 0;
    std::string name;                 // اختياري للطباعة (L0, entry, loop.header…)
    std::vector<Instr> code;
    // خلفاء (يُملأون من تعليمات Br/Jmp أو يدوياً)
    std::vector<int32_t> succs;
};

// ---------------------------------------------------------------------------
// دالة MIR
// ---------------------------------------------------------------------------
struct Function {
    std::string name;
    std::vector<std::string> params;  // أسماء المعاملات
    std::vector<Block> blocks;
    int32_t entry = 0;
    int32_t temp_count = 0;           // أعلى رقم خانة مستخدم + 1
    int     line = 0;
};

// ---------------------------------------------------------------------------
// وحدة ترجمة (ملف / سكربت)
// ---------------------------------------------------------------------------
struct Unit {
    std::string source_name;
    std::vector<Function> functions;
    // كتلة المستوى الأعلى (السكربت) كدالة اسمها "" أو "<script>"
    int32_t script_index = 0;
};

// ---------------------------------------------------------------------------
// بناء من AST
// ---------------------------------------------------------------------------
class Builder {
public:
    explicit Builder(std::string source_name = {});

    // يبني وحدة كاملة من قائمة عبارات المستوى الأعلى
    Unit build(const std::vector<StmtPtr>& statements);

    // بناء دالة من FunctionStmt (يُستدعى داخلياً أيضاً)
    Function buildFunction(const std::string& name,
                           const std::vector<std::string>& params,
                           const std::vector<StmtPtr>& body,
                           int line);

private:
    Unit unit_;
    Function* fn_ = nullptr;
    Block* block_ = nullptr;
    int32_t next_temp_ = 0;
    int32_t next_block_id_ = 0;

    int32_t newTemp(MirType ty = MirType::Any);
    int32_t newBlock(std::string name = {});
    void    switchTo(int32_t block_id);
    void    emit(Instr ins);

    // تعبير → خانة نتيجة
    Operand emitExpr(const ExprPtr& e);
    void    emitStmt(const StmtPtr& s);

    // مساعدات تحكم
    void emitIf(const StmtPtr& s);
    void emitWhile(const StmtPtr& s);
    void emitFor(const StmtPtr& s);
    void emitReturn(const StmtPtr& s);
    void emitBreak(const StmtPtr& s);
    void emitContinue(const StmtPtr& s);

    // حلقة نشطة: (break_target, continue_target)
    std::vector<std::pair<int32_t,int32_t>> loop_stack_;
};


// ---------------------------------------------------------------------------
// واجهة عامة
// ---------------------------------------------------------------------------
Unit buildFromAst(const std::vector<StmtPtr>& statements,
                  const std::string& source_name = {});

void dump(const Unit& unit, std::ostream& out);
void dump(const Function& fn, std::ostream& out);

// ---------------------------------------------------------------------------
// تحسينات RinMIR — تنفيذها في rin_mir_opt.cpp (حزمة M1 كاملة)
// ---------------------------------------------------------------------------
struct OptStats {
    int functions = 0;
    int blocks = 0;
    int instructions = 0;
    int temps = 0;
    int consts = 0;
    int moves = 0;
    int jumps = 0;
    int sideEffects = 0;
};

namespace opt {
    void foldConstants(Unit& unit);
    void algebraicSimplify(Unit& unit);
    void copyPropagation(Unit& unit);
    void loadStoreForward(Unit& unit);
    void removeDeadMoves(Unit& unit);
    void removeDeadCode(Unit& unit);
    void simplifyJumps(Unit& unit);
    OptStats analyze(const Unit& unit);
    /** حزمة M1 الكاملة بالترتيب الآمن. */
    void runAll(Unit& unit);
}

// ---------------------------------------------------------------------------
// واجهة عالية المستوى لـ RinStudio / CLI
// ---------------------------------------------------------------------------
// تُحلّل المصدر وتبني MIR. عند optimize=true تُشغَّل حزمة M1.
// عند الفشل تُعاد رسالة تبدأ بـ "ERROR: ".
std::string dumpMirFromSource(const std::string& source,
                              const std::string& source_name = "<source>",
                              bool optimize = true);

/** مثل dumpMirFromSource مع إرفاق ملخص إحصائي في نهاية النص. */
std::string dumpMirFromSourceWithStats(const std::string& source,
                                       const std::string& source_name = "<source>",
                                       bool optimize = true);

} // namespace mir
} // namespace rin
