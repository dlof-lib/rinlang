// tests/indsin_fx/fx_test.cpp — اختبارات Fx (s="…" و<Styles>).  header-only:
//   g++ -std=c++17 -I app/src/main/cpp tests/indsin_fx/fx_test.cpp -o /tmp/fx_test && /tmp/fx_test
#include "indsin/rin_indsin_tags.h"
#include <algorithm>
#include <iostream>
static int fails = 0, runs = 0;
static int lines(const std::string& s) { return (int)std::count(s.begin(), s.end(), '\n'); }
// ‖ يفصل أجزاءً لازم تظهر في الناتج؛ بعد ⊘ أجزاء ممنوعة.
static void has(const char* name, const std::string& src, const std::string& parts) {
    ++runs;
    try {
        std::string got = indsin::tags::desugar(src);
        if (lines(got) != lines(src)) { ++fails; std::cerr << "FAIL " << name << " (line count changed)\n"; }
        size_t neg = parts.find("⊘"); std::string pos = parts.substr(0, neg), no = neg == std::string::npos ? "" : parts.substr(neg + std::string("⊘").size());
        auto each = [&](const std::string& list, bool want) {
            for (size_t p = 0; p <= list.size();) {
                size_t e = list.find("‖", p); std::string piece = list.substr(p, e == std::string::npos ? std::string::npos : e - p);
                if (!piece.empty() && ((got.find(piece) != std::string::npos) != want)) { ++fails; std::cerr << "FAIL " << name << (want ? " missing: " : " unexpected: ") << piece << "\n  got: " << got << "\n"; return; }
                if (e == std::string::npos) break; p = e + std::string("‖").size();
            }
        };
        each(pos, true); each(no, false);
    } catch (indsin::tags::TagError& e) { ++fails; std::cerr << "FAIL " << name << " threw: " << e.message << "\n"; }
}
static void err(const char* name, const std::string& src, const char* part) {
    ++runs;
    try { indsin::tags::desugar(src); ++fails; std::cerr << "FAIL " << name << " (no error)\n"; }
    catch (indsin::tags::TagError& e) { if (e.message.find(part) == std::string::npos) { ++fails; std::cerr << "FAIL " << name << " msg: " << e.message << "\n"; } }
}
int main() {
    has("spacing", "<Card#a s=\"p16 px20 pl4 m8 mx-2 g12\" />", "padding=16‖padding_x=20‖padding_left=4‖margin=8‖margin_x=-2‖gap=12");
    has("size", "<Card#a s=\"w50% h80 minw120 wfull ar16:9\" />", "width=\"full\"‖height=80‖min_width=120‖aspect=\"16:9\"⊘width=\"50%\"");
    has("size2", "<Card#a s=\"w60vw h100\" />", "width=\"60vw\"‖height=100");
    has("shape", "<Card#a s=\"r16\" /><Button#b s=\"pill\" /><Card#c s=\"round w40\" /><Card#d s=\"rfull\" /><Card#e s=\"square\" />", "radius=16‖radius=999‖aspect=1‖radius=0⊘shape=");
    has("colors", "<Card#a s=\"bg:primary fg:!primary\" />", "bg=\"primary\"‖color=\"contrast(primary)\"");
    has("color-ops", "<Card#a s=\"bg:primary-10/50\" />", "bg=\"alpha(darken(primary,10%),50%)\"");
    has("color-lighten", "<Card#a s=\"bg:#6C5CE7+20\" />", "lighten(#6C5CE7,20%)");
    has("color-sat", "<Card#a s=\"bg:info^30 fg:success^-20\" />", "saturate(info,30%)‖desaturate(success,20%)");
    has("color-mix", "<Card#a s=\"bg:primary~surface~60\" /><Card#b s=\"bg:primary~#FFFFFF\" />", "mix(primary,surface,60%)‖mix(primary,#FFFFFF,50%)");
    has("color-alpha-frac", "<Card#a s=\"bg:primary/0.3\" />", "alpha(primary,0.3)");
    has("gradient", "<Card#a s=\"bg:primary>info>#FF5FA2@135\" />", "gradient=\"primary,info,#FF5FA2,135\"⊘bg=");
    has("gradient-screen", "<Screen#a s=\"bg:#0B1020>#4B2A8A@160\" />", "canvas=\"#0B1020,#4B2A8A,160\"⊘gradient=");
    has("gradient-fn", "<Card#a s=\"bg:primary-10>info+10@90\" />", "darken(primary,10%),lighten(info,10%),90");
    has("border", "<Card#a s=\"bd2:primary\" /><Card#b s=\"bd\" /><Card#c s=\"bd3\" />", "border=2‖borderColor=\"primary\"‖border=1‖border=3");
    has("ring-glow", "<Card#a s=\"ring:info glow:primary\" />", "outline=2‖outline_color=\"info\"‖elevation=\"lg\"‖shadowColor=\"primary\"");
    has("shadow", "<Card#a s=\"sh:md\" /><Card#b s=\"sh3\" />", "elevation=\"md\"‖elevation=3");
    has("opacity", "<Card#a s=\"o60\" />", "opacity=\"60%\"");
    has("text", "<Text#t s=\"fs20 b i u tc up fw600\">x</Text>", "size=20‖bold=true‖italic=true‖underline=true‖text_align=\"center\"‖text_transform=\"uppercase\"⊘fontWeight");
    has("fs-button", "<Button#b s=\"fs18\">x</Button>", "labelSize=18⊘size=18");
    has("layout", "<Box#a s=\"row between top g8\" />", "direction=\"row\"‖justify=\"between\"‖valign=\"top\"‖gap=8");
    has("ctr", "<Column#a s=\"ctr\" />", "justify=\"center\"‖align=\"center\"");
    has("hide-grow", "<Card#a s=\"hide grow\" />", "visible=false‖weight=1");
    has("fw", "<Text#a s=\"fw700\" /><Text#b s=\"fw400\" />", "bold=true‖bold=false");
    has("later-wins", "<Card#a s=\"p8 p20\" />", "padding=20⊘padding=8");
    has("explicit-wins", "<Card#a radius=4 s=\"r30 p8\" />", "radius=4‖padding=8⊘radius=30");
    has("auto-fg", "<Card#a s=\"bg:primary-20 fg:auto\" />", "color=\"contrast(darken(primary,20%))\"");
    has("auto-fg-grad", "<Card#a s=\"bg:primary>info fg:auto\" />", "color=\"contrast(primary)\"");
    has("auto-fg-style", "<Style#dark s=\"bg:#101010\" /><Card#a class=\"dark\" s=\"fg:auto\" />", "color=\"contrast(#101010)\"");
    // الأنماط
    has("style-s", "<Style#card s=\"p16 r16 bg:surface\" /><Card#a s=\"card r8\" />", "padding=16‖radius=8‖bg=\"surface\"⊘radius=16");
    has("style-for-s", "<Style for=\"Button\" s=\"r24 fs18\" /><Button#a>x</Button><Card#c />", "radius=24‖labelSize=18");
    has("style-class-and-s", "<Style#a s=\"p8\" /><Card#c class=\"a\" s=\"p20\" />", "padding=20⊘padding=8");
    has("style-fs-card-vs-button", "<Style#big s=\"fs30\" /><Text#t s=\"big\">x</Text><Button#b s=\"big\">y</Button>", "size=30‖labelSize=30");
    has("styles-block", "<Styles>\n  card : p16 r16 bg:surface\n  Button Chip : r24 b  // أزرار وحبّات\n</Styles>\n<Card#a s=\"card\" /><Button#b>x</Button><Chip#c />", "padding=16‖radius=24");
    has("styles-block-lines", "<Styles>\n  a : p1\n  b : a p2\n</Styles>\n<Card#x s=\"b\" />", "padding=2");
    has("styles-extends", "<Styles>\n  base : p8 r8\n  hero : base bg:primary>info@135 r24\n</Styles>\n<Card#x s=\"hero\" />", "padding=8‖radius=24‖gradient=\"primary,info,135\"");
    // أخطاء مفيدة
    err("err-unknown", "<Card#a s=\"pxx\" />", "pxx");
    err("err-suggest", "<Card#a s=\"bgg:primary\" />", "bg");
    err("err-color-typo", "<Card#a s=\"bg:primry\" />", "primary");
    err("err-num", "<Card#a s=\"pabc\" />", "'p'");
    err("err-live", "<Card#a s={x} />", "literal string");
    err("err-styles-line", "<Styles>\n  card p16\n</Styles>", "name : tokens");
    err("err-hex", "<Card#a s=\"bg:#12\" />", "hex");
    // توافق عكسي: بلا s= لا تغيير
    has("compat", "<Card#a padding=16 radius=8 bg=\"primary\" />", "padding=16‖radius=8");
    std::cout << (fails ? "FAILED " : "OK ") << runs - fails << "/" << runs << "\n";
    return fails ? 1 : 0;
}
