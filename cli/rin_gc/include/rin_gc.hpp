// rin_gc.hpp — جامع نفايات Rin بلغة C++17 (header-only)، مطابق دلاليًا لـ lib/gc.og.rin.
// الأنماط: Auto (تلقائي، الافتراضي) · MarkSweep · Incremental · Generational · RefCount (مؤجَّل + دورات).
// التلقائية: تشغيل الجمع تلقائيًا عند التخصيص، ضبط ذاتي (Auto)، تجذير RAII (Scope/Local)،
// وتشغيل المُنهِيات (std::function) تلقائيًا بعد كل جمع. غير آمن للخيوط: كومة واحدة لكل خيط.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>

namespace rin::gc {

using Handle = uint32_t;
constexpr Handle NIL = 0;

enum class Mode { Auto, MarkSweep, Incremental, Generational, RefCount };
enum class Phase { Idle, Mark, Sweep };

inline const char* modeName(Mode m) {
    switch (m) {
        case Mode::Auto: return "auto";
        case Mode::MarkSweep: return "marksweep";
        case Mode::Incremental: return "incremental";
        case Mode::Generational: return "generational";
        case Mode::RefCount: return "refcount";
    }
    return "?";
}

struct Options {
    Mode mode = Mode::Auto;
    bool autoCollect = true;      // الجمع التلقائي داخل alloc
    bool autoFinalize = true;     // تشغيل المُنهِيات تلقائيًا بعد الجمع
    size_t limit = 0;             // بايتات؛ 0 = بلا حدّ
    size_t threshold = 1024;
    double growth = 2.0;
    size_t stepWork = 16;
    size_t youngLimit = 256;
    int promoteAge = 2;
    size_t zctLimit = 64;
};

struct Stats {
    uint64_t collections = 0, major = 0, minor = 0, steps = 0, allocs = 0, freed = 0, freedBytes = 0,
             peakBytes = 0, promoted = 0, weakCleared = 0, finalized = 0, barriers = 0, oom = 0,
             maxPause = 0, lastPause = 0, rcFreed = 0, shrinks = 0, relocations = 0, errors = 0;
    size_t live = 0, bytes = 0, threshold = 0, slots = 0, freeSlots = 0, young = 0, remset = 0, finq = 0, zct = 0;
    uint64_t work = 0;
    Mode mode = Mode::Auto;
    Phase phase = Phase::Idle;
};

class Heap {
public:
    explicit Heap(const Options& o = Options()) : opt_(o), mode_(o.mode) {
        objs_.emplace_back(nullptr);
        threshold_ = o.threshold;
        growth_ = o.growth;
        promoteAge_ = o.promoteAge;
    }

    // ───────── التخصيص ─────────
    // يعيد NIL عند نفاد limit بعد جمع كامل
    Handle alloc(const std::string& tag, size_t nrefs, size_t size, int64_t data = 0) {
        if (opt_.autoCollect) autoTrigger(size);
        if (opt_.limit > 0 && bytes_ + size > opt_.limit) {
            collect();
            if (bytes_ + size > opt_.limit) {
                st_.oom++;
                lastError_ = "alloc: out of memory (limit=" + std::to_string(opt_.limit) + ")";
                return NIL;
            }
        }
        return place(tag, nrefs, size, data);
    }
    // تخصيص ثم دفع فوري إلى مكدّس الجذور (يمنع فقدان الكائن بين تخصيصين)
    Handle allocRooted(const std::string& tag, size_t nrefs, size_t size, int64_t data = 0) {
        Handle h = alloc(tag, nrefs, size, data);
        if (h != NIL) push(h);
        return h;
    }

