# مُشغّل جلسات indsin — تغطية كاملة لأحداث المحرّك

**النطاق:** `tools/rin_indsin_run.cpp` فقط (مضيف سطر الأوامر). لا تغيير على اللغة ولا المفسّر ولا مكتبات Rin:
لا مفاهيم ولا دوال ولا متغيرات جديدة — يعرض المضيف ما يدعمه المحرّك أصلاً عبر `rin_indsin_c_api.h`.

## ما كان ناقصاً
المضيف كان يمرّر `tap` و`edit` و`print` فقط، بينما واجهة المحرّك C تنفّذ أيضاً الإدخال والضغط المطوّل والنقر المزدوج
والتحويم والزمن وتغيير الحجم والتمرير والتصدير والفحص. فلا يمكن تشغيل تطبيق كامل وتجربته بلا هاتف أو نافذة.

## الأوامر الجديدة (`session`)
`longpress x y` · `dbltap x y` · `hover x y [1|0]` · `input <warp> <نص>` · `tick [n]` · `resize w h` ·
`scrollto <name> x y` · `outline` · `audit` · `stats` · `select <selector>` · `png <path>` · `html <path>`

## وضع `--brief`
`rin_indsin_run session app.rin 390 --brief` يطبع سطراً لكل حدث (handled / changed / error / النصوص المرسومة)
بدل JSON كامل. بدونه يبقى الإخراج السابق كما هو بالضبط.

## الاختبار
`tests/indsin_host/run.sh <path-to-rin_indsin_run>` — سيناريوهان حتميان (أحداث، إدخال مربوط). `--update` يعيد توليد المتوقَّع.

## بناء المضيف (g++ مباشرة، بدون cmake)
`g++ -std=c++23 -c tools/rin_indsin_run.cpp -I app/src/main/cpp` ثم الربط مع أهداف `rin` نفسها ما عدا `src/main.cpp` و`rin_terminal.cpp`.
