// panda_deb.h — كاتب حزم .deb من الصفر (ar + tar + gzip عبر zlib). لا يحتاج dpkg-deb.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace panda {

struct DebEntry {
    enum Kind { File, Dir, Symlink } kind = File;
    std::string dest;      // مسار التثبيت، مثل /usr/bin/app (يُطبَّع إلى ./usr/bin/app)
    std::string content;   // محتوى الملف (إن لم يكن srcPath)
    std::string srcPath;   // أو مسار ملف على القرص
    std::string link;      // هدف الرابط الرمزي
    unsigned mode = 0644;
    bool gzip = false;     // يضغط المحتوى ويضيف .gz للاسم (مثل changelog/man)
};

struct DebSpec {
    std::vector<std::pair<std::string, std::string>> control;  // الحقول بترتيبها
    std::vector<DebEntry> entries;
    std::vector<std::pair<std::string, std::string>> scripts;  // preinst/postinst/prerm/postrm
    std::vector<std::string> conffiles;
    long long mtime = -1;  // -1: SOURCE_DATE_EPOCH أو الآن
};

// يبني الحزمة. يعيد "" عند النجاح، وإلا رسالة الخطأ.
std::string buildDeb(const DebSpec& spec, const std::string& outPath);

std::string gzipString(const std::string& in, int level = 9);

}  // namespace panda