    // ───────── الجذور والمكدّس والتثبيت ─────────
    bool root(const std::string& name, Handle h) {
        if (h == NIL) return unroot(name);
        if (!obj(h)) return err("root: bad handle");
        Handle old = NIL;
        auto it = roots_.find(name);
        if (it != roots_.end()) old = it->second;
        roots_[name] = h;
        rootEdge(h, old);
        return true;
    }
    bool unroot(const std::string& name) {
        auto it = roots_.find(name);
        if (it == roots_.end()) return false;
        Handle old = it->second;
        roots_.erase(it);
        rootEdge(NIL, old);
        return true;
    }
    Handle getRoot(const std::string& name) const {
        auto it = roots_.find(name);
        return it == roots_.end() ? NIL : it->second;
    }
    size_t push(Handle h) {
        if (!obj(h)) { err("push: bad handle"); return 0; }
        stack_.push_back(h);
        rootEdge(h, NIL);
        return stack_.size();
    }
    Handle pop() {
        if (stack_.empty()) return NIL;
        Handle h = stack_.back();
        stack_.pop_back();
        rootEdge(NIL, h);
        return h;
    }
    Handle top() const { return stack_.empty() ? NIL : stack_.back(); }
    size_t mark() const { return stack_.size(); }
    size_t release(size_t m) { size_t n = 0; while (stack_.size() > m) { pop(); n++; } return n; }
    bool pin(Handle h) {
        Obj* o = obj(h);
        if (!o) return err("pin: bad handle");
        o->pin++;
        pins_.insert(h);
        rootEdge(h, NIL);
        return true;
    }
    bool unpin(Handle h) {
        Obj* o = obj(h);
        if (!o) return err("unpin: bad handle");
        if (o->pin <= 0) return err("unpin: not pinned");
        o->pin--;
        if (o->pin == 0) pins_.erase(h);
        rootEdge(NIL, h);
        return true;
    }

    // RAII: يحرّر كل ما دُفع داخل النطاق عند الخروج (تجذير تلقائي)
    class Scope {
    public:
        explicit Scope(Heap& h) : h_(h), m_(h.mark()) {}
        ~Scope() { h_.release(m_); }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    private:
        Heap& h_;
        size_t m_;
    };
    // مقبض محلي مجذَّر طوال حياة المتغيّر
    class Local {
    public:
        Local(Heap& h, Handle v) : h_(h), v_(v) { if (v_ != NIL) h_.push(v_); }
        ~Local() { if (v_ != NIL) h_.removeFromStack(v_); }
        Local(const Local&) = delete;
        Local& operator=(const Local&) = delete;
        Handle get() const { return v_; }
        operator Handle() const { return v_; }
    private:
        Heap& h_;
        Handle v_;
    };

    // ───────── الحقول وحواجز الكتابة ─────────
    Handle get(Handle h, size_t i) {
        Obj* o = obj(h);
        if (!o || i >= o->refs.size()) { err("get: bad handle/index"); return NIL; }
        return o->refs[i];
    }
    bool set(Handle h, size_t i, Handle v) {
        Obj* o = obj(h);
        if (!o) return err("set: bad handle");
        if (i >= o->refs.size()) return err("set: index out of range");
        if (v != NIL && !obj(v)) return err("set: bad target");
        Handle old = o->refs[i];
        o->refs[i] = v;
        writeBarrier(h, o, v, old);
        return true;
    }
    int64_t append(Handle h, Handle v) {
        Obj* o = obj(h);
        if (!o) { err("append: bad handle"); return -1; }
        if (v != NIL && !obj(v)) { err("append: bad target"); return -1; }
        o->refs.push_back(v);
        writeBarrier(h, o, v, NIL);
        return (int64_t)o->refs.size() - 1;
    }
    int64_t len(Handle h) { Obj* o = obj(h); return o ? (int64_t)o->refs.size() : -1; }
    int64_t data(Handle h) { Obj* o = obj(h); return o ? o->data : 0; }
    bool setData(Handle h, int64_t d) { Obj* o = obj(h); if (!o) return err("setData: bad handle"); o->data = d; return true; }
    std::string tag(Handle h) { Obj* o = obj(h); return o ? o->tag : std::string(); }
    int gen(Handle h) { Obj* o = obj(h); return o ? o->gen : -1; }
    bool isAlive(Handle h) { return obj(h) != nullptr; }
    bool resize(Handle h, size_t newSize) {
        Obj* o = obj(h);
        if (!o) return err("resize: bad handle");
        bytes_ = bytes_ - o->size + newSize;
        if (isGen() && o->gen == 0) youngBytes_ = youngBytes_ - o->size + newSize;
        o->size = newSize;
        if (bytes_ > st_.peakBytes) st_.peakBytes = bytes_;
        return true;
    }

