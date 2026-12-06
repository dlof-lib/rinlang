// panda_host.cpp — ربط C++ ↔ rin عبر Interpreter::registerHostNative
#include "panda_host.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

#include "diagnostics/diagnostic_engine.h"
#include "diagnostics/diagnostic_renderer.h"
#include "diagnostics/source_manager.h"
#include "panda_deb.h"
#include "panda_payload.h"
#include "panda_util.h"
#include "rin_lexer.h"
#include "rin_parser.h"

namespace panda {

using rin::Value;
using Args = std::vector<Value>;

namespace {

int g_exit = 0;

[[noreturn]] void fail(const std::string& fn, const std::string& msg, int line) {
    throw rin::RinError(fn + ": " + msg, line);
}

void need(const char* fn, const Args& a, size_t lo, size_t hi, int line) {
    if (a.size() < lo || a.size() > hi)
        fail(fn, "expects " + (lo == hi ? std::to_string(lo) : std::to_string(lo) + ".." + std::to_string(hi)) +
                     " argument(s), got " + std::to_string(a.size()), line);
}

std::string str(const Args& a, size_t i, const char* fn, int line) {
    if (i >= a.size() || a[i].type != Value::Type::STRING) fail(fn, "argument " + std::to_string(i + 1) + " must be a string", line);
    return a[i].str;
}

Value S(std::string s) { return Value::string(std::move(s)); }
Value N(double n) { return Value::num(n); }
Value B(bool b) { return Value::boolean_(b); }

Value strArray(const std::vector<std::string>& v) {
    auto arr = std::make_shared<rin::ArrayData>();
    for (auto& s : v) arr->push_back(S(s));
    return Value::makeArray(arr);
}

Value mapOf(std::initializer_list<std::pair<const char*, Value>> kv) {
    auto m = std::make_shared<rin::MapData>();
    for (auto& p : kv) m->put(S(p.first), p.second);
    return Value::makeMap(m);
}

const Value* mget(const Value& m, const std::string& k) {
    if (m.type != Value::Type::MAP || !m.map) return nullptr;
    return m.map->findValue(S(k));
}

std::string mstr(const Value& m, const std::string& k, const std::string& def = "") {
    const Value* v = mget(m, k);
    if (!v) return def;
    if (v->type == Value::Type::STRING) return v->str;
    if (v->type == Value::Type::NUMBER) {
        double n = v->number;
        return n == std::floor(n) ? std::to_string(static_cast<long long>(n)) : std::to_string(n);
    }
    if (v->type == Value::Type::BOOL) return v->boolean ? "true" : "false";
    return def;
}

bool mbool(const Value& m, const std::string& k, bool def) {
    const Value* v = mget(m, k);
    return (v && v->type == Value::Type::BOOL) ? v->boolean : def;
}

// "755" أو 755 (رقم) → 0755
unsigned parseMode(const Value* v, unsigned def) {
    if (!v) return def;
    std::string s;
    if (v->type == Value::Type::STRING) s = v->str;
    else if (v->type == Value::Type::NUMBER) s = std::to_string(static_cast<long long>(v->number));
    else return def;
    if (s.empty() || s.find_first_not_of("01234567") != std::string::npos) return def;
    return static_cast<unsigned>(std::strtoul(s.c_str(), nullptr, 8));
}

Value runResultValue(const RunResult& r) {
    return mapOf({{"ok", B(r.started && r.code == 0)}, {"code", N(r.code)}, {"out", S(r.out)}, {"err", S(r.err)}});
}

// مسار نسبي آمن داخل مجلد بيانات المستخدم
bool safeRel(const std::string& rel) {
    if (rel.empty() || rel[0] == '/') return false;
    size_t i = 0;
    while (i <= rel.size()) {
        size_t j = rel.find('/', i);
        if (j == std::string::npos) j = rel.size();
        if (rel.substr(i, j - i) == "..") return false;
        i = j + 1;
    }
    return rel.find('\0') == std::string::npos;
}

}  // namespace

int hostExitCode() { return g_exit; }

// ===================================================================== أداة البناء
void registerBuildNatives(rin::Interpreter& in, const HostConfig& cfg) {
    in.registerHostNative("panda_version", [](Args& a, int line) { need("panda_version", a, 0, 0, line); return S(PANDA_VERSION); });
    in.registerHostNative("panda_home", [cfg](Args& a, int line) { need("panda_home", a, 0, 0, line); return S(cfg.homeDir); });
    in.registerHostNative("panda_runtime", [cfg](Args& a, int line) { need("panda_runtime", a, 0, 0, line); return S(cfg.exeRuntime); });
    in.registerHostNative("panda_args", [cfg](Args& a, int line) { need("panda_args", a, 0, 0, line); return strArray(cfg.args); });
    in.registerHostNative("panda_set_exit", [](Args& a, int line) {
        need("panda_set_exit", a, 1, 1, line);
        if (a[0].type != Value::Type::NUMBER) fail("panda_set_exit", "code must be a number", line);
        g_exit = static_cast<int>(a[0].number);
        return Value::nil();
    });

    // ---- مخرجات حيّة (تُكتب فوراً، بخلاف print الذي يُبَثّ بعد انتهاء العبارة العلوية) ----
    in.registerHostNative("panda_print", [](Args& a, int line) {
        need("panda_print", a, 1, 1, line);
        std::fwrite(a[0].type == Value::Type::STRING ? a[0].str.data() : a[0].toDisplayString().data(), 1,
                    a[0].type == Value::Type::STRING ? a[0].str.size() : a[0].toDisplayString().size(), stdout);
        std::fflush(stdout);
        return Value::nil();
    });
    in.registerHostNative("panda_eprint", [](Args& a, int line) {
        need("panda_eprint", a, 1, 1, line);
        std::string s = a[0].type == Value::Type::STRING ? a[0].str : a[0].toDisplayString();
        std::fwrite(s.data(), 1, s.size(), stderr);
        std::fflush(stderr);
        return Value::nil();
    });
    in.registerHostNative("panda_isatty", [](Args& a, int line) { need("panda_isatty", a, 0, 0, line); return B(::isatty(1) == 1); });

    // ---- نظام الملفات ----
    in.registerHostNative("panda_exists", [](Args& a, int line) { need("panda_exists", a, 1, 1, line); return B(pathExists(str(a, 0, "panda_exists", line))); });
    in.registerHostNative("panda_is_dir", [](Args& a, int line) { need("panda_is_dir", a, 1, 1, line); return B(isDir(str(a, 0, "panda_is_dir", line))); });
    in.registerHostNative("panda_is_file", [](Args& a, int line) { need("panda_is_file", a, 1, 1, line); return B(isFile(str(a, 0, "panda_is_file", line))); });
    in.registerHostNative("panda_mkdir", [](Args& a, int line) { need("panda_mkdir", a, 1, 1, line); return B(mkdirP(str(a, 0, "panda_mkdir", line))); });
    in.registerHostNative("panda_copy", [](Args& a, int line) {
        need("panda_copy", a, 2, 2, line);
        return B(copyTree(str(a, 0, "panda_copy", line), str(a, 1, "panda_copy", line)));
    });
    in.registerHostNative("panda_rm", [](Args& a, int line) { need("panda_rm", a, 1, 1, line); return B(removeTree(str(a, 0, "panda_rm", line))); });
    in.registerHostNative("panda_chmod", [](Args& a, int line) {
        need("panda_chmod", a, 2, 2, line);
        return B(chmodPath(str(a, 0, "panda_chmod", line), parseMode(&a[1], 0644)));
    });
    in.registerHostNative("panda_list", [](Args& a, int line) { need("panda_list", a, 1, 1, line); return strArray(listDir(str(a, 0, "panda_list", line))); });
    in.registerHostNative("panda_walk", [](Args& a, int line) { need("panda_walk", a, 1, 1, line); return strArray(walkFiles(str(a, 0, "panda_walk", line))); });
    in.registerHostNative("panda_read", [](Args& a, int line) {
        need("panda_read", a, 1, 1, line);
        std::string d;
        return readFile(str(a, 0, "panda_read", line), d) ? S(d) : Value::nil();
    });
    in.registerHostNative("panda_write", [](Args& a, int line) {
        need("panda_write", a, 2, 3, line);
        return B(writeFile(str(a, 0, "panda_write", line), str(a, 1, "panda_write", line), parseMode(a.size() > 2 ? &a[2] : nullptr, 0644)));
    });
    in.registerHostNative("panda_abspath", [](Args& a, int line) { need("panda_abspath", a, 1, 1, line); return S(absPath(str(a, 0, "panda_abspath", line))); });
    in.registerHostNative("panda_cwd", [](Args& a, int line) { need("panda_cwd", a, 0, 0, line); return S(cwd()); });
    in.registerHostNative("panda_basename", [](Args& a, int line) { need("panda_basename", a, 1, 1, line); return S(baseName(str(a, 0, "panda_basename", line))); });
    in.registerHostNative("panda_dirname", [](Args& a, int line) { need("panda_dirname", a, 1, 1, line); return S(dirName(str(a, 0, "panda_dirname", line))); });
    in.registerHostNative("panda_file_size", [](Args& a, int line) { need("panda_file_size", a, 1, 1, line); return N(static_cast<double>(fileSize(str(a, 0, "panda_file_size", line)))); });
    in.registerHostNative("panda_getenv", [](Args& a, int line) {
        need("panda_getenv", a, 1, 2, line);
        return S(getEnv(str(a, 0, "panda_getenv", line), a.size() > 1 && a[1].type == Value::Type::STRING ? a[1].str : ""));
    });
    in.registerHostNative("panda_arch", [](Args& a, int line) { need("panda_arch", a, 0, 0, line); return S(hostArch()); });
    in.registerHostNative("panda_now", [](Args& a, int line) {
        need("panda_now", a, 0, 0, line);
        return N(static_cast<double>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count()));
    });
    in.registerHostNative("panda_md5", [](Args& a, int line) { need("panda_md5", a, 1, 1, line); return S(md5Hex(str(a, 0, "panda_md5", line))); });
    in.registerHostNative("panda_sha256", [](Args& a, int line) { need("panda_sha256", a, 1, 1, line); return S(sha256Hex(str(a, 0, "panda_sha256", line))); });
    in.registerHostNative("panda_which", [](Args& a, int line) {
        need("panda_which", a, 1, 1, line);
        std::string f;
        return lookPath(str(a, 0, "panda_which", line), f) ? S(f) : Value::nil();
    });

