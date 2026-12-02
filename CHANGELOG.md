# rinlib — سجل التغييرات

## 1.0.0 (2026-12-02) — الإصدار الرسمي الأول
حزمة تجمع **gc 2.1.0** · **libforge** · **rinbc**، مكتوبة بنواة Rin وتعمل بنتائج متطابقة على المضيف وآلة Bytecode (عدا `lib/gc_oop.rin` فللمضيف).

### جامع النفايات (gc)
- أنماط: marksweep · incremental · generational · refcount، مع تبديل أثناء التشغيل.
- تلقائي قياسي: إيقاع (pace/assist)، عتبات متكيّفة، جمع أثناء الخمول، قصّ تلقائي، حد ناعم وجمع طارئ، `policy: "auto"` لاختيار النمط وحده، `stress: true` لوضع التطوير.
- نطاقات مقابض (`gc_enter/gc_leave/gc_leaveWith`)، مراجع ضعيفة، مُنهِيات، ephemeron، نقل مع جدول تحويل.
- تحليل الكومة: histogram، snapshot/diff، path، retained، مقاييس التوقّف.
- حاويات مُدارة: box / array / map.
- `gc_fuzz` / `gc_fuzzWith`: فحص تفاضلي مقابل مرجع مستقل، مُتحقَّق منه باختبار الطفرات.
- `lib/gc_oop.rin`: واجهة أصناف كاملة (`Heap` / `Obj` / `Weak`).

### libforge / rinbc
- بناء حزم RLIB1، فحص، تحميل، اختبار، سجل.
- دوال مُصدَّرة حتى 8 معاملات · `lf_apiDiff` · `lf_suggestBump` (SemVer) · `lf_bench` (قياس بالتعليمات).

### ضمانات الإصدار
- `tools/release.sh` يفشل إن فشل أي اختبار (gc, gc2, gc_oop, gc_vm, libforge, libforge2).
- مجاميع SHA-256 في `dist/SHA256SUMS`.
