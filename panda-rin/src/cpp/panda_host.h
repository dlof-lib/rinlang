// panda_host.h — الدوال الأصلية (C++) التي تُعرَض لشيفرة rin
#pragma once
#include <string>
#include <vector>

#include "rin_interpreter.h"

namespace panda {

struct HostConfig {
    std::string homeDir;                 // مجلد موارد Panda (سكربتات rin والقوالب)
    std::vector<std::string> args;       // وسائط سطر الأوامر (بعد اسم البرنامج)
    std::string exeRuntime;              // مسار وقت التشغيل الذي يُنسخ إلى التطبيقات
};

struct AppContext {
    std::string name, version, dataDir;  // dataDir = مجلد بيانات التطبيق المُثبَّتة (للقراءة)
    std::vector<std::string> args;
};

// دوال أداة البناء: panda_exec, panda_deb, panda_embed, ... (تُستعمل من سكربتات rin الخاصة بـ Panda)
void registerBuildNatives(rin::Interpreter& in, const HostConfig& cfg);

// دوال وقت تشغيل التطبيقات: app_name, app_data_dir, app_write ... (متاحة لتطبيقاتك أيضاً)
void registerAppNatives(rin::Interpreter& in, const AppContext& ctx);

int hostExitCode();                       // رمز الخروج الذي ضبطه panda_set_exit / app_exit

}  // namespace panda
