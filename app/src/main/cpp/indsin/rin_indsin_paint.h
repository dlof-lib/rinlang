// indsin/rin_indsin_paint.h — Dye: paint engine (Strand geometry -> DrawList -> raster/JSON).
#pragma once
#include "rin_indsin_font.h"
#include "rin_indsin_typography.h" // الخطوط/الطباعة: FontLoad/FontDisplay/FontVariant/FontFeature/VariableFont/SystemFont/CustomFont + TextTransform/TextShadow/LanguageTag
#include "rin_indsin_strand.h"
#include "rin_indsin_tokens.h"
#include "rin_indsin_webconcepts.h" // مفاهيم تخطيط الويب: z/overflow/visibility/scroll في الرسم
#include "rin_indsin_layout.h" // splitCsv() -- reused here for DonutChart's data=/colors= parsing, same as Breadcrumb/Pagination already reuse it via rin_indsin_components_ext.h
#include "rin_indsin_overlay.h" // OverlayLayer -- see paintWithOverlay() below
#include "rin_indsin_icons.h"   // IconRegistry -- §18
#include "rin_indsin_pathraster.h" // تسطيح مسارات SVG لـ DrawOp::STROKE_PATH
#include "rin_indsin_validate.h"  // field type validation (email/number/tel/url)
#include <cctype>
#include "rin_indsin_video.h"
#include <fstream>
#include <sstream>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <zlib.h>

namespace indsin {

// Color, parseHexColor, and the semantic Theme/Pattern-Book machinery now live in
// rin_indsin_tokens.h (Rin Indsin's Color Engine) — this file only resolves a Strand's final
// paint color from it, keeping the per-kind fallback palette below as the last resort when
// neither `tone=`, `type=` (Banner), nor an explicit `color=` attribute is present.
inline Color colorForKind(StrandKind k) {
    switch (k) {
        case StrandKind::CARD:   return themeRegistry().active().surface;
        case StrandKind::BUTTON: return themeRegistry().active().primary;
        case StrandKind::TEXT:   return themeRegistry().active().text;
        case StrandKind::IMAGE:  return {70,70,90};
        case StrandKind::DIVIDER:return themeRegistry().active().border;
        case StrandKind::BANNER: return themeRegistry().active().neutral; // "custom"/unset default; see bannerTypeColor()
        case StrandKind::BOX:    return themeRegistry().active().surface;
        case StrandKind::AVATAR: return themeRegistry().active().neutral;
        case StrandKind::INPUT:
        case StrandKind::TEXTAREA: return themeRegistry().active().surface;
        case StrandKind::DIALOG: return themeRegistry().active().surface;
        case StrandKind::TOOLTIP: return themeRegistry().active().neutral;
        case StrandKind::PROGRESS: return themeRegistry().active().primary; // filled portion default; track uses border
        case StrandKind::BADGE:  return themeRegistry().active().primary;
        case StrandKind::ICON:   return themeRegistry().active().text; // a plain glyph reads as text-toned by default
        case StrandKind::ICONBUTTON: return themeRegistry().active().primary; // same default as Button
        case StrandKind::OBJECT: return themeRegistry().active().surface; // §21: Card-like panel

        // Ready-elements expansion:
        case StrandKind::LINK:   return themeRegistry().active().primary; // reads as a link, not plain text
        case StrandKind::RADIO:  return themeRegistry().active().primary; // same tone role as Checkbox/Switch
        case StrandKind::SWITCH:
        case StrandKind::CHECKBOX: return themeRegistry().active().primary; // were falling to `background` => an invisible "on" track/box
        case StrandKind::SLIDER: return themeRegistry().active().primary; // filled portion + thumb, same as Progress
        case StrandKind::SEARCH:
        case StrandKind::SELECT:
        case StrandKind::FILE:
        case StrandKind::DATE:
        case StrandKind::TIME:
        case StrandKind::CODE_EDITOR: return themeRegistry().active().surface; // same field box as Input/TextArea
        case StrandKind::CALCULATOR:  return themeRegistry().active().surface; // self-contained widget panel

        // UI/UX Library Expansion:
        case StrandKind::TAG:      return themeRegistry().active().primary; // same tone role as Badge
        case StrandKind::KBD:      return themeRegistry().active().surface;
        case StrandKind::SKELETON: return themeRegistry().active().border; // muted placeholder block
        case StrandKind::SPINNER:  return themeRegistry().active().primary;
        case StrandKind::DONUT_CHART: return themeRegistry().active().surface; // segments carry their own colors
        case StrandKind::SPARKLINE: case StrandKind::BAR_CHART: case StrandKind::PROGRESS_RING:
            return themeRegistry().active().surface; // الرسم نفسه يحمل ألوانه

        default: return themeRegistry().active().background;
    }
}
// Banner-specific palette for its `type` attr (info/success/warning/error/action/progress/custom):
// these map onto the same semantic Theme roles a `tone=` attribute would use elsewhere, so a
// Banner's "warning" type and a Button's tone="warning" always render the same color.
inline Color bannerTypeColor(const std::string& type) {
    const Theme& th = themeRegistry().active();
    if (type == "success")  return th.success;
    if (type == "warning")  return th.warning;
    if (type == "error")    return th.danger;
    if (type == "action")   return th.primary;
    if (type == "progress") return th.info;
    if (type == "info")     return th.info;
    return colorForKind(StrandKind::BANNER); // "custom" / unset -> neutral
}
// Hex-formats a resolved Color for the JSON bridge (see fabricToJson's "resolvedColor" field
// below) -- the Kotlin/Compose preview renderer (IndsinFabricView.kt) has no access to the native
// Color Engine (tone=/color=<role> resolution, the active @theme=), so without this the preview
// can only ever understand a literal "color=\"#RRGGBB\"" written straight into the .rin source
// and otherwise falls back to its own hardcoded palette -- silently ignoring tone=, a semantic
// color=<role> name, and any non-default @theme= entirely. Emitting the already-resolved color
// here makes fabricToJson's output the same single source of truth for paint color that
// Dye::paintInto() already uses to rasterize the "real" (PNG-export) path.
// Hex-formats a resolved Color for the JSON bridge (see fabricToJson's "resolvedColor" field
// below) -- the Kotlin/Compose preview renderer (IndsinFabricView.kt) has no access to the native
// Color Engine (tone=/color=<role> resolution, the active @theme=), so without this the preview
// can only ever understand a literal "color=\"#RRGGBB\"" written straight into the .rin source
// and otherwise falls back to its own hardcoded palette -- silently ignoring tone=, a semantic
// color=<role> name, and any non-default @theme= entirely. Emitting the already-resolved color
// here makes fabricToJson's output the same single source of truth for paint color that
// Dye::paintInto() already uses to rasterize the "real" (PNG-export) path.
//
// Always 6-digit RGB (alpha is carried separately as its own JSON field -- see resolvedAlpha /
// fabricToJson below) so every existing consumer of a 7-char "#RRGGBB" string keeps working
// unchanged even now that Color itself carries alpha.
inline std::string colorToHex(Color c) { return rincolor::toHex6(c); }
// 0..1 alpha as a plain fraction, for JSON consumers that want to composite/opacity a fill
// themselves (Kotlin's Color.argb(), a Canvas/GPU backend's own paint alpha, etc.).
inline double colorAlphaUnit(Color c) { return rincolor::unitFromAlpha(c.a); }

// Reads a color-family attribute's raw value as either a literal (#hex/rgb()/rgba()/hsl()/
// hsla()/named) or a semantic Theme role name ("primary"/"danger"/...) -- the one bit of
// "does this string mean a literal or a role" logic every color= / background= / borderColor=
// attribute needs, factored out so all three share it instead of re-deriving it.
inline bool resolveColorAttr(const StrandPtr& s, const std::string& key, Color& out) {
    auto v = s->attr(key);
    if (!v || v->kind != Value::Kind::STRING || v->str.empty()) return false;
    if (looksLikeHexColor(v->str)) { out = parseHexColor(v->str, out); return true; }
    return resolveSemanticColor(v->str, out);
}

// Resolves a Strand's paint color, in order:
//   1. tone="<role>"   — semantic Theme role (primary/success/danger/...), the Color Engine's
//                         intended everyday spelling — see spec §8/§9 ("Button { tone: primary; }").
//   2. type="<...>"    — Banner-only notification-kind shorthand (backward compatible).
//   3. color="..."     — any literal (#RRGGBB, #RRGGBBAA, rgb()/rgba(), hsl()/hsla(), a named
//                         CSS color like "tomato") or a semantic role name — still supported for
//                         one-off overrides, now with real alpha and the engine's full syntax.
//   4. background="..."— same literal/role syntax as color=, checked when color= is absent, for
//                         sources that spell a fill this way (matches the `background`/`element_
//                         background` attribute the schema already recognized but never painted).
//   5. per-kind theme-based default (colorForKind / bannerTypeColor).
// Finally, opacity="0..1" (or "0%..100%"), if present, scales whatever alpha the color above
// already carries -- so `color="rgba(255,0,0,0.5)" opacity="0.5"` composes to alpha 0.25, the
// same layering CSS's own `opacity` gives a color that already has its own alpha.
inline Color resolveColor(const StrandPtr& s) {
    Color fallback = (s->kind == StrandKind::BANNER)
        ? bannerTypeColor(s->attrStr("type", ""))
        // Link concepts (docs/link.md): `visited="true"` swaps the default (untoned) link color
        // for a muted violet, the same convention the web uses to tell an already-followed link
        // apart from a fresh one — checked at the same fallback precedence level as colorForKind's
        // plain LINK->primary default, so an explicit tone=/color= below still overrides either.
        : (s->kind == StrandKind::LINK && s->attrStr("visited", "false") == "true")
            ? Color{160, 130, 255}
            : colorForKind(s->kind);

    Color resolved = fallback;
    bool found = false;
    if (auto tone = s->attr("tone")) {
        Color c;
        if (tone->kind == Value::Kind::STRING && resolveSemanticColor(tone->str, c)) { resolved = c; found = true; }
    }
    // `bg=` is the explicit fill spelling: it wins over color= (which, on a text-bearing box, is then its text color).
    if (!found && resolveColorAttr(s, "bg", resolved)) found = true;
    if (!found && resolveColorAttr(s, "color", resolved)) found = true;
    if (!found && resolveColorAttr(s, "background", resolved)) found = true;

    // `opacity=` is applied to the whole strand subtree by applyBoxStyling() (fill, border, text and children together).
    return resolved;
}

// Resolves a Strand's border/stroke color: an explicit `borderColor=` literal or role name,
// else the active Theme's `border` slot -- the same two-tier fallback resolveColor() uses for
// fill, just anchored on the border role instead of a per-kind default.
inline Color resolveBorderColor(const StrandPtr& s) {
    Color out = themeRegistry().active().border;
    resolveColorAttr(s, "borderColor", out);
    return out;
}

// SCRIM_RECT (Overlay Engine, rin_indsin_overlay.h): visually a FILL_RECT, distinguished only so a
// renderer that wants to special-case scrims still can — Color now carries real alpha (see
// rin_color.h), so this DrawCommand's own .color.a IS the scrim's actual translucency, not a
// renderer-side convention keyed on the op the way it had to be before the Color Engine existed.
// rasterizeToBuffer() below alpha-blends every DrawCommand the same way regardless of op.
enum class DrawOp { FILL_RECT, STROKE_RECT, TEXT_RUN, SCRIM_RECT, STROKE_ARC, STROKE_PATH };
// STROKE_PATH: مسار SVG في `text` على شبكة 24x24 تُمدَّد إلى مربّع `bounds` (متمركز)؛ strokeWidth بوحدات الشبكة (2 افتراضياً)،
// أطراف ومفاصل دائرية، لون `color`. هو ما يرسم الأيقونات المتجهية (مدمجة بـ vector="true" أو مستوردة من api).
// startAngleDeg/sweepAngleDeg only mean anything for STROKE_ARC (0deg = 3 o'clock, clockwise,
// matching Android's Canvas.drawArc convention exactly so IndsinFabricView.kt can pass them
// straight through -- see its drawArcCommand()/drawSpinner()/drawDonutChart()). Every other op
// ignores them (left at their defaults), same as radius/strokeWidth already sit unused on
// TEXT_RUN today.
struct DrawCommand { DrawOp op; Rect bounds; Color color; std::string text; StrandId owner; double radius = 0; double strokeWidth = 0; double startAngleDeg = 0; double sweepAngleDeg = 360;
    // TEXT_RUN style (filled by Dye::paintInto's post-pass; 0 = unset): px font size, align 0=start(auto RTL) 1=center 2=end, bold, single-line (ellipsize) vs wrapped.
    double fontSize = 0; int align = 0; bool bold = false; bool singleLine = false;
    // Linear gradient fill (FILL_RECT only): from `color` to `color2` along `angleDeg` (CSS convention: 180 = top->bottom, 90 = left->right).
    std::vector<Color> stops; /* >= 2 colors => linear gradient (equal spacing), stops[0] == color */ double angleDeg = 180;
    bool isGradient() const { return stops.size() >= 2; }
    // Drop shadow under a FILL_RECT (box-shadow semantics): blur radius px, y offset, spread, color (alpha = strength). 0 blur / a=0 => none.
    double shadowBlur = 0, shadowDy = 0, shadowSpread = 0; Color shadowColor{0, 0, 0, 0};
    bool hasShadow() const { return shadowBlur > 0 && shadowColor.a > 0; }
    // ---- Typography / Text-FX (TEXT_RUN فقط؛ كلها افتراضياً "غير مضبوطة" فلا يتغيّر شيء لمن لا يستعملها) ----
    // يملؤها Dye::paintInto (طباعة ثابتة) و TextFxRuntime (حركة)؛ انظر rin_indsin_typography.h / rin_indsin_textfx.h.
    std::string fontFamily;            // حزمة CSS كاملة ("" = افتراضي المضيف)
    int fontWeight = 0;                // 1..1000 (0 = غير مضبوط؛ bold يبقى true عند >= 600)
    bool italic = false; double oblique = 0; // oblique: درجات ميل (CSS)
    std::string fontCss;               // قواعد إضافية: font-variant/feature-settings/variation-settings/stretch/kerning
    std::string fontFeatures, fontVariations; // قيم CSS الجاهزة (للمضيفات التي تمرّرها كما هي)
    std::string fontStatus;            // idle|loading|loaded|error للخط المخصّص ("" = لا خط مخصّص)
    bool fontBlocked = false;          // FontDisplay: فترة الحجب — تتجاهل المُرسِمات الأصلية هذا النص (HTML يترك القرار للمتصفح)
    std::string lang, dir;             // وسم اللغة وLTR/RTL/auto
    std::string textTransform;         // text_transform المطبَّق على text ("" = none) — لإعادة تطبيقه عند استبدال النص (TextFx)
    double rotateDeg = 0;              // دوران النص حول مركز صندوقه
    std::vector<TextShadow> textShadows;
    std::vector<GlyphFx> glyphFx;      // تأثير لكل وحدة (حرف/كلمة)؛ فارغ = موحّد
    int glyphUnit = 0;                 // 0 لا شيء · 1 حروف · 2 كلمات
    double clipL = 0, clipT = 0, clipR = 0, clipB = 0; // كسور مقصوصة من كل جهة (TextReveal)
};
using DrawList = std::vector<DrawCommand>;

// The scrim's color, ~55% black — a fixed near-black rather than a Theme role, since a scrim
// dims *whatever theme is active* rather than participating in it the way primary/surface/etc.
// do. The alpha here (140/255) matches IndsinFabricView.kt's own scrimColor exactly, so the two
// renderers dim a modal's backdrop by the same amount now that both understand real alpha.
inline Color scrimColor() { return {0, 0, 0, 140}; }

// ---- Shadows: `elevation=` tokens, `shadow=` blur, `shadowColor=`, `shadowY=` --------------------------------
// elevation (none/xs/sm/md/lg/xl or 0..5) mirrors rin_indsin_system.h's Elevation table (kept in sync by hand: that
// header includes this one). `shadow=N` is the older blur-only spelling (Android already drew it: dy = N/2.5, ~47% black).
// `shadowColor="#6C5CE7"` turns either into a colored glow; `shadowY=` overrides the offset.
struct ShadowSpec { double blur = 0, dy = 0, spread = 0; Color color{0, 0, 0, 0}; };
inline bool resolveShadow(const StrandPtr& s, ShadowSpec& out) {
    static const double table[6][4] = {{0,0,0,0},{2,1,0,0.12},{4,2,0,0.14},{8,4,0,0.16},{16,8,1,0.18},{24,12,2,0.22}};
    ShadowSpec sp; bool any = false;
    if (auto e = s->attr("elevation")) {
        int lvl = -1;
        if (e->kind == Value::Kind::NUMBER) lvl = (int)std::lround(e->number);
        else if (e->kind == Value::Kind::STRING) {
            static const char* names[] = {"none","xs","sm","md","lg","xl"};
            for (int i = 0; i < 6; i++) if (e->str == names[i]) lvl = i;
            if (lvl < 0 && e->str.size() == 1 && e->str[0] >= '0' && e->str[0] <= '5') lvl = e->str[0] - '0';
        }
        if (lvl > 5) lvl = 5;
        if (lvl > 0) { sp.blur = table[lvl][0]; sp.dy = table[lvl][1]; sp.spread = table[lvl][2]; sp.color = Color{0, 0, 0, (unsigned char)std::lround(table[lvl][3] * 255 * 2.0)}; any = true; }
    }
    if (auto sh = s->attr("shadow")) {
        double n = sh->asNumber(0);
        if (n > 0) { sp.blur = n; sp.dy = n / 2.5; sp.spread = 0; sp.color = Color{0, 0, 0, 120}; any = true; }
    }
    if (!any && !s->attr("elevation") && !s->attr("shadow")) {   // افتراض الثيم الحديث: ظلّ ناعم للبطاقات والأزرار الممتلئة
        const Theme& th = themeRegistry().active();
        int lvl = s->kind == StrandKind::CARD ? th.cardElevation : (s->kind == StrandKind::BUTTON && resolveButtonTreatment(*s) == ButtonTreatment::FILL) ? th.buttonElevation : 0;
        if (lvl > 5) lvl = 5;
        if (lvl > 0) { sp.blur = table[lvl][0]; sp.dy = table[lvl][1]; sp.spread = table[lvl][2]; sp.color = Color{0, 0, 0, (unsigned char)std::lround(table[lvl][3] * 255 * 2.0)}; any = true; }
    }
    if (!any) return false;
    Color gc;
    if (resolveColorAttr(s, "shadowColor", gc)) { unsigned char a = sp.color.a; sp.color = gc; if (gc.a == 255) sp.color.a = std::max<unsigned char>(a, 90); }
    if (auto y = s->attr("shadowY")) sp.dy = y->asNumber(sp.dy);
    out = sp;
    return true;
}

// ---- Canvas (screen background) -----------------------------------------------------------------
// Before this, the area behind the Fabric was a hard-coded gray (the rasterizer's initial fill / the
// HTML export's `#121212`), independent of the active theme and impossible to change. The canvas color
// now resolves, first match wins:
//   1. the root's `canvas="..."` (what `<Screen bg=...>` writes)  — any literal or theme role
//   2. the host's default background (rin_indsin_session_set_default_background) — an app/user setting
//   3. the active theme's `background` role
// ---- Gradient spec: "c1,c2[,angle]" (commas inside rgb()/hsl() are respected) --------------------------------
// Used by `gradient=` on any box and by `canvas=`/`<Screen bg="#0B1020,#1A1040,160">` for the screen background.
inline bool parseGradientSpec(const std::string& spec, std::vector<Color>& stops, double& angle) {
    std::vector<std::string> parts; std::string cur; int depth = 0;
    for (char ch : spec) {
        if (ch == '(') depth++; else if (ch == ')') depth = std::max(0, depth - 1);
        if (ch == ',' && depth == 0) { parts.push_back(cur); cur.clear(); } else cur += ch;
    }
    parts.push_back(cur);
    for (auto& p : parts) { size_t f = p.find_first_not_of(" \t"), l = p.find_last_not_of(" \t"); p = f == std::string::npos ? "" : p.substr(f, l - f + 1); }
    stops.clear(); angle = 180;
    size_t i = 0;
    for (Color sc; i < parts.size() && resolveColorExpr(parts[i], sc, 0); i++) stops.push_back(sc); // لون حرفي أو دور ثيم أو دالة
    if (stops.size() < 2 || stops.size() > 16) return false;
    if (i < parts.size()) { // one trailing number = the CSS angle; anything else is not a gradient spec
        if (i + 1 != parts.size()) return false;
        try { size_t k = 0; angle = std::stod(parts[i], &k); if (k != parts[i].size()) return false; } catch (...) { return false; }
    }
    return true;
}
struct CanvasInfo { Color color; const char* source; std::vector<Color> stops; double angle = 180; bool gradient() const { return stops.size() >= 2; } };
struct HostBackground { bool set = false; Color color{0, 0, 0}; std::vector<Color> stops; double angle = 180; };
inline CanvasInfo resolveCanvas(const StrandPtr& root, const HostBackground& host) {
    Color c = themeRegistry().active().background;
    if (root) {
        Color tmp = c;
        if (auto cv = root->attr("canvas")) {
            std::vector<Color> st; double ang;
            if (cv->kind == Value::Kind::STRING && cv->str.find(',') != std::string::npos && parseGradientSpec(cv->str, st, ang)) {
                for (auto& k : st) k.a = 255;
                CanvasInfo gi{st[0], "screen"}; gi.stops = st; gi.angle = ang; return gi;
            }
        }
        if (resolveColorAttr(root, "canvas", tmp)) { c = tmp; c.a = 255; return {c, "screen"}; }
    }
    if (host.set) {
        Color h = host.color; h.a = 255;
        CanvasInfo hi{h, "host"};
        if (host.stops.size() >= 2) { hi.stops = host.stops; hi.color = hi.stops[0]; hi.angle = host.angle; for (auto& k : hi.stops) k.a = 255; }
        return hi;
    }
    c.a = 255;
    return {c, "theme"};
}

struct Dye {
    bool canvasHandlesRoot = false; // set by paintFrame(): the root's default fill is replaced by the canvas
    // وراثة الطباعة (font/lang/text_transform/text_shadow/…): الأسلاف الحاليون أثناء النزول + الجذر كافتراضي للطبقات المنبثقة.
    std::vector<const Strand*> anc_; const Strand* rootDefaults_ = nullptr;
    DrawList paint(const StrandPtr& s) { DrawList list; rootDefaults_ = s.get(); anc_.clear(); paintInto(s, list); return list; }

