# نظام الأخطاء: بطاقة Rin
- عارض جديد `renderRich` (إطار ╭─ │ ╰─، ترويسة بكود وعنوان بشري، سهم ━ مع تسمية، أقسام reason/expected/found/help، مواقع ثانوية، ألوان اختيارية، ASCII، عربي). التفاصيل: docs/ERROR_SYSTEM.md.
- `renderPlain` يختار تلقائياً: بطاقة على الطرفية/أندرويد، والنمط القديم عند التوجيه لملف (`RIN_ERR_STYLE`).
- سهم دقيق في أخطاء وقت التشغيل، ومحاذاة صحيحة تحت UTF-8 (الأعمدة بايتات).
- محرك الاقتراحات: يتجاهل الحالة، تبديل حرفين، UTF-8، بادئة مشتركة، بلا ضجيج للأسماء القصيرة.
- `DiagnosticEngine`: إسقاط المكرّر، سقف أخطاء، ترتيب القراءة. أخطاء قديمة وuncaught throw تُرفع إلى Diagnostic.
- Kotlin: `RinDiagnosticRenderer` بنفس الشكل + حقول title/category/label، وتلوين البطاقة في التطبيق (`RinDiagnosticColors`/`RinDiagnosticSpannable`): الخطأ أحمر، التحذير أصفر، الملاحظة سماوي، المساعدة أخضر.
- شرح الأخطاء: قاعدة معرفة (diagnostic_explain.h) بأسباب شائعة + إصلاح + أمثلة لنحو 50 كوداً، قسم `common causes` في البطاقة، أمر `rin explain [CODE] [--ar]`، وحقول causes/fixes في JSON وKotlin.