    // ---- عمليات ----
    // panda_exec(["cmd","arg"], {cwd, capture(true), stdin}) -> {ok, code, out, err}
    in.registerHostNative("panda_exec", [](Args& a, int line) {
        need("panda_exec", a, 1, 2, line);
        if (a[0].type != Value::Type::ARRAY || !a[0].array || a[0].array->empty()) fail("panda_exec", "argument 1 must be a non-empty array of strings", line);
        std::vector<std::string> argv;
        for (auto& v : *a[0].array) {
            if (v.type != Value::Type::STRING) fail("panda_exec", "argv items must be strings", line);
            argv.push_back(v.str);
        }
        Value o = a.size() > 1 ? a[1] : Value::nil();
        return runResultValue(runProcess(argv, mstr(o, "cwd"), mbool(o, "capture", true), mstr(o, "stdin")));
    });
    in.registerHostNative("panda_sh", [](Args& a, int line) {
        need("panda_sh", a, 1, 2, line);
        Value o = a.size() > 1 ? a[1] : Value::nil();
        return runResultValue(runProcess({"/bin/sh", "-c", str(a, 0, "panda_sh", line)}, mstr(o, "cwd"), mbool(o, "capture", true), mstr(o, "stdin")));
    });

    // ---- ELF: المكتبات المطلوبة ----
    in.registerHostNative("panda_elf_info", [](Args& a, int line) {
        need("panda_elf_info", a, 1, 1, line);
        ElfInfo e = scanElf(str(a, 0, "panda_elf_info", line));
        return mapOf({{"ok", B(e.ok)}, {"needed", strArray(e.needed)}, {"glibc", S(e.maxGlibc)}});
    });