    // Full frame: the canvas fill (screen background, W x H) first, then the document + overlay layer.
    DrawList paintFrame(const StrandPtr& root, OverlayLayer& layer, double W, double H, const HostBackground& host) {
        DrawList list;
        CanvasInfo ci = resolveCanvas(root, host);
        DrawCommand cv{DrawOp::FILL_RECT, Rect{0, 0, W, H}, ci.color, "", 0, 0, 0};
        if (ci.gradient()) { cv.stops = ci.stops; cv.angleDeg = ci.angle; }
        list.push_back(cv);
        canvasHandlesRoot = true;
        DrawList body = paintWithOverlay(root, layer);
        canvasHandlesRoot = false;
        list.insert(list.end(), body.begin(), body.end());
        return list;
    }

    // Overlay Engine (rin_indsin_overlay.h): paints the main document exactly as paint() above
    // always has, then appends the overlay layer strictly afterward, in its own back-to-front
    // order (see OverlayLayer's doc comment) -- a real second z-layer, not a hope that tree order
    // happened to put Dialog/Tooltip last. Each modal entry's scrim is pushed immediately before
    // that entry's own subtree, so scrim-then-box-then-its-children is the actual paint order for
    // every entry, exactly like a native overlay compositor draws a dimmed backdrop then its sheet.
    DrawList paintWithOverlay(const StrandPtr& root, OverlayLayer& layer) {
        DrawList list;
        rootDefaults_ = root.get(); anc_.clear();
        paintInto(root, list);
        for (auto& entry : layer.entries) {
            if (entry.scrim) list.push_back({DrawOp::SCRIM_RECT, entry.scrimRect, scrimColor(), "", entry.strand ? entry.strand->id : 0, 0, 0});
            paintInto(entry.strand, list);
        }
        return list;
    }
    // ---- Box styling (any strand; Box/Container is the natural host) ---------------------------------------------
    //   bg_opacity=0..1|N%          fill alpha only        opacity=0..1|N%            whole subtree (fill, border, text, children)
    //   border_top|right|bottom|left="W [color]"           one-sided borders (color literal or theme role; default = border color)
    //   border_style=dashed|dotted  (with border=W)        outline=W outline_color=… outline_offset=N   ring drawn outside the box
    //   pattern=stripes|vstripes|dots|grid|checker  pattern_color=#rrggbbaa  pattern_size=N   decorative fill inside the box
    //   shape=circle|pill           pill radius (circle also forces aspect 1 in layout)
    static bool parseFraction(const Value* v, double& out) {
        if (!v) return false;
        if (v->kind == Value::Kind::NUMBER) { out = v->number; return true; }
        if (v->kind != Value::Kind::STRING || v->str.empty()) return false;
        try {
            size_t i = 0; double n = std::stod(v->str, &i);
            if (i < v->str.size() && v->str[i] == '%') n /= 100.0;
            out = n; return true;
        } catch (...) { return false; }
    }
    static void scaleAlpha(Color& c, double k) { c.a = (unsigned char)std::lround(std::max(0.0, std::min(255.0, c.a * k))); }
    static bool parseSideBorder(const StrandPtr& s, const char* key, double& w, Color& col) {
        const Value* v = s->attr(key);
        if (!v) return false;
        std::string t = v->kind == Value::Kind::NUMBER ? std::to_string(v->number) : v->str;
        if (t.empty()) return false;
        size_t sp = t.find(' ');
        try { w = std::stod(sp == std::string::npos ? t : t.substr(0, sp)); } catch (...) { return false; }
        if (w <= 0) return false;
        col = resolveBorderColor(s);
        if (sp != std::string::npos) {
            std::string cs = t.substr(sp + 1);
            while (!cs.empty() && cs[0] == ' ') cs.erase(0, 1);
            Color tmp = col;
            if (looksLikeHexColor(cs)) col = parseHexColor(cs, col);
            else if (resolveSemanticColor(cs, tmp)) col = tmp;
        }
        return true;
    }
    static void dashedRect(DrawList& out, const Rect& b, double t, Color c, StrandId owner, bool dotted) {
        double len = dotted ? t : std::max(6.0, t * 3), gap = dotted ? t * 1.6 : len * 0.6, step = len + gap;
        auto edge = [&](double x0, double y0, double dx, double dy, double total) {
            for (double p = 0; p < total; p += step) {
                double l = std::min(len, total - p);
                Rect r = dx != 0 ? Rect{x0 + p, y0, l, t} : Rect{x0, y0 + p, t, l};
                out.push_back({DrawOp::FILL_RECT, r, c, "", owner, 0, 0});
            }
        };
        edge(b.x, b.y, 1, 0, b.w);                 // top
        edge(b.x, b.y + b.h - t, 1, 0, b.w);       // bottom
        edge(b.x, b.y + t, 0, 1, b.h - 2 * t);     // left
        edge(b.x + b.w - t, b.y + t, 0, 1, b.h - 2 * t); // right
    }
    void applyBoxStyling(const StrandPtr& s, DrawList& list, size_t first) {
        // shape=circle|pill: radius becomes half the short side (the box fill/stroke it already emitted).
        std::string shape = s->attrStr("shape", "");
        if (shape == "circle" || shape == "pill") {
            for (size_t i = first; i < list.size(); i++)
                if (list[i].owner == s->id && (list[i].op == DrawOp::FILL_RECT || list[i].op == DrawOp::STROKE_RECT))
                    list[i].radius = std::min(list[i].bounds.w, list[i].bounds.h) / 2.0;
        }
        size_t fillIdx = list.size();
        for (size_t i = first; i < list.size(); i++) if (list[i].op == DrawOp::FILL_RECT && list[i].owner == s->id) { fillIdx = i; break; }
        double f;
        if (fillIdx < list.size() && parseFraction(s->attr("bg_opacity"), f)) {
            scaleAlpha(list[fillIdx].color, f);
            for (auto& st : list[fillIdx].stops) scaleAlpha(st, f);
        }
        DrawList extra; // decorations drawn right after the box fill (under children)
        const Rect g = s->geometry;
        double rad = fillIdx < list.size() ? list[fillIdx].radius : 0;
        // dashed / dotted border: replace the solid stroke this strand emitted
        std::string bs = s->attrStr("border_style", "solid");
        if (bs == "dashed" || bs == "dotted") {
            for (size_t i = first; i < list.size(); i++) {
                if (list[i].op == DrawOp::STROKE_RECT && list[i].owner == s->id) {
                    dashedRect(extra, list[i].bounds, std::max(1.0, list[i].strokeWidth), list[i].color, s->id, bs == "dotted");
                    list.erase(list.begin() + i); if (fillIdx > i && fillIdx < list.size() + 1) fillIdx--; break;
                }
            }
        }
        // pattern
        std::string pat = s->attrStr("pattern", "");
        if (!pat.empty() && g.w > 0 && g.h > 0) {
            Color pc = themeRegistry().active().border; resolveColorAttr(s, "pattern_color", pc);
            if (!s->attr("pattern_color")) pc.a = 90;
            double sz = std::max(4.0, s->attrNum("pattern_size", 12));
            double inset = rad > 0 ? rad * 0.29 : 0;
            Rect in{g.x + inset, g.y + inset, g.w - 2 * inset, g.h - 2 * inset};
            auto cnt = [&](double step) { return (size_t)((in.w / step + 1) * (in.h / step + 1)); };
            if (pat == "dots" || pat == "checker") while (cnt(sz) > 700) sz *= 1.5;
            if (pat == "stripes") {            // horizontal bands
                for (double y = in.y; y < in.y + in.h; y += sz * 2) extra.push_back({DrawOp::FILL_RECT, Rect{in.x, y, in.w, std::min(sz, in.y + in.h - y)}, pc, "", s->id, 0, 0});
            } else if (pat == "vstripes") {
                for (double x = in.x; x < in.x + in.w; x += sz * 2) extra.push_back({DrawOp::FILL_RECT, Rect{x, in.y, std::min(sz, in.x + in.w - x), in.h}, pc, "", s->id, 0, 0});
            } else if (pat == "grid") {
                for (double y = in.y; y < in.y + in.h; y += sz) extra.push_back({DrawOp::FILL_RECT, Rect{in.x, y, in.w, 1}, pc, "", s->id, 0, 0});
                for (double x = in.x; x < in.x + in.w; x += sz) extra.push_back({DrawOp::FILL_RECT, Rect{x, in.y, 1, in.h}, pc, "", s->id, 0, 0});
            } else if (pat == "dots") {
                double d = std::max(2.0, sz / 4);
                for (double y = in.y + sz / 2; y < in.y + in.h; y += sz)
                    for (double x = in.x + sz / 2; x < in.x + in.w; x += sz)
                        extra.push_back({DrawOp::FILL_RECT, Rect{x - d / 2, y - d / 2, d, d}, pc, "", s->id, d / 2, 0});
            } else if (pat == "checker") {
                int iy = 0;
                for (double y = in.y; y < in.y + in.h; y += sz, iy++) { int ix = 0;
                    for (double x = in.x; x < in.x + in.w; x += sz, ix++)
                        if ((ix + iy) % 2 == 0) extra.push_back({DrawOp::FILL_RECT, Rect{x, y, std::min(sz, in.x + in.w - x), std::min(sz, in.y + in.h - y)}, pc, "", s->id, 0, 0}); }
            }
        }
        // one-sided borders
        { double w; Color col;
          if (parseSideBorder(s, "border_top", w, col))    extra.push_back({DrawOp::FILL_RECT, Rect{g.x, g.y, g.w, w}, col, "", s->id, 0, 0});
          if (parseSideBorder(s, "border_bottom", w, col)) extra.push_back({DrawOp::FILL_RECT, Rect{g.x, g.y + g.h - w, g.w, w}, col, "", s->id, 0, 0});
          if (parseSideBorder(s, "border_left", w, col))   extra.push_back({DrawOp::FILL_RECT, Rect{g.x, g.y, w, g.h}, col, "", s->id, 0, 0});
          if (parseSideBorder(s, "border_right", w, col))  extra.push_back({DrawOp::FILL_RECT, Rect{g.x + g.w - w, g.y, w, g.h}, col, "", s->id, 0, 0});
        }
        // outline ring outside the box
        { double ow = s->attrNum("outline", 0);
          if (ow > 0) {
              double off = s->attrNum("outline_offset", 0);
              Color oc = themeRegistry().active().primary; resolveColorAttr(s, "outline_color", oc);
              Rect r{g.x - off - ow, g.y - off - ow, g.w + 2 * (off + ow), g.h + 2 * (off + ow)};
              extra.push_back({DrawOp::STROKE_RECT, r, oc, "", s->id, rad > 0 ? rad + off + ow : 0, ow});
          } }
        if (!extra.empty()) {
            size_t at = fillIdx < list.size() ? fillIdx + 1 : first;
            list.insert(list.begin() + at, extra.begin(), extra.end());
        }
        // whole-subtree opacity
        if (parseFraction(s->attr("opacity"), f) && f < 0.999) {
            for (size_t i = first; i < list.size(); i++) {
                scaleAlpha(list[i].color, f); scaleAlpha(list[i].shadowColor, f);
                for (auto& st : list[i].stops) scaleAlpha(st, f);
            }
        }
    }
    // القرار الطباعي لعنصر أثناء الرسم (يرث من الأسلاف). الأسلاف = المكدّس الحالي دون العنصر نفسه (آخر عنصر فيه).
    typo::TextTypography typographyOf(const StrandPtr& s) {
        std::vector<const Strand*> a;
        if (!anc_.empty()) a.assign(anc_.begin(), anc_.end() - (anc_.back() == s.get() ? 1 : 0));
        typo::AttrScope sc; sc.self = s.get(); sc.ancestors = &a; sc.rootDefaults = rootDefaults_;
        return typo::resolveTypography(sc);
    }
    static void applyTypographyToRun(DrawCommand& d, const typo::TextTypography& t, StrandKind kind) {
        d.fontFamily = t.family; d.fontWeight = t.weight; if (t.weight >= 600) d.bold = true;
        d.italic = t.italic; d.oblique = t.oblique;
        std::string css;
        if (!t.variant.empty()) css += "font-variant:" + t.variant + ";";
        if (!t.features.empty()) css += "font-feature-settings:" + t.features + ";";
        if (!t.variations.empty()) css += "font-variation-settings:" + t.variations + ";";
        if (!t.stretch.empty()) css += "font-stretch:" + t.stretch + ";";
        if (!t.kerning.empty()) css += "font-kerning:" + t.kerning + ";";
        if (!t.opticalSizing.empty()) css += "font-optical-sizing:" + t.opticalSizing + ";";
        d.fontCss = css;
        d.fontFeatures = typo::featuresToCss(t.featureList); d.fontVariations = t.variations;
        d.fontStatus = t.status; d.fontBlocked = t.blocked;
        d.lang = t.lang; d.dir = t.dir; d.rotateDeg = t.rotate; d.textShadows = t.shadows;
        if (t.transform != "none" && kind != StrandKind::CODE_EDITOR) { d.text = typo::applyTextTransform(d.text, t.transform, t.lang); d.textTransform = t.transform; }
    }
    // Post-pass wrapper: every TEXT_RUN a strand emits gets the strand's real text style so no backend
    // (native rasterizer, HTML export) has to guess font size / alignment / weight from the box height.
    // ZIndex/Layer: الأبناء يُرسمون بترتيب z تصاعدي (ثابت)، لا بترتيب المصدر فقط. لا يغيّر التخطيط.
    void paintChildren(const StrandPtr& s, DrawList& list) {
        bool re = false;
        std::vector<size_t> ord = webPaintOrder(*s, &re);
        if (!re) { for (auto& c : s->children) paintInto(c, list); return; }
        for (size_t i : ord) paintInto(s->children[i], list);
    }
    void paintInto(const StrandPtr& s, DrawList& list) {
        if (s->kind != StrandKind::BANNER && s->kind != StrandKind::TAG && s->attrStr("visible", "true") == "false") return; // مخفي
        if (webCollapsed(*s) || webInvisible(*s)) return; // display=none / hidden / visibility=hidden / media / collision hide
        size_t first = list.size();
        anc_.push_back(s.get());
        paintIntoImpl(s, list);
        anc_.pop_back();
        // Shadow (elevation=/shadow=/shadowColor=): attached to this strand's own box fill, drawn right under it.
        {
            ShadowSpec sp;
            if (resolveShadow(s, sp)) {
                for (size_t i = first; i < list.size(); i++) {
                    if (list[i].op == DrawOp::FILL_RECT && list[i].owner == s->id) {
                        list[i].shadowBlur = sp.blur; list[i].shadowDy = sp.dy; list[i].shadowSpread = sp.spread; list[i].shadowColor = sp.color; break;
                    }
                }
            }
        }
        // `gradient="c1,c2[,angle]"` on any strand: its own box fill (the first FILL_RECT it emitted) becomes a linear gradient.
        if (auto gv = s->attr("gradient")) {
            std::vector<Color> st; double ang;
            if (gv->kind == Value::Kind::STRING && parseGradientSpec(gv->str, st, ang)) {
                for (size_t i = first; i < list.size(); i++) {
                    if (list[i].op == DrawOp::FILL_RECT && list[i].owner == s->id) {
                        list[i].color = st[0]; list[i].stops = st; list[i].angleDeg = ang; break;
                    }
                }
            }
        }
        applyBoxStyling(s, list, first);
        bool centered = s->kind == StrandKind::BUTTON || s->kind == StrandKind::ICONBUTTON || s->kind == StrandKind::TABITEM ||
                        s->kind == StrandKind::BADGE || s->kind == StrandKind::AVATAR || s->kind == StrandKind::TAG;
        bool single = centered || s->kind == StrandKind::INPUT || s->kind == StrandKind::SEARCH || s->kind == StrandKind::SELECT ||
                      s->kind == StrandKind::LINK;
        bool typoReady = false; typo::TextTypography tp;
        for (size_t i = first; i < list.size(); i++) {
            auto& d = list[i];
            if (d.op != DrawOp::TEXT_RUN || d.owner != s->id || d.fontSize > 0) continue;
            d.fontSize = resolveFontSize(*s, s->kind == StrandKind::BUTTON ? "labelSize" : "size", 14);
            d.align = centered ? 1 : 0;
            std::string ta = s->attrStr("textAlign", s->attrStr("text_align", ""));
            if (ta == "center") d.align = 1; else if (ta == "right" || ta == "end") d.align = 2; else if (ta == "left" || ta == "start") d.align = 0;
            std::string wt = s->attrStr("weight", s->attrStr("fontWeight", ""));
            d.bold = centered || wt == "bold" || wt == "700" || wt == "600" || s->attrStr("bold", "") == "true";
            d.singleLine = single;
            // Typography (additive): family/weight/italic/variant/feature/variation + TextTransform/TextShadow/lang/dir/rotate.
            if (!typoReady) { tp = typographyOf(s); typoReady = true; }
            if (tp.any) applyTypographyToRun(d, tp, s->kind);
        }
        // Overflow/Clip: قصّ ما رسمه الأحفاد خارج صندوق هذا العنصر (هندسياً — انظر webClipDrawList).
        if (int axes = webClipAxes(*s)) webClipDrawList(list, first, *s, axes, DrawOp::TEXT_RUN);
        paintScrollBars(s, list);
    }
    // ScrollBar: مؤشر رفيع للحاويات القابلة للتمرير عند تجاوز المحتوى (scroll_bar=hidden يخفيه).
    void paintScrollBars(const StrandPtr& s, DrawList& list) {
        if (!(webScrollsX(*s) || webScrollsY(*s))) return;
        std::string bar = webLower(s->attrStr("scroll_bar", "auto"));
        if (bar == "hidden" || bar == "none" || bar == "false") return;
        const Rect& g = s->geometry;
        Color col = themeRegistry().active().text_muted; col.a = 140;
        double th = (bar == "thick") ? 6 : 3;
        if (webScrollsY(*s) && s->scrollContentH > g.h + 0.5 && g.h > 0) {
            double maxOff = s->scrollContentH - g.h, thumb = std::max(16.0, g.h * g.h / s->scrollContentH);
            double y = g.y + (g.h - thumb) * (maxOff > 0 ? s->scrollOffY / maxOff : 0.0);
            list.push_back({DrawOp::FILL_RECT, Rect{g.x + g.w - th - 2, y, th, thumb}, col, "", s->id, th / 2, 0});
        }
        if (webScrollsX(*s) && s->scrollContentW > g.w + 0.5 && g.w > 0) {
            double maxOff = s->scrollContentW - g.w, thumb = std::max(16.0, g.w * g.w / s->scrollContentW);
            double x = g.x + (g.w - thumb) * (maxOff > 0 ? s->scrollOffX / maxOff : 0.0);
            list.push_back({DrawOp::FILL_RECT, Rect{x, g.y + g.h - th - 2, thumb, th}, col, "", s->id, th / 2, 0});
        }
    }
    void paintIntoImpl(const StrandPtr& s, DrawList& list) {
        double r = std::min(resolveRadius(*s, 0), std::min(s->geometry.w, s->geometry.h) / 2.0);

        if (s->kind == StrandKind::BUTTON || s->kind == StrandKind::TABITEM) { paintButton(s, list, r); paintChildren(s, list); return; }
        if (s->kind == StrandKind::ICONBUTTON) { paintButton(s, list, r); paintChildren(s, list); return; }
        if (s->kind == StrandKind::ICON) { paintIcon(s, list); return; }

        // Missing-components pass: Spacer never draws anything (it's pure layout space) — same
        // "skip the generic FILL_RECT" carve-out TEXT already gets below, just with no TEXT_RUN
        // to replace it with either.
        if (s->kind == StrandKind::SPACER) { paintChildren(s, list); return; }

        if (s->kind == StrandKind::BADGE)  { paintBadge(s, list, r); return; } // no children — Badge is a leaf
        if (s->kind == StrandKind::PROGRESS) { paintProgress(s, list, r); return; }
        if (s->kind == StrandKind::VIDEO)    { paintVideo(s, list, r); return; }
        if (s->kind == StrandKind::CHECKBOX) { paintCheckbox(s, list, r); return; }
        if (s->kind == StrandKind::SWITCH)   { paintSwitch(s, list); return; }
        if (s->kind == StrandKind::AVATAR)   { paintAvatar(s, list, r); return; }
        if (s->kind == StrandKind::INPUT || s->kind == StrandKind::TEXTAREA ||
            s->kind == StrandKind::SEARCH || s->kind == StrandKind::SELECT || s->kind == StrandKind::FILE ||
            s->kind == StrandKind::DATE || s->kind == StrandKind::TIME || s->kind == StrandKind::CODE_EDITOR)
            { paintField(s, list, r); return; } // same bordered box + value/placeholder text as Input

        // Ready-elements expansion: Radio/Slider get their own dedicated shapes (a ring+dot and a
        // track+thumb respectively) rather than reusing Checkbox/Progress's plain-filled look.
        if (s->kind == StrandKind::RADIO)  { paintRadio(s, list); return; }
        if (s->kind == StrandKind::SLIDER) { paintSlider(s, list, r); return; }
        // Link concepts (docs/link.md): a plain text run in the link tone (visited-aware via
        // resolveColor above), no box at all — same convention Button's `variant="link"`
        // treatment already uses (see paintButton's ButtonTreatment::LINK case) — plus a real
        // underline by default, since that's the one visual cue that actually reads as "this is
        // a hyperlink" rather than plain colored text. `underline="false"` opts out (e.g. a Link
        // used as a plain nav item that shouldn't look clickable-in-body-text).
        if (s->kind == StrandKind::LINK) {
            Color linkColor = resolveColor(s);
            std::string text = s->attrStr("text", "");
            list.push_back({DrawOp::TEXT_RUN, s->geometry, linkColor, text, s->id, 0, 0});
            if (!text.empty() && s->attrStr("underline", "true") == "true") {
                // Link's own box is already measured to fit its text (see rin_indsin_layout.h's
                // `case StrandKind::LINK: size = measureText(s, c2);`), so the geometry's width
                // doubles as the underline's span without a separate text-measurement pass here.
                Rect underlineRect = s->geometry;
                underlineRect.y = s->geometry.y + s->geometry.h - 2;
                underlineRect.h = 1.5;
                list.push_back({DrawOp::FILL_RECT, underlineRect, linkColor, "", s->id, 0, 0});
            }
            paintChildren(s, list);
            return;
        }

        // UI/UX Library Expansion — Tag: pill background painted here, then its synthesized
        // Text label + optional close Button children (see applyTagConveniences() in
        // rin_indsin_components_ext.h) paint themselves through the normal recursive path below
        // -- same "draw my own box, then recurse" shape Card/Box already use.
        if (s->kind == StrandKind::TAG) {
            double pillRadius = std::min(resolveRadius(*s, 999.0), s->geometry.h / 2.0);
            list.push_back({DrawOp::FILL_RECT, s->geometry, resolveColor(s), "", s->id, pillRadius, 0});
            paintChildren(s, list);
            return;
        }
        if (s->kind == StrandKind::KBD) { paintKbd(s, list); return; }
        if (s->kind == StrandKind::RATING) { paintRating(s, list); return; }
        if (s->kind == StrandKind::SKELETON) { paintSkeleton(s, list); return; }
        if (s->kind == StrandKind::SPINNER) { paintSpinner(s, list); return; }
        if (s->kind == StrandKind::DONUT_CHART) { paintDonutChart(s, list); return; }
        if (s->kind == StrandKind::SPARKLINE) { paintSparkline(s, list); return; }
        if (s->kind == StrandKind::BAR_CHART) { paintBarChart(s, list); return; }
        if (s->kind == StrandKind::PROGRESS_RING) { paintProgressRing(s, list); return; }
        if (s->kind == StrandKind::STEPITEM) { paintStepItem(s, list); return; }
        if (s->kind == StrandKind::STEPS) {
            paintStepsConnector(s, list);
            paintChildren(s, list);
            return;
        }
        if (s->kind == StrandKind::TIMELINEITEM) { paintTimelineItem(s, list); return; }
        if (s->kind == StrandKind::TIMELINE) {
            paintTimelineConnector(s, list);
            paintChildren(s, list);
            return;
        }
        // Breadcrumb/Pagination: both are just Rows of synthesized Text/Button children (see
        // rin_indsin_components_ext.h) once buildFabric+conveniences have run -- no dedicated
        // paint case needed, the generic container path right below (background+border, then
        // recurse) already does the right thing for a plain Row-shaped box.

        // Card conveniences: title=/subtitle=/value=/description= were parsed onto the Strand's
        // attrs but never painted anywhere -- there was no dedicated CARD case here at all, so a
        // Card fell into the generic container path below (background+border only) and rendered
        // as an empty, unlabeled colored box, no matter what title=/subtitle=/value=/description=
        // the .rin source gave it. Mirrors the "draw my own box, then stack plain text runs, then
        // recurse into any hand-authored children" shape Tag/Banner already use just above: a bold
        // title first, then an optional large value= (the stat-card idiom used throughout the
        // dashboard demo), then a muted subtitle=/description= wrapped into whatever vertical
        // space remains. IndsinFabricView.kt's Kind.CARD case mirrors this exactly.
        if (s->kind == StrandKind::CARD) {
            list.push_back({DrawOp::FILL_RECT, s->geometry, resolveColor(s), "", s->id, r, 0});
            double borderWidth = s->attrNum("border", 0);
            if (borderWidth > 0)
                list.push_back({DrawOp::STROKE_RECT, s->geometry, resolveBorderColor(s), "", s->id, r, borderWidth});
            else if (themeRegistry().active().hairline && !s->attr("border"))   // ثيم حديث: حدّ شعري 1px بلون border
                list.push_back({DrawOp::STROKE_RECT, s->geometry, themeRegistry().active().border, "", s->id, r, 1});

            const Theme& th = themeRegistry().active();
            double pad = 14;
            double innerX = s->geometry.x + pad;
            double innerW = std::max(0.0, s->geometry.w - pad * 2);
            double bottom = s->geometry.y + s->geometry.h - pad;
            double cursorY = s->geometry.y + pad;

            std::string title = s->attrStr("title", "");
            std::string value = s->attrStr("value", "");
            std::string subtitle = s->attrStr("subtitle", "");
            if (subtitle.empty()) subtitle = s->attrStr("description", "");

            if (!title.empty() && cursorY < bottom) {
                double lineH = 15 * 1.4;
                list.push_back({DrawOp::TEXT_RUN, {innerX, cursorY, innerW, lineH}, th.text, title, s->id, 0, 0});
                cursorY += lineH + 4;
            }
            if (!value.empty() && cursorY < bottom) {
                double lineH = 22 * 1.4;
                list.push_back({DrawOp::TEXT_RUN, {innerX, cursorY, innerW, lineH}, th.text, value, s->id, 0, 0});
                cursorY += lineH + 2;
            }
            if (!subtitle.empty() && cursorY < bottom) {
                list.push_back({DrawOp::TEXT_RUN, {innerX, cursorY, innerW, std::max(0.0, bottom - cursorY)},
                                 th.text_muted, subtitle, s->id, 0, 0});
            }

            paintChildren(s, list);
            return;
        }

        if (s->kind != StrandKind::TEXT) {
            // Plain layout containers (Column/Row/Stack/Spacer) are transparent unless given an explicit fill: their
            // old default fill was the theme `background`, which hid a custom canvas color and painted a stray
            // background-colored box over Cards. The screen root is covered by the canvas fill (paintFrame) — outside
            // a frame (canvasHandlesRoot == false) the root still paints the theme background, exactly as before.
            bool explicitFill = s->attr("bg") || s->attr("color") || s->attr("background") || s->attr("tone");
            bool plainContainer = s->kind == StrandKind::COLUMN || s->kind == StrandKind::ROW ||
                                  s->kind == StrandKind::STACK  || s->kind == StrandKind::SPACER;
            bool skipFill = plainContainer && !explicitFill && (!s->screenRoot || canvasHandlesRoot);
            if (!skipFill)
                list.push_back({DrawOp::FILL_RECT, s->geometry, resolveColor(s), "", s->id, r, 0});
            // `border=` was already a real padding contributor (rin_indsin_layout.h) but never
            // actually painted anything -- a Strand with border="2" reserved space for a stroke
            // that never appeared. Now it draws one, in borderColor= (or the Theme's border
            // role) — the generic path every kind without its own dedicated stroke logic
            // (Checkbox/Radio/Field/Button-OUTLINE all already draw their own) falls through to.
            double borderWidth = s->attrNum("border", 0);
            if (borderWidth > 0)
                list.push_back({DrawOp::STROKE_RECT, s->geometry, resolveBorderColor(s), "", s->id, r, borderWidth});
        }
        if (s->kind == StrandKind::TEXT) {
            if (!s->attr("text_box")) list.push_back({DrawOp::TEXT_RUN, s->geometry, resolveColor(s), s->attrStr("text"), s->id, 0, 0});
            else paintBoxedText(s, list);
        }
        if (s->kind == StrandKind::TOOLTIP)
            list.push_back({DrawOp::TEXT_RUN, s->geometry, themeRegistry().active().background, s->attrStr("text"), s->id, 0, 0});
        paintChildren(s, list);
    }

