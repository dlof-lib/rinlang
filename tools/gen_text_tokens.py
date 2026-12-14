#!/usr/bin/env python3
"""مصدر واحد لعائلات النص الإضافية: tip · dp · hl · bx · gr · an · fs · al · btn (أزرار btn1…btn59).
عدّل الجدول ثم شغّل:  python3 tools/gen_text_tokens.py && node build.js  (وأعد بناء المحرّك الأصلي)."""
import json, re, pathlib
root = pathlib.Path(__file__).resolve().parent.parent
T = {}   # name -> (سمات المحرّك الأصلي, CSS للويب)

def box(bg, fg, border=None, radius=8, pad=10, mode="block", style="solid", extra=(), css=""):
    a = [("bg", bg), ("color", fg), ("radius", radius), ("padding", pad), ("text_box", mode)]
    c = f"background:{bg};color:{fg};border-radius:{radius}px;padding:{pad}px;display:{'block' if mode=='block' else 'inline-block'};"
    if border:
        a += [("border", 1), ("borderColor", border), ("border_style", style)]
        c += f"border:1px {style} {border};"
    return (a + list(extra), c + css)

# tip1…tip9: معلومة · نصيحة · تحذير · خطر · ملاحظة · فكرة · سؤال · مهم · اقتباس
for i, (bg, fg, bd) in enumerate([
        ("#e3f2fd","#0d47a1","#64b5f6"), ("#e8f5e9","#1b5e20","#81c784"), ("#fff8e1","#7a4f01","#ffca28"),
        ("#ffebee","#b71c1c","#e57373"), ("#eceff1","#263238","#90a4ae"), ("#f3e5f5","#4a148c","#ba68c8"),
        ("#e0f7fa","#006064","#4dd0e1"), ("#fce4ec","#880e4f","#f06292")], 1):
    T[f"tip{i}"] = box(bg, fg, bd)
T["tip9"] = box("#f5f5f5", "#424242", "#bdbdbd", extra=[("italic","true")], css="font-style:italic;")

# dp1…dp7: ظلّ ساقط متدرّج العمق
for i, (y, blur, alpha) in enumerate([(1,1,"40"),(2,3,"45"),(3,5,"50"),(4,7,"55"),(6,10,"60"),(8,14,"70"),(12,20,"80")], 1):
    v = f"0px {y}px {blur}px #000000{alpha}"
    T[f"dp{i}"] = ([("text_shadow", v)], f"text-shadow:{v};")

# hl1…hl7: قلم تظليل (أصفر · أخضر · أزرق · وردي · برتقالي · بنفسجي · رمادي)
for i, bg in enumerate(["#fff176","#b9f6ca","#b3e5fc","#f8bbd0","#ffcc80","#e1bee7","#e0e0e0"], 1):
    T[f"hl{i}"] = box(bg, "#1a1a1a", radius=4, pad=2, mode="inline")

# bx1…bx5: مربّع محدَّد · ناعم · حبّة · داكن · متقطّع
T["bx1"] = box("#00000000", "text", "border", mode="inline")
T["bx2"] = box("#80808022", "text", mode="inline")
T["bx3"] = box("#80808022", "text", "border", radius=999, mode="inline")
T["bx4"] = box("#212121", "#ffffff", mode="inline")
T["bx5"] = box("#00000000", "text", "primary", mode="inline", style="dashed")

# gr1…gr6: شريط بتدرّج لوني
for i, (c1, c2) in enumerate([("#1565c0","#6a1b9a"),("#00695c","#2e7d32"),("#c62828","#ad1457"),
                              ("#e65100","#bf360c"),("#283593","#00838f"),("#212121","#546e7a")], 1):
    a, c = box(c1, "#ffffff", radius=12, pad=14, css=f"background:linear-gradient(90deg,{c1},{c2});")
    T[f"gr{i}"] = (a + [("gradient", f"{c1},{c2},90")], c)

