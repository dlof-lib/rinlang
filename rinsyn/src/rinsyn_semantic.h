// rinsyn_semantic.h — واجهة المرحلة الدلالية الداخلية.
#pragma once
#include "rinsyn_internal.h"

namespace rinsyn { namespace in {

struct BrEntry { int line, col, pline, pcol; };
struct SemResult {
    std::vector<Symbol> symbols;
    std::vector<Fold> folds;
    std::vector<Diagnostic> diags;
    std::vector<BrEntry> brackets;
};
// يعدّل kind/mods في all (نسخة عمل)، ويملأ out.
void analyze(std::vector<Tok>& all, const std::vector<std::string>& lines, const Options& opt, SemResult& out);

} }
