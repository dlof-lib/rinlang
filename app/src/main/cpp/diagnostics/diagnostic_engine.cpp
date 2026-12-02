#include "diagnostic_engine.h"
#include <vector>
#include <algorithm>
#include <tuple>

namespace rin::diag {

namespace {

// حروف لاتينية صغيرة فقط؛ لا نمسّ بقية الحروف (العربية بلا حالة).
std::vector<uint32_t> foldedCodepoints(const std::string& s) {
    auto cps = text::decodeUtf8(s);
    for (auto& c : cps) if (c >= 'A' && c <= 'Z') c += 32;
    return cps;
}

// Damerau–Levenshtein (نسخة "optimal string alignment"): إدراج/حذف/استبدال/تبديل متجاور.
int editDistance(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    const size_t n = a.size(), m = b.size();
    if (n == 0) return static_cast<int>(m);
    if (m == 0) return static_cast<int>(n);
    std::vector<std::vector<int>> d(n + 1, std::vector<int>(m + 1));
    for (size_t i = 0; i <= n; ++i) d[i][0] = static_cast<int>(i);
    for (size_t j = 0; j <= m; ++j) d[0][j] = static_cast<int>(j);
    for (size_t i = 1; i <= n; ++i) {
        for (size_t j = 1; j <= m; ++j) {
            int cost = a[i - 1] == b[j - 1] ? 0 : 1;
            d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1])
                d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
        }
    }
    return d[n][m];
}

bool hasPrefix(const std::vector<uint32_t>& s, const std::vector<uint32_t>& p) {
    return p.size() <= s.size() && std::equal(p.begin(), p.end(), s.begin());
}

} // namespace

int levenshteinDistance(const std::string& a, const std::string& b) {
    return editDistance(text::decodeUtf8(a), text::decodeUtf8(b));
}

std::vector<Diagnostic> DiagnosticEngine::sorted() const {
    std::vector<Diagnostic> v = entries;
    std::stable_sort(v.begin(), v.end(), [](const Diagnostic& x, const Diagnostic& y) {
        return std::make_tuple(x.location.file, x.location.startLine, x.location.startCol, static_cast<int>(x.severity)) <
               std::make_tuple(y.location.file, y.location.startLine, y.location.startCol, static_cast<int>(y.severity));
    });
    return v;
}

std::vector<std::string> nearestMatches(const std::string& target,
                                         const std::vector<std::string>& candidates,
                                         int maxDistance,
                                         size_t maxResults) {
    const auto t = foldedCodepoints(target);
    const int len = static_cast<int>(t.size());
    if (len == 0) return {};

    // عتبة المسافة حسب طول الاسم.
    int allowed;
    if (len <= 2)      allowed = 0;                         // حرف/حرفان: الحالة فقط
    else if (len <= 4) allowed = 1;
    else               allowed = std::max(maxDistance, len / 3);

    struct Scored { int dist; std::string name; };
    std::vector<Scored> scored;
    scored.reserve(candidates.size());
    for (const auto& cand : candidates) {
        if (cand == target) continue;
        const auto c = foldedCodepoints(cand);
        int d = editDistance(t, c);
        bool ok = d <= allowed;
        // "pri" ← "print" / "printl" → "print": بادئة مشتركة طويلة تكفي كاقتراح.
        if (!ok && len >= 3 && c.size() >= 3 && (hasPrefix(c, t) || hasPrefix(t, c))) { ok = true; d = std::max(d, 1); }
        if (ok) scored.push_back({d, cand});
    }
    std::sort(scored.begin(), scored.end(), [](const Scored& x, const Scored& y) {
        if (x.dist != y.dist) return x.dist < y.dist;
        if (x.name.size() != y.name.size()) return x.name.size() < y.name.size();
        return x.name < y.name; // حتمية النتيجة عند التعادل
    });
    // إزالة المكرّرات (نفس الاسم يظهر من نطاقين).
    std::vector<std::string> out;
    for (const auto& s : scored) {
        if (out.size() >= maxResults) break;
        if (std::find(out.begin(), out.end(), s.name) == out.end()) out.push_back(s.name);
    }
    return out;
}

std::string bestMatch(const std::string& target,
                       const std::vector<std::string>& candidates,
                       int maxDistance) {
    auto matches = nearestMatches(target, candidates, maxDistance, 1);
    return matches.empty() ? std::string() : matches.front();
}

} // namespace rin::diag