    // ---- Missing-components pass: paint functions for the new leaf-ish StrandKinds. Each
    // follows paintButton's own pattern above (resolve tone/state first, then draw), so a new
    // Renderer backend reading the DrawList doesn't need any kind-specific knowledge beyond what
    // it already needs for Button/Card/Text.
    // Text مع text_box: خلفية + إطار + نص داخل الحشوة (color= للنص، لا bg=)
    void paintBoxedText(const StrandPtr& s, DrawList& list) {
        const Rect g = s->geometry;
        const double r = s->attrNum("radius", 0), border = s->attrNum("border", 0);
        const double in = resolveSpacing(*s, "padding", 0) + border;
        Color bg = themeRegistry().active().surface, fg = themeRegistry().active().text;
        resolveColorAttr(s, "bg", bg); resolveColorAttr(s, "color", fg);
        list.push_back({DrawOp::FILL_RECT, g, bg, "", s->id, r, 0});
        if (border > 0) list.push_back({DrawOp::STROKE_RECT, g, resolveBorderColor(s), "", s->id, r, border});
        list.push_back({DrawOp::TEXT_RUN, Rect{g.x + in, g.y + in, std::max(0.0, g.w - in * 2), std::max(0.0, g.h - in * 2)}, fg, s->attrStr("text"), s->id, 0, 0});
    }

