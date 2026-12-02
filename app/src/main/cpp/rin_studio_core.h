// rin_studio_core.h — يربط مسار تشغيل RinStudio (jni_bridge.cpp) بالمعالج المسبق RinPP (rin_preproc.h).
// بلا JNI عمداً كي يُختبَر على لينكس بنفس مصادر المحرّك.
#pragma once
#include "rin_ast.h"
#include <string>
#include <vector>

namespace rin_studio {

// يُستدعى قبل بناء rin::Lexer في كل تشغيل. المعالج المسبق كان يعمل أصلاً داخل الـ Lexer، لكنه لم يكن يعرف
// أين مجلد المشروع، فكان `RIN___include "x.rin"` يفشل في التطبيق (يعمل في الـ CLI فقط). هنا يُضاف [baseDir]
// إلى مجلدات البحث (-I) فيُحلّ التضمين نسبةً لجذر المشروع. لا يغيّر أي سلوك آخر.
void beginRun(const std::string& baseDir);

// معالج الحاويات (rin_container_processor.h): يمرّ على البرنامج المحلَّل قبل تنفيذه ويعيد أسطر ⚠️ لما سيفشل أو يُهمَل بصمت
// في الحاويات (easy_key/mask مكرر، سياسة غير صالحة، on update بلا state...). فارغ إن لا مشاكل. استشاري: لا يمنع ولا يغيّر شيئاً.
std::string containerNotices(const std::vector<rin::StmtPtr>& program);

} // namespace rin_studio
