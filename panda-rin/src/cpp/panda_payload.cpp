// panda_payload.cpp
#include "panda_payload.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "panda_util.h"

namespace panda {

static const char kMagic[9] = "PANDAPK1";

// لو كان runtime نفسه تطبيقاً (فيه حمولة) نقتطع الحمولة القديمة ونُبقي النواة فقط.
static size_t stripExistingPayload(const std::string& bin) {
    if (bin.size() < 16 || std::memcmp(bin.data() + bin.size() - 8, kMagic, 8) != 0) return bin.size();
    uint64_t len = 0;
    for (int i = 7; i >= 0; --i) len = (len << 8) | static_cast<unsigned char>(bin[bin.size() - 16 + i]);
    if (len + 16 > bin.size()) return bin.size();
    return bin.size() - 16 - static_cast<size_t>(len);
}

std::string writeAppExecutable(const std::string& runtimePath, const std::string& outPath, const Payload& p) {
    std::string bin;
    if (!readFile(runtimePath, bin)) return "تعذّرت قراءة وقت التشغيل: " + runtimePath;
    bin.resize(stripExistingPayload(bin));
    std::string pl;
    for (const std::string* f : {&p.name, &p.version, &p.dataDir, &p.entry}) {
        if (f->find('\0') != std::string::npos) return "حقل يحتوي على NUL";
        pl += *f;
        pl.push_back('\0');
    }
    pl += p.source;
    std::string out = bin + pl;
    uint64_t len = pl.size();
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<char>((len >> (8 * i)) & 0xff));
    out.append(kMagic, 8);
    if (!writeFile(outPath, out, 0755)) return "تعذّرت كتابة: " + outPath;
    return "";
}

bool readSelfPayload(Payload& out) {
    std::string path = selfExe();
    if (path.empty()) return false;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    bool ok = false;
    do {
        if (std::fseek(f, -16, SEEK_END) != 0) break;
        unsigned char tail[16];
        if (std::fread(tail, 1, 16, f) != 16) break;
        if (std::memcmp(tail + 8, kMagic, 8) != 0) break;
        uint64_t len = 0;
        for (int i = 7; i >= 0; --i) len = (len << 8) | tail[i];
        long total = std::ftell(f);
        if (len == 0 || total < 16 || len > static_cast<uint64_t>(total) - 16) break;
        if (std::fseek(f, total - 16 - static_cast<long>(len), SEEK_SET) != 0) break;
        std::string buf(static_cast<size_t>(len), '\0');
        if (std::fread(&buf[0], 1, buf.size(), f) != buf.size()) break;
        std::string* fields[4] = {&out.name, &out.version, &out.dataDir, &out.entry};
        size_t off = 0;
        bool good = true;
        for (auto* fld : fields) {
            size_t z = buf.find('\0', off);
            if (z == std::string::npos) { good = false; break; }
            *fld = buf.substr(off, z - off);
            off = z + 1;
        }
        if (!good) break;
        out.source = buf.substr(off);
        ok = true;
    } while (false);
    std::fclose(f);
    return ok;
}

}  // namespace panda
