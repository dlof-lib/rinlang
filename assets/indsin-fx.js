/* indsin-fx.js — «Fx» لـ RinWeb: نفس لغة التخصيص الحر s="p16 r20 bg:primary/20 md:p24 hover:lift4" كما في المحرّك الأصلي
   (app/src/main/cpp/indsin/rin_indsin_fx.h). أي تعديل هنا يُعكَس هناك؛ يتحقق tests/indsin_fx/parity.sh من تطابق الناتج.
   الاستعمال: FX.expand(spec, env) → { pairs:[[key, codeLiteral]], err }   ·   FX.finalize(tagLower, pairs)
   env = { styles: {name: [[k,v]…]}, macros: {name:{params:[…], body:"…"}}, vars: {name:"text"} }  (كلها اختيارية)
   القيم literal جاهزة: أرقام · true/false · "نص" (JSON). */
const FX = (function () {
  const q = v => JSON.stringify(String(v));
  const unq = s => (s.length >= 2 && (s[0] === '"' || s[0] === "'") && s[s.length - 1] === s[0]) ? s.slice(1, -1) : s;
  const isNum = (s, neg = true) => /^[+-]?\d+(\.\d+)?$|^[+-]?\.\d+$/.test(s) && (neg || !/^[+-]/.test(s));
  const ROLES = ["primary", "secondary", "success", "danger", "warning", "info", "neutral", "surface", "background", "text", "text_muted", "border", "white", "black", "transparent"];
  const ed = (a, b) => { let p = Array.from({ length: b.length + 1 }, (_, j) => j); for (let i = 1; i <= a.length; i++) { const c = [i]; for (let j = 1; j <= b.length; j++) c[j] = Math.min(p[j] + 1, c[j - 1] + 1, p[j - 1] + (a[i - 1] === b[j - 1] ? 0 : 1)); p = c; } return p[b.length]; };
  const dym = (w, pool) => { let best = "", bd = 3; for (const p of pool) { const d = ed(w, p); if (d < bd) { bd = d; best = p; } } return best ? " — هل تقصد '" + best + "'؟" : ""; };
  const splitTop = (s, sep) => { const out = [""]; let l = 0; for (const c of s) { if (c === "(") l++; else if (c === ")") l--; if (c === sep && l === 0) out.push(""); else out[out.length - 1] += c; } return out; };
  const NAMED = { red: "#E53935", orange: "#FB8C00", amber: "#FFB300", yellow: "#FDD835", lime: "#C0CA33", green: "#43A047", mint: "#26A69A", teal: "#00897B", cyan: "#00ACC1", sky: "#29B6F6", blue: "#1E88E5", indigo: "#3949AB",
    violet: "#7E57C2", purple: "#8E24AA", pink: "#EC407A", rose: "#F43F5E", brown: "#6D4C41", gold: "#D4AF37", navy: "#1A237E", slate: "#607D8B", gray: "#9E9E9E", grey: "#9E9E9E", silver: "#CFD8DC", coral: "#FF7F50" };
  const nSpace = v => ["compact", "normal", "comfortable", "spacious"].includes(v), nRadius = v => ["sharp", "soft", "round", "pill"].includes(v);
  const ratio = n => (n.includes(".") && parseFloat(n) <= 1) ? n : n + "%";
  const E = m => { const e = new Error(m); e.fx = true; return e; };

  function colorChain(t) {
    if (!t) throw E("لون فارغ");
    let i = 0, cur; const n = t.length;
    if (t[0] === "#") {
      let j = 1; while (j < n && /[0-9a-fA-F]/.test(t[j])) j++;
      const len = j - 1; if (![3, 4, 6, 8].includes(len)) throw E("لون hex غير صالح '" + t.slice(0, j) + "'");
      cur = t.slice(0, j); i = j;
    } else if (/[A-Za-z_]/.test(t[0])) {
      let j = 0; while (j < n && /[A-Za-z0-9_]/.test(t[j])) j++;
      cur = t.slice(0, j); i = j;
      if (i < n && t[i] === "(") {
        let l = 0, k = i; for (; k < n; k++) { if (t[k] === "(") l++; else if (t[k] === ")" && --l === 0) break; }
        if (k >= n) throw E("قوس غير مغلق في '" + t + "'");
        cur = t.slice(0, k + 1); i = k + 1;
      } else if (cur === "white") cur = "#FFFFFF"; else if (cur === "black") cur = "#000000";
      else if (NAMED[cur]) cur = NAMED[cur];
      else if (!ROLES.includes(cur)) { const h = dym(cur, ROLES); if (h) throw E("لون غير معروف '" + cur + "'" + h); }
    } else throw E("لون يبدأ بحرف غير متوقّع '" + t[0] + "' في '" + t + "'");
    while (i < n) {
      const op = t[i++];
      if (!"+-/^".includes(op)) throw E("عملية لون غير معروفة '" + op + "' في '" + t + "'");
      let neg = false; if (op === "^" && t[i] === "-") { neg = true; i++; }
      const b = i; while (i < n && /[0-9.]/.test(t[i])) i++;
      const num = t.slice(b, i);
      if (!isNum(num)) throw E("بعد '" + op + "' لازم رقم، في '" + t + "'");
      const a = ratio(num);
      cur = op === "+" ? "lighten(" + cur + "," + a + ")" : op === "-" ? "darken(" + cur + "," + a + ")" : op === "/" ? "alpha(" + cur + "," + a + ")" : (neg ? "desaturate(" : "saturate(") + cur + "," + a + ")";
    }
    return cur;
  }
  function colorExpr(t) {
    if (t[0] === "!") return "contrast(" + colorExpr(t.slice(1)) + ")";
    const parts = splitTop(t, "~");
    if (parts.length === 1) return colorChain(t);
    if (parts.length > 3) throw E("مزج الألوان: a~b أو a~b~نسبة فقط، في '" + t + "'");
    const a = colorChain(parts[0]), b = colorChain(parts[1]); let share = "50%";
    if (parts.length === 3) { if (!isNum(parts[2], false)) throw E("نسبة المزج لازم تكون رقماً في '" + t + "'"); share = ratio(parts[2]); }
    return "mix(" + a + "," + b + "," + share + ")";
  }
  function gradientExpr(t) {
    let stops = t, angle = ""; const at = t.lastIndexOf("@");
    if (at >= 0) { stops = t.slice(0, at); angle = t.slice(at + 1); if (!isNum(angle)) throw E("زاوية التدرّج لازم تكون رقماً بعد @، في '" + t + "'"); }
    const parts = splitTop(stops, ">");
    if (parts.length < 2 || parts.length > 16) throw E("التدرّج من لونين إلى 16 لوناً: a>b>c");
    return parts.map(colorExpr).join(",") + (angle ? "," + angle : "");
  }
  const sizeValue = v => {
    if (["full", "half", "third", "two-thirds", "quarter", "fill", "auto"].includes(v)) return q(v);
    if (isNum(v, false)) return v;
    const m = /^(\d+(?:\.\d+)?)(px|%|vw|vh|vmin|vmax)$/.exec(v);
    if (m) return m[2] === "px" ? m[1] : q(v);
    return null;
  };
  const normNum = v => v.replace(/^\+/, "").replace(/^(-?)\./, "$10.");
  const isWord = v => /^[A-Za-z0-9_\- ]+$/.test(v);

  const KEYS = [
    ["p", "n", "padding"], ["px", "n", "padding_x"], ["py", "n", "padding_y"], ["pt", "n", "padding_top"], ["pr", "n", "padding_right"], ["pb", "n", "padding_bottom"], ["pl", "n", "padding_left"],
    ["m", "n", "margin"], ["mx", "n", "margin_x"], ["my", "n", "margin_y"], ["mt", "n", "margin_top"], ["mr", "n", "margin_right"], ["mb", "n", "margin_bottom"], ["ml", "n", "margin_left"],
    ["g", "n", "gap"], ["gx", "n", "column_gap"], ["gy", "n", "row_gap"],
    ["w", "s", "width"], ["h", "s", "height"], ["minw", "s", "min_width"], ["minh", "s", "min_height"], ["maxw", "s", "max_width"], ["maxh", "s", "max_height"], ["sq", "s", "width,height"],
    ["r", "sp", "radius"], ["fs", "sp", "fs"], ["fw", "sp", "fw"], ["o", "sp", "o"], ["bgo", "sp", "bgo"], ["bg", "sp", "bg"], ["fg", "sp", "fg"], ["bd", "sp", "bd"], ["ring", "sp", "ring"],
    ["bt", "sp", "border_top"], ["br", "sp", "border_right"], ["bb", "sp", "border_bottom"], ["bl", "sp", "border_left"],
    ["glow", "sp", "glow"], ["sh", "sp", "sh"], ["ar", "sp", "ar"], ["tg", "sp", "tg"],
    ["pad", "n", "padding"], ["padx", "n", "padding_x"], ["pady", "n", "padding_y"], ["margin", "n", "margin"], ["gap", "n", "gap"],
    ["radius", "sp", "radius"], ["width", "s", "width"], ["height", "s", "height"], ["color", "sp", "fg"], ["opacity", "sp", "o"],
    ["border", "sp", "bd"], ["shadow", "sp", "sh"], ["size", "sp", "fs"], ["weight", "sp", "fw"], ["background", "sp", "bg"],
    ["lh", "u", "line_height"], ["ls", "n", "letter_spacing"], ["lines", "u", "max_lines,maxLines"], ["font", "w", "font"],
    ["cols", "u", "columns"], ["span", "u", "col_span"], ["rspan", "u", "row_span"], ["grid", "u", "columns_min"],
    ["blur", "u", "blur"], ["bblur", "u", "backdrop_blur"], ["rot", "n", "rotate"], ["scale", "u", "scale"], ["z", "n", "z"], ["inset", "n", "inset"], ["lift", "u", "lift"],
    ["pat", "w", "pattern"], ["patc", "sp", "pattern_color"], ["pats", "u", "pattern_size"], ["cur", "w", "cursor"], ["fit", "w", "fit"], ["self", "w", "align_self"],
    ["anim", "w", "animate"], ["dur", "u", "duration"], ["delay", "u", "delay"], ["trans", "u", "transition"],
  ].map(([key, kind, target]) => ({ key, kind, target }));
  const BYLEN = KEYS.slice().sort((a, b) => b.key.length - a.key.length);
  const FLAGS = ["b", "i", "u", "strike", "tl", "tc", "tr", "up", "low", "cap", "mono", "serif", "trunc", "row", "col", "wrap", "nowrap", "between", "around", "evenly", "start", "end", "ctr", "hctr", "vctr", "top", "mid", "bottom",
    "bold", "italic", "underline", "uppercase", "lowercase", "capitalize", "center", "hidden", "ellipsis", "relative", "absolute", "rtl", "ltr", "mxauto", "grow", "hide", "show", "pill", "round", "square", "clip", "glass", "full", "wfull", "hfull", "dashed", "dotted", "solid", "abs", "rel", "sticky", "noselect", "pointer", "scroll", "scrollx", "scrolly", "loop"];
  const BP = ["sm", "md", "lg", "xl", "dark", "print"], ST = ["hover", "press", "focus"];

  const put = (out, k, v) => { for (const p of out) if (p[0] === k) { p[1] = v; return; } out.push([k, v]); };
  const FALIAS = { bold: "b", italic: "i", underline: "u", uppercase: "up", lowercase: "low", capitalize: "cap", center: "ctr", hidden: "hide", ellipsis: "trunc", relative: "rel", absolute: "abs" };
  function flag(t0, out) {
    const t = FALIAS[t0] || t0;
    const P = (k, v) => put(out, k, v);
    switch (t) {
      case "rtl": P("dir", q("rtl")); break; case "ltr": P("dir", q("ltr")); break; case "mxauto": P("center", "true"); break;
      case "b": P("bold", "true"); break; case "i": P("italic", "true"); break; case "u": P("underline", "true"); break;
      case "strike": P("decoration", q("line-through")); break;
      case "tl": P("text_align", q("left")); break; case "tc": P("text_align", q("center")); break; case "tr": P("text_align", q("right")); break;
      case "up": P("text_transform", q("uppercase")); break; case "low": P("text_transform", q("lowercase")); break; case "cap": P("text_transform", q("capitalize")); break;
      case "mono": P("font", q("mono")); break; case "serif": P("font", q("serif")); break;
      case "trunc": P("truncate", "true"); P("maxLines", "1"); break;
      case "row": P("direction", q("row")); break; case "col": P("direction", q("column")); break;
      case "wrap": P("wrap", "true"); break; case "nowrap": P("wrap", "false"); break;
      case "between": case "around": case "evenly": case "start": case "end": P("justify", q(t)); break;
      case "ctr": P("justify", q("center")); P("align", q("center")); break;
      case "hctr": P("align", q("center")); break; case "vctr": case "mid": P("valign", q("center")); break;
      case "top": P("valign", q("top")); break; case "bottom": P("valign", q("bottom")); break;
      case "hide": P("visible", "false"); break; case "show": P("visible", "true"); break;
      case "pill": P("radius", "999"); break; case "round": P("radius", "999"); P("aspect", "1"); break; case "square": P("radius", "0"); break;
      case "clip": P("clip", "true"); break; case "glass": P("glass", "true"); break;
      case "full": case "wfull": P("width", q("full")); break; case "hfull": P("height", q("full")); break;
      case "grow": P("weight", "1"); break;
      case "dashed": case "dotted": case "solid": P("border_style", q(t)); break;
      case "abs": P("position", q("absolute")); break; case "rel": P("position", q("relative")); break; case "sticky": P("sticky", "true"); break;
      case "noselect": P("select", "false"); break; case "pointer": P("cursor", q("pointer")); break;
      case "scroll": P("overflow", q("scroll")); break; case "scrollx": P("overflow_x", q("scroll")); break; case "scrolly": P("overflow_y", q("scroll")); break;
      case "loop": P("repeat", "true"); break;
      default: return false;
    }
    return true;
  }
  function widthColor(val, name) {
    let w = "1", col = val; const cp = val.indexOf(":");
    if (cp >= 0) { w = val.slice(0, cp); col = val.slice(cp + 1); } else if (isNum(val, false)) { w = val; col = ""; }
    if (!isNum(w, false)) throw E(name + ": الشكل " + name + "2 أو " + name + "2:primary أو " + name + ":primary");
    return [w, col ? colorExpr(col) : ""];
  }
  function applyValue(kd, val, out) {
    const { kind, target } = kd, k = kd.key;
    const each = v => target.split(",").forEach(t => put(out, t, v));
    if (kind === "n" && nSpace(val) && /^(padding|margin)|gap/.test(target)) { put(out, target, q(val)); return; }
    if (kind === "n" || kind === "u") { if (!isNum(val, kind === "n")) throw E("بعد '" + k + "' لازم رقم" + (kind === "n" ? "" : " موجب") + " (مثل " + k + "16)"); each(normNum(val)); return; }
    if (kind === "s") { const v = sizeValue(val); if (v === null) throw E("قيمة حجم غير صالحة '" + val + "' بعد '" + k + "' (رقم · 50% · 60vw · full half third quarter)"); each(v); return; }
    if (kind === "w") { if (!isWord(val)) throw E("بعد '" + k + "' لازم كلمة (مثل " + k + ":اسم)"); put(out, target, q(val)); return; }
    if (target === "radius") { if (val === "full") put(out, "radius", "999"); else if (nRadius(val)) put(out, "radius", q(val)); else if (isNum(val, false)) put(out, "radius", val); else throw E("بعد 'r' لازم رقم أو full (r16 · rfull)"); return; }
    if (target === "fs") { if (!isNum(val, false)) throw E("بعد 'fs' لازم رقم (fs20)"); put(out, "@fs", val); return; }
    if (target === "fw") { if (!isNum(val, false)) throw E("بعد 'fw' لازم رقم (fw600)"); put(out, "bold", parseInt(val, 10) >= 600 ? "true" : "false"); return; }
    if (target === "o" || target === "bgo") { if (!isNum(val, false)) throw E("بعد '" + k + "' لازم رقم (" + k + "60 = 60%)"); put(out, target === "o" ? "opacity" : "bg_opacity", q(val + "%")); return; }
    if (target === "ar") { if (isNum(val, false)) put(out, "aspect", val); else if (val.includes(":")) put(out, "aspect", q(val)); else throw E("بعد 'ar' لازم نسبة (ar16:9 أو ar1.5)"); return; }
    if (target === "sh") {
      let lvl = val, col = ""; const cp = val.indexOf(":"); if (cp >= 0) { lvl = val.slice(0, cp); col = val.slice(cp + 1); }
      if (!["none", "xs", "sm", "md", "lg", "xl", "0", "1", "2", "3", "4", "5"].includes(lvl)) throw E("ظلّ غير معروف '" + lvl + "' (none xs sm md lg xl أو 0..5)");
      put(out, "elevation", isNum(lvl) ? lvl : q(lvl)); if (col) put(out, "shadowColor", q(colorExpr(col))); return;
    }
    if (target === "bd") { const [w, c] = widthColor(val, "bd"); put(out, "border", w); if (c) put(out, "borderColor", q(c)); return; }
    if (target.startsWith("border_")) { const [w, c] = widthColor(val, k); put(out, target, q(w + (c ? " " + c : ""))); return; }
    if (!val) throw E("'" + k + "' يحتاج لوناً (" + k + ":primary)");
    if (target === "bg") { if (val.includes(">")) put(out, "@grad", q(gradientExpr(val))); else put(out, "bg", q(colorExpr(val))); return; }
    if (target === "tg") { if (!val.includes(">")) throw E("tg: تدرّج لازم (tg:primary>info@90)"); put(out, "text_gradient", q(gradientExpr(val))); return; }
    if (target === "fg") { if (val === "auto") put(out, "@autofg", "true"); else put(out, "color", q(colorExpr(val))); return; }
    if (target === "ring") { put(out, "outline", "2"); put(out, "outline_color", q(colorExpr(val))); return; }
    if (target === "pattern_color") { put(out, "pattern_color", q(colorExpr(val))); return; }
    if (target === "glow") { put(out, "elevation", q("lg")); put(out, "shadowColor", q(colorExpr(val))); return; }
    throw E("مفتاح غير معالَج");
  }
  function variants(vars, tmp) {
    if (!vars.length) return tmp;
    let bp = "", st = "";
    for (const v of vars) {
      if (BP.includes(v)) { if (bp && bp !== v) throw E("نقطة توقف واحدة فقط في الرمز الواحد ('" + bp + "' و'" + v + "')"); bp = v; }
      else { if (st && st !== v) throw E("حالة واحدة فقط في الرمز الواحد ('" + st + "' و'" + v + "')"); st = v; }
    }
    if (bp && st) throw E("لا يُجمع '" + bp + ":' مع '" + st + ":' في رمز واحد");
    const res = [];
    if (bp) { for (const p of tmp) put(res, p[0] + "_" + bp, p[1]); return res; }
    const H = { bg: "hover_bg", "@grad": "hover_bg", color: "hover_color", opacity: "hover_opacity", elevation: "hover_elevation", scale: "hover_scale", lift: "hover_lift", shadowColor: "shadowColor" };
    for (const p of tmp) {
      const k = p[0]; let nk;
      if (st === "hover") { nk = H[k]; if (!nk) throw E("hover: يدعم bg · fg · o · sh · scale · lift"); }
      else if (st === "press") { if (k === "scale") nk = "active_scale"; else throw E("press: يدعم scale فقط (press:scale.96)"); }
      else { if (k === "outline") continue; if (k === "outline_color") nk = "focus_ring"; else throw E("focus: يدعم ring فقط (focus:ring:info)"); }
      put(res, nk, p[1]);
    }
    return res;
  }
  function subst(s, locals, env) {
    return s.replace(/\$([A-Za-z0-9_]*)/g, (m, name) => {
      if (!name) throw E("'$' بلا اسم متغيّر");
      if (locals && Object.prototype.hasOwnProperty.call(locals, name)) return locals[name];
      if (env.vars && Object.prototype.hasOwnProperty.call(env.vars, name)) return env.vars[name];
      throw E("متغيّر غير معرَّف '$" + name + "' (عرّفه في <Styles>:  $" + name + " : قيمة)");
    });
  }
  function run(specIn, env, out, depth, locals) {
    if (depth > 8) throw E("تداخل أنماط أعمق من اللازم");
    let spec = unq(specIn);
    if (spec.includes("$")) spec = subst(spec, locals, env);
    const toks = [""]; let l = 0;
    for (const c of spec) {
      if (c === "(") l++; else if (c === ")") l--;
      if (l === 0 && (/\s/.test(c) || c === ",")) { if (toks[toks.length - 1] !== "") toks.push(""); } else toks[toks.length - 1] += c;
    }
    for (const raw of toks) {
      if (!raw) continue;
      let t = raw; const vars = [];
      for (;;) { const c = t.indexOf(":"); if (c < 0) break; const pre = t.slice(0, c); if (!BP.includes(pre) && !ST.includes(pre)) break; vars.push(pre); t = t.slice(c + 1); }
      if (!t) throw E("'" + raw + "': بعد '" + vars[vars.length - 1] + ":' لازم رمز");
      let tmp = [], done = false;
      const lp = t.indexOf("(");
      if (lp > 0 && t.endsWith(")") && env.macros && env.macros[t.slice(0, lp)]) {
        const name = t.slice(0, lp), m = env.macros[name];
        let args = splitTop(t.slice(lp + 1, -1), ","); if (args.length === 1 && args[0] === "") args = [];
        if (args.length !== m.params.length) throw E("النمط '" + name + "' يحتاج " + m.params.length + " وسيط/وسائط لا " + args.length);
        const loc = Object.assign({}, locals || {});
        args.forEach((a, k) => { loc[m.params[k]] = subst(a, locals, env).trim(); });
        try { run(m.body, env, tmp, depth + 1, loc); } catch (e) { if (e.fx) e.message = "في النمط '" + name + "': " + e.message; throw e; }
        done = true;
      }
      if (!done && env.styles && env.styles[t]) { tmp = env.styles[t].map(p => p.slice()); done = true; }
      if (!done && flag(t, tmp)) done = true;
      if (!done) {
        let keyMatched = false, firstErr = "";
        for (const kd of BYLEN) {
          if (!t.startsWith(kd.key)) continue;
          let rest = t.slice(kd.key.length); if (rest[0] === ":") rest = rest.slice(1);
          if (!rest && kd.target !== "bd") { if (!keyMatched) firstErr = "'" + kd.key + "' يحتاج قيمة"; keyMatched = true; continue; }
          try { const one = []; applyValue(kd, rest, one); tmp = one; done = true; break; }
          catch (e) { if (!e.fx) throw e; if (!keyMatched) firstErr = e.message; keyMatched = true; }
        }
        if (!done) {
          const pool = FLAGS.concat(KEYS.map(k => k.key)); const head = (/^[A-Za-z]*/.exec(t) || [""])[0];
          if (keyMatched) throw E("'" + t + "': " + firstErr + (pool.includes(head) ? "" : dym(head, pool)));
          throw E("رمز غير معروف '" + t + "' في s=" + dym(head || t, pool));
        }
      }
      try { tmp = variants(vars, tmp); } catch (e) { if (e.fx) e.message = "'" + raw + "': " + e.message; throw e; }
      for (const p of tmp) { if (p[0] === "lift") throw E("'" + raw + "': lift يعمل مع hover: فقط (hover:lift4)"); put(out, p[0], p[1]); }
    }
  }
  function expand(spec, env) {
    const pairs = [];
    try { run(spec, env || {}, pairs, 0, {}); return { pairs, err: "" }; }
    catch (e) { if (e.fx) return { pairs: [], err: e.message }; throw e; }
  }
  function finalize(tag, attrs) {
    if (!attrs.some(a => a[0][0] === "@")) return attrs;
    const find = k => attrs.findIndex(a => a[0] === k);
    const marks = attrs.filter(a => a[0][0] === "@"); attrs = attrs.filter(a => a[0][0] !== "@");
    const isBtn = tag === "button" || tag === "iconbutton";
    const split = k => { const i = k.indexOf("_"); return i < 0 ? [k, ""] : [k.slice(0, i), k.slice(i)]; };
    for (const m of marks) { const [n, s] = split(m[0]);
      if (n === "@fs") { const key = (isBtn ? "labelSize" : "size") + s; if (find(key) < 0) attrs.push([key, m[1]]); }
      else if (n === "@grad") { const key = (tag === "screen" ? "bg" : "gradient") + s; if (find(key) < 0) attrs.push([key, m[1]]); } }
    for (const m of marks) { const [n, s] = split(m[0]); if (n !== "@autofg") continue;
      let base = "";
      for (let pass = 0; pass < 2 && !base; pass++) {
        const s2 = pass === 0 ? s : "", ib = find("bg" + s2), ig = find("gradient" + s2);
        if (ib >= 0) base = JSON.parse(attrs[ib][1]);
        else if (ig >= 0) { const g = JSON.parse(attrs[ig][1]); let l = 0, e = 0; for (; e < g.length; e++) { if (g[e] === "(") l++; else if (g[e] === ")") l--; else if (g[e] === "," && l === 0) break; } base = g.slice(0, e); }
        if (!s) break;
      }
      const key = "color" + s; if (base && find(key) < 0) attrs.push([key, q("contrast(" + base + ")")]);
    }
    return attrs;
  }
  // يقرأ سطور <Styles>:  $v : قيمة   ·   name($a,$b) : رموز   ·   a, b : رموز   ·   Kind : رموز  → env
  function parseStyles(lines, env) {
    env = env || { styles: {}, macros: {}, vars: {} };
    env.styles = env.styles || {}; env.macros = env.macros || {}; env.vars = env.vars || {};
    for (const raw of lines) {
      const line = raw.replace(/\/\/.*$/, "").trim(); if (!line) continue;
      const c = line.indexOf(":"); if (c < 0) throw E("<Styles>: السطر لازم يكون  اسم : رموز  → '" + line + "'");
      const head = line.slice(0, c).trim(), tail = line.slice(c + 1).trim();
      if (head[0] === "$") { env.vars[head.slice(1)] = tail; continue; }
      const lp = head.indexOf("(");
      if (lp > 0 && head.endsWith(")")) { env.macros[head.slice(0, lp).trim()] = { params: head.slice(lp + 1, -1).split(",").map(s => s.trim().replace(/^\$/, "")).filter(Boolean), body: tail }; continue; }
      const r = expand(tail, env); if (r.err) throw E("<Styles> " + head + ": " + r.err);
      for (const nm of head.split(",").map(s => s.trim()).filter(Boolean)) env.styles[nm] = r.pairs;
    }
    return env;
  }
  return { expand, finalize, parseStyles };
})();
