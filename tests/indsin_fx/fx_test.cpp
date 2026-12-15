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
    // ── Fx 2: متغيّرات الشاشة والحالة ──
    has("bp-md", "<Card#a s=\"p8 md:p24 lg:cols3\" />", "padding=8‖padding_md=24‖columns_lg=3");
    has("bp-dark", "<Card#a s=\"bg:#fff dark:bg:#101018\" />", "bg=\"#fff\"‖bg_dark=\"#101018\"");
    has("bp-flag", "<Card#a s=\"md:hide\" />", "visible_md=false");
    has("bp-fs", "<Text#a s=\"fs14 lg:fs20\">x</Text><Button#b s=\"md:fs18\">y</Button>", "size=14‖size_lg=20‖labelSize_md=18");
    has("bp-grad", "<Card#a s=\"md:bg:primary>info@45\" />", "gradient_md=\"primary,info,45\"");
    has("bp-autofg", "<Card#a s=\"dark:bg:#111 dark:fg:auto\" />", "color_dark=\"contrast(#111)\"");
    has("hover", "<Card#a s=\"hover:bg:primary+10 hover:lift4 hover:scale1.04 hover:sh:lg hover:o80\" />", "hover_bg=\"lighten(primary,10%)\"‖hover_lift=4‖hover_scale=1.04‖hover_elevation=\"lg\"‖hover_opacity=\"80%\"");
    has("hover-color", "<Button#a s=\"hover:fg:#fff hover:bg:primary>info@90\">x</Button>", "hover_color=\"#fff\"‖hover_bg=\"primary,info,90\"");
    has("press", "<Button#a s=\"press:scale.96\">x</Button>", "active_scale=0.96");
    has("focus", "<Card#a s=\"focus:ring:info\" />", "focus_ring=\"info\"⊘outline");
    err("err-bp-two", "<Card#a s=\"md:lg:p8\" />", "نقطة توقف واحدة");
    err("err-hover-key", "<Card#a s=\"hover:p8\" />", "hover:");
    err("err-lift-alone", "<Card#a s=\"lift4\" />", "hover:");
    err("err-bp-state", "<Card#a s=\"md:hover:bg:primary\" />", "لا يُجمع");
    // ── متغيّرات $ وأنماط بوسائط ──
    has("var", "<Styles>\n  $brand : #6C5CE7\n</Styles>\n<Card#a s=\"bg:$brand-10 bd1:$brand/50\" />", "darken(#6C5CE7,10%)‖alpha(#6C5CE7,50%)");
    has("var-token", "<Styles>\n  $pad : p8 r4\n</Styles>\n<Card#a s=\"$pad m2\" />", "padding=8‖radius=4‖margin=2");
    has("macro", "<Styles>\n  chip($c) : px12 py6 pill bg:$c/25 fg:$c+30\n</Styles>\n<Card#a s=\"chip(success) md:chip(info)\" />", "padding_x=12‖radius=999‖bg=\"alpha(success,25%)\"‖color=\"lighten(success,30%)\"‖bg_md=\"alpha(info,25%)\"");
    has("macro-2", "<Styles>\n  badge($a, $b) : bg:$a fg:$b r6\n</Styles>\n<Card#x s=\"badge(#FF5FA2, white)\" />", "bg=\"#FF5FA2\"‖color=\"#FFFFFF\"‖radius=6");
    has("macro-var", "<Styles>\n  $k : danger\n  tag($c) : bg:$c/20\n</Styles>\n<Card#x s=\"tag($k)\" />", "alpha(danger,20%)");
    has("style-variant", "<Styles>\n  card : p16 r20\n</Styles>\n<Card#x s=\"md:card\" />", "padding_md=16‖radius_md=20");
    err("err-var", "<Card#a s=\"bg:$nope\" />", "$nope");
    err("err-macro-arity", "<Styles>\n  chip($c) : bg:$c\n</Styles>\n<Card#a s=\"chip(a,b)\" />", "وسيط");
    // ── عائلات جديدة ──
    has("fam-text", "<Text#a s=\"lh1.5 ls1 lines2 mono strike\">x</Text>", "line_height=1.5‖letter_spacing=1‖max_lines=2‖maxLines=2‖font=\"mono\"‖decoration=\"line-through\"");
    has("fam-trunc", "<Text#a s=\"trunc\">x</Text>", "truncate=true‖maxLines=1");
    has("fam-border-side", "<Card#a s=\"bt3:primary bb1 dashed\" />", "border_top=\"3 primary\"‖border_bottom=\"1\"‖border_style=\"dashed\"");
    has("fam-grid", "<Grid#a s=\"cols3 g8\" /><Grid#b s=\"grid160\" /><Card#c s=\"span2 rspan3\" />", "columns=3‖columns_min=160‖col_span=2‖row_span=3");
    has("fam-fx", "<Card#a s=\"blur4 bblur12 glass rot45 scale1.1 z5 clip\" />", "blur=4‖backdrop_blur=12‖glass=true‖rotate=45‖scale=1.1‖z=5‖clip=true");
    has("fam-anim", "<Card#a s=\"anim:fade-in dur400 delay100 loop trans200\" />", "animate=\"fade-in\"‖duration=400‖delay=100‖repeat=true‖transition=200");
    has("fam-pat", "<Card#a s=\"pat:dots patc:info/30 pats8 bgo40\" />", "pattern=\"dots\"‖pattern_color=\"alpha(info,30%)\"‖pattern_size=8‖bg_opacity=\"40%\"");
    has("fam-sq", "<Card#a s=\"sq48 round\" />", "width=48‖height=48‖radius=999");
    has("fam-shadow-color", "<Card#a s=\"sh:md:primary\" />", "elevation=\"md\"‖shadowColor=\"primary\"");
    has("fam-tg", "<Text#a s=\"tg:primary>info@90\">x</Text>", "text_gradient=\"primary,info,90\"");
    has("fam-pos", "<Card#a s=\"abs inset0 pointer self:center noselect\" />", "position=\"absolute\"‖inset=0‖cursor=\"pointer\"‖align_self=\"center\"‖select=false");
    has("fam-justify", "<Row#a s=\"wrap start\" /><Row#b s=\"end vctr hctr\" />", "wrap=true‖justify=\"start\"‖justify=\"end\"‖valign=\"center\"‖align=\"center\"");
    has("color-fn", "<Card#a s=\"bg:mix(primary,#fff,30)\" />", "bg=\"mix(primary,#fff,30)\"");
    has("longest-key", "<Card#a s=\"rot30 bgo20 minw5\" />", "rotate=30‖bg_opacity=\"20%\"‖min_width=5⊘radius=");
    // ── Fx 3: مقاييس الأحجام والإضافات ──
    has("sz-box", "<Card#a s=\"w:md maxw:xl minw:xs h:sm w:3xs\" />", "width=48‖max_width=640‖min_width=160‖height=240");
    has("sz-frac", "<Card#a s=\"w:2/3 maxw:1/2 h:3/12\" />", "width=\"66.6667%\"‖max_width=\"50%\"‖height=\"25%\"");
    has("sz-screen", "<Card#a s=\"w:screen h:screen\" /><Card#b s=\"screen\" />", "width=\"100vw\"‖height=\"100vh\"");
    has("sz-sq", "<Card#a s=\"sq:lg\" /><Card#b s=\"sq:xl round\" />", "width=64‖height=64‖width=96‖radius=999");
    has("sz-fs", "<Text#a s=\"fs:title\">x</Text><Text#b s=\"md:fs:2xl\">y</Text>", "size=20‖size_md=24");
    has("sz-space", "<Card#a s=\"p:md px:lg g:xs m:none\" />", "padding=16‖padding_x=24‖gap=4‖margin=0");
    has("sz-radius", "<Card#a s=\"r:lg\" /><Card#b s=\"r:xs\" />", "radius=16‖radius=4");
    has("sz-text", "<Text#a s=\"lh:relaxed ls:wide\">x</Text>", "line_height=1.65‖letter_spacing=1");
    has("sz-ar", "<Card#a s=\"ar:video\" /><Card#b s=\"ar:square\" />", "aspect=\"16:9\"‖aspect=1");
    has("sz-ctl", "<Button#a s=\"ctl:lg\">x</Button>", "min_height=52‖padding_x=20‖labelSize=18");
    has("sz-weight", "<Text#a s=\"fw:semibold\">x</Text><Text#b s=\"light\">y</Text>", "bold=true‖font_weight=600‖bold=false‖font_weight=300");
    has("sz-weight-b", "<Text#a s=\"fw300 b\">x</Text>", "bold=true⊘font_weight");
    has("fx3-ts", "<Text#a s=\"ts:md:primary\">x</Text><Text#b s=\"ts:sm\">y</Text>", "text_shadow=\"0 2 6 primary\"‖text_shadow=\"0 1 2 #00000059\"");
    has("fx3-tx", "<Card#a s=\"tx12 ty-8\" />", "translate_x=12‖translate_y=-8");
    has("fx3-deco", "<Text#a s=\"nodeco\">x</Text>", "decoration=\"none\"");
    err("err-sz-name", "<Card#a s=\"w:huge\" />", "2/3");
    err("err-sz-frac", "<Card#a s=\"w:5/4\" />", "غير صالحة");
    err("err-ctl", "<Button#a s=\"ctl:xxl\">x</Button>", "ctl:xs");
    err("err-ts-op", "<Text#a s=\"ts:sm:primary+10\">x</Text>", "hex");
    // توافق عكسي: بلا s= لا تغيير
    has("compat", "<Card#a padding=16 radius=8 bg=\"primary\" />", "padding=16‖radius=8");
    std::cout << (fails ? "FAILED " : "OK ") << runs - fails << "/" << runs << "\n";
    return fails ? 1 : 0;
}
