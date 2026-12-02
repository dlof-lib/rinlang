# rinlib 1.0.0

أول إصدار رسمي. المحتويات: `lib/gc.og.rin` (gc 2.1.0) · `lib/gc_oop.rin` · `lib/libforge.og.rin` · `lib/rinbc.og.rin` · `dist/gc-2.1.0.rlib`.

## التحقق قبل الاستعمال
```
RIN=rin sh tools/release.sh      # 6 اختبارات + بناء الحزمة + المجاميع
sha256sum -c dist/SHA256SUMS     # من داخل dist للحزمة، ومن الجذر لملفات lib
```

## الاستقرار
- واجهة `gc_*` الحالية مستقرة وفق SemVer: لا حذف ولا تغيير توقيع ضمن 1.x (`lf_suggestBump` يتحقّق من ذلك بين الإصدارات).
- الدوال التي تبدأ بـ `gc__` داخلية وغير مضمونة.
- الحدود المعروفة: ephemeron غير مدعوم في نمط refcount؛ `gc_oop.rin` للمضيف فقط.