    void paintBadge(const StrandPtr& s, DrawList& list, double /*radius*/) {
        Color bg = resolveColor(s);
        double pillRadius = std::min(s->geometry.w, s->geometry.h) / 2.0;
        list.push_back({DrawOp::FILL_RECT, s->geometry, bg, "", s->id, pillRadius, 0});
        list.push_back({DrawOp::TEXT_RUN, s->geometry, themeRegistry().active().background, s->attrStr("text"), s->id, 0, 0});
    }
    // ---- UI/UX Library Expansion: paint functions for the new leaf-ish/composite StrandKinds.
    // Same rule the missing-components pass above already follows: resolve tone/state first, then
    // draw, using only FILL_RECT/STROKE_RECT/TEXT_RUN (no new DrawOp) -- see the StrandKind enum's
    // own doc comment in rin_indsin_strand.h for why that's a real limit here, not laziness.

    void paintKbd(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        double pillRadius = std::min(4.0, std::min(s->geometry.w, s->geometry.h) / 3.0);
        list.push_back({DrawOp::FILL_RECT, s->geometry, th.surface, "", s->id, pillRadius, 0});
        list.push_back({DrawOp::STROKE_RECT, s->geometry, th.border, "", s->id, pillRadius, 1.5});
        list.push_back({DrawOp::TEXT_RUN, s->geometry, th.text, s->attrStr("text", ""), s->id, 0, 0});
    }

    // Rating: `max=` equal-width cells, each a single filled/unfilled star glyph drawn through
    // the ordinary TEXT_RUN path (same technique the Icon Registry uses for every other glyph —
    // see rin_indsin_icons.h's own doc comment on why this rasterizer draws symbols this way).
    // The filled color is a fixed amber rather than a Theme role deliberately: a star rating's
    // "filled" look is its own convention (gold stars), not something tone=/the active Theme
    // should reskin the way a Badge's or Button's fill does.
    void paintRating(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        int maxStars = (int)std::max(1.0, s->attrNum("max", 5));
        double value = std::max(0.0, std::min((double)maxStars, s->attrNum("value", 0)));
        double starW = s->geometry.w / maxStars;
        Color filledColor = {245, 176, 65};
        for (int i = 0; i < maxStars; ++i) {
            Rect cell{ s->geometry.x + i*starW, s->geometry.y, starW, s->geometry.h };
            bool filled = (i + 1) <= (int)std::round(value);
            std::string glyph = filled ? "\xE2\x98\x85" : "\xE2\x98\x86"; // "★" / "☆"
            list.push_back({DrawOp::TEXT_RUN, cell, filled ? filledColor : th.border, glyph, s->id, 0, 0});
        }
    }

    // Skeleton: a placeholder block. A real shimmer sweep needs a time-varying gradient this
    // rasterizer's three static DrawOps can't express (same honest-scope limit as Icon/GRADIENT
    // above) -- this paints the static placeholder box itself; a host renderer (IndsinFabricView.kt,
    // the desktop/CLI hosts) is free to layer its own shimmer animation on top of any Strand
    // tagged SKELETON, the same way a real design tool's skeleton loader is just CSS on a div.
    void paintSkeleton(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        double radius = std::min(resolveRadius(*s, 4.0), std::min(s->geometry.w, s->geometry.h) / 2.0);
        list.push_back({DrawOp::FILL_RECT, s->geometry, th.border, "", s->id, radius, 0});
    }

    // Spinner: now a genuinely round, partially-swept ring via DrawOp::STROKE_ARC (Rect{x,y,w,h}
    // as the arc's bounding box, startAngleDeg/sweepAngleDeg in Android's own Canvas.drawArc
    // convention -- 0deg = 3 o'clock, clockwise) -- this rasterizer's actual first arc primitive,
    // not the earlier two-stroked-squares illusion this function used before. It's still one
    // static frame (Dye never animates anything -- see paintSkeleton's own note above), so a host
    // renderer that wants a real rotating spin still has to animate this Strand's rotation itself
    // (IndsinFabricView.kt's drawSpinner() re-derives the same sweep and spins it via a
    // ValueAnimator on its own render loop); this paints one frame of that spin, at rotation 0.
    void paintSpinner(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        double thickness = std::max(2.0, s->geometry.w * 0.12);
        Rect ring{ s->geometry.x + thickness/2.0, s->geometry.y + thickness/2.0,
                   s->geometry.w - thickness, s->geometry.h - thickness };
        // A faint full-circle track first (so the "gap" in the active sweep below doesn't read
        // as a missing chunk of the ring), then a shorter, tone-colored sweep over the top.
        DrawCommand track{DrawOp::STROKE_ARC, ring, th.border, "", s->id, 0, thickness, 0, 360};
        list.push_back(track);
        DrawCommand sweep{DrawOp::STROKE_ARC, ring, resolveColor(s), "", s->id, 0, thickness, -90, 270};
        list.push_back(sweep);
    }

    // DonutChart: `data="Label:Value,Label2:Value2,..."` (colon/comma convention, same shorthand
    // shape Breadcrumb's items= and Pagination's current=/total= already use) -> one
    // DrawOp::STROKE_ARC segment per entry, each segment's sweepAngleDeg proportional to its
    // share of the total. `colors="#..,#.."` assigns colors by position; without it, segments
    // cycle through a small fixed palette (same "a sensible default, not a hard requirement"
    // relationship Rating's fixed amber fill color has to tone=). `centerLabel=` (or the running
    // total, formatted as an integer, when unset) is drawn as TEXT_RUN in the donut's hole.
    void paintDonutChart(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        static const Color kPalette[] = {
            {124, 92, 255}, {34, 200, 142}, {232, 178, 61}, {241, 76, 76}, {95, 211, 255}, {145, 152, 163}
        };
        std::string dataAttr = s->attrStr("data", "");
        std::vector<std::pair<std::string,double>> segments;
        for (auto& entry : splitCsv(dataAttr)) {
            size_t colon = entry.find(':');
            if (colon == std::string::npos) continue;
            std::string label = entry.substr(0, colon);
            double value = std::atof(entry.substr(colon + 1).c_str());
            if (value > 0) segments.push_back({label, value});
        }
        double thickness = std::max(4.0, s->geometry.w * 0.22);
        Rect ring{ s->geometry.x + thickness/2.0, s->geometry.y + thickness/2.0,
                   s->geometry.w - thickness, s->geometry.h - thickness };
        double total = 0; for (auto& seg : segments) total += seg.second;
        if (total <= 0) {
            // No data= (or all-zero) -> an empty track, same "draw the box, not a guess" honesty
            // Skeleton/Progress-with-no-value already follow.
            list.push_back({DrawOp::STROKE_ARC, ring, th.border, "", s->id, 0, thickness, 0, 360});
        } else {
            auto colorList = splitCsv(s->attrStr("colors", ""));
            double cursor = -90; // 12 o'clock start, same convention a real chart library uses
            for (size_t i = 0; i < segments.size(); ++i) {
                double sweep = segments[i].second / total * 360.0;
                Color c = (i < colorList.size()) ? parseHexColor(colorList[i], kPalette[i % 6])
                                                  : kPalette[i % 6];
                list.push_back({DrawOp::STROKE_ARC, ring, c, "", s->id, 0, thickness, cursor, sweep});
                cursor += sweep;
            }
        }
        std::string center = s->attrStr("centerLabel", "");
        if (center.empty() && total > 0) {
            std::ostringstream oss; oss << (long long)std::llround(total);
            center = oss.str();
        }
        if (!center.empty()) {
            double side = std::min(s->geometry.w, s->geometry.h), fs = std::max(10.0, side * 0.16);
            Rect hole{ s->geometry.x, s->geometry.y + (s->geometry.h - fs) / 2.0, s->geometry.w, fs };
            DrawCommand t{DrawOp::TEXT_RUN, hole, th.text, center, s->id, 0, 0};
            t.fontSize = fs; t.align = 1; t.bold = true; t.singleLine = true; // explicit => the generic post-pass (left-aligned, 14px) skips it
            list.push_back(t);
        }
    }

    // ---- Pro charts: data= إما أرقام "3,5,4" أو "تسمية:قيمة" (نفس اصطلاح DonutChart) ----
    static void parseSeries(const std::string& attr, std::vector<std::string>& labels, std::vector<double>& vals) {
        // يقبل أيضاً صيغة المصفوفة data={[3,5,4]} / ["a:1","b:2"]: تُجرَّد الأقواس والاقتباسات قبل التقسيم.
        std::string clean; clean.reserve(attr.size());
        for (char ch : attr) if (ch != '[' && ch != ']' && ch != '"' && ch != '\'') clean += ch;
        for (auto& e : splitCsv(clean)) {
            size_t colon = e.find(':');
            if (colon == std::string::npos) { labels.push_back(""); vals.push_back(std::atof(e.c_str())); }
            else { labels.push_back(e.substr(0, colon)); vals.push_back(std::atof(e.c_str() + colon + 1)); }
        }
    }
    // Sparkline: خط مستمر بلا عملية خط في DrawOp ⇒ يُرسم كأعمدة بكسل واحد (ارتفاعها = الخط 2px)
    // مع منطقة باهتة تحته. `color=`/tone= يحدد اللون. لا تسميات ولا محاور بالتصميم.
    void paintSparkline(const StrandPtr& s, DrawList& list) {
        std::vector<std::string> lb; std::vector<double> v; parseSeries(s->attrStr("data", ""), lb, v);
        const Rect& g = s->geometry; Color c = resolveColor(s);
        if (c == themeRegistry().active().surface) c = themeRegistry().active().primary;
        if (v.size() < 2 || g.w < 2 || g.h < 2) {
            if (!v.empty()) list.push_back({DrawOp::FILL_RECT, {g.x, g.y + g.h/2.0 - 1, g.w, 2}, c, "", s->id, 0, 0});
            return;
        }
        double mn = *std::min_element(v.begin(), v.end()), mx = *std::max_element(v.begin(), v.end()), r = (mx - mn) > 0 ? (mx - mn) : 1.0;
        int steps = (int)std::min(160.0, std::floor(g.w)); double colW = g.w / steps; double pad = 2.0;
        Color area = c; area.a = 45;
        for (int i = 0; i < steps; ++i) {
            double t = steps == 1 ? 0 : (double)i / (steps - 1) * (v.size() - 1);
            size_t i0 = (size_t)std::floor(t), i1 = std::min(v.size() - 1, i0 + 1); double f = t - i0;
            double val = v[i0] + (v[i1] - v[i0]) * f;
            double y = g.y + pad + (g.h - 2*pad) * (1.0 - (val - mn) / r);
            list.push_back({DrawOp::FILL_RECT, {g.x + i*colW, y, colW + 0.5, g.y + g.h - y}, area, "", s->id, 0, 0});
            list.push_back({DrawOp::FILL_RECT, {g.x + i*colW, y - 1, colW + 0.5, 2}, c, "", s->id, 0, 0});
        }
    }
    // BarChart: أعمدة متساوية العرض بارتفاع نسبي لأكبر قيمة، تسمياتها أسفل الأعمدة (TEXT_RUN)،
    // `colors="#..,#.."` بالموضع وإلا دورة ألوان ثابتة، `values=true` يكتب القيمة فوق كل عمود.
    void paintBarChart(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        static const Color kPalette[] = {{124, 92, 255}, {34, 200, 142}, {232, 178, 61}, {241, 76, 76}, {95, 211, 255}, {145, 152, 163}};
        std::vector<std::string> lb; std::vector<double> v; parseSeries(s->attrStr("data", ""), lb, v);
        const Rect& g = s->geometry; if (v.empty()) return;
        { // labels="Mon,Tue,..." بالموضع لمن لم يكتب data="تسمية:قيمة" (اصطلاح View.BarChart في indsin_pro2_showcase)
            std::string raw = s->attrStr("labels", ""), clean;
            for (char ch : raw) if (ch != '[' && ch != ']' && ch != '"' && ch != '\'') clean += ch;
            auto ll = splitCsv(clean);
            for (size_t i = 0; i < lb.size() && i < ll.size(); ++i) if (lb[i].empty()) lb[i] = ll[i];
        }
        bool anyLabel = false; for (auto& l : lb) if (!l.empty()) anyLabel = true;
        bool showVals = s->attrStr("values", "false") == "true";
        double labelH = anyLabel ? 16 : 0, topPad = showVals ? 16 : 0;
        double plotH = std::max(2.0, g.h - labelH - topPad), mx = *std::max_element(v.begin(), v.end()); if (mx <= 0) mx = 1;
        double cellW = g.w / v.size(), barW = cellW * 0.7;
        auto colorList = splitCsv(s->attrStr("colors", ""));
        for (size_t i = 0; i < v.size(); ++i) {
            double h = std::max(0.0, v[i] / mx * plotH);
            Color c = (i < colorList.size()) ? parseHexColor(colorList[i], kPalette[i % 6]) : kPalette[i % 6];
            Rect bar{g.x + i*cellW + (cellW - barW)/2.0, g.y + topPad + (plotH - h), barW, h};
            list.push_back({DrawOp::FILL_RECT, bar, c, "", s->id, std::min(4.0, barW/2.0), 0});
            if (showVals) { std::ostringstream o; o << (long long)std::llround(v[i]); DrawCommand t{DrawOp::TEXT_RUN, {g.x + i*cellW, g.y + topPad + plotH - h - 16, cellW, 16}, th.text, o.str(), s->id, 0, 0}; t.fontSize = 12; t.align = 1; t.singleLine = true; list.push_back(t); }
            if (anyLabel) { DrawCommand t{DrawOp::TEXT_RUN, {g.x + i*cellW, g.y + g.h - labelH, cellW, labelH}, th.text_muted, lb[i], s->id, 0, 0}; t.fontSize = 12; t.align = 1; t.singleLine = true; list.push_back(t); }
        }
    }
    // ProgressRing: مسار كامل + قوس تقدّم يبدأ من 12 (value= 0..100) ونصّ في المركز (label= أو "N%").
    void paintProgressRing(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        double pct = std::max(0.0, std::min(100.0, s->attrNum("value", 0)));
        double side = std::min(s->geometry.w, s->geometry.h);   // دائرة دائماً حتى لو مدّد الأب الصندوق
        double thickness = std::max(4.0, side * 0.11);
        Rect ring{ s->geometry.x + thickness/2.0, s->geometry.y + thickness/2.0, side - thickness, side - thickness };
        Color tone = resolveColor(s); if (tone == th.surface) tone = th.primary;
        list.push_back({DrawOp::STROKE_ARC, ring, th.border, "", s->id, 0, thickness, 0, 360});
        if (pct > 0) list.push_back({DrawOp::STROKE_ARC, ring, tone, "", s->id, 0, thickness, -90, pct * 3.6});
        std::string center = s->attrStr("label", "");
        if (center.empty()) { std::ostringstream o; o << (long long)std::llround(pct) << "%"; center = o.str(); }
        double fs = std::max(10.0, side * 0.2);   // حجم الخط يُشتقّ من ارتفاع المستطيل ⇒ مستطيل بحجم الخط وسط الحلقة
        DrawCommand t{DrawOp::TEXT_RUN, {s->geometry.x, s->geometry.y + (side - fs)/2.0, side, fs}, th.text, center, s->id, 0, 0};
        t.fontSize = fs; t.align = 1; t.bold = true; t.singleLine = true; list.push_back(t);
    }

    // StepItem: circular marker (state= "done"/"active"/"upcoming", index= 1-based -- both
    // injected by applyStepsConveniences() in rin_indsin_components_ext.h from the parent Steps'
    // current= attribute) centered above its label=. "done" fills solid with a checkmark, "active"
    // is a thicker outlined ring with its step number, "upcoming" is a muted thin ring.
    void paintStepItem(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        std::string state = s->attrStr("state", "upcoming");
        double circle = std::min(s->attrNum("markerSize", 28), std::min(s->geometry.w, s->geometry.h));
        Rect marker{ s->geometry.x + (s->geometry.w - circle)/2.0, s->geometry.y, circle, circle };
        Color tone = resolveColor(s);
        if (state == "done") {
            list.push_back({DrawOp::FILL_RECT, marker, tone, "", s->id, circle/2.0, 0});
            list.push_back({DrawOp::TEXT_RUN, marker, th.background, "\xE2\x9C\x93", s->id, 0, 0}); // "✓"
        } else if (state == "active") {
            list.push_back({DrawOp::FILL_RECT, marker, th.background, "", s->id, circle/2.0, 0});
            list.push_back({DrawOp::STROKE_RECT, marker, tone, "", s->id, circle/2.0, 2.5});
            list.push_back({DrawOp::TEXT_RUN, marker, tone, s->attrStr("index", ""), s->id, 0, 0});
        } else {
            list.push_back({DrawOp::FILL_RECT, marker, th.background, "", s->id, circle/2.0, 0});
            list.push_back({DrawOp::STROKE_RECT, marker, th.border, "", s->id, circle/2.0, 1.5});
            list.push_back({DrawOp::TEXT_RUN, marker, th.text_muted, s->attrStr("index", ""), s->id, 0, 0});
        }
        Rect labelRect{ s->geometry.x, marker.y + circle + 4, s->geometry.w, s->geometry.h - circle - 4 };
        list.push_back({DrawOp::TEXT_RUN, labelRect, (state == "upcoming") ? th.text_muted : th.text,
                         s->attrStr("label", ""), s->id, 0, 0});
    }
    // Steps' own connector: a thin line spanning from the first StepItem's marker center to the
    // last one's, painted BEFORE the StepItem children (see the StrandKind::STEPS branch in
    // paintInto above) so every circle draws on top of it, exactly like a real stepper's
    // background track. "done" segments (both endpoints already completed) draw in tone=;
    // everything else stays in the Theme's border color.
    void paintStepsConnector(const StrandPtr& s, DrawList& list) {
        if (s->children.size() < 2) return;
        const Theme& th = themeRegistry().active();
        double circle = std::min(s->children.front()->attrNum("markerSize", 28),
                                  std::min(s->children.front()->geometry.w, s->children.front()->geometry.h));
        double lineY = s->children.front()->geometry.y + circle/2.0 - 1.0;
        for (size_t i = 0; i + 1 < s->children.size(); ++i) {
            auto& a = s->children[i]; auto& b = s->children[i+1];
            double ax = a->geometry.x + a->geometry.w/2.0, bx = b->geometry.x + b->geometry.w/2.0;
            bool segmentDone = a->attrStr("state", "") == "done";
            Rect seg{ ax, lineY, bx - ax, 2.0 };
            list.push_back({DrawOp::FILL_RECT, seg, segmentDone ? resolveColor(a) : th.border, "", s->id, 1.0, 0});
        }
    }

