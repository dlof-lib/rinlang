# الإصلاحات

1. `rin_extra_natives16.cpp` — بناء armeabi-v7a: `__int128` غير مدعوم على ARM 32-بت. استُخدم تنفيذ برمجي (u128/i128) مع مُحوِّلات صريحة؛ يترجم بلا أخطاء على 64-بت ومحاكاة 32-بت.
2. `rin_mir.h` — تعارض أسماء في `Operand` (`temp`/`name` عضو بيانات + دالة ساكنة). صارت الدوال `makeTemp` / `makeName` وحُدِّثت `rin_mir_builder.cpp` و`rin_mir_opt.cpp`.
3. `app/src/main/cpp/CMakeLists.txt` — يجب أن يحتوي `rin_mir_opt.cpp` (حزمة `main_9` كانت ستحذفه → undefined reference). النسخة هنا هي الأحدث (حزمة mod_make).
4. ترتيب الدمج الصحيح: fixed_int128 → main_8 → mir_studio_fix → main_9 → mod_make → preproc (_2 الأخير).

الاختبارات: rintests 83/83، wesscode_tests 42/42، preproc_{basic,cond,include,variadic,container} كلها PASS.