    // ---- فحص صياغة rin بمحرّك التشخيص الحقيقي ----
    in.registerHostNative("panda_check", [](Args& a, int line) {
        need("panda_check", a, 1, 2, line);
        std::string src = str(a, 0, "panda_check", line);
        std::string name = a.size() > 1 && a[1].type == Value::Type::STRING ? a[1].str : "<input>";
        rin::diag::DiagnosticEngine eng;
        try {
            rin::Lexer lx(src, name);
            auto toks = lx.scanTokens();
            rin::Parser ps(toks, name);
            ps.parseCollectingDiagnostics(eng);
        } catch (rin::RinError& e) {
            if (e.diagnostic) eng.emit(*e.diagnostic);
            else return mapOf({{"ok", B(false)}, {"report", S(name + ": " + e.message + " (line " + std::to_string(e.line) + ")")}});
        }
        bool bad = eng.hasErrors();
        return mapOf({{"ok", B(!bad)},
                      {"report", S(rin::diag::renderAll(eng, rin::diag::globalSourceManager(), rin::diag::OutputFormat::Plain))}});
    });

    // ---- تطبيق قائم بذاته: runtime + حمولة ----
    // panda_embed(outPath, {name, version, datadir, entry, source}) -> "" | رسالة خطأ
    in.registerHostNative("panda_embed", [cfg](Args& a, int line) {
        need("panda_embed", a, 2, 3, line);
        Payload p;
        Value m = a[1];
        p.name = mstr(m, "name");
        p.version = mstr(m, "version");
        p.dataDir = mstr(m, "datadir");
        p.entry = mstr(m, "entry");
        p.source = mstr(m, "source");
        std::string rt = a.size() > 2 && a[2].type == Value::Type::STRING ? a[2].str : cfg.exeRuntime;
        return S(writeAppExecutable(rt, str(a, 0, "panda_embed", line), p));
    });