    // TimelineItem: a small dot at the left edge, then date=/title=/desc= stacked to its right —
    // an attribute-driven leaf (see measureTimelineItem's doc comment), so all three lines are
    // painted directly here rather than through real child Text Strands.
    void paintTimelineItem(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        double dot = 12;
        Rect dotRect{ s->geometry.x, s->geometry.y + 2, dot, dot };
        Color tone = resolveColor(s);
        list.push_back({DrawOp::FILL_RECT, dotRect, tone, "", s->id, dot/2.0, 0});

        double textX = s->geometry.x + dot + 12;
        double textW = std::max(0.0, s->geometry.w - dot - 12);
        double fontSize = resolveFontSize(*s, "size", 14);
        double lineH = fontSize*1.35;
        double y = s->geometry.y;
        std::string date = s->attrStr("date", "");
        if (!date.empty()) {
            list.push_back({DrawOp::TEXT_RUN, {textX, y, textW, lineH}, th.text_muted, date, s->id, 0, 0});
            y += lineH;
        }
        list.push_back({DrawOp::TEXT_RUN, {textX, y, textW, lineH}, th.text, s->attrStr("title", ""), s->id, 0, 0});
        y += lineH;
        std::string desc = s->attrStr("desc", "");
        if (!desc.empty())
            list.push_back({DrawOp::TEXT_RUN, {textX, y, textW, lineH}, th.text_muted, desc, s->id, 0, 0});
    }
    // Timeline's own connector: one continuous vertical line behind every TimelineItem's dot
    // (first dot's center to last dot's center), painted before the children for the same
    // "background track under the markers" reason paintStepsConnector uses above.
    void paintTimelineConnector(const StrandPtr& s, DrawList& list) {
        if (s->children.size() < 2) return;
        const Theme& th = themeRegistry().active();
        double dot = 12;
        double lineX = s->children.front()->geometry.x + dot/2.0 - 1.0;
        double top = s->children.front()->geometry.y + 2 + dot/2.0;
        double bottom = s->children.back()->geometry.y + 2 + dot/2.0;
        Rect line{ lineX, top, 2.0, bottom - top };
        list.push_back({DrawOp::FILL_RECT, line, th.border, "", s->id, 1.0, 0});
    }

    void paintProgress(const StrandPtr& s, DrawList& list, double radius) {
        const Theme& th = themeRegistry().active();
        double pillRadius = std::min(radius, s->geometry.h / 2.0);
        list.push_back({DrawOp::FILL_RECT, s->geometry, th.border, "", s->id, pillRadius, 0}); // track
        double value = std::max(0.0, std::min(100.0, s->attrNum("value", 0)));
        Rect fill = s->geometry; fill.w = s->geometry.w * (value / 100.0);
        Color tone = resolveColor(s);
        list.push_back({DrawOp::FILL_RECT, fill, tone, "", s->id, pillRadius, 0}); // filled portion
    }
    void paintCheckbox(const StrandPtr& s, DrawList& list, double radius) {
        const Theme& th = themeRegistry().active();
        Color tone = resolveColor(s);
        bool checked = s->attrStr("checked", "false") == "true";
        double soft = std::min(radius > 0 ? radius : 4.0, s->geometry.h / 2.0);
        if (checked) {
            list.push_back({DrawOp::FILL_RECT, s->geometry, tone, "", s->id, soft, 0});
        } else {
            list.push_back({DrawOp::FILL_RECT, s->geometry, th.background, "", s->id, soft, 0});
            list.push_back({DrawOp::STROKE_RECT, s->geometry, th.border, "", s->id, soft, 1.5});
        }
    }
    // Ready-elements expansion: Radio (a ring that gets an inner filled dot when checked=true,
    // the standard native radio-button look — deliberately not just paintCheckbox with a round
    // radius, since a checkbox stays filled-square when checked while a radio's outer ring never
    // fills) and Slider (Progress's own track+fill, plus a round thumb drawn at the current value's
    // position so it reads as draggable rather than as a plain progress bar).
    void paintRadio(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        Color tone = resolveColor(s);
        bool checked = s->attrStr("checked", "false") == "true";
        double circleRadius = std::min(s->geometry.w, s->geometry.h) / 2.0;
        list.push_back({DrawOp::FILL_RECT, s->geometry, th.background, "", s->id, circleRadius, 0});
        list.push_back({DrawOp::STROKE_RECT, s->geometry, checked ? tone : th.border, "", s->id, circleRadius, checked ? 2.0 : 1.5});
        if (checked) {
            double inset = std::max(4.0, std::min(s->geometry.w, s->geometry.h) * 0.28);
            Rect dot{ s->geometry.x + inset, s->geometry.y + inset, s->geometry.w - inset*2, s->geometry.h - inset*2 };
            list.push_back({DrawOp::FILL_RECT, dot, tone, "", s->id, std::min(dot.w,dot.h)/2.0, 0});
        }
    }
    void paintSlider(const StrandPtr& s, DrawList& list, double radius) {
        const Theme& th = themeRegistry().active();
        double trackRadius = std::min(radius, s->geometry.h / 2.0);
        list.push_back({DrawOp::FILL_RECT, s->geometry, th.border, "", s->id, trackRadius, 0}); // track
        double minV = s->attrNum("min", 0), maxV = s->attrNum("max", 100);
        double value = std::max(minV, std::min(maxV, s->attrNum("value", minV)));
        double frac = (maxV > minV) ? (value - minV) / (maxV - minV) : 0.0;
        Rect fill = s->geometry; fill.w = s->geometry.w * frac;
        Color tone = resolveColor(s);
        list.push_back({DrawOp::FILL_RECT, fill, tone, "", s->id, trackRadius, 0}); // filled portion
        double thumbSize = std::min(s->geometry.h * 1.6, s->geometry.h + 6);
        Rect thumb{ s->geometry.x + fill.w - thumbSize/2.0, s->geometry.y + (s->geometry.h - thumbSize)/2.0, thumbSize, thumbSize };
        list.push_back({DrawOp::FILL_RECT, thumb, tone, "", s->id, thumbSize/2.0, 0});
    }
    void paintSwitch(const StrandPtr& s, DrawList& list) {
        const Theme& th = themeRegistry().active();
        Color tone = resolveColor(s);
        bool checked = s->attrStr("checked", "false") == "true";
        double trackRadius = s->geometry.h / 2.0;
        list.push_back({DrawOp::FILL_RECT, s->geometry, checked ? tone : th.border, "", s->id, trackRadius, 0});
        double thumbSize = s->geometry.h - 4;
        Rect thumb{ checked ? s->geometry.x + s->geometry.w - thumbSize - 2 : s->geometry.x + 2,
                    s->geometry.y + 2, thumbSize, thumbSize };
        list.push_back({DrawOp::FILL_RECT, thumb, checked ? Color{255, 255, 255} : th.text_muted, "", s->id, thumbSize/2.0, 0});
    }
    void paintAvatar(const StrandPtr& s, DrawList& list, double /*radius*/) {
        double circleRadius = std::min(s->geometry.w, s->geometry.h) / 2.0;
        list.push_back({DrawOp::FILL_RECT, s->geometry, resolveColor(s), "", s->id, circleRadius, 0});
        std::string initials = s->attrStr("initials", "");
        if (!initials.empty())
            list.push_back({DrawOp::TEXT_RUN, s->geometry, themeRegistry().active().background, initials, s->id, 0, 0});
    }
    // Field: bordered box + value/placeholder. Login-form additions: `secure=true` masks the value with
    // "•" (one per character; `reveal=true` shows it), `error=true` (or a non-empty `error=` message)
    // turns the border danger-red, `disabled=true` dims it, and `valid=true` draws a success border.
    static std::string maskText(const std::string& v) {
        std::string o;
        for (unsigned char c : v) if ((c & 0xC0) != 0x80) o += "\xE2\x80\xA2";
        return o;
    }
    static bool attrTrue(const Strand& s, const char* k) {
        std::string v = s.attrStr(k, "");
        return v == "true" || v == "1" || v == "yes";
    }
    // `type=` (text | password | number | email | tel | search | url): password masks the value; number/email/tel/url paint a
    // danger border automatically while the (non-empty) value is invalid (`validate=false` opts out; number honours min=/max=).
    // `prefix=`/`suffix=` frame the value ("$ 12 kg"), `maxlength=` + `counter=true` (default on TextArea) shows "n/max",
    // and a search field draws a magnifier. `disabled`/`readonly` dim it.
    static std::string fieldType(const Strand& s) {
        std::string t = s.attrStr("type", "");
        if (t.empty()) t = s.kind == StrandKind::SEARCH ? "search" : s.kind == StrandKind::DATE ? "date"
                         : s.kind == StrandKind::TIME ? "time" : s.kind == StrandKind::CODE_EDITOR ? "code" : "text";
        return t == "phone" ? "tel" : t;
    }
    // CodeEditor: تلوين صياغة مبسّط (كلمات مفتاحية/نصوص/أرقام/تعليقات) + عمود أرقام الأسطر. خطّ ثابت العرض.
    void paintCode(const StrandPtr& s, DrawList& list, const Theme& th, const std::string& code, bool dim) {
        static const char* kw[] = {"if","else","elif","while","for","in","return","fn","function","let","var","const","warp","print","import","class",
            "true","false","nil","null","and","or","not","break","continue","def","end","then","do","switch","case","struct","enum","new","try","catch","async","await","pub","use"};
        const std::string lang = s->attrStr("language", s->attrStr("lang", ""));
        const bool slashC = !(lang == "py" || lang == "python" || lang == "sh" || lang == "bash" || lang == "yaml");
        const bool hashC = lang.empty() || lang == "rin" || lang == "py" || lang == "python" || lang == "sh" || lang == "bash" || lang == "yaml";
        const double fs = 13, adv = 6.0 * (fs * 0.72 / 7.0), lh = 18, gut = 30;
        const Rect g = s->geometry;
        const double x0 = g.x + gut + 6, maxCols = std::max(0.0, (g.w - gut - 12) / adv);
        std::vector<std::string> lines; { std::string cur; for (char c : code) { if (c == '\n') { lines.push_back(cur); cur.clear(); } else cur += c; } lines.push_back(cur); }
        list.push_back({DrawOp::FILL_RECT, Rect{g.x + 1, g.y + 1, gut, g.h - 2}, dimTowardBackground(th.surface, 0.12), "", s->id, 0, 0});
        auto run = [&](double x, double y, double w, const std::string& t, Color c) {
            DrawCommand d{DrawOp::TEXT_RUN, Rect{x, y, w, lh}, c, t, s->id, 0, 0};
            d.fontSize = fs; d.singleLine = true; list.push_back(d); };
        for (size_t li = 0; li < lines.size(); li++) {
            double y = g.y + 6 + li * lh; if (y + lh > g.y + g.h - 2) break;
            { DrawCommand d{DrawOp::TEXT_RUN, Rect{g.x + 2, y, gut - 8, lh}, th.text_muted, std::to_string(li + 1), s->id, 0, 0}; d.fontSize = fs; d.align = 2; d.singleLine = true; list.push_back(d); }
            const std::string& L = lines[li]; size_t i = 0;
            while (i < L.size() && (double)i < maxCols) {
                size_t st = i; Color col = dim ? th.text_muted : th.text; unsigned char c = L[i];
                if ((slashC && L.compare(i, 2, "//") == 0) || (hashC && c == '#')) { i = L.size(); col = th.text_muted; }
                else if (c == '"' || c == '\'') { char q = (char)c; i++; while (i < L.size() && L[i] != q) { if (L[i] == '\\') i++; i++; } if (i < L.size()) i++; col = th.success; }
                else if (std::isdigit(c)) { while (i < L.size() && (std::isdigit((unsigned char)L[i]) || L[i] == '.')) i++; col = th.warning; }
                else if (std::isalpha(c) || c == '_') {
                    while (i < L.size() && (std::isalnum((unsigned char)L[i]) || L[i] == '_')) i++;
                    std::string w = L.substr(st, i - st); for (auto k : kw) if (w == k) { col = th.primary; break; }
                } else if (c == ' ') { while (i < L.size() && L[i] == ' ') i++; continue; }
                else i++;
                size_t end = std::min(i, (size_t)maxCols);
                if (end > st) run(x0 + st * adv, y, (end - st + 2) * adv, L.substr(st, end - st), col);
            }
        }
    }
    void paintField(const StrandPtr& s, DrawList& list, double radius) {
        const Theme& th = themeRegistry().active();
        StrandState state = resolveState(*s);
        const std::string type = fieldType(*s);
        std::string errMsg = s->attrStr("error", "");
        bool hasError = !errMsg.empty() && errMsg != "false" && errMsg != "0";
        std::string raw = s->attrStr("value", "");
        if (!hasError && s->attrStr("validate", "true") != "false" && !raw.empty()) {
            double lo = s->attr("min") ? s->attrNum("min", NAN) : NAN, hi = s->attr("max") ? s->attrNum("max", NAN) : NAN;
            if (!fieldValidationMessage(type, raw, lo, hi).empty()) hasError = true;
        }
        bool valid = attrTrue(*s, "valid");
        bool disabled = attrTrue(*s, "disabled") || state == StrandState::DISABLED;
        const bool readonly = attrTrue(*s, "readonly");
        Color border = (state == StrandState::FOCUSED) ? th.primary : th.border;
        if (valid) border = th.success;
        if (hasError) border = th.danger;
        Color fill = th.surface;
        if (readonly) fill = dimTowardBackground(fill, 0.18);
        if (disabled) { border = dimTowardBackground(border, 0.5); fill = dimTowardBackground(fill, 0.4); }
        list.push_back({DrawOp::FILL_RECT, s->geometry, fill, "", s->id, radius, 0});
        list.push_back({DrawOp::STROKE_RECT, s->geometry, border, "", s->id, radius, (state == StrandState::FOCUSED || hasError) ? 2.0 : 1.0});
        std::string value = raw;
        bool showingPlaceholder = value.empty();
        if (!showingPlaceholder && (attrTrue(*s, "secure") || type == "password") && !attrTrue(*s, "reveal")) value = maskText(value);
        if (!showingPlaceholder) value = s->attrStr("prefix", "") + value + s->attrStr("suffix", "");
        Rect tb = s->geometry;
        if (s->kind == StrandKind::CODE_EDITOR && !showingPlaceholder) { paintCode(s, list, th, raw, disabled || readonly); return; }
        std::string ph = s->attrStr("placeholder", "");
        if (ph.empty() && type == "date") ph = "YYYY-MM-DD";
        if (ph.empty() && type == "time") ph = "HH:MM";
        if (type == "date" || type == "time") {   // أيقونة تقويم/ساعة على اليمين
            double cx = tb.x + tb.w - 22, cy = tb.y + tb.h / 2; Color ic = th.text_muted;
            if (type == "date") {
                list.push_back({DrawOp::STROKE_RECT, Rect{cx - 7, cy - 6, 14, 13}, ic, "", s->id, 2, 1.4});
                list.push_back({DrawOp::FILL_RECT, Rect{cx - 7, cy - 6, 14, 4}, ic, "", s->id, 0, 0});
            } else {
                list.push_back({DrawOp::STROKE_RECT, Rect{cx - 7, cy - 7, 14, 14}, ic, "", s->id, 7, 1.4});
                list.push_back({DrawOp::FILL_RECT, Rect{cx - 0.7, cy - 4, 1.6, 5}, ic, "", s->id, 0, 0});
                list.push_back({DrawOp::FILL_RECT, Rect{cx - 0.7, cy, 4, 1.6}, ic, "", s->id, 0, 0});
            }
            tb.w = std::max(0.0, tb.w - 30);
        }
        if (type == "search") {   // magnifier glyph: ring + handle, text shifted right
            double cx = tb.x + 16, cy = tb.y + tb.h / 2 - 1, r = 6;
            list.push_back({DrawOp::STROKE_RECT, Rect{cx - r, cy - r, 2 * r, 2 * r}, th.text_muted, "", s->id, r, 1.6});
            for (int i = 0; i < 5; i++) list.push_back({DrawOp::FILL_RECT, Rect{cx + 4.0 + i, cy + 4.0 + i, 2, 2}, th.text_muted, "", s->id, 0, 0});
            tb.x += 28; tb.w = std::max(0.0, tb.w - 28);
        }
        list.push_back({DrawOp::TEXT_RUN, tb,
                         showingPlaceholder ? th.text_muted : (disabled ? th.text_muted : th.text),
                         showingPlaceholder ? ph : value, s->id, 0, 0});
        // character counter "n/max" (TextArea by default, or counter=true on any field with maxlength=)
        double maxLen = s->attrNum("maxlength", 0);
        if (maxLen > 0 && (s->kind == StrandKind::TEXTAREA ? s->attrStr("counter", "true") != "false" : attrTrue(*s, "counter"))) {
            DrawCommand cnt{DrawOp::TEXT_RUN, Rect{s->geometry.x + 8, s->geometry.y + s->geometry.h - 20, s->geometry.w - 16, 16},
                            (double)utf8CharCount(raw) > maxLen ? th.danger : th.text_muted,
                            std::to_string(utf8CharCount(raw)) + "/" + std::to_string((long long)maxLen), s->id, 0, 0};
            cnt.fontSize = 11; cnt.align = 2; cnt.singleLine = true;
            list.push_back(cnt);
        }
    }