# an1…an9: حركات (الأصلي: text_animation · الويب: keyframes)
for i, (name, rule) in enumerate([
        ("fade-in","1s ease both"), ("slide-up",".8s ease both"), ("zoom-in",".6s ease both"), ("bounce","1.2s ease infinite"),
        ("shake",".6s linear infinite"), ("pulse","1.4s ease-in-out infinite"), ("blink","1s steps(2,start) infinite"),
        ("glow","1.6s ease-in-out infinite alternate"), ("rainbow","3s linear infinite")], 1):
    T[f"an{i}"] = ([("text_animation", name)], f"display:inline-block;animation:in-an-{name} {rule};")

# fs1…fs9: أحجام · al1…al3: محاذاة
for i, px in enumerate([10,12,14,16,20,24,32,48,64], 1):
    T[f"fs{i}"] = ([("size", px)], f"font-size:{px}px;")
for i, al in enumerate(["start","center","end"], 1):
    T[f"al{i}"] = ([("text_align", al)], f"display:block;text-align:{al};")


# btn1…btn59: اختصارات الأزرار — وسماً <btn1 onTap=go>حفظ</btn1> أو سمة <Button btn1 btn25>.
#   1–6 ممتلئة · 7–12 محدَّدة · 13–18 شبحية (primary secondary success warning danger info) · 19 رابط 20 تدرّج 21 زجاج
#   22 حبّة 23 مربّع · 24–27 أحجام xs small large xl · 28–33 ناعمة (soft/tonal) · 34–39 مرتفعة (ظل ملوّن)
#   40–47 ممتلئة و48–55 محدَّدة بألوان إضافية (neutral dark slate pink purple teal orange indigo)
#   56 بعرض كامل · 57 دائرة · 58 زوايا 16 · 59 زوايا 24
# تخصيص إضافي (ويب+أصلي): accent=لون/دور · shape=pill|circle|square · size=xs…xl · radius · elevation · textColor …
# الويب: كل القواعد تستعمل --bt (لون النغمة) و--bt-on (لون النص عليه) فيغيّرهما accent= فتتبعه الحالات كلها.
# الأصلي: Button بسمات tone/variant/size/shape (موجودة في المحرّك)؛ النغمات غير الدورية تُمرَّر كـ bg=#hex.
BR = {}   # name -> قواعد CSS كاملة للويب (تتقدّم على .in-button الأساسي بزيادة المحدِّد)
# (الاسم، لون الويب (يُفضَّل متغيّر ثيم)، نص الويب عليه، سمة الأصلي: دور أو #hex، hex تقريبي للأصلي لمزج ألفا)
TONES = [("primary", "var(--in-primary,#6C5CE7)", "#fff", "primary", "#7C5CFF"),
         ("secondary", "var(--in-secondary,#8E8AA8)", "#fff", "secondary", "#5AC8FA"),
         ("success", "var(--in-success,#2EB872)", "#fff", "success", "#2EA043"),
         ("warning", "var(--in-warning,#E5A100)", "#1a1a1a", "warning", "#D4A72C"),
         ("danger", "var(--in-danger,#D14545)", "#fff", "danger", "#D14545"),
         ("info", "var(--in-info,#2F7DC4)", "#fff", "info", "#3A6EC4")]
EXTRA = [("neutral", "var(--in-neutral,#8B899C)", "#fff", "neutral", "#8B899C"), ("dark", "#212121", "#fff", "#212121", "#212121"),
         ("slate", "#607D8B", "#fff", "#607D8B", "#607D8B"), ("pink", "#E91E63", "#fff", "#E91E63", "#E91E63"),
         ("purple", "#8E24AA", "#fff", "#8E24AA", "#8E24AA"), ("teal", "#00897B", "#fff", "#00897B", "#00897B"),
         ("orange", "#FB8C00", "#1a1a1a", "#FB8C00", "#FB8C00"), ("indigo", "#3949AB", "#fff", "#3949AB", "#3949AB")]
BTN_BASE = "display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;"
HV = ":hover:not(:disabled)"; AC = ":active:not(:disabled)"; FV = ":focus-visible"
def btn(i, native, rules, tone=None):
    sel = f".in-button.in-t-btn{i}"
    T[f"btn{i}"] = (native, BTN_BASE)
    head = (f"--bt:{tone[1]};--bt-on:{tone[2]};" if tone else "")
    BR[f"btn{i}"] = [sel + "{" + BTN_BASE + head + rules[0] + "}"] + [sel + r[0] + "{" + r[1] + "}" for r in rules[1:]]
