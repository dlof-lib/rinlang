# RinFast
- محرك تنفيذ سريع عام للمفسّر (`rin_fast.cpp`): بايتكود سجلّي + قيم 16 بايت، يغطّي ما لا تغطّيه Accel (مصفوفات/نصوص/print/عامّة/أصلية).
- خطّافات في `callFunction` وحلقتي `while`/`for`؛ رجوع تلقائي كامل للمفسّر. `RIN_FAST=0` يعطّله. انظر `docs/fast.md`.
- RinFast مع الحاويات: لم تعد الحاويات/المساحات الاسمية تعطّل المحرك؛ إسناد حقول الحاويات عبر assignStateAware، نداء `Name.fn()` مباشر، قراءة `Name.field` سريعة، تخزين مؤشرات الحقول مع إبطال عند الحذف (`fastEpoch_`).
- RinFast مع الأصناف: لم يعد class/struct يعطّل المحرك (readMember/writeMember/callMethodOn/instantiateClass مباشرة + copyForBinding).