    // ───────── ضعيف ومُنهِي ─────────
    Handle weak(Handle target) {
        Handle w = place("weak", 0, 1, 0);
        Obj* o = obj(w);
        o->weak = true;
        if (target != NIL && obj(target)) { o->wt = target; weakOf_[target].push_back(w); }
        return w;
    }
    Handle weakGet(Handle w) {
        Obj* o = obj(w);
        if (!o || !o->weak || o->wt == NIL || !obj(o->wt)) return NIL;
        return o->wt;
    }
    // cb اختياري: يُستدعى تلقائيًا بعد الجمع (الكائن حيّ أثناء الاستدعاء)
    bool setFinalizer(Handle h, bool flag, std::function<void(Handle)> cb = nullptr) {
        Obj* o = obj(h);
        if (!o) return err("setFinalizer: bad handle");
        if (flag && !o->fin) finl_.push_back(h);
        o->fin = flag;
        if (flag && cb) finCb_[h] = std::move(cb); else finCb_.erase(h);
        return true;
    }
    // يسحب طابور الإنهاء (ينفّذ المُنهِيات المسجَّلة)؛ يعيد المقابض المسحوبة
    std::vector<Handle> takeFinalized() {
        std::vector<Handle> out;
        std::vector<Handle> q;
        q.swap(finq_);
        for (Handle h : q) {
            Obj* o = obj(h);
            if (!o) continue;
            out.push_back(h);
            auto it = finCb_.find(h);
            if (it != finCb_.end()) { auto cb = std::move(it->second); finCb_.erase(it); cb(h); }
            if (mode_ == Mode::RefCount) decRef(h);
        }
        st_.finalized += out.size();
        return out;
    }

    // ───────── الجمع ─────────
    // خطوة تزايدية؛ budget<0 = دورة كاملة. تعيد true عند اكتمال الدورة.
    bool step(long budget) {
        uint64_t w0 = work_;
        bool done = false, transitioned = false;
        st_.steps++;
        if (phase_ == Phase::Idle) begin();
        if (phase_ == Phase::Mark) {
            if (drain(budget)) { finishMark(); phase_ = Phase::Sweep; sweepPtr_ = 1; transitioned = true; }
        }
        if (phase_ == Phase::Sweep && (budget < 0 || !transitioned)) {
            if (sweepSome(budget)) { endCycle(); done = true; }
        }
        recordPause(w0);
        if (done) autoFinalize();
        return done;
    }
    size_t finish() { if (phase_ != Phase::Idle) step(-1); return count_; }
    size_t collect() {
        uint64_t w0 = work_;
        if (mode_ == Mode::RefCount) rcFlush();
        finish();
        step(-1);
        recordPause(w0);
        return count_;
    }
    size_t minor() {
        if (!isGen()) return collect();
        uint64_t w0 = work_;
        finish();
        minor_ = true;
        gray_.clear();
        markRoots();
        drain(-1);
        finishMark();
        std::vector<Handle> ny, promoted;
        size_t young0 = young_.size();
        for (Handle h : young_) {
            Obj* o = obj(h);
            if (!o) continue;
            if (o->col == 0) {
                freeObj(h, false);
            } else {
                o->col = 0;
                o->age++;
                if (o->age >= promoteAge_) {
                    o->gen = 1;
                    youngBytes_ -= o->size;
                    st_.promoted++;
                    promoted.push_back(h);
                } else ny.push_back(h);
            }
            work_++;
        }
        young_ = ny;
        if (mode_ == Mode::Auto && young0 > 0) {
            size_t surv = (ny.size() + promoted.size()) * 100 / young0;
            if (surv > 60) promoteAge_ = 1; else if (surv < 25) promoteAge_ = 2;
        }
        std::set<Handle> nr;
        for (Handle rk : remset_) { Obj* ro = obj(rk); if (ro && ro->gen == 1 && hasYoungRef(ro)) nr.insert(rk); }
        for (Handle ph : promoted) { Obj* po = obj(ph); if (po && hasYoungRef(po)) nr.insert(ph); }
        remset_ = nr;
        minor_ = false;
        st_.minor++;
        st_.collections++;
        recordPause(w0);
        autoFinalize();
        return count_;
    }
    // عدّ مراجع مؤجَّل: يحرّر ما انعدم عدّه مع الشلّال
    size_t rcFlush() {
        size_t freed = 0;
        std::vector<Handle> dead;
        for (Handle h : zct_) { Obj* o = obj(h); if (o && o->rc <= 0) dead.push_back(h); }
        zct_.clear();
        while (!dead.empty()) {
            Handle h = dead.back(); dead.pop_back();
            Obj* o = obj(h);
            if (!o || o->rc > 0) continue;
            if (o->fin) {
                o->fin = false; finq_.push_back(h); o->rc++;
                weakClear(h);
            } else {
                for (Handle r : o->refs) {
                    if (r == NIL) continue;
                    Obj* ro = obj(r);
                    if (ro) { ro->rc--; if (ro->rc <= 0) dead.push_back(r); }
                }
                freeObj(h, false);
                freed++;
            }
        }
        st_.rcFreed += freed;
        autoFinalize();
        return freed;
    }
    void recount() {
        for (size_t i = 1; i < objs_.size(); i++) if (objs_[i]) objs_[i]->rc = 0;
        for (size_t i = 1; i < objs_.size(); i++) if (objs_[i]) {
            for (Handle r : objs_[i]->refs) incRef(r);
            objs_[i]->rc += objs_[i]->pin;
        }
        for (auto& kv : roots_) incRef(kv.second);
        for (Handle h : stack_) incRef(h);
        for (Handle h : finq_) incRef(h);
        zct_.clear();
        for (size_t i = 1; i < objs_.size(); i++) if (objs_[i] && objs_[i]->rc <= 0) zct_.insert((Handle)i);
    }
    bool setMode(Mode m) {
        if (m == mode_) return true;
        finish();
        zct_.clear();
        mode_ = m;
        int g = (m == Mode::Generational || m == Mode::Auto) ? 1 : 0;
        for (size_t i = 1; i < objs_.size(); i++) if (objs_[i]) { objs_[i]->gen = g; objs_[i]->age = 0; }
        young_.clear(); youngBytes_ = 0; remset_.clear();
        if (m == Mode::RefCount) recount();
        return true;
    }