    // ---- حزمة deb ----
    // panda_deb(outPath, {control:{..}, files:[{dest,src|content,mode,gzip|dir|link}], scripts:{..}, conffiles:[..]})
    in.registerHostNative("panda_deb", [](Args& a, int line) {
        need("panda_deb", a, 2, 2, line);
        std::string out = str(a, 0, "panda_deb", line);
        const Value& sp = a[1];
        if (sp.type != Value::Type::MAP) fail("panda_deb", "argument 2 must be a map", line);
        DebSpec spec;
        if (const Value* c = mget(sp, "control"); c && c->type == Value::Type::MAP && c->map)
            for (auto& kv : *c->map) {
                if (kv.first.type != Value::Type::STRING) continue;
                std::string v = kv.second.type == Value::Type::STRING ? kv.second.str : kv.second.toDisplayString();
                spec.control.emplace_back(kv.first.str, v);
            }
        if (const Value* f = mget(sp, "files"); f && f->type == Value::Type::ARRAY && f->array)
            for (auto& e : *f->array) {
                DebEntry de;
                de.dest = mstr(e, "dest");
                if (de.dest.empty()) fail("panda_deb", "file entry without 'dest'", line);
                if (mbool(e, "dir", false)) { de.kind = DebEntry::Dir; de.mode = 0755; }
                else if (!mstr(e, "link").empty()) { de.kind = DebEntry::Symlink; de.link = mstr(e, "link"); }
                else {
                    de.kind = DebEntry::File;
                    de.srcPath = mstr(e, "src");
                    de.content = mstr(e, "content");
                    de.mode = parseMode(mget(e, "mode"), 0644);
                    de.gzip = mbool(e, "gzip", false);
                    if (de.srcPath.empty() && !mget(e, "content")) fail("panda_deb", "file '" + de.dest + "' needs 'src' or 'content'", line);
                }
                spec.entries.push_back(std::move(de));
            }
        if (const Value* s = mget(sp, "scripts"); s && s->type == Value::Type::MAP && s->map)
            for (auto& kv : *s->map)
                if (kv.first.type == Value::Type::STRING && kv.second.type == Value::Type::STRING)
                    spec.scripts.emplace_back(kv.first.str, kv.second.str);
        if (const Value* c = mget(sp, "conffiles"); c && c->type == Value::Type::ARRAY && c->array)
            for (auto& v : *c->array) if (v.type == Value::Type::STRING) spec.conffiles.push_back(v.str);
        if (const Value* m = mget(sp, "mtime"); m && m->type == Value::Type::NUMBER) spec.mtime = static_cast<long long>(m->number);
        return S(buildDeb(spec, out));
    });
}

