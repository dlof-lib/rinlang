// panda_util.cpp
#include "panda_util.h"

#include <dirent.h>
#include <elf.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace panda {

// ---------------------------------------------------------------- ملفات
bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool writeFile(const std::string& path, const std::string& data, unsigned mode) {
    std::string d = dirName(path);
    if (!d.empty() && d != "." && !isDir(d)) mkdirP(d);
    std::string tmp = path + ".panda-tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!f) return false;
    }
    if (::chmod(tmp.c_str(), mode) != 0) { ::unlink(tmp.c_str()); return false; }
    if (::rename(tmp.c_str(), path.c_str()) != 0) { ::unlink(tmp.c_str()); return false; }
    return true;
}

bool pathExists(const std::string& p) { struct stat st; return ::lstat(p.c_str(), &st) == 0; }
bool isDir(const std::string& p) { struct stat st; return ::stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode); }
bool isFile(const std::string& p) { struct stat st; return ::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode); }
bool isExecutable(const std::string& p) { return isFile(p) && ::access(p.c_str(), X_OK) == 0; }

bool mkdirP(const std::string& p) {
    if (p.empty()) return false;
    if (isDir(p)) return true;
    std::string cur;
    size_t i = 0;
    if (p[0] == '/') { cur = "/"; i = 1; }
    while (i <= p.size()) {
        size_t j = p.find('/', i);
        if (j == std::string::npos) j = p.size();
        std::string part = p.substr(i, j - i);
        if (!part.empty()) {
            if (!cur.empty() && cur.back() != '/') cur += '/';
            cur += part;
            if (!isDir(cur) && ::mkdir(cur.c_str(), 0755) != 0 && errno != EEXIST) return false;
        }
        i = j + 1;
    }
    return isDir(p);
}

bool copyFile(const std::string& src, const std::string& dst) {
    std::string data;
    if (!readFile(src, data)) return false;
    struct stat st;
    unsigned mode = 0644;
    if (::stat(src.c_str(), &st) == 0) mode = st.st_mode & 07777;
    return writeFile(dst, data, mode);
}

bool copyTree(const std::string& src, const std::string& dst) {
    if (isFile(src)) return copyFile(src, dst);
    if (!isDir(src)) return false;
    if (!mkdirP(dst)) return false;
    for (const auto& n : listDir(src)) {
        if (!copyTree(src + "/" + n, dst + "/" + n)) return false;
    }
    return true;
}

bool removeTree(const std::string& p) {
    std::string a = absPath(p);
    if (a.empty() || a == "/" || a.size() < 3) return false;  // حماية
    struct stat st;
    if (::lstat(p.c_str(), &st) != 0) return true;
    if (S_ISDIR(st.st_mode)) {
        for (const auto& n : listDir(p)) removeTree(p + "/" + n);
        return ::rmdir(p.c_str()) == 0;
    }
    return ::unlink(p.c_str()) == 0;
}

bool chmodPath(const std::string& p, unsigned mode) { return ::chmod(p.c_str(), mode) == 0; }

std::vector<std::string> listDir(const std::string& p) {
    std::vector<std::string> out;
    DIR* d = ::opendir(p.c_str());
    if (!d) return out;
    while (auto* e = ::readdir(d)) {
        std::string n = e->d_name;
        if (n == "." || n == "..") continue;
        out.push_back(n);
    }
    ::closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

static void walkInto(const std::string& root, const std::string& rel, std::vector<std::string>& out) {
    std::string base = rel.empty() ? root : root + "/" + rel;
    for (const auto& n : listDir(base)) {
        std::string r = rel.empty() ? n : rel + "/" + n;
        struct stat st;
        if (::lstat((root + "/" + r).c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) walkInto(root, r, out);
        else if (S_ISREG(st.st_mode)) out.push_back(r);
    }
}
std::vector<std::string> walkFiles(const std::string& root) {
    std::vector<std::string> out;
    walkInto(root, "", out);
    std::sort(out.begin(), out.end());
    return out;
}

std::string cwd() {
    char buf[PATH_MAX];
    return ::getcwd(buf, sizeof buf) ? buf : ".";
}

std::string absPath(const std::string& p) {
    std::string full = (!p.empty() && p[0] == '/') ? p : cwd() + "/" + p;
    std::vector<std::string> parts;
    std::stringstream ss(full);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (seg.empty() || seg == ".") continue;
        if (seg == "..") { if (!parts.empty()) parts.pop_back(); continue; }
        parts.push_back(seg);
    }
    std::string out;
    for (auto& s : parts) out += "/" + s;
    return out.empty() ? "/" : out;
}

std::string getEnv(const std::string& k, const std::string& def) {
    const char* v = std::getenv(k.c_str());
    return v ? v : def;
}

std::string selfExe() {
    char buf[PATH_MAX];
    ssize_t n = ::readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n <= 0) return "";
    buf[n] = 0;
    return buf;
}

