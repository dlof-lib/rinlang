#include "rin_container_processor.h"
#include "rin_make.h"

#include <map>
#include <set>
#include <sstream>

namespace rin::cproc {
namespace {

const char* kindTag(ContainerKind k) {
    switch (k) {
        case ContainerKind::PIPE: return "container.pipe";
        case ContainerKind::DATA: return "container.data";
        case ContainerKind::API: return "container.api";
        case ContainerKind::IMPORT: return "container.import";
        case ContainerKind::TABLE: return "container.table";
        case ContainerKind::DOC: return "container.doc";
        case ContainerKind::DATALIST: return "container.datalist";
        case ContainerKind::OBJECT: return "container.object";
        case ContainerKind::PORTAL: return "container.portal";
        case ContainerKind::BLOCK: return "container.block";
        case ContainerKind::STICKER: return "container.sticker";
        case ContainerKind::AUKT: return "container.aukt";
        case ContainerKind::CHATBOT: return "container.chatbot";
        case ContainerKind::EVERYTHING: return "container.make";
        case ContainerKind::SQL: return "container.sql";
        case ContainerKind::APP: return "container.app";
        case ContainerKind::STORAGE: return "container.storage";
        default: return "container";
    }
}

struct Walker {
    Plan plan;

    void issue(Issue::Severity s, int line, const char* code, std::string msg) {
        plan.issues.push_back({s, line, code, std::move(msg)});
    }

    // قائمة عبارات تُنفَّذ بالتتابع: هنا فقط يُحكَم بتعارض easy_key/mask بين كيانين.
    void walkList(const std::vector<StmtPtr>& list, int parent, int depth) {
        struct Seen { std::string name; int line; };
        std::map<std::string, Seen> keys, masks;
        auto note = [&](const Entity& e) {
            if (!e.easyKey.empty()) {
                auto it = keys.find(e.easyKey);
                if (it == keys.end()) keys[e.easyKey] = {e.name, e.line};
                else if (it->second.name != e.name)
                    issue(Issue::Severity::Error, e.line, "CP001",
                          "easy_key \"" + e.easyKey + "\" is already used by '" + it->second.name + "' (line " +
                          std::to_string(it->second.line) + ") — this will fail at runtime (E0014)");
            }
            if (!e.mask.empty()) {
                auto it = masks.find(e.mask);
                if (it == masks.end()) masks[e.mask] = {e.name, e.line};
                else if (it->second.name != e.name)
                    issue(Issue::Severity::Warning, e.line, "CP002",
                          "mask \"" + e.mask + "\" is also used by '" + it->second.name + "' (line " +
                          std::to_string(it->second.line) + ") — the later one silently replaces the earlier");
            }
        };
        for (auto& st : list) walkStmt(st, parent, depth, note);
    }

    template <class Note>
    void walkStmt(const StmtPtr& st, int parent, int depth, Note& note) {
        if (!st) return;
        switch (st->stmtKind) {
            case StmtKind::ContainerStmt: {
                auto c = std::static_pointer_cast<ContainerStmt>(st);
                auto make = std::dynamic_pointer_cast<MakeStmt>(st);
                Entity e;
                e.type = make ? Entity::Type::Make : Entity::Type::Container;
                e.name = c->name; e.easyKey = c->easyKey; e.mask = c->mask; e.line = c->line;
                e.kind = make ? "make." + make->makeType : kindTag(c->kind);
                e.hasPolicy = c->hasPolicy || make != nullptr;
                e.parent = parent; e.depth = depth;
                // نفس فحوص التشغيل (interpreter: ContainerStmt) لكن مبكراً — لا تُنفَّذ أي عبارة هنا.
                try {
                    if (make) validateMakeUnit(*make);
                    else if (c->hasPolicy) validateContainerPolicy(*c);
                } catch (const std::exception& ex) {
                    issue(Issue::Severity::Error, c->line, "CP003",
                          std::string(make ? "invalid Make Unit: " : "invalid container policy: ") + ex.what());
                }
                note(e);
                int idx = (int)plan.entities.size();
                plan.entities.push_back(e);
                inspectBody(c->body, idx);
                walkList(c->body, idx, depth + 1);
                break;
            }
            case StmtKind::ContainerGroupStmt: {
                auto g = std::static_pointer_cast<ContainerGroupStmt>(st);
                Entity e; e.type = Entity::Type::Group; e.kind = "group"; e.name = g->name; e.easyKey = g->easyKey;
                e.mask = g->mask; e.line = g->line; e.parent = parent; e.depth = depth; e.hasPolicy = g->hasPolicy;
                if (g->hasPolicy) {
                    try { validateContainerGroupPolicy(*g); }
                    catch (const std::exception& ex) {
                        issue(Issue::Severity::Error, g->line, "CP003", std::string("invalid group policy: ") + ex.what());
                    }
                }
                note(e);
                int idx = (int)plan.entities.size();
                plan.entities.push_back(e);
                walkList(g->body, idx, depth + 1);
                break;
            }
            case StmtKind::VolumeStmt: {
                auto v = std::static_pointer_cast<VolumeStmt>(st);
                Entity e; e.type = Entity::Type::Volume; e.kind = "volume"; e.name = v->name; e.easyKey = v->easyKey;
                e.mask = v->mask; e.line = v->line; e.parent = parent; e.depth = depth;
                note(e);
                int idx = (int)plan.entities.size();
                plan.entities.push_back(e);
                walkList(v->body, idx, depth + 1);
                break;
            }
            case StmtKind::ProgramStmt:
                walkList(std::static_pointer_cast<ProgramStmt>(st)->body, parent, depth);
                break;
            case StmtKind::BlockStmt:
                walkList(std::static_pointer_cast<BlockStmt>(st)->statements, parent, depth);
                break;
            case StmtKind::IfStmt: {
                auto s = std::static_pointer_cast<IfStmt>(st);
                walkOne(s->thenBranch, parent, depth); walkOne(s->elseBranch, parent, depth);
                break;
            }
            case StmtKind::WhileStmt: walkOne(std::static_pointer_cast<WhileStmt>(st)->body, parent, depth); break;
            case StmtKind::ForStmt: walkOne(std::static_pointer_cast<ForStmt>(st)->body, parent, depth); break;
            case StmtKind::ForInStmt: walkOne(std::static_pointer_cast<ForInStmt>(st)->body, parent, depth); break;
            case StmtKind::FunctionStmt: {
                auto f = std::static_pointer_cast<FunctionStmt>(st);
                if (f->body) walkList(f->body->statements, parent, depth);
                break;
            }
            default: break;
        }
    }

