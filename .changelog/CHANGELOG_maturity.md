# Maturity pass

## Fixed
- `rin_cap_token_natives.cpp`, `rin_audit_natives.cpp`, `rin_message_natives.cpp` did not compile
  (written against an older `Value` API, outside `namespace rin`) and were never registered, so
  `token_*`, `audit_*`, `message*`, `as_message`, `banner`, `emit` did not exist in any build.
  Ported to the current `MapData`/`ArrayData` API, converted to `Interpreter` members, included at
  the end of `rin_interpreter.cpp` (like the other native files) and registered in `registerNatives()`.
- `as_message(value, level, body)` now accepts explicit level/body (used by `tests/print/token.rin`).

## Added
- `tests/run_all.sh`: one conformance runner (rintests + golden print tests) with a regression gate.
- `tests/KNOWN_FAILURES.txt`: every currently failing golden test with its reason.
- `STABILITY.md`: stability tiers, SemVer, deprecation and anti-bloat rules.
- CI: `linux-cli.yml` runs the gate.

## Result (this snapshot, Linux x86-64, g++ 23)
rintests 83/83; golden print tests 95 pass, 14 known failures, 0 regressions (was 93 pass / 16 fail).

## Pass 2 (rebased on rinlang-main_2_1)
- `print` layout attributes (`indent= gap= pad= …`) printed `nil`: the parser sends 50 attribute slots to `__pfx`
  but the runtime assumed 40+2. Fixed offset; the 10 unimplemented "newspaper" attrs now raise a clear error instead of corrupting output.
- `libforge`: added `lf_pkgSha`, `lf_version`, `lf__ppIsIdStart/Char` (referenced by forgekit/docs, missing in the lib).
- `tests/print/indsin_live.rin`: host-effects assertion accepts the CLI's real indsin host (12) as well as 0.
- `tests/run_all.sh` feeds the `يُشغَّل مع stdin: "…"` input declared by interactive tests (7 tests previously mis-reported as unimplemented).
- Android link fix (from rinstudio-rinweb-patch): `rin_studio_core.cpp`, `rin_container_processor.cpp` added to `rinengine`.
- Result: rintests 83/83; golden 103 pass, 7 known failures, 0 regressions.

## Pass 3
- Lexer: `||` = `or`, `&&` = `and` (were E0011 / meaningless `let let`); `msg#` token. Real code already used `||` (lib/mod.make.rin/*).
- Parser: contextual `msg` / `msg!` / `msg?` / `msg+` / `msg#` `"text" [{meta}] [code X]` → `message(level, text, meta?, code?)`
  (`let msg = …`, `msg + 1`, `obj.msg` untouched; the marker must touch `msg` and be followed by a string).
- `message(body, {meta}[, code])` overload (template `{key}` filled from meta) — was treating the map as the body.
- Differential `rin check` over 700 .rin files (lib/tests/examples): 0 regressions; every difference is a file that previously failed to parse.
- Result: rintests 83/83; golden 104 pass, 6 known failures, 0 regressions.

## Pass 4 — libforge aliasing/lock + message layer
- `lib/libforge.og.rin`: `lf_version()`, `lf_pkgSha`, `lf_lockOf`, alias (`as`) renaming of package top-level names, lock verification, re-exports.
- `app/src/main/cpp/rin_message_layer.cpp` (جديد): `message.layer / layer_info / layer_bind / from_callapi / unwrap / call / get / post / put / patch / delete`. خيارات audit/emit/auth تُخزَّن فقط (لم تُفعَّل بعد).
- `rin_interpreter.h/.cpp`: تسجيل `registerNativesMessageLayer()`.
- `tests/print/message_layer_api.expected` أُعيد توليده (5 أسطر لافتات إضافية؛ الأسطر الوظيفية متطابقة).
- `tests/KNOWN_FAILURES.txt`: المتبقي فقط business_containers, business_images, gc2, gc_oop.

## Pass 5 — gc 2.1.0
- `lib/gc.og.rin` → 2.1.0: نطاقات، ephemeron (نقطة ثابتة في التعليم، متوافق مع الأنماط الأربعة)، صندوق/مصفوفة/خريطة مُدارة، gc_path/gc_retained/gc_snapshot/gc_topTags، `policy:"auto"`، `stress`، gc_fuzz/gc_fuzzWith، gc_idle. بقي ضمن نواة rinbc (يعمل على الآلة: gc_vm ينجح).
- `lib/gc_oop.rin`: إصلاح `Heap.finalized()` (كان يلفّ خريطة بدل المقبض).
- تحديث نسخة gc في gc.expected وgc_vm وtools/gc_build.rin وdocs/GC.md.
- `tests/KNOWN_FAILURES.txt`: gc2 وgc_oop أُزيلا؛ المتبقي business_containers وbusiness_images (يحتاجان templates/business/).

## Pass 6 — message.layer: auth / audit / emit
- `rin_message_layer.cpp`: `auth` (token → `token_ok` قبل الطلب؛ فشله يعيد رسالة `AUTH_FAIL` بلا استدعاء)، `audit` (`audit_log` لكل طلب)، `emit` (يُسجَّل الناتج في `messages()`).
- إصلاح: `message.post/put/patch` كانت تمرّر الجسم إلى `callApi` (يقبل 3 وسائط فقط)؛ صار الجسم في `meta.request_body`.
- اختبار جديد `tests/print/message_layer_opts`.

## Pass 7 — قالب business (أُعيد بناؤه) + rinweb محمول
- `templates/business/business_types.rin` (Profile/Worker/Student/Invoice + سجل payroll بمخطط) و`templates/business/cards/{worker,student,invoice,payslip,payroll}.rin` أُعيد بناؤها من docs/container_business.md والاختبارين، لأن الأرشيف لم يحتوها. اختبارا business_containers وbusiness_images ينجحان وخرجا من KNOWN_FAILURES (القائمة الآن فارغة).
- `tools/rinweb/test/*`: مسارات نسبية و`PIANO_ROOT` بدل مسارات `/home/claude/...`؛ و`build/*.sh` بلا مسار مطلق.
