// ============================================================================
//  rin_mir_opt.cpp — حزمة تحسينات RinMIR (M1 كاملة ومتكاملة)
// ============================================================================
//  الترتيب الآمن في runAll:
//    fold → algebraic → copy-prop → fold → algebraic
//    → load-forward → simplify-jumps → DCE → dead-moves → DCE
//  انظر docs/mir.md و docs/mir-opts.md.
// ============================================================================
#include "rin_mir.h"

#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace rin {
namespace mir {
namespace opt {

namespace {

bool isNum(const Operand& o)  { return o.kind == OpKind::ConstNum; }
bool isBool(const Operand& o) { return o.kind == OpKind::ConstBool; }
bool isStr(const Operand& o)  { return o.kind == OpKind::ConstStr; }
bool isConst(const Operand& o) {
    return o.kind == OpKind::ConstNum || o.kind == OpKind::ConstBool ||
           o.kind == OpKind::ConstNil || o.kind == OpKind::ConstStr;
}
bool sameTemp(const Operand& a, const Operand& b) {
    return a.kind == OpKind::Temp && b.kind == OpKind::Temp && a.temp == b.temp;
}
bool sameName(const Operand& a, const Operand& b) {
    return a.kind == OpKind::Name && b.kind == OpKind::Name && a.name == b.name;
}

bool hasSideEffect(MirOp op) {
    switch (op) {
        case MirOp::StoreVar: case MirOp::IndexSet: case MirOp::FieldSet:
        case MirOp::Call: case MirOp::CallValue: case MirOp::InvokeNative: case MirOp::NsCall:
        case MirOp::Br: case MirOp::Jmp: case MirOp::Ret: case MirOp::RetVoid:
        case MirOp::ExecStmt:
        case MirOp::ContainerBegin: case MirOp::ContainerEnd: case MirOp::ContainerBody:
            return true;
        default:
            return false;
    }
}

void countUse(const Operand& o, std::unordered_map<int32_t, int>& uses) {
    if (o.kind == OpKind::Temp) uses[o.temp]++;
}

void rewriteOp(Operand& o, const std::unordered_map<int32_t, Operand>& map) {
    if (o.kind != OpKind::Temp) return;
    auto it = map.find(o.temp);
    if (it == map.end()) return;
    // لا نعيد كتابة إلى Temp يشير لنفسه بشكل دائري عبر سلسلة — نأخذ القيمة المخزنة مباشرة
    o = it->second;
}

void toConst(Instr& in, Operand c) {
    in.op = MirOp::LoadConst;
    in.src1 = std::move(c);
    in.src2 = Operand::none();
    in.src3 = Operand::none();
}

void toMove(Instr& in, Operand src) {
    in.op = MirOp::Move;
    in.src1 = std::move(src);
    in.src2 = Operand::none();
    in.src3 = Operand::none();
}

} // namespace

// ---- 1) Constant folding -------------------------------------------------
void foldConstants(Unit& unit) {
    for (auto& fn : unit.functions) {
        for (auto& b : fn.blocks) {
            for (auto& in : b.code) {
                if (isNum(in.src1) && isNum(in.src2)) {
                    const double a = in.src1.num, c = in.src2.num;
                    double r = 0;
                    bool ok = true;
                    switch (in.op) {
                        case MirOp::Add: r = a + c; break;
                        case MirOp::Sub: r = a - c; break;
                        case MirOp::Mul: r = a * c; break;
                        case MirOp::Div:
                            if (c == 0.0) { ok = false; break; }
                            r = a / c; break;
                        case MirOp::Mod:
                            if (c == 0.0) { ok = false; break; }
                            r = std::fmod(a, c); break;
                        case MirOp::CmpEq: toConst(in, Operand::cbool(a == c)); continue;
                        case MirOp::CmpNe: toConst(in, Operand::cbool(a != c)); continue;
                        case MirOp::CmpLt: toConst(in, Operand::cbool(a <  c)); continue;
                        case MirOp::CmpLe: toConst(in, Operand::cbool(a <= c)); continue;
                        case MirOp::CmpGt: toConst(in, Operand::cbool(a >  c)); continue;
                        case MirOp::CmpGe: toConst(in, Operand::cbool(a >= c)); continue;
                        default: ok = false; break;
                    }
                    if (ok) toConst(in, Operand::cnum(r));
                }

                if (in.op == MirOp::Neg && isNum(in.src1))
                    toConst(in, Operand::cnum(-in.src1.num));

                if (in.op == MirOp::Not && isBool(in.src1))
                    toConst(in, Operand::cbool(!in.src1.boolean));

                if (in.op == MirOp::And && isBool(in.src1) && isBool(in.src2))
                    toConst(in, Operand::cbool(in.src1.boolean && in.src2.boolean));
                if (in.op == MirOp::Or && isBool(in.src1) && isBool(in.src2))
                    toConst(in, Operand::cbool(in.src1.boolean || in.src2.boolean));

                // and/or مع ثابت واحد
                if (in.op == MirOp::And && isBool(in.src1)) {
                    if (!in.src1.boolean) toConst(in, Operand::cbool(false));
                    else toMove(in, in.src2);
                } else if (in.op == MirOp::And && isBool(in.src2)) {
                    if (!in.src2.boolean) toConst(in, Operand::cbool(false));
                    else toMove(in, in.src1);
                }
                if (in.op == MirOp::Or && isBool(in.src1)) {
                    if (in.src1.boolean) toConst(in, Operand::cbool(true));
                    else toMove(in, in.src2);
                } else if (in.op == MirOp::Or && isBool(in.src2)) {
                    if (in.src2.boolean) toConst(in, Operand::cbool(true));
                    else toMove(in, in.src1);
                }

                if (in.op == MirOp::Concat && isStr(in.src1) && isStr(in.src2))
                    toConst(in, Operand::cstr(in.src1.name + in.src2.name));

                // مقارنات منطقية ثابتة
                if (isBool(in.src1) && isBool(in.src2)) {
                    if (in.op == MirOp::CmpEq) toConst(in, Operand::cbool(in.src1.boolean == in.src2.boolean));
                    if (in.op == MirOp::CmpNe) toConst(in, Operand::cbool(in.src1.boolean != in.src2.boolean));
                }
            }
        }
    }
}

// ---- 2) Algebraic simplification -----------------------------------------
void algebraicSimplify(Unit& unit) {
    for (auto& fn : unit.functions) {
        for (auto& b : fn.blocks) {
            for (auto& in : b.code) {
                if (in.op == MirOp::Add) {
                    if (isNum(in.src2) && in.src2.num == 0.0) toMove(in, in.src1);
                    else if (isNum(in.src1) && in.src1.num == 0.0) toMove(in, in.src2);
                }
                if (in.op == MirOp::Sub) {
                    if (isNum(in.src2) && in.src2.num == 0.0) toMove(in, in.src1);
                    else if (sameTemp(in.src1, in.src2)) toConst(in, Operand::cnum(0));
                }
                if (in.op == MirOp::Mul) {
                    if (isNum(in.src2) && in.src2.num == 1.0) toMove(in, in.src1);
                    else if (isNum(in.src1) && in.src1.num == 1.0) toMove(in, in.src2);
                    else if ((isNum(in.src1) && in.src1.num == 0.0) ||
                             (isNum(in.src2) && in.src2.num == 0.0))
                        toConst(in, Operand::cnum(0));
                }
                if (in.op == MirOp::Div && isNum(in.src2) && in.src2.num == 1.0)
                    toMove(in, in.src1);

                // not not x  يُعالَج جزئياً عبر copy+fold؛ هنا: Neg Neg
                if (in.op == MirOp::Neg && in.src1.kind == OpKind::Temp) {
                    // لا نمسح خلفاً هنا — copy/fold يغطي الأنماط البسيطة
                }
            }
        }
    }
}

// ---- 3) Copy / const propagation (داخل الكتلة) ---------------------------
void copyPropagation(Unit& unit) {
    for (auto& fn : unit.functions) {
        for (auto& b : fn.blocks) {
            std::unordered_map<int32_t, Operand> map;
            for (auto& in : b.code) {
                rewriteOp(in.src1, map);
                rewriteOp(in.src2, map);
                rewriteOp(in.src3, map);
                for (auto& e : in.extra) rewriteOp(e, map);

                if (in.op == MirOp::Move && in.dst.kind == OpKind::Temp) {
                    map[in.dst.temp] = in.src1;
                } else if (in.op == MirOp::LoadConst && in.dst.kind == OpKind::Temp) {
                    map[in.dst.temp] = in.src1;
                } else if (in.dst.kind == OpKind::Temp) {
                    map.erase(in.dst.temp);
                }
            }
        }
    }
}

// ---- 4) Load-store forwarding (داخل الكتلة، أسماء عادية فقط) -------------
void loadStoreForward(Unit& unit) {
    for (auto& fn : unit.functions) {
        for (auto& b : fn.blocks) {
            // name → آخر قيمة مخزّنة (Operand)
            std::unordered_map<std::string, Operand> lastStore;
            for (auto& in : b.code) {
                if (in.op == MirOp::StoreVar && in.dst.kind == OpKind::Name) {
                    lastStore[in.dst.name] = in.src1;
                } else if (in.op == MirOp::LoadVar && in.src1.kind == OpKind::Name) {
                    auto it = lastStore.find(in.src1.name);
                    if (it != lastStore.end()) {
                        toMove(in, it->second);
                    }
                } else if (in.op == MirOp::Call || in.op == MirOp::CallValue ||
                           in.op == MirOp::InvokeNative || in.op == MirOp::NsCall ||
                           in.op == MirOp::ExecStmt || in.op == MirOp::ContainerBegin ||
                           in.op == MirOp::ContainerEnd || in.op == MirOp::ContainerBody) {
                    // أثر جانبي محتمل على البيئة → إبطال التخزين المؤقت
                    lastStore.clear();
                }
            }
        }
    }
}

// ---- 5) Dead moves -------------------------------------------------------
void removeDeadMoves(Unit& unit) {
    for (auto& fn : unit.functions) {
        for (auto& b : fn.blocks) {
            std::vector<Instr> kept;
            kept.reserve(b.code.size());
            for (auto& in : b.code) {
                if (in.op == MirOp::Move &&
                    in.dst.kind == OpKind::Temp && in.src1.kind == OpKind::Temp &&
                    in.dst.temp == in.src1.temp) {
                    continue;
                }
                if (in.op == MirOp::Nop) continue;
                kept.push_back(std::move(in));
            }
            b.code = std::move(kept);
        }
    }
}

// ---- 6) Dead code elimination (خانات بلا قراءة وبلا أثر) -----------------
void removeDeadCode(Unit& unit) {
    for (auto& fn : unit.functions) {
        std::unordered_map<int32_t, int> uses;
        for (auto& b : fn.blocks) {
            for (auto& in : b.code) {
                countUse(in.src1, uses);
                countUse(in.src2, uses);
                countUse(in.src3, uses);
                for (auto& e : in.extra) countUse(e, uses);
            }
        }
        for (auto& b : fn.blocks) {
            std::vector<Instr> kept;
            kept.reserve(b.code.size());
            for (auto& in : b.code) {
                if (!hasSideEffect(in.op) &&
                    in.dst.kind == OpKind::Temp &&
                    uses[in.dst.temp] == 0) {
                    continue;
                }
                kept.push_back(std::move(in));
            }
            b.code = std::move(kept);
        }
    }
}

// ---- 7) تبسيط القفزات + قطع الكود بعد ret/jmp -----------------------------
void simplifyJumps(Unit& unit) {
    for (auto& fn : unit.functions) {
        for (auto& b : fn.blocks) {
            // br بشرط ثابت → jmp
            for (auto& in : b.code) {
                if (in.op == MirOp::Br && isBool(in.src1)) {
                    const bool take = in.src1.boolean;
                    in.op = MirOp::Jmp;
                    in.label_true = take ? in.label_true : in.label_false;
                    in.label_false = -1;
                    in.src1 = Operand::none();
                }
            }
            // أي تعليمة بعد أول terminator في الكتلة → كود غير قابل للوصول
            std::vector<Instr> kept;
            kept.reserve(b.code.size());
            bool terminated = false;
            for (auto& in : b.code) {
                if (terminated) {
                    // نحتفظ بالتعليقات فقط للتشخيص
                    if (in.op == MirOp::Comment) kept.push_back(std::move(in));
                    continue;
                }
                kept.push_back(std::move(in));
                MirOp op = kept.back().op;
                if (op == MirOp::Jmp || op == MirOp::Br ||
                    op == MirOp::Ret || op == MirOp::RetVoid) {
                    terminated = true;
                }
            }
            b.code = std::move(kept);
        }
    }
}

// ---- 8) إحصاءات ----------------------------------------------------------
OptStats analyze(const Unit& unit) {
    OptStats st;
    st.functions = static_cast<int>(unit.functions.size());
    for (auto& fn : unit.functions) {
        st.blocks += static_cast<int>(fn.blocks.size());
        for (auto& b : fn.blocks) {
            st.instructions += static_cast<int>(b.code.size());
            for (auto& in : b.code) {
                if (in.op == MirOp::LoadConst) st.consts++;
                if (in.op == MirOp::Move) st.moves++;
                if (in.op == MirOp::Br || in.op == MirOp::Jmp) st.jumps++;
                if (hasSideEffect(in.op)) st.sideEffects++;
            }
        }
        st.temps += fn.temp_count;
    }
    return st;
}

// ---- خط الأنابيب M1 الكامل -----------------------------------------------
void runAll(Unit& unit) {
    foldConstants(unit);
    algebraicSimplify(unit);
    copyPropagation(unit);
    foldConstants(unit);
    algebraicSimplify(unit);
    loadStoreForward(unit);
    copyPropagation(unit);
    foldConstants(unit);
    simplifyJumps(unit);
    removeDeadCode(unit);
    removeDeadMoves(unit);
    removeDeadCode(unit);
}

} // namespace opt
} // namespace mir
} // namespace rin