    // ───────── الضغط ─────────
    size_t shrink() {
        finish();
        size_t before = objs_.size();
        while (objs_.size() > 1 && !objs_.back()) objs_.pop_back();
        freeList_.clear();
        for (size_t i = objs_.size(); i-- > 1;) if (!objs_[i]) freeList_.push_back((Handle)i);
        st_.shrinks++;
        return before - objs_.size();
    }
    // ضغط منزلق بنقل حقيقي؛ يعيد fwd (fwd[قديم] = جديد أو NIL). المثبَّتة لا تتحرّك.
    std::vector<Handle> relocate() {
        collect();
        size_t n = objs_.size();
        std::vector<Handle> fwd(n, NIL);
        std::vector<std::unique_ptr<Obj>> nobjs(n);
        for (size_t i = 1; i < n; i++) if (objs_[i] && objs_[i]->pin > 0) { fwd[i] = (Handle)i; nobjs[i] = std::move(objs_[i]); }
        size_t t = 1;
        for (size_t i = 1; i < n; i++) if (objs_[i] && objs_[i]->pin == 0) {
            while (nobjs[t]) t++;
            nobjs[t] = std::move(objs_[i]);
            fwd[i] = (Handle)t;
        }
        auto F = [&](Handle h) -> Handle { return h < fwd.size() ? fwd[h] : NIL; };
        for (size_t i = 1; i < n; i++) if (nobjs[i]) {
            for (auto& r : nobjs[i]->refs) if (r != NIL) r = F(r);
            if (nobjs[i]->wt != NIL) nobjs[i]->wt = F(nobjs[i]->wt);
        }
        objs_ = std::move(nobjs);
        for (auto& kv : roots_) kv.second = F(kv.second);
        for (auto it = roots_.begin(); it != roots_.end();) it = it->second == NIL ? roots_.erase(it) : std::next(it);
        remapVec(stack_, F); remapVec(finq_, F); remapVec(finl_, F);
        remapSet(pins_, F); remapSet(zct_, F);
        std::map<Handle, std::vector<Handle>> nw;
        for (auto& kv : weakOf_) { Handle t2 = F(kv.first); if (t2 != NIL) { std::vector<Handle> v = kv.second; remapVec(v, F); nw[t2] = v; } }
        weakOf_ = nw;
        std::map<Handle, std::function<void(Handle)>> ncb;
        for (auto& kv : finCb_) { Handle k = F(kv.first); if (k != NIL) ncb[k] = kv.second; }
        finCb_ = ncb;
        rebuildGen();
        st_.relocations++;
        shrink();
        return fwd;
    }
    static Handle fwdOf(const std::vector<Handle>& fwd, Handle h) { return h < fwd.size() ? fwd[h] : NIL; }

