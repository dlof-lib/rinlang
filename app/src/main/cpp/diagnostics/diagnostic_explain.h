#pragma once
// Rin Diagnostics - diagnostic_explain.h
//
// قاعدة معرفة «لماذا حدث هذا الخطأ؟» لكل كود: ملخّص + الأسباب الشائعة + طرق الإصلاح (+ مثال خاطئ/صحيح
// حين يكون التحقق منه مضموناً)، بالإنجليزية والعربية. تغذّي:
//   - قسم «causes» داخل بطاقة الخطأ (أعلى 3 أسباب)،
//   - الأمر `rin explain E0001` (الشرح الكامل).
// Header-only عمداً: لا ملف .cpp جديد فلا حاجة لتعديل أي CMakeLists.
#include <map>
#include <string>
#include <vector>
#include "diagnostic.h"

namespace rin::diag {

struct Explanation {
    std::string summaryEn, summaryAr;
    std::vector<std::string> causesEn, causesAr;   // الأسباب الأكثر شيوعاً أولاً
    std::vector<std::string> fixesEn, fixesAr;     // خطوات الإصلاح العملية
    std::string bad, good;                         // مثال خاطئ ومثال مصحَّح (كود Rin؛ قد يكونان فارغَين)
};

namespace detail {

inline std::map<int, Explanation> buildExplanations() {
    using C = Code;
    std::map<int, Explanation> m;
    auto add = [&](Code c, Explanation e) { m[static_cast<int>(c)] = std::move(e); };

    add(C::E0001_UndefinedVariable, {
        "A name was used that does not exist in the current scope.",
        "استُعمل اسم غير موجود في النطاق الحالي.",
        {"The name is misspelled (letters swapped or missing).",
         "The variable is declared later in the file, or in another block/function that has ended.",
         "You forgot `let` — assigning to a new name does not declare it.",
         "The implicit loop variables `i`/`y` are used outside a loop body."},
        {"الاسم مكتوب بخطأ إملائي (حرف ناقص أو مبدَّل).",
         "المتغيّر يُصرَّح عنه لاحقاً في الملف، أو داخل كتلة/دالة انتهت.",
         "نسيت `let` — الإسناد إلى اسم جديد لا يُصرِّح عنه.",
         "المتغيّران الضمنيان `i`/`y` استُعملا خارج جسم حلقة."},
        {"Check the spelling against the `did you mean` suggestion.",
         "Declare it before first use: `let name = value;`.",
         "Move the declaration to an outer scope if several blocks need it."},
        {"قارن الإملاء مع اقتراح `did you mean`.",
         "صرّح عنه قبل أول استعمال: `let name = value;`.",
         "انقل التصريح إلى نطاق أوسع إن احتاجته عدّة كتل."},
        "print y;", "let y = 5;\nprint y;"});

    add(C::E0002_DuplicateVariable, {
        "The same name was declared twice in one scope.",
        "صُرِّح عن الاسم نفسه مرتين في نطاق واحد.",
        {"Copy-pasted declaration with the same name.", "Two features/modules reuse a common short name."},
        {"تصريح منسوخ بنفس الاسم.", "جزءان من الكود يعيدان استعمال اسم قصير شائع."},
        {"Rename one of them.", "To change the value, assign without `let`: `name = value;`."},
        {"غيّر اسم أحدهما.", "لتغيير القيمة أسنِد دون `let`: `name = value;`."}, "", ""});

    add(C::E0003_InvalidAssignment, {
        "The left side of `=` cannot receive a value.",
        "الجهة اليسرى من `=` لا تقبل إسناد قيمة.",
        {"Assigning to a literal, a call result or an expression.", "Using `=` where `==` (comparison) was meant."},
        {"إسناد إلى قيمة حرفية أو ناتج استدعاء أو تعبير.", "استعمال `=` بدل `==` (المقارنة)."},
        {"Assign only to variables, properties or indexes.", "Use `==` to compare."},
        {"أسنِد فقط إلى متغيّر أو خاصية أو فهرس.", "استعمل `==` للمقارنة."}, "", ""});

    add(C::E0004_InvalidType, {
        "An operator or function got a value of a type it does not support.",
        "مُرِّر لعامل أو دالة نوع قيمة لا تدعمه.",
        {"Arithmetic on text or nil (e.g. `\"a\" - 1`).", "A value that is `nil` because an earlier step returned nothing.",
         "Mixing a list/map where a number or text is expected."},
        {"عملية حسابية على نص أو nil (مثل `\"a\" - 1`).", "قيمة `nil` لأن خطوة سابقة لم تُرجع شيئاً.",
         "استعمال قائمة/قاموس حيث يُنتظر رقم أو نص."},
        {"Print the value's type with `type(x)` to see what you actually have.", "Convert explicitly (e.g. number ↔ text) before the operation."},
        {"اطبع النوع بـ `type(x)` لترى ما لديك فعلاً.", "حوّل صراحةً (رقم ↔ نص) قبل العملية."}, "", ""});

    add(C::E0005_TypeMismatch, {
        "A value's type does not match what was declared or expected.",
        "نوع القيمة لا يطابق ما صُرِّح به أو المتوقَّع.",
        {"A typed declaration receives another type (`let age: int = \"hello\";`).", "A function result of a different type is used as an argument."},
        {"تصريح بنوع يستلم نوعاً آخر (`let age: int = \"hello\";`).", "ناتج دالة من نوع مختلف استُعمل كوسيط."},
        {"Make the value match the declared type.", "Or change the declared type if the value is right."},
        {"اجعل القيمة تطابق النوع المصرَّح.", "أو غيّر النوع المصرَّح إن كانت القيمة هي الصحيحة."}, "", ""});

    add(C::E0006_UnknownFunction, {
        "A call was made to something that is not a function.",
        "جرى استدعاء شيء ليس دالة.",
        {"The function name is misspelled.", "The function is defined in a file that was not imported.",
         "A variable holding a non-function value is being called."},
        {"اسم الدالة مكتوب بخطأ إملائي.", "الدالة معرَّفة في ملف لم يُستورَد.",
         "يُستدعى متغيّر قيمته ليست دالة."},
        {"Check the spelling (see `did you mean`).", "Add the missing `@import`.", "Check the value with `type(name)`."},
        {"تحقّق من الإملاء (انظر `did you mean`).", "أضف `@import` الناقص.", "افحص القيمة بـ `type(name)`."},
        "foo();", "fun foo() { print 1; }\nfoo();"});

    add(C::E0007_InvalidArguments, {
        "A function was called with the wrong number or kind of arguments.",
        "استُدعيت دالة بعدد أو نوع وسائط غير صحيح.",
        {"Fewer or more arguments than the function's parameters.", "Arguments passed in the wrong order.", "The function signature changed but a caller was not updated."},
        {"وسائط أقل أو أكثر من معاملات الدالة.", "الوسائط مُرِّرت بترتيب خاطئ.", "تغيّر توقيع الدالة ولم يُحدَّث أحد مستدعيها."},
        {"Match the call to the declared parameters (see `expected`/`found`).", "Check the function's definition."},
        {"طابق الاستدعاء مع المعاملات المصرَّحة (انظر `expected`/`found`).", "راجع تعريف الدالة."},
        "fun add(a, b) { return a + b; }\nadd(1);", "fun add(a, b) { return a + b; }\nadd(1, 2);"});

    add(C::E0008_InvalidReturn, {
        "`return` was used where it is not allowed.",
        "استُعمل `return` في موضع غير مسموح.",
        {"`return` at the top level of the file, outside any function.", "A stray `}` closed the function earlier than intended."},
        {"`return` في أعلى الملف خارج أي دالة.", "قوس `}` زائد أغلق الدالة قبل موضعه."},
        {"Move the `return` inside a function body.", "Use `exit(code)` to stop the whole program."},
        {"انقل `return` داخل جسم دالة.", "استعمل `exit(code)` لإنهاء البرنامج كله."}, "", ""});

    add(C::E0009_MissingReturn, {
        "A function that must produce a value can finish without returning one.",
        "دالة يجب أن تُنتج قيمة قد تنتهي دون إرجاعها.",
        {"A branch (`if`/`else`) returns but another path does not."},
        {"فرع (`if`/`else`) يُرجع بينما مسار آخر لا يُرجع."},
        {"Add a `return` on every path, or a final default `return`."},
        {"أضف `return` في كل مسار، أو `return` افتراضياً في النهاية."}, "", ""});

    add(C::E0010_ParserError, {
        "The code is not valid Rin grammar at this point.",
        "الكود ليس نحواً صالحاً في Rin عند هذه النقطة.",
        {"An unclosed bracket, brace or string earlier in the file.", "A keyword from another language (e.g. `fn`, `def`) — Rin uses `fun`.", "Missing separator between statements."},
        {"قوس أو حاصرة أو نص مفتوح قبل هذه النقطة.", "كلمة مفتاحية من لغة أخرى (مثل `fn`، `def`) — في Rin تُكتب `fun`.", "فاصل ناقص بين العبارات."},
        {"Look at the line before the arrow: the real mistake is often just above.", "Run `rin check file.rin` to list all syntax errors at once."},
        {"انظر للسطر الذي يسبق السهم: الخطأ الحقيقي غالباً فوقه مباشرة.", "شغّل `rin check file.rin` لعرض كل أخطاء النحو دفعة واحدة."}, "", ""});

    add(C::E0011_UnexpectedToken, {
        "The parser met a symbol it cannot use here.",
        "صادف المحلل رمزاً لا يمكن استعماله هنا.",
        {"A character that does not start any Rin token (smart quotes, hidden characters from copy-paste).", "An operator or keyword in the wrong place.", "An extra closing bracket."},
        {"محرف لا يبدأ أي رمز في Rin (علامات اقتباس ذكية أو محارف مخفية من النسخ واللصق).", "عامل أو كلمة مفتاحية في غير موضعها.", "قوس إغلاق زائد."},
        {"Retype the character by hand.", "Remove the extra symbol or move it to its place."},
        {"أعد كتابة المحرف يدوياً.", "احذف الرمز الزائد أو انقله إلى موضعه."}, "", ""});

    add(C::E0012_MissingToken, {
        "A required symbol (like `;`, `)` or `}`) is missing.",
        "رمز مطلوب (مثل `;` أو `)` أو `}`) مفقود.",
        {"Forgot `;` at the end of the previous statement (the error points at the NEXT line).", "A bracket opened but not closed.", "Missing keyword such as `from` or `as` in an import."},
        {"نسيان `;` في نهاية العبارة السابقة (الخطأ يشير للسطر التالي).", "قوس فُتح ولم يُغلق.", "كلمة ناقصة مثل `from` أو `as` في الاستيراد."},
        {"Add the symbol shown in `expected`, usually at the end of the previous line."},
        {"أضف الرمز الظاهر في `expected`، غالباً في نهاية السطر السابق."},
        "let x = 10\nprint x;", "let x = 10;\nprint x;"});

    add(C::E0013_InvalidExpression, {
        "The expression is not well-formed.",
        "التعبير غير سليم التركيب.",
        {"An operator without an operand (`1 +`).", "Unsupported syntax for this feature (see the note)."},
        {"عامل بلا معامل (`1 +`).", "صيغة غير مدعومة لهذه الميزة (انظر الملاحظة)."},
        {"Complete the expression or use the supported form from the help line."},
        {"أكمل التعبير أو استعمل الصيغة المدعومة من سطر help."}, "", ""});

    add(C::E0014_InvalidContainer, {
        "A container block is malformed.", "كتلة حاوية (container) غير صحيحة التركيب.",
        {"Wrong attributes or body for the container kind."}, {"سمات أو جسم لا يناسبان نوع الحاوية."},
        {"Check the container's docs for its required fields."}, {"راجع توثيق الحاوية للحقول المطلوبة."}, "", ""});
    add(C::E0015_UnknownContainer, {
        "The `@name` block is not a known container/block kind.", "الكتلة `@name` ليست نوع حاوية/كتلة معروفاً.",
        {"Typo in the block name.", "The library that defines this block is not loaded."},
        {"خطأ إملائي في اسم الكتلة.", "المكتبة التي تعرّف هذه الكتلة غير محمَّلة."},
        {"Use the suggested name.", "Import the library that provides it."}, {"استعمل الاسم المقترح.", "استورد المكتبة التي تقدّمها."}, "", ""});
    add(C::E0016_InvalidProperty, {
        "A property or attribute is not allowed here.", "خاصية أو سمة غير مسموحة هنا.",
        {"The capability policy of this unit forbids it.", "A property valid for another kind of object."},
        {"سياسة القدرات لهذه الوحدة تمنعها.", "خاصية صالحة لنوع آخر من الكائنات."},
        {"Remove it or declare the needed capability."}, {"احذفها أو صرّح بالقدرة اللازمة."}, "", ""});
    add(C::E0017_UndefinedProperty, {
        "The object has no property with this name.", "الكائن لا يملك خاصية بهذا الاسم.",
        {"Misspelled key.", "The key was never set on this map/object.", "Reading a property of `nil`."},
        {"مفتاح مكتوب بخطأ.", "المفتاح لم يُضبط أصلاً على هذا القاموس/الكائن.", "قراءة خاصية من `nil`."},
        {"Print the object to see its real keys.", "Set the key first, or check for it before reading."},
        {"اطبع الكائن لترى مفاتيحه الفعلية.", "اضبط المفتاح أولاً أو تحقّق من وجوده قبل القراءة."}, "", ""});
    add(C::E0019_SchemaViolation, {
        "Data does not satisfy the declared schema.", "البيانات لا تحقّق المخطَّط المصرَّح.",
        {"A required field is missing.", "A field has the wrong type or a value outside the allowed rule."},
        {"حقل مطلوب مفقود.", "حقل نوعه خاطئ أو قيمته خارج القاعدة المسموحة."},
        {"Fix the data, or update the schema if the rule changed."}, {"صحّح البيانات، أو حدّث المخطَّط إن تغيّرت القاعدة."}, "", ""});
    add(C::E0021_InvalidIndex, {
        "An index points outside the list/text.", "فهرس يشير إلى خارج القائمة/النص.",
        {"Indexes start at 0: the last valid index is `len - 1`.", "The list is shorter than expected (empty after a filter, failed load).", "A loop runs one step too far."},
        {"الفهرس يبدأ من 0: آخر فهرس صالح هو `len - 1`.", "القائمة أقصر من المتوقع (فارغة بعد تصفية أو تحميل فاشل).", "حلقة تتجاوز بخطوة واحدة."},
        {"Check the length before indexing.", "Use `len(list) - 1` for the last element."},
        {"تحقّق من الطول قبل الفهرسة.", "استعمل `len(list) - 1` لآخر عنصر."},
        "let arr = [1, 2, 3];\nprint arr[10];", "let arr = [1, 2, 3];\nprint arr[2];"});
    add(C::E0026_AsyncError, {
        "An asynchronous operation failed.", "فشلت عملية غير متزامنة.",
        {"A task threw an error that nobody awaited.", "A timeout or cancellation."},
        {"مهمة رمت خطأً لم ينتظره أحد.", "انتهاء مهلة أو إلغاء."},
        {"Wrap the awaited call in `try`/`catch`."}, {"غلّف الاستدعاء المنتظَر بـ `try`/`catch`."}, "", ""});
    add(C::E0027_AwaitOutsideAsync, {
        "`await` was used outside an `async` function.", "استُعمل `await` خارج دالة `async`.",
        {"The enclosing function is not declared `async`."}, {"الدالة المحيطة غير مصرَّح عنها `async`."},
        {"Declare the function `async`, or call it without `await`."}, {"صرّح عن الدالة `async`، أو استدعها دون `await`."}, "", ""});
    add(C::E0028_ImportError, {
        "An import could not be completed.", "تعذّر إتمام استيراد.",
        {"The imported name does not exist in that file.", "The file has an error of its own (see `caused by`)."},
        {"الاسم المستورَد غير موجود في ذلك الملف.", "الملف نفسه فيه خطأ (انظر `caused by`)."},
        {"Check the exported names.", "Fix the error inside the imported file first."}, {"راجع الأسماء المصدَّرة.", "أصلح الخطأ داخل الملف المستورَد أولاً."}, "", ""});
    add(C::E0029_ModuleNotFound, {
        "The file/module to import was not found.", "ملف/وحدة الاستيراد غير موجودة.",
        {"Wrong relative path or file name (case matters on Linux/Android).", "The package is not installed."},
        {"مسار نسبي أو اسم ملف خاطئ (حالة الأحرف مهمة على لينكس/أندرويد).", "الحزمة غير مثبَّتة."},
        {"Check the path relative to the importing file.", "Install the package with `rin pkg`."}, {"تحقّق من المسار نسبةً لملف الاستيراد.", "ثبّت الحزمة بـ `rin pkg`."}, "", ""});
    add(C::E0030_CircularDependency, {
        "Files import each other in a loop.", "ملفات تستورد بعضها في حلقة.",
        {"A imports B and B imports A (directly or through others)."}, {"A يستورد B و B يستورد A (مباشرةً أو عبر غيرهما)."},
        {"Move the shared code into a third file both import."}, {"انقل الكود المشترك إلى ملف ثالث يستورده الاثنان."}, "", ""});
    add(C::E0035_RuntimeError, {
        "The program failed while running.", "فشل البرنامج أثناء التشغيل.",
        {"A native function rejected its input.", "An uncaught `throw`.", "An unexpected state (see reason)."},
        {"دالة أصلية رفضت مدخلها.", "`throw` لم يُلتقَط.", "حالة غير متوقعة (انظر reason)."},
        {"Read the reason line.", "Wrap risky code in `try { ... } catch (e) { ... }`."}, {"اقرأ سطر reason.", "غلّف الكود المحفوف بالمخاطر بـ `try { ... } catch (e) { ... }`."}, "", ""});
    add(C::E0036_IOFailure, {
        "Reading or writing a file/stream failed.", "فشلت قراءة أو كتابة ملف/مجرى.",
        {"The path does not exist or is misspelled.", "No permission (Android storage permission, read-only folder).", "The disk is full or the file is locked."},
        {"المسار غير موجود أو مكتوب خطأً.", "لا صلاحية (إذن التخزين في أندرويد، مجلد للقراءة فقط).", "القرص ممتلئ أو الملف مقفول."},
        {"Verify the path exists.", "Grant storage permission or use the app's own folder."}, {"تأكد أن المسار موجود.", "امنح إذن التخزين أو استعمل مجلد التطبيق."}, "", ""});
    add(C::E0037_NetworkError, {
        "A network request failed.", "فشل طلب شبكة.",
        {"No internet connection.", "Wrong URL, DNS failure or server down.", "Timeout, or TLS/certificate problem."},
        {"لا يوجد اتصال بالإنترنت.", "عنوان خاطئ أو فشل DNS أو الخادم متوقف.", "انتهاء المهلة أو مشكلة TLS/الشهادة."},
        {"Check connectivity and the URL.", "Retry with a longer timeout."}, {"تحقّق من الاتصال والعنوان.", "أعد المحاولة بمهلة أطول."}, "", ""});
    add(C::E0038_PackageError, {
        "A package operation failed.", "فشلت عملية على حزمة.",
        {"Broken or missing manifest (`rin.toml`).", "Version conflict between dependencies."},
        {"ملف البيان (`rin.toml`) مفقود أو تالف.", "تعارض إصدارات بين الاعتماديات."},
        {"Validate the manifest.", "Relax or align the conflicting versions."}, {"تحقّق من البيان.", "خفّف أو وحّد الإصدارات المتعارضة."}, "", ""});
    add(C::E0040_UnsupportedFeature, {
        "This feature is not supported in this context/build.", "هذه الميزة غير مدعومة في هذا السياق/الإصدار.",
        {"The native compiler (`rin build`) supports only a subset of the language.", "The platform lacks the capability."},
        {"المترجم الأصلي (`rin build`) يدعم مجموعة فرعية فقط من اللغة.", "المنصة تفتقر للقدرة."},
        {"Run with the interpreter (`rin run`) instead.", "Use an alternative feature."}, {"شغّل بالمفسّر (`rin run`) بدلاً من ذلك.", "استعمل ميزة بديلة."}, "", ""});
    add(C::E0041_MissingDependency, {
        "A `requires X;` points to something that does not exist.", "`requires X;` تشير إلى شيء غير موجود.",
        {"X is misspelled or was removed."}, {"X مكتوب خطأً أو حُذف."},
        {"Define X or fix the name."}, {"عرّف X أو صحّح الاسم."}, "", ""});
    add(C::E0042_InvalidSql, {
        "An RCSQL query has a syntax error or a forbidden symbol.", "استعلام RCSQL فيه خطأ نحوي أو رمز ممنوع.",
        {"Using a symbol outside the allowed list (`/ : & () #`).", "Unbalanced quotes or parentheses."},
        {"استعمال رمز خارج القائمة المسموحة (`/ : & () #`).", "علامات اقتباس أو أقواس غير متوازنة."},
        {"Simplify the query and re-add parts one by one."}, {"بسّط الاستعلام وأعد إضافة أجزائه واحداً واحداً."}, "", ""});
    add(C::E0043_FrozenVariable, {
        "A `stone` variable is frozen and cannot change.", "المتغيّر `stone` مُجمَّد ولا يتغيّر.",
        {"Assigning or modifying (`x = ...`, `x.field = ...`, `x[i] = ...`) a `stone`."},
        {"إسناد أو تعديل (`x = ...`، `x.field = ...`، `x[i] = ...`) على `stone`."},
        {"Declare it with `let` if it must change.", "Or create a modified copy in a new variable."},
        {"صرّح عنه بـ `let` إن كان يجب أن يتغيّر.", "أو أنشئ نسخة معدَّلة في متغيّر جديد."}, "", ""});
    add(C::E0044_RangeViolation, {
        "A `gauge ... strict` got a value outside its range.", "`gauge ... strict` استلم قيمة خارج مداه.",
        {"The computed value overflows `within A to B`.", "The gauge holds non-numbers, or the range is empty."},
        {"القيمة المحسوبة تتجاوز `within A to B`.", "المقياس يحمل غير الأرقام، أو المدى فارغ."},
        {"Clamp before assigning, or drop `strict` to clamp automatically (or use `wrap`)."}, {"قيّد القيمة قبل الإسناد، أو احذف `strict` ليُقيَّد تلقائياً (أو استعمل `wrap`)."}, "", ""});
    add(C::E0045_DerivedReadOnly, {
        "A `lens` is computed from other values and is read-only.", "`lens` يُحسب من قيم أخرى وهو للقراءة فقط.",
        {"Assigning to a `lens`.", "A `lens` that depends on itself."},
        {"إسناد إلى `lens`.", "`lens` يعتمد على نفسه."},
        {"Change the source variables instead.", "Break the self-reference."}, {"غيّر المتغيّرات المصدر بدلاً من ذلك.", "اكسر الاعتماد الذاتي."}, "", ""});
    add(C::E0046_LiveMisuse, {
        "A living-variable feature was used on the wrong kind of variable.", "استُعملت ميزة متغيّر حيّ على نوع خاطئ.",
        {"`undo` without a `tape`.", "`bell` on a `lens`.", "`abort` outside a `trial`."},
        {"`undo` بلا `tape`.", "`bell` على `lens`.", "`abort` خارج `trial`."},
        {"Declare the variable with the matching kind (see docs/living-variables.md)."}, {"صرّح عن المتغيّر بالنوع المناسب (انظر docs/living-variables.md)."}, "", ""});
    add(C::E0047_BellLoop, {
        "A `bell` keeps re-triggering itself.", "`bell` يعيد تفعيل نفسه بلا نهاية.",
        {"The bell body changes the variable it watches (nesting depth > 16)."}, {"جسم الجرس يغيّر المتغيّر الذي يراقبه (عمق التداخل > 16)."},
        {"Change a different variable, or guard with a condition that stops the cycle."}, {"غيّر متغيّراً آخر، أو ضع شرطاً يوقف الدورة."}, "", ""});
    add(C::E0048_LetElseFallthrough, {
        "The `else` block of `let ... else` must leave the scope.", "كتلة `else` في `let ... else` يجب أن تغادر النطاق.",
        {"The block ends without `return`/`break`/`continue`/`throw`/`abort`."}, {"الكتلة تنتهي دون `return`/`break`/`continue`/`throw`/`abort`."},
        {"End the block with one of those statements."}, {"أنهِ الكتلة بإحدى هذه العبارات."}, "", ""});
    add(C::E0049_AcceptRejected, {
        "A value was rejected by an `accept` rule.", "قيمة رفضها شرط `accept`.",
        {"The assigned value fails the condition.", "The initial value fails it and there is no `else` fallback."},
        {"القيمة المسندة لا تحقّق الشرط.", "القيمة الابتدائية لا تحقّقه ولا يوجد بديل `else`."},
        {"Assign an accepted value, or add an `else` fallback."}, {"أسنِد قيمة مقبولة، أو أضف بديل `else`."}, "", ""});
    add(C::E0050_BaseMisuse, {
        "A `base` operation was used incorrectly.", "استُعملت عملية `base` بشكل خاطئ.",
        {"`inc`/`dec` on a non-number.", "`rebase`/`rewind` on a variable that is not a `base`.", "`step` equal to zero."},
        {"`inc`/`dec` على غير رقم.", "`rebase`/`rewind` على متغيّر ليس `base`.", "`step` يساوي صفراً."},
        {"Use it on a numeric `base` variable with a non-zero step."}, {"استعملها على متغيّر `base` رقمي وبخطوة غير صفرية."}, "", ""});
    add(C::E0051_ContractViolated, {
        "A `pre`/`post` contract was broken.", "عقد `pre`/`post` نُقض.",
        {"The `pre` condition blocked the write.", "The `post` condition was false, so the change was rolled back.", "The initial value does not satisfy `post`."},
        {"شرط `pre` منع الكتابة.", "شرط `post` كان كاذباً فتُراجعت العملية.", "القيمة الابتدائية لا تحقّق `post`."},
        {"Fix the value or the contract (see docs/pre-post.md)."}, {"صحّح القيمة أو العقد (انظر docs/pre-post.md)."}, "", ""});

    add(C::W0001_UnusedVariable, {"A variable is declared but never read.", "متغيّر مصرَّح عنه ولا يُقرأ أبداً.",
        {"Leftover from earlier code.", "A typo so a different name is used later."}, {"بقايا كود سابق.", "خطأ إملائي فاستُعمل اسم آخر لاحقاً."},
        {"Delete it or use it."}, {"احذفه أو استعمله."}, "", ""});
    add(C::W0002_UnusedImport, {"An import is never used.", "استيراد لا يُستعمل.", {"The code using it was removed."}, {"الكود الذي يستعمله حُذف."},
        {"Remove the import."}, {"احذف الاستيراد."}, "", ""});
    add(C::W0003_UnreachableCode, {"Code after `return`/`break`/`throw` never runs.", "كود بعد `return`/`break`/`throw` لا يُنفَّذ أبداً.",
        {"Statements left after an early exit."}, {"عبارات بقيت بعد خروج مبكر."}, {"Delete it or move it before the exit."}, {"احذفه أو انقله قبل الخروج."}, "", ""});
    add(C::W0004_DeprecatedFeature, {"This feature is deprecated.", "هذه الميزة مهجورة.", {"A newer replacement exists."}, {"يوجد بديل أحدث."},
        {"Switch to the replacement mentioned in help."}, {"انتقل إلى البديل المذكور في help."}, "", ""});
    add(C::W0005_ShadowedVariable, {"An inner variable hides an outer one with the same name.", "متغيّر داخلي يحجب خارجياً بنفس الاسم.",
        {"A new `let` in an inner block reuses the name."}, {"`let` جديد في كتلة داخلية يعيد استعمال الاسم."}, {"Rename the inner variable."}, {"غيّر اسم المتغيّر الداخلي."}, "", ""});
    add(C::W0008_SuspiciousComparison, {"A comparison that is probably a mistake.", "مقارنة يُرجَّح أنها خطأ.",
        {"Comparing values of different types.", "Comparing a value with itself."}, {"مقارنة قيم من أنواع مختلفة.", "مقارنة قيمة بنفسها."},
        {"Check both sides of the comparison."}, {"تحقّق من طرفي المقارنة."}, "", ""});
    return m;
}

} // namespace detail

// يعيد الشرح المسجَّل للكود، أو nullptr إن لم يوجد (تبقى الرسالة الأصلية كافية).
inline const Explanation* explanationFor(Code c) {
    static const std::map<int, Explanation> table = detail::buildExplanations();
    auto it = table.find(static_cast<int>(c));
    return it == table.end() ? nullptr : &it->second;
}

} // namespace rin::diag