std::string dirName(const std::string& p) {
    size_t i = p.find_last_of('/');
    if (i == std::string::npos) return ".";
    if (i == 0) return "/";
    return p.substr(0, i);
}
std::string baseName(const std::string& p) {
    size_t i = p.find_last_of('/');
    return i == std::string::npos ? p : p.substr(i + 1);
}
std::string homeDir() { return getEnv("HOME", "/tmp"); }
std::string dataHome() { auto x = getEnv("XDG_DATA_HOME"); return x.empty() ? homeDir() + "/.local/share" : x; }
std::string configHome() { auto x = getEnv("XDG_CONFIG_HOME"); return x.empty() ? homeDir() + "/.config" : x; }

long long fileSize(const std::string& p) {
    struct stat st;
    return ::stat(p.c_str(), &st) == 0 ? static_cast<long long>(st.st_size) : -1;
}

std::string hostArch() {
    struct utsname u;
    std::string m = ::uname(&u) == 0 ? u.machine : "x86_64";
    if (m == "x86_64") return "amd64";
    if (m == "aarch64" || m == "arm64") return "arm64";
    if (m == "i686" || m == "i386") return "i386";
    if (m.rfind("armv7", 0) == 0) return "armhf";
    if (m == "riscv64") return "riscv64";
    if (m == "ppc64le") return "ppc64el";
    if (m == "s390x") return "s390x";
    return m;
}

bool lookPath(const std::string& prog, std::string& found) {
    if (prog.find('/') != std::string::npos) { found = prog; return isExecutable(prog); }
    std::stringstream ss(getEnv("PATH", "/usr/local/bin:/usr/bin:/bin"));
    std::string dir;
    while (std::getline(ss, dir, ':')) {
        if (dir.empty()) continue;
        std::string c = dir + "/" + prog;
        if (isExecutable(c)) { found = c; return true; }
    }
    return false;
}

