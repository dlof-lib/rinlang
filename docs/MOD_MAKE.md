# MOD_MAKE — إدارة المولّدات في Rin

نظام يتيح للمبرمج **إنشاء أي شيء** (تطبيق، مكتبة، وحدة، خدمة، اختبار، هيكل حر) عبر ملف Rin واحد:

```text
mod.make.rin
```

مع shebang:

```rin
#!/bin/rin
```

---

## الفكرة

| المفهوم | المعنى |
|---------|--------|
| **الخطة (plan)** | قائمة مجلدات + ملفات في الذاكرة |
| **الوصفة (recipe)** | مولّد جاهز: `app` / `lib` / `module` / `service` / `test` |
| **dry-run** | طباعة الخطة بلا كتابة |
| **apply** | كتابة الخطة على القرص عبر `writeFile` |
| **mod.make.rin** | ملف المشروع الذي يصف «ماذا أُنشئ» ويمكن تشغيله مباشرة |

لا يستبدل `@make.(unit)` (سياسة القدرات في `MAKE_UNIT.md`) ولا `make.image/video/api` (وسائط في `MAKE_MEDIA.md`).  
**mod.make** طبقة **توليد ملفات ومشاريع** فوق نفس لغة Rin.

---

## التثبيت / المسار

```
lib/mod.make.rin/
  main.rin           ← @import "mod.make"
  core/gen.rin       ← mm_reset, mm_file, mm_apply, …
  recipes/
    app.rin
    lib.rin
    module.rin       ← module + service + test + custom
```

تأكد أن مسار `lib` ضمن مسارات استيراد Rin (RinPM / `RIN_LIB` / إعداد المشروع).

---

## ملف `mod.make.rin` النموذجي

```rin
#!/bin/rin
@import "mod.make";

mm_reset(".");   // جذر الإخراج

// وصفة جاهزة
make_mod("app", "myapp", {
    "version": "0.1.0",
    "description": "تطبيقي",
    "test": true
});

// أو بناء حر
mm_dir("docs");
mm_file("docs/NOTE.md", "# ملاحظات\n");
mm_script("tools/run.rin", "print \"hi\";");

mm_dry_run();    // معاينة
// mm_apply();   // كتابة فعلية
```

التشغيل:

```bash
chmod +x mod.make.rin
./mod.make.rin
# أو
rin mod.make.rin
```

---

## الواجهة البرمجية

### إدارة الخطة
| الدالة | الوصف |
|--------|--------|
| `mm_reset(root?)` | تفريغ الخطة وتعيين الجذر (افتراضي `.`) |
| `mm_meta(name, version?, description?)` | بيانات المشروع |
| `mm_dir(path)` | إضافة مجلد (يُنشأ عبر `.gitkeep`) |
| `mm_file(path, content, mode?)` | إضافة ملف نصي |
| `mm_script(path, body, shebang?)` | ملف + `#!/bin/rin` (افتراضي) |
| `mm_render(template, vars)` | استبدال `{{key}}` |
| `mm_file_t(path, template, vars, mode?)` | ملف من قالب |
| `mm_plan()` | كائن الخطة |
| `mm_dry_run()` | طباعة الخطة |
| `mm_apply()` | كتابة على القرص → `{ok, created, errors, …}` |

### الوصفات
| الدالة | يُنشئ |
|--------|--------|
| `make_mod("app", name, opts?)` | تطبيق: `main.rin`, `src/`, اختبارات، `unit.make.rin`, README، `mod.make.rin` |
| `make_mod("lib", name, opts?)` | مكتبة قابلة لـ `@import` |
| `make_mod("module", name, opts?)` | وحدة داخل `src/` (+ اختبار) |
| `make_mod("service", name, opts?)` | هيكل خدمة + routes |
| `make_mod("test", name, opts?)` | ملف اختبار تحت `tests/` |
| `mm_recipe_custom(root, files, dirs)` | قائمة حرّة |

خيارات شائعة في `opts`:

- `version`, `description`
- `test` (bool) — توليد اختبارات
- `make_unit` (bool) — توليد `@make.(name)` للتطبيق
- `namespace` — لاحقة دوال المكتبة
- `dir` — مجلد الوحدة (افتراضي `src`)

---

## العلاقة مع `@make` و Make Media

```text
mod.make.rin          → يولّد ملفات على القرص (مشاريع/وحدات)
@make.(name) …        → وحدة تشغيل بسياسة use/need/allow (MAKE_UNIT)
make.image / video…   → قدرات وسائط وقت التنفيذ (MAKE_MEDIA)
```

يمكن لوصفة `app` أن تُضمّن `unit.make.rin` فيه `@make.(…)` فيربط التوليد بوحدة Rin الرسمية.

---

## أمثلة

```bash
# معاينة + توليد تطبيق hello
rin examples/mod_make/generate_hello.rin
```

```rin
#!/bin/rin
@import "mod.make";
mm_reset("./out");
make_mod("lib", "strkit", {"namespace": "sk"});
mm_apply();
```

```rin
#!/bin/rin
@import "mod.make";
mm_reset("./plugin");
mm_recipe_custom(nil, [
    {"path": "index.rin", "content": "print 1;\n"},
    {"path": "README.md", "content": "# plugin\n"}
], ["assets"]);
mm_dry_run();
```

---

## shebang `#!/bin/rin`

1. ثبّت `rin` على `PATH` أو اربط `/bin/rin` → مسار الـ CLI.
2. `chmod +x mod.make.rin`
3. التنفيذ المباشر يستدعي مفسّر Rin على الملف.

على أندرويد / RinStudio: شغّل الملف عبر `RinEngine.runSource` أو أمر التشغيل في المشروع (الـ shebang يُتجاهل كنص تعليق إن لم يكن النظام Unix).

---

## التوسعة

1. أضف وصفة في `lib/mod.make.rin/recipes/my.rin`.
2. سجّلها في `main.rin` داخل `make_mod`.
3. استدعِها من `mod.make.rin` في مشروعك.

للقوالب الكبيرة استخدم `mm_render` مع قاموس متغيرات، أو اقرأ قالباً من القرص بـ `readFile` ثم `mm_file`.

---

## الحدود

- الكتابة تعتمد على `writeFile` في المحرك (سطح المكتب / بيئة بصلاحيات قرص).
- لا يوجد بعد native `chmod` فعلي لـ `mode`؛ الحقل توثيقي للمستقبل.
- الاستيراد `@import "mod.make"` يحتاج ضبط مسار المكتبات في البيئة.

---

## الملفات المرجعية

| مسار | دور |
|------|-----|
| `lib/mod.make.rin/` | المكتبة |
| `examples/mod_make/mod.make.rin` | مثال إدارة مولّد |
| `examples/mod_make/generate_hello.rin` | توليد تطبيق كامل |
| `docs/MOD_MAKE.md` | هذا المرجع |
| `docs/MAKE_UNIT.md` | وحدات `@make` والسياسة |
| `docs/MAKE_MEDIA.md` | make.image / video / api |
