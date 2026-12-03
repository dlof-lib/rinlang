// اختبار rin_gc.hpp: سيناريوهات أساسية + اختبار ذاتي لكل نمط (مطابق لـ gc_selftest في Rin)
#include "../include/rin_gc.hpp"
#include <cstdio>
#include <cstdlib>
using namespace rin::gc;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main() {
    { // دورة غير واصلة + RAII
        Options o; o.mode = Mode::MarkSweep; o.autoCollect = false;
        Heap H(o);
        Handle a = H.alloc("n", 2, 10), b = H.alloc("n", 2, 10), c = H.alloc("n", 2, 10), d = H.alloc("n", 2, 10);
        H.set(a, 0, b); H.set(b, 0, c); H.set(c, 0, b);
        H.root("main", a);
        CHECK(H.count() == 4);
        H.collect();
        CHECK(H.count() == 3 && !H.isAlive(d));
        H.set(a, 0, NIL);
        H.collect();
        CHECK(H.count() == 1);
        {
            Heap::Scope sc(H);
            Heap::Local t(H, H.alloc("tmp", 0, 5));
            H.collect();
            CHECK(H.isAlive(t));
        }
        H.collect();
        CHECK(H.count() == 1);
        CHECK(H.verify().empty());
    }
    { // ضعيف + مُنهٍ تلقائي بدالة
        Options o; o.mode = Mode::MarkSweep; o.autoCollect = false;
        Heap H(o);
        Handle s = H.alloc("s", 0, 4), w = H.alloc("w", 0, 4);
        H.root("s", s);
        Handle w1 = H.weak(s), w2 = H.weak(w);
        H.root("w1", w1); H.root("w2", w2);
        int called = 0;
        Handle fz = H.alloc("fin", 1, 4), kid = H.alloc("kid", 0, 4);
        H.set(fz, 0, kid);
        H.setFinalizer(fz, true, [&](Handle h) { called++; CHECK(H.isAlive(h)); });
        H.collect();
        CHECK(H.weakGet(w1) == s);
        CHECK(H.weakGet(w2) == NIL);
        CHECK(called == 1);
        CHECK(H.isAlive(kid));
        H.collect();
        CHECK(!H.isAlive(fz));
        CHECK(H.verify().empty());
    }
    { // جيلي: ترقية + مجموعة استذكار
        Options o; o.mode = Mode::Generational; o.autoCollect = false;
        Heap H(o);
        Handle a = H.alloc("old", 1, 8);
        H.root("a", a);
        H.minor(); H.minor();
        CHECK(H.gen(a) == 1);
        Handle b = H.alloc("young", 0, 8);
        H.set(a, 0, b);
        CHECK(H.stats().remset == 1);
        H.minor();
        CHECK(H.isAlive(b));
        H.minor();
        CHECK(H.gen(b) == 1);
        H.set(a, 0, NIL);
        H.collect();
        CHECK(H.count() == 1);
        CHECK(H.verify().empty());
    }
    { // عدّ مراجع + دورة
        Options o; o.mode = Mode::RefCount; o.autoCollect = false;
        Heap H(o);
        Handle a = H.alloc("n", 1, 4), b = H.alloc("n", 1, 4), c = H.alloc("n", 1, 4);
        H.root("x", a);
        H.set(a, 0, b); H.set(b, 0, c); H.set(c, 0, b);
        H.rcFlush();
        CHECK(H.count() == 3);
        H.set(a, 0, NIL);
        CHECK(H.rcFlush() == 0);
        CHECK(H.count() == 3);
        H.collect();
        CHECK(H.count() == 1);
        CHECK(H.verify().empty());
    }
    { // تزايدي: الحاجز
        Options o; o.mode = Mode::Incremental; o.autoCollect = false;
        Heap H(o);
        Handle ia = H.alloc("n", 1, 1), ib = H.alloc("n", 1, 1), ic = H.alloc("n", 0, 1);
        H.root("keep", ib); H.root("r", ia);
        H.set(ib, 0, ic);
        H.step(1);
        CHECK(H.phase() == Phase::Mark);
        H.set(ia, 0, ic);
        H.set(ib, 0, NIL);
        H.finish();
        CHECK(H.isAlive(ic));
        CHECK(H.stats().barriers == 1);
        CHECK(H.verify().empty());
    }
    { // relocate + pin
        Options o; o.mode = Mode::MarkSweep; o.autoCollect = false;
        Heap H(o);
        std::vector<Handle> v;
        for (int i = 0; i < 10; i++) v.push_back(H.alloc("n", 1, 3, i));
        H.root("head", v[9]);
        H.set(v[9], 0, v[6]); H.set(v[6], 0, v[3]);
        H.pin(v[3]);
        auto fwd = H.relocate();
        CHECK(H.count() == 3);
        CHECK(Heap::fwdOf(fwd, v[3]) == v[3]);
        Handle nh = H.getRoot("head");
        CHECK(nh == Heap::fwdOf(fwd, v[9]));
        CHECK(H.data(nh) == 9 && H.data(H.get(nh, 0)) == 6 && H.data(H.get(H.get(nh, 0), 0)) == 3);
        CHECK(H.verify().empty());
    }
    { // حدّ الذاكرة + أخطاء لا ترمي
        Options o; o.mode = Mode::MarkSweep; o.limit = 50; o.threshold = 1000;
        Heap H(o);
        H.allocRooted("big", 0, 30);
        CHECK(H.alloc("big", 0, 30) == NIL);
        CHECK(H.stats().oom == 1);
        CHECK(!H.set(99, 0, NIL));
        CHECK(H.stats().errors == 1);
    }
    // اختبار ذاتي لكل نمط؛ يُطبَع للمقارنة مع Rin
    const Mode modes[] = {Mode::Auto, Mode::MarkSweep, Mode::Incremental, Mode::Generational, Mode::RefCount};
    for (Mode m : modes) {
        SelfTest t = selftest(m, 120, 42);
        std::printf("selftest-%s: %d live=%zu allocs=%llu freed=%llu\n", modeName(m), t.bad, t.live,
                    (unsigned long long)t.allocs, (unsigned long long)t.freed);
        CHECK(t.bad == 0);
    }
    // بذور كثيرة وخطوات أطول
    int total = 0;
    for (Mode m : modes) for (uint64_t sd = 1; sd <= 40; sd++) total += selftest(m, 600, sd * 101 + 7).bad;
    std::printf("seeds-total-bad: %d\n", total);
    CHECK(total == 0);
    // تلقائي: تخصيص كثيف بلا استدعاء جمع يدوي يبقى الحجم محدودًا
    for (Mode m : modes) {
        Options o; o.mode = m; o.threshold = 512; o.youngLimit = 128;
        Heap H(o);
        H.root("keep", H.alloc("keep", 0, 8));
        for (int i = 0; i < 20000; i++) { Heap::Scope sc(H); Handle t = H.allocRooted("tmp", 2, 16); (void)t; }
        H.collect();
        std::printf("auto-%s: live=%zu peak=%llu\n", modeName(m), H.count(), (unsigned long long)H.stats().peakBytes);
        CHECK(H.count() == 1);
        CHECK(H.stats().peakBytes < 4096);
        CHECK(H.verify().empty());
    }
    std::printf(fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