// ---------------------------------------------------------------- عمليات
RunResult runProcess(const std::vector<std::string>& argv, const std::string& workDir, bool capture,
                     const std::string& stdinData) {
    RunResult r;
    if (argv.empty()) return r;
    int po[2] = {-1, -1}, pe[2] = {-1, -1}, pi[2] = {-1, -1};
    if (capture) {
        if (::pipe(po) != 0 || ::pipe(pe) != 0) return r;
    }
    bool feed = !stdinData.empty();
    if (feed && ::pipe(pi) != 0) return r;
    std::fflush(stdout);
    std::fflush(stderr);
    pid_t pid = ::fork();
    if (pid < 0) return r;
    if (pid == 0) {
        if (!workDir.empty() && ::chdir(workDir.c_str()) != 0) _exit(126);
        if (capture) {
            ::dup2(po[1], 1); ::dup2(pe[1], 2);
            ::close(po[0]); ::close(po[1]); ::close(pe[0]); ::close(pe[1]);
        }
        if (feed) { ::dup2(pi[0], 0); ::close(pi[0]); ::close(pi[1]); }
        else if (capture) { int dn = ::open("/dev/null", O_RDONLY); if (dn >= 0) { ::dup2(dn, 0); ::close(dn); } }
        std::vector<char*> av;
        for (auto& s : argv) av.push_back(const_cast<char*>(s.c_str()));
        av.push_back(nullptr);
        ::execvp(av[0], av.data());
        _exit(127);
    }
    r.started = true;
    if (feed) {
        ::close(pi[0]);
        signal(SIGPIPE, SIG_IGN);
        size_t off = 0;
        while (off < stdinData.size()) {
            ssize_t n = ::write(pi[1], stdinData.data() + off, stdinData.size() - off);
            if (n <= 0) break;
            off += static_cast<size_t>(n);
        }
        ::close(pi[1]);
    }
    if (capture) {
        ::close(po[1]); ::close(pe[1]);
        char buf[8192];
        bool o = true, e = true;
        while (o || e) {
            fd_set fds; FD_ZERO(&fds);
            int mx = -1;
            if (o) { FD_SET(po[0], &fds); mx = std::max(mx, po[0]); }
            if (e) { FD_SET(pe[0], &fds); mx = std::max(mx, pe[0]); }
            if (::select(mx + 1, &fds, nullptr, nullptr, nullptr) < 0) { if (errno == EINTR) continue; break; }
            if (o && FD_ISSET(po[0], &fds)) { ssize_t n = ::read(po[0], buf, sizeof buf); if (n > 0) r.out.append(buf, static_cast<size_t>(n)); else o = false; }
            if (e && FD_ISSET(pe[0], &fds)) { ssize_t n = ::read(pe[0], buf, sizeof buf); if (n > 0) r.err.append(buf, static_cast<size_t>(n)); else e = false; }
        }
        ::close(po[0]); ::close(pe[0]);
    }
    int st = 0;
    while (::waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    if (WIFEXITED(st)) r.code = WEXITSTATUS(st);
    else if (WIFSIGNALED(st)) r.code = 128 + WTERMSIG(st);
    return r;
}

// ---------------------------------------------------------------- MD5
namespace {
struct Md5 {
    uint32_t a0 = 0x67452301, b0 = 0xefcdab89, c0 = 0x98badcfe, d0 = 0x10325476;
    static uint32_t rol(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }
    void block(const unsigned char* p) {
        static const uint32_t K[64] = {
            0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
            0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
            0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
            0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
            0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
            0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
            0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
            0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
        static const int S[64] = {7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
                                  4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21};
        uint32_t M[16];
        for (int i = 0; i < 16; ++i)
            M[i] = p[i*4] | (p[i*4+1] << 8) | (p[i*4+2] << 16) | (static_cast<uint32_t>(p[i*4+3]) << 24);
        uint32_t A = a0, B = b0, C = c0, D = d0;
        for (int i = 0; i < 64; ++i) {
            uint32_t F; int g;
            if (i < 16) { F = (B & C) | (~B & D); g = i; }
            else if (i < 32) { F = (D & B) | (~D & C); g = (5*i + 1) % 16; }
            else if (i < 48) { F = B ^ C ^ D; g = (3*i + 5) % 16; }
            else { F = C ^ (B | ~D); g = (7*i) % 16; }
            F = F + A + K[i] + M[g];
            A = D; D = C; C = B; B = B + rol(F, S[i]);
        }
        a0 += A; b0 += B; c0 += C; d0 += D;
    }
};
}  // namespace

std::string md5Hex(const std::string& data) {
    Md5 m;
    std::string msg = data;
    uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    msg.push_back(static_cast<char>(0x80));
    while (msg.size() % 64 != 56) msg.push_back(0);
    for (int i = 0; i < 8; ++i) msg.push_back(static_cast<char>((bits >> (8 * i)) & 0xff));
    for (size_t o = 0; o < msg.size(); o += 64) m.block(reinterpret_cast<const unsigned char*>(msg.data()) + o);
    char buf[33];
    uint32_t v[4] = {m.a0, m.b0, m.c0, m.d0};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) std::snprintf(buf + (i*4 + j)*2, 3, "%02x", (v[i] >> (8*j)) & 0xff);
    return std::string(buf, 32);
}

// ---------------------------------------------------------------- SHA-256
std::string sha256Hex(const std::string& data) {
    static const uint32_t k[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    std::string msg = data;
    uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    msg.push_back(static_cast<char>(0x80));
    while (msg.size() % 64 != 56) msg.push_back(0);
    for (int i = 7; i >= 0; --i) msg.push_back(static_cast<char>((bits >> (8 * i)) & 0xff));
    auto ror = [](uint32_t x, int c) { return (x >> c) | (x << (32 - c)); };
    for (size_t o = 0; o < msg.size(); o += 64) {
        const unsigned char* p = reinterpret_cast<const unsigned char*>(msg.data()) + o;
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (static_cast<uint32_t>(p[i*4]) << 24) | (p[i*4+1] << 16) | (p[i*4+2] << 8) | p[i*4+3];
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = ror(w[i-15], 7) ^ ror(w[i-15], 18) ^ (w[i-15] >> 3);
            uint32_t s1 = ror(w[i-2], 17) ^ ror(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = ror(e, 6) ^ ror(e, 11) ^ ror(e, 25);
            uint32_t ch = (e & f) ^ (~e & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = ror(a, 2) ^ ror(a, 13) ^ ror(a, 22);
            uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + mj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    char buf[65];
    for (int i = 0; i < 8; ++i) std::snprintf(buf + i*8, 9, "%08x", h[i]);
    return std::string(buf, 64);
}

// ---------------------------------------------------------------- ELF
ElfInfo scanElf(const std::string& path) {
    ElfInfo info;
    std::string d;
    if (!readFile(path, d) || d.size() < sizeof(Elf64_Ehdr)) return info;
    auto* eh = reinterpret_cast<const Elf64_Ehdr*>(d.data());
    if (std::memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0 || eh->e_ident[EI_CLASS] != ELFCLASS64) return info;
    if (eh->e_phoff == 0 || eh->e_phoff + static_cast<uint64_t>(eh->e_phnum) * sizeof(Elf64_Phdr) > d.size()) return info;
    auto* ph = reinterpret_cast<const Elf64_Phdr*>(d.data() + eh->e_phoff);
    auto vaddrToOff = [&](uint64_t va, uint64_t& off) {
        for (int i = 0; i < eh->e_phnum; ++i)
            if (ph[i].p_type == PT_LOAD && va >= ph[i].p_vaddr && va < ph[i].p_vaddr + ph[i].p_filesz) {
                off = va - ph[i].p_vaddr + ph[i].p_offset;
                return off < d.size();
            }
        return false;
    };
    const Elf64_Phdr* dyn = nullptr;
    for (int i = 0; i < eh->e_phnum; ++i) if (ph[i].p_type == PT_DYNAMIC) dyn = &ph[i];
    if (!dyn || dyn->p_offset + dyn->p_filesz > d.size()) { info.ok = true; return info; }  // ثابت (static)
    auto* dt = reinterpret_cast<const Elf64_Dyn*>(d.data() + dyn->p_offset);
    size_t nd = dyn->p_filesz / sizeof(Elf64_Dyn);
    uint64_t strtab = 0, verneed = 0, verneednum = 0;
    std::vector<uint64_t> neededOff;
    for (size_t i = 0; i < nd && dt[i].d_tag != DT_NULL; ++i) {
        switch (dt[i].d_tag) {
            case DT_NEEDED: neededOff.push_back(dt[i].d_un.d_val); break;
            case DT_STRTAB: strtab = dt[i].d_un.d_ptr; break;
            case DT_VERNEED: verneed = dt[i].d_un.d_ptr; break;
            case DT_VERNEEDNUM: verneednum = dt[i].d_un.d_val; break;
        }
    }
    uint64_t sOff = 0;
    if (!strtab || !vaddrToOff(strtab, sOff)) return info;
    auto str = [&](uint64_t o) -> std::string {
        if (sOff + o >= d.size()) return "";
        return std::string(d.c_str() + sOff + o);
    };
    for (auto o : neededOff) info.needed.push_back(str(o));
    uint64_t vOff = 0;
    if (verneed && vaddrToOff(verneed, vOff)) {
        std::vector<int> best;
        uint64_t cur = vOff;
        for (uint64_t n = 0; n < verneednum && cur + sizeof(Elf64_Verneed) <= d.size(); ++n) {
            auto* vn = reinterpret_cast<const Elf64_Verneed*>(d.data() + cur);
            uint64_t a = cur + vn->vn_aux;
            for (unsigned k = 0; k < vn->vn_cnt && a + sizeof(Elf64_Vernaux) <= d.size(); ++k) {
                auto* va = reinterpret_cast<const Elf64_Vernaux*>(d.data() + a);
                std::string nm = str(va->vna_name);
                if (nm.rfind("GLIBC_", 0) == 0 && nm != "GLIBC_PRIVATE") {
                    std::vector<int> v;
                    std::stringstream ss(nm.substr(6));
                    std::string t;
                    while (std::getline(ss, t, '.')) v.push_back(std::atoi(t.c_str()));
                    if (best.empty() || v > best) best = v;
                }
                if (!va->vna_next) break;
                a += va->vna_next;
            }
            if (!vn->vn_next) break;
            cur += vn->vn_next;
        }
        for (size_t i = 0; i < best.size(); ++i) info.maxGlibc += (i ? "." : "") + std::to_string(best[i]);
    }
    info.ok = true;
    return info;
}

}  // namespace panda
