// panda_deb.cpp — ar/tar/gzip
#include "panda_deb.h"

#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <set>

#include "panda_util.h"

namespace panda {

std::string gzipString(const std::string& in, int level) {
    z_stream zs{};
    if (deflateInit2(&zs, level, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) return "";
    // ترويسة gzip بلا اسم ولا وقت (قابلة لإعادة الإنتاج): mtime=0 افتراضياً في zlib عند عدم ضبط gz_header
    std::string out;
    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in.data()));
    zs.avail_in = static_cast<uInt>(in.size());
    char buf[65536];
    int rc;
    do {
        zs.next_out = reinterpret_cast<Bytef*>(buf);
        zs.avail_out = sizeof buf;
        rc = deflate(&zs, Z_FINISH);
        out.append(buf, sizeof buf - zs.avail_out);
    } while (rc == Z_OK);
    deflateEnd(&zs);
    return rc == Z_STREAM_END ? out : "";
}

namespace {

void putOctal(char* dst, size_t width, unsigned long long v) {
    // حقل رقمي ustar: width-1 رقماً ثمانياً + NUL
    std::snprintf(dst, width, "%0*llo", static_cast<int>(width - 1), v);
}

std::string tarHeader(const std::string& name, const std::string& prefix, char type, unsigned mode,
                      unsigned long long size, long long mtime, const std::string& linkName) {
    char h[512];
    std::memset(h, 0, sizeof h);
    std::memcpy(h, name.data(), std::min<size_t>(name.size(), 100));
    putOctal(h + 100, 8, mode & 07777);
    putOctal(h + 108, 8, 0);  // uid
    putOctal(h + 116, 8, 0);  // gid
    putOctal(h + 124, 12, size);
    putOctal(h + 136, 12, static_cast<unsigned long long>(mtime < 0 ? 0 : mtime));
    std::memset(h + 148, ' ', 8);
    h[156] = type;
    std::memcpy(h + 157, linkName.data(), std::min<size_t>(linkName.size(), 100));
    std::memcpy(h + 257, "ustar", 5);  // magic "ustar\0"
    h[262] = 0;
    h[263] = '0'; h[264] = '0';
    std::memcpy(h + 265, "root", 4);
    std::memcpy(h + 297, "root", 4);
    std::memcpy(h + 345, prefix.data(), std::min<size_t>(prefix.size(), 155));
    unsigned sum = 0;
    for (int i = 0; i < 512; ++i) sum += static_cast<unsigned char>(h[i]);
    std::snprintf(h + 148, 8, "%06o", sum);
    h[155] = ' ';
    return std::string(h, 512);
}

class Tar {
public:
    explicit Tar(long long mtime) : mtime_(mtime) {}
    void add(const std::string& path, char type, unsigned mode, const std::string& data, const std::string& link) {
        std::string name = path;
        if (type == '5' && (name.empty() || name.back() != '/')) name += '/';
        std::string nm = name, prefix;
        bool needLong = false;
        if (name.size() > 100) {
            // حاول التقسيم عند '/' إلى prefix(<=155) + name(<=100)
            size_t cut = std::string::npos;
            for (size_t i = 0; i < name.size(); ++i) {
                if (name[i] == '/' && i <= 155 && name.size() - i - 1 <= 100 && i + 1 < name.size()) { cut = i; }
            }
            if (cut == std::string::npos) needLong = true;
            else { prefix = name.substr(0, cut); nm = name.substr(cut + 1); }
        }
        if (link.size() > 100) needLong = true;
        if (needLong) {  // امتداد GNU ‎././@LongLink
            std::string ln = name + '\0';
            out_ += tarHeader("././@LongLink", "", 'L', 0644, ln.size(), 0, "");
            out_ += ln;
            out_.append((512 - ln.size() % 512) % 512, '\0');
            nm = name.substr(0, 100);
            prefix.clear();
        }
        out_ += tarHeader(nm, prefix, type, mode, (type == '0') ? data.size() : 0, mtime_, link);
        if (type == '0') {
            out_ += data;
            out_.append((512 - data.size() % 512) % 512, '\0');
        }
    }
    std::string finish() {
        out_.append(1024, '\0');
        return std::move(out_);
    }
private:
    long long mtime_;
    std::string out_;
};

std::string arMember(const std::string& name, const std::string& data, long long mtime) {
    char h[61];
    std::snprintf(h, sizeof h, "%-16s%-12lld%-6d%-6d%-8s%-10zu`\n", (name + "/").c_str(), mtime, 0, 0, "100644", data.size());
    std::string s(h, 60);
    s += data;
    if (data.size() % 2) s += '\n';
    return s;
}

std::string norm(const std::string& dest) {
    std::string d = dest;
    while (!d.empty() && d.front() == '.') d.erase(d.begin());
    if (d.empty() || d[0] != '/') d = "/" + d;
    while (d.size() > 1 && d.back() == '/') d.pop_back();
    return d;
}

std::string controlText(const DebSpec& spec, long long installedKb) {
    std::string out;
    bool hasSize = false;
    for (auto& kv : spec.control) {
        if (kv.first == "Installed-Size") hasSize = true;
    }
    for (auto& kv : spec.control) {
        if (kv.first == "Description") {
            // السطر الأول، ثم أسطر الاستمرار تبدأ بمسافة، والأسطر الفارغة تصبح " ."
            std::string val = kv.second;
            out += "Description:";
            size_t pos = 0;
            bool first = true;
            while (pos <= val.size()) {
                size_t nl = val.find('\n', pos);
                std::string line = val.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
                if (first) { out += " " + line + "\n"; first = false; }
                else out += " " + (line.empty() ? std::string(".") : line) + "\n";
                if (nl == std::string::npos) break;
                pos = nl + 1;
            }
        } else {
            out += kv.first + ": " + kv.second + "\n";
        }
        if (kv.first == "Architecture" && !hasSize) {
            out += "Installed-Size: " + std::to_string(installedKb) + "\n";
            hasSize = true;
        }
    }
    if (!hasSize) out += "Installed-Size: " + std::to_string(installedKb) + "\n";
    return out;
}

}  // namespace

