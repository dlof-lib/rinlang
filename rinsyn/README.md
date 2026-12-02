# RinSyn — المحرّك الرسمي لتلوين الكود والرموز للغة Rin

نواة **C++17 واحدة** بلا أي اعتماد، تُستعمل في كل المنصات: أندرويد (JNI) · ويندوز/لينكس/ماك (مكتبة + CLI) · الويب (WASM) ·
VS Code وأي محرر LSP (Neovim/Helix/Emacs/Sublime) · Visual Studio (P/Invoke) · Python/Go/Swift… عبر واجهة C ثابتة.

## لماذا هو مختلف
* **لا يفقد التلوين عند الخطأ**: `rin::Lexer` الحقيقي يرمي عند أول خطأ؛ RinSyn لا يرمي أبداً ويلوّن الكود الناقص أثناء الكتابة (نص غير مغلق، قوس ناقص…).
* **مطابق للّغة حرفياً**: ماسح مكتوب على قواعد `rin_lexer.cpp` (أرقام بأسس وفواصل ولواحق `5k`، `$ ^ &`، `?!`، العوامل `=[×]= <!=g=?> ==> <=>`،
  القوالب `` `${a:>8.2f}` `` المتداخلة، رموز الهروب، `RIN___` واختصاراته، كتل `piano`، `#!rin`…).
  **تحقق متقاطع**: على مدوّنة المشروع (820 ملف `.rin`) تطابقت حدود الرموز مع الـ Lexer الحقيقي بنسبة **100%** (532,978 رمز) — `tests/crossval.py`.
* **تزايدي**: `applyEdit` يعيد مسح الأسطر المتأثرة فقط ويتوقف حين تتطابق حالة نهاية السطر (مُختبَر بالعشوائية: ناتجه ≡ المسح الكامل).
* **دلالي**: دوال/معاملات/أصناف/قوالب `@tmpl`/كتل `@container … .end/container`/حلقات/builtins/namespaces/ماكرو، وأقواس ملوّنة بالعمق.
* **رموز وطيّ وتشخيصات** (outline، folding، أخطاء وتحذيرات `RS####`) من المصدر نفسه.
* **مستندات indsin داخل `.rin`** تُكتشف تلقائياً وتُلوَّن بمحرك indsin الأصلي (مدمج).
* **الأداء**: ملف 136KB (3072 سطر) ≈ **6 ms** للمسح الكامل (~23MB/s).

## البناء
```bash
make            # build/rinsyn (CLI)
make shared     # build/librinsyn.so (واجهة C)
make lsp        # build/rinsyn-lsp
make test       # اختبارات + LSP
cmake -S . -B build && cmake --build build     # بديل
python3 scripts/gen.py                          # إعادة توليد الجداول والروابط من spec/ (CI: --check)
```
CLI: `rinsyn ansi|html|json|tokens|raw|symbols|folds|check|bench <file|-> [--legacy] [--no-semantic]`

## مصدر الحقيقة الوحيد
`spec/rin.spec.json` (مُنسَّق يدوياً) + `spec/builtins.auto.json` (يُستخرج من مصادر المحرك: `python3 scripts/extract_builtins.py <repo>`).
منهما يُولَّد: ترويسات C++، جداول Kotlin/C#/Python/JS للأنواع، وقواعد TextMate (`syntaxes/rin.tmLanguage.json`).
أضف كلمة/builtin جديدة في الـ spec ثم `make gen` — تتحدث كل المنصات معاً.

## الأنواع (Kind)
`0..35` مطابقة تماماً لـ HighlightKind الحالي في المحرر، `36..47` وسوم indsin، والجديد: `Escape 48 · Interp 49 · FormatSpec 50 · Embedded 51 · Builtin 52 · DocComment 53 · Namespace 54 · Variable 55 · Macro 56`.
خيار `legacyKinds` يحوّل 48+ إلى أقرب نوع قديم فيعمل `colorForKind` الحالي دون أي تعديل.

## التكامل
| المنصة | الملفات | الحالة |
|---|---|---|
| **أندرويد** | `bindings/android/jni/rinsyn_jni.cpp` · `RinSyn.kt` · `CMAKE_SNIPPET.txt` | JNI **مُجرَّب فعلياً** عبر JVM على لينكس (UTF-16/إيموجي/تزايدي)؛ Kotlin لم يُترجَم هنا |
| **LSP** (VS Code/Neovim/Helix…) | `tools/rinsyn_lsp.cpp` · `editors/vscode-rin/` | الخادم **مُختبَر** (`tests/lsp_test.js`)؛ عميل VS Code لم يُشغَّل هنا |
| **TextMate** (GitHub/Shiki/Sublime) | `syntaxes/rin.tmLanguage.json` | regex صالحة؛ تقريب للمحرك الدقيق |
| **Web** | `bindings/web/{build_wasm.sh,rinsyn.js,rinsyn.d.ts}` | **غير مُجرَّب** (لا Emscripten هنا) |
| **.NET / Visual Studio** | `bindings/dotnet/RinSyn.cs` | **غير مُترجَم** هنا (لا dotnet) |
| **Python** | `bindings/python/rinsyn.py` | مُختبَر |
| **HTML/ANSI** | `rinsyn html|ansi` · `themes/rinsyn.css` | مُختبَر |

### أندرويد (RinCodeEditorView) — مدمج الآن في RinStudio، انظر docs/rinsyn.md
1. انسخ مجلد `rinsyn/` إلى `app/src/main/cpp/rinsyn/` وطبّق `CMAKE_SNIPPET.txt`، وانسخ `RinSyn.kt` إلى `com/dlof/rinlang/`.
2. استبدل مصدر الـ spans: `val doc = RinSyn(legacy = true)`، `doc.setText(text)`، ثم `doc.spans(firstVisibleLine, lastVisibleLine)`؛ وفي `TextWatcher` استدعِ `doc.applyEdit(...)`.
3. ثم أزل `legacy` تدريجياً وأضف ألواناً للأنواع 48..56 في `colorForKind`.

### C ABI
`include/rinsyn/rinsyn_c.h` — `rinsyn_create / set_text / apply_edit / spans / lsp_tokens / symbols_json / diagnostics_json / folds_json / match_bracket / to_html / to_ansi`.

## أكواد التشخيص
`RS0001` عامل غير صالح (`|` وحدها، `||`/`&&` ← `or`/`and`) · `RS0002` `#` بلا اسم · `RS0003` محرف غير متوقع ·
`RS0100` نص/قالب/تعبير/piano غير مغلق · `RS0101/0102` أقواس · `RS0201` توجيه `RIN___` مجهول · `RS0202–0205` عدم توازن `if/endif/container` ·
`RS0301/0302` كتل `@… .end/…` غير مغلقة/زائدة · `RS0401` رمز هروب مجهول.

## حدود معروفة
* لا توجد تعليقات كتلية في Rin؛ المعرّفات ASCII في الـ Lexer الحقيقي لكن RinSyn يقبل ≥0x80 كحروف معرّف (تسامح متعمَّد).
* TextMate تقريبي (بلا حالة بين الأسطر للقوالب المتداخلة بعمق).
* RS0301 لا يُطبَّق على كتل `make`.
