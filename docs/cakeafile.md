# Cakeafile — ملف بناء Cakea_Cake255

<p align="center"><img src="../assets/icons/cakeafile/cakeafile.svg" width="96" alt="Cakeafile"> &nbsp; <img src="../assets/icons/cakeafile/cakepkg.svg" width="96" alt="cakepkg"></p>

`Cakeafile` (أو `.Cakeafile`) هو ملف وصف المشروع لأداة **Cakea_Cake255**: TOML بترويسة `@CAKEAFILE =` في أول سطر.
هو لمشاريع Rin ما يكونه `Makefile` + `Cargo.toml`: هوية الحزمة والتبعيات وإعدادات البناء **والمهام** في ملف واحد.

```toml
@CAKEAFILE =
[package]
name = "demo"
version = "1.0.0"
type = "library"
icon = "assets/icon.svg"

[vars]
registry = "https://example.com/registry"

[dependencies]
math_core = "^1.0.0"

[profile.release]
optimize = true
compile = true

[tasks]
ci  = ["check", "build --release"]
all = ["clean", "@ci"]
```

## الأوامر
| الأمر | الوظيفة |
|---|---|
| `cakea new <اسم> [--kind K]` | مشروع جديد؛ `K` = `library` · `app` · `plugin` · `piano` · `indsin` |
| `cakea check` | فحص Cakeafile والمصادر (أخطاء/تحذيرات بأرقام الأسطر واقتراح تصحيح) |
| `cakea fmt [--check]` | تنسيق Cakeafile؛ `--check` يعيد رمز خروج 1 إن لم يكن منسّقاً (للـ CI) |
| `cakea schema [قسم]` | مرجع كل الأقسام والمفاتيح وقيمها الافتراضية (يُولَّد من المخطط نفسه) |
| `cakea run <مهمة> [وسائط]` · `cakea <مهمة>` · `cakea tasks` | تنفيذ/سرد المهام |
| `cakea build --release` · `--profile NAME` · `--dev` | البناء بملف تعريف |
| `cakea check/build/clean/install --all` | على كل أعضاء `[workspace]` |

## الأقسام الجديدة (0.2)
### `[vars]` والمتغيرات
`${vars.اسم}` · `${package.اسم}` · `${env.NAME}` · `${env.NAME:-افتراضي}` داخل أي قيمة نصية. `$${` تكتب `${` حرفياً.
القواعد: `vars` ← `env` و`package` (حقل بلا متغيرات)؛ `package` ← `env` و`vars`؛ باقي الأقسام ← الكل.
متغير غير معرّف يعطي خطأ مع اقتراح «هل تقصد …؟».

### `[profile.NAME]`
يغيّر `[build]` (`optimize` · `compile` · `format`) عند اختياره. مدمجان: `dev` (بلا تصغير) و`release` (تصغير + فحص صارم)؛ تعريفك يعدّلهما.

### `[tasks]`
`اسم = "أمر"` أو `اسم = ["أمر1", "أمر2", "@مهمة_أخرى"]`. كل خطوة أمر `cakea` عادي؛ `@اسم` يستدعي مهمة أخرى. تتوقف المهمة عند أول فشل.
تُكشف الإشارات المفقودة والدورات (`a → b → a`) عند `cakea check`. `--release` يُورَّث إلى الخطوات. الوسائط الإضافية (`cakea run ci x`) تُلحق بآخر خطوة.
> `test` يُفضَّل أن يكون آخر خطوة (يعمل عبر مُشغِّل الغلاف cakea بعد انتهاء المهمة).

### `[workspace]`
```toml
@CAKEAFILE =
[workspace]
members = ["packages/*", "tools/x"]
exclude = ["packages/legacy"]
```
جذر بلا `[package]` = مساحة عمل افتراضية: `check/build/clean/install` تُنفَّذ تلقائياً على كل الأعضاء (كل عضو له Cakeafile). في جذر له حزمة استعمل `--all`.

### `package.icon`
مسار `.svg` نسبي يُضمَّن في الحزمة باسم `icon.svg` ويُسجَّل في `cakea.manifest.json` (`"icon"`).

### `[metadata]`
جدول حرّ لأدواتك (لا يُفحص).

## التشخيص
```
warning: مفتاح غير معروف build.optmize — هل تقصد 'optimize'؟ (السطر 34)
warning: قسم غير معروف [remoet] — هل تقصد 'remote'؟ (السطر 50)
```
المخطط (`cakea/src/15_schema.rin`) هو مصدر الحقيقة الوحيد: منه تُشتق المفاتيح المعروفة والاقتراحات و`cakea schema`.

## الأيقونة
| الملف | الاستعمال |
|---|---|
| `assets/icons/cakeafile/cakeafile.svg` (+ PNG 16…512 و`.ico`) | ملف `Cakeafile` / `.Cakeafile` |
| `assets/icons/cakeafile/cakepkg.svg` (+ PNG و`.ico`) | حزمة `.cakepkg` |

- **RinStudio**: `ic_file_cakeafile` و`ic_file_cakepkg` (VectorDrawable) مربوطتان في `FileIconResolver` بالاسم (`Cakeafile` · `.Cakeafile`) والامتداد (`.cakeafile` · `.cakepkg`).
- **VS Code** (`editors/vscode-rin`): لغة `cakeafile` بأيقونة وتلوين (ترويسة، أقسام، مفاتيح، `${…}`، `@مهمة`) وتُعرَّف بالاسم أو بالسطر الأول `^@CAKEAFILE`.
- **GitHub**: مسودة `linguist-submission/cakeafile.languages.yml.patch`.
- إعادة توليد PNG/ICO: `python3 tools/gen_cakeafile_icons.py` (Pillow).

## الاختبارات
```
rin tests/cakea/test_cakea.rin        # 30 اختباراً (الأساس)
rin tests/cakea/test_cakeafile2.rin   # 59 اختباراً (Cakeafile 0.2)
python3 tools/gen_cakealib.py         # يعيد توليد lib/cakea.og.rin من cakea/src
```
