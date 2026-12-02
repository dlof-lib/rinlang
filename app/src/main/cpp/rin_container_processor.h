// ============================================================================
//  rin_container_processor.h — «معالج الحاويات»: مرحلة معالجة ثابتة لـ @container قبل التشغيل
// ============================================================================
//  يمرّ على شجرة AST بعد التحليل اللغوي وقبل التنفيذ، فيبني خطة بكل الحاويات (الاسم، النوع، المفاتيح، الأب/الأبناء،
//  الخُطّافات، الحالة، الـ slots) ويكشف مسبقاً ما كان سيفشل أو يُهمَل بصمت أثناء التشغيل:
//
//    E  easy_key مكرر لكيانين مختلفين في نفس القائمة   → كان سيفشل وقت التشغيل بـ E0014 بعد تنفيذ ما قبله
//    E  سياسة (use/need/allow/deny) غير صالحة          → نفس فحص التشغيل (validateContainerPolicy...) لكن مبكراً
//    W  mask مكرر لكيانين مختلفين                     → التشغيل يدهس الأول بصمت
//    W  خُطّاف on update بلا أي state في الحاوية      → لن يُطلَق أبداً (يُطلَق فقط عند إسناد حقل state)
//    W  خُطّاف معرَّف أكثر من مرة                    → الأخير يغلب بصمت
//
//  استشاري تماماً: لا يغيّر الشجرة ولا يمنع التشغيل ولا يغيّر أي سلوك؛ يعرض ما سيحدث فقط. بلا اعتماد على Interpreter.
// ============================================================================
#pragma once
#include "rin_ast.h"
#include <string>
#include <vector>

namespace rin::cproc {

struct Entity {
    enum class Type { Container, Make, Group, Volume } type = Type::Container;
    std::string name, kind, easyKey, mask;   // kind: وسم موحَّد مثل container.data
    int line = 0;
    int parent = -1;                          // فهرس الأب في Plan::entities أو -1
    int depth = 0;
    bool hasPolicy = false;
    std::vector<std::string> hooks, states, slots;
};

struct Issue {
    enum class Severity { Error, Warning } severity = Severity::Warning;
    int line = 0;
    std::string code, message;
};

struct Plan {
    std::vector<Entity> entities;
    std::vector<Issue> issues;
    bool hasErrors() const;
    std::string render() const;   // الخطة كاملة (شجرة + مشاكل)
    std::string notices() const;  // أسطر ⚠️ للمشاكل فقط (فارغ إن لا مشاكل)
};

Plan process(const std::vector<StmtPtr>& program);

} // namespace rin::cproc
