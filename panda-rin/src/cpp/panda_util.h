// panda_util.h — أدوات النظام: ملفات، مسارات، تشغيل عمليات، MD5، قراءة ELF
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace panda {

// ---- ملفات ومسارات ----
bool readFile(const std::string& path, std::string& out);
bool writeFile(const std::string& path, const std::string& data, unsigned mode = 0644);
bool pathExists(const std::string& p);
bool isDir(const std::string& p);
bool isFile(const std::string& p);
bool isExecutable(const std::string& p);
bool mkdirP(const std::string& p);                   // mkdir -p
bool copyFile(const std::string& src, const std::string& dst);  // يحفظ صلاحيات التنفيذ
bool copyTree(const std::string& src, const std::string& dst);
bool removeTree(const std::string& p);               // rm -rf (يرفض "/" والمسارات الفارغة)
bool chmodPath(const std::string& p, unsigned mode);
std::vector<std::string> listDir(const std::string& p);          // أسماء مرتبة (بدون . و ..)
std::vector<std::string> walkFiles(const std::string& root);     // مسارات نسبية لكل الملفات، مرتبة
std::string absPath(const std::string& p);
std::string cwd();
std::string getEnv(const std::string& k, const std::string& def = "");
std::string selfExe();                               // /proc/self/exe
std::string dirName(const std::string& p);
std::string baseName(const std::string& p);
std::string homeDir();
std::string dataHome();                              // $XDG_DATA_HOME أو ~/.local/share
std::string configHome();                            // $XDG_CONFIG_HOME أو ~/.config
long long fileSize(const std::string& p);
std::string hostArch();                              // اسم المعمارية بصياغة Debian: amd64, arm64, ...
bool lookPath(const std::string& prog, std::string& found);

// ---- عمليات ----
struct RunResult { int code = -1; std::string out, err; bool started = false; };
// يشغّل argv مباشرة (بلا shell). capture=false: يرث الطرفية ويبثّ حياً.
RunResult runProcess(const std::vector<std::string>& argv, const std::string& workDir = "",
                     bool capture = true, const std::string& stdinData = "");

// ---- تجزئة ----
std::string md5Hex(const std::string& data);
std::string sha256Hex(const std::string& data);

// ---- ELF: المكتبات المطلوبة وأعلى إصدار glibc مستعمل ----
struct ElfInfo { bool ok = false; std::vector<std::string> needed; std::string maxGlibc; };
ElfInfo scanElf(const std::string& path);

}  // namespace panda