    // ───────── استعلام وتشخيص ─────────
    size_t count() const { return count_; }
    size_t bytes() const { return bytes_; }
    Phase phase() const { return phase_; }
    Mode mode() const { return mode_; }
    const std::string& lastError() const { return lastError_; }
    Stats stats() const {
        Stats s = st_;
        s.live = count_; s.bytes = bytes_; s.threshold = threshold_; s.slots = objs_.size() - 1;
        s.freeSlots = freeList_.size(); s.work = work_; s.mode = mode_; s.phase = phase_;
        s.young = young_.size(); s.remset = remset_.size(); s.finq = finq_.size(); s.zct = zct_.size();
        return s;
    }
    std::vector<Handle> reachable() {
        std::set<Handle> seen;
        std::vector<Handle> work = rootHandles();
        while (!work.empty()) {
            Handle h = work.back(); work.pop_back();
            if (seen.count(h)) continue;
            Obj* o = obj(h);
            if (!o) continue;
            seen.insert(h);
            for (Handle r : o->refs) if (r != NIL) work.push_back(r);
        }
        return std::vector<Handle>(seen.begin(), seen.end());
    }
    std::vector<Handle> liveHandles() const {
        std::vector<Handle> out;
        for (size_t i = 1; i < objs_.size(); i++) if (objs_[i]) out.push_back((Handle)i);
        return out;
    }
    std::string report() const {
        Stats s = stats();
        std::ostringstream o;
        o << "gc(c++) mode=" << modeName(s.mode) << " live=" << s.live << " bytes=" << s.bytes << " peak=" << s.peakBytes
          << " threshold=" << s.threshold << "\nallocs=" << s.allocs << " freed=" << s.freed << " cycles=" << s.collections
          << " (major " << s.major << ", minor " << s.minor << ", steps " << s.steps << ") promoted=" << s.promoted
          << " barriers=" << s.barriers << " maxPause=" << s.maxPause << " oom=" << s.oom << " errors=" << s.errors;
        return o.str();
    }
    // فحص سلامة الكومة؛ فارغ = سليمة
    std::vector<std::string> verify() {
        std::vector<std::string> errs;
        std::set<Handle> seenFree;
        for (Handle f : freeList_) {
            if (f < 1 || f >= objs_.size()) errs.push_back("free out of range: " + std::to_string(f));
            else {
                if (objs_[f]) errs.push_back("free slot occupied: " + std::to_string(f));
                if (!seenFree.insert(f).second) errs.push_back("free slot duplicated: " + std::to_string(f));
            }
        }
        size_t sumBytes = 0, live = 0, youngSum = 0, youngN = 0;
        for (size_t i = 1; i < objs_.size(); i++) {
            Obj* o = objs_[i].get();
            if (!o) { if (!seenFree.count((Handle)i)) errs.push_back("empty slot not in free list: " + std::to_string(i)); continue; }
            live++; sumBytes += o->size;
            if (phase_ == Phase::Idle && o->col != 0) errs.push_back("non-zero color at idle: #" + std::to_string(i));
            bool doomed = phase_ == Phase::Sweep && i >= sweepPtr_ && o->col == 0;
            if (!doomed) for (Handle r : o->refs) if (r != NIL && !obj(r)) errs.push_back("dangling #" + std::to_string(i) + " -> " + std::to_string(r));
            if (o->pin > 0 && !pins_.count((Handle)i)) errs.push_back("pinned not registered: #" + std::to_string(i));
            if (o->weak && o->wt != NIL) {
                if (!obj(o->wt)) errs.push_back("dangling weak: #" + std::to_string(i));
                else if (!weakOf_.count(o->wt)) errs.push_back("weak not registered: #" + std::to_string(i));
            }
            if (isGen()) {
                if (o->gen == 0) { youngSum += o->size; youngN++; }
                else if (!doomed && hasYoungRef(o) && !remset_.count((Handle)i)) errs.push_back("old->young edge missing from remset: #" + std::to_string(i));
            }
        }
        if (live != count_) errs.push_back("count mismatch");
        if (sumBytes != bytes_) errs.push_back("bytes mismatch");
        for (Handle rh : rootHandles()) if (!obj(rh)) errs.push_back("dangling root: " + std::to_string(rh));
        if (isGen() && phase_ == Phase::Idle) {
            if (youngSum != youngBytes_) errs.push_back("youngBytes mismatch");
            if (youngN != young_.size()) errs.push_back("young list mismatch");
        }
        if (mode_ == Mode::RefCount) {
            std::map<Handle, int> want;
            for (size_t i = 1; i < objs_.size(); i++) if (objs_[i]) want[(Handle)i] = objs_[i]->pin;
            for (size_t i = 1; i < objs_.size(); i++) if (objs_[i]) for (Handle r : objs_[i]->refs) if (want.count(r)) want[r]++;
            for (Handle rr : rootHandles()) if (want.count(rr)) want[rr]++;
            for (Handle pk : pins_) if (want.count(pk)) want[pk]--;
            for (size_t i = 1; i < objs_.size(); i++) if (objs_[i] && objs_[i]->rc != want[(Handle)i])
                errs.push_back("bad rc #" + std::to_string(i));
        }
        return errs;
    }

private:
    struct Obj {
        uint64_t id = 0;
        std::string tag;
        int64_t data = 0;
        std::vector<Handle> refs;
        size_t size = 0;
        uint8_t col = 0, gen = 0;
        int age = 0, pin = 0, rc = 0;
        bool fin = false, weak = false;
        Handle wt = NIL;
    };