    // Video: صندوق داكن + زر تشغيل + شارة المزوّد (YouTube/Vimeo/…) + العنوان. التشغيل الفعلي في تطبيق الأندرويد
    // (`video_url=` أو `src=`)؛ `title=` يُكتب أسفل الصندوق، و`error=` يستبدل زر التشغيل برسالة.
    void paintVideo(const StrandPtr& s, DrawList& list, double radius) {
        const Theme& th = themeRegistry().active();
        Rect g = s->geometry;
        std::string url = s->attrStr("video_url", s->attrStr("src", ""));
        auto src = video::parse(url);
        list.push_back({DrawOp::FILL_RECT, g, Color{14, 16, 22}, "", s->id, radius, 0});
        std::string err = s->attrStr("error", "");
        double cx = g.x + g.w / 2, cy = g.y + g.h / 2, R = std::max(8.0, std::min(g.w, g.h) * 0.16);
        if (!err.empty() && err != "false") {
            DrawCommand t{DrawOp::TEXT_RUN, Rect{g.x + 10, cy - 10, g.w - 20, 20}, th.danger, err, s->id, 0, 0};
            t.fontSize = 13; t.align = 1; t.singleLine = true; list.push_back(t);
        } else {
            list.push_back({DrawOp::FILL_RECT, Rect{cx - R, cy - R, 2 * R, 2 * R}, Color{255, 255, 255, 215}, "", s->id, R, 0});
            double tw = R * 0.8, x0 = cx - tw / 3;   // مثلث تشغيل بشرائح عمودية
            for (int i = 0; i < (int)tw; i++) {
                double hh = tw * 1.1 * (1.0 - (double)i / tw);
                list.push_back({DrawOp::FILL_RECT, Rect{x0 + i, cy - hh / 2, 1.2, hh}, Color{30, 31, 40}, "", s->id, 0, 0});
            }
        }
        std::string label = video::providerLabel(src);
        if (!label.empty() && g.w > 90) {
            double bw = 12 + 7.0 * label.size();
            list.push_back({DrawOp::FILL_RECT, Rect{g.x + 8, g.y + 8, bw, 20}, Color{0, 0, 0, 150}, "", s->id, 10, 0});
            DrawCommand t{DrawOp::TEXT_RUN, Rect{g.x + 8, g.y + 8, bw, 20}, Color{255, 255, 255}, label, s->id, 0, 0};
            t.fontSize = 11; t.align = 1; t.singleLine = true; list.push_back(t);
        }
        bool animated = attrTrue(*s, "animated") || !s->attrStr("preview", "").empty();
        if (animated && g.w > 140) {   // شارة «معاينة متحركة» أعلى اليمين
            list.push_back({DrawOp::FILL_RECT, Rect{g.x + g.w - 88, g.y + 8, 80, 20}, Color{0, 0, 0, 150}, "", s->id, 10, 0});
            DrawCommand t{DrawOp::TEXT_RUN, Rect{g.x + g.w - 88, g.y + 8, 80, 20}, Color{255, 255, 255}, "Preview", s->id, 0, 0};
            t.fontSize = 11; t.align = 1; t.singleLine = true; list.push_back(t);
        }
        std::string title = s->attrStr("title", "");
        if (!title.empty() && g.h > 60) {
            list.push_back({DrawOp::FILL_RECT, Rect{g.x, g.y + g.h - 30, g.w, 30}, Color{0, 0, 0, 140}, "", s->id, 0, 0});
            DrawCommand t{DrawOp::TEXT_RUN, Rect{g.x + 10, g.y + g.h - 28, g.w - 20, 26}, Color{255, 255, 255}, title, s->id, 0, 0};
            t.fontSize = 13; t.singleLine = true; list.push_back(t);
        }
    }

    // Button Library (§4): renders the 6 treatments a `variant=` selects, each combined with
    // whatever `tone=` role and `state=`/`disabled=`/`loading=` says. This is genuinely not a
    // single "fill the rect" path anymore -- outline/ghost/link deliberately draw no filled
    // background at all, matching real native button variants rather than a CSS `background:
    // transparent` override bolted onto one shared box.
    void paintButton(const StrandPtr& s, DrawList& list, double radius) {
        Color tone = resolveColor(s);
        StrandState state = resolveState(*s);
        ButtonTreatment treatment = resolveButtonTreatment(*s);

        if (state == StrandState::DISABLED) tone = dimTowardBackground(tone, 0.55);
        else if (state == StrandState::LOADING) tone = dimTowardBackground(tone, 0.25);

        const Theme& th = themeRegistry().active();
        Color textColor = {245, 245, 250};   // legible on every FILL tone today (see paint.h note below)
        bool selected = (state == StrandState::SELECTED);

        switch (treatment) {
            case ButtonTreatment::FILL:
                list.push_back({DrawOp::FILL_RECT, s->geometry, tone, "", s->id, radius, 0});
                break;
            case ButtonTreatment::GRADIENT: {
                // No alpha/multi-stop primitive in this toy rasterizer yet (see architecture doc's
                // Dye backend note) -- approximated as a tone/secondary blend rather than a true
                // 2-stop gradient. A real GPU/Canvas backend reads variant="gradient" from the
                // JSON export directly and can render the real thing.
                auto mix = [](unsigned char a, unsigned char b) { return (unsigned char)((a + b) / 2); };
                Color blended = {mix(tone.r, th.secondary.r), mix(tone.g, th.secondary.g), mix(tone.b, th.secondary.b)};
                list.push_back({DrawOp::FILL_RECT, s->geometry, blended, "", s->id, radius, 0});
                break;
            }
            case ButtonTreatment::GLASS: {
                Color blended = dimTowardBackground(tone, 0.5); // translucency approximated as a lighter blend (no real alpha channel here)
                list.push_back({DrawOp::FILL_RECT, s->geometry, blended, "", s->id, radius, 0});
                textColor = tone;
                break;
            }
            case ButtonTreatment::OUTLINE:
                list.push_back({DrawOp::FILL_RECT, s->geometry, th.background, "", s->id, radius, 0});
                list.push_back({DrawOp::STROKE_RECT, s->geometry, tone, "", s->id, radius, selected ? 3.0 : 1.5});
                textColor = tone;
                break;
            case ButtonTreatment::GHOST:
                if (selected) list.push_back({DrawOp::FILL_RECT, s->geometry, dimTowardBackground(tone, 0.85), "", s->id, radius, 0});
                textColor = tone;
                break;
            case ButtonTreatment::LINK:
                textColor = tone; // no box at all, ever -- see docs/indsintime/RIN_INDSIN_TOKENS.md
                break;
        }
        { Color tc = textColor; if ((s->attr("bg") && resolveColorAttr(s, "color", tc)) || resolveColorAttr(s, "textColor", tc)) textColor = tc; }
        list.push_back({DrawOp::TEXT_RUN, s->geometry, textColor, buttonDisplayLabel(s), s->id, 0, 0});
    }

    // IconButton (§18/§2): prefixes the resolved icon glyph to whatever text paintButton would
    // otherwise draw (label=, possibly empty) -- one glyph + one space + label, or just the glyph
    // alone with no label=. Plain Button keeps drawing label= exactly as before (unaffected).
    std::string buttonDisplayLabel(const StrandPtr& s) const {
        std::string label = s->attrStr("label", "");
        if (label.empty()) label = s->attrStr("text", "");
        if (s->kind != StrandKind::ICONBUTTON) return label;
        std::string iconName = s->attrStr("icon", "");
        if (iconName.empty()) return label; // an IconButton with no icon= just behaves like Button
        std::string glyph = iconRegistry().resolve(iconName);
        return label.empty() ? glyph : (glyph + " " + label);
    }