def nat(t, variant, extra=()):                 # سمات الأصلي لنغمة: دور ⇒ tone، وإلا bg=#hex
    base = [("tone", t[3])] if not t[3].startswith("#") else [("bg", t[3])]
    return base + [("variant", variant)] + list(extra)
def on_nat(t):                                 # نص داكن على الأصفر/الفاتح، وإلا الافتراضي
    return [("textColor", t[2])] if t[2] != "#fff" else []
TR = "transition:filter .15s,background .15s,box-shadow .15s,transform .08s;"
def fill(i, t):
    btn(i, nat(t, "fill", on_nat(t)), ["background:var(--bt);color:var(--bt-on);" + TR,
        (HV, "filter:brightness(1.1);"), (AC, "filter:brightness(.92);transform:translateY(1px);"), (FV, "outline-color:var(--bt);")], t)
def outline(i, t):
    btn(i, nat(t, "outline"), ["background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);" + TR,
        (HV, "background:color-mix(in srgb,var(--bt) 12%,transparent);"), (AC, "background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);"), (FV, "outline-color:var(--bt);")], t)
def ghost(i, t):
    btn(i, nat(t, "ghost"), ["background:transparent;color:var(--bt);" + TR,
        (HV, "background:color-mix(in srgb,var(--bt) 12%,transparent);"), (AC, "background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);"), (FV, "outline-color:var(--bt);")], t)
def soft(i, t):                                # خلفية ناعمة بلون النغمة + نص بها (الأصلي: bg بألفا منخفضة)
    btn(i, [("bg", t[4] + "29"), ("variant", "fill"), ("textColor", t[4])],
        ["background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);" + TR,
         (HV, "background:color-mix(in srgb,var(--bt) 26%,transparent);"), (AC, "transform:translateY(1px);"), (FV, "outline-color:var(--bt);")], t)
def raised(i, t):                              # ممتلئ + ظل ملوّن يرتفع عند المرور
    btn(i, nat(t, "fill", on_nat(t) + [("elevation", 3)]),
        ["background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);" + TR,
         (HV, "transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);"), (AC, "transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);"), (FV, "outline-color:var(--bt);")], t)
for k, t in enumerate(TONES):
    fill(1 + k, t); outline(7 + k, t); ghost(13 + k, t); soft(28 + k, t); raised(34 + k, t)
for k, t in enumerate(EXTRA):
    fill(40 + k, t); outline(48 + k, t)
P = TONES[0]
btn(19, [("tone", "primary"), ("variant", "link")],
    ["background:none;min-height:0;padding:0 2px;color:var(--bt);text-decoration:underline;text-underline-offset:3px;", (HV, "opacity:.8;"), (AC, "opacity:.65;"), (FV, "outline-color:var(--bt);")], P)
btn(20, [("tone", "primary"), ("variant", "gradient")],
    ["background:linear-gradient(135deg,var(--bt),color-mix(in srgb,var(--bt) 55%,var(--in-secondary,#8E8AA8)));color:var(--bt-on);" + TR,
     (HV, "filter:brightness(1.1);"), (AC, "filter:brightness(.92);transform:translateY(1px);"), (FV, "outline-color:var(--bt);")], P)
btn(21, [("tone", "primary"), ("variant", "glass")],
    ["background:color-mix(in srgb,var(--bt) 18%,transparent);color:var(--bt);-webkit-backdrop-filter:blur(8px);backdrop-filter:blur(8px);box-shadow:inset 0 0 0 1px color-mix(in srgb,var(--bt) 35%,transparent);" + TR,
     (HV, "background:color-mix(in srgb,var(--bt) 28%,transparent);"), (AC, "transform:translateY(1px);"), (FV, "outline-color:var(--bt);")], P)
btn(22, [("shape", "pill")], ["border-radius:999px;"])
btn(23, [("radius", 0)], ["border-radius:0;"])
for i, (nm, h, pad, fs) in enumerate([("xs", 28, 10, 12), ("small", 34, 12, 13), ("large", 52, 20, 18), ("xl", 60, 26, 20)], 24):
    btn(i, [("size", nm)], [f"min-height:{h}px;padding:0 {pad}px;font-size:{fs}px;"])