    Options opt_;
    Mode mode_;
    Phase phase_ = Phase::Idle;
    std::vector<std::unique_ptr<Obj>> objs_;
    std::vector<Handle> freeList_, stack_, gray_, young_, finl_, finq_;
    std::map<std::string, Handle> roots_;
    std::set<Handle> pins_, remset_, zct_;
    std::map<Handle, std::vector<Handle>> weakOf_;
    std::map<Handle, std::function<void(Handle)>> finCb_;
    size_t bytes_ = 0, count_ = 0, youngBytes_ = 0, sweepPtr_ = 1, threshold_ = 1024;
    uint64_t nextId_ = 1, work_ = 0;
    double growth_ = 2.0;
    int promoteAge_ = 2;
    bool minor_ = false, inFin_ = false;
    Stats st_;
    std::string lastError_;

    bool isGen() const { return mode_ == Mode::Generational || mode_ == Mode::Auto; }
    bool err(const char* m) { st_.errors++; lastError_ = m; return false; }
    Obj* obj(Handle h) const { return (h < 1 || h >= objs_.size()) ? nullptr : objs_[h].get(); }
    void recordPause(uint64_t w0) {
        uint64_t d = work_ - w0;
        st_.lastPause = d;
        if (d > st_.maxPause) st_.maxPause = d;
    }
    void removeFromStack(Handle h) {
        for (size_t i = stack_.size(); i-- > 0;) if (stack_[i] == h) { stack_.erase(stack_.begin() + i); rootEdge(NIL, h); return; }
    }
    void incRef(Handle h) { Obj* o = obj(h); if (o) o->rc++; }
    void decRef(Handle h) { Obj* o = obj(h); if (o) { o->rc--; if (o->rc <= 0) zct_.insert(h); } }
    void rootEdge(Handle nw, Handle old) {
        if (nw != NIL) {
            if (phase_ == Phase::Mark) shade(nw);
            if (mode_ == Mode::RefCount) incRef(nw);
        }
        if (old != NIL && mode_ == Mode::RefCount) decRef(old);
    }
    void writeBarrier(Handle h, Obj* o, Handle v, Handle old) {
        if (v != NIL) {
            if (phase_ == Phase::Mark && shade(v)) st_.barriers++;
            if (isGen() && o->gen == 1) { Obj* vo = obj(v); if (vo && vo->gen == 0) remset_.insert(h); }
        }
        if (mode_ == Mode::RefCount) {
            if (v != NIL) incRef(v);
            if (old != NIL) decRef(old);
        }
    }
    uint8_t allocColor(size_t h) const {
        if (phase_ == Phase::Mark) return 2;
        if (phase_ == Phase::Sweep && h >= sweepPtr_) return 2;
        return 0;
    }
    Handle place(const std::string& tag, size_t nrefs, size_t size, int64_t data) {
        Handle h;
        if (!freeList_.empty()) { h = freeList_.back(); freeList_.pop_back(); }
        else { h = (Handle)objs_.size(); objs_.emplace_back(nullptr); }
        auto o = std::make_unique<Obj>();
        o->id = nextId_++; o->tag = tag; o->data = data; o->refs.assign(nrefs, NIL); o->size = size; o->col = allocColor(h);
        objs_[h] = std::move(o);
        bytes_ += size; count_++;
        if (bytes_ > st_.peakBytes) st_.peakBytes = bytes_;
        st_.allocs++;
        if (isGen()) { young_.push_back(h); youngBytes_ += size; }
        if (mode_ == Mode::RefCount) zct_.insert(h);
        return h;
    }
    void autoTrigger(size_t size) {
        switch (mode_) {
            case Mode::MarkSweep:
                if (bytes_ + size > threshold_) collect();
                break;
            case Mode::Incremental:
                if (phase_ != Phase::Idle) step((long)opt_.stepWork);
                else if (bytes_ + size > threshold_) step((long)opt_.stepWork);
                break;
            case Mode::Generational:
                if (youngBytes_ + size > opt_.youngLimit) minor();
                if (bytes_ + size > threshold_) collect();
                break;
            case Mode::Auto:
                if (phase_ != Phase::Idle) step((long)opt_.stepWork);
                else {
                    if (youngBytes_ + size > opt_.youngLimit) minor();
                    if (bytes_ + size > threshold_) step((long)opt_.stepWork);
                }
                break;
            case Mode::RefCount:
                if (zct_.size() > opt_.zctLimit) rcFlush();
                if (bytes_ + size > threshold_) collect();
                break;
        }
    }
    bool shade(Handle h) {
        Obj* o = obj(h);
        if (!o || o->col != 0) return false;
        if (minor_ && o->gen == 1) return false;
        o->col = 1;
        gray_.push_back(h);
        return true;
    }
    bool drain(long budget) {
        long used = 0;
        while (!gray_.empty() && (budget < 0 || used < budget)) {
            Handle h = gray_.back(); gray_.pop_back();
            Obj* o = obj(h);
            if (!o) continue;
            o->col = 2;
            for (Handle r : o->refs) shade(r);
            used += 1 + (long)o->refs.size();
        }
        work_ += (uint64_t)used;
        return gray_.empty();
    }
    void markRoots() {
        for (auto& kv : roots_) shade(kv.second);
        for (Handle h : stack_) shade(h);
        for (Handle h : pins_) shade(h);
        for (Handle h : finq_) shade(h);
        if (minor_) for (Handle hk : remset_) { Obj* ho = obj(hk); if (ho) for (Handle r : ho->refs) shade(r); }
    }
    void weakClear(Handle target) {
        auto it = weakOf_.find(target);
        if (it == weakOf_.end()) return;
        for (Handle w : it->second) { Obj* wo = obj(w); if (wo) { wo->wt = NIL; st_.weakCleared++; } }
        weakOf_.erase(it);
    }
    void weakDetach(Handle w, Obj* o) {
        if (o->wt == NIL) return;
        auto it = weakOf_.find(o->wt);
        if (it == weakOf_.end()) return;
        auto& v = it->second;
        v.erase(std::remove(v.begin(), v.end(), w), v.end());
        if (v.empty()) weakOf_.erase(it);
        o->wt = NIL;
    }
    void finishMark() {
        bool mn = minor_;
        std::vector<Handle> keys;
        for (auto& kv : weakOf_) keys.push_back(kv.first);
        for (Handle k : keys) {
            Obj* to = obj(k);
            if (!to) weakClear(k);
            else if (to->col == 0 && (!mn || to->gen == 0)) weakClear(k);
        }
        std::vector<Handle> nl;
        for (Handle h : finl_) {
            Obj* o = obj(h);
            if (o && o->fin) {
                if (o->col == 0 && (!mn || o->gen == 0)) {
                    o->fin = false;
                    finq_.push_back(h);
                    if (mode_ == Mode::RefCount) o->rc++;
                    shade(h);
                } else nl.push_back(h);
            }
        }
        finl_ = nl;
        drain(-1);
    }
    void freeObj(Handle h, bool decChildren) {
        Obj* o = obj(h);
        if (!o) return;
        if (decChildren) for (Handle r : o->refs) { Obj* ro = obj(r); if (ro) ro->rc--; }
        if (mode_ == Mode::RefCount) zct_.erase(h);
        if (o->weak) weakDetach(h, o);
        weakClear(h);
        pins_.erase(h);
        remset_.erase(h);
        finCb_.erase(h);
        if (isGen() && o->gen == 0) youngBytes_ -= o->size;
        bytes_ -= o->size;
        count_--;
        st_.freed++;
        st_.freedBytes += o->size;
        work_++;
        objs_[h].reset();
        freeList_.push_back(h);
    }
    bool sweepSome(long budget) {
        long used = 0;
        size_t p = sweepPtr_;
        bool rcm = mode_ == Mode::RefCount;
        while (p < objs_.size() && (budget < 0 || used < budget)) {
            Obj* o = objs_[p].get();
            if (o) { if (o->col == 0) freeObj((Handle)p, rcm); else o->col = 0; }
            used++; p++;
        }
        sweepPtr_ = p;
        work_ += (uint64_t)used;
        return p >= objs_.size();
    }
    bool hasYoungRef(const Obj* o) const {
        for (Handle r : o->refs) { if (r == NIL) continue; Obj* t = obj(r); if (t && t->gen == 0) return true; }
        return false;
    }
    void rebuildGen() {
        young_.clear(); youngBytes_ = 0; remset_.clear();
        for (size_t h = 1; h < objs_.size(); h++) {
            Obj* o = objs_[h].get();
            if (!o) continue;
            if (o->gen == 0) { young_.push_back((Handle)h); youngBytes_ += o->size; }
            else if (hasYoungRef(o)) remset_.insert((Handle)h);
        }
    }
    void begin() { phase_ = Phase::Mark; minor_ = false; gray_.clear(); markRoots(); }
    void endCycle() {
        phase_ = Phase::Idle;
        sweepPtr_ = 1;
        st_.collections++;
        st_.major++;
        if (isGen()) rebuildGen();
        if (mode_ == Mode::Auto) growth_ = (bytes_ * 100 > threshold_ * 60) ? 3.0 : 2.0;
        double g = mode_ == Mode::Auto ? growth_ : opt_.growth;
        if (g < 1.1) g = 1.1;
        threshold_ = std::max(opt_.threshold, (size_t)(double(bytes_) * g));
    }
    void autoFinalize() {
        if (!opt_.autoFinalize || inFin_ || finq_.empty()) return;
        inFin_ = true;
        while (!finq_.empty()) takeFinalized();
        inFin_ = false;
    }
    std::vector<Handle> rootHandles() const {
        std::vector<Handle> out;
        for (auto& kv : roots_) out.push_back(kv.second);
        for (Handle h : stack_) out.push_back(h);
        for (Handle h : pins_) out.push_back(h);
        for (Handle h : finq_) out.push_back(h);
        return out;
    }
    template <class F> static void remapVec(std::vector<Handle>& v, F f) {
        std::vector<Handle> o;
        for (Handle h : v) { Handle y = f(h); if (y != NIL) o.push_back(y); }
        v = o;
    }
    template <class F> static void remapSet(std::set<Handle>& s, F f) {
        std::set<Handle> o;
        for (Handle h : s) { Handle y = f(h); if (y != NIL) o.insert(y); }
        s = o;
    }
};

// ───────── اختبار ذاتي مطابق لـ gc_selftest في Rin (نفس المولّد والعمليات) ─────────
struct SelfTest { int bad = 0; size_t live = 0; uint64_t allocs = 0, freed = 0, collections = 0, bytes = 0; };

inline SelfTest selftest(Mode mode, int steps, uint64_t seed) {
    uint64_t st = seed < 1 ? 1 : seed;
    auto rnd = [&](uint64_t n) { st = (st * 16807) % 2147483647ULL; return st % n; };
    Options o; o.mode = mode; o.threshold = 120; o.youngLimit = 40; o.stepWork = 6; o.zctLimit = 8; o.promoteAge = 2;
    Heap X(o);
    int bad = 0;
    for (int n = 0; n < steps; n++) {
        uint64_t r = rnd(10);
        if (r < 4) {
            size_t sz = 4 + (size_t)rnd(9);
            Handle h = X.allocRooted("n", 3, sz, n);
            X.root("r" + std::to_string(rnd(5)), h);
            X.pop();
        } else if (r < 7) {
            auto live = X.reachable();
            if (live.size() > 1) {
                Handle a = live[rnd(live.size())];
                Handle b = live[rnd(live.size())];
                X.set(a, (size_t)rnd(3), b);
            }
        } else if (r < 8) {
            X.unroot("r" + std::to_string(rnd(5)));
        } else if (r < 9) {
            if (mode == Mode::Incremental) X.step(6);
            else if (mode == Mode::Generational) X.minor();
            else if (mode == Mode::Auto) { if (X.phase() == Phase::Idle) X.minor(); else X.step(6); }
            else if (mode == Mode::RefCount) X.rcFlush();
            else X.collect();
        } else {
            X.collect();
            if (X.reachable() != X.liveHandles()) bad++;
        }
        if (!X.verify().empty()) bad++;
    }
    X.collect();
    if (X.reachable() != X.liveHandles()) bad++;
    Stats s = X.stats();
    SelfTest t; t.bad = bad; t.live = s.live; t.allocs = s.allocs; t.freed = s.freed; t.collections = s.collections; t.bytes = s.bytes;
    return t;
}

} // namespace rin::gc
