# Cakea_Cake255 — أداة بناء الحزم والمكتبات الخارجية

أداة لإنشاء **مكتبات وحزم** بلغات Rin / indsin / piano (+ cpp / python كملفات مرفقة)، وتغليفها في `.cakepkg`، ثم **استيرادها من الإنترنت أو GitHub** بأمان (sha256 + توقيع + ملف قفل). مكتوبة بـ Rin نفسها فوق دوال المحرك الجاهزة، **بلا أي تعديل على المفسّر**.

```
cakea/src/*.rin  ──(tools/gen_cakealib.py)──▶  lib/cakea.og.rin   (مكتبة مدمجة: @import "cakea")
cakea/cakea.rin  = سطر الأوامر      cakea/cakea = سكربت bash (يشغّل أمر test أيضاً)
```

## التشغيل
```
rin cakea/cakea.rin <أمر> ...        أو        cakea/cakea <أمر> ...      (RIN_BIN=مسار rin إن لم يكن في PATH)
```
من داخل Rin: `@import "cakea";` ثم `ckBuild(".", {})` ، `ckInstall(".", {})` ، `ckRun(["build"])`.

| الأمر | الوظيفة |
|---|---|
| `new <اسم>` / `init` | مشروع مكتبة جديد (`lib/.Cakeafile` + `src/` + `tests/`) |
| `check` | تحقق من Cakeafile (أخطاء + تحذيرات) |
| `build [--format cakepkg\|folder\|single] [--optimize] [--compile] [--no-sign]` | بناء الحزمة إلى `dist/` |
| `install [--locked]` / `update [اسم]` | تثبيت `[dependencies]` في `lib/<اسم>.og.rin/` وكتابة `Cakea.lock` |
| `add <مصدر> [--name N]` / `remove <اسم>` | تعديل `[dependencies]` + تثبيت (يتراجع تلقائياً إن فشل التثبيت) |
| `info` · `list` · `clean` · `version` | معلومات / المثبّت / تنظيف |
| `test` | ينفّذ `tests/test*.rin` ضد الحزمة الحالية وتبعياتها |
| `publish --to <مجلد>` | ينشر في سجلّ ساكن (مجلد) ويحدّث `<اسم>.json` |
| `url <ملف.og.rin>` | يطبع سطر `@import "رابط#sha256=…"` لملف مبني بصيغة single |

## Cakeafile
الموقع: `<المشروع>/lib/.Cakeafile` (أو `.Cakeafile` في الجذر). **السطر الأول** `@CAKEAFILE =` ثم TOML. كل المسارات نسبةً لجذر المشروع (أب مجلد `lib/`).

| القسم | المفاتيح |
|---|---|
| `[package]` | `name` (أحرف صغيرة/أرقام/`_`/`-`) · `version` (semver) · `description` · `author` · `license` · `type` = library\|app\|package\|plugin |
| `[engine]` | `builder = "Cakea_Cake255"` · `version` (أدنى نسخة أو قيد؛ تُرفض إن كانت أحدث من الأداة) |
| `[language]` | `primary` ∈ `supported` · `supported` (rin, indsin, piano, cpp, python). ملف بلغة معروفة غير مدرجة يُستبعد مع تنبيه |
| `[source]` | `directory` · `entry` · `include` / `exclude` (glob: `**` `*` `?`) · `order` (ترتيب أجزاء Rin، اختياري) |
| `[build]` | `output` · `format` · `optimize` (تصغير آمن: يحذف التعليقات والأسطر الفارغة بوعي بالنصوص والقوالب، ويتراجع للأصل عند أي شك) · `compile` (فحص صارم بالمحلّل الحقيقي `rinlib.check`) |
| `[dependencies]` | `اسم = "^1.0.0"` (سجلّ) · `"github:user/repo@v1"` · `"https://…x.cakepkg#sha256=…"` · `"path:../x"` · أو جدول `{ github="u/r", ref="v1", version="^1", sha256="…", subdir="…" }` |
| `[remote]` | `enabled` · `allow_http` (localhost مستثنى) · `allow_https` · `timeout_ms` · `max_bytes` |
| `[repository]` | `type` = github\|git\|none · `url` · `branch` |
| `[export]` | `package` · `manifest` · `resources` · `include_readme` |
| `[security]` | `verify_checksum` (sha256 لكل ملف مقابل manifest) · `verify_signature` · `trusted_keys` (معرّفات مسموحة) |
| `[tests]` | `enabled` · `directory` |
| `[publish]` | `enabled` · `registry` (فهرس ساكن، يُستخدم أيضاً لحلّ القيود `^1.0.0`؛ أو `CAKEA_REGISTRY`) |