    // Icon (§18/§2): a small standalone glyph leaf -- resolveColor() already covers ICON via the
    // default-fallback branch below, so tone=/color= work on it exactly like every other kind.
    void paintIcon(const StrandPtr& s, DrawList& list) {
        std::string iconName = s->attrStr("icon", "");
        // متجه: الأيقونات المستوردة (من api/نص) افتراضياً، أو أي أيقونة بـ vector="true"؛ vector="false" يفرض الرمز النصي.
        const std::string vec = s->attrStr("vector", "");
        const std::string path = iconRegistry().vectorPath(iconName);
        if (!path.empty() && vec != "false" && (vec == "true" || iconRegistry().isImported(iconName) || iconRegistry().vectorDefault || !iconRegistry().has(iconName)  /* له مسار ولا رمز نصي (bell…) ⇒ المتجه بدل "?" */)) {
            const Rect& g = s->geometry; double sz = std::min(g.w, g.h);
            Rect box{g.x, g.y + (g.h - sz) / 2, sz, sz};   // محاذاة البداية كالرمز النصي
            double sw = 2.0; try { sw = std::stod(s->attrStr("stroke", "2")); } catch (...) {}
            list.push_back({DrawOp::STROKE_PATH, box, resolveColor(s), path, s->id, 0, sw});
            return;
        }
        std::string glyph = iconRegistry().resolve(iconName);
        list.push_back({DrawOp::TEXT_RUN, s->geometry, resolveColor(s), glyph, s->id, 0, 0});
    }
};

// Rasterizes a DrawList into a flat RGB888 pixel buffer (row-major, top-to-bottom). This is the
// ONE rasterizer in the engine (§21/§36: "لا تنشئ Renderer منفصلاً يكرر منطق Indsin") -- both
// rasterizeToPPM() and writePNG()/exportFabricToPNG() below consume this exact buffer, so a PPM
// and a PNG of the same Fabric are always pixel-identical; PNG is purely an encoding added on top.
inline std::vector<unsigned char> rasterizeToBuffer(const DrawList& list, int W, int H) {
    std::vector<unsigned char> buf((size_t)W*H*3, 18);
    if (W <= 0 || H <= 0) return buf;
    // Coverage-based compositing: `cov` (0..1, from anti-aliasing) times the color's own alpha,
    // blended through rincolor::alphaBlend so opacity=/rgba()/scrims compose exactly as before.
    double clipX0 = -1e18, clipY0 = -1e18, clipX1 = 1e18, clipY1 = 1e18; // قصّ اختياري (TextReveal) — يُضبَط أثناء رسم نص واحد فقط
    auto plot = [&](int x, int y, Color c, double cov) {
        if (x<0||y<0||x>=W||y>=H || cov <= 0.0 || c.a == 0) return;
        if (x + 0.5 < clipX0 || x + 0.5 > clipX1 || y + 0.5 < clipY0 || y + 0.5 > clipY1) return;
        size_t i=((size_t)y*W+x)*3;
        double a = cov * (c.a / 255.0);
        if (a >= 0.999) { buf[i]=c.r; buf[i+1]=c.g; buf[i+2]=c.b; return; }
        buf[i]   = (unsigned char)(buf[i]  *(1-a) + c.r*a + 0.5);
        buf[i+1] = (unsigned char)(buf[i+1]*(1-a) + c.g*a + 0.5);
        buf[i+2] = (unsigned char)(buf[i+2]*(1-a) + c.b*a + 0.5);
    };
    auto clamp01 = [](double v){ return v < 0 ? 0.0 : (v > 1 ? 1.0 : v); };
    // Signed distance (px, negative inside) from a rounded rect centered (cx,cy) with half-size (hw,hh).
    auto sdRound = [](double px, double py, double cx, double cy, double hw, double hh, double r) {
        double dx = std::max(std::fabs(px-cx) - (hw - r), 0.0), dy = std::max(std::fabs(py-cy) - (hh - r), 0.0);
        double inside = std::min(std::max(std::fabs(px-cx) - (hw - r), std::fabs(py-cy) - (hh - r)), 0.0);
        return std::sqrt(dx*dx + dy*dy) + inside - r;
    };
    auto fillRound = [&](const Rect& b, double radius, Color c, const DrawCommand* g = nullptr) {
        double x0=b.x, y0=b.y, x1=b.x+b.w, y1=b.y+b.h;
        // Gradient: t in [0,1] along the CSS angle across the whole box (w*|sin|+h*|cos| long), per pixel centre.
        double gdx = 0, gdy = 0, gL = 1, gcx = (x0+x1)/2, gcy = (y0+y1)/2;
        if (g && g->isGradient()) {
            double th = g->angleDeg * 3.14159265358979 / 180.0;
            gdx = std::sin(th); gdy = -std::cos(th);
            gL = std::max(1e-6, std::fabs(b.w * gdx) + std::fabs(b.h * gdy));
        }
        auto colorAt = [&](int x, int y) -> Color {
            if (!g || !g->isGradient()) return c;
            double t = clamp01((((x + 0.5) - gcx) * gdx + ((y + 0.5) - gcy) * gdy) / gL + 0.5);
            const auto& st = g->stops;
            double pos = t * (double)(st.size() - 1);
            size_t k = std::min((size_t)pos, st.size() - 2);
            double u = pos - (double)k;
            const Color &p = st[k], &q = st[k + 1];
            Color o;
            o.r = (unsigned char)(p.r + (q.r - p.r) * u + 0.5);
            o.g = (unsigned char)(p.g + (q.g - p.g) * u + 0.5);
            o.b = (unsigned char)(p.b + (q.b - p.b) * u + 0.5);
            o.a = (unsigned char)(p.a + (q.a - p.a) * u + 0.5);
            return o;
        };
        if (radius <= 0.5) { // square corners: snap to whole pixels so neighbours never show seams
            x0=std::round(x0); y0=std::round(y0); x1=std::round(x1); y1=std::round(y1);
            for (int y=(int)y0;y<(int)y1;y++) for (int x=(int)x0;x<(int)x1;x++) plot(x,y,colorAt(x,y),1.0);
            return;
        }
        double cx=(x0+x1)/2, cy=(y0+y1)/2, hw=(x1-x0)/2, hh=(y1-y0)/2, r=std::min(radius, std::min(hw,hh));
        for (int y=(int)std::floor(y0);y<(int)std::ceil(y1);y++) for (int x=(int)std::floor(x0);x<(int)std::ceil(x1);x++)
            plot(x,y,colorAt(x,y),clamp01(0.5 - sdRound(x+0.5,y+0.5,cx,cy,hw,hh,r)));
    };
    // Drop shadow: soft falloff of the signed distance to the (offset, spread-grown) rounded box, smoothstepped over `blur`.
    auto shadowRound = [&](const DrawCommand& cmd) {
        const Rect& b = cmd.bounds; double blur = std::max(1.0, cmd.shadowBlur), sp = cmd.shadowSpread;
        double cx = b.x + b.w / 2, cy = b.y + b.h / 2 + cmd.shadowDy, hw = b.w / 2 + sp, hh = b.h / 2 + sp;
        double r = std::min(std::max(cmd.radius + sp, 0.0), std::min(hw, hh));
        int x0 = (int)std::floor(cx - hw - blur), x1 = (int)std::ceil(cx + hw + blur);
        int y0 = (int)std::floor(cy - hh - blur), y1 = (int)std::ceil(cy + hh + blur);
        for (int y = std::max(0, y0); y < std::min(H, y1); y++) for (int x = std::max(0, x0); x < std::min(W, x1); x++) {
            double d = sdRound(x + 0.5, y + 0.5, cx, cy, hw, hh, r);
            double t = clamp01(0.5 - d / (2.0 * blur));
            plot(x, y, cmd.shadowColor, t * t * (3 - 2 * t));
        }
    };
    auto strokeRound = [&](const Rect& b, double radius, double t, Color c) {
        double x0=b.x, y0=b.y, x1=b.x+b.w, y1=b.y+b.h; t = std::max(1.0, t);
        double cx=(x0+x1)/2, cy=(y0+y1)/2, hw=(x1-x0)/2, hh=(y1-y0)/2, r=std::min(radius, std::min(hw,hh));
        for (int y=(int)std::floor(y0);y<(int)std::ceil(y1);y++) for (int x=(int)std::floor(x0);x<(int)std::ceil(x1);x++) {
            double d = sdRound(x+0.5,y+0.5,cx,cy,hw,hh,r);
            plot(x,y,c,clamp01(0.5 - d) - clamp01(0.5 - (d + t)));
        }
    };
    auto arc = [&](const DrawCommand& cmd) {
        double cx=cmd.bounds.x+cmd.bounds.w/2, cy=cmd.bounds.y+cmd.bounds.h/2, sw=std::max(1.0,cmd.strokeWidth);
        double R = std::min(cmd.bounds.w, cmd.bounds.h)/2 - sw/2;
        if (R <= 0) return;
        for (int y=(int)std::floor(cmd.bounds.y);y<(int)std::ceil(cmd.bounds.y+cmd.bounds.h);y++)
            for (int x=(int)std::floor(cmd.bounds.x);x<(int)std::ceil(cmd.bounds.x+cmd.bounds.w);x++) {
                double dx=x+0.5-cx, dy=y+0.5-cy, dist=std::sqrt(dx*dx+dy*dy);
                double cov = clamp01(sw/2 + 0.5 - std::fabs(dist - R));
                if (cov <= 0) continue;
                if (cmd.sweepAngleDeg < 359.9) {
                    double ang = std::atan2(dy,dx)*180.0/3.14159265358979; // 0 = 3 o'clock, clockwise (y is down)
                    double rel = std::fmod(ang - cmd.startAngleDeg + 720.0, 360.0);
                    if (rel > cmd.sweepAngleDeg) continue;
                }
                plot(x,y,cmd.color,cov);
            }
    };
    // مسار متجه: يُسطَّح ثم يُرسم كخط سميك بأطراف دائرية؛ التغطية = أقصى تغطية لكل بكسل (فلا تتراكم الشفافية عند التقاطع).
    auto strokePath = [&](const DrawCommand& cmd) {
        if (cmd.text.empty() || cmd.bounds.w <= 0 || cmd.bounds.h <= 0) return;
        auto polys = flattenSvgPath(cmd.text);
        const double sc = std::min(cmd.bounds.w, cmd.bounds.h) / 24.0, hw = std::max(0.5, cmd.strokeWidth * sc) / 2.0;
        int x0 = (int)std::floor(cmd.bounds.x - hw - 1), y0 = (int)std::floor(cmd.bounds.y - hw - 1);
        int x1 = (int)std::ceil(cmd.bounds.x + cmd.bounds.w + hw + 1), y1 = (int)std::ceil(cmd.bounds.y + cmd.bounds.h + hw + 1);
        x0 = std::max(x0, 0); y0 = std::max(y0, 0); x1 = std::min(x1, W); y1 = std::min(y1, H);
        if (x1 <= x0 || y1 <= y0) return;
        const int BW = x1 - x0, BH = y1 - y0; std::vector<float> cov((size_t)BW * BH, 0.f);
        auto P = [&](const PathPt& p) { return PathPt{cmd.bounds.x + p.x * sc, cmd.bounds.y + p.y * sc}; };
        auto seg = [&](PathPt a, PathPt b) {
            int ax0 = std::max(x0, (int)std::floor(std::min(a.x, b.x) - hw - 1)), ax1 = std::min(x1, (int)std::ceil(std::max(a.x, b.x) + hw + 1));
            int ay0 = std::max(y0, (int)std::floor(std::min(a.y, b.y) - hw - 1)), ay1 = std::min(y1, (int)std::ceil(std::max(a.y, b.y) + hw + 1));
            double vx = b.x - a.x, vy = b.y - a.y, L2 = vx*vx + vy*vy;
            for (int y = ay0; y < ay1; y++) for (int x = ax0; x < ax1; x++) {
                double px = x + 0.5, py = y + 0.5, t = L2 > 0 ? ((px - a.x)*vx + (py - a.y)*vy) / L2 : 0; t = t < 0 ? 0 : (t > 1 ? 1 : t);
                double dx = px - (a.x + t*vx), dy = py - (a.y + t*vy), dist = std::sqrt(dx*dx + dy*dy);
                float c = (float)clamp01(hw + 0.5 - dist); float& dst = cov[(size_t)(y - y0) * BW + (x - x0)]; if (c > dst) dst = c;
            }
        };
        for (auto& poly : polys) {
            if (poly.size() == 1) { seg(P(poly[0]), P(poly[0])); continue; }
            for (size_t k = 0; k + 1 < poly.size(); ++k) seg(P(poly[k]), P(poly[k + 1]));
        }
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { float c = cov[(size_t)(y - y0) * BW + (x - x0)]; if (c > 0) plot(x, y, cmd.color, c); }
    };
    // ---- text ------------------------------------------------------------------------------------
    auto asciiFor = [](uint32_t cp) -> int {
        if (cp >= 0x20 && cp <= 0x7E) return (int)cp;
        switch (cp) {
            case 0xD7: return 'x'; case 0x2013: case 0x2014: case 0x2212: return '-'; case 0x2190: return '<'; case 0x2192: return '>';
            case 0x2605: case 0x2606: case 0x2022: return '*'; case 0x2713: return 'v'; case 0xF7: return '/';
            case 0x2018: case 0x2019: return '\''; case 0x201C: case 0x201D: return '"'; case 0xA0: return ' ';
        }
        return -1;
    };
    auto drawGlyph = [&](int ascii, double gx, double gy, double unit, Color c, bool bold, double skew = 0.0) {
        const uint8_t* g = font::glyph5x7((unsigned char)ascii);
        if (!g) return;
        int px0=(int)std::floor(gx - (skew > 0 ? 0 : 3.5*skew*unit)), px1=(int)std::ceil(gx + 5*unit + (bold?unit*0.5:0) + (skew > 0 ? 3.5*skew*unit : 0)), py0=(int)std::floor(gy), py1=(int)std::ceil(gy + 7*unit);
        for (int y=py0;y<py1;y++) for (int x=px0;x<px1;x++) {
            int hit=0;
            for (int sy=0;sy<4;sy++) for (int sx=0;sx<4;sx++) {
                double v=((y+(sy+0.5)/4.0)-gy)/unit;
                double u=((x+(sx+0.5)/4.0)-gx)/unit + (skew != 0.0 ? (v - 3.5) * skew : 0.0); // italic: الصفوف العليا تنزاح لليمين
                for (int pass=0; pass<(bold?2:1); pass++) {
                    double uu = u - pass*0.5;
                    int col=(int)std::floor(uu), row=(int)std::floor(v);
                    if (col>=0 && col<5 && row>=0 && row<7 && ((g[col]>>row)&1)) { hit++; break; }
                }
            }
            if (hit) plot(x,y,c,hit/16.0);
        }
    };
    // نص واحد: ox/oy إزاحة (للظل) · col اللون · fx تفعيل glyphFx (الظل يتبع نفس الشفافية) · نفس خط 5x7 والالتفاف كما كان.
    auto drawTextPass = [&](const DrawCommand& cmd, double ox, double oy, Color col, bool honorClip) {
        double fs = cmd.fontSize > 0 ? cmd.fontSize : std::min(28.0, std::max(8.0, cmd.bounds.h * 0.35));
        double unit = font::unitFor(fs), adv = font::advanceFor(fs), lineH = fs * 1.4, pad = (cmd.align == 1 ? 4.0 : 1.0);
        double avail = std::max(4.0, cmd.bounds.w - pad*2);
        bool rtl = font::isRtlText(cmd.text);
        auto cps = font::decodeUtf8(cmd.text);
        // وحدة التأثير لكل رمز: حرف = موقعه · كلمة = رقم الكلمة (المسافات تتبع الكلمة السابقة).
        std::vector<int> unitOf(cps.size(), 0);
        if (cmd.glyphUnit == 1) for (size_t i = 0; i < cps.size(); i++) unitOf[i] = (int)i;
        else if (cmd.glyphUnit == 2) { int w = -1; bool inWord = false; for (size_t i = 0; i < cps.size(); i++) { bool sp = cps[i] == ' ' || cps[i] == '\n'; if (!sp && !inWord) { w++; inWord = true; } if (sp) inWord = false; unitOf[i] = std::max(0, w); } }
        struct G { uint32_t cp; int u; };
        std::vector<std::vector<G>> lines; std::vector<G> cur;
        auto width = [&](size_t n){ return n * adv; };
        size_t maxLines = cmd.singleLine ? 1 : std::max<size_t>(1, (size_t)(cmd.bounds.h / lineH + 0.0001));
        std::vector<G> word;
        auto flushWord = [&]() {
            if (word.empty()) return;
            size_t need = cur.empty() ? word.size() : cur.size() + 1 + word.size();
            if (!cmd.singleLine && !cur.empty() && width(need) > avail) { lines.push_back(cur); cur.clear(); }
            if (!cur.empty()) cur.push_back(G{' ', -1});
            cur.insert(cur.end(), word.begin(), word.end()); word.clear();
        };
        for (size_t i = 0; i < cps.size(); i++) {
            uint32_t cp = cps[i];
            if (cp == '\n') { flushWord(); lines.push_back(cur); cur.clear(); }
            else if (cp == ' ') flushWord();
            else word.push_back(G{cp, unitOf[i]});
        }
        flushWord(); lines.push_back(cur);
        if (lines.size() > maxLines) { lines.resize(maxLines); lines.back().push_back(G{0x2026, -1}); }
        const double skew = cmd.italic ? 0.22 : (cmd.oblique != 0 ? std::min(0.5, std::fabs(cmd.oblique) / 45.0) * (cmd.oblique > 0 ? 1 : -1) : 0.0);
        for (size_t li=0; li<lines.size(); li++) {
            auto& ln = lines[li];
            if (width(ln.size()) > avail) { // ellipsize with "..." so long single lines don't spill
                size_t keep = (size_t)std::max(0.0, std::floor(avail/adv) - 3);
                if (keep < ln.size()) { ln.resize(keep); ln.push_back(G{'.', -1}); ln.push_back(G{'.', -1}); ln.push_back(G{'.', -1}); }
            }
            double w = width(ln.size());
            double x = cmd.bounds.x + pad + ox;
            int al = cmd.align == 0 && rtl ? 2 : cmd.align;
            if (al == 1) x = cmd.bounds.x + (cmd.bounds.w - w)/2 + ox; else if (al == 2) x = cmd.bounds.x + cmd.bounds.w - pad - w + ox;
            double top = (cmd.singleLine ? cmd.bounds.y + (cmd.bounds.h - lineH)/2 : cmd.bounds.y) + oy;
            double gy0 = top + li*lineH + (lineH - 7*unit)/2;
            for (size_t k=0;k<ln.size();k++) {
                uint32_t cp = ln[k].cp; int a = asciiFor(cp);
                double gx = x + k*adv, gy = gy0; Color gc = col;
                if (!cmd.glyphFx.empty() && ln[k].u >= 0 && (size_t)ln[k].u < cmd.glyphFx.size()) {
                    const GlyphFx& gf = cmd.glyphFx[(size_t)ln[k].u];
                    gx += gf.dx; gy += gf.dy; gc.a = (unsigned char)std::lround(std::max(0.0, std::min(255.0, gc.a * (double)gf.alpha)));
                    if (gc.a == 0) continue;
                }
                if (cp == 0x2026) { for (int d=0;d<3;d++) drawGlyph('.', gx + d*adv, gy, unit, gc, false); continue; }
                if (a > 0) drawGlyph(a, gx, gy, unit, gc, cmd.bold, skew);
                else { // no embedded glyph (Arabic/CJK/emoji...): soft "skeleton" bar so layout stays readable
                    Rect bar{gx + adv*0.12, gy + 7*unit*0.38, adv*0.76, std::max(1.5, 7*unit*0.3)};
                    Color sc = gc; sc.a = (unsigned char)(sc.a * 0.55);
                    fillRound(bar, bar.h/2, sc);
                }
            }
        }
        (void)honorClip;
    };
    auto drawText = [&](const DrawCommand& cmd) {
        if (cmd.text.empty() || cmd.bounds.w <= 0 || cmd.bounds.h <= 0) return;
        if (cmd.fontBlocked) return; // FontDisplay=block: الخط المخصّص لم يصل بعد — لا نص (HTML يترك القرار للمتصفح)
        const bool clipped = cmd.clipL > 0 || cmd.clipT > 0 || cmd.clipR > 0 || cmd.clipB > 0;
        if (clipped) {
            clipX0 = cmd.bounds.x + cmd.bounds.w * cmd.clipL; clipX1 = cmd.bounds.x + cmd.bounds.w * (1.0 - cmd.clipR);
            clipY0 = cmd.bounds.y + cmd.bounds.h * cmd.clipT; clipY1 = cmd.bounds.y + cmd.bounds.h * (1.0 - cmd.clipB);
        }
        // TextShadow: نسخ بإزاحة (التمويه يُقرَّب بثلاث طبقات خافتة حول الإزاحة؛ الدقة الكاملة في HTML/أندرويد).
        for (auto it = cmd.textShadows.rbegin(); it != cmd.textShadows.rend(); ++it) {
            if (it->color.a == 0) continue;
            if (it->blur <= 0.5) drawTextPass(cmd, it->dx, it->dy, it->color, clipped);
            else {
                double r = std::min(3.0, it->blur / 4.0); Color c = it->color; c.a = (unsigned char)(c.a * 0.38);
                drawTextPass(cmd, it->dx, it->dy, c, clipped);
                drawTextPass(cmd, it->dx - r, it->dy, c, clipped); drawTextPass(cmd, it->dx + r, it->dy, c, clipped);
                drawTextPass(cmd, it->dx, it->dy - r, c, clipped); drawTextPass(cmd, it->dx, it->dy + r, c, clipped);
            }
        }
        drawTextPass(cmd, 0, 0, cmd.color, clipped);
        if (clipped) { clipX0 = clipY0 = -1e18; clipX1 = clipY1 = 1e18; }
    };
    for (auto& cmd : list) {
        switch (cmd.op) {
            case DrawOp::FILL_RECT: case DrawOp::SCRIM_RECT:
                if (cmd.hasShadow()) shadowRound(cmd);
                fillRound(cmd.bounds, cmd.radius, cmd.color, &cmd); break;
            case DrawOp::STROKE_RECT: strokeRound(cmd.bounds, cmd.radius, cmd.strokeWidth, cmd.color); break;
            case DrawOp::STROKE_ARC: arc(cmd); break;
            case DrawOp::STROKE_PATH: strokePath(cmd); break;
            case DrawOp::TEXT_RUN: drawText(cmd); break;
        }
    }
    return buf;
}

inline void rasterizeToPPM(const DrawList& list, int W, int H, const std::string& path) {
    auto buf = rasterizeToBuffer(list, W, H);
    std::ofstream f(path, std::ios::binary);
    f << "P6\n" << W << " " << H << "\n255\n";
    f.write((char*)buf.data(), buf.size());
}

// ---- Minimal, dependency-free (beyond zlib, already linked for the diagnostics gzip path) real
// PNG encoder: standard PNG CRC32 + zlib deflate for IDAT. No stb_image/libpng -- this is the
// smallest correct implementation of the PNG spec (signature, IHDR, one IDAT, IEND), not a fake
// "renamed PPM" (see §40: "تستخدم حلولاً وهمية للتنزيل أو PNG" is explicitly forbidden).
namespace png_detail {
inline uint32_t crc32(const unsigned char* buf, size_t len) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t c = n;
            for (int k = 0; k < 8; k++) c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
            table[n] = c;
        }
        init = true;
    }
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < len; i++) c = table[(c ^ buf[i]) & 0xff] ^ (c >> 8);
    return c ^ 0xffffffffu;
}
inline void putBE32(std::vector<unsigned char>& out, uint32_t v) {
    out.push_back((unsigned char)((v >> 24) & 0xff));
    out.push_back((unsigned char)((v >> 16) & 0xff));
    out.push_back((unsigned char)((v >> 8) & 0xff));
    out.push_back((unsigned char)(v & 0xff));
}
inline void writeChunk(std::ostream& f, const char* type, const unsigned char* data, size_t len) {
    std::vector<unsigned char> lenBuf; putBE32(lenBuf, (uint32_t)len);
    f.write((char*)lenBuf.data(), 4);
    std::vector<unsigned char> crcInput(4 + len);
    memcpy(crcInput.data(), type, 4);
    if (len) memcpy(crcInput.data() + 4, data, len);
    f.write((char*)crcInput.data(), 4 + (std::streamsize)len);
    std::vector<unsigned char> crcBuf; putBE32(crcBuf, crc32(crcInput.data(), crcInput.size()));
    f.write((char*)crcBuf.data(), 4);
}
} // namespace png_detail

// Encodes an RGB888 buffer (as produced by rasterizeToBuffer) as a real, spec-valid PNG file.
// Returns false (never throws, never crashes -- §28) if the file can't be opened or W/H are
// non-positive; callers surface that as a normal [Exxxx] Snag rather than letting it propagate.
inline bool writePNG(const std::string& path, int W, int H, const std::vector<unsigned char>& rgb) {
    if (W <= 0 || H <= 0) return false;
    if (rgb.size() < (size_t)W * H * 3) return false;

    // Build the unfiltered scanline stream: one filter-type byte (0 = None) per row + RGB bytes.
    std::vector<unsigned char> raw;
    raw.reserve((size_t)H * (1 + (size_t)W * 3));
    for (int y = 0; y < H; y++) {
        raw.push_back(0);
        const unsigned char* row = rgb.data() + (size_t)y * W * 3;
        raw.insert(raw.end(), row, row + (size_t)W * 3);
    }

    uLongf boundLen = compressBound((uLong)raw.size());
    std::vector<unsigned char> compressed(boundLen);
    if (compress2(compressed.data(), &boundLen, raw.data(), (uLong)raw.size(), 6) != Z_OK) return false;
    compressed.resize(boundLen);

    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const unsigned char sig[8] = {0x89,'P','N','G','\r','\n',0x1a,'\n'};
    f.write((char*)sig, 8);

    unsigned char ihdr[13];
    ihdr[0]=(W>>24)&0xff; ihdr[1]=(W>>16)&0xff; ihdr[2]=(W>>8)&0xff; ihdr[3]=W&0xff;
    ihdr[4]=(H>>24)&0xff; ihdr[5]=(H>>16)&0xff; ihdr[6]=(H>>8)&0xff; ihdr[7]=H&0xff;
    ihdr[8]=8;   // bit depth
    ihdr[9]=2;   // color type: truecolor (RGB)
    ihdr[10]=0; ihdr[11]=0; ihdr[12]=0; // compression, filter, interlace
    png_detail::writeChunk(f, "IHDR", ihdr, 13);
    png_detail::writeChunk(f, "IDAT", compressed.data(), compressed.size());
    png_detail::writeChunk(f, "IEND", nullptr, 0);
    return f.good();
}