// ===================================================================== وقت تشغيل التطبيقات
void registerAppNatives(rin::Interpreter& in, const AppContext& ctx) {
    std::string userData = dataHome() + "/" + ctx.name;
    std::string userConf = configHome() + "/" + ctx.name;

    in.registerHostNative("app_name", [ctx](Args& a, int line) { need("app_name", a, 0, 0, line); return S(ctx.name); });
    in.registerHostNative("app_version", [ctx](Args& a, int line) { need("app_version", a, 0, 0, line); return S(ctx.version); });
    in.registerHostNative("app_data_dir", [userData](Args& a, int line) { need("app_data_dir", a, 0, 0, line); mkdirP(userData); return S(userData); });
    in.registerHostNative("app_config_dir", [userConf](Args& a, int line) { need("app_config_dir", a, 0, 0, line); mkdirP(userConf); return S(userConf); });
    in.registerHostNative("app_asset", [ctx](Args& a, int line) {
        need("app_asset", a, 1, 1, line);
        std::string rel = str(a, 0, "app_asset", line);
        if (!safeRel(rel)) fail("app_asset", "unsafe path '" + rel + "'", line);
        return S(ctx.dataDir + "/" + rel);
    });
    in.registerHostNative("app_asset_read", [ctx](Args& a, int line) {
        need("app_asset_read", a, 1, 1, line);
        std::string rel = str(a, 0, "app_asset_read", line);
        if (!safeRel(rel)) fail("app_asset_read", "unsafe path '" + rel + "'", line);
        std::string d;
        return readFile(ctx.dataDir + "/" + rel, d) ? S(d) : Value::nil();
    });
    // ملفات المستخدم: app_write("save.json", text) يكتب في ~/.local/share/<app>/save.json
    in.registerHostNative("app_write", [userData](Args& a, int line) {
        need("app_write", a, 2, 2, line);
        std::string rel = str(a, 0, "app_write", line);
        if (!safeRel(rel)) fail("app_write", "unsafe path '" + rel + "'", line);
        return B(writeFile(userData + "/" + rel, str(a, 1, "app_write", line), 0644));
    });
    in.registerHostNative("app_read", [userData](Args& a, int line) {
        need("app_read", a, 1, 1, line);
        std::string rel = str(a, 0, "app_read", line);
        if (!safeRel(rel)) fail("app_read", "unsafe path '" + rel + "'", line);
        std::string d;
        return readFile(userData + "/" + rel, d) ? S(d) : Value::nil();
    });
    in.registerHostNative("app_exists", [userData](Args& a, int line) {
        need("app_exists", a, 1, 1, line);
        std::string rel = str(a, 0, "app_exists", line);
        return B(safeRel(rel) && pathExists(userData + "/" + rel));
    });
    in.registerHostNative("app_args", [ctx](Args& a, int line) { need("app_args", a, 0, 0, line); return strArray(ctx.args); });
    in.registerHostNative("app_set_exit", [](Args& a, int line) {
        need("app_set_exit", a, 1, 1, line);
        if (a[0].type != Value::Type::NUMBER) fail("app_set_exit", "code must be a number", line);
        g_exit = static_cast<int>(a[0].number);
        return Value::nil();
    });
}

}  // namespace panda
