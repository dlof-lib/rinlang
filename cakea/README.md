# Cakea_Cake255
أداة بناء حزم/مكتبات Rin وتثبيتها من الإنترنت وGitHub. التوثيق الكامل: [`docs/cakea.md`](../docs/cakea.md).

```
cakea/cakea new my_lib && cd my_lib && ../cakea/cakea build
```
أجزاء المصدر في `src/` تُدمج في `lib/cakea.og.rin` بـ `python3 tools/gen_cakealib.py`.

## 0.2 — Cakeafile احترافي
مهام `[tasks]` · ملفات تعريف `[profile.*]` · متغيرات `${…}` · `[workspace]` · `cakea fmt` · `cakea schema` · `new --kind` · أيقونة. التفاصيل: [../docs/cakeafile.md](../docs/cakeafile.md).