أقسام/مفاتيح مجهولة تعطي **تنبيهاً** (لكشف الأخطاء الإملائية)، لا خطأً.

## ما تنتجه الحزمة
`.cakepkg` = ZIP عادي **حتمي** (نفس المدخلات ⇒ نفس sha256): ملفات المصدر (ما تحت `source.directory` بلا البادئة) + `disconom.toml` (يُولَّد، فتُحمَّل الحزمة المثبّتة كمكتبة Disconom حقيقية: `@import "اسم"`) + `cakea.manifest.json` (sha256 لكل ملف) + `README.md` + `cakea.sig` (إن وُجد مفتاح). ملف الدخول أولاً ثم بقية أجزاء Rin أبجدياً. صيغة `folder` تنتج `dist/<اسم>.og.rin/`، وصيغة `single` ملفاً واحداً يُستورد برابط: `@import "https://…/x.og.rin#sha256=…";` (دعم المحرك الأصلي).

## التثبيت من الإنترنت وGitHub
* **github:user/repo[@ref]** ← ينزّل `https://github.com/user/repo/archive/<ref>.zip`، يفكّه (آمن من Zip-Slip)، يبني المستودع بـ Cakeafile الخاص به (يجب أن يحوي `lib/.Cakeafile`)، ثم يثبّته. `CAKEA_GITHUB_BASE` يبدّل المضيف (GitHub Enterprise/مرآة).
* **رابط https** ← حزمة `.cakepkg` جاهزة؛ أضف `#sha256=` للتثبيت المسبق (بدونه يُكتب sha256 في القفل مع تنبيه).
* **سجلّ ساكن** ← `GET <registry>/<اسم>.json` = `{"name","versions":{"1.0.0":{"url","sha256"}}}`؛ يُختار أعلى إصدار يطابق القيد ويُشترط `sha256` وتطابقه. يمكن استضافته على GitHub Pages؛ `cakea publish --to` يبني المجلد.
* التبعيات المتعدية تُحلّ تلقائياً (البسيطة من تبعيات الجذر لها أولوية)، وتعارض الإصدارات يوقف التثبيت برسالة واضحة.
* `Cakea.lock` يثبّت الإصدار + sha256 الأرشيف والحزمة؛ `install --locked` يفشل عند أي اختلاف.

## الأمان
sha256 إلزامي للسجلّ ومتحقَّق منه لكل ملف · http محظور افتراضياً · سقف حجم `max_bytes` · فك الأرشيف عبر `zip.extract` (حماية Zip-Slip وقنابل الضغط) · مسارات manifest تُفحص · اسم الحزمة/الإصدار يُطابَق مع المطلوب.
**التوقيع:** `hmac-sha256` بسرّ مشترك — المحرك لا يملك تشفيراً لا متماثلاً. الموقِّع: `CAKEA_SIGN_KEY` (+`CAKEA_SIGN_ID`)؛ المتحقِّق: `CAKEA_TRUST_KEYS="id=مفتاح,…"` أو `.cakea/trust.keys`. مناسب لفرق/سجلّات خاصة؛ ليس بديلاً عن توقيع عام. حزم `github:`/`path:` المبنية محلياً من المصدر لا تتطلب توقيعاً (الثقة بتثبيت `sha256` للأرشيف).

## حدود معروفة
* المحرك لا ينفّذ عمليات خارجية: `cakea test` يجهّز `.cakea/test/` والسكربت `cakea/cakea` يشغّله (بدونه: `cd .cakea/test && rin run.rin`).
* رمز خروج CLI لـ `exit(n)` يبقى 1 (قيد قديم في main.cpp).
* لا رفع HTTP إلى سجلّ بعيد؛ انشر المجلد على استضافة ساكنة.
* التصغير لا يحفظ أرقام الأسطر في رسائل الأخطاء (استخدم `compile=true` وغير مصغّر أثناء التطوير).
* ملفات cpp/python تُضمَّن كموارد فقط (لا تُعلَن كـ native في disconom).

## الاختبار
`rin tests/cakea/test_cakea.rin` (من الجذر) — 30 فحصاً بلا شبكة.

---
> **Cakeafile 0.2** (مهام، ملفات تعريف، متغيرات، مساحة عمل، `fmt`، `schema`، أيقونة): انظر [cakeafile.md](cakeafile.md).
