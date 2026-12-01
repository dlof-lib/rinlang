# RinMIR — التمثيل الوسيط المتوسط (Mid-level IR)

طبقة تمثيل وسيط **متكاملة** بين شجرة النحو (AST) ومحركات التنفيذ:

```
المصدر (.rin)
    ↓ Lexer / Parser
AST
    ↓ rin_mir_builder
RinMIR  (ثلاثي العناوين، كتل أساسية)
    ↓ rin_mir_opt::runAll   ← حزمة M1
RinMIR محسَّن
    ├─→ (لاحقاً) خافض → RinVM
    ├─→ (لاحقاً) خافض → RinFast
    ├─→ (لاحقاً) خافض → C / rinc
    └─→ dump نصي / RinStudio
```

مرجع التحسينات التفصيلي: **[mir-opts.md](mir-opts.md)**.

---

## الملفات

| ملف | دور |
|-----|-----|
| `app/src/main/cpp/rin_mir.h` | بنى IR، Operand، Block، Unit، واجهة البناء والتحسين |
| `app/src/main/cpp/rin_mir_builder.cpp` | AST → MIR، طباعة، `dumpMirFromSource*` |
| `app/src/main/cpp/rin_mir_opt.cpp` | حزمة M1: طيّ، جبر، نشر، load-forward، قفزات، DCE |
| `app/src/main/cpp/rin_mir_jni.cpp` | JNI لـ RinStudio |
| `app/src/main/cpp/CMakeLists.txt` | يضم الملفات الثلاثة أعلاه في `rinengine` |
| `RinEngine.kt` | `dumpMir(source, optimize)` |
| `docs/mir.md` | هذا الملف |
| `docs/mir-opts.md` | مرجع التمريرات |

---

## الشكل

- **خانات مؤقتة** `T0..Tn` و**أسماء مصدر** `%x`
- تعليمات ثلاثية العناوين: `dst = op src1, src2`
- **كتل أساسية** مع قفزات فقط في النهاية: `br` / `jmp` / `ret`
- أنواع خفيفة اختيارية: `nil | bool | num | str | any`

### أصناف التعليمات

| الصنف | أمثلة |
|--------|--------|
| ثوابت / نقل | `const`, `move` |
| حساب | `add sub mul div mod neg` |
| مقارنة / منطق | `cmp.*` `and or not` |
| ذاكرة | `load store index.* field.*` |
| نداءات | `call callval native ns.call` |
| تحكم | `br jmp ret ret.void` |
| حاويات | `container.begin/end/body` |
| تفويض | `exec.stmt` (عبارات تصريحية كبيرة) |

---

## البناء من AST

يغطّي النواة الإجرائية:

- literals، متغيرات، إسناد، حساب، مقارنة، منطق قصير الدائرة
- `if` / `while` / `for` مع `break`/`continue` عبر مكدّس حلقات
- `print` → `native "print"`
- استدعاءات، method call، arrays، index set
- دوال → `MirFunction` مستقلة
- `@container` وغيرها → `container.*` أو `exec.stmt`

---

## التحسينات (M1) — ملخص

تفاصيل كاملة في [mir-opts.md](mir-opts.md):

1. Constant folding (حساب، مقارنة، منطق، concat)
2. Algebraic simplification (`+0`, `*1`, `*0`, …)
3. Copy / const propagation داخل الكتلة
4. Load-store forwarding (مع إبطال عند الآثار الجانبية)
5. Jump simplification + حذف كود بعد terminator
6. Dead move / dead code elimination
7. `OptStats` عبر `analyze` و `dumpMirFromSourceWithStats`

```cpp
auto unit = rin::mir::buildFromAst(stmts, "f.rin");
rin::mir::opt::runAll(unit);
rin::mir::dump(unit, std::cout);
```

---

## التكامل مع RinStudio

```kotlin
// نص MIR بعد التحسين
val mir = RinEngine.dumpMir(source, optimize = true)

// بدون تحسين (للمقارنة)
val raw = RinEngine.dumpMir(source, optimize = false)
```

JNI: `Java_com_dlof_rinlang_RinEngine_dumpMirNative`.

---

## علاقته بـ Accel / Fast / VM

| الطبقة | المسؤولية |
|--------|-----------|
| **MIR** | شكل موحّد + تحسينات عامة قبل التخفيض |
| **Accel** | نوى عددية نقية وقت التنفيذ |
| **RinFast** | بايتكود سجلي سريع لنطاق محدود |
| **RinVM** | بايتكود مكدس، تغطية دلالية كاملة |

MIR لا يستبدل أي محرك؛ يُجهّز برنامجاً أنظف لكل الخلفيات.

---

## حدود حالية

- لا ملف MIR على القرص (داخل الذاكرة فقط، مثل بايتكود VM)
- لا SSA / inlining بعد (مرحلة لاحقة)
- التخفيض الفعلي إلى VM/Fast/C غير مُنفَّذ في هذه الدفعة — الواجهة جاهزة

## اختبار مستهدف

```bash
# بعد ربط CLI:
rin --mir file.rin
rin --mir --mir-opt file.rin
tests/mir/run_roundtrip.sh
```
