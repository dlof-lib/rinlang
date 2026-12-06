# `.PANDALIKE`

ملف **إلزامي** في جذر كل مشروع Panda (بجانب `Panda.toml`). يعرّف المشروع كمشروع «Panda-like» ويحدد ما يُسمح به.
بدونه ترفض أوامر Panda العمل (`panda init` ينشئه للمشاريع القديمة)، ولا يعامل RinStudio المجلد كمشروع Panda.

## الصيغة
نص UTF-8، `key=value` في كل سطر، والأسطر التي تبدأ بـ `#` تعليقات.

```
format=1
targets=terminal,deb
```

| المفتاح | القيم | المعنى |
|---|---|---|
| `format` | `1` | إصدار الصيغة (إلزامي) |
| `targets` | `deb`, `terminal` (مفصولة بفاصلة) | `deb`: يجوز تصدير حزمة .deb · `terminal`: يجوز تشغيله في طرفية RinStudio (`panda term`) |

## القواعد
- `targets` غير فارغ، وأي قيمة غير معروفة خطأ.
- `panda deb` يتطلب `deb`؛ `panda term` وتشغيل RinStudio في الطرفية يتطلبان `terminal`.
- مشروع «تطبيق لينكس» = `targets=deb` (بناء فقط، لا يُشغَّل في RinStudio).
  مشروع «تطبيق طرفية» = `targets=terminal,deb`.
- يُنسخ الملف إلى `/usr/share/<name>/.PANDALIKE` داخل الحزمة.
