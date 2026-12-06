// panda_payload.h — حمولة تطبيق Panda داخل الملف التنفيذي
//
// تطبيق Panda "قائم بذاته" = نسخة من وقت التشغيل (panda نفسه) + حمولة ملحقة في آخره:
//
//   [حقول مفصولة بـ \0: name, version, datadir, entry, source] [u64 طول الحمولة LE] ["PANDAPK1"]
//
// الملف التنفيذي بلا هذا الذيل يتصرّف كأداة البناء panda.
#pragma once
#include <string>

namespace panda {

struct Payload {
    std::string name, version, dataDir, entry, source;
};

// يكتب runtime + الحمولة إلى outPath (صلاحيات 755). يعيد "" عند النجاح.
std::string writeAppExecutable(const std::string& runtimePath, const std::string& outPath, const Payload& p);

// يقرأ الحمولة من الملف التنفيذي نفسه إن وُجدت.
bool readSelfPayload(Payload& out);

}  // namespace panda