std::string buildDeb(const DebSpec& spec, const std::string& outPath) {
    long long mt = spec.mtime;
    if (mt < 0) {
        const char* sde = std::getenv("SOURCE_DATE_EPOCH");
        mt = sde ? std::atoll(sde) : static_cast<long long>(std::time(nullptr));
    }
    // تحقق من الحقول الإلزامية
    std::map<std::string, std::string> cf(spec.control.begin(), spec.control.end());
    for (const char* req : {"Package", "Version", "Architecture", "Maintainer", "Description"})
        if (!cf.count(req) || cf[req].empty()) return std::string("حقل control إلزامي مفقود: ") + req;

    // جمع مداخل data: الملفات ثم المجلدات الأب
    struct Item { std::string path; DebEntry e; std::string data; };
    std::vector<Item> items;
    std::set<std::string> seen;
    std::set<std::string> dirs;
    std::vector<std::string> md5lines;
    unsigned long long totalBytes = 0;
    for (const auto& e : spec.entries) {
        Item it;
        it.e = e;
        it.path = norm(e.dest);
        if (e.kind == DebEntry::Dir) { dirs.insert(it.path); continue; }
        if (e.kind == DebEntry::File) {
            if (!e.srcPath.empty()) {
                if (!readFile(e.srcPath, it.data)) return "تعذّرت قراءة الملف: " + e.srcPath;
            } else it.data = e.content;
            if (e.gzip) {
                it.data = gzipString(it.data);
                if (it.data.empty()) return "فشل ضغط gzip: " + it.path;
                if (it.path.size() < 3 || it.path.compare(it.path.size() - 3, 3, ".gz") != 0) it.path += ".gz";
            }
        }
        if (!seen.insert(it.path).second) return "مسار مكرر في الحزمة: " + it.path;
        items.push_back(std::move(it));
    }
    for (const auto& it : items) {
        std::string p = it.path;
        for (size_t i = p.find('/', 1); i != std::string::npos; i = p.find('/', i + 1)) dirs.insert(p.substr(0, i));
    }
    for (const auto& d : std::set<std::string>(dirs)) {
        for (size_t i = d.find('/', 1); i != std::string::npos; i = d.find('/', i + 1)) dirs.insert(d.substr(0, i));
    }
    for (const auto& it : items) if (it.e.kind == DebEntry::File) totalBytes += it.data.size();

    // data.tar
    Tar data(mt);
    data.add(".", '5', 0755, "", "");
    for (const auto& d : dirs) data.add("." + d, '5', 0755, "", "");
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.path < b.path; });
    for (const auto& it : items) {
        if (it.e.kind == DebEntry::Symlink) data.add("." + it.path, '2', 0777, "", it.e.link);
        else {
            data.add("." + it.path, '0', it.e.mode, it.data, "");
            md5lines.push_back(md5Hex(it.data) + "  " + it.path.substr(1) + "\n");
        }
    }
    std::string dataTgz = gzipString(data.finish());
    if (dataTgz.empty()) return "فشل ضغط data.tar";

    // control.tar
    long long kb = static_cast<long long>((totalBytes + 1023) / 1024);
    Tar ctl(mt);
    ctl.add(".", '5', 0755, "", "");
    ctl.add("./control", '0', 0644, controlText(spec, kb), "");
    std::string md5s;
    for (auto& l : md5lines) md5s += l;
    if (!md5s.empty()) ctl.add("./md5sums", '0', 0644, md5s, "");
    if (!spec.conffiles.empty()) {
        std::string c;
        for (auto& f : spec.conffiles) c += norm(f) + "\n";
        ctl.add("./conffiles", '0', 0644, c, "");
    }
    for (auto& s : spec.scripts) {
        if (s.first != "preinst" && s.first != "postinst" && s.first != "prerm" && s.first != "postrm")
            return "اسم سكربت غير صالح: " + s.first;
        ctl.add("./" + s.first, '0', 0755, s.second, "");
    }
    std::string ctlTgz = gzipString(ctl.finish());
    if (ctlTgz.empty()) return "فشل ضغط control.tar";

    std::string deb = "!<arch>\n";
    deb += arMember("debian-binary", "2.0\n", mt);
    deb += arMember("control.tar.gz", ctlTgz, mt);
    deb += arMember("data.tar.gz", dataTgz, mt);
    if (!writeFile(outPath, deb, 0644)) return "تعذّرت كتابة: " + outPath;
    return "";
}

}  // namespace panda