// §22/§23: screenshot the whole Fabric, or export any subtree (a specific Container by Strand)
// as its own PNG -- both walk through the *same* Dye::paint() as normal rendering, they don't
// re-implement painting. For a subtree, geometry is in root-relative coordinates, so every draw
// command is translated by the subtree's own top-left before rasterizing into a buffer sized to
// exactly that subtree's bounds -- e.g. exportPNG(profile, "profile.png") is not a full-screen
// image with the rest blanked out, it is a WxH image that IS the profile Container.
inline bool exportFabricToPNG(Dye& dye, const StrandPtr& subtreeRoot, const std::string& path) {
    if (!subtreeRoot) return false;
    int W = (int)std::ceil(subtreeRoot->geometry.w);
    int H = (int)std::ceil(subtreeRoot->geometry.h);
    if (W <= 0 || H <= 0) return false;
    auto drawList = dye.paint(subtreeRoot);
    double ox = subtreeRoot->geometry.x, oy = subtreeRoot->geometry.y;
    if (ox != 0.0 || oy != 0.0) {
        for (auto& cmd : drawList) { cmd.bounds.x -= ox; cmd.bounds.y -= oy; }
    }
    auto buf = rasterizeToBuffer(drawList, W, H);
    return writePNG(path, W, H, buf);
}

// JSON serialization of the full Fabric (geometry + resolved attrs) — this is what crosses the
// C API / JNI boundary to a Kotlin Canvas client (see rin_indsin_c_api.cpp / jni_bridge.cpp).
inline std::string jsonEscape(const std::string& s) {
    std::string out; out.reserve(s.size());
    for (char c : s) {
        if (c=='"'||c=='\\') { out+='\\'; out+=c; }
        else if (c=='\n') out += "\\n";
        else out += c;
    }
    return out;
}
// كتلة "typo" الإضافية (تُكتب فقط حين يستعمل العنصر خطاً/طباعة/لغة): تستهلكها المضيفات التي ترسم من Fabric JSON (أندرويد).
inline void appendTypoJson(std::ostringstream& os, const typo::TextTypography& t) {
    os << ",\"typo\":{";
    bool f = true; auto sep = [&]() { os << (f ? "" : ","); f = false; };
    if (!t.family.empty()) { sep(); os << "\"family\":\"" << jsonEscape(t.family) << "\",\"primary\":\"" << jsonEscape(t.primary) << "\",\"generic\":\"" << t.generic << "\",\"android\":\"" << t.androidFamily << "\""; }
    if (t.custom) { sep(); os << "\"custom\":\"" << jsonEscape(t.customFamily) << "\",\"status\":\"" << t.status << "\",\"display\":\"" << t.display << "\",\"blocked\":" << (t.blocked ? "true" : "false") << ",\"fallbackActive\":" << (t.fallbackActive ? "true" : "false"); }
    if (t.weight) { sep(); os << "\"weight\":" << t.weight; }
    if (t.italic) { sep(); os << "\"italic\":true"; }
    if (t.oblique != 0) { sep(); os << "\"oblique\":" << t.oblique; }
    if (!t.variant.empty()) { sep(); os << "\"variant\":\"" << jsonEscape(t.variant) << "\""; }
    if (!t.featureList.empty()) { sep(); os << "\"features\":\"" << jsonEscape(typo::featuresToCss(t.featureList)) << "\""; }
    if (!t.variations.empty()) { sep(); os << "\"variations\":\"" << jsonEscape(t.variations) << "\""; }
    if (!t.stretch.empty()) { sep(); os << "\"stretch\":\"" << t.stretch << "\""; }
    if (!t.kerning.empty()) { sep(); os << "\"kerning\":\"" << t.kerning << "\""; }
    if (t.transform != "none") { sep(); os << "\"transform\":\"" << t.transform << "\""; }
    if (!t.shadows.empty()) {
        sep(); os << "\"textShadow\":[";
        for (size_t i = 0; i < t.shadows.size(); i++) os << (i ? "," : "") << "{\"dx\":" << t.shadows[i].dx << ",\"dy\":" << t.shadows[i].dy << ",\"blur\":" << t.shadows[i].blur << ",\"color\":\"" << colorToHex(t.shadows[i].color) << "\",\"alpha\":" << colorAlphaUnit(t.shadows[i].color) << "}";
        os << "]";
    }
    if (!t.lang.empty()) { sep(); os << "\"lang\":\"" << jsonEscape(t.lang) << "\""; }
    if (!t.dir.empty()) { sep(); os << "\"dir\":\"" << t.dir << "\""; }
    if (t.rotate != 0) { sep(); os << "\"rotate\":" << t.rotate; }
    if (!t.warnings.empty()) { sep(); os << "\"warnings\":["; for (size_t i = 0; i < t.warnings.size(); i++) os << (i ? "," : "") << "\"" << jsonEscape(t.warnings[i]) << "\""; os << "]"; }
    os << "}";
}
// Fx → المضيفات التي ترسم من JSON (أندرويد): ألوان السمات النصية (gradient/text_gradient/shadowColor/…) تُحلّ هنا بدور الثيم
// ودوال اللون (lighten/mix/…) فلا يحتاج المضيف إلى معرفة الثيم. تُكتب كـ "#RRGGBBAA" (نفس ترتيب الألوان الحرفية في المحرك).
inline std::string colorToHex8(Color c) {
    char b[10]; std::snprintf(b, sizeof b, "#%02X%02X%02X%02X", c.r, c.g, c.b, c.a); return b;
}
inline bool resolveFxColorText(const std::string& text, std::string& out) {
    Color c; if (!resolveColorExpr(text, c, 0)) return false; out = colorToHex8(c); return true;
}
// "c1,c2[,angle]" بألوان محلولة ← "#..,#..[,angle]"
inline bool resolveFxGradient(const std::string& spec, std::string& out) {
    std::vector<Color> st; double ang = 180; if (!parseGradientSpec(spec, st, ang)) return false;
    out.clear(); for (auto& c : st) out += colorToHex8(c) + ",";
    std::ostringstream a; a << ang; out += a.str(); return true;
}
inline void appendResolvedAttrsJson(const Strand& s, std::ostringstream& os) {
    std::ostringstream r; bool first = true;
    auto put = [&](const char* k, const std::string& v) { r << (first ? "" : ",") << "\"" << k << "\":\"" << jsonEscape(v) << "\""; first = false; };
    for (const auto& a : s.attrs) {
        if (a.value.kind != Value::Kind::STRING || a.value.str.empty()) continue;
        const std::string& k = a.key; const std::string& v = a.value.str; std::string o;
        if ((k == "gradient" || k == "text_gradient") && v.find(',') != std::string::npos) { if (resolveFxGradient(v, o)) put(k.c_str(), o); }
        else if (k == "shadowColor" || k == "borderColor" || k == "outline_color" || k == "pattern_color") { if (resolveFxColorText(v, o)) put(k.c_str(), o); }
    }
    if (!first) os << ",\"rattrs\":{" << r.str() << "}";
}
inline void fabricToJson(const StrandPtr& s, std::ostringstream& os, std::vector<const Strand*>* anc = nullptr) {
    Color resolvedFill = resolveColor(s); // computed once, reused for both JSON fields below
    os << "{\"kind\":\"" << strandKindName(s->kind) << "\",\"name\":\"" << jsonEscape(s->name) << "\""
       << ",\"role\":\"" << uiRoleName(s->role) << "\""
       << ",\"sourceTag\":\"" << jsonEscape(s->sourceTag.empty() ? strandKindName(s->kind) : s->sourceTag) << "\""
       << ",\"line\":" << s->sourceLine
       << ",\"x\":" << s->geometry.x << ",\"y\":" << s->geometry.y
       << ",\"w\":" << s->geometry.w << ",\"h\":" << s->geometry.h
       << ",\"scrollContentW\":" << s->scrollContentW << ",\"scrollContentH\":" << s->scrollContentH
       << ",\"scrollOffX\":" << s->scrollOffX << ",\"scrollOffY\":" << s->scrollOffY
       // The engine's own resolved paint color for this Strand -- tone=/color=<role>/the active
       // @theme= already baked in, exactly as Dye::paintInto() would paint it. See colorToHex()
       // above for why this is needed at all. resolvedAlpha (0..1) is a separate field rather
       // than folded into an 8-digit hex so old clients reading resolvedColor as a plain
       // "#RRGGBB" (IndsinFabricView.kt's original parseColor, still used elsewhere) keep working
       // unchanged -- only a client that opts into reading resolvedAlpha sees any transparency.
       << ",\"resolvedColor\":\"" << colorToHex(resolvedFill) << "\""
       << ",\"resolvedAlpha\":" << colorAlphaUnit(resolvedFill)
       << ",\"resolvedBorderColor\":\"" << colorToHex(resolveBorderColor(s)) << "\""
       << ",\"attrs\":{";
    for (size_t i=0;i<s->attrs.size();i++) {
        if (i) os << ",";
        os << "\"" << jsonEscape(s->attrs[i].key) << "\":\"" << jsonEscape(s->attrs[i].value.asString()) << "\"";
    }
    // Additive a11y block (§20): role + accessible name + interaction state, computed rather
    // than requiring the .rin source to declare every one of these on every Strand. A client
    // renderer that doesn't know this key yet can ignore it safely -- nothing above changed.
    os << "}"; appendResolvedAttrsJson(*s, os);
    os << ",\"a11y\":{\"role\":\"" << jsonEscape(accessibleRole(s->kind)) << "\""
       << ",\"name\":\"" << jsonEscape(accessibleName(*s)) << "\""
       << ",\"state\":\"" << stateName(resolveState(*s)) << "\""
       << ",\"disabled\":" << (resolveState(*s) == StrandState::DISABLED ? "true" : "false")
       << "}";
    { // typo (additive): فقط إن كان للعنصر خطّ/طباعة/لغة (وراثة من الأسلاف)
        typo::AttrScope sc; sc.self = s.get(); sc.ancestors = anc;
        typo::TextTypography tp = typo::resolveTypography(sc);
        if (tp.any || !tp.warnings.empty()) appendTypoJson(os, tp);
    }
    os << ",\"interaction\":{\"clickable\":"
       << ((s->attr("onTap") || (s->kind == StrandKind::LINK && !s->attrStr("href", "").empty())) ? "true" : "false")
       << ",\"onTap\":\"" << jsonEscape(s->attr("onTap") ? s->attr("onTap")->asString() : "") << "\""
       << ",\"href\":\"" << jsonEscape(s->attrStr("href", "")) << "\""
       // Events (spec §events): same "is there a handler / what is it" shape as onTap/clickable
       // above, one pair per gesture -- lets a client (the Inspector panel, an a11y reader, a
       // future codegen pass) discover onLongPress=/onDoubleTap=/onHoverEnter=/onHoverExit=
       // without re-walking s->attrs itself. Purely additive: a client that only reads
       // "clickable"/"onTap" (every existing consumer) is unaffected.
       << ",\"longPressable\":" << (s->attr("onLongPress") ? "true" : "false")
       << ",\"onLongPress\":\"" << jsonEscape(s->attr("onLongPress") ? s->attr("onLongPress")->asString() : "") << "\""
       << ",\"doubleTappable\":" << (s->attr("onDoubleTap") ? "true" : "false")
       << ",\"onDoubleTap\":\"" << jsonEscape(s->attr("onDoubleTap") ? s->attr("onDoubleTap")->asString() : "") << "\""
       << ",\"hoverable\":" << ((s->attr("onHoverEnter") || s->attr("onHoverExit")) ? "true" : "false")
       << ",\"onHoverEnter\":\"" << jsonEscape(s->attr("onHoverEnter") ? s->attr("onHoverEnter")->asString() : "") << "\""
       << ",\"onHoverExit\":\"" << jsonEscape(s->attr("onHoverExit") ? s->attr("onHoverExit")->asString() : "") << "\""
       << "},\"children\":[";
    std::vector<const Strand*> own; if (anc) own = *anc; own.push_back(s.get());
    for (size_t i=0;i<s->children.size();i++) { if (i) os << ","; fabricToJson(s->children[i], os, &own); }
    os << "]}";
}
inline const char* drawOpName(DrawOp op) {
    switch (op) {
        case DrawOp::FILL_RECT: return "fill_rect";
        case DrawOp::STROKE_RECT: return "stroke_rect";
        case DrawOp::TEXT_RUN: return "text";
        case DrawOp::SCRIM_RECT: return "scrim";
        case DrawOp::STROKE_ARC: return "stroke_arc";
        case DrawOp::STROKE_PATH: return "stroke_path";
        default: return "unknown";
    }
}

// حقول الطباعة/الحركة للنص — تُكتب فقط حين تُضبَط (JSON القديم يبقى كما هو حرفياً لمن لا يستعملها).
inline void appendTextStyleJson(std::ostringstream& os, const DrawCommand& d) {
    if (!d.fontFamily.empty()) os << ",\"fontFamily\":\"" << jsonEscape(d.fontFamily) << "\"";
    if (d.fontWeight) os << ",\"fontWeight\":" << d.fontWeight;
    if (d.italic) os << ",\"italic\":true";
    if (d.oblique != 0) os << ",\"oblique\":" << d.oblique;
    if (!d.fontCss.empty()) os << ",\"fontCss\":\"" << jsonEscape(d.fontCss) << "\"";
    if (!d.fontFeatures.empty()) os << ",\"fontFeatures\":\"" << jsonEscape(d.fontFeatures) << "\"";
    if (!d.fontVariations.empty()) os << ",\"fontVariations\":\"" << jsonEscape(d.fontVariations) << "\"";
    if (!d.fontStatus.empty()) os << ",\"fontStatus\":\"" << d.fontStatus << "\"";
    if (d.fontBlocked) os << ",\"fontBlocked\":true";
    if (!d.lang.empty()) os << ",\"lang\":\"" << jsonEscape(d.lang) << "\"";
    if (!d.dir.empty()) os << ",\"dir\":\"" << d.dir << "\"";
    if (d.rotateDeg != 0) os << ",\"rotate\":" << d.rotateDeg;
    if (!d.textShadows.empty()) {
        os << ",\"textShadow\":[";
        for (size_t i = 0; i < d.textShadows.size(); i++) {
            const auto& t = d.textShadows[i];
            os << (i ? "," : "") << "{\"dx\":" << t.dx << ",\"dy\":" << t.dy << ",\"blur\":" << t.blur << ",\"color\":\"" << colorToHex(t.color) << "\",\"alpha\":" << colorAlphaUnit(t.color) << "}";
        }
        os << "]";
    }
    if (!d.glyphFx.empty()) {
        os << ",\"glyphUnit\":\"" << (d.glyphUnit == 2 ? "words" : "chars") << "\",\"glyphFx\":[";
        for (size_t i = 0; i < d.glyphFx.size(); i++) os << (i ? "," : "") << "[" << d.glyphFx[i].alpha << "," << d.glyphFx[i].dx << "," << d.glyphFx[i].dy << "]";
        os << "]";
    }
    if (d.clipL > 0 || d.clipT > 0 || d.clipR > 0 || d.clipB > 0) os << ",\"clip\":[" << d.clipL << "," << d.clipT << "," << d.clipR << "," << d.clipB << "]";
}

// Serializes the exact Dye output, not a second approximation made by the host UI. This makes
// Indsin's native renderer output inspectable and gives every host backend the same geometry/color/
// text primitives. Kotlin may still use its Canvas adapter, but it can now consume this as the
// canonical render plan when a pixel-identical/native path is desired.
inline std::string drawListToJsonString(const DrawList& list) {
    std::ostringstream os;
    os << "[";
    for (size_t i = 0; i < list.size(); ++i) {
        const auto& d = list[i];
        if (i) os << ",";
        os << "{\"op\":\"" << drawOpName(d.op) << "\""
           << ",\"owner\":" << d.owner
           << ",\"x\":" << d.bounds.x << ",\"y\":" << d.bounds.y
           << ",\"w\":" << d.bounds.w << ",\"h\":" << d.bounds.h
           << ",\"color\":\"" << colorToHex(d.color) << "\""
           << ",\"alpha\":" << colorAlphaUnit(d.color)
           << ",\"radius\":" << d.radius
           << ",\"strokeWidth\":" << d.strokeWidth;
        if (d.hasShadow()) os << ",\"shadow\":{\"blur\":" << d.shadowBlur << ",\"dy\":" << d.shadowDy << ",\"spread\":" << d.shadowSpread
                              << ",\"color\":\"" << colorToHex(d.shadowColor) << "\",\"alpha\":" << colorAlphaUnit(d.shadowColor) << "}";
        if (d.isGradient()) {
            os << ",\"color2\":\"" << colorToHex(d.stops.back()) << "\",\"angle\":" << d.angleDeg << ",\"stops\":[";
            for (size_t k = 0; k < d.stops.size(); k++) os << (k ? "," : "") << "\"" << colorToHex(d.stops[k]) << "\"";
            os << "]";
        }
        if (d.op == DrawOp::STROKE_ARC) os << ",\"start\":" << d.startAngleDeg << ",\"sweep\":" << d.sweepAngleDeg;
        if (d.op == DrawOp::TEXT_RUN) os << ",\"fontSize\":" << d.fontSize << ",\"align\":" << d.align << ",\"bold\":" << (d.bold?"true":"false") << ",\"singleLine\":" << (d.singleLine?"true":"false");
        if (d.op == DrawOp::TEXT_RUN) appendTextStyleJson(os, d);
        if (!d.text.empty()) os << ",\"text\":\"" << jsonEscape(d.text) << "\"";
        os << "}";
    }
    os << "]";
    return os.str();
}

inline std::string fabricToJsonString(const StrandPtr& s) {
    std::ostringstream os; fabricToJson(s, os); return os.str();
}

} // namespace indsin