btn(56, [("width", "100%")], ["display:flex;width:100%;"])
btn(57, [("shape", "circle"), ("width", 44)], ["border-radius:50%;aspect-ratio:1;padding:0;min-width:44px;"])
btn(58, [("radius", 16)], ["border-radius:16px;"])
btn(59, [("radius", 24)], ["border-radius:24px;"])
BTN_N = 59

# ---- المخرجات ----
def rin(v): return str(v) if isinstance(v, int) or v == "true" else json.dumps(v)
def cq(s): return json.dumps(s)
h = ["// ملف مولَّد بواسطة tools/gen_text_tokens.py — لا تعدّله يدوياً.", "#pragma once", "#include <map>", "#include <string>",
     "#include <utility>", "#include <vector>", "", "namespace indsin {",
     "using ExtTextToken = std::vector<std::pair<const char*, const char*>>;",
     "inline const std::map<std::string, ExtTextToken>& extTextTokens() {",
     "    static const std::map<std::string, ExtTextToken> t = {"]
for n, (a, _) in T.items():
    h.append(f"        {{{cq(n)}, {{" + ", ".join(f"{{{cq(k)}, {cq(rin(v))}}}" for k, v in a) + "}},")
h += ["    };", "    return t;", "}", "} // namespace indsin", ""]
(root/"app/src/main/cpp/indsin/rin_indsin_text_tokens_ext.h").write_text("\n".join(h), encoding="utf-8")

def web(css):  # أدوار الثيم → متغيّرات CSS
    css = re.sub(r"color:text;", "color:var(--in-text);", css)
    css = css.replace("solid border;", "solid var(--in-border,#8886);").replace("dashed primary;", "dashed var(--in-primary);")
    return css
css = ["/* gen:text-tokens */"] + [f".in-t-{n}{{{web(c)}}}" for n, (_, c) in T.items() if n not in BR]
for _r in BR.values(): css += _r
css += ["@keyframes in-an-fade-in{from{opacity:0}}", "@keyframes in-an-slide-up{from{opacity:0;transform:translateY(12px)}}",
        "@keyframes in-an-zoom-in{from{opacity:0;transform:scale(.6)}}", "@keyframes in-an-bounce{50%{transform:translateY(-6px)}}",
        "@keyframes in-an-shake{25%{transform:translateX(-3px)}75%{transform:translateX(3px)}}", "@keyframes in-an-pulse{50%{transform:scale(1.08)}}",
        "@keyframes in-an-blink{to{visibility:hidden}}", "@keyframes in-an-glow{from{text-shadow:0 0 2px currentColor}to{text-shadow:0 0 14px currentColor}}",
        "@keyframes in-an-rainbow{to{filter:hue-rotate(360deg)}}",
        "@media (prefers-reduced-motion:reduce){" + ",".join(f".in-t-an{i}" for i in range(1,10)) + "{animation:none}" + ",".join(f".in-button.in-t-btn{i}" for i in range(1,BTN_N+1)) + "{transition:none}}", "/* end:text-tokens */"]
def put(rel, block, pat, anchor=None):
    p = root/rel; s = p.read_text(encoding="utf-8")
    if re.search(pat, s, re.S): s = re.sub(pat, lambda m: block, s, count=1, flags=re.S)
    elif anchor is None: s = s.rstrip("\n") + "\n" + block + "\n"
    else:
        assert anchor in s, (rel, anchor); s = s.replace(anchor, anchor + " " + block, 1)
    p.write_text(s, encoding="utf-8")
put("assets/nasij-widgets.css", "\n".join(css), r"/\* gen:text-tokens \*/.*?/\* end:text-tokens \*/")
js = "/* gen */ " + json.dumps(list(T)) + ".forEach(add); /* end */"
for rel in ("src/07-indsin.js", "assets/nasij-widgets.js"):
    put(rel, js, r"/\* gen \*/ .*? /\* end \*/", "'mono'].forEach(add);" if rel.startswith("src") else '"mono"].forEach(add);')
print(len(T), "tokens")
