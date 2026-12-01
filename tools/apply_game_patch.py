#!/usr/bin/env python3
"""يربط محرّك الألعاب (rin_game_natives.cpp) بالمفسّر: إدراجات صغيرة ومثبَّتة بمراسٍ، آمنة لإعادة التشغيل.
الاستعمال من جذر المشروع:   python3 tools/apply_game_patch.py
يعدّل فقط:  app/src/main/cpp/rin_interpreter.h  و  app/src/main/cpp/rin_interpreter.cpp
(لا يحتاج تعديل CMake ولا main.cpp: الوحدة تُضمَّن #include مثل rin_extra_natives*.cpp)."""
import pathlib, re, sys
root = pathlib.Path(__file__).resolve().parent.parent
cpp_dir = root / "app/src/main/cpp"
H, C = cpp_dir / "rin_interpreter.h", cpp_dir / "rin_interpreter.cpp"
if not (cpp_dir / "rin_game_natives.cpp").exists():
    sys.exit("rin_game_natives.cpp غير موجود في app/src/main/cpp")
done = []

def edit(path, fn):
    s = path.read_text(encoding="utf-8")
    t = fn(s)
    if t != s:
        path.write_text(t, encoding="utf-8")

def insert_after_line(s, pattern, new, tag):
    if tag in s:
        return s
    m = None
    for m in re.finditer(pattern, s, flags=re.M):
        pass                                   # آخر تطابق
    if not m:
        sys.exit(f"المرساة غير موجودة: {pattern}")
    done.append(tag)
    return s[:m.end()] + "\n" + new + s[m.end():]

def patch_h(s):
    s = insert_after_line(s, r"^[ \t]*void registerNativesExtra\d+\(\);[^\n]*",
        "    void registerNativesGame(); // rin_game_natives.cpp — game.*: إدخال لحظي + شاشة بمخزن إطار + توقيت لألعاب الطرفية (docs/games.md)",
        "registerNativesGame();")
    if "namespace gamex { void shutdown(); }" not in s:
        i = s.rindex("} // namespace rin")
        s = s[:i] + "// محرّك الألعاب (rin_game_natives.cpp): يعيد الطرفية لحالتها العادية (وضع خام/مؤشر/شاشة بديلة). آمن لأي عدد استدعاءات.\nnamespace gamex { void shutdown(); }\n\n" + s[i:]
        done.append("gamex::shutdown decl")
    return s

def patch_c(s):
    s = insert_after_line(s, r'^#include "rin_extra_natives\d+\.cpp"[^\n]*',
        '#ifndef RIN_GAME_NATIVES_SEPARATE // (للتطوير فقط: يُترجَم rin_game_natives.cpp وحده)\n#include "rin_game_natives.cpp" // محرّك ألعاب الطرفية: game.* (docs/games.md)\n#endif',
        '#include "rin_game_natives.cpp"')
    s = insert_after_line(s, r"^[ \t]*registerNativesExtra14\(\);[^\n]*",
        "    registerNativesGame(); // game.init/put/render/key/wait/frame... (rin_game_natives.cpp، docs/games.md)",
        "    registerNativesGame();")
    # استعادة الطرفية قبل بثّ أي خطأ، وبعد انتهاء البرنامج
    for old, new, tag in [
        ("    } catch (RinError& e) {\n        std::string appended;\n        if (e.diagnostic) {\n            lastDiagnostic_ = e.diagnostic;",
         "    } catch (RinError& e) {\n        gamex::shutdown(); // game.*: أعد الطرفية لحالتها العادية قبل بثّ رسالة الخطأ\n        std::string appended;\n        if (e.diagnostic) {\n            lastDiagnostic_ = e.diagnostic;", "catch RinError"),
        ('    } catch (ThrowSignal& e) {\n        std::string msg = "unhandled exception: "',
         '    } catch (ThrowSignal& e) {\n        gamex::shutdown();\n        std::string msg = "unhandled exception: "', "catch ThrowSignal"),
        ('    } catch (ReturnSignal&) {\n        const char* appended = "\\n[Error]: \'return\' used outside of a function\\n";',
         '    } catch (ReturnSignal&) {\n        gamex::shutdown();\n        const char* appended = "\\n[Error]: \'return\' used outside of a function\\n";', "catch ReturnSignal"),
        ("    // @end { }: تنفيذ كتل النهاية بترتيب عكسي (LIFO)",
         "    gamex::shutdown(); // game.*: بعد انتهاء البرنامج (عادياً أو بخطأ أو exit) أعد الطرفية لحالتها\n    // @end { }: تنفيذ كتل النهاية بترتيب عكسي (LIFO)", "run() end"),
    ]:
        if new in s:
            continue
        if s.count(old) != 1:
            sys.exit(f"المرساة غير موجودة/غير فريدة ({tag}); طبّق الإدراج يدوياً من docs/games.md")
        s = s.replace(old, new); done.append(tag)
    return s

edit(H, patch_h)
edit(C, patch_c)
print("applied:", ", ".join(done) if done else "nothing (already applied)")
