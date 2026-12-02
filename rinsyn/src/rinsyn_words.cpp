// rinsyn_words.cpp — جداول الكلمات (من src/rinsyn_tables.gen.h المولَّد) مع بحث ثنائي.
#include "rinsyn_internal.h"
#include "rinsyn_tables.gen.h"
#include <algorithm>

namespace rinsyn { namespace in {

namespace {
template <size_t N> std::vector<std::string_view> mk(const char* const (&a)[N]) {
    std::vector<std::string_view> v(a, a + N);
    std::sort(v.begin(), v.end());
    return v;
}
Kind kindFromName(std::string_view n) {
    for (int i = 0; i < kKindInfoCount; ++i) if (n == kKindInfo[i].name) return (Kind)kKindInfo[i].id;
    return Kind::Keyword;
}
}

bool Words::has(const std::vector<std::string_view>& v, std::string_view w) const {
    return std::binary_search(v.begin(), v.end(), w);
}
const Words::Res* Words::findReserved(std::string_view w) const {
    auto it = std::lower_bound(reserved.begin(), reserved.end(), w, [](const Res& r, std::string_view x) { return r.w < x; });
    return (it != reserved.end() && it->w == w) ? &*it : nullptr;
}
const std::vector<std::string_view>* Words::membersOf(std::string_view ns) const {
    for (auto& n : nsMembers) if (n.ns == ns) return &n.members;
    return nullptr;
}
std::string_view Words::shortcut(std::string_view w) const {
    for (auto& s : shortcuts) if (s.from == w) return s.to;
    return {};
}

const Words& words() {
    static const Words W = [] {
        Words w;
        using namespace tables;
        w.builtins = mk(kBuiltins); w.contextual = mk(kContextualCore); w.oop = mk(kOopWords); w.flow = mk(kFlowWords);
        w.loopMods = mk(kLoopModifiers); w.reducers = mk(kReducers); w.nsTypes = mk(kNamespaceTypes);
        w.blockTags = mk(kBlockTags); w.hash = mk(kHashWords); w.ppDirectives = mk(kPpDirectives);
        w.ppMacros = mk(kPpBuiltinMacros); w.namespaces = mk(kNamespaces);
        for (int i = 0; i < kReservedCount; ++i) w.reserved.push_back({kReserved[i].word, kindFromName(kReserved[i].kind)});
        std::sort(w.reserved.begin(), w.reserved.end(), [](const Words::Res& a, const Words::Res& b) { return a.w < b.w; });
        for (int i = 0; i < kPpShortcutsCount; ++i) w.shortcuts.push_back({kPpShortcuts[i].from, kPpShortcuts[i].to});
        for (int i = 0; i < kNsMembersCount; ++i) {
            Words::Ns n; n.ns = kNsMembers[i].ns;
            for (int j = 0; j < kNsMembers[i].count; ++j) n.members.push_back(kNsMembers[i].members[j]);
            std::sort(n.members.begin(), n.members.end());
            w.nsMembers.push_back(std::move(n));
        }
        return w;
    }();
    return W;
}

} } // namespace
