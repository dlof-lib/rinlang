# rin_gc — جامع نفايات Rin بلغة C++17

ملف واحد: `include/rin_gc.hpp` (header-only، مطابق دلاليًا لـ `lib/gc.og.rin`). الأنماط: **Auto** (الافتراضي) · MarkSweep · Incremental · Generational · RefCount.

```cpp
#include "rin_gc.hpp"
using namespace rin::gc;

Heap H;                                   // Mode::Auto: جمع تلقائي عند التخصيص
Handle a = H.alloc("node", 2, 16);        // NIL عند نفاد limit
{
    Heap::Scope scope(H);                 // RAII: يحرّر التجذير عند الخروج
    Heap::Local tmp(H, H.alloc("tmp", 0, 8));
    H.set(a, 0, tmp);                     // حاجز كتابة تلقائي
}
H.root("main", a);
H.setFinalizer(a, true, [](Handle h) { /* يُستدعى تلقائيًا بعد الجمع */ });
```

## التلقائية
- **الجمع**: داخل `alloc` حسب النمط (عتبة بايتات، جيل شاب، خطوات تزايدية، قائمة أصفار).
- **Auto**: جيلي بجمع رئيسي تزايدي (توقّفات قصيرة)، ويضبط ذاتيًا `promoteAge` من نسبة النجاة بعد كل جمع شاب، ومعامل نموّ العتبة من امتلاء الكومة.
- **التجذير**: `Scope` و`Local` (RAII) أو `allocRooted`.
- **المُنهِيات**: `std::function` تُشغَّل بعد كل جمع (`Options::autoFinalize`)، والكائن حيّ أثناء الاستدعاء.
- باقي الواجهة كما في Rin: `root/unroot/push/pop/pin`، `get/set/append`، `weak/weakGet`، `step/finish/collect/minor/rcFlush`، `shrink/relocate` (مع `fwdOf`)، `stats/report/verify/reachable`.

## البناء والاختبار
```
make -C cli/rin_gc test      # g++ -std=c++17 مع ASan/UBSan
```
`selftest(mode, steps, seed)` يطابق `gc_selftest` في Rin (المولّد وتسلسل العمليات نفسهما): في Auto وMarkSweep وIncremental وGenerational تتطابق الأرقام مع Rin؛ RefCount تختلف أرقام التشغيل لأن ترتيب قائمة الأصفار مختلف، والصحة (`bad == 0`) متحقَّقة في كليهما. غير آمن للخيوط.
