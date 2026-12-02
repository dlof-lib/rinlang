# Loops v4

- `skip while C` — مرحلة تيار: تجاوز العناصر الأولى ما دام C صحيحًا ثم تمرير الباقي (dropwhile). تُجمَع مع where/skip/take/until/while بالترتيب المكتوب، وتعمل في `each` و`for x in` و`for (let x in)` وتعابير `[each ... yield ...]`.
- `tail N` — تحويل مصدر: آخر N عنصر (مصفوفات/نصوص/قواميس/مجموعات).
- `cycle N` — تحويل مصدر: المصدر مكرَّرًا N مرة (سقف أمان 50 مليون عنصر).
- كلها تُفكَّك في المحلل إلى عُقد موجودة + دالتين داخليتين `#tail`/`#cycle` (rin_extra_natives5.cpp) فتعمل على المفسّر وRinVM؛ الأسماء `tail`/`cycle`/`skip` تبقى صالحة متغيّرات ودوال.
- الاختبار: tests/loops/loops_v4.rin
