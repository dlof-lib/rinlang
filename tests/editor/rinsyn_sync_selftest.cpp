// اختبار تكامل RinSyn ↔ EditorEngine: المستند التزايدي داخل المحرر (syncRinSyn_) يجب أن يعطي تلويناً مطابقاً
// حرفياً لمحرر جديد يُمسَح من الصفر بعد أي تسلسل عشوائي من عمليات التحرير (إدراج/حذف/استبدال/تراجع/إعادة/نقل أسطر)،
// بما فيها نصوص عربية وإيموجي (UTF-8 متعدد البايتات) ونصوص غير مغلقة (كود ناقص أثناء الكتابة).
//   g++ ... rinsyn_sync_selftest.cpp  (انظر tests/editor/run.sh)
#include "editor/rin_editor_engine.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <random>
using namespace rinedit;

static bool same(const std::vector<HighlightSpan>& a, const std::vector<HighlightSpan>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].line != b[i].line || a[i].startCol != b[i].startCol || a[i].endCol != b[i].endCol || a[i].kind != b[i].kind) return false;
    return true;
}

int main(int argc, char** argv) {
    std::string seedText;
    for (int i = 1; i < argc; ++i) { std::ifstream f(argv[i]); std::stringstream ss; ss << f.rdbuf(); seedText += ss.str() + "\n"; }
    if (seedText.size() > 6000) seedText.resize(6000);
    if (seedText.empty()) seedText = "let x = 1;\nprint `${x:>8.2f}`;\n";
    static const char* frags[] = { "\"", "`${", "}", "(", ")", "{", "\n", "let س = ١;", "// تعليق 😀\n", "@tmpl t(a) as i each i in a { @body }\n",
                                   "each x in xs where x > 1 { print x; }", "\\n", "RIN___", "#!rin\n", "<Column#id>", "@container c\n", ".end/container\n", "😀é", "\t", "  " };
    const int nfrags = (int)(sizeof(frags) / sizeof(frags[0]));
    std::mt19937 rng(12345);
    int fails = 0, steps = 0;
    EditorEngine e; e.setText(seedText);
    for (int it = 0; it < 1500; ++it) {
        int op = (int)(rng() % 9);
        int ln = e.lineCount();
        int l = (int)(rng() % ln);
        std::string line = e.getLine(l);
        // عمود صالح على حدّ محرف
        int c = line.empty() ? 0 : (int)(rng() % (line.size() + 1));
        while (c > 0 && c < (int)line.size() && ((unsigned char)line[c] & 0xC0) == 0x80) --c;
        switch (op) {
            case 0: case 1: e.setCursor(l, c, false); e.insertText(frags[rng() % nfrags], (rng() & 1) != 0); break;
            case 2: e.setCursor(l, c, false); e.deleteBackward(); break;
            case 3: e.setCursor(l, c, false); e.deleteForward(); break;
            case 4: { int l2 = std::min(ln - 1, l + (int)(rng() % 3)); e.replaceRange(l, c, l2, 0, frags[rng() % nfrags]); break; }
            case 5: e.undo(); break;
            case 6: e.redo(); break;
            case 7: e.setCursor(l, 0, false); if (rng() & 1) e.moveLineUp(); else e.moveLineDown(); break;
            case 8: e.setCursor(l, 0, false); e.duplicateCurrentLine(); break;
        }
        auto inc = e.computeHighlights();                 // تزايدي (المستند محفوظ بين الاستدعاءات)
        EditorEngine fresh; fresh.setText(e.getText());   // مسح كامل من الصفر
        auto full = fresh.computeHighlights();
        ++steps;
        if (!same(inc, full)) { if (++fails <= 5) printf("MISMATCH at step %d op %d (line %d col %d)\n", it, op, l, c); }
        // ضمان السلامة: كل امتداد داخل حدود سطره
        for (auto& s : inc) {
            if (s.line < 0 || s.line >= e.lineCount() || s.startCol < 0 || s.endCol <= s.startCol || s.endCol > (int)e.getLine(s.line).size()) { if (++fails <= 5) printf("OUT OF RANGE at step %d\n", it); break; }
        }
    }
    printf("rinsyn_sync: %d steps, %d failures\n", steps, fails);
    return fails ? 1 : 0;
}