    void walkOne(const StmtPtr& s, int parent, int depth) {
        if (!s) return;
        std::vector<StmtPtr> one{s};
        walkList(one, parent, depth);
    }

    // خُطّافات/حالة/slots المباشرة في جسم الحاوية (وداخل كتل if/block المتداخلة فيه، دون الحاويات الفرعية).
    void collect(const StmtPtr& st, Entity& e, std::map<std::string, int>& hookLines) {
        if (!st) return;
        switch (st->stmtKind) {
            case StmtKind::LifecycleHookStmt: {
                auto h = std::static_pointer_cast<LifecycleHookStmt>(st);
                auto it = hookLines.find(h->hook);
                if (it != hookLines.end())
                    issue(Issue::Severity::Warning, h->line, "CP005",
                          "lifecycle hook `on " + h->hook + "` is defined more than once in '" + e.name +
                          "' (first at line " + std::to_string(it->second) + ") — the last one wins");
                else hookLines[h->hook] = h->line;
                e.hooks.push_back(h->hook);
                break;
            }
            case StmtKind::StateDeclStmt: e.states.push_back(std::static_pointer_cast<StateDeclStmt>(st)->name); break;
            case StmtKind::SlotDeclStmt: e.slots.push_back(std::static_pointer_cast<SlotDeclStmt>(st)->name); break;
            case StmtKind::BlockStmt:
                for (auto& s : std::static_pointer_cast<BlockStmt>(st)->statements) collect(s, e, hookLines);
                break;
            case StmtKind::IfStmt: {
                auto s = std::static_pointer_cast<IfStmt>(st);
                collect(s->thenBranch, e, hookLines); collect(s->elseBranch, e, hookLines);
                break;
            }
            default: break;
        }
    }

    void inspectBody(const std::vector<StmtPtr>& body, int idx) {
        Entity e = plan.entities[idx];
        std::map<std::string, int> hookLines;
        for (auto& s : body) collect(s, e, hookLines);
        if (hookLines.count("update") && e.states.empty())
            issue(Issue::Severity::Warning, hookLines["update"], "CP004",
                  "`on update` in '" + e.name + "' never fires: the container declares no `state` field "
                  "(the hook runs only when a state field is assigned)");
        plan.entities[idx].hooks = e.hooks;
        plan.entities[idx].states = e.states;
        plan.entities[idx].slots = e.slots;
    }
};

std::string join(const std::vector<std::string>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + v[i];
    return s;
}

} // namespace

bool Plan::hasErrors() const {
    for (auto& i : issues) if (i.severity == Issue::Severity::Error) return true;
    return false;
}

std::string Plan::render() const {
    std::ostringstream o;
    o << "container plan: " << entities.size() << " entit" << (entities.size() == 1 ? "y" : "ies") << "\n";
    for (auto& e : entities) {
        o << std::string(2 + e.depth * 2, ' ') << "- " << (e.name.empty() ? "(unnamed)" : e.name) << " [" << e.kind
          << "] line " << e.line;
        if (!e.easyKey.empty()) o << " easy_key=" << e.easyKey;
        if (!e.mask.empty()) o << " mask=" << e.mask;
        if (e.hasPolicy) o << " policy";
        if (!e.hooks.empty()) o << " hooks: " << join(e.hooks);
        if (!e.states.empty()) o << " state: " << join(e.states);
        if (!e.slots.empty()) o << " slots: " << join(e.slots);
        o << "\n";
    }
    for (auto& i : issues)
        o << (i.severity == Issue::Severity::Error ? "error" : "warning") << "[" << i.code << "] line " << i.line
          << ": " << i.message << "\n";
    return o.str();
}

std::string Plan::notices() const {
    std::ostringstream o;
    for (auto& i : issues)
        o << "\xE2\x9A\xA0\xEF\xB8\x8F [container] line " << i.line << ": " << i.message << "\n";
    return o.str();
}

Plan process(const std::vector<StmtPtr>& program) {
    Walker w;
    w.walkList(program, -1, 0);
    return std::move(w.plan);
}

} // namespace rin::cproc
