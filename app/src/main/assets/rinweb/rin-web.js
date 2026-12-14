/*! RinWeb 0.1.0 — محرك Rin/indsin/piano للمتصفح (مترجم + معالج + مفسّر + محرك). بلا اعتماديات. */
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.Rin = factory();
})(typeof self !== 'undefined' ? self : this, function () {
'use strict';
/* ===== 00-assets.js ===== */
const INDSIN_RUNTIME_JS = "const IN = (() => {\n  const $ = id => document.getElementById(id);\n  const ROLES = new Set([\"primary\",\"secondary\",\"success\",\"danger\",\"warning\",\"info\",\"neutral\",\"surface\",\"background\",\"text\",\"text_muted\",\"border\"]);\n  const SP = {compact:8, normal:12, comfortable:16, spacious:24}, RAD = {sharp:0, soft:6, round:12, pill:9999};\n  const BTN_SZ = {xs:[28,10,12], small:[34,12,13], medium:[44,16,16], large:[52,20,18], xl:[60,26,20]};\n  const FS = {caption:[12,400], body:[14,400], label:[13,500], subtitle:[16,500], title:[20,600], heading:[28,700], code:[13,400]};\n  const ELEV = [[0,0,0,0],[2,1,0,.12],[4,2,0,.14],[8,4,0,.16],[16,8,1,.18],[24,12,2,.22]];\n  const ELEVN = {none:0, xs:1, sm:2, md:3, lg:4, xl:5};\n  const AL = {left:\"flex-start\", start:\"flex-start\", top:\"flex-start\", center:\"center\", middle:\"center\", right:\"flex-end\", end:\"flex-end\", bottom:\"flex-end\", stretch:\"stretch\"};\n  const JU = {start:\"flex-start\", left:\"flex-start\", top:\"flex-start\", center:\"center\", end:\"flex-end\", right:\"flex-end\", bottom:\"flex-end\",\n              space_between:\"space-between\", between:\"space-between\", space_around:\"space-around\", around:\"space-around\", space_evenly:\"space-evenly\", evenly:\"space-evenly\"};\n  const num = v => typeof v === \"number\" ? v : parseFloat(v);\n  const px = v => (typeof v === \"number\" || /^-?\\d+(\\.\\d+)?$/.test(String(v))) ? v + \"px\" : String(v);\n  const sp = v => SP[v] !== undefined ? SP[v] + \"px\" : px(v);\n  const len = v => v === \"half\" ? \"50%\" : v === \"full\" || v === \"fill\" ? \"100%\" : px(v);\n  const col = v => ROLES.has(v) ? \"var(--in-\" + v + \")\" : String(v);\n  // مواصفة تدرّج المحرّك: \"c1,c2[,angle]\" (الفواصل داخل rgb()/hsl() محترمة) وإلا لون عادي\n  const bgCss = v => { v = String(v); if (!v.includes(\",\") && !/gradient\\(/.test(v)) return col(v); if (/gradient\\(/.test(v)) return v;\n    const parts = []; let d = 0, cur = \"\"; for (const ch of v) { if (ch === \"(\") d++; if (ch === \")\") d--; if (ch === \",\" && d === 0) { parts.push(cur.trim()); cur = \"\"; } else cur += ch; } parts.push(cur.trim());\n    let ang = 180; if (parts.length > 2 && /^-?\\d+(\\.\\d+)?$/.test(parts[parts.length - 1])) ang = parseFloat(parts.pop());\n    return parts.length < 2 ? col(parts[0]) : \"linear-gradient(\" + ang + \"deg,\" + parts.map(col).join(\",\") + \")\"; };\n  const truthy = v => v === true || v === \"true\" || (v !== false && v !== \"false\" && v !== null && v !== undefined && v !== 0 && v !== \"\");\n  const kind = el => (el.className.match(/\\bin-([a-z]+)/) || [])[1] || \"\";\n  const isField = k => k === \"input\" || k === \"checkbox\" || k === \"switch\" || k === \"slider\" || k === \"radio\";\n  const setS = (el, p, v) => { el.style.setProperty(p, v); };\n  const box = (el, a, b) => { const k = kind(el); return (k === \"col\" || k === \"row\" || k === \"box\" || k === \"card\" || k === \"stack\" || k === \"scaffold\"); };\n  // ثلاثية (الجانب) لخصائص padding/margin\n  const side = (name, s) => (el, v) => setS(el, name + \"-\" + s, sp(v));\n  const sides = (name, ss) => (el, v) => ss.forEach(s => setS(el, name + \"-\" + s, sp(v)));\n\n  // ---- مكوّنات مركّبة تُبنى بالـ DOM الآمن (بلا innerHTML) ----\n  const mk = (tag, cls, txt) => { const n = document.createElement(tag); if (cls) n.className = cls; if (txt != null) n.textContent = txt; return n; };\n  function renderRating(el) {\n    const max = Math.max(1, Math.min(10, Math.trunc(Number(el.dataset.max) || 5))), val = Number(el.dataset.val) || 0;\n    el.replaceChildren(); el.setAttribute(\"role\", \"radiogroup\"); el.setAttribute(\"aria-label\", val + \" / \" + max);\n    for (let i = 1; i <= max; i++) {\n      const b = mk(\"button\", \"in-star\" + (i <= val ? \" on\" : \"\"), \"★\"); b.type = \"button\"; b.setAttribute(\"aria-label\", String(i));\n      b.addEventListener(\"click\", () => { el.dataset.val = i; renderRating(el); el.dispatchEvent(new CustomEvent(\"in-change\", {detail: i})); });\n      el.appendChild(b);\n    }\n  }\n  function renderSteps(el) {\n    let items = []; try { items = JSON.parse(el.dataset.items || \"[]\"); } catch (e) {}\n    const cur = Math.trunc(Number(el.dataset.current) || 0);\n    el.replaceChildren(); el.setAttribute(\"role\", \"list\");\n    items.forEach((t, i) => { const li = mk(\"li\", \"\", String(t)); li.dataset.state = i < cur ? \"done\" : i === cur ? \"current\" : \"todo\"; if (i === cur) li.setAttribute(\"aria-current\", \"step\"); el.appendChild(li); });\n  }\n  function renderCrumbs(el) {\n    let items = []; try { items = JSON.parse(el.dataset.items || \"[]\"); } catch (e) {}\n    el.replaceChildren(); el.setAttribute(\"aria-label\", \"breadcrumb\");\n    items.forEach((t, i) => { if (i) el.appendChild(mk(\"span\", \"sep\", \"/\")); const last = i === items.length - 1;\n      const n = last ? mk(\"span\", \"\", String(t)) : mk(\"a\", \"\", String(t)); if (last) n.setAttribute(\"aria-current\", \"page\"); else { n.href = \"#\"; n.addEventListener(\"click\", e => { e.preventDefault(); el.dispatchEvent(new CustomEvent(\"in-change\", {detail: i})); }); } el.appendChild(n); });\n  }\n  function renderPages(el) {\n    const total = Math.max(1, Math.trunc(Number(el.dataset.pages) || 1)), cur = Math.min(total, Math.max(1, Math.trunc(Number(el.dataset.page) || 1)));\n    el.replaceChildren(); el.setAttribute(\"aria-label\", \"pagination\");\n    const go = n => { n = Math.min(total, Math.max(1, n)); if (n === cur) return; el.dataset.page = n; renderPages(el); el.dispatchEvent(new CustomEvent(\"in-change\", {detail: n})); };\n    const btn = (txt, n, dis, current) => { const b = mk(\"button\", \"\", txt); b.type = \"button\"; if (dis) b.disabled = true; if (current) b.setAttribute(\"aria-current\", \"page\"); b.addEventListener(\"click\", () => go(n)); el.appendChild(b); };\n    btn(\"‹\", cur - 1, cur === 1);\n    const shown = new Set([1, total, cur - 1, cur, cur + 1]); let prev = 0;\n    for (let n = 1; n <= total; n++) { if (!shown.has(n)) continue; if (n - prev > 1) { const e = mk(\"span\", \"\", \"…\"); e.style.alignSelf = \"center\"; el.appendChild(e); } btn(String(n), n, false, n === cur); prev = n; }\n    btn(\"›\", cur + 1, cur === total);\n  }\n  const ANIM_INF = new Set([\"pulse\", \"spin\", \"float\", \"blink\"]);\n  function applyAnim(el) {\n    const d = el.dataset, name = d.anim, kids = d.stagger ? Array.from(el.children) : [el];\n    kids.forEach((t, i) => {\n      if (!name) { t.style.animation = \"\"; return; }\n      const inf = ANIM_INF.has(name), dl = (Number(d.animDelay) || 0) + (d.stagger ? i * Number(d.stagger) : 0);\n      t.style.animation = \"in-\" + name + \" \" + (d.animDur || (inf ? 1200 : 400)) + \"ms ease \" + dl + \"ms \" + (d.animRep || (inf ? \"infinite\" : \"1\")) + \" both\";\n    });\n  }\n  const TRD = {instant: 0, fast: 120, normal: 250, slow: 400, slower: 600};\n  const trans = el => { if (!el.dataset.tr) setS(el, \"transition\", \"background-color .15s ease,color .15s ease,box-shadow .15s ease,opacity .15s ease,scale .15s ease,translate .15s ease\"); };\n  const elevCss = v => { let l = typeof v === \"number\" ? v : (ELEVN[v] !== undefined ? ELEVN[v] : parseInt(v) || 0); l = Math.max(0, Math.min(5, l)); const e = ELEV[l]; return l ? \"0 \" + e[1] + \"px \" + e[0] + \"px \" + e[2] + \"px rgba(0,0,0,\" + (e[3] * 2) + \")\" : \"none\"; };\n  const cls = (el, c) => el.classList.add(c);\n  const edge = n => (el, v) => setS(el, n, px(v) + \" solid var(--in-border)\");\n  const ovf = n => (el, v) => setS(el, n, v === \"scroll\" ? \"auto\" : v);\n  // ---- نظام الثيم (تبديل فوري + حفظ) ----\n  const theme = { set(m) { const r = document.documentElement; if (m === \"dark\" || m === \"light\") r.setAttribute(\"data-theme\", m); else r.removeAttribute(\"data-theme\");\n      try { if (m === \"dark\" || m === \"light\") localStorage.setItem(\"in-theme\", m); else localStorage.removeItem(\"in-theme\"); } catch (e) {} epoch++; run(); },\n    isDark() { const a = document.documentElement.getAttribute(\"data-theme\"); return a === \"dark\" || (a !== \"light\" && window.matchMedia(\"(prefers-color-scheme: dark)\").matches); },\n    toggle() { theme.set(theme.isDark() ? \"light\" : \"dark\"); } };\n  const BP = {sm: 360, md: 600, lg: 840, xl: 1200}, SFX = /^(.+)_(sm|md|lg|xl|dark|print)$/, RANK = {sm: 1, md: 2, lg: 3, xl: 4, dark: 5, print: 6};\n  const sfxMatch = s => s === \"dark\" ? theme.isDark() : s === \"print\" ? window.matchMedia(\"print\").matches : window.innerWidth >= BP[s];\n\n  const P = {\n    text: (el, v) => { if (!isField(kind(el))) el.textContent = v == null ? \"\" : String(v); },\n    label: (el, v) => { const k = kind(el); if (isField(k)) el.setAttribute(\"aria-label\", v); else el.textContent = v == null ? \"\" : String(v); },\n    title: (el, v) => { if (el.tagName === \"DETAILS\") { let sm = el.querySelector(\":scope>summary\"); if (!sm) { sm = document.createElement(\"summary\"); sm.className = \"in-summary\"; el.prepend(sm); } sm.textContent = v == null ? \"\" : String(v); } else el.title = v; }, tooltip: (el, v) => { el.title = v; },\n    description: (el, v) => el.setAttribute(\"aria-description\", v), ariaLabel: (el, v) => el.setAttribute(\"aria-label\", v), aria_label: (el, v) => el.setAttribute(\"aria-label\", v),\n    value: (el, v) => { const k = kind(el);\n      if (k === \"progress\") { el.max = 100; el.value = num(v) || 0; }\n      else if (k === \"rating\") { el.dataset.val = num(v) || 0; renderRating(el); }\n      else if (k === \"meter\") { el.value = num(v) || 0; }\n      else if (k === \"text\") el.textContent = v;\n      else if (el.type === \"checkbox\") el.checked = truthy(v);\n      else if (String(el.value) !== String(v == null ? \"\" : v)) el.value = v == null ? \"\" : v; },\n    checked: (el, v) => { el.checked = truthy(v); },\n    placeholder: (el, v) => { el.placeholder = v; },\n    type: (el, v) => { if (el.tagName === \"INPUT\" && kind(el) === \"input\") el.type = v; },\n    src: (el, v) => { el.setAttribute(\"src\", v); }, url: (el, v) => { el.setAttribute(el.tagName === \"A\" ? \"href\" : \"src\", v); },\n    href: (el, v) => { el.setAttribute(\"href\", v); }, alt: (el, v) => { el.alt = v; }, fit: (el, v) => setS(el, \"object-fit\", v),\n    visible: (el, v) => { el.hidden = !truthy(v); },\n    open: (el, v) => { if (el.tagName === \"DETAILS\") el.open = truthy(v); else el.hidden = !truthy(v); },\n    enabled: (el, v) => { const d = !truthy(v); if (\"disabled\" in el) el.disabled = d; el.setAttribute(\"aria-disabled\", d); },\n    readonly: (el, v) => { el.readOnly = truthy(v); }, autofocus: (el, v) => { if (truthy(v)) el.autofocus = true; },\n    multiline: () => {}, rows: (el, v) => { if (el.tagName === \"TEXTAREA\") el.rows = v; },\n    name: (el, v) => { el.setAttribute(\"name\", v); }, id: () => {}, class: (el, v) => { String(v).split(/\\s+/).filter(Boolean).forEach(c => el.classList.add(c)); },\n    role: (el, v) => el.setAttribute(\"role\", v), lang: (el, v) => el.setAttribute(\"lang\", v), dir: (el, v) => el.setAttribute(\"dir\", v),\n    min: (el, v) => { el.min = v; }, max: (el, v) => { if (kind(el) === \"rating\") { el.dataset.max = num(v) || 5; renderRating(el); } else el.max = v; }, step: (el, v) => { el.step = v; },\n    icon: (el, v) => { el.dataset.icon = v; if (!el.textContent) el.setAttribute(\"aria-hidden\", \"true\"); },\n    ratio: (el, v) => setS(el, \"aspect-ratio\", String(v).replace(\":\", \"/\")),\n    aspect: (el, v) => setS(el, \"aspect-ratio\", String(v).replace(\":\", \"/\")),\n    width: (el, v) => setS(el, \"width\", len(v)), height: (el, v) => setS(el, \"height\", len(v)),\n    min_width: (el, v) => setS(el, \"min-width\", len(v)), max_width: (el, v) => setS(el, \"max-width\", len(v)),\n    min_height: (el, v) => setS(el, \"min-height\", len(v)), max_height: (el, v) => setS(el, \"max-height\", len(v)),\n    weight: (el, v) => { if (kind(el) === \"text\") setS(el, \"font-weight\", v); else setS(el, \"flex\", num(v) + \" 1 0\"); },\n    flex: (el, v) => setS(el, \"flex\", v),\n    padding: (el, v) => setS(el, \"padding\", sp(v)), padding_left: side(\"padding\", \"left\"), padding_right: side(\"padding\", \"right\"),\n    padding_top: side(\"padding\", \"top\"), padding_bottom: side(\"padding\", \"bottom\"),\n    padding_x: sides(\"padding\", [\"left\", \"right\"]), padding_y: sides(\"padding\", [\"top\", \"bottom\"]),\n    margin: (el, v) => setS(el, \"margin\", sp(v)), margin_left: side(\"margin\", \"left\"), margin_right: side(\"margin\", \"right\"),\n    margin_top: side(\"margin\", \"top\"), margin_bottom: side(\"margin\", \"bottom\"),\n    margin_x: sides(\"margin\", [\"left\", \"right\"]), margin_y: sides(\"margin\", [\"top\", \"bottom\"]),\n    gap: (el, v) => setS(el, \"gap\", sp(v)), row_gap: (el, v) => setS(el, \"row-gap\", sp(v)), column_gap: (el, v) => setS(el, \"column-gap\", sp(v)),\n    align: (el, v) => { const k = kind(el);\n      if (k === \"text\" || k === \"button\" || k === \"link\") { setS(el, \"text-align\", v === \"center\" ? \"center\" : (v === \"right\" || v === \"end\") ? \"end\" : \"start\"); return; }\n      if (k === \"row\" || k === \"header\" || k === \"topbar\" || k === \"bottombar\") { setS(el, \"justify-content\", JU[v] || v); return; }\n      if (k === \"box\" || k === \"card\") { setS(el, \"align-items\", AL[v] || v); return; }\n      setS(el, \"align-items\", AL[v] || v); },\n    valign: (el, v) => { const k = kind(el); setS(el, k === \"col\" || k === \"box\" || k === \"card\" ? \"justify-content\" : \"align-items\", (JU[v] || AL[v] || v)); },\n    justify: (el, v) => setS(el, kind(el) === \"row\" ? \"justify-content\" : \"justify-content\", JU[v] || v),\n    direction: (el, v) => { setS(el, \"flex-direction\", v === \"row\" || v === \"horizontal\" ? \"row\" : \"column\"); },\n    columns: (el, v) => { setS(el, \"display\", \"grid\"); setS(el, \"grid-template-columns\", \"repeat(\" + num(v) + \", minmax(0, 1fr))\"); },\n    wrap: (el, v) => { if (kind(el) === \"text\") setS(el, \"white-space\", truthy(v) ? \"normal\" : \"nowrap\"); else setS(el, \"flex-wrap\", truthy(v) ? \"wrap\" : \"nowrap\"); },\n    background: (el, v) => setS(el, \"background\", bgCss(v)), bg: (el, v) => setS(el, \"background\", bgCss(v)),\n    fill: (el, v) => setS(el, \"background\", bgCss(v)),\n    canvas: (el, v) => { const b = bgCss(v); el.style.background = b; document.body.style.background = b; },\n    color: (el, v) => { const k = kind(el);\n      if ((k === \"button\" || k === \"badge\" || k === \"tag\") && !el.dataset.hasBg) setS(el, \"background\", col(v)); else setS(el, \"color\", col(v)); },\n    textColor: (el, v) => setS(el, \"color\", col(v)),\n    // تخصيص الأزرار (Nasij btn): accent= يغيّر لون النغمة --bt (ومعه لون النص --bt-on تلقائياً) فتتبعه كل الحالات؛ shape= pill|circle|square\n    accent: (el, v) => { const c = col(v); setS(el, \"--bt\", c); const m = /^#([0-9a-f]{3}|[0-9a-f]{6})$/i.exec(String(v).trim());\n      let on = (String(v) === \"warning\" || String(v) === \"light\") ? \"#1a1a1a\" : \"#fff\";\n      if (m) { let h = m[1]; if (h.length === 3) h = h.replace(/./g, \"$&$&\"); const L = (0.2126 * parseInt(h.slice(0, 2), 16) + 0.7152 * parseInt(h.slice(2, 4), 16) + 0.0722 * parseInt(h.slice(4, 6), 16)) / 255; on = L > 0.6 ? \"#1a1a1a\" : \"#fff\"; }\n      setS(el, \"--bt-on\", on); if (!el.className.match(/in-t-btn\\d/)) { setS(el, \"background\", \"var(--bt)\"); setS(el, \"color\", \"var(--bt-on)\"); } },\n    shape: (el, v) => { if (v === \"pill\") setS(el, \"border-radius\", \"9999px\"); else if (v === \"square\" || v === \"sharp\") setS(el, \"border-radius\", \"0px\");\n      else if (v === \"circle\") { setS(el, \"border-radius\", \"50%\"); setS(el, \"aspect-ratio\", \"1\"); setS(el, \"padding\", \"0px\"); setS(el, \"min-width\", \"44px\"); } },\n    radius: (el, v) => setS(el, \"border-radius\", RAD[v] !== undefined ? RAD[v] + \"px\" : px(v)),\n    border: (el, v) => { setS(el, \"border\", px(v) + \" solid var(--in-border)\"); }, border_color: (el, v) => setS(el, \"border-color\", col(v)),\n    opacity: (el, v) => setS(el, \"opacity\", v),\n    elevation: (el, v) => { let l = typeof v === \"number\" ? v : (ELEVN[v] !== undefined ? ELEVN[v] : parseInt(v) || 0); l = Math.max(0, Math.min(5, l));\n      const e = ELEV[l]; setS(el, \"box-shadow\", l ? \"0 \" + e[1] + \"px \" + e[0] + \"px \" + e[2] + \"px rgba(0,0,0,\" + (e[3] * 2) + \")\" : \"none\"); },\n    shadow: (el, v) => { const n = num(v); if (n > 0) setS(el, \"box-shadow\", \"0 \" + n / 2.5 + \"px \" + n + \"px rgba(0,0,0,.47)\"); },\n    shadowColor: (el, v) => setS(el, \"--in-shadow-color\", col(v)), shadowY: () => {},\n    z: (el, v) => { setS(el, \"z-index\", v); if (!el.style.position) setS(el, \"position\", \"relative\"); },\n    size: (el, v) => { const bz = kind(el) === \"button\" && BTN_SZ[v]; if (bz) { setS(el, \"min-height\", bz[0] + \"px\"); setS(el, \"padding\", \"0 \" + bz[1] + \"px\"); setS(el, \"font-size\", bz[2] + \"px\"); return; }\n      const t = FS[v]; if (t) { setS(el, \"font-size\", t[0] + \"px\"); setS(el, \"font-weight\", t[1]); } else setS(el, \"font-size\", px(v)); },\n    bold: (el, v) => setS(el, \"font-weight\", truthy(v) ? 700 : 400), italic: (el, v) => setS(el, \"font-style\", truthy(v) ? \"italic\" : \"normal\"),\n    underline: (el, v) => setS(el, \"text-decoration\", truthy(v) ? \"underline\" : \"none\"),\n    font: (el, v) => setS(el, \"font-family\", v), family: (el, v) => setS(el, \"font-family\", v),\n    line_height: (el, v) => setS(el, \"line-height\", v), letter_spacing: (el, v) => setS(el, \"letter-spacing\", px(v)),\n    transform: (el, v) => setS(el, \"text-transform\", v === \"upper\" ? \"uppercase\" : v === \"lower\" ? \"lowercase\" : v === \"title\" ? \"capitalize\" : v),\n    max_lines: (el, v) => { setS(el, \"display\", \"-webkit-box\"); setS(el, \"-webkit-line-clamp\", v); setS(el, \"-webkit-box-orient\", \"vertical\"); setS(el, \"overflow\", \"hidden\"); },\n    variant: (el, v) => { el.dataset.variant = v; const k = kind(el);\n      if (k === \"button\") { if (v === \"outline\" || v === \"outlined\") { setS(el, \"background\", \"transparent\"); setS(el, \"color\", \"var(--in-primary)\"); setS(el, \"border\", \"1px solid var(--in-primary)\"); }\n        else if (v === \"ghost\" || v === \"text\" || v === \"link\") { setS(el, \"background\", \"transparent\"); setS(el, \"color\", \"var(--in-primary)\"); }\n        else if (v === \"gradient\") setS(el, \"background\", \"linear-gradient(135deg,var(--in-primary),var(--in-info))\"); } },\n    tone: (el, v) => { const k = kind(el); const c = \"var(--in-\" + (ROLES.has(v) ? v : \"primary\") + \")\";\n      if (k === \"progress\") setS(el, \"accent-color\", c); else if (k === \"banner\") { setS(el, \"border-inline-start\", \"4px solid \" + c); setS(el, \"background\", \"color-mix(in srgb,\" + c + \" 12%, transparent)\"); setS(el, \"padding\", \"10px 14px\"); setS(el, \"border-radius\", \"8px\"); } else if (k === \"button\" || k === \"badge\" || k === \"tag\") { if (!el.dataset.hasBg) setS(el, \"background\", c); } else setS(el, \"color\", c); },\n    gradient: (el, v) => setS(el, \"background\", bgCss(Array.isArray(v) ? v.join(\",\") : v)),\n    message: (el, v) => { el.textContent = v == null ? \"\" : String(v); }, initials: (el, v) => { el.textContent = v == null ? \"\" : String(v); el.setAttribute(\"aria-label\", v); },\n    maxlength: (el, v) => { el.maxLength = num(v); }, secure: (el, v) => { if (el.tagName === \"INPUT\") el.type = truthy(v) ? \"password\" : \"text\"; },\n    loading: (el, v) => { const l = truthy(v); el.setAttribute(\"aria-busy\", l); if (\"disabled\" in el) el.disabled = l; el.style.opacity = l ? .6 : \"\"; },\n    error: (el, v) => { const e = v != null && v !== \"\" && v !== false; el.setAttribute(\"aria-invalid\", e); el.style.borderColor = e ? \"var(--in-danger)\" : \"\"; if (typeof v === \"string\") el.title = v; },\n    cursor: (el, v) => setS(el, \"cursor\", v), overflow: (el, v) => setS(el, \"overflow\", v === \"scroll\" ? \"auto\" : v),\n    position: (el, v) => setS(el, \"position\", v), left: (el, v) => setS(el, \"left\", px(v)), top: (el, v) => setS(el, \"top\", px(v)),\n    right: (el, v) => setS(el, \"right\", px(v)), bottom: (el, v) => setS(el, \"bottom\", px(v)),\n    rotate: (el, v) => setS(el, \"rotate\", num(v) + \"deg\"), scale: (el, v) => setS(el, \"scale\", v), display: (el, v) => setS(el, \"display\", v),\n    // ---- Pro: تخطيط ----\n    col_span: (el, v) => setS(el, \"grid-column\", \"span \" + num(v)), row_span: (el, v) => setS(el, \"grid-row\", \"span \" + num(v)),\n    columns_min: (el, v) => { setS(el, \"display\", \"grid\"); setS(el, \"grid-template-columns\", \"repeat(auto-fill, minmax(min(\" + px(v) + \", 100%), 1fr))\"); },\n    align_self: (el, v) => setS(el, \"align-self\", AL[v] || v), order: (el, v) => setS(el, \"order\", v),\n    sticky: (el, v) => { if (v === false || v === \"false\") { setS(el, \"position\", \"static\"); return; } setS(el, \"position\", \"sticky\"); setS(el, \"top\", v === true || v === \"true\" ? \"0px\" : px(v)); setS(el, \"z-index\", 100); },\n    inset: (el, v) => setS(el, \"inset\", px(v)), center: (el, v) => { if (truthy(v)) { setS(el, \"margin-inline\", \"auto\"); } },\n    overflow_x: ovf(\"overflow-x\"), overflow_y: ovf(\"overflow-y\"),\n    snap: (el, v) => { setS(el, \"scroll-snap-type\", (v === true || v === \"true\" ? \"x\" : v) + \" mandatory\"); setS(el, \"overflow-\" + (v === \"y\" ? \"y\" : \"x\"), \"auto\"); cls(el, \"in-snap\"); },\n    border_top: edge(\"border-top\"), border_bottom: edge(\"border-bottom\"), border_left: edge(\"border-left\"), border_right: edge(\"border-right\"),\n    // ---- Pro: مظهر ----\n    blur: (el, v) => setS(el, \"filter\", \"blur(\" + px(v) + \")\"), filter: (el, v) => setS(el, \"filter\", v),\n    backdrop_blur: (el, v) => { setS(el, \"backdrop-filter\", \"blur(\" + px(v) + \")\"); setS(el, \"-webkit-backdrop-filter\", \"blur(\" + px(v) + \")\"); },\n    glass: (el, v) => { if (!truthy(v)) return; setS(el, \"backdrop-filter\", \"blur(16px) saturate(1.4)\"); setS(el, \"-webkit-backdrop-filter\", \"blur(16px) saturate(1.4)\");\n      setS(el, \"background\", \"color-mix(in srgb, var(--in-surface) 60%, transparent)\"); setS(el, \"border\", \"1px solid color-mix(in srgb, var(--in-border) 60%, transparent)\"); },\n    outline: (el, v) => setS(el, \"outline\", px(v) + \" solid var(--in-primary)\"), outline_color: (el, v) => setS(el, \"outline-color\", col(v)),\n    ring: (el, v) => setS(el, \"box-shadow\", \"0 0 0 \" + px(v) + \" color-mix(in srgb, var(--in-primary) 35%, transparent)\"),\n    text_gradient: (el, v) => { setS(el, \"background\", bgCss(v)); setS(el, \"-webkit-background-clip\", \"text\"); setS(el, \"background-clip\", \"text\"); setS(el, \"-webkit-text-fill-color\", \"transparent\"); setS(el, \"color\", \"transparent\"); },\n    clip: (el, v) => { setS(el, \"overflow\", \"hidden\"); setS(el, \"border-radius\", v === \"circle\" ? \"50%\" : v === \"pill\" ? \"9999px\" : px(v)); },\n    truncate: (el, v) => { if (truthy(v)) { setS(el, \"overflow\", \"hidden\"); setS(el, \"text-overflow\", \"ellipsis\"); setS(el, \"white-space\", \"nowrap\"); } },\n    nowrap: (el, v) => setS(el, \"white-space\", truthy(v) ? \"nowrap\" : \"normal\"), text_align: (el, v) => setS(el, \"text-align\", v === \"right\" ? \"end\" : v === \"left\" ? \"start\" : v),\n    select: (el, v) => setS(el, \"user-select\", truthy(v) ? \"text\" : \"none\"), pointer_events: (el, v) => setS(el, \"pointer-events\", truthy(v) ? \"auto\" : \"none\"),\n    // ---- Pro: حالات التفاعل (CSS vars + أصناف؛ بلا JS عند المرور) ----\n    hover_bg: (el, v) => { setS(el, \"--h-bg\", bgCss(v)); cls(el, \"in-hbg\"); trans(el); }, hover_color: (el, v) => { setS(el, \"--h-color\", col(v)); cls(el, \"in-hco\"); trans(el); },\n    hover_scale: (el, v) => { setS(el, \"--h-scale\", v); cls(el, \"in-hsc\"); trans(el); }, hover_opacity: (el, v) => { setS(el, \"--h-opacity\", v); cls(el, \"in-hop\"); trans(el); },\n    hover_elevation: (el, v) => { setS(el, \"--h-shadow\", elevCss(v)); cls(el, \"in-hsh\"); trans(el); }, hover_lift: (el, v) => { setS(el, \"--h-lift\", \"-\" + Math.abs(num(v)) + \"px\"); cls(el, \"in-hlf\"); trans(el); },\n    active_scale: (el, v) => { setS(el, \"--a-scale\", v); cls(el, \"in-asc\"); trans(el); },\n    focus_ring: (el, v) => { if (v !== true && v !== \"true\") setS(el, \"--fr\", col(v)); cls(el, \"in-fr\"); },\n    transition: (el, v) => { el.dataset.tr = \"1\"; const ms = TRD[v] !== undefined ? TRD[v] : num(v); setS(el, \"transition\", \"all \" + (ms || 0) + \"ms ease\"); },\n    // ---- Pro: حركة ----\n    animate: (el, v) => { el.dataset.anim = v === false || v === \"false\" || v === \"none\" ? \"\" : String(v); applyAnim(el); },\n    duration: (el, v) => { el.dataset.animDur = TRD[v] !== undefined ? TRD[v] : num(v); applyAnim(el); },\n    delay: (el, v) => { el.dataset.animDelay = num(v) || 0; applyAnim(el); }, repeat: (el, v) => { el.dataset.animRep = v === true || v === \"true\" ? \"infinite\" : String(v); applyAnim(el); },\n    stagger: (el, v) => { el.dataset.stagger = num(v) || 0; applyAnim(el); },\n    // ---- Pro: مكوّنات ----\n    selected: (el, v) => { const t = truthy(v); el.setAttribute(\"aria-selected\", t); el.classList.toggle(\"is-selected\", t); },\n    active: (el, v) => { const t = truthy(v); if (t) el.setAttribute(\"aria-current\", \"true\"); else el.removeAttribute(\"aria-current\"); el.classList.toggle(\"is-active\", t); },\n    level: (el, v) => el.setAttribute(\"aria-level\", v),\n    items: (el, v) => { if (typeof v === \"string\") v = v.split(\",\").map(x => x.trim()).filter(Boolean); el.dataset.items = JSON.stringify(v || []); const k = kind(el); if (k === \"steps\") renderSteps(el); else if (k === \"breadcrumb\") renderCrumbs(el); },\n    current: (el, v) => { if (kind(el) === \"pagination\") { el.dataset.page = num(v) || 1; renderPages(el); return; } el.dataset.current = num(v) || 0; if (kind(el) === \"steps\") renderSteps(el); },\n    total: (el, v) => { el.dataset.pages = num(v) || 1; renderPages(el); },\n    pages: (el, v) => { el.dataset.pages = num(v) || 1; renderPages(el); }, page: (el, v) => { el.dataset.page = num(v) || 1; renderPages(el); },\n    // ---- Pro 2 ----\n    tip: (el, v) => { el.dataset.tip = v == null ? \"\" : v; cls(el, \"in-tip\"); if (!el.hasAttribute(\"tabindex\") && !/^(BUTTON|A|INPUT|SELECT|TEXTAREA|SUMMARY)$/.test(el.tagName)) el.tabIndex = 0; },\n    tip_pos: (el, v) => { el.dataset.tipPos = v; },\n    hover_border: (el, v) => { setS(el, \"--h-bd\", col(v)); cls(el, \"in-hbd\"); trans(el); },\n    focus_bg: (el, v) => { setS(el, \"--f-bg\", bgCss(v)); cls(el, \"in-fbg\"); trans(el); }, focus_border: (el, v) => { setS(el, \"--f-bd\", col(v)); cls(el, \"in-fbd\"); trans(el); },\n    scrim: (el, v) => el.classList.toggle(\"in-scrim\", truthy(v)), dismissible: (el, v) => { if (truthy(v)) el.setAttribute(\"data-dismiss\", \"\"); else el.removeAttribute(\"data-dismiss\"); },\n    reveal: (el, v) => { if (v === false || v === \"false\" || v === \"none\") { el.dataset.reveal = \"\"; el.style.opacity = \"\"; return; } if (el.dataset.reveal) return; el.dataset.reveal = v === true || v === \"true\" ? \"slideUp\" : String(v); if (!REDUCED() && io) el.style.opacity = \"0\"; observe(el); },\n    scroll_progress: (el, v) => { if (!truthy(v)) return; if (!spEls.includes(el)) spEls.push(el); if (!spOn) { spOn = true; window.addEventListener(\"scroll\", spUpdate, {passive: true}); window.addEventListener(\"resize\", spUpdate); } spUpdate(); },\n    count_to: (el, v) => countTo(el, num(v) || 0), count_prefix: (el, v) => { el.dataset.cpre = v == null ? \"\" : v; }, count_suffix: (el, v) => { el.dataset.csuf = v == null ? \"\" : v; }, count_decimals: (el, v) => { el.dataset.cdec = num(v) || 0; },\n    hotkey: (el, v) => { const parts = String(v).toLowerCase().split(\"+\").map(x => x.trim()); const k = parts[parts.length - 1]; const mod = parts.includes(\"ctrl\") || parts.includes(\"mod\") || parts.includes(\"cmd\");\n      hotkeys.push({el, k, mod, shift: parts.includes(\"shift\"), alt: parts.includes(\"alt\")}); if (!el.title) el.title = String(v); },\n    route: (el, v) => { el.dataset.route = v; if (!route.els.includes(el)) route.els.push(el); route.apply(); },\n    go: (el, v) => { el.dataset.go = v; if (!route.links.includes(el)) { route.links.push(el); el.addEventListener(\"click\", e => { e.preventDefault(); route.go(el.dataset.go); }); if (el.tagName === \"A\") el.setAttribute(\"href\", \"#\" + v); if (!/^(BUTTON|A|INPUT)$/.test(el.tagName)) { el.setAttribute(\"role\", \"link\"); el.tabIndex = 0; el.style.cursor = \"pointer\"; el.addEventListener(\"keydown\", e => { if (e.key === \"Enter\") { e.preventDefault(); route.go(el.dataset.go); } }); } } route.apply(); },\n    delta: (el, v) => { if (kind(el) === \"stat\") { el.dataset.sd = v == null ? \"\" : v; renderStat(el); } },\n    data: (el, v) => { if (typeof v === \"string\") { const lb = [], vs = []; v.split(\",\").map(x => x.trim()).filter(Boolean).forEach(e => { const c = e.indexOf(\":\"); if (c < 0) { lb.push(\"\"); vs.push(Number(e)); } else { lb.push(e.slice(0, c)); vs.push(Number(e.slice(c + 1))); } }); v = vs; if (lb.some(Boolean) && !el.dataset.labels) el.dataset.labels = JSON.stringify(lb); } el.dataset.data = JSON.stringify(Array.isArray(v) ? v : []); renderChart(el); },\n    diameter: (el, v) => { setS(el, \"width\", px(v)); setS(el, \"height\", px(v)); },\n    values: (el, v) => { el.dataset.showValues = truthy(v) ? \"true\" : \"\"; if (kind(el) === \"barchart\") renderChart(el); }, labels: (el, v) => { el.dataset.labels = JSON.stringify(typeof v === \"string\" ? v.split(\",\").map(x => x.trim()) : (v || [])); if (/^(sparkline|barchart|donut)$/.test(kind(el))) renderChart(el); },\n    page_size: (el, v) => { el.dataset.ps = num(v) || 0; if (kind(el) === \"datatable\") renderTable(el); },\n    speed: (el, v) => { initMarquee(el); el.style.setProperty(\"--mq\", (num(v) || 20) + \"s\"); }\n  };\n\n\n  // ---- Pro 2: كشف عند التمرير، سحب، مسارات، رسوم، جداول ----\n  const REDUCED = () => { try { return window.matchMedia(\"(prefers-reduced-motion: reduce)\").matches; } catch (e) { return false; } };\n  const io = \"IntersectionObserver\" in window ? new IntersectionObserver(es => es.forEach(en => { if (!en.isIntersecting) return; const el = en.target; io.unobserve(el);\n    if (el.dataset.reveal) { el.style.opacity = \"\"; el.style.animation = \"in-\" + el.dataset.reveal + \" \" + (el.dataset.animDur || 500) + \"ms ease \" + (Number(el.dataset.animDelay) || 0) + \"ms 1 both\"; }\n    el.dispatchEvent(new CustomEvent(\"in-visible\")); }), {threshold: 0.15}) : null;\n  const observe = el => { if (io && !REDUCED()) io.observe(el); else { if (el.dataset.reveal) el.style.opacity = \"\"; setTimeout(() => el.dispatchEvent(new CustomEvent(\"in-visible\")), 0); } };\n  function watchSwipe(el) {\n    if (el._sw) return; el._sw = 1; let x0 = 0, y0 = 0, t0 = 0;\n    el.addEventListener(\"pointerdown\", e => { x0 = e.clientX; y0 = e.clientY; t0 = Date.now(); });\n    el.addEventListener(\"pointerup\", e => { const dx = e.clientX - x0, dy = e.clientY - y0; if (Date.now() - t0 < 700 && Math.abs(dx) > 50 && Math.abs(dy) < 40) el.dispatchEvent(new CustomEvent(dx < 0 ? \"in-swipel\" : \"in-swiper\")); });\n  }\n  const route = { els: [], links: [],\n    cur() { const h = location.hash.replace(/^#/, \"\"); return h === \"\" ? \"/\" : (h[0] === \"/\" ? h : \"/\" + h); },\n    match(pat, cur) { if (pat === \"*\") return true; const a = String(pat).split(\"/\").filter(Boolean), b = cur.split(\"/\").filter(Boolean);\n      for (let i = 0; i < a.length; i++) { if (a[i] === \"*\") return true; if (i >= b.length) return false; if (a[i][0] !== \":\" && a[i] !== b[i]) return false; } return a.length === b.length; },\n    apply() { const c = route.cur(); route.els.forEach(e => { e.hidden = !route.match(e.dataset.route, c); });\n      route.links.forEach(e => { const on = e.dataset.go === c || (e.dataset.go !== \"/\" && c.startsWith(e.dataset.go + \"/\")); if (on) e.setAttribute(\"aria-current\", \"page\"); else e.removeAttribute(\"aria-current\"); e.classList.toggle(\"is-active\", on); }); },\n    go(p) { p = String(p); location.hash = \"#\" + (p[0] === \"/\" ? p : \"/\" + p); } };\n  window.addEventListener(\"hashchange\", () => route.apply());\n  let deferredInstall = null; window.addEventListener(\"beforeinstallprompt\", e => { e.preventDefault(); deferredInstall = e; });\n  const hotkeys = []; document.addEventListener(\"keydown\", e => { for (const h of hotkeys) { if (e.key.toLowerCase() === h.k && !!(e.ctrlKey || e.metaKey) === h.mod && e.shiftKey === h.shift && e.altKey === h.alt) { if (!document.body.contains(h.el)) continue; e.preventDefault(); if (h.el.matches(\"input,textarea,select\")) h.el.focus(); else h.el.click(); return; } } });\n  document.addEventListener(\"click\", e => document.querySelectorAll(\"details.in-dropdown[open]\").forEach(d => { if (!d.contains(e.target)) d.open = false; }));\n  document.addEventListener(\"keydown\", e => { if (e.key === \"Escape\") { document.querySelectorAll(\"details.in-dropdown[open]\").forEach(d => { d.open = false; }); document.querySelectorAll(\".in-dialog[data-dismiss]:not([hidden])\").forEach(d => d.dispatchEvent(new CustomEvent(\"in-close\"))); } });\n  document.addEventListener(\"pointerdown\", e => document.querySelectorAll(\".in-dialog[data-dismiss]:not([hidden])\").forEach(d => { if (!d.contains(e.target)) d.dispatchEvent(new CustomEvent(\"in-close\")); }));\n  const spEls = []; let spOn = false;\n  const spUpdate = () => { const h = document.documentElement, max = h.scrollHeight - h.clientHeight, pct = max > 0 ? Math.min(100, Math.max(0, (window.scrollY / max) * 100)) : 0; spEls.forEach(e => { if (e.tagName === \"PROGRESS\") { e.max = 100; e.value = pct; } else setS(e, \"width\", pct + \"%\"); }); };\n  const PAL = [\"var(--in-primary)\", \"#2F7DC4\", \"#2EB872\", \"#E5A100\", \"#D14545\", \"#8E44AD\", \"#16A085\", \"#7F8C8D\"];\n  const svgNS = \"http://www.w3.org/2000/svg\", sv = (t, a) => { const n = document.createElementNS(svgNS, t); for (const k in a) n.setAttribute(k, a[k]); return n; };\n  const nums = el => { try { return JSON.parse(el.dataset.data || \"[]\").map(Number).filter(x => isFinite(x)); } catch (e) { return []; } };\n  const labs = el => { try { return JSON.parse(el.dataset.labels || \"[]\").map(String); } catch (e) { return []; } };\n  function renderChart(el) {\n    const k = kind(el), d = nums(el), lb = labs(el); el.replaceChildren(); el.setAttribute(\"role\", \"img\"); el.setAttribute(\"aria-label\", (el.dataset.alabel || k) + \": \" + d.join(\", \"));\n    if (!d.length) return;\n    if (k === \"sparkline\") { const mx = Math.max(...d), mn = Math.min(...d), r = mx - mn || 1, n = d.length;\n      const pts = d.map((y, i) => [n === 1 ? 50 : (i / (n - 1)) * 100, 28 - ((y - mn) / r) * 26]);\n      const svg = sv(\"svg\", {viewBox: \"0 0 100 30\", preserveAspectRatio: \"none\"});\n      svg.appendChild(sv(\"polygon\", {points: \"0,30 \" + pts.map(p => p.join(\",\")).join(\" \") + \" 100,30\", fill: \"var(--in-primary)\", opacity: \".15\"}));\n      svg.appendChild(sv(\"polyline\", {points: pts.map(p => p.join(\",\")).join(\" \"), fill: \"none\", stroke: \"var(--in-primary)\", \"stroke-width\": \"1.6\", \"vector-effect\": \"non-scaling-stroke\", \"stroke-linejoin\": \"round\", \"stroke-linecap\": \"round\"}));\n      el.appendChild(svg);\n    } else if (k === \"barchart\") { const mx = Math.max(...d, 0) || 1, n = d.length, W = 100, H = 50, bw = W / n;\n      const svg = sv(\"svg\", {viewBox: \"0 0 \" + W + \" \" + H, preserveAspectRatio: \"none\"});\n      d.forEach((y, i) => { const h = Math.max(0, (y / mx) * H); const r = sv(\"rect\", {x: i * bw + bw * 0.15, y: H - h, width: bw * 0.7, height: h, rx: 1.2, fill: PAL[i % PAL.length]}); const t = sv(\"title\", {}); t.textContent = (lb[i] || i + 1) + \": \" + y; r.appendChild(t); svg.appendChild(r);\n      });\n      const plot = mk(\"div\", \"bc-plot\"); plot.appendChild(svg);\n      if (el.dataset.showValues) d.forEach((y, i) => { const t = mk(\"span\", \"bc-val\", String(Math.round(y * 100) / 100)); t.style.left = ((i + 0.5) / n * 100) + \"%\"; t.style.bottom = \"calc(\" + (Math.max(0, y) / mx * 100) + \"% + 2px)\"; plot.appendChild(t); });\n      el.appendChild(plot);\n      if (lb.length) { const row = mk(\"div\", \"bc-labels\"); d.forEach((_, i) => row.appendChild(mk(\"span\", \"\", lb[i] || \"\"))); el.appendChild(row); }\n    } else if (k === \"donut\") { const tot = d.reduce((a, b) => a + Math.max(0, b), 0) || 1; let acc = 0, stops = [];\n      d.forEach((y, i) => { const a = acc / tot * 100; acc += Math.max(0, y); stops.push(PAL[i % PAL.length] + \" \" + a + \"% \" + (acc / tot * 100) + \"%\"); });\n      el.style.background = \"conic-gradient(\" + stops.join(\",\") + \")\";\n      if (lb.length) { const lg = mk(\"div\", \"in-legend\"); lb.forEach((t, i) => { const s = mk(\"span\", \"\"); const sw = mk(\"i\", \"\"); sw.style.background = PAL[i % PAL.length]; s.append(sw, t + \" \" + Math.round((d[i] || 0) / tot * 100) + \"%\"); lg.appendChild(s); }); el.appendChild(lg); el.style.height = \"auto\"; el.style.borderRadius = \"0\"; el.style.background = \"\"; const hole = mk(\"div\", \"in-donut\"); hole.style.background = \"conic-gradient(\" + stops.join(\",\") + \")\"; el.prepend(hole); }\n    }\n  }\n  function renderStat(el) { const d = el.dataset; el.replaceChildren(); el.appendChild(mk(\"div\", \"sl\", d.sl || \"\")); el.appendChild(mk(\"div\", \"sv\", d.sv == null ? \"\" : d.sv));\n    if (d.sd) { const t = /^\\s*-/.test(d.sd) || d.sdTrend === \"down\" ? \"down\" : \"up\"; el.appendChild(mk(\"div\", \"sd \" + t, (t === \"up\" && !/^\\s*[+↑]/.test(d.sd) ? \"↑ \" : t === \"down\" && !/^\\s*[-↓]/.test(d.sd) ? \"↓ \" : \"\") + d.sd)); } }\n  function renderRing(el) { const v = Math.max(0, Math.min(100, Number(el.dataset.rv) || 0)); el.style.setProperty(\"--p\", v); el.replaceChildren(mk(\"span\", \"\", el.dataset.rl != null ? el.dataset.rl : Math.round(v) + \"%\")); el.setAttribute(\"role\", \"progressbar\"); el.setAttribute(\"aria-valuenow\", Math.round(v)); }\n  function renderTable(el) {\n    const t = el._t || (el._t = {sort: -1, dir: 1, page: 0});\n    const cols = (() => { try { return JSON.parse(el.dataset.cols || \"[]\"); } catch (e) { return []; } })(), rows0 = (() => { try { return JSON.parse(el.dataset.rows || \"[]\"); } catch (e) { return []; } })();\n    const q = (el.dataset.q || \"\").toLowerCase(), ps = Math.trunc(Number(el.dataset.ps) || 0);\n    let rows = rows0.filter(r => !q || r.some(c => String(c).toLowerCase().includes(q)));\n    if (t.sort >= 0) rows = rows.slice().sort((a, b) => { const x = a[t.sort], y = b[t.sort], nx = typeof x === \"number\" && typeof y === \"number\"; return (nx ? x - y : String(x).localeCompare(String(y), undefined, {numeric: true})) * t.dir; });\n    const pages = ps ? Math.max(1, Math.ceil(rows.length / ps)) : 1; if (t.page >= pages) t.page = pages - 1;\n    const shown = ps ? rows.slice(t.page * ps, t.page * ps + ps) : rows;\n    el.replaceChildren(); const tb = mk(\"table\"), th = mk(\"thead\"), hr = mk(\"tr\");\n    cols.forEach((c, i) => { const h = mk(\"th\", \"\", String(c)); h.scope = \"col\"; if (t.sort === i) h.setAttribute(\"aria-sort\", t.dir > 0 ? \"ascending\" : \"descending\"); h.tabIndex = 0;\n      const go = () => { if (t.sort === i) t.dir = -t.dir; else { t.sort = i; t.dir = 1; } renderTable(el); }; h.addEventListener(\"click\", go); h.addEventListener(\"keydown\", e => { if (e.key === \"Enter\" || e.key === \" \") { e.preventDefault(); go(); } }); hr.appendChild(h); });\n    th.appendChild(hr); tb.appendChild(th); const body = mk(\"tbody\"); shown.forEach(r => { const tr = mk(\"tr\"); cols.forEach((_, i) => tr.appendChild(mk(\"td\", \"\", r[i] == null ? \"\" : String(r[i])))); body.appendChild(tr); }); tb.appendChild(body); el.appendChild(tb);\n    if (!shown.length) el.appendChild(mk(\"div\", \"dt-empty\", el.dataset.empty || \"—\"));\n    if (ps) { const f = mk(\"div\", \"dt-foot\"), info = mk(\"span\", \"\", rows.length ? (t.page * ps + 1) + \"–\" + Math.min(rows.length, t.page * ps + ps) + \" / \" + rows.length : \"0\"), nav = mk(\"span\");\n      const pb = mk(\"button\", \"\", \"‹\"), nb = mk(\"button\", \"\", \"›\"); pb.type = nb.type = \"button\"; pb.disabled = t.page === 0; nb.disabled = t.page >= pages - 1; pb.setAttribute(\"aria-label\", \"prev\"); nb.setAttribute(\"aria-label\", \"next\");\n      pb.addEventListener(\"click\", () => { t.page--; renderTable(el); }); nb.addEventListener(\"click\", () => { t.page++; renderTable(el); }); nav.append(pb, nb); f.append(info, nav); el.appendChild(f); }\n  }\n  function initDropdown(el) { if (el._dd) return; el._dd = 1; const pn = mk(\"div\", \"in-dd-panel\"); Array.from(el.children).forEach(c => { if (c.tagName !== \"SUMMARY\") pn.appendChild(c); }); el.appendChild(pn); }\n  function initMarquee(el) { if (el._mq) return; el._mq = 1; const tr = mk(\"div\", \"in-marquee-track\"); while (el.firstChild) tr.appendChild(el.firstChild); const cl = tr.cloneNode(true); cl.setAttribute(\"aria-hidden\", \"true\"); el.append(tr, cl); }\n  const fmtN = (n, d) => new Intl.NumberFormat(undefined, {minimumFractionDigits: d, maximumFractionDigits: d}).format(n);\n  function countTo(el, to) {\n    const d = el.dataset, from = Number(d.cur) || 0, dur = Number(d.animDur) || 800;\n    const set = n => { el.textContent = (d.cpre || \"\") + fmtN(n, Math.max(0, Math.trunc(Number(d.cdec) || 0))) + (d.csuf || \"\"); };\n    if (REDUCED() || from === to) { d.cur = to; set(to); return; }\n    cancelAnimationFrame(el._cf); const t0 = performance.now();\n    const step = now => { const k = Math.min(1, (now - t0) / dur), e = 1 - Math.pow(1 - k, 3); const n = from + (to - from) * e; d.cur = n; set(n); if (k < 1) el._cf = requestAnimationFrame(step); else { d.cur = to; set(to); } };\n    el._cf = requestAnimationFrame(step);\n  }\n  const FALLBACK = (el, key, v) => { el.dataset[\"in\" + key.replace(/(^|_)(\\w)/g, (m, a, b) => b.toUpperCase())] = v; };\n\n  // ---- Pro 2: خصائص تتشارك أسماءها مع قديمة → تُوجَّه حسب نوع العنصر ----\n  const wrapK = (name, kn, fn) => { const o = P[name]; P[name] = (el, v) => kind(el) === kn ? fn(el, v) : (o || ((e, x) => FALLBACK(e, name, x)))(el, v); };\n  wrapK(\"label\", \"stat\", (el, v) => { el.dataset.sl = v == null ? \"\" : v; renderStat(el); });\n  wrapK(\"value\", \"stat\", (el, v) => { el.dataset.sv = v == null ? \"\" : v; renderStat(el); });\n  wrapK(\"value\", \"progressring\", (el, v) => { el.dataset.rv = num(v) || 0; renderRing(el); });\n  wrapK(\"label\", \"progressring\", (el, v) => { el.dataset.rl = v == null ? \"\" : v; renderRing(el); });\n  wrapK(\"columns\", \"datatable\", (el, v) => { el.dataset.cols = JSON.stringify(typeof v === \"string\" ? v.split(\",\").map(x => x.trim()) : (v || [])); renderTable(el); });\n  wrapK(\"rows\", \"datatable\", (el, v) => { el.dataset.rows = JSON.stringify(v || []); renderTable(el); });\n  wrapK(\"filter\", \"datatable\", (el, v) => { el.dataset.q = v == null ? \"\" : String(v); if (el._t) el._t.page = 0; renderTable(el); });\n  wrapK(\"title\", \"dropdown\", (el, v) => { let sm = el.querySelector(\":scope>summary\"); if (!sm) { sm = mk(\"summary\", \"\"); el.prepend(sm); } sm.textContent = v == null ? \"\" : String(v); });\n  const _open = P.open; P.open = (el, v) => { _open(el, v); if (kind(el) === \"dialog\" && truthy(v)) { if (!el.hasAttribute(\"tabindex\")) el.tabIndex = -1; setTimeout(() => { try { el.focus({preventScroll: true}); } catch (e) {} }, 0); } };\n\n  function state(init) {\n    const raw = Object.assign({}, init); let queued = false;\n    const flush = () => { queued = false; run(); };\n    const px_ = new Proxy(raw, {\n      get: (t, k) => t[k],\n      set: (t, k, v) => { if (!Object.is(t[k], v)) { t[k] = v; if (!queued) { queued = true; queueMicrotask(flush); } } return true; }\n    });\n    kick = () => { if (!queued) { queued = true; queueMicrotask(flush); } };\n    state.proxy = px_; state.raw = raw; return px_;\n  }\n  function actions(S) {\n    const num0 = v => Number(v) || 0;\n    const flag = val => c => { S[c] = val; };\n    return {\n      increment: (c, n = 1) => { S[c] = num0(S[c]) + num0(n); }, decrement: (c, n = 1) => { S[c] = num0(S[c]) - num0(n); },\n      toggle: c => { S[c] = !truthy(S[c]); }, set: (c, v) => { S[c] = v; }, seek: (c, v) => { S[c] = num0(v); }, scrollTo: (c, v) => { S[c] = num0(v); },\n      show: flag(true), hide: flag(false), enable: flag(true), disable: flag(false), select: flag(true), unselect: flag(false),\n      focus: flag(true), blur: flag(false), reset: (c, d) => { S[c] = d !== undefined ? d : (typeof S[c] === \"number\" ? 0 : \"\"); },\n      submit: c => { S[c + \"_submitted\"] = true; }, multiply: (c, n = 2) => { S[c] = num0(S[c]) * num0(n); }, negate: c => { S[c] = -num0(S[c]); },\n      swap: (a, b) => { const t = S[a]; S[a] = S[b]; S[b] = t; }, copy: (d, s) => { S[d] = S[s]; },\n      cycle: (c, ...vs) => { const i = vs.findIndex(v => String(v) === String(S[c])); S[c] = vs[(i + 1) % vs.length]; },\n      clamp: (c, lo, hi) => { if (lo > hi) [lo, hi] = [hi, lo]; S[c] = Math.min(hi, Math.max(lo, num0(S[c]))); },\n      append: (c, t) => { S[c] = String(S[c] == null ? \"\" : S[c]) + t; }, backspace: c => { S[c] = Array.from(String(S[c] || \"\")).slice(0, -1).join(\"\"); },\n      toast: (m, ms = 2600) => { let h = document.getElementById(\"in-toasts\"); if (!h) { h = mk(\"div\", \"in-toasts\"); h.id = \"in-toasts\"; h.setAttribute(\"role\", \"status\"); h.setAttribute(\"aria-live\", \"polite\"); document.body.appendChild(h); }\n        const t = mk(\"div\", \"in-toast\", m == null ? \"\" : String(m)); h.appendChild(t); setTimeout(() => t.remove(), Math.max(300, num0(ms))); },\n      copyText: t => { try { navigator.clipboard.writeText(String(t == null ? \"\" : t)).catch(() => {}); } catch (e) {} },\n      openUrl: (u, t = \"_blank\") => { window.open(String(u), t, \"noopener\"); }, scrollTop: () => { window.scrollTo({top: 0, behavior: \"smooth\"}); },\n      share: (t, x, u) => { if (navigator.share) navigator.share({title: t, text: x, url: u}).catch(() => {}); else if (u) navigator.clipboard && navigator.clipboard.writeText(String(u)).catch(() => {}); },\n      setTheme: m => theme.set(m), toggleTheme: () => theme.toggle(),\n      navigate: p => route.go(p), back: () => history.back(),\n      downloadText: (name, text, mime) => { const a = document.createElement(\"a\"), u = URL.createObjectURL(new Blob([text == null ? \"\" : String(text)], {type: mime || \"text/plain;charset=utf-8\"})); a.href = u; a.download = String(name || \"download.txt\"); document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(u), 1000); },\n      installApp: () => { if (deferredInstall) { deferredInstall.prompt(); deferredInstall = null; } },\n      seq: () => {}\n    };\n  }\n  const natives = {\n    len: v => v == null ? 0 : v.length !== undefined ? v.length : Object.keys(v).length, str: v => v == null ? \"\" : String(v), num: v => Number(v), int: v => Math.trunc(Number(v)),\n    upper: v => String(v).toUpperCase(), lower: v => String(v).toLowerCase(), trim: v => String(v).trim(),\n    round: (v, d = 0) => { const m = Math.pow(10, d); return Math.round(v * m) / m; }, floor: Math.floor, ceil: Math.ceil, abs: Math.abs,\n    min: (...a) => Math.min(...a.flat()), max: (...a) => Math.max(...a.flat()), sum: a => a.reduce((x, y) => x + y, 0),\n    sqrt: Math.sqrt, pow: Math.pow, sin: Math.sin, cos: Math.cos, tan: Math.tan, random: () => Math.random(),\n    contains: (h, n) => h != null && h.includes(n), join: (a, s = \"\") => a.join(s), split: (s, d = \"\") => String(s).split(d),\n    keys: o => Object.keys(o), values: o => Object.values(o), range: (a, b, s = 1) => { if (b === undefined) { b = a; a = 0; } const r = []; for (let i = a; s > 0 ? i < b : i > b; i += s) r.push(i); return r; },\n    push: (a, v) => { a.push(v); return a; }, reverse: a => a.slice().reverse(), now: () => Date.now(), time: () => Date.now() / 1000,\n    startsWith: (s, p) => String(s).startsWith(p), endsWith: (s, p) => String(s).endsWith(p), replace: (s, a, b) => String(s).split(a).join(b),\n    isNil: v => v == null, typeof: v => v === null ? \"nil\" : Array.isArray(v) ? \"array\" : typeof v, clamp: (v, lo, hi) => Math.min(hi, Math.max(lo, v)),\n    print: (...a) => console.log(...a),\n    substr: (s, st, n) => { const a = Array.from(String(s)); return (n === undefined ? a.slice(st) : a.slice(st, st + n)).join(\"\"); },\n    indexOf: (s, x) => String(s).indexOf(x), repeat: (s, n) => String(s).repeat(Math.max(0, n)),\n    capitalize: s => { s = String(s); return s.charAt(0).toUpperCase() + s.slice(1); },\n    removeAt: (a, i) => { if (Array.isArray(a) && i >= 0 && i < a.length) a.splice(i, 1); return a; },\n    iter: v => typeof v === \"number\" ? Array.from({length: v}, (_, i) => i) : typeof v === \"string\" ? Array.from(v) : Array.isArray(v) ? v : Object.keys(v || {}),\n    copyOf: (a, b) => a !== b && JSON.stringify(a) === JSON.stringify(b),\n    method: (o, m, ...a) => { if (o == null) throw new TypeError(\"nil.\" + m + \"()\"); const f = o[m]; if (typeof f === \"function\") return f.apply(o, a);\n      const alias = {append: \"push\", length: \"length\", upper: \"toUpperCase\", lower: \"toLowerCase\", trim: \"trim\", has: \"includes\", contains: \"includes\"}[m];\n      if (alias && typeof o[alias] === \"function\") return o[alias](...a); throw new TypeError(\"method \" + m + \" is not available on this value\"); }\n  };\n\n  // نقل دوال indsin.* النقية (نماذج وألوان) من rin_indsin_rinlib.h / rin_indsin_validate.h\n  const looksEmail = s => { const at = s.indexOf(\"@\"); if (at <= 0 || s.indexOf(\"@\", at + 1) >= 0 || /[\\x00-\\x20]/.test(s)) return false; const d = s.indexOf(\".\", at + 1); return d > at + 1 && d + 1 < s.length && !s.endsWith(\".\"); };\n  const looksPhone = s => { let n = 0; for (let i = 0; i < s.length; i++) { const c = s[i]; if (c >= \"0\" && c <= \"9\") n++; else if (!(c === \" \" || c === \"-\" || c === \"(\" || c === \")\" || (c === \"+\" && i === 0))) return false; } return n >= 7 && n <= 15; };\n  const looksUrl = s => /^https?:\\/\\/\\S{3,}$/.test(s);\n  const looksNumber = s => /^[+-]?(\\d+\\.?\\d*|\\.\\d+)$/.test(s);\n  const looksDate = s => { if (!/^\\d{4}-\\d{2}-\\d{2}$/.test(s)) return false; const [y, m, d] = s.split(\"-\").map(Number); const dm = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]; if (m < 1 || m > 12 || d < 1) return false; return d <= dm[m - 1] + (m === 2 && ((y % 4 === 0 && y % 100 !== 0) || y % 400 === 0) ? 1 : 0); };\n  const looksTime = s => { if (!/^\\d{2}:\\d{2}(:\\d{2})?$/.test(s)) return false; const [h, m, x] = s.split(\":\").map(Number); return h < 24 && m < 60 && (x || 0) < 60; };\n  const pwScore = s => { s = String(s == null ? \"\" : s); if (!s) return 0; const lo = /[a-z]/.test(s), up = /[A-Z]/.test(s), dg = /[0-9]/.test(s), sy = /[^a-zA-Z0-9]/.test(s);\n    const cl = lo + up + dg + sy; let pts = (s.length >= 8) + (s.length >= 12) + (cl >= 2) + (cl >= 3) + (cl >= 4); if (s.length < 6) pts = Math.min(pts, 1); return Math.min(4, pts); };\n  const hexRgb = h => { h = String(h).replace(\"#\", \"\"); if (h.length === 3) h = h.split(\"\").map(c => c + c).join(\"\"); return [0, 2, 4].map(i => parseInt(h.substr(i, 2), 16) || 0); };\n  const lum = c => { const f = v => { v /= 255; return v <= .03928 ? v / 12.92 : Math.pow((v + .055) / 1.055, 2.4); }; return .2126 * f(c[0]) + .7152 * f(c[1]) + .0722 * f(c[2]); };\n  const indsin = {\n    isEmail: looksEmail, isPhone: looksPhone, isUrl: looksUrl, isNumber: looksNumber, passwordScore: pwScore,\n    passwordLabel: s => s ? [\"weak\", \"weak\", \"fair\", \"good\", \"strong\"][pwScore(s)] : \"empty\",\n    passwordTone: s => [\"danger\", \"danger\", \"warning\", \"info\", \"success\"][pwScore(s)],\n    maskEmail: e => { e = String(e); const at = e.indexOf(\"@\"); return at < 2 ? e : e[0] + \"*\".repeat(at - 1) + e.slice(at); },\n    initials: n => String(n).split(/\\s+/).filter(Boolean).slice(0, 3).map(w => Array.from(w)[0].toUpperCase()).join(\"\"),\n    slug: n => String(n).toLowerCase().replace(/[^a-z0-9\\u0080-\\uffff]+/g, \"-\").replace(/^-|-$/g, \"\"),\n    fieldError: (k, v, lo, hi) => { v = String(v == null ? \"\" : v);\n      if (k === \"required\") return v ? \"\" : \"Required\"; if (!v) return \"\"; if (k === \"password\") return v.length >= 6 ? \"\" : \"At least 6 characters\";\n      if (k === \"email\") return looksEmail(v) ? \"\" : \"Enter a valid email\"; if (k === \"phone\" || k === \"tel\") return looksPhone(v) ? \"\" : \"Enter a valid phone number\";\n      if (k === \"url\") return looksUrl(v) ? \"\" : \"Enter a valid URL\"; if (k === \"date\") return looksDate(v) ? \"\" : \"Enter a valid date (YYYY-MM-DD)\";\n      if (k === \"time\") return looksTime(v) ? \"\" : \"Enter a valid time (HH:MM)\";\n      if (k === \"number\") { if (!looksNumber(v)) return \"Enter a valid number\"; const n = Number(v); if (typeof lo === \"number\" && n < lo) return \"Must be at least \" + Math.trunc(lo); if (typeof hi === \"number\" && n > hi) return \"Must be at most \" + Math.trunc(hi); }\n      return \"\"; },\n    themeColor: r => \"var(--in-\" + r + \")\", onColor: c => lum(hexRgb(c)) > .179 ? \"#000000\" : \"#ffffff\", isLight: c => lum(hexRgb(c)) > .179\n  };\n\n\n  // ======================================================================================================\n  // حاويات الويب: container.storage (تخزين محلي دائم) و container.api (جلب في الخلفية + تحديث جزئي)\n  //   • كل حاوية كائن تفاعلي عميق (Proxy): أي كتابة على حقل — حتى push داخل مصفوفة — تجدول إعادة تقييم الخصائص،\n  //     و run() يكتب في الـ DOM فقط الخصائص التي تغيّرت قيمتها فعلاً ⇒ يتحدّث الجزء المرتبط بالحقل وحده.\n  //   • كل ما يلمس المتصفح (localStorage/fetch) محاط بـ try/catch: وضع التصفح الخاص أو امتلاء الحصّة لا يكسران الصفحة.\n  // ======================================================================================================\n  let kick = () => {};\n  const CT = {};   // سجل الحاويات: الاسم → الكائن التفاعلي (container.get/set وربط الحقول يستعملانه)\n  const hasOwn = (o, k) => Object.prototype.hasOwnProperty.call(o, k);\n  const clone = v => v === undefined ? undefined : JSON.parse(JSON.stringify(v));\n  const DUR = {ms: 1, s: 1000, m: 60000, h: 3600000, d: 86400000, w: 604800000};\n  // المدد في Rin أرقام بالميلي ثانية (30s ⇒ 30000)؛ ونقبل نصاً مثل \"1h30m\" أيضاً\n  const dur = v => { if (v == null || v === false) return 0; if (typeof v === \"number\") return v > 0 ? v : 0;\n    let t = 0, ok = false; String(v).replace(/(\\d+(?:\\.\\d+)?)(ms|s|m|h|d|w)/g, (_, n, u) => { t += Number(n) * DUR[u]; ok = true; return \"\"; }); return ok ? t : (Number(v) > 0 ? Number(v) : 0); };\n  const sameType = (d, v) => d === null || d === undefined || v === null || (Array.isArray(d) === Array.isArray(v) && typeof d === typeof v);\n  const webStore = area => { try { const s = window[area], k = \"__in_probe__\"; s.setItem(k, \"1\"); s.removeItem(k); return s; } catch (e) { return null; } };\n\n  // يبني كائناً تفاعلياً فوق raw: القراءة تعيد أبناء مُغلَّفين، والكتابة تستدعي onChange. الحقول غير المعرَّفة مرفوضة بتحذير.\n  function makeContainer(name, raw, methods, onChange) {\n    const cache = new WeakMap(), raws = new WeakMap();\n    const unwrap = v => (v !== null && typeof v === \"object\" && raws.get(v)) || v;\n    const wrap = v => { if (v === null || typeof v !== \"object\") return v; if (cache.has(v)) return cache.get(v);\n      const p = new Proxy(v, deep); cache.set(v, p); raws.set(p, v); return p; };\n    const deep = {\n      get: (t, k, r) => { const v = Reflect.get(t, k, r); return typeof k === \"symbol\" || typeof v === \"function\" ? v : wrap(v); },\n      set: (t, k, v) => { const u = unwrap(v); if (!Object.is(t[k], u)) { t[k] = u; onChange(); } return true; },\n      deleteProperty: (t, k) => { if (k in t) { delete t[k]; onChange(); } return true; }\n    };\n    const top = new Proxy(raw, {\n      get: (t, k) => hasOwn(t, k) ? wrap(t[k]) : (typeof k === \"string\" && hasOwn(methods, k) ? methods[k] : undefined),\n      set: (t, k, v) => { if (!hasOwn(t, k)) { console.warn(\"[indsin] \" + name + \".\" + String(k) + \" غير معرَّف: أضف let \" + String(k) + \" داخل الحاوية\"); return true; }\n        const u = unwrap(v); if (!Object.is(t[k], u)) { t[k] = u; onChange(); } return true; },\n      has: (t, k) => hasOwn(t, k) || hasOwn(methods, k),\n      ownKeys: t => Reflect.ownKeys(t),\n      getOwnPropertyDescriptor: (t, k) => Object.getOwnPropertyDescriptor(t, k)\n    });\n    CT[name] = top; return top;\n  }\n\n  // ---------------------------------------------------------------- container.storage\n  //   store: \"local\" (الافتراضي، يبقى بعد إغلاق المتصفح) | \"session\" (حتى إغلاق التبويب) | \"memory\"\n  //   storeKey: مفتاح التخزين (الافتراضي اسم الحاوية) · version: تغييره يُسقط البيانات القديمة (هجرة) · ttl: عمرها بالميلي ثانية\n  //   sync: مزامنة التبويبات (حدث storage) — الافتراضي true\n  function storage(name, fields, cfg) {\n    cfg = cfg || {};\n    const area = cfg.store === \"session\" ? \"sessionStorage\" : cfg.store === \"memory\" ? null : \"localStorage\";\n    const st = area ? webStore(area) : null;\n    const key = \"rin:\" + (cfg.storeKey || name), ver = cfg.version != null ? cfg.version : 1, ttl = dur(cfg.ttl);\n    const defaults = clone(fields), raw = clone(fields);\n    const info = {key, area: st ? area : \"memory\", restored: false, expired: false, error: area && !st ? \"storage unavailable\" : null, savedAt: 0};\n    const read = () => { if (!st) return null; try { const s = st.getItem(key); return s ? JSON.parse(s) : null; } catch (e) { info.error = String(e); return null; } };\n    const apply = rec => {\n      if (!rec || typeof rec !== \"object\" || rec.v !== ver || !rec.d || typeof rec.d !== \"object\") return false;\n      if (ttl && Date.now() - (rec.t || 0) > ttl) { info.expired = true; return false; }\n      for (const k of Object.keys(defaults)) if (hasOwn(rec.d, k) && sameType(defaults[k], rec.d[k])) raw[k] = rec.d[k];\n      info.savedAt = rec.t || 0; return true;\n    };\n    const save = () => { if (!st) return; try { const t = Date.now(); st.setItem(key, JSON.stringify({v: ver, t, d: raw})); info.savedAt = t; info.error = null; }\n      catch (e) { info.error = String((e && e.name) || e); console.warn(\"[indsin] تعذّر حفظ \" + name + \":\", e); } };\n    const rec0 = read();\n    if (rec0) { info.restored = apply(rec0); if (!info.restored && st) { try { st.removeItem(key); } catch (e) {} } }   // إصدار/صلاحية قديمة ⇒ تُحذف\n    let q = false;\n    const changed = () => { kick(); if (!q) { q = true; queueMicrotask(() => { q = false; save(); }); } };   // كتابات متتالية ⇒ حفظ واحد\n    const methods = {\n      reset: k => { if (k === undefined) { for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]); } else if (hasOwn(defaults, k)) raw[k] = clone(defaults[k]); changed(); },\n      clear: () => { for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]); if (st) { try { st.removeItem(key); } catch (e) {} } info.restored = false; kick(); },\n      save, has: k => hasOwn(raw, k), info: () => clone(info), keys: () => Object.keys(raw)\n    };\n    const obj = makeContainer(name, raw, methods, changed);\n    if (st && area === \"localStorage\" && cfg.sync !== false) window.addEventListener(\"storage\", e => {\n      if (e.storageArea !== st || (e.key !== key && e.key !== null)) return;\n      let rec = null; try { rec = e.newValue ? JSON.parse(e.newValue) : null; } catch (x) {}\n      if (!(rec && apply(rec))) for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]);   // التبويب الآخر مسح البيانات ⇒ نعود للافتراضي\n      kick();\n    });\n    return obj;\n  }\n\n  // ---------------------------------------------------------------- container.api\n  //   الحقول التفاعلية: data · status · error · updated · loading (+ أي let إضافي)\n  //   الإعداد: baseUrl · path (يُجلب تلقائياً) · method · headers · token · query · timeout · retry · backoff · cache · every (دوري)\n  //            debounce · autoload · persist (آخر data تبقى في localStorage فتظهر فوراً قبل وصول الجديد) · pauseHidden · pick (\"a.b\") · body\n  //   الدوال: get/post/put/patch/delete(path, …, opts) · request · refresh · abort · start · stop · reset · info\n  function api(name, fields, cfg) {\n    cfg = Object.assign({}, cfg);\n    const raw = Object.assign({data: null, status: 0, error: null, updated: 0, loading: false}, clone(fields));\n    const defaults = clone(raw), pkey = \"rin:api:\" + name, st = cfg.persist ? webStore(\"localStorage\") : null;\n    if (st) { try { const r = JSON.parse(st.getItem(pkey) || \"null\"); if (r && typeof r === \"object\" && hasOwn(r, \"data\")) { raw.data = r.data; raw.updated = r.updated || 0; } } catch (e) {} }\n    const memo = new Map(), stats = {calls: 0, failed: 0, cached: 0, aborted: 0};\n    let getCtl = null, seq = 0, lastReq = null, debT = 0, debRes = null, pollT = 0, polling = false, lastRun = 0;\n    const sleep = ms => new Promise(r => setTimeout(r, ms));\n    const pickPath = (j, p) => { if (!p) return j; for (const k of String(p).split(\".\")) { if (j == null) return undefined; j = j[k]; } return j; };\n\n    // يضع نتيجة ناجحة في data: replace (الافتراضي) · append/prepend يدمجان المصفوفة الواردة مع الحالية (تحميل تدريجي/بث)\n    //   dedupe=\"id\": لا تتكرر العناصر ذات نفس قيمة الحقل · maxItems=N: يُقصّ الناتج إلى N عنصراً (append يُبقي الأحدث، prepend يُبقي الأول)\n    function applyData(val, mode, o) {\n      o = o || {};\n      if (mode !== \"replace\") {\n        const cur = Array.isArray(raw.data) ? raw.data : [], inc = Array.isArray(val) ? val : (val == null ? [] : [val]), idk = o.dedupe || cfg.dedupe;\n        const fresh = idk ? inc.filter(x => !cur.some(y => y && x && y[idk] === x[idk])) : inc;\n        let merged = mode === \"prepend\" ? fresh.concat(cur) : cur.concat(fresh);\n        const mx = Number(o.maxItems != null ? o.maxItems : cfg.maxItems) || 0;\n        if (mx > 0 && merged.length > mx) merged = mode === \"prepend\" ? merged.slice(0, mx) : merged.slice(merged.length - mx);\n        val = merged;\n      }\n      raw.data = val; raw.error = null; raw.updated = Date.now();\n      if (st) { try { st.setItem(pkey, JSON.stringify({data: raw.data, updated: raw.updated})); } catch (x) {} }\n    }\n\n    function buildUrl(path, o) {\n      let p = String(path == null ? (cfg.path == null ? \"\" : cfg.path) : path);\n      const params = o.params || {};\n      p = p.replace(/:([A-Za-z_]\\w*)/g, (m, k) => { if (!hasOwn(params, k)) throw new Error(\"المعامل :\" + k + \" غير مملوء في params\"); return encodeURIComponent(params[k]); });\n      const base = cfg.baseUrl == null ? \"\" : String(cfg.baseUrl).replace(/\\/+$/, \"\");\n      const full = /^https?:\\/\\//i.test(p) ? p : (base ? base + \"/\" + p.replace(/^\\/+/, \"\") : p);\n      const u = new URL(full, location.href);\n      if (u.protocol !== \"http:\" && u.protocol !== \"https:\") throw new Error(\"يُسمح بروابط http/https فقط\");\n      const q = Object.assign({}, cfg.query, o.query);\n      for (const k of Object.keys(q)) { const v = q[k]; if (v == null) continue; if (Array.isArray(v)) v.forEach(x => u.searchParams.append(k, String(x))); else u.searchParams.set(k, String(v)); }\n      return u.href;\n    }\n\n    async function run(method, path, body, o) {\n      o = o || {}; method = String(method || \"GET\").toUpperCase();\n      const latest = o.latest !== undefined ? !!o.latest : method === \"GET\", mySeq = latest ? ++seq : seq;\n      const cb = typeof o.then === \"function\" ? o.then : (typeof cfg.then === \"function\" ? cfg.then : null);\n      stats.calls++; lastRun = Date.now();\n      let u; try { u = buildUrl(path, o); } catch (e) { return finish(null, String(e.message || e), null, null, 0); }\n      const ttlC = method === \"GET\" ? dur(o.cache != null ? o.cache : cfg.cache) : 0, hit = ttlC ? memo.get(u) : null;\n      if (hit && Date.now() - hit.t < ttlC) { stats.cached++; return finish(hit.r, null, hit.json, hit.text, hit.r.status, true); }\n      if (latest && getCtl) getCtl.abort();\n      raw.loading = true; kick();\n      const headers = Object.assign({Accept: \"application/json\"}, cfg.headers, o.headers);\n      const tok = o.token != null ? o.token : cfg.token;\n      if (tok && !Object.keys(headers).some(h => h.toLowerCase() === \"authorization\")) headers.Authorization = \"Bearer \" + tok;\n      let payload; const b = body !== undefined ? body : (method === \"GET\" || method === \"DELETE\" ? undefined : cfg.body);\n      if (b !== undefined && b !== null) {\n        if (typeof b === \"string\" || (typeof FormData !== \"undefined\" && b instanceof FormData)) payload = b;\n        else { payload = JSON.stringify(b); if (!Object.keys(headers).some(h => h.toLowerCase() === \"content-type\")) headers[\"Content-Type\"] = \"application/json\"; }\n      }\n      const tries = 1 + Math.max(0, Math.trunc(Number(o.retry != null ? o.retry : cfg.retry) || 0)), back = dur(o.backoff != null ? o.backoff : cfg.backoff) || 500;\n      const tmo = dur(o.timeout != null ? o.timeout : cfg.timeout) || 15000;\n      let res = null, text = \"\", err = null;\n      for (let attempt = 1; ; attempt++) {\n        const c = new AbortController(); let timedOut = false; if (latest) getCtl = c;\n        const tm = setTimeout(() => { timedOut = true; c.abort(); }, tmo);\n        res = null; err = null;\n        try { res = await fetch(u, {method, headers, body: payload, signal: c.signal, credentials: cfg.credentials || \"same-origin\"}); text = await res.text(); }\n        catch (e) { err = timedOut ? \"timeout\" : String((e && e.message) || e); if (!timedOut && (c.signal.aborted || (latest && mySeq !== seq))) { stats.aborted++; return {ok: false, aborted: true}; } }\n        clearTimeout(tm);\n        if (latest && mySeq !== seq) { stats.aborted++; return {ok: false, aborted: true}; }   // وصل ردّ قديم بعد طلب أحدث: يُتجاهل\n        const retryable = err || (res && (res.status >= 500 || res.status === 429 || res.status === 408));\n        if (retryable && attempt < tries) { await sleep(back * Math.pow(2, attempt - 1)); if (latest && mySeq !== seq) { stats.aborted++; return {ok: false, aborted: true}; } continue; }\n        break;\n      }\n      let json = null;\n      if (res && text) { const ct = res.headers.get(\"content-type\") || \"\"; if (/json/i.test(ct) || /^\\s*[\\[{]/.test(text)) { try { json = JSON.parse(text); } catch (e) {} } }\n      const r = res ? {ok: res.ok, status: res.status, statusText: res.statusText} : null;\n      if (ttlC && r && r.ok) memo.set(u, {t: Date.now(), r, json, text});\n      return finish(r, err, json, text, res ? res.status : 0, false);\n\n      function finish(r, e, j, t, status, cached) {\n        const ok = !!(r && r.ok) && !e;\n        raw.loading = false; raw.status = status;\n        if (ok) {\n          const d = o.pick !== undefined || cfg.pick ? pickPath(j, o.pick !== undefined ? o.pick : cfg.pick) : j;\n          const val = d !== undefined && d !== null ? d : (j !== null ? j : (t === \"\" ? null : t));\n          const ap = o.append !== undefined ? o.append : cfg.append;\n          applyData(val, ap === true || ap === \"append\" ? \"append\" : ap === \"prepend\" ? \"prepend\" : \"replace\", o);\n        } else { stats.failed++; raw.error = e || (\"HTTP \" + status + (r && r.statusText ? \": \" + r.statusText : \"\")); }   // آخر data ناجحة تبقى ظاهرة\n        kick();\n        const out = {ok, status, error: ok ? null : raw.error, json: j, body: t, cached: !!cached};\n        if (cb) { try { cb(out); } catch (x) { console.error(\"[indsin] then:\", x); } }\n        return out;\n      }\n    }\n\n    function call(method, path, body, o) {\n      o = o || {}; lastReq = [method, path, body, o];\n      const d = dur(o.debounce != null ? o.debounce : cfg.debounce);\n      if (!d) return run(method, path, body, o);\n      clearTimeout(debT); if (debRes) debRes({ok: false, aborted: true});\n      return new Promise(res => { debRes = res; debT = setTimeout(() => { debRes = null; run(method, path, body, o).then(res); }, d); });\n    }\n    const refresh = () => lastReq ? run(lastReq[0], lastReq[1], lastReq[2], lastReq[3]) : run(cfg.method || \"GET\", cfg.path, undefined, {});\n\n    function schedule() { clearTimeout(pollT); const ev = dur(cfg.every); if (polling && ev) pollT = setTimeout(tick, ev); }\n    async function tick() {\n      if (!polling) return;\n      if ((document.hidden && cfg.pauseHidden !== false) || navigator.onLine === false) { schedule(); return; }   // التبويب مخفي/بلا اتصال: لا طلبات\n      try { await refresh(); } catch (e) { console.error(\"[indsin] \" + name + \":\", e); }\n      schedule();\n    }\n    const start = () => { if (polling || !dur(cfg.every)) return; polling = true; schedule(); };\n    const stop = () => { polling = false; clearTimeout(pollT); };\n    document.addEventListener(\"visibilitychange\", () => { const ev = dur(cfg.every); if (polling && ev && !document.hidden && Date.now() - lastRun >= ev) { clearTimeout(pollT); tick(); } });\n    window.addEventListener(\"online\", () => { if (polling) { clearTimeout(pollT); tick(); } });\n\n    // بث حيّ (Server-Sent Events): كل رسالة تُحدّث data فور وصولها بلا استطلاع. streamMode: replace (الافتراضي) | append | prepend\n    //   يعيد EventSource الاتصال تلقائياً؛ وتظهر حالة الانقطاع في error ثم تُمحى عند أول رسالة جديدة.\n    let es = null;\n    function listen() {\n      if (es || !cfg.stream) return;\n      if (typeof EventSource === \"undefined\") { raw.error = \"EventSource unsupported\"; kick(); return; }\n      let u; try { u = buildUrl(cfg.stream, {}); } catch (e) { raw.error = String((e && e.message) || e); kick(); return; }\n      es = new EventSource(u, {withCredentials: cfg.credentials === \"include\"});\n      es.onopen = () => { raw.status = 200; raw.error = null; kick(); };\n      es.onmessage = ev => {\n        let j; try { j = JSON.parse(ev.data); } catch (e) { j = ev.data; }\n        const v = cfg.pick ? pickPath(j, cfg.pick) : j;\n        if (v === undefined) return;\n        raw.status = 200; applyData(v, cfg.streamMode === \"append\" ? \"append\" : cfg.streamMode === \"prepend\" ? \"prepend\" : \"replace\", {}); kick();\n      };\n      es.onerror = () => { raw.error = \"stream disconnected\"; kick(); };\n    }\n    const unlisten = () => { if (es) { es.close(); es = null; } };\n\n    const methods = {\n      more: (p, o) => call(\"GET\", p, undefined, Object.assign({append: true, latest: false}, o)),   // تحميل صفحة إضافية تُلحَق بـ data\n      listen, get: (p, o) => call(\"GET\", p, undefined, o), delete: (p, o) => call(\"DELETE\", p, undefined, o),\n      post: (p, b, o) => call(\"POST\", p, b, o), put: (p, b, o) => call(\"PUT\", p, b, o), patch: (p, b, o) => call(\"PATCH\", p, b, o),\n      request: (m, p, b, o) => call(m, p, b, o), refresh,\n      abort: () => { if (getCtl) getCtl.abort(); clearTimeout(debT); },\n      start, stop: () => { stop(); unlisten(); }, reset: () => { for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]); kick(); },\n      info: () => Object.assign({name, baseUrl: cfg.baseUrl, polling, every: dur(cfg.every), lastStatus: raw.status}, stats)\n    };\n    const obj = makeContainer(name, raw, methods, kick);\n    if (cfg.stream && cfg.autoload !== false) setTimeout(listen, 0);\n    if (cfg.autoload !== false && (cfg.path != null || dur(cfg.every))) setTimeout(() => { refresh(); start(); }, 0);\n    else if (dur(cfg.every) && cfg.autoload === false) start();\n    return obj;\n  }\n  // callApi(c, method, path, [body], [opts]) — نفس توقيع المفسّر الأصلي: GET/DELETE الرابع opts، وPOST/PUT/PATCH الرابع body والخامس opts\n  const callApi = (c, method, path, a, b) => { if (typeof c === \"string\") c = CT[c]; if (!c) throw new Error(\"callApi: حاوية غير معرَّفة\"); const m = String(method).toUpperCase(), w = m === \"POST\" || m === \"PUT\" || m === \"PATCH\"; return c.request(m, path, w ? a : undefined, w ? b : a); };\n  const cget = (n, f) => { const c = CT[n]; return c ? c[f] : undefined; };\n  const cset = (n, f, v) => { const c = CT[n]; if (c) c[f] = v; return v; };\n\n  let B = [], epoch = 0;   // epoch++ ⇒ يُعاد تطبيق كل الخصائص (تغيّر الثيم/الحجم)؛ آخر قيمة مطبَّقة تُحفَظ على الربط نفسه\n  const sortB = list => list.map((b, i) => [b, i]).sort((x, y) => { const rk = k => { const m = SFX.exec(k[0][1]); return m && !(k[0][1] in P) ? RANK[m[2]] : 0; }; return rk(x) - rk(y) || x[1] - y[1]; }).map(x => x[0]);\n  function runList(L) {\n    for (let i = 0; i < L.length; i++) {\n      const b = L[i]; let v, key = b[1];\n      if (key === \"__each__\") { runEach(b); continue; }\n      if (!(key in P)) { const m = SFX.exec(key); if (m && m[1] in P) { if (!sfxMatch(m[2])) continue; key = m[1]; } }\n      try { v = typeof b[2] === \"function\" ? b[2]() : b[2]; } catch (e) { console.error(\"[indsin] \" + b[0] + \".\" + b[1] + \":\", e); continue; }\n      const sv = typeof v === \"object\" ? JSON.stringify(v) : v;\n      if (b._e === epoch && b._v === sv) continue;\n      b._e = epoch; b._v = sv;\n      const el = $(b[0]); if (!el) continue;\n      if (/^(bg|background)(_|$)/.test(b[1])) el.dataset.hasBg = \"1\";\n      (P[key] || ((e, v2) => FALLBACK(e, key, v2)))(el, v);\n    }\n  }\n  const run = () => runList(B);\n  // <<each xs as p, i>> على بيانات حيّة: b[2] = [قائمة(), قالبHTML, (p,i)=>ربط[], (p,i)=>معالجات[]]. تُعاد بناء العناصر فقط عندما يتغيّر محتوى القائمة؛\n  // وإلا يُعاد تقييم ربط كل عنصر وحده (فيُكتب في الـ DOM ما تغيّر فقط). ids القالب تُلحَق بـ ~k ليبقى كل عنصر فريداً.\n  let SS = null;   // حالة الصفحة (warp) لمعالجات الربط داخل <<each>>\n  // ربط ثنائي الاتجاه: __bind__ (warp: name,key) و__bindc__ (حقل حاوية: container,field,key)\n  function attachBind(el, h) {\n    if (h[1] === \"__bind__\") {\n      const S = SS, name = h[2], key = h[3];\n      if (el.classList.contains(\"in-rating\") || el.classList.contains(\"in-pagination\") || el.classList.contains(\"in-w\")) { el.addEventListener(\"in-change\", e => { S[name] = e.detail; }); return; }\n      if (key === \"checked\") el.addEventListener(\"change\", () => { S[name] = el.checked; });\n      else el.addEventListener(\"input\", () => { const cur = S[name]; S[name] = (typeof cur === \"number\" || el.type === \"range\" || el.type === \"number\") && el.value !== \"\" ? Number(el.value) : el.value; });\n      return;\n    }\n    const o = CT[h[2]], f = h[3]; if (!o) return;\n    if (h[4] === \"checked\") el.addEventListener(\"change\", () => { o[f] = el.checked; });\n    else el.addEventListener(\"input\", () => { const cur = o[f]; o[f] = (typeof cur === \"number\" || el.type === \"range\" || el.type === \"number\") && el.value !== \"\" ? Number(el.value) : el.value; });\n  }\n  function runEach(b) {\n    const d = b[2], el = $(b[0]); if (!el) return;\n    let L; try { L = d[0](); } catch (e) { console.error(\"[indsin] each \" + b[0] + \":\", e); return; }\n    const arr = (Array.isArray(L) ? L : typeof L === \"number\" ? Array.from({length: Math.max(0, Math.min(L | 0, 2000))}, (_, k) => k) : (L && typeof L === \"object\" ? Object.values(L) : [])).slice(0, 2000);\n    const items = b._items || (b._items = []);\n    // مطابقة بالموضع: عنصر لم يتغيّر محتواه يبقى بعقدته وربطه (تركيز الإدخال والتمرير يسلَمان)؛ المتغيّر وحده يُعاد بناؤه، والزائد يُحذف، والجديد يُضاف\n    arr.forEach((it, k) => {\n      const sig = JSON.stringify(it === undefined ? null : it);\n      if (items[k] && items[k].sig === sig) return;\n      const w = document.createElement(\"div\"); w.style.display = \"contents\";\n      w.innerHTML = d[1].replace(/ id=\"([^\"]*)\"/g, (m, id) => ' id=\"' + id + \"~\" + k + '\"');\n      const kids = d[2](it, k).map(x => [x[0] + \"~\" + k, x[1], x[2]]);\n      d[3](it, k).forEach(h => { const e2 = w.querySelector(\"[id=\\\"\" + h[0] + \"~\" + k + \"\\\"]\"); if (e2 && (h[1] === \"__bind__\" || h[1] === \"__bindc__\")) attachBind(e2, [h[0], h[1], h[2], h[3], h[4]]); else if (e2) e2.addEventListener(h[1], ev => { if (h[1] === \"submit\") ev.preventDefault(); try { h[2](ev); } catch (x) { console.error(\"[indsin] handler:\", x); } }); });\n      if (items[k]) el.replaceChild(w, items[k].el); else el.appendChild(w);\n      items[k] = {sig, el: w, kids: sortB(kids)};\n    });\n    while (items.length > arr.length) el.removeChild(items.pop().el);\n    runList(items.reduce((acc, x) => acc.concat(x.kids), []));\n  }\n  function boot(S, bindings, handlers) {\n    SS = S;\n    B = sortB(bindings);;\n    try { const t = localStorage.getItem(\"in-theme\"); if (t === \"dark\" || t === \"light\") document.documentElement.setAttribute(\"data-theme\", t); } catch (e) {}\n    document.querySelectorAll(\".in-marquee\").forEach(initMarquee);\n    document.querySelectorAll(\"details.in-dropdown\").forEach(initDropdown);\n    let rq = 0; const redo = () => { if (rq) return; rq = requestAnimationFrame(() => { rq = 0; epoch++; run(); }); };\n    window.addEventListener(\"resize\", redo); try { window.matchMedia(\"(prefers-color-scheme: dark)\").addEventListener(\"change\", redo); } catch (e) {}\n    // الخلفية أولاً كي يعرف color الزر أنه نص لا تعبئة\n    B.forEach(b => { if (/^(bg|background)(_|$)/.test(b[1])) { const e = $(b[0]); if (e) e.dataset.hasBg = \"1\"; } });\n    handlers.forEach(attachHandler);\n    run();\n  }\n  function attachHandler(h) {\n    const el = $(h[0]); if (!el) return;\n    if (h[1] === \"__bind__\" || h[1] === \"__bindc__\") { attachBind(el, h); return; }\n    if (h[1] === \"in-visible\") observe(el); else if (h[1] === \"in-swipel\" || h[1] === \"in-swiper\") watchSwipe(el);\n    el.addEventListener(h[1], ev => { if (h[1] === \"submit\") ev.preventDefault(); try { h[2](ev); } catch (e) { console.error(\"[indsin] handler:\", e); } });\n  }\n  // ===== واجهة التوسعة (DOM لـ Rin): إضافة/حذف عناصر بعد boot دون إعادة بناء الصفحة =====\n  // extend(bindings, handlers, root): يضيف ربطاً ومعالجات لعناصر أُدرجت للتوّ داخل root ويطبّقها فوراً.\n  // retract(ids): يزيل ربط العناصر المحذوفة. refresh(): يعيد تطبيق كل الخصائص.\n  function extend(bindings, handlers, root) {\n    const nb = sortB(bindings);\n    nb.forEach(b => { if (/^(bg|background)(_|$)/.test(b[1])) { const e = $(b[0]); if (e) e.dataset.hasBg = \"1\"; } });\n    B = B.concat(nb);\n    if (root && root.querySelectorAll) { root.querySelectorAll(\".in-marquee\").forEach(initMarquee); root.querySelectorAll(\"details.in-dropdown\").forEach(initDropdown); }\n    handlers.forEach(attachHandler);\n    runList(nb);\n  }\n  function retract(ids) { const s = new Set(ids); B = B.filter(b => !s.has(b[0])); }\n  function refresh() { epoch++; run(); }\n  return {state, actions, natives, boot, extend, retract, refresh, P, indsin, theme, storage, api, callApi, cget, cset, containers: CT};\n})();";
const INDSIN_BASE_CSS = "\n\n*,*::before,*::after{box-sizing:border-box}\n:root{--in-primary:#6C5CE7;--in-secondary:#8E8AA8;--in-success:#2EB872;--in-danger:#D14545;--in-warning:#E5A100;--in-info:#2F7DC4;\n--in-neutral:#8B899C;--in-surface:#FFFFFF;--in-background:#F5F5FA;--in-text:#1E1E2E;--in-text_muted:#6B6A7A;--in-border:#D9D8E3}\n:root{color-scheme:light dark}\n@media(prefers-color-scheme:dark){:root:not([data-theme=light]){--in-surface:#1E1E2E;--in-background:#121220;--in-text:#F2F2FA;--in-text_muted:#A9A8BA;--in-border:#3A3A52}}\n:root[data-theme=dark]{color-scheme:dark;--in-surface:#1E1E2E;--in-background:#121220;--in-text:#F2F2FA;--in-text_muted:#A9A8BA;--in-border:#3A3A52}\n:root[data-theme=light]{color-scheme:light}\nhtml,body{margin:0}\nbody{font-family:system-ui,-apple-system,\"Segoe UI\",Tahoma,\"Noto Sans Arabic\",sans-serif;background:var(--in-background);color:var(--in-text);line-height:1.4}\n[hidden]{display:none!important}\n.in-screen{min-height:100vh}\n.in-col,.in-row,.in-box,.in-card,.in-stack,.in-scaffold,.in-header,.in-topbar,.in-bottombar,.in-drawer,.in-menu,.in-list,.in-banner,.in-tabs,.in-dialog,.in-splash{display:flex}\n.in-col,.in-box,.in-card,.in-scaffold,.in-drawer,.in-menu,.in-list,.in-dialog,.in-tabs{flex-direction:column;align-items:flex-start}\n.in-screen>.in-col,.in-screen>.in-box{align-items:stretch}\n.in-row,.in-header,.in-topbar,.in-bottombar,.in-banner{flex-direction:row;align-items:flex-start}\n.in-stack{position:relative;display:grid}.in-stack>*{grid-area:1/1}\n.in-grid{display:grid;gap:0}.in-wrap{display:flex;flex-wrap:wrap}\n.in-card{background:var(--in-surface);border-radius:12px;padding:12px}\n.in-list{list-style:none;margin:0;padding:0}\n.in-text,.in-link{margin:0}\nh1.in-text,h2.in-text,h3.in-text{margin:0}\n.in-button,.in-menuitem,.in-tabitem{font:inherit;cursor:pointer;border:0;border-radius:8px;min-height:44px;padding:0 16px;background:var(--in-primary);color:var(--in-on-primary,#fff)}\n.in-button:disabled{opacity:.5;cursor:not-allowed}\n.in-menuitem,.in-tabitem{background:transparent;color:inherit;text-align:start}\n.in-input{font:inherit;padding:10px 12px;border:1px solid var(--in-border);border-radius:8px;background:var(--in-surface);color:inherit}\n.in-divider{border:0;border-top:1px solid var(--in-border);width:100%;margin:0}\n.in-image{max-width:100%}\n.in-progress{width:100%;accent-color:var(--in-primary)}\n.in-badge,.in-tag{display:inline-block;padding:2px 8px;border-radius:999px;background:var(--in-primary);color:var(--in-on-primary,#fff);font-size:12px}\n.in-avatar{width:40px;height:40px;border-radius:50%;background:var(--in-secondary);display:inline-flex;align-items:center;justify-content:center;color:#fff}\n.in-spacer{flex:1}\n.in-dialog{position:fixed;inset:0;margin:auto;max-width:90vw;max-height:90vh;height:fit-content;width:fit-content;background:var(--in-surface);padding:24px;border-radius:12px;box-shadow:0 24px 48px rgba(0,0,0,.3)}\n.in-webview{border:0;width:100%}\n.in-switch{appearance:none;width:44px;height:26px;border-radius:13px;background:var(--in-border);position:relative;cursor:pointer;transition:background .15s}\n.in-switch::after{content:\"\";position:absolute;top:3px;inset-inline-start:3px;width:20px;height:20px;border-radius:50%;background:#fff;transition:transform .15s}\n.in-switch:checked{background:var(--in-primary)}.in-switch:checked::after{transform:translateX(18px)}\n[dir=rtl] .in-switch:checked::after{transform:translateX(-18px)}\n\n/* ===== Pro layer: حالات، حركة، مكوّنات إضافية ===== */\n:focus-visible{outline:2px solid var(--in-primary);outline-offset:2px}\n::selection{background:color-mix(in srgb,var(--in-primary) 30%,transparent)}\n.in-hbg:hover{background:var(--h-bg)!important}.in-hco:hover{color:var(--h-color)!important}\n.in-hsc:hover{scale:var(--h-scale)!important}.in-hop:hover{opacity:var(--h-opacity)!important}\n.in-hsh:hover{box-shadow:var(--h-shadow)!important}.in-hlf:hover{translate:0 var(--h-lift)!important}\n.in-asc:active{scale:var(--a-scale)!important}.in-fr:focus-visible{outline:2px solid var(--fr,var(--in-primary))!important;outline-offset:2px}\n.in-snap>*{scroll-snap-align:start;flex:0 0 auto}\n@keyframes in-fadeIn{from{opacity:0}to{opacity:1}}\n@keyframes in-slideUp{from{opacity:0;transform:translateY(16px)}to{opacity:1;transform:none}}\n@keyframes in-slideDown{from{opacity:0;transform:translateY(-16px)}to{opacity:1;transform:none}}\n@keyframes in-slideLeft{from{opacity:0;transform:translateX(16px)}to{opacity:1;transform:none}}\n@keyframes in-slideRight{from{opacity:0;transform:translateX(-16px)}to{opacity:1;transform:none}}\n@keyframes in-scaleIn{from{opacity:0;transform:scale(.9)}to{opacity:1;transform:none}}\n@keyframes in-pulse{0%,100%{transform:scale(1)}50%{transform:scale(1.06)}}\n@keyframes in-shake{0%,100%{transform:none}20%,60%{transform:translateX(-6px)}40%,80%{transform:translateX(6px)}}\n@keyframes in-bounce{0%,100%{transform:none}40%{transform:translateY(-12px)}60%{transform:translateY(-6px)}}\n@keyframes in-spin{to{transform:rotate(360deg)}}\n@keyframes in-float{0%,100%{transform:translateY(0)}50%{transform:translateY(-8px)}}\n@keyframes in-blink{0%,100%{opacity:1}50%{opacity:.25}}\n@keyframes in-shimmer{from{background-position:200% 0}to{background-position:-200% 0}}\n.in-skeleton{min-height:16px;width:100%;border-radius:8px;background:linear-gradient(90deg,var(--in-border) 25%,color-mix(in srgb,var(--in-border) 40%,var(--in-surface)) 50%,var(--in-border) 75%);background-size:200% 100%;animation:in-shimmer 1.4s linear infinite}\n.in-spinner{width:24px;height:24px;border-radius:50%;border:3px solid var(--in-border);border-top-color:var(--in-primary);animation:in-spin .8s linear infinite}\n.in-tooltip{display:inline-block;padding:4px 8px;border-radius:6px;background:var(--in-text);color:var(--in-background);font-size:12px}\n.in-icon{display:inline-block}\n.in-table{display:flex;flex-direction:column;width:100%;border:1px solid var(--in-border);border-radius:8px;overflow:hidden}\n.in-tablerow{display:flex}.in-tablerow>*{flex:1;padding:8px 12px;margin:0}\n.in-tablerow+.in-tablerow{border-top:1px solid var(--in-border)}\n.in-tablerow[data-variant=header]{font-weight:600;background:color-mix(in srgb,var(--in-text) 6%,transparent)}\n.in-tabs{flex-direction:row;align-items:stretch;border-bottom:1px solid var(--in-border)}\n.in-tabitem{border-radius:0;min-height:40px;border-bottom:2px solid transparent}\n.in-tabitem[aria-selected=true]{border-bottom-color:var(--in-primary);color:var(--in-primary);font-weight:600}\n.in-menuitem[aria-current=true]{color:var(--in-primary);font-weight:600}\n.in-accordion{width:100%;border:1px solid var(--in-border);border-radius:10px;padding:0;background:var(--in-surface)}\n.in-accordion>.in-summary{cursor:pointer;padding:12px 16px;font-weight:600;list-style:none;display:flex;justify-content:space-between;align-items:center}\n.in-accordion>.in-summary::-webkit-details-marker{display:none}\n.in-accordion>.in-summary::after{content:\"\\25BE\";transition:transform .15s}.in-accordion[open]>.in-summary::after{transform:rotate(180deg)}\n.in-accordion>*:not(summary){margin:0 16px 12px}\n.in-stat{display:flex}.in-section,.in-main,.in-article,.in-sidebar,.in-footer,.in-nav,.in-form,.in-hero,.in-empty,.in-center,.in-container,.in-timeline,.in-carousel,.in-sheet,.in-fab{display:flex}\n.in-section,.in-main,.in-article,.in-sidebar,.in-form,.in-timeline,.in-container{flex-direction:column;align-items:flex-start}\n.in-footer,.in-nav,.in-carousel{flex-direction:row;align-items:flex-start}\n.in-container{width:100%;max-width:1200px;margin-inline:auto;padding-inline:16px}\n.in-center{align-items:center;justify-content:center;flex-direction:column;text-align:center}\n.in-hero{flex-direction:column;align-items:center;justify-content:center;text-align:center;padding:64px 24px;gap:16px}\n.in-empty{flex-direction:column;align-items:center;text-align:center;padding:32px;gap:8px;color:var(--in-text_muted)}\n.in-sidebar{width:260px;flex:0 0 auto;padding:16px;border-inline-end:1px solid var(--in-border);background:var(--in-surface)}\n.in-carousel{overflow-x:auto;scroll-snap-type:x mandatory;gap:12px;width:100%}.in-carousel>*{flex:0 0 auto;scroll-snap-align:start}\n.in-timeline{border-inline-start:2px solid var(--in-border);padding-inline-start:16px;gap:16px;margin:0}\n.in-timeline{list-style:none}.in-timelineitem{position:relative;list-style:none}.in-timelineitem::before{content:\"\";position:absolute;inset-inline-start:-22px;top:7px;width:10px;height:10px;border-radius:50%;background:var(--in-primary)}\n.in-code{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:13px;background:color-mix(in srgb,var(--in-text) 8%,transparent);padding:2px 6px;border-radius:4px}\npre.in-code{padding:12px 16px;border-radius:8px;overflow:auto;width:100%;margin:0}\n.in-quote{margin:0;padding:4px 16px;border-inline-start:4px solid var(--in-primary);color:var(--in-text_muted);font-style:italic}\n.in-sheet{position:fixed;inset-inline:0;bottom:0;flex-direction:column;align-items:stretch;max-height:85vh;overflow:auto;background:var(--in-surface);padding:20px 24px 28px;border-radius:20px 20px 0 0;box-shadow:0 -12px 32px rgba(0,0,0,.25);z-index:500}\n.in-fab{position:fixed;inset-inline-end:20px;bottom:20px;width:56px;height:56px;border-radius:50%;align-items:center;justify-content:center;padding:0;box-shadow:0 8px 20px rgba(0,0,0,.3);z-index:400}\n.in-meter{width:100%}.in-label{font-size:13px;font-weight:500}\n.in-rating{display:inline-flex;gap:2px}.in-star{background:none;border:0;padding:0 2px;font-size:22px;line-height:1;cursor:pointer;color:var(--in-border)}\n.in-star.on{color:#F5B301}.in-rating[data-readonly=true] .in-star{cursor:default;pointer-events:none}\n.in-steps{display:flex;list-style:none;margin:0;padding:0;gap:8px;counter-reset:s;width:100%}\n.in-steps>li{flex:1;display:flex;flex-direction:column;align-items:center;gap:6px;font-size:13px;color:var(--in-text_muted);counter-increment:s;position:relative}\n.in-steps>li::before{content:counter(s);width:28px;height:28px;border-radius:50%;display:flex;align-items:center;justify-content:center;background:var(--in-border);color:var(--in-text);font-weight:600}\n.in-steps>li[data-state=done]::before{content:\"\\2713\";background:var(--in-success);color:#fff}\n.in-steps>li[data-state=current]{color:var(--in-text);font-weight:600}.in-steps>li[data-state=current]::before{background:var(--in-primary);color:var(--in-on-primary,#fff)}\n.in-breadcrumb{display:flex;flex-wrap:wrap;gap:6px;align-items:center;font-size:14px}.in-breadcrumb .sep{color:var(--in-text_muted)}\n.in-breadcrumb [aria-current=page]{font-weight:600}\n.in-pagination{display:flex;gap:4px;flex-wrap:wrap}\n.in-pagination button{min-width:36px;height:36px;border:1px solid var(--in-border);border-radius:8px;background:var(--in-surface);color:inherit;font:inherit;cursor:pointer}\n.in-pagination button[aria-current=page]{background:var(--in-primary);color:var(--in-on-primary,#fff);border-color:var(--in-primary)}\n.in-pagination button:disabled{opacity:.4;cursor:not-allowed}\n.in-toasts{position:fixed;inset-inline:0;bottom:16px;display:flex;flex-direction:column;align-items:center;gap:8px;pointer-events:none;z-index:1000}\n.in-toast{background:var(--in-text);color:var(--in-background);padding:10px 16px;border-radius:10px;box-shadow:0 8px 24px rgba(0,0,0,.3);animation:in-slideUp .25s ease both;max-width:90vw}\n.in-sr{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0);white-space:nowrap}\n@media print{.in-fab,.in-toasts,.in-sheet{display:none!important}}\n\n/* ===== Pro 2: tooltip، كشف عند التمرير، رسوم، جداول، مسارات ===== */\n:where(.in-tip){position:relative}\n.in-tip:hover::after,.in-tip:focus-visible::after{content:attr(data-tip);position:absolute;bottom:calc(100% + 8px);left:50%;transform:translateX(-50%);background:var(--in-text);color:var(--in-background);padding:4px 10px;border-radius:6px;font-size:12px;font-weight:500;line-height:1.4;white-space:nowrap;pointer-events:none;z-index:900;box-shadow:0 4px 12px rgba(0,0,0,.25)}\n.in-tip[data-tip-pos=bottom]:hover::after,.in-tip[data-tip-pos=bottom]:focus-visible::after{bottom:auto;top:calc(100% + 8px)}\n.in-hbd:hover{border-color:var(--h-bd)!important}.in-fbg:focus,.in-fbg:focus-within{background:var(--f-bg)!important}.in-fbd:focus,.in-fbd:focus-within{border-color:var(--f-bd)!important}\n.in-scrim{box-shadow:0 0 0 100vmax rgba(0,0,0,.5),0 24px 48px rgba(0,0,0,.3)!important}\n.in-stat{display:flex;flex-direction:column;gap:2px;padding:16px 20px;background:var(--in-surface);border:1px solid var(--in-border);border-radius:14px;min-width:150px}\n.in-stat .sl{font-size:13px;color:var(--in-text_muted)}.in-stat .sv{font-size:30px;font-weight:700;line-height:1.2}\n.in-stat .sd{font-size:13px;font-weight:600}.in-stat .sd.up{color:var(--in-success)}.in-stat .sd.down{color:var(--in-error)}\n.in-progressring{--p:0;width:84px;height:84px;border-radius:50%;background:conic-gradient(var(--in-primary) calc(var(--p)*1%),var(--in-border) 0);display:grid;place-items:center;position:relative;font-weight:700;flex:0 0 auto}\n.in-progressring::before{content:\"\";position:absolute;inset:9px;border-radius:50%;background:var(--in-surface)}.in-progressring span{position:relative;font-size:16px}\n.in-sparkline{display:inline-block;width:120px;height:32px}.in-sparkline svg,.in-barchart svg{width:100%;height:100%;display:block;overflow:visible}\n.in-barchart{width:100%;height:180px;display:flex;flex-direction:column}.in-barchart .bc-plot{position:relative;flex:1;min-height:0;margin-top:14px}.in-barchart .bc-plot svg{position:absolute;inset:0}.in-barchart .bc-val{position:absolute;transform:translateX(-50%);font-size:12px;color:var(--in-text)}.in-barchart .bc-labels{display:flex;font-size:12px;color:var(--in-text_muted);margin-top:4px}.in-barchart .bc-labels span{flex:1;text-align:center}\n.in-donut{width:120px;height:120px;border-radius:50%;position:relative;flex:0 0 auto}.in-donut::before{content:\"\";position:absolute;inset:22%;border-radius:50%;background:var(--in-surface)}\n.in-legend{display:flex;flex-wrap:wrap;gap:6px 14px;font-size:12px;color:var(--in-text_muted);margin-top:8px}.in-legend i{display:inline-block;width:10px;height:10px;border-radius:3px;margin-inline-end:6px}\n.in-datatable{width:100%;overflow:auto;border:1px solid var(--in-border);border-radius:12px;background:var(--in-surface)}\n.in-datatable table{width:100%;border-collapse:collapse;font-size:14px}.in-datatable th,.in-datatable td{padding:10px 14px;text-align:start;border-bottom:1px solid var(--in-border)}\n.in-datatable th{font-weight:600;cursor:pointer;user-select:none;white-space:nowrap;background:color-mix(in srgb,var(--in-text) 5%,transparent)}\n.in-datatable th[aria-sort=ascending]::after{content:\" \\25B2\";font-size:10px}.in-datatable th[aria-sort=descending]::after{content:\" \\25BC\";font-size:10px}\n.in-datatable tbody tr:hover{background:color-mix(in srgb,var(--in-primary) 7%,transparent)}.in-datatable tbody tr:last-child td{border-bottom:0}\n.in-datatable .dt-foot{display:flex;justify-content:space-between;align-items:center;padding:8px 14px;font-size:13px;color:var(--in-text_muted)}.in-datatable .dt-foot button{margin-inline-start:6px;padding:4px 10px;border:1px solid var(--in-border);border-radius:6px;background:var(--in-surface);color:inherit;cursor:pointer}\n.in-datatable .dt-foot button:disabled{opacity:.4;cursor:not-allowed}.in-datatable .dt-empty{padding:24px;text-align:center;color:var(--in-text_muted)}\n.in-dropdown{position:relative;display:inline-block}.in-dropdown>summary{list-style:none;cursor:pointer;padding:8px 14px;border:1px solid var(--in-border);border-radius:8px;background:var(--in-surface)}\n.in-dropdown>summary::-webkit-details-marker{display:none}.in-dropdown>summary::after{content:\" \\25BE\"}\n.in-dropdown>.in-dd-panel{white-space:nowrap;position:absolute;top:calc(100% + 6px);inset-inline-start:0;min-width:100%;background:var(--in-surface);border:1px solid var(--in-border);border-radius:10px;padding:6px;box-shadow:0 12px 28px rgba(0,0,0,.2);z-index:600;display:flex;flex-direction:column;align-items:stretch;gap:2px}\n.in-marquee{display:flex;overflow:hidden;width:100%}.in-marquee-track{display:flex;flex:0 0 auto;gap:32px;padding-inline-end:32px;animation:in-marq var(--mq,20s) linear infinite}\n.in-marquee:hover .in-marquee-track{animation-play-state:paused}@keyframes in-marq{to{transform:translateX(-100%)}}[dir=rtl] .in-marquee-track{animation-direction:reverse}\n@media(prefers-reduced-motion:reduce){*{transition:none!important;animation:none!important}}\n:root{}\n";
const NASIJ_WIDGETS_JS = "/* Nasij (نسيج) — حزمة العناصر الإضافية فوق وقت تشغيل indsin الرسمي.\n * stepper · segmented · otp · calendar · countdown · clock · gauge · copy · markdown · typewriter · toast · bubble · dot\n * تُحقن بعد تحميل IN: كل عنصر يسجّل init(el) وخصائصه، وتُوجَّه P[key] إليه بحسب نوع العنصر.\n * العناصر ذات القيمة (stepper/segmented/otp/calendar) تُصدر in-change (للربط الثنائي مع warp) وchange (للمعالج onChange). */\n(function (IN) {\n  \"use strict\";\n  const P = IN.P, REG = Object.create(null), wrapped = new Set();\n  // النوع = أول صنف in-<kind> مسجَّل بالضبط (فلا تُحسب الأجزاء الداخلية مثل in-stepper-btn عناصر stepper)\n  const kindOf = el => { const cl = el.classList; if (cl) for (let i = 0; i < cl.length; i++) { const c = cl[i]; if (c.indexOf(\"in-\") === 0 && REG[c.slice(3)]) return c.slice(3); } return \"\"; };\n  const mk = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };\n  const num = (v, d) => { const n = Number(v); return isFinite(n) && v !== \"\" && v !== null && v !== undefined ? n : (d === undefined ? 0 : d); };\n  const truthy = v => v === true || v === \"true\" || v === 1 || v === \"1\" || v === \"on\" || v === \"yes\";\n  const REDUCED = () => { try { return matchMedia(\"(prefers-reduced-motion: reduce)\").matches; } catch (e) { return false; } };\n  const emit = (el, v) => { el.dispatchEvent(new CustomEvent(\"in-change\", { bubbles: true, detail: v })); el.dispatchEvent(new CustomEvent(\"change\", { bubbles: true, detail: v })); };\n  const FALLBACK = (el, key, v) => { el.dataset[\"in\" + key.replace(/(^|_)(\\w)/g, (m, a, b) => b.toUpperCase())] = v; };\n  const pad = (n, w) => String(Math.trunc(n)).padStart(w || 2, \"0\");\n  const iso = d => d.getFullYear() + \"-\" + pad(d.getMonth() + 1) + \"-\" + pad(d.getDate());\n  const parseISO = s => { const m = /^(\\d{4})-(\\d{2})-(\\d{2})/.exec(String(s || \"\")); return m ? new Date(+m[1], +m[2] - 1, +m[3]) : null; };\n\n  function define(kind, def) {\n    REG[kind] = def;\n    Object.keys(def.props || {}).forEach(key => {\n      if (wrapped.has(key)) return; wrapped.add(key);\n      const orig = P[key];\n      P[key] = (el, v, ...rest) => {\n        const w = REG[kindOf(el)];\n        if (w && w.props && w.props[key]) { ensure(el, w); w.props[key](el, v); return; }\n        (orig || ((e, x) => FALLBACK(e, key, x)))(el, v, ...rest);\n      };\n    });\n  }\n  function ensure(el, w) { if (el._nw) return; el._nw = 1; el.classList.add(\"in-w\"); if (w.init) w.init(el); }\n  function init(root) {\n    (root || document).querySelectorAll(\"[class*='in-']\").forEach(el => { const w = REG[kindOf(el)]; if (w) ensure(el, w); });\n    if (root && root.nodeType === 1) { const w = REG[kindOf(root)]; if (w) ensure(root, w); }\n  }\n\n  // ---------------------------------------------------------------- stepper: − 5 +\n  define(\"stepper\", {\n    init(el) {\n      el._c = { v: 0, min: -Infinity, max: Infinity, step: 1 }; el.tabIndex = 0; el.setAttribute(\"role\", \"spinbutton\");\n      const m = mk(\"button\", \"in-stepper-btn\", \"−\"), p = mk(\"button\", \"in-stepper-btn\", \"+\"), v = mk(\"span\", \"in-stepper-val\", \"0\");\n      m.type = p.type = \"button\"; m.setAttribute(\"aria-label\", \"decrease\"); p.setAttribute(\"aria-label\", \"increase\");\n      el.replaceChildren(m, v, p);\n      const by = d => { const c = el._c; set(el, c.v + d * c.step, true); };\n      m.addEventListener(\"click\", () => by(-1)); p.addEventListener(\"click\", () => by(1));\n      el.addEventListener(\"keydown\", e => { if (e.key === \"ArrowUp\" || e.key === \"ArrowRight\") { by(1); e.preventDefault(); } else if (e.key === \"ArrowDown\" || e.key === \"ArrowLeft\") { by(-1); e.preventDefault(); } });\n      function set(el, n, fire) { const c = el._c; n = Math.min(c.max, Math.max(c.min, n)); const ch = n !== c.v; c.v = n; paint(el); if (fire && ch) emit(el, n); }\n      el._set = set; paint(el);\n    },\n    props: {\n      value: (el, v) => { el._set(el, num(v), false); },\n      min: (el, v) => { el._c.min = num(v, -Infinity); el._set(el, el._c.v, false); paint(el); },\n      max: (el, v) => { el._c.max = num(v, Infinity); el._set(el, el._c.v, false); paint(el); },\n      step: (el, v) => { el._c.step = num(v, 1) || 1; },\n    },\n  });\n  function paint(el) {\n    const c = el._c, [m, v, p] = el.children; v.textContent = String(c.v);\n    m.disabled = c.v <= c.min; p.disabled = c.v >= c.max; el.setAttribute(\"aria-valuenow\", c.v);\n  }\n\n  // ---------------------------------------------------------------- segmented: أزرار متجاورة، واحد نشط\n  define(\"segmented\", {\n    init(el) { el._c = { items: [], v: null }; el.setAttribute(\"role\", \"radiogroup\"); },\n    props: {\n      items: (el, v) => { el._c.items = typeof v === \"string\" ? v.split(\",\").map(x => x.trim()).filter(Boolean) : (v || []).map(String); drawSeg(el); },\n      value: (el, v) => { el._c.v = v == null ? null : String(v); drawSeg(el); },\n    },\n  });\n  function drawSeg(el) {\n    const c = el._c; el.replaceChildren();\n    c.items.forEach((t, i) => {\n      const b = mk(\"button\", \"in-seg-btn\" + (String(c.v) === t ? \" is-active\" : \"\"), t); b.type = \"button\"; b.setAttribute(\"role\", \"radio\"); b.setAttribute(\"aria-checked\", String(c.v) === t ? \"true\" : \"false\");\n      b.addEventListener(\"click\", () => { if (c.v === t) return; c.v = t; drawSeg(el); emit(el, t); });\n      el.appendChild(b);\n    });\n  }\n\n  // ---------------------------------------------------------------- otp: خانات رمز التحقق\n  define(\"otp\", {\n    init(el) { el._c = { n: 6, v: \"\", mask: false }; el.setAttribute(\"role\", \"group\"); drawOtp(el); },\n    props: {\n      digits: (el, v) => { el._c.n = Math.max(1, Math.min(12, Math.trunc(num(v, 6)))); drawOtp(el); },\n      value: (el, v) => { el._c.v = String(v == null ? \"\" : v).replace(/\\s/g, \"\").slice(0, el._c.n); fillOtp(el); },\n      masked: (el, v) => { el._c.mask = truthy(v); drawOtp(el); },\n    },\n  });\n  function fillOtp(el) { Array.from(el.children).forEach((b, i) => { b.value = el._c.v[i] || \"\"; }); }\n  function drawOtp(el) {\n    const c = el._c; el.replaceChildren();\n    for (let i = 0; i < c.n; i++) {\n      const b = mk(\"input\", \"in-otp-cell\"); b.type = c.mask ? \"password\" : \"text\"; b.inputMode = \"numeric\"; b.maxLength = 1; b.autocomplete = i ? \"off\" : \"one-time-code\"; b.setAttribute(\"aria-label\", \"digit \" + (i + 1));\n      b.addEventListener(\"input\", () => { const cells = Array.from(el.children); const v = b.value.replace(/\\D/g, \"\").slice(-1); b.value = v; sync(); if (v && cells[i + 1]) cells[i + 1].focus(); });\n      b.addEventListener(\"keydown\", e => { const cells = Array.from(el.children); if (e.key === \"Backspace\" && !b.value && cells[i - 1]) { cells[i - 1].focus(); cells[i - 1].value = \"\"; sync(); } else if (e.key === \"ArrowLeft\" && cells[i - 1]) cells[i - 1].focus(); else if (e.key === \"ArrowRight\" && cells[i + 1]) cells[i + 1].focus(); });\n      b.addEventListener(\"paste\", e => { const t = (e.clipboardData || window.clipboardData).getData(\"text\").replace(/\\D/g, \"\").slice(0, c.n); if (!t) return; e.preventDefault(); Array.from(el.children).forEach((x, k) => { x.value = t[k] || \"\"; }); sync(); const cells = Array.from(el.children); (cells[Math.min(t.length, c.n - 1)] || b).focus(); });\n      el.appendChild(b);\n    }\n    fillOtp(el);\n    function sync() { const v = Array.from(el.children).map(x => x.value).join(\"\"); if (v === c.v) return; c.v = v; emit(el, v); if (v.length === c.n) el.dispatchEvent(new CustomEvent(\"in-complete\", { bubbles: true, detail: v })); }\n  }\n\n  // ---------------------------------------------------------------- calendar: شهر قابل للاختيار\n  define(\"calendar\", {\n    init(el) { const t = new Date(); el._c = { v: null, y: t.getFullYear(), m: t.getMonth(), min: null, max: null, ws: 0, loc: undefined }; drawCal(el); },\n    props: {\n      value: (el, v) => { const d = parseISO(v); el._c.v = d ? iso(d) : null; if (d) { el._c.y = d.getFullYear(); el._c.m = d.getMonth(); } drawCal(el); },\n      month: (el, v) => { const m = /^(\\d{4})-(\\d{2})/.exec(String(v)); if (m) { el._c.y = +m[1]; el._c.m = +m[2] - 1; drawCal(el); } },\n      min: (el, v) => { const d = parseISO(v); el._c.min = d ? iso(d) : null; drawCal(el); },\n      max: (el, v) => { const d = parseISO(v); el._c.max = d ? iso(d) : null; drawCal(el); },\n      week_start: (el, v) => { el._c.ws = ((Math.trunc(num(v, 0)) % 7) + 7) % 7; drawCal(el); },\n      locale: (el, v) => { el._c.loc = v ? String(v) : undefined; drawCal(el); },\n    },\n  });\n  function drawCal(el) {\n    const c = el._c; if (!c) return; el.replaceChildren();\n    const fm = new Intl.DateTimeFormat(c.loc, { month: \"long\", year: \"numeric\" }), fw = new Intl.DateTimeFormat(c.loc, { weekday: \"short\" });\n    const head = mk(\"div\", \"in-cal-head\"), prev = mk(\"button\", \"in-cal-nav\", \"‹\"), next = mk(\"button\", \"in-cal-nav\", \"›\"), title = mk(\"span\", \"in-cal-title\", fm.format(new Date(c.y, c.m, 1)));\n    prev.type = next.type = \"button\"; prev.setAttribute(\"aria-label\", \"previous month\"); next.setAttribute(\"aria-label\", \"next month\");\n    prev.addEventListener(\"click\", () => { c.m--; if (c.m < 0) { c.m = 11; c.y--; } drawCal(el); });\n    next.addEventListener(\"click\", () => { c.m++; if (c.m > 11) { c.m = 0; c.y++; } drawCal(el); });\n    head.append(prev, title, next); el.appendChild(head);\n    const grid = mk(\"div\", \"in-cal-grid\"); grid.setAttribute(\"role\", \"grid\");\n    for (let i = 0; i < 7; i++) grid.appendChild(mk(\"span\", \"in-cal-dow\", fw.format(new Date(2023, 0, 1 + ((i + c.ws) % 7)))));   // 2023-01-01 = الأحد\n    const first = new Date(c.y, c.m, 1), lead = (first.getDay() - c.ws + 7) % 7, days = new Date(c.y, c.m + 1, 0).getDate(), today = iso(new Date());\n    for (let i = 0; i < lead; i++) grid.appendChild(mk(\"span\", \"in-cal-pad\"));\n    for (let d = 1; d <= days; d++) {\n      const s = iso(new Date(c.y, c.m, d)), b = mk(\"button\", \"in-cal-day\" + (s === c.v ? \" is-active\" : \"\") + (s === today ? \" is-today\" : \"\"), String(d)); b.type = \"button\"; b.dataset.date = s;\n      if ((c.min && s < c.min) || (c.max && s > c.max)) b.disabled = true;\n      b.setAttribute(\"aria-pressed\", s === c.v ? \"true\" : \"false\");\n      b.addEventListener(\"click\", () => { c.v = s; drawCal(el); emit(el, s); });\n      grid.appendChild(b);\n    }\n    el.appendChild(grid);\n  }\n\n  // ---------------------------------------------------------------- countdown / clock\n  const fmtDur = (ms, f) => {\n    ms = Math.max(0, ms); const t = Math.ceil(ms / 1000), d = Math.floor(t / 86400), h = Math.floor(t % 86400 / 3600), m = Math.floor(t % 3600 / 60), s = t % 60;\n    if (f === \"dhms\") return d + \"d \" + pad(h) + \":\" + pad(m) + \":\" + pad(s);\n    if (f === \"hms\") return pad(Math.floor(t / 3600)) + \":\" + pad(m) + \":\" + pad(s);\n    return pad(Math.floor(t / 60)) + \":\" + pad(s);\n  };\n  define(\"countdown\", {\n    init(el) { el._c = { end: null, fmt: \"ms\", run: true, done: false, left: 0 }; el.setAttribute(\"role\", \"timer\"); el._t = setInterval(() => { if (!el.isConnected) { clearInterval(el._t); return; } tick(el); }, 250); tick(el); },\n    props: {\n      seconds: (el, v) => { el._c.end = Date.now() + num(v) * 1000; el._c.done = false; el._c.left = num(v) * 1000; tick(el); },\n      to: (el, v) => { const t = typeof v === \"number\" ? v : Date.parse(v); el._c.end = isFinite(t) ? t : null; el._c.done = false; tick(el); },\n      format: (el, v) => { el._c.fmt = String(v || \"ms\"); tick(el); },\n      running: (el, v) => { const c = el._c, r = truthy(v) || v === undefined; if (!r && c.run && c.end) c.left = c.end - Date.now(); if (r && !c.run) c.end = Date.now() + c.left; c.run = r; },\n    },\n  });\n  function tick(el) {\n    const c = el._c; if (!c) return; const left = c.end == null ? 0 : (c.run ? c.end - Date.now() : c.left);\n    el.textContent = fmtDur(left, c.fmt);\n    if (c.end != null && c.run && left <= 0 && !c.done) { c.done = true; el.dispatchEvent(new CustomEvent(\"in-done\", { bubbles: true })); }\n  }\n  define(\"clock\", {\n    init(el) { el._c = { fmt: \"HH:mm:ss\", tz: undefined, loc: undefined }; el._t = setInterval(() => { if (!el.isConnected) { clearInterval(el._t); return; } drawClock(el); }, 1000); drawClock(el); },\n    props: { format: (el, v) => { el._c.fmt = String(v || \"HH:mm:ss\"); drawClock(el); }, tz: (el, v) => { el._c.tz = v ? String(v) : undefined; drawClock(el); }, locale: (el, v) => { el._c.loc = v ? String(v) : undefined; drawClock(el); } },\n  });\n  function drawClock(el) {\n    const c = el._c; let parts;\n    try { parts = Object.fromEntries(new Intl.DateTimeFormat(\"en-GB\", { timeZone: c.tz, hour12: false, year: \"numeric\", month: \"2-digit\", day: \"2-digit\", hour: \"2-digit\", minute: \"2-digit\", second: \"2-digit\" }).formatToParts(new Date()).map(p => [p.type, p.value])); } catch (e) { parts = {}; }\n    const H = parts.hour === \"24\" ? \"00\" : parts.hour;\n    el.textContent = c.fmt.replace(/YYYY|MM|DD|HH|mm|ss/g, t => ({ YYYY: parts.year, MM: parts.month, DD: parts.day, HH: H, mm: parts.minute, ss: parts.second })[t] || t);\n  }\n\n  // ---------------------------------------------------------------- gauge: عدّاد نصف دائري\n  define(\"gauge\", {\n    init(el) {\n      el._c = { v: 0, min: 0, max: 100, unit: \"\", label: \"\" }; el.setAttribute(\"role\", \"meter\");\n      el.innerHTML = '<svg viewBox=\"0 0 120 70\" aria-hidden=\"true\"><path class=\"in-gauge-bg\" d=\"M10 60 A50 50 0 0 1 110 60\" pathLength=\"100\"/><path class=\"in-gauge-fg\" d=\"M10 60 A50 50 0 0 1 110 60\" pathLength=\"100\" stroke-dasharray=\"0 100\"/></svg><div class=\"in-gauge-val\"></div><div class=\"in-gauge-lbl\"></div>';\n      paintGauge(el);\n    },\n    props: {\n      value: (el, v) => { el._c.v = num(v); paintGauge(el); }, min: (el, v) => { el._c.min = num(v); paintGauge(el); }, max: (el, v) => { el._c.max = num(v, 100); paintGauge(el); },\n      unit: (el, v) => { el._c.unit = v == null ? \"\" : String(v); paintGauge(el); }, label: (el, v) => { el._c.label = v == null ? \"\" : String(v); paintGauge(el); },\n    },\n  });\n  function paintGauge(el) {\n    const c = el._c, span = (c.max - c.min) || 1, r = Math.min(1, Math.max(0, (c.v - c.min) / span));\n    el.querySelector(\".in-gauge-fg\").setAttribute(\"stroke-dasharray\", (r * 100).toFixed(2) + \" 100\");\n    el.querySelector(\".in-gauge-val\").textContent = (Number.isInteger(c.v) ? c.v : c.v.toFixed(1)) + c.unit; el.querySelector(\".in-gauge-lbl\").textContent = c.label;\n    el.setAttribute(\"aria-valuenow\", c.v); el.setAttribute(\"aria-valuemin\", c.min); el.setAttribute(\"aria-valuemax\", c.max);\n  }\n\n  // ---------------------------------------------------------------- copy: زر نسخ إلى الحافظة\n  define(\"copy\", {\n    init(el) {\n      el._c = { text: \"\", label: \"Copy\", done: \"Copied ✓\" }; el.type = \"button\"; el.textContent = el._c.label;\n      el.addEventListener(\"click\", async () => {\n        const t = el._c.text; let ok = false;\n        try { await navigator.clipboard.writeText(t); ok = true; } catch (e) { try { const a = mk(\"textarea\"); a.value = t; a.style.cssText = \"position:fixed;opacity:0\"; document.body.appendChild(a); a.select(); ok = document.execCommand(\"copy\"); a.remove(); } catch (e2) {} }\n        el.textContent = ok ? el._c.done : \"✗\"; el.classList.toggle(\"is-done\", ok); el.dispatchEvent(new CustomEvent(\"in-copy\", { bubbles: true, detail: t }));\n        clearTimeout(el._rt); el._rt = setTimeout(() => { el.textContent = el._c.label; el.classList.remove(\"is-done\"); }, 1500);\n      });\n    },\n    props: { text: (el, v) => { el._c.text = v == null ? \"\" : String(v); }, label: (el, v) => { el._c.label = String(v); if (!el.classList.contains(\"is-done\")) el.textContent = el._c.label; }, done: (el, v) => { el._c.done = String(v); } },\n  });\n\n  // ---------------------------------------------------------------- markdown: مجموعة آمنة (يُهرَّب كل شيء قبل التحويل)\n  const esc = s => String(s).replace(/&/g, \"&amp;\").replace(/</g, \"&lt;\").replace(/>/g, \"&gt;\").replace(/\"/g, \"&quot;\");\n  const safeUrl = u => /^(https?:|mailto:|#|\\/|\\.\\/|\\.\\.\\/)/i.test(u) ? u : \"#\";\n  function inline(s) {\n    const codes = []; s = s.replace(/`([^`]+)`/g, (m, c) => { codes.push(c); return \"\\u0000\" + (codes.length - 1) + \"\\u0000\"; });\n    s = esc(s).replace(/\\[([^\\]]+)\\]\\(([^)\\s]+)\\)/g, (m, t, u) => '<a href=\"' + safeUrl(u.replace(/&amp;/g, \"&\")) + '\" rel=\"noopener noreferrer\" target=\"_blank\">' + t + \"</a>\")\n      .replace(/\\*\\*([^*]+)\\*\\*/g, \"<strong>$1</strong>\").replace(/(^|[^*])\\*([^*\\s][^*]*)\\*/g, \"$1<em>$2</em>\").replace(/~~([^~]+)~~/g, \"<del>$1</del>\");\n    return s.replace(/\\u0000(\\d+)\\u0000/g, (m, i) => \"<code>\" + esc(codes[+i]) + \"</code>\");\n  }\n  function md(src) {\n    const L = String(src).replace(/\\r\\n?/g, \"\\n\").split(\"\\n\"); let out = \"\", i = 0;\n    while (i < L.length) {\n      const l = L[i];\n      if (/^```/.test(l)) { const b = []; i++; while (i < L.length && !/^```/.test(L[i])) b.push(L[i++]); i++; out += \"<pre><code>\" + esc(b.join(\"\\n\")) + \"</code></pre>\"; continue; }\n      let m;\n      if ((m = /^(#{1,6})\\s+(.*)$/.exec(l))) { out += \"<h\" + m[1].length + \">\" + inline(m[2]) + \"</h\" + m[1].length + \">\"; i++; continue; }\n      if (/^(-{3,}|\\*{3,})\\s*$/.test(l)) { out += \"<hr>\"; i++; continue; }\n      if (/^>\\s?/.test(l)) { const b = []; while (i < L.length && /^>\\s?/.test(L[i])) b.push(L[i++].replace(/^>\\s?/, \"\")); out += \"<blockquote>\" + inline(b.join(\" \")) + \"</blockquote>\"; continue; }\n      if (/^\\s*[-*+]\\s+/.test(l) || /^\\s*\\d+[.)]\\s+/.test(l)) { const ord = /^\\s*\\d+/.test(l), b = []; while (i < L.length && (ord ? /^\\s*\\d+[.)]\\s+/ : /^\\s*[-*+]\\s+/).test(L[i])) b.push(\"<li>\" + inline(L[i++].replace(/^\\s*(?:[-*+]|\\d+[.)])\\s+/, \"\")) + \"</li>\"); out += (ord ? \"<ol>\" : \"<ul>\") + b.join(\"\") + (ord ? \"</ol>\" : \"</ul>\"); continue; }\n      if (!l.trim()) { i++; continue; }\n      const b = []; while (i < L.length && L[i].trim() && !/^(#{1,6}\\s|```|>|\\s*[-*+]\\s|\\s*\\d+[.)]\\s|-{3,}$)/.test(L[i])) b.push(L[i++]); out += \"<p>\" + inline(b.join(\" \")) + \"</p>\";\n    }\n    return out;\n  }\n  define(\"markdown\", { props: { text: (el, v) => { el.innerHTML = md(v == null ? \"\" : v); } } });\n\n  // ---------------------------------------------------------------- typewriter\n  define(\"typewriter\", {\n    init(el) { el._c = { text: \"\", speed: 40, loop: false, cur: true }; },\n    props: {\n      speed: (el, v) => { el._c.speed = Math.max(5, num(v, 40)); }, loop: (el, v) => { el._c.loop = truthy(v); }, cursor: (el, v) => { el._c.cur = !(v === false || v === \"false\"); el.classList.toggle(\"no-cursor\", !el._c.cur); },\n      text: (el, v) => {\n        const c = el._c; c.text = v == null ? \"\" : String(v); clearTimeout(el._tw); el.setAttribute(\"aria-label\", c.text);\n        if (REDUCED()) { el.textContent = c.text; return; }\n        let i = 0; el.textContent = \"\";\n        const step = () => { el.textContent = c.text.slice(0, ++i); if (i < c.text.length) el._tw = setTimeout(step, c.speed); else { el.dispatchEvent(new CustomEvent(\"in-done\", { bubbles: true })); if (c.loop) el._tw = setTimeout(() => { i = 0; step(); }, 1200); } };\n        el._tw = setTimeout(step, c.speed);\n      },\n    },\n  });\n\n  // ---------------------------------------------------------------- bubble / dot (CSS + خصائص بسيطة)\n  define(\"bubble\", { props: { from: (el, v) => { el.dataset.from = v === \"me\" || v === \"out\" ? \"me\" : \"them\"; }, time: (el, v) => { el.dataset.time = v == null ? \"\" : String(v); }, name: (el, v) => { el.dataset.name = v == null ? \"\" : String(v); } } });\n  define(\"dot\", { props: { pulse: (el, v) => { el.classList.toggle(\"is-pulse\", truthy(v)); }, label: (el, v) => { el.setAttribute(\"aria-label\", String(v)); el.title = String(v); } } });\n\n  // ---------------------------------------------------------------- toast: رسالة عابرة (عنصر show={flag} أو IN.toast(msg, opts))\n  function stack() { let s = document.querySelector(\".in-toasts\"); if (!s) { s = mk(\"div\", \"in-toasts\"); s.setAttribute(\"role\", \"status\"); s.setAttribute(\"aria-live\", \"polite\"); document.body.appendChild(s); } return s; }\n  function toast(msg, o) {\n    o = o || {}; const t = mk(\"div\", \"in-toast-item\" + (o.tone ? \" tone-\" + o.tone : \"\"), String(msg)); const s = stack(); s.dataset.pos = o.pos || \"bottom\"; s.appendChild(t);\n    const kill = () => { t.classList.add(\"is-out\"); setTimeout(() => { t.remove(); if (o.onClose) o.onClose(); }, REDUCED() ? 0 : 200); };\n    t.addEventListener(\"click\", kill); const d = o.duration === undefined ? 3000 : o.duration; if (d > 0) setTimeout(kill, d);\n    return { close: kill };\n  }\n  define(\"toast\", {\n    init(el) { el._c = { text: \"\", tone: \"\", dur: 3000, pos: \"bottom\" }; el.hidden = true; },\n    props: {\n      text: (el, v) => { el._c.text = v == null ? \"\" : String(v); }, tone: (el, v) => { el._c.tone = String(v || \"\"); }, duration: (el, v) => { el._c.dur = num(v, 3000); }, position: (el, v) => { el._c.pos = String(v || \"bottom\"); },\n      show: (el, v) => { const on = truthy(v); if (on && !el._open) { el._open = true; el._h = toast(el._c.text || el.textContent, { tone: el._c.tone, duration: el._c.dur, pos: el._c.pos, onClose: () => { el._open = false; el.dispatchEvent(new CustomEvent(\"in-close\", { bubbles: true })); } }); } else if (!on && el._open && el._h) { el._h.close(); } },\n    },\n  });\n\n  // ---- اختصارات النص الحيّة: t={expr} أو el.set(\"t\", \"h2 b A1\") ⇒ تبديل أصناف in-t-* (نفس جدول TEXT_TOKENS في المترجم)\n  const TOK = (() => { const m = {}, add = t => { m[t.toLowerCase()] = t; }; for (let i = 1; i <= 7; i++) add(\"h\" + i); for (let i = 1; i <= 5; i++) add(\"g\" + i); for (let i = 1; i <= 8; i++) add(\"A\" + i); for (let i = 1; i <= 3; i++) add(\"i\" + i); [\"t\", \"l\", \"r\", \"m\", \"sb\", \"b\", \"x\", \"k\", \"s\", \"u\", \"o\", \"up\", \"cap\", \"sc\", \"mono\"].forEach(add); /* gen */ [\"tip1\", \"tip2\", \"tip3\", \"tip4\", \"tip5\", \"tip6\", \"tip7\", \"tip8\", \"tip9\", \"dp1\", \"dp2\", \"dp3\", \"dp4\", \"dp5\", \"dp6\", \"dp7\", \"hl1\", \"hl2\", \"hl3\", \"hl4\", \"hl5\", \"hl6\", \"hl7\", \"bx1\", \"bx2\", \"bx3\", \"bx4\", \"bx5\", \"gr1\", \"gr2\", \"gr3\", \"gr4\", \"gr5\", \"gr6\", \"an1\", \"an2\", \"an3\", \"an4\", \"an5\", \"an6\", \"an7\", \"an8\", \"an9\", \"fs1\", \"fs2\", \"fs3\", \"fs4\", \"fs5\", \"fs6\", \"fs7\", \"fs8\", \"fs9\", \"al1\", \"al2\", \"al3\", \"btn1\", \"btn7\", \"btn13\", \"btn28\", \"btn34\", \"btn2\", \"btn8\", \"btn14\", \"btn29\", \"btn35\", \"btn3\", \"btn9\", \"btn15\", \"btn30\", \"btn36\", \"btn4\", \"btn10\", \"btn16\", \"btn31\", \"btn37\", \"btn5\", \"btn11\", \"btn17\", \"btn32\", \"btn38\", \"btn6\", \"btn12\", \"btn18\", \"btn33\", \"btn39\", \"btn40\", \"btn48\", \"btn41\", \"btn49\", \"btn42\", \"btn50\", \"btn43\", \"btn51\", \"btn44\", \"btn52\", \"btn45\", \"btn53\", \"btn46\", \"btn54\", \"btn47\", \"btn55\", \"btn19\", \"btn20\", \"btn21\", \"btn22\", \"btn23\", \"btn24\", \"btn25\", \"btn26\", \"btn27\", \"btn56\", \"btn57\", \"btn58\", \"btn59\"].forEach(add); /* end */ return m; })();\n  P.t = (el, v) => { (el._tt || []).forEach(c => el.classList.remove(c)); el._tt = String(v == null ? \"\" : v).split(/\\s+/).map(w => TOK[w.toLowerCase()]).filter(Boolean).map(t => \"in-t-\" + t); el._tt.forEach(c => el.classList.add(c)); };\n  IN.widgets = { init, define, toast, md, kinds: () => Object.keys(REG), textTokens: () => Object.keys(TOK).map(k => TOK[k]) };\n  IN.toast = toast;\n})(IN);\n";
const NASIJ_WIDGETS_CSS = "/* Nasij (نسيج) — أنماط العناصر الإضافية. تعتمد على متغيرات الثيم --in-* وتتبع الوضع الداكن تلقائياً. */\n.in-if{display:contents}.in-if[hidden]{display:none}\n.in-stepper{display:inline-flex;align-items:center;gap:2px;border:1px solid var(--in-border);border-radius:10px;background:var(--in-surface);padding:2px}\n.in-stepper:focus-visible,.in-otp-cell:focus-visible,.in-seg-btn:focus-visible,.in-cal-day:focus-visible{outline:2px solid var(--in-primary);outline-offset:2px}\n.in-stepper-btn{width:34px;height:34px;border:0;border-radius:8px;background:transparent;color:var(--in-text);font-size:20px;cursor:pointer}\n.in-stepper-btn:hover:not(:disabled){background:color-mix(in srgb,var(--in-primary) 14%,transparent)}.in-stepper-btn:disabled{opacity:.35;cursor:not-allowed}\n.in-stepper-val{min-width:44px;text-align:center;font-weight:600;font-variant-numeric:tabular-nums;color:var(--in-text)}\n.in-segmented{display:inline-flex;padding:3px;gap:2px;border-radius:12px;background:color-mix(in srgb,var(--in-text) 8%,transparent)}\n.in-seg-btn{border:0;background:transparent;color:var(--in-text);padding:6px 14px;border-radius:9px;cursor:pointer;font:inherit;transition:background .15s,color .15s}\n.in-seg-btn.is-active{background:var(--in-primary);color:var(--in-on-primary,#fff);box-shadow:0 1px 3px rgba(0,0,0,.25)}\n.in-otp{display:inline-flex;gap:8px;direction:ltr}\n.in-otp-cell{width:44px;height:52px;text-align:center;font-size:22px;font-weight:600;border:1.5px solid var(--in-border);border-radius:10px;background:var(--in-surface);color:var(--in-text)}\n.in-otp-cell:focus{border-color:var(--in-primary)}\n.in-calendar{display:inline-block;width:300px;max-width:100%;padding:12px;border:1px solid var(--in-border);border-radius:14px;background:var(--in-surface);color:var(--in-text)}\n.in-cal-head{display:flex;align-items:center;justify-content:space-between;margin-bottom:8px}.in-cal-title{font-weight:600}\n.in-cal-nav{width:32px;height:32px;border:0;border-radius:8px;background:transparent;color:var(--in-text);font-size:20px;cursor:pointer}.in-cal-nav:hover{background:color-mix(in srgb,var(--in-primary) 14%,transparent)}\n.in-cal-grid{display:grid;grid-template-columns:repeat(7,1fr);gap:2px;text-align:center}\n.in-cal-dow{font-size:11px;opacity:.6;padding:4px 0}\n.in-cal-day{aspect-ratio:1;border:0;border-radius:50%;background:transparent;color:var(--in-text);cursor:pointer;font:inherit;font-variant-numeric:tabular-nums}\n.in-cal-day:hover:not(:disabled){background:color-mix(in srgb,var(--in-primary) 16%,transparent)}.in-cal-day:disabled{opacity:.3;cursor:not-allowed}\n.in-cal-day.is-today{box-shadow:inset 0 0 0 1.5px var(--in-primary)}.in-cal-day.is-active{background:var(--in-primary);color:var(--in-on-primary,#fff)}\n.in-countdown,.in-clock{display:inline-block;font-variant-numeric:tabular-nums;font-weight:600;font-size:1.6em;letter-spacing:.02em;color:var(--in-text);direction:ltr}\n.in-gauge{display:inline-flex;flex-direction:column;align-items:center;width:200px;max-width:100%;color:var(--in-text)}\n.in-gauge svg{width:100%;height:auto;overflow:visible}.in-gauge path{fill:none;stroke-width:10;stroke-linecap:round}\n.in-gauge-bg{stroke:color-mix(in srgb,var(--in-text) 14%,transparent)}.in-gauge-fg{stroke:var(--in-primary);transition:stroke-dasharray .5s ease}\n.in-gauge-val{margin-top:-30px;font-size:1.6em;font-weight:700;font-variant-numeric:tabular-nums}.in-gauge-lbl{font-size:.8em;opacity:.65}\n.in-copy{border:1px solid var(--in-border);background:var(--in-surface);color:var(--in-text);padding:6px 14px;border-radius:9px;cursor:pointer;font:inherit}\n.in-copy:hover{border-color:var(--in-primary)}.in-copy.is-done{background:var(--in-success,#2e7d32);border-color:transparent;color:#fff}\n.in-markdown{color:var(--in-text);line-height:1.7;max-width:70ch}.in-markdown h1,.in-markdown h2,.in-markdown h3{margin:.8em 0 .4em;line-height:1.3}\n.in-markdown pre{background:color-mix(in srgb,var(--in-text) 8%,transparent);padding:12px;border-radius:10px;overflow:auto;direction:ltr;text-align:left}\n.in-markdown code{background:color-mix(in srgb,var(--in-text) 10%,transparent);padding:1px 5px;border-radius:5px;font-size:.92em}.in-markdown pre code{background:none;padding:0}\n.in-markdown blockquote{margin:.6em 0;padding:.2em 1em;border-inline-start:4px solid var(--in-primary);opacity:.85}.in-markdown a{color:var(--in-primary)}.in-markdown hr{border:0;border-top:1px solid var(--in-border)}\n.in-typewriter::after{content:\"▍\";margin-inline-start:2px;animation:in-blink 1s steps(2) infinite}.in-typewriter.no-cursor::after{content:none}\n@keyframes in-blink{50%{opacity:0}}@media (prefers-reduced-motion:reduce){.in-typewriter::after{animation:none}}\n.in-bubble{display:inline-block;max-width:78%;padding:8px 14px;border-radius:18px;background:color-mix(in srgb,var(--in-text) 10%,transparent);color:var(--in-text);position:relative;margin:2px 0}\n.in-bubble[data-from=me]{background:var(--in-primary);color:var(--in-on-primary,#fff);margin-inline-start:auto;border-end-end-radius:4px}.in-bubble:not([data-from=me]){border-end-start-radius:4px}\n.in-bubble::before{content:attr(data-name);display:block;font-size:11px;font-weight:700;opacity:.75}.in-bubble[data-name=\"\"]::before,.in-bubble:not([data-name])::before{display:none}\n.in-bubble::after{content:attr(data-time);display:block;font-size:10px;opacity:.6;text-align:end;margin-top:2px}.in-bubble[data-time=\"\"]::after,.in-bubble:not([data-time])::after{display:none}\n.in-dot{display:inline-block;width:10px;height:10px;border-radius:50%;background:var(--in-primary);vertical-align:middle}\n.in-dot.is-pulse{animation:in-pulse 1.6s ease-out infinite}@keyframes in-pulse{0%{box-shadow:0 0 0 0 color-mix(in srgb,var(--in-primary) 55%,transparent)}100%{box-shadow:0 0 0 10px transparent}}\n@media (prefers-reduced-motion:reduce){.in-dot.is-pulse{animation:none}}\n.in-toasts{position:fixed;inset-inline:0;bottom:16px;display:flex;flex-direction:column;align-items:center;gap:8px;z-index:9999;pointer-events:none}.in-toasts[data-pos=top]{bottom:auto;top:16px}\n.in-toast-item{pointer-events:auto;max-width:min(92vw,420px);padding:10px 18px;border-radius:12px;background:#222;color:#fff;box-shadow:0 6px 20px rgba(0,0,0,.35);cursor:pointer;animation:in-toast-in .2s ease-out}\n.in-toast-item.is-out{opacity:0;transform:translateY(8px);transition:all .2s}.in-toast-item.tone-success{background:#1b7f3a}.in-toast-item.tone-error,.in-toast-item.tone-danger{background:#b3261e}.in-toast-item.tone-warning{background:#9a6700}.in-toast-item.tone-info{background:#0b63c4}\n@keyframes in-toast-in{from{opacity:0;transform:translateY(8px)}}@media (prefers-reduced-motion:reduce){.in-toast-item{animation:none}}\n\n/* ===== اختصارات النص (Nasij Text Shorthand): in-t-<رمز> — راجع TEXT_TOKENS في src/07-indsin.js ===== */\n.in-tx{display:inline}\n.in-t-h1,.in-t-h2,.in-t-h3,.in-t-h4,.in-t-h5,.in-t-h6,.in-t-h7{margin:0;display:block;color:var(--in-text)}\n.in-t-h1{font-size:2.5rem;font-weight:800;line-height:1.15}.in-t-h2{font-size:2rem;font-weight:700;line-height:1.2}.in-t-h3{font-size:1.6rem;font-weight:700;line-height:1.25}\n.in-t-h4{font-size:1.3rem;font-weight:600;line-height:1.3}.in-t-h5{font-size:1.125rem;font-weight:600;line-height:1.35}.in-t-h6{font-size:1rem;font-weight:600;line-height:1.4}\n.in-t-h7{font-size:.8rem;font-weight:600;letter-spacing:.06em;text-transform:uppercase;line-height:1.4}\n.in-t-g1{color:color-mix(in srgb,var(--in-text) 72%,transparent)}.in-t-g2{color:color-mix(in srgb,var(--in-text) 56%,transparent)}.in-t-g3{color:color-mix(in srgb,var(--in-text) 42%,transparent)}\n.in-t-g4{color:color-mix(in srgb,var(--in-text) 30%,transparent)}.in-t-g5{color:color-mix(in srgb,var(--in-text) 20%,transparent)}\n.in-t-A1{color:var(--in-primary)}.in-t-A2{color:var(--in-secondary,var(--in-primary))}.in-t-A3{color:var(--in-success,#2e7d32)}.in-t-A4{color:var(--in-warning,#b26a00)}\n.in-t-A5{color:var(--in-error,var(--in-danger,#c62828))}.in-t-A6{color:var(--in-info,#0b63c4)}.in-t-A7{color:var(--in-neutral,color-mix(in srgb,var(--in-text) 55%,transparent))}\n.in-t-A8{background:var(--in-primary);color:var(--in-on-primary,#fff);padding:0 .4em;border-radius:6px}\n.in-t-i1{font-style:italic}.in-t-i2{font-style:oblique 12deg}.in-t-i3{font-style:oblique 20deg}\n.in-t-t{font-weight:100}.in-t-l{font-weight:300}.in-t-r{font-weight:400}.in-t-m{font-weight:500}.in-t-sb{font-weight:600}.in-t-b{font-weight:700}.in-t-x{font-weight:800}.in-t-k{font-weight:900}\n.in-t-s{text-decoration:line-through}.in-t-u{text-decoration:underline;text-underline-offset:.15em}.in-t-o{text-decoration:overline}.in-t-s.in-t-u{text-decoration:line-through underline}\n.in-t-up{text-transform:uppercase}.in-t-cap{text-transform:capitalize}.in-t-sc{font-variant:small-caps}.in-t-mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}\n/* gen:text-tokens */\n.in-t-tip1{background:#e3f2fd;color:#0d47a1;border-radius:8px;padding:10px;display:block;border:1px solid #64b5f6;}\n.in-t-tip2{background:#e8f5e9;color:#1b5e20;border-radius:8px;padding:10px;display:block;border:1px solid #81c784;}\n.in-t-tip3{background:#fff8e1;color:#7a4f01;border-radius:8px;padding:10px;display:block;border:1px solid #ffca28;}\n.in-t-tip4{background:#ffebee;color:#b71c1c;border-radius:8px;padding:10px;display:block;border:1px solid #e57373;}\n.in-t-tip5{background:#eceff1;color:#263238;border-radius:8px;padding:10px;display:block;border:1px solid #90a4ae;}\n.in-t-tip6{background:#f3e5f5;color:#4a148c;border-radius:8px;padding:10px;display:block;border:1px solid #ba68c8;}\n.in-t-tip7{background:#e0f7fa;color:#006064;border-radius:8px;padding:10px;display:block;border:1px solid #4dd0e1;}\n.in-t-tip8{background:#fce4ec;color:#880e4f;border-radius:8px;padding:10px;display:block;border:1px solid #f06292;}\n.in-t-tip9{background:#f5f5f5;color:#424242;border-radius:8px;padding:10px;display:block;border:1px solid #bdbdbd;font-style:italic;}\n.in-t-dp1{text-shadow:0px 1px 1px #00000040;}\n.in-t-dp2{text-shadow:0px 2px 3px #00000045;}\n.in-t-dp3{text-shadow:0px 3px 5px #00000050;}\n.in-t-dp4{text-shadow:0px 4px 7px #00000055;}\n.in-t-dp5{text-shadow:0px 6px 10px #00000060;}\n.in-t-dp6{text-shadow:0px 8px 14px #00000070;}\n.in-t-dp7{text-shadow:0px 12px 20px #00000080;}\n.in-t-hl1{background:#fff176;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-hl2{background:#b9f6ca;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-hl3{background:#b3e5fc;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-hl4{background:#f8bbd0;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-hl5{background:#ffcc80;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-hl6{background:#e1bee7;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-hl7{background:#e0e0e0;color:#1a1a1a;border-radius:4px;padding:2px;display:inline-block;}\n.in-t-bx1{background:#00000000;color:var(--in-text);border-radius:8px;padding:10px;display:inline-block;border:1px solid var(--in-border,#8886);}\n.in-t-bx2{background:#80808022;color:var(--in-text);border-radius:8px;padding:10px;display:inline-block;}\n.in-t-bx3{background:#80808022;color:var(--in-text);border-radius:999px;padding:10px;display:inline-block;border:1px solid var(--in-border,#8886);}\n.in-t-bx4{background:#212121;color:#ffffff;border-radius:8px;padding:10px;display:inline-block;}\n.in-t-bx5{background:#00000000;color:var(--in-text);border-radius:8px;padding:10px;display:inline-block;border:1px dashed var(--in-primary);}\n.in-t-gr1{background:#1565c0;color:#ffffff;border-radius:12px;padding:14px;display:block;background:linear-gradient(90deg,#1565c0,#6a1b9a);}\n.in-t-gr2{background:#00695c;color:#ffffff;border-radius:12px;padding:14px;display:block;background:linear-gradient(90deg,#00695c,#2e7d32);}\n.in-t-gr3{background:#c62828;color:#ffffff;border-radius:12px;padding:14px;display:block;background:linear-gradient(90deg,#c62828,#ad1457);}\n.in-t-gr4{background:#e65100;color:#ffffff;border-radius:12px;padding:14px;display:block;background:linear-gradient(90deg,#e65100,#bf360c);}\n.in-t-gr5{background:#283593;color:#ffffff;border-radius:12px;padding:14px;display:block;background:linear-gradient(90deg,#283593,#00838f);}\n.in-t-gr6{background:#212121;color:#ffffff;border-radius:12px;padding:14px;display:block;background:linear-gradient(90deg,#212121,#546e7a);}\n.in-t-an1{display:inline-block;animation:in-an-fade-in 1s ease both;}\n.in-t-an2{display:inline-block;animation:in-an-slide-up .8s ease both;}\n.in-t-an3{display:inline-block;animation:in-an-zoom-in .6s ease both;}\n.in-t-an4{display:inline-block;animation:in-an-bounce 1.2s ease infinite;}\n.in-t-an5{display:inline-block;animation:in-an-shake .6s linear infinite;}\n.in-t-an6{display:inline-block;animation:in-an-pulse 1.4s ease-in-out infinite;}\n.in-t-an7{display:inline-block;animation:in-an-blink 1s steps(2,start) infinite;}\n.in-t-an8{display:inline-block;animation:in-an-glow 1.6s ease-in-out infinite alternate;}\n.in-t-an9{display:inline-block;animation:in-an-rainbow 3s linear infinite;}\n.in-t-fs1{font-size:10px;}\n.in-t-fs2{font-size:12px;}\n.in-t-fs3{font-size:14px;}\n.in-t-fs4{font-size:16px;}\n.in-t-fs5{font-size:20px;}\n.in-t-fs6{font-size:24px;}\n.in-t-fs7{font-size:32px;}\n.in-t-fs8{font-size:48px;}\n.in-t-fs9{font-size:64px;}\n.in-t-al1{display:block;text-align:start;}\n.in-t-al2{display:block;text-align:center;}\n.in-t-al3{display:block;text-align:end;}\n.in-button.in-t-btn1{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn1:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn1:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn1:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn7{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn7:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn7:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn7:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn13{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:transparent;color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn13:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn13:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn13:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn28{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn28:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 26%,transparent);}\n.in-button.in-t-btn28:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn28:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn34{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn34:hover:not(:disabled){transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);}\n.in-button.in-t-btn34:active:not(:disabled){transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);}\n.in-button.in-t-btn34:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn2{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-secondary,#8E8AA8);--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn2:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn2:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn2:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn8{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-secondary,#8E8AA8);--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn8:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn8:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn8:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn14{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-secondary,#8E8AA8);--bt-on:#fff;background:transparent;color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn14:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn14:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn14:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn29{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-secondary,#8E8AA8);--bt-on:#fff;background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn29:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 26%,transparent);}\n.in-button.in-t-btn29:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn29:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn35{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-secondary,#8E8AA8);--bt-on:#fff;background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn35:hover:not(:disabled){transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);}\n.in-button.in-t-btn35:active:not(:disabled){transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);}\n.in-button.in-t-btn35:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn3{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-success,#2EB872);--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn3:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn3:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn3:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn9{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-success,#2EB872);--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn9:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn9:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn9:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn15{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-success,#2EB872);--bt-on:#fff;background:transparent;color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn15:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn15:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn15:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn30{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-success,#2EB872);--bt-on:#fff;background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn30:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 26%,transparent);}\n.in-button.in-t-btn30:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn30:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn36{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-success,#2EB872);--bt-on:#fff;background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn36:hover:not(:disabled){transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);}\n.in-button.in-t-btn36:active:not(:disabled){transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);}\n.in-button.in-t-btn36:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn4{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-warning,#E5A100);--bt-on:#1a1a1a;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn4:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn4:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn4:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn10{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-warning,#E5A100);--bt-on:#1a1a1a;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn10:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn10:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn10:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn16{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-warning,#E5A100);--bt-on:#1a1a1a;background:transparent;color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn16:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn16:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn16:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn31{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-warning,#E5A100);--bt-on:#1a1a1a;background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn31:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 26%,transparent);}\n.in-button.in-t-btn31:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn31:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn37{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-warning,#E5A100);--bt-on:#1a1a1a;background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn37:hover:not(:disabled){transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);}\n.in-button.in-t-btn37:active:not(:disabled){transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);}\n.in-button.in-t-btn37:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn5{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-danger,#D14545);--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn5:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn5:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn5:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn11{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-danger,#D14545);--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn11:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn11:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn11:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn17{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-danger,#D14545);--bt-on:#fff;background:transparent;color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn17:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn17:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn17:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn32{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-danger,#D14545);--bt-on:#fff;background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn32:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 26%,transparent);}\n.in-button.in-t-btn32:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn32:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn38{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-danger,#D14545);--bt-on:#fff;background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn38:hover:not(:disabled){transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);}\n.in-button.in-t-btn38:active:not(:disabled){transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);}\n.in-button.in-t-btn38:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn6{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-info,#2F7DC4);--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn6:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn6:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn6:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn12{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-info,#2F7DC4);--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn12:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn12:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn12:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn18{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-info,#2F7DC4);--bt-on:#fff;background:transparent;color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn18:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn18:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn18:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn33{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-info,#2F7DC4);--bt-on:#fff;background:color-mix(in srgb,var(--bt) 16%,transparent);color:var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn33:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 26%,transparent);}\n.in-button.in-t-btn33:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn33:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn39{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-info,#2F7DC4);--bt-on:#fff;background:var(--bt);color:var(--bt-on);box-shadow:0 4px 12px color-mix(in srgb,var(--bt) 45%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn39:hover:not(:disabled){transform:translateY(-1px);box-shadow:0 8px 18px color-mix(in srgb,var(--bt) 50%,transparent);}\n.in-button.in-t-btn39:active:not(:disabled){transform:translateY(1px);box-shadow:0 2px 6px color-mix(in srgb,var(--bt) 40%,transparent);}\n.in-button.in-t-btn39:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn40{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-neutral,#8B899C);--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn40:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn40:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn40:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn48{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-neutral,#8B899C);--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn48:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn48:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn48:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn41{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#212121;--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn41:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn41:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn41:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn49{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#212121;--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn49:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn49:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn49:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn42{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#607D8B;--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn42:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn42:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn42:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn50{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#607D8B;--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn50:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn50:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn50:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn43{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#E91E63;--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn43:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn43:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn43:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn51{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#E91E63;--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn51:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn51:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn51:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn44{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#8E24AA;--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn44:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn44:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn44:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn52{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#8E24AA;--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn52:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn52:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn52:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn45{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#00897B;--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn45:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn45:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn45:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn53{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#00897B;--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn53:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn53:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn53:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn46{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#FB8C00;--bt-on:#1a1a1a;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn46:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn46:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn46:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn54{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#FB8C00;--bt-on:#1a1a1a;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn54:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn54:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn54:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn47{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#3949AB;--bt-on:#fff;background:var(--bt);color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn47:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn47:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn47:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn55{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:#3949AB;--bt-on:#fff;background:transparent;color:var(--bt);box-shadow:inset 0 0 0 1.5px var(--bt);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn55:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 12%,transparent);}\n.in-button.in-t-btn55:active:not(:disabled){background:color-mix(in srgb,var(--bt) 22%,transparent);transform:translateY(1px);}\n.in-button.in-t-btn55:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn19{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:none;min-height:0;padding:0 2px;color:var(--bt);text-decoration:underline;text-underline-offset:3px;}\n.in-button.in-t-btn19:hover:not(:disabled){opacity:.8;}\n.in-button.in-t-btn19:active:not(:disabled){opacity:.65;}\n.in-button.in-t-btn19:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn20{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:linear-gradient(135deg,var(--bt),color-mix(in srgb,var(--bt) 55%,var(--in-secondary,#8E8AA8)));color:var(--bt-on);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn20:hover:not(:disabled){filter:brightness(1.1);}\n.in-button.in-t-btn20:active:not(:disabled){filter:brightness(.92);transform:translateY(1px);}\n.in-button.in-t-btn20:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn21{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;--bt:var(--in-primary,#6C5CE7);--bt-on:#fff;background:color-mix(in srgb,var(--bt) 18%,transparent);color:var(--bt);-webkit-backdrop-filter:blur(8px);backdrop-filter:blur(8px);box-shadow:inset 0 0 0 1px color-mix(in srgb,var(--bt) 35%,transparent);transition:filter .15s,background .15s,box-shadow .15s,transform .08s;}\n.in-button.in-t-btn21:hover:not(:disabled){background:color-mix(in srgb,var(--bt) 28%,transparent);}\n.in-button.in-t-btn21:active:not(:disabled){transform:translateY(1px);}\n.in-button.in-t-btn21:focus-visible{outline-color:var(--bt);}\n.in-button.in-t-btn22{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;border-radius:999px;}\n.in-button.in-t-btn23{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;border-radius:0;}\n.in-button.in-t-btn24{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;min-height:28px;padding:0 10px;font-size:12px;}\n.in-button.in-t-btn25{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;min-height:34px;padding:0 12px;font-size:13px;}\n.in-button.in-t-btn26{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;min-height:52px;padding:0 20px;font-size:18px;}\n.in-button.in-t-btn27{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;min-height:60px;padding:0 26px;font-size:20px;}\n.in-button.in-t-btn56{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;display:flex;width:100%;}\n.in-button.in-t-btn57{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;border-radius:50%;aspect-ratio:1;padding:0;min-width:44px;}\n.in-button.in-t-btn58{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;border-radius:16px;}\n.in-button.in-t-btn59{display:inline-flex;align-items:center;justify-content:center;gap:.4em;font-weight:600;border-radius:24px;}\n@keyframes in-an-fade-in{from{opacity:0}}\n@keyframes in-an-slide-up{from{opacity:0;transform:translateY(12px)}}\n@keyframes in-an-zoom-in{from{opacity:0;transform:scale(.6)}}\n@keyframes in-an-bounce{50%{transform:translateY(-6px)}}\n@keyframes in-an-shake{25%{transform:translateX(-3px)}75%{transform:translateX(3px)}}\n@keyframes in-an-pulse{50%{transform:scale(1.08)}}\n@keyframes in-an-blink{to{visibility:hidden}}\n@keyframes in-an-glow{from{text-shadow:0 0 2px currentColor}to{text-shadow:0 0 14px currentColor}}\n@keyframes in-an-rainbow{to{filter:hue-rotate(360deg)}}\n@media (prefers-reduced-motion:reduce){.in-t-an1,.in-t-an2,.in-t-an3,.in-t-an4,.in-t-an5,.in-t-an6,.in-t-an7,.in-t-an8,.in-t-an9{animation:none}.in-button.in-t-btn1,.in-button.in-t-btn2,.in-button.in-t-btn3,.in-button.in-t-btn4,.in-button.in-t-btn5,.in-button.in-t-btn6,.in-button.in-t-btn7,.in-button.in-t-btn8,.in-button.in-t-btn9,.in-button.in-t-btn10,.in-button.in-t-btn11,.in-button.in-t-btn12,.in-button.in-t-btn13,.in-button.in-t-btn14,.in-button.in-t-btn15,.in-button.in-t-btn16,.in-button.in-t-btn17,.in-button.in-t-btn18,.in-button.in-t-btn19,.in-button.in-t-btn20,.in-button.in-t-btn21,.in-button.in-t-btn22,.in-button.in-t-btn23,.in-button.in-t-btn24,.in-button.in-t-btn25,.in-button.in-t-btn26,.in-button.in-t-btn27,.in-button.in-t-btn28,.in-button.in-t-btn29,.in-button.in-t-btn30,.in-button.in-t-btn31,.in-button.in-t-btn32,.in-button.in-t-btn33,.in-button.in-t-btn34,.in-button.in-t-btn35,.in-button.in-t-btn36,.in-button.in-t-btn37,.in-button.in-t-btn38,.in-button.in-t-btn39,.in-button.in-t-btn40,.in-button.in-t-btn41,.in-button.in-t-btn42,.in-button.in-t-btn43,.in-button.in-t-btn44,.in-button.in-t-btn45,.in-button.in-t-btn46,.in-button.in-t-btn47,.in-button.in-t-btn48,.in-button.in-t-btn49,.in-button.in-t-btn50,.in-button.in-t-btn51,.in-button.in-t-btn52,.in-button.in-t-btn53,.in-button.in-t-btn54,.in-button.in-t-btn55,.in-button.in-t-btn56,.in-button.in-t-btn57,.in-button.in-t-btn58,.in-button.in-t-btn59{transition:none}}\n/* end:text-tokens */\n";

/* ===== 01-lexer.js ===== */
// ============================================================================
//  RinWeb — 01 المحلّل المفرداتي (Lexer)
//  نصوص Rin داخلياً «سلاسل بايتات» (كل محرف JS = بايت UTF-8) كما في المفسّر الأصلي،
//  فتتطابق len/substr/indexOf/ord بايتاً ببايت. الحدود (DOM/الطباعة) تفكّ الترميز.
// ============================================================================
const ASCII = /^[\x00-\x7f]*$/;
const U = {
  enc(s) {
    s = String(s); if (ASCII.test(s)) return s;
    try { return unescape(encodeURIComponent(s)); }
    catch (_) { const b = new TextEncoder().encode(s); let o = ''; for (let i = 0; i < b.length; i++) o += String.fromCharCode(b[i]); return o; }
  },
  dec(s) {
    if (ASCII.test(s)) return s;
    try { return decodeURIComponent(escape(s)); }
    catch (_) {
      const b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i) & 255;
      return new TextDecoder('utf-8').decode(b);
    }
  },
  isAscii(s) { return ASCII.test(s); },
};

class RinError extends Error {
  constructor(code, msg, line, value) {
    super(code ? '[' + code + '] ' + msg : msg);
    this.name = 'RinError'; this.code = code || ''; this.rawMessage = msg; this.line = line || 0; this.value = value;
    this.isThrow = code === '';
  }
}

const KEYWORDS = new Set(['let','fun','if','else','while','for','in','return','break','continue','try','catch','finally','throw',
  'print','true','false','nil','and','or','not','import']);
const OPS3 = ['...'];
const OPS2 = ['==','!=','<=','>=','+=','-=','*=','/=','%=','++','--','=>'];
const OPS1 = '+-*/%()[]{},;:.?=<>!@';

function isIdStart(c) { return (c >= 65 && c <= 90) || (c >= 97 && c <= 122) || c === 95 || c >= 128; }
function isIdPart(c) { return isIdStart(c) || (c >= 48 && c <= 57); }
function isDigit(c) { return c >= 48 && c <= 57; }

/** يحوّل نصاً (بايتات) إلى مصفوفة رموز {k,v,line,pos} */
function lex(src, file) {
  const toks = []; let i = 0, line = 1; const n = src.length;
  const err = (m, l) => new RinError('E0011', m, l || line);
  while (i < n) {
    const c = src.charCodeAt(i);
    if (c === 10) { line++; i++; continue; }
    if (c === 32 || c === 9 || c === 13) { i++; continue; }
    if (c === 47 && src.charCodeAt(i + 1) === 47) { while (i < n && src.charCodeAt(i) !== 10) i++; continue; }
    if (c === 47 && src.charCodeAt(i + 1) === 42) {
      i += 2; while (i < n && !(src.charCodeAt(i) === 42 && src.charCodeAt(i + 1) === 47)) { if (src.charCodeAt(i) === 10) line++; i++; }
      i += 2; continue;
    }
    const start = i, sl = line;
    if (isDigit(c)) {
      while (i < n && (isDigit(src.charCodeAt(i)) || src.charCodeAt(i) === 95)) i++;
      if (src[i] === '.' && isDigit(src.charCodeAt(i + 1))) { i++; while (i < n && isDigit(src.charCodeAt(i))) i++; }
      if ((src[i] === 'e' || src[i] === 'E') && (isDigit(src.charCodeAt(i + 1)) || ((src[i + 1] === '+' || src[i + 1] === '-') && isDigit(src.charCodeAt(i + 2))))) {
        i += 2; while (i < n && isDigit(src.charCodeAt(i))) i++;
      }
      toks.push({ k: 'num', v: parseFloat(src.slice(start, i).replace(/_/g, '')), line: sl, pos: start }); continue;
    }
    if (isIdStart(c)) {
      while (i < n && isIdPart(src.charCodeAt(i))) i++;
      const w = src.slice(start, i);
      toks.push({ k: KEYWORDS.has(w) ? 'kw' : 'id', v: w, line: sl, pos: start }); continue;
    }
    if (c === 34) { // "..."
      i++; let out = '';
      while (i < n && src.charCodeAt(i) !== 34) {
        let ch = src[i];
        if (ch === '\n') line++;
        if (ch === '\\') {
          i++; const e = src[i];
          switch (e) {
            case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
            case '0': out += '\0'; break; case '\\': out += '\\'; break; case '"': out += '"'; break; case "'": out += "'"; break;
            case 'x': out += String.fromCharCode(parseInt(src.substr(i + 1, 2), 16)); i += 2; break;
            case 'u': {
              let cp;
              if (src[i + 1] === '{') { const e2 = src.indexOf('}', i); cp = parseInt(src.slice(i + 2, e2), 16); i = e2; }
              else { cp = parseInt(src.substr(i + 1, 4), 16); i += 4; }
              if (!(cp >= 0 && cp <= 0x10FFFF)) { out += '\\u'; break; }
              if (cp >= 0xD800 && cp <= 0xDBFF && src[i + 1] === '\\' && src[i + 2] === 'u') {
                const lo = parseInt(src.substr(i + 3, 4), 16);
                if (lo >= 0xDC00 && lo <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); i += 6; }
              }
              out += U.enc(String.fromCodePoint(cp)); break;
            }
            default: out += '\\' + (e === undefined ? '' : e);
          }
          i++; continue;
        }
        out += ch; i++;
      }
      if (i >= n) throw err('unterminated string', sl);
      i++; toks.push({ k: 'str', v: out, line: sl, pos: start }); continue;
    }
    if (c === 96) { // `raw`
      i++; const s0 = i; while (i < n && src.charCodeAt(i) !== 96) { if (src.charCodeAt(i) === 10) line++; i++; }
      if (i >= n) throw err('unterminated raw string', sl);
      toks.push({ k: 'str', v: src.slice(s0, i), line: sl, pos: start }); i++; continue;
    }
    const t3 = src.substr(i, 3), t2 = src.substr(i, 2);
    if (OPS3.includes(t3)) { toks.push({ k: 'op', v: t3, line: sl, pos: start }); i += 3; continue; }
    if (OPS2.includes(t2)) { toks.push({ k: 'op', v: t2, line: sl, pos: start }); i += 2; continue; }
    if (OPS1.includes(src[i])) { toks.push({ k: 'op', v: src[i], line: sl, pos: start }); i++; continue; }
    throw new RinError('E0011', 'unexpected character `' + U.dec(src[i]) + '`', line);
  }
  toks.push({ k: 'eof', v: '<eof>', line, pos: n });
  return toks;
}

/* ===== 02-parser.js ===== */
// ============================================================================
//  RinWeb — 02 المحلّل النحوي (Parser) → شجرة AST
// ============================================================================
class Parser {
  constructor(toks, file) { this.t = toks; this.p = 0; this.file = file || '<rin>'; }
  get cur() { return this.t[this.p]; }
  peek(o = 1) { return this.t[Math.min(this.p + o, this.t.length - 1)]; }
  err(msg, tok) { tok = tok || this.cur; return new RinError('E0012', msg, tok.line); }
  isOp(v) { const c = this.cur; return c.k === 'op' && c.v === v; }
  isKw(v) { const c = this.cur; return c.k === 'kw' && c.v === v; }
  eatOp(v) { if (this.isOp(v)) { this.p++; return true; } return false; }
  eatKw(v) { if (this.isKw(v)) { this.p++; return true; } return false; }
  needOp(v, what) {
    if (!this.isOp(v)) throw this.err(what || ("Expected '" + v + "'") + (this.cur.k === 'eof' ? '' : ' — found `' + U.dec(String(this.cur.v)) + '`'));
    return this.t[this.p++];
  }
  semi(what) {
    if (this.eatOp(';')) return;
    if (this.isOp('}') || this.cur.k === 'eof') return; // تساهل عند آخر عبارة في كتلة/ملف
    throw this.err("Expected ';' after " + what + ' — found `' + U.dec(String(this.cur.v)) + '`');
  }
  ident(what) {
    const c = this.cur;
    if (c.k === 'id') { this.p++; return c.v; }
    throw this.err('Expected ' + (what || 'identifier') + ' — found `' + U.dec(String(c.v)) + '`');
  }

  program() { const body = []; while (this.cur.k !== 'eof') body.push(this.statement()); return { t: 'prog', body }; }

  block() {
    const open = this.needOp('{', "Expected '{'");
    const body = [];
    while (!this.isOp('}')) { if (this.cur.k === 'eof') throw this.err("Expected '}' to close block opened at line " + open.line); body.push(this.statement()); }
    this.p++;
    return { t: 'block', body, line: open.line };
  }

  statement() {
    const c = this.cur, line = c.line;
    if (c.k === 'op') {
      if (c.v === '{') return this.block();
      if (c.v === ';') { this.p++; return { t: 'block', body: [], line }; }
      if (c.v === '@') return this.atStmt();
    }
    if (c.k === 'kw') {
      switch (c.v) {
        case 'let': return this.letStmt();
        case 'fun': if (this.peek().k === 'id') return this.funDecl(); break;
        case 'if': return this.ifStmt();
        case 'while': { this.p++; this.needOp('('); const cond = this.expr(); this.needOp(')'); return { t: 'while', cond, body: this.statement(), line }; }
        case 'for': return this.forStmt();
        case 'return': { this.p++; let e = null; if (!this.isOp(';') && !this.isOp('}')) e = this.expr(); this.semi('return'); return { t: 'ret', e, line }; }
        case 'break': this.p++; this.semi('break'); return { t: 'brk', line };
        case 'continue': this.p++; this.semi('continue'); return { t: 'cont', line };
        case 'throw': { this.p++; const e = this.expr(); this.semi('throw'); return { t: 'throw', e, line }; }
        case 'try': return this.tryStmt();
        case 'print': {
          this.p++; const args = [];
          if (!this.isOp(';')) { do { args.push(this.expr()); } while (this.eatOp(',')); }
          this.semi('print statement'); return { t: 'print', args, line };
        }
        case 'import': { this.p++; const s = this.cur; if (s.k !== 'str') throw this.err('Expected path string after import'); this.p++; this.semi('import'); return { t: 'import', path: s.v, line }; }
      }
    }
    const e = this.expr();
    this.semi('expression');
    return { t: 'expr', e, line };
  }

  // @import "piano";  /  @import "./a.pia";   — بقية توجيهات @ تُتجاهَل حتى نهاية السطر الحالي (الحاويات خارج نطاق النواة)
  atStmt() {
    const at = this.cur; this.p++;
    const w = this.cur;
    if (w.k === 'id' && w.v === 'import' || w.k === 'kw' && w.v === 'import') {
      this.p++; const s = this.cur;
      if (s.k !== 'str') throw this.err('Expected library name after @import');
      this.p++; this.semi('@import'); return { t: 'import', path: s.v, line: at.line };
    }
    throw new RinError('E0012', 'directive `@' + U.dec(String(w.v)) + '` is not supported by the RinWeb core engine', at.line);
  }

  letStmt() {
    const line = this.cur.line; this.p++;
    const name = this.ident('variable name');
    let init = null; if (this.eatOp('=')) init = this.expr();
    this.semi('let declaration'); return { t: 'let', name, init, line };
  }

  funDecl() {
    const line = this.cur.line; this.p++;
    const name = this.ident('function name');
    const f = this.funRest(name, line);
    return { t: 'fundecl', name, fn: f, line };
  }
  funRest(name, line) {
    this.needOp('(');
    const params = [];
    if (!this.isOp(')')) { do { params.push(this.ident('parameter name')); } while (this.eatOp(',')); }
    this.needOp(')');
    const body = this.block();
    return { t: 'fn', name: name || '', params, body, line };
  }

  ifStmt() {
    const line = this.cur.line; this.p++;
    this.needOp('('); const cond = this.expr(); this.needOp(')');
    const then = this.statement(); let els = null;
    if (this.eatKw('else')) els = this.isKw('if') ? this.ifStmt() : this.statement();
    return { t: 'if', cond, then, els, line };
  }

  forStmt() {
    const line = this.cur.line; this.p++;
    const paren = this.eatOp('(');
    // for (let x in e)  /  for x in e
    const isLet = this.isKw('let');
    const save = this.p;
    if (isLet) this.p++;
    if (this.cur.k === 'id' && this.peek().k === 'kw' && this.peek().v === 'in') {
      const name = this.cur.v; this.p += 2;
      const iter = this.expr(); if (paren) this.needOp(')');
      return { t: 'forin', name, iter, body: this.statement(), line };
    }
    this.p = save;
    if (!paren) throw this.err("Expected '(' after for");
    let init = null, cond = null, step = null;
    if (!this.isOp(';')) { init = this.isKw('let') ? this.letStmt() : (() => { const e = this.expr(); this.semi('for init'); return { t: 'expr', e, line }; })(); }
    else this.p++;
    if (!this.isOp(';')) cond = this.expr(); this.needOp(';');
    if (!this.isOp(')')) step = this.expr(); this.needOp(')');
    return { t: 'for', init, cond, step, body: this.statement(), line };
  }

  tryStmt() {
    const line = this.cur.line; this.p++;
    const body = this.block(); let name = null, handler = null, fin = null;
    if (this.eatKw('catch')) {
      if (this.eatOp('(')) { name = this.ident('catch variable'); this.needOp(')'); } else if (this.cur.k === 'id') name = this.ident();
      handler = this.block();
    }
    if (this.eatKw('finally')) fin = this.block();
    if (!handler && !fin) throw this.err("Expected 'catch' after try block");
    return { t: 'try', body, name, handler, fin, line };
  }

  // ---------------------------------------------------------------- تعابير
  expr() { return this.assignment(); }

  assignment() {
    const left = this.ternary();
    const c = this.cur;
    if (c.k === 'op') {
      if (c.v === '=' || c.v === '+=' || c.v === '-=' || c.v === '*=' || c.v === '/=' || c.v === '%=') {
        if (left.t !== 'var' && left.t !== 'idx' && left.t !== 'mem') throw this.err('Invalid assignment target', c);
        this.p++; const value = this.assignment();
        return { t: 'assign', target: left, op: c.v, value, line: c.line };
      }
      if (c.v === '++' || c.v === '--') {
        if (left.t !== 'var' && left.t !== 'idx' && left.t !== 'mem') throw this.err('Invalid increment target', c);
        this.p++; return { t: 'assign', target: left, op: c.v === '++' ? '+=' : '-=', value: { t: 'num', v: 1, line: c.line }, line: c.line };
      }
    }
    return left;
  }

  ternary() {
    const c = this.logicOr();
    if (this.isOp('?')) {
      const line = this.cur.line; this.p++;
      const a = this.assignment(); this.needOp(':', "Expected ':' in conditional expression"); const b = this.assignment();
      return { t: 'cond', c, a, b, line };
    }
    return c;
  }
  logicOr() { let l = this.logicAnd(); while (this.isKw('or')) { const line = this.cur.line; this.p++; l = { t: 'log', op: 'or', l, r: this.logicAnd(), line }; } return l; }
  logicAnd() { let l = this.equality(); while (this.isKw('and')) { const line = this.cur.line; this.p++; l = { t: 'log', op: 'and', l, r: this.equality(), line }; } return l; }
  equality() {
    let l = this.comparison();
    while (this.isOp('==') || this.isOp('!=')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.comparison(), line: o.line }; }
    return l;
  }
  comparison() {
    let l = this.term();
    while (this.isOp('<') || this.isOp('<=') || this.isOp('>') || this.isOp('>=')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.term(), line: o.line }; }
    return l;
  }
  term() {
    let l = this.factor();
    while (this.isOp('+') || this.isOp('-')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.factor(), line: o.line }; }
    return l;
  }
  factor() {
    let l = this.unary();
    while (this.isOp('*') || this.isOp('/') || this.isOp('%')) { const o = this.cur; this.p++; l = { t: 'bin', op: o.v, l, r: this.unary(), line: o.line }; }
    return l;
  }
  unary() {
    const c = this.cur;
    if (c.k === 'op' && (c.v === '!' || c.v === '-')) { this.p++; return { t: 'un', op: c.v, e: this.unary(), line: c.line }; }
    if (c.k === 'kw' && c.v === 'not') { this.p++; return { t: 'un', op: '!', e: this.unary(), line: c.line }; }
    return this.postfix();
  }
  postfix() {
    let e = this.primary();
    for (;;) {
      const c = this.cur;
      if (c.k !== 'op') break;
      if (c.v === '(') {
        this.p++; const args = [];
        if (!this.isOp(')')) { do { args.push(this.expr()); } while (this.eatOp(',')); }
        this.needOp(')', "Expected ')' after arguments");
        e = { t: 'call', f: e, args, line: c.line };
      } else if (c.v === '[') {
        this.p++; const i = this.expr(); this.needOp(']', "Expected ']' after index");
        e = { t: 'idx', o: e, i, line: c.line };
      } else if (c.v === '.') {
        this.p++; const n = this.cur;
        if (n.k !== 'id' && n.k !== 'kw') throw this.err('Expected property name after `.`');
        this.p++; e = { t: 'mem', o: e, name: n.v, line: c.line };
      } else break;
    }
    return e;
  }
  primary() {
    const c = this.cur, line = c.line;
    switch (c.k) {
      case 'num': this.p++; return { t: 'num', v: c.v, line };
      case 'str': this.p++; return { t: 'str', v: c.v, line };
      case 'id': this.p++; return { t: 'var', name: c.v, line };
      case 'kw':
        if (c.v === 'true' || c.v === 'false') { this.p++; return { t: 'bool', v: c.v === 'true', line }; }
        if (c.v === 'nil') { this.p++; return { t: 'nil', line }; }
        if (c.v === 'fun') { this.p++; return this.funRest('', line); }
        break;
      case 'op':
        if (c.v === '(') { this.p++; const e = this.expr(); this.needOp(')', "Expected ')' after expression"); return e; }
        if (c.v === '[') {
          this.p++; const items = [];
          if (!this.isOp(']')) { do { if (this.isOp(']')) break; items.push(this.expr()); } while (this.eatOp(',')); }
          this.needOp(']', "Expected ']' after list"); return { t: 'arr', items, line };
        }
        if (c.v === '{') {
          this.p++; const entries = [];
          if (!this.isOp('}')) {
            do {
              if (this.isOp('}')) break;
              let k;
              if ((this.cur.k === 'id' || this.cur.k === 'kw') && this.peek().k === 'op' && this.peek().v === ':') { k = { t: 'str', v: this.cur.v, line: this.cur.line }; this.p++; }
              else k = this.expr();
              this.needOp(':', "Expected ':' after map key"); entries.push([k, this.expr()]);
            } while (this.eatOp(','));
          }
          this.needOp('}', "Expected '}' after map"); return { t: 'map', entries, line };
        }
    }
    throw new RinError('E0013', 'expected expression — found `' + U.dec(String(c.v)) + '`', line);
  }
}

function parse(src, file) { return new Parser(lex(src, file), file).program(); }

/* ===== 03-runtime.js ===== */
// ============================================================================
//  RinWeb — 03 قيم وأنواع وتنسيق وعوامل + المكتبة القياسية
//  قيم: number | string(بايتات) | boolean | null(nil) | Array | RMap | function
// ============================================================================
class RMap extends Map {}   // قاموس Rin يحفظ ترتيب الإدخال
const NIL = null;
const isMap = v => v instanceof RMap;

function rtype(v) {
  if (v === null || v === undefined) return 'nil';
  switch (typeof v) { case 'number': return 'number'; case 'string': return 'string'; case 'boolean': return 'bool'; case 'function': return 'function'; }
  if (Array.isArray(v)) return 'array';
  if (v instanceof RMap) return 'map';
  return 'object';
}

function numStr(n) {
  if (Number.isNaN(n)) return 'nan';
  if (!Number.isFinite(n)) return n < 0 ? '-inf' : 'inf';
  if (Number.isInteger(n) && Math.abs(n) < 1e15) return n === 0 ? '0' : String(n);
  if (n === 0) return '0';
  const ex = n.toExponential(5); const m = /^(-?\d)\.?(\d*)e([+-]\d+)$/.exec(ex);
  const e = parseInt(m[3], 10);
  if (e < -4 || e >= 6) {
    let frac = m[2].replace(/0+$/, ''); const sgn = e < 0 ? '-' : '+'; const ae = Math.abs(e);
    return m[1] + (frac ? '.' + frac : '') + 'e' + sgn + (ae < 10 ? '0' + ae : ae);
  }
  let s = n.toFixed(Math.max(0, 5 - e));
  if (s.indexOf('.') >= 0) s = s.replace(/0+$/, '').replace(/\.$/, '');
  return s;
}

function quote(s) {
  let o = '"';
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    o += c === '"' ? '\\"' : c === '\\' ? '\\\\' : c === '\n' ? '\\n' : c === '\t' ? '\\t' : c === '\r' ? '\\r' : c;
  }
  return o + '"';
}

/** نص قيمة كما تطبعه print داخل الحاويات (النصوص بين علامات اقتباس) */
function show(v, depth) {
  depth = depth || 0;
  if (depth > 40) return '...';
  switch (rtype(v)) {
    case 'nil': return 'nil';
    case 'number': return numStr(v);
    case 'string': return quote(v);
    case 'bool': return v ? 'true' : 'false';
    case 'function': return '<function' + (v.rinName ? ' ' + v.rinName : '') + '>';
    case 'array': return '[' + v.map(x => show(x, depth + 1)).join(', ') + ']';
    case 'map': { const p = []; for (const [k, x] of v) p.push(quote(String(k)) + ': ' + show(x, depth + 1)); return '{' + p.join(', ') + '}'; }
  }
  return String(v);
}
/** تحويل إلى نص للدمج/str/print: النص الخام كما هو */
function strv(v) { return typeof v === 'string' ? v : show(v); }

function equals(a, b) {
  if (a === b) return true;
  if (a === null || b === null || a === undefined || b === undefined) return false;
  const ta = rtype(a); if (ta !== rtype(b)) return false;
  if (ta === 'array') { if (a.length !== b.length) return false; for (let i = 0; i < a.length; i++) if (!equals(a[i], b[i])) return false; return true; }
  if (ta === 'map') { if (a.size !== b.size) return false; for (const [k, x] of a) { if (!b.has(k) || !equals(x, b.get(k))) return false; } return true; }
  return false;
}
function truthy(v) { return !(v === null || v === undefined || v === false || v === 0); }

const R = {   // حالة بيئة التشغيل المشتركة بين المفسّر والمصرِّف
  line: 0, file: '<rin>',
  out: (s) => { if (typeof console !== 'undefined') console.log(U.dec(s)); },
  fs: new Map(),                 // نظام ملفات افتراضي (writeFile/readFile) داخل المتصفح
  onWrite: null,                 // خطاف عند writeFile(path, data)
  libs: Object.create(null),     // اسم/مسار → مصدر مكتبة (مثل piano)
  libLoaders: Object.create(null), // اسم مكتبة → دالة async تُرجع المصدر
  importMap: Object.create(null),// dir\0path → مفتاح في libs
  fetchSync: null,
};
const rerr = (code, msg, line) => new RinError(code, msg, line === undefined ? R.line : line);
const tname = v => rtype(v);

function needNum(op, a, b, line) {
  if (typeof a !== 'number') throw rerr('E0004', 'operator `' + op + '` requires two numbers, but found a `' + tname(a) + '`', line);
  if (typeof b !== 'number') throw rerr('E0004', 'operator `' + op + '` requires two numbers, but found a `' + tname(b) + '`', line);
}
function binop(op, a, b, line) {
  switch (op) {
    case '+':
      if (typeof a === 'number' && typeof b === 'number') return a + b;
      if (typeof a === 'string' || typeof b === 'string') return strv(a) + strv(b);
      if (Array.isArray(a) && Array.isArray(b)) return a.concat(b);
      needNum('+', a, b, line);
    case '-': needNum('-', a, b, line); return a - b;
    case '*': needNum('*', a, b, line); return a * b;
    case '/': needNum('/', a, b, line); if (b === 0) throw rerr('E0035', 'division by zero', line); return a / b;
    case '%': needNum('%', a, b, line); if (b === 0) throw rerr('E0035', 'division by zero', line); return a % b;
    case '<': needNum('<', a, b, line); return a < b;
    case '<=': needNum('<=', a, b, line); return a <= b;
    case '>': needNum('>', a, b, line); return a > b;
    case '>=': needNum('>=', a, b, line); return a >= b;
    case '==': return equals(a, b);
    case '!=': return !equals(a, b);
  }
  throw rerr('E0004', 'unknown operator ' + op, line);
}
function unop(op, v, line) {
  if (op === '!') return !truthy(v);
  if (typeof v !== 'number') throw rerr('E0004', 'unary `-` operand must be a number, found `' + tname(v) + '`', line);
  return -v;
}
function getIndex(o, i, line) {
  if (Array.isArray(o)) {
    if (typeof i !== 'number' || !Number.isInteger(i)) throw rerr('E0004', 'array index must be an integer, found `' + tname(i) + '`', line);
    if (i < 0 || i >= o.length) throw rerr('E0021', 'index out of range: ' + i, line);
    return o[i];
  }
  if (o instanceof RMap) { const v = o.get(typeof i === 'string' ? i : strv(i)); return v === undefined ? null : v; }
  if (typeof o === 'string') {
    if (typeof i !== 'number' || i < 0 || i >= o.length || !Number.isInteger(i)) throw rerr('E0021', 'index out of range: ' + strv(i), line);
    return o[i];
  }
  if (isForeign(o)) return fromJS(o[U.dec(strv(i))]);
  throw rerr('E0004', 'cannot index a value of type `' + tname(o) + '`', line);
}
function setIndex(o, i, v, line) {
  if (Array.isArray(o)) {
    if (typeof i !== 'number' || !Number.isInteger(i)) throw rerr('E0004', 'array index must be an integer, found `' + tname(i) + '`', line);
    if (i < 0 || i >= o.length) throw rerr('E0021', 'index out of range: ' + i, line);
    o[i] = v; return v;
  }
  if (o instanceof RMap) { o.set(typeof i === 'string' ? i : strv(i), v); return v; }
  if (isForeign(o)) { o[U.dec(strv(i))] = toJS(v); return v; }
  throw rerr('E0004', 'cannot assign by index into a value of type `' + tname(o) + '`', line);
}
// ---- تشغيل بيني مع كائنات JS الخارجية (حاويات indsin، عناصر DOM...) مع تحويل القيم
function fromJS(v) {
  if (v === null || v === undefined) return null;
  switch (typeof v) {
    case 'string': return U.enc(v);
    case 'function': return function (...a) { return fromJS(v.apply(null, a.map(toJS))); };
    case 'object':
      if (Array.isArray(v)) return v.map(fromJS);
      if (v instanceof RMap) return v;
      { const pr = Object.getPrototypeOf(v); if (pr !== Object.prototype && pr !== null) return v; }   // DOM/Event/كائنات صنفية تبقى خارجية
      { const m = new RMap(); for (const k of Object.keys(v)) m.set(U.enc(k), fromJS(v[k])); return m; }
  }
  return v;
}
function toJS(v) {
  if (v === null || v === undefined) return null;
  switch (typeof v) {
    case 'string': return U.dec(v);
    case 'function': return v;
    case 'object':
      if (Array.isArray(v)) return v.map(toJS);
      if (v instanceof RMap) { const o = {}; for (const [k, x] of v) o[U.dec(String(k))] = toJS(x); return o; }
  }
  return v;
}
const isForeign = o => o !== null && typeof o === 'object' && !Array.isArray(o) && !(o instanceof RMap);
function getMember(o, name, line) {
  if (o instanceof RMap) { const v = o.get(name); return v === undefined ? null : v; }
  if (isForeign(o)) { const k = U.dec(name), v = o[k]; return typeof v === 'function' ? function (...a) { return fromJS(v.apply(o, a.map(toJS))); } : fromJS(v); }
  throw rerr('E0004', 'cannot read property `' + U.dec(name) + '` of a value of type `' + tname(o) + '`', line);
}
function callv(f, args, line, name) {
  if (typeof f !== 'function') throw rerr('E0006', '`' + (name || show(f)) + '` is not a function', line);
  return f.apply(null, args);
}
function iterOf(v, line) {
  if (Array.isArray(v)) return v.slice();
  if (v instanceof RMap) return Array.from(v.keys());
  if (typeof v === 'string') return v.split('');
  throw rerr('E0004', 'cannot iterate over a value of type `' + tname(v) + '`', line);
}
function mkMap(obj) { const m = new RMap(); if (obj) for (const k of Object.keys(obj)) m.set(U.enc(k), obj[k]); return m; }

// ---------------------------------------------------------------- المكتبة القياسية
const B = Object.create(null);
function def(name, arity, fn) { fn.rinName = name; fn.arity = arity; fn.builtin = true; B[name] = fn; return fn; }
const need = (name, cond, msg) => { if (!cond) throw rerr('E0004', "'" + name + "' " + msg); };
const num1 = (name, f) => def(name, 1, (x) => { need(name, typeof x === 'number', 'expects a number but got ' + tname(x)); return f(x); });

def('len', 1, (x) => {
  if (typeof x === 'string' || Array.isArray(x)) return x.length;
  if (x instanceof RMap) return x.size;
  throw rerr('E0004', "'len' expects a string, array or map but got " + tname(x));
});
def('push', 2, (a, v) => { need('push', Array.isArray(a), 'expects an array as first argument but got ' + tname(a)); a.push(v); return a.length; });
def('pop', 1, (a) => { need('pop', Array.isArray(a), 'expects an array but got ' + tname(a)); if (!a.length) return null; return a.pop(); });
def('type', 1, (x) => rtype(x));
def('str', 1, (x) => strv(x));
def('print', -1, (...a) => { R.out(a.map(strv).join(' ') + '\n'); return null; });
def('substr', -1, (s, st, n) => {
  need('substr', typeof s === 'string', 'expects a string but got ' + tname(s));
  let a = Math.floor(st); if (a < 0) a = 0; if (a >= s.length) return '';
  return n === undefined || n === null ? s.slice(a) : s.substr(a, Math.max(0, Math.floor(n)));
});
def('indexOf', 2, (s, t) => {
  if (Array.isArray(s)) { for (let i = 0; i < s.length; i++) if (equals(s[i], t)) return i; return -1; }
  need('indexOf', typeof s === 'string' && typeof t === 'string', 'expects strings'); return s.indexOf(t);
});
def('contains', 2, (s, t) => Array.isArray(s) ? s.some(x => equals(x, t)) : (typeof s === 'string' ? s.indexOf(t) >= 0 : (s instanceof RMap ? s.has(t) : false)));
def('replace', 3, (s, a, b) => { need('replace', typeof s === 'string', 'expects a string'); return a === '' ? s : s.split(a).join(b); });
def('lower', 1, (s) => { need('lower', typeof s === 'string', 'expects a string'); return s.replace(/[A-Z]/g, c => c.toLowerCase()); });
def('upper', 1, (s) => { need('upper', typeof s === 'string', 'expects a string'); return s.replace(/[a-z]/g, c => c.toUpperCase()); });
def('trim', 1, (s) => { need('trim', typeof s === 'string', 'expects a string'); return s.replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, ''); });
def('split', 2, (s, d) => { need('split', typeof s === 'string', 'expects a string'); return d === '' ? s.split('') : s.split(d); });
def('join', 2, (a, d) => { need('join', Array.isArray(a), 'expects an array'); return a.map(strv).join(d === undefined || d === null ? '' : strv(d)); });
def('repeat', 2, (s, n) => strv(s).repeat(Math.max(0, Math.floor(n))));
def('ord', 1, (s) => { need('ord', typeof s === 'string', 'expects a string'); return s.length ? s.charCodeAt(0) : 0; });
def('chr', 1, (n) => String.fromCharCode(n & 255));
def('keys', 1, (m) => { need('keys', m instanceof RMap, 'expects a map but got ' + tname(m)); return Array.from(m.keys()); });
def('values', 1, (m) => { need('values', m instanceof RMap, 'expects a map but got ' + tname(m)); return Array.from(m.values()); });
def('has', 2, (m, k) => {
  if (m instanceof RMap) return m.has(typeof k === 'string' ? k : strv(k));
  if (Array.isArray(m)) return m.some(x => equals(x, k));
  throw rerr('E0004', "'has' expects a map but got " + tname(m));
});
def('sort', 1, (a) => { need('sort', Array.isArray(a), 'expects an array'); a.sort((x, y) => typeof x === 'number' && typeof y === 'number' ? x - y : (strv(x) < strv(y) ? -1 : strv(x) > strv(y) ? 1 : 0)); return a; });
def('reverse', 1, (a) => { need('reverse', Array.isArray(a), 'expects an array'); return a.slice().reverse(); });
def('slice', -1, (a, s, e) => { need('slice', Array.isArray(a) || typeof a === 'string', 'expects an array or string'); return a.slice(s, e === undefined || e === null ? undefined : e); });
def('toNumber', 1, (s) => {
  if (typeof s === 'number') return s;
  need('toNumber', typeof s === 'string', 'expects a string');
  const t = s.trim(); if (t === '' || !/^[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?$/.test(t)) throw rerr('E0035', "'toNumber': \"" + s + '" ليست رقماً صالحاً');
  return parseFloat(t);
});
num1('floor', Math.floor); num1('ceil', Math.ceil); num1('abs', Math.abs); num1('sqrt', Math.sqrt);
num1('sin', Math.sin); num1('cos', Math.cos); num1('tan', Math.tan); num1('log', Math.log); num1('exp', Math.exp);
num1('round', (x) => x < 0 ? -Math.floor(-x + 0.5) : Math.floor(x + 0.5));
def('int', 1, (x) => Math.trunc(x));
def('atan2', 2, (y, x) => Math.atan2(y, x));
def('pow', 2, (a, b) => Math.pow(a, b));
def('min', -1, (...a) => { if (a.length === 1 && Array.isArray(a[0])) a = a[0]; return a.length ? Math.min(...a) : null; });
def('max', -1, (...a) => { if (a.length === 1 && Array.isArray(a[0])) a = a[0]; return a.length ? Math.max(...a) : null; });
def('fail', 1, (m) => { throw new RinError('', strv(m), R.line, m); });


// ---- UTF-8 (عدّ الحروف لا البايتات) — لتخطيط النص العربي
const utf8Starts = (s) => { const a = []; for (let i = 0; i < s.length; i++) if ((s.charCodeAt(i) & 0xC0) !== 0x80) a.push(i); return a; };
def('utf8Len', 1, (s) => { need('utf8Len', typeof s === 'string', 'expects a string'); let n = 0; for (let i = 0; i < s.length; i++) if ((s.charCodeAt(i) & 0xC0) !== 0x80) n++; return n; });
def('utf8Substr', -1, (s, st, n) => {
  need('utf8Substr', typeof s === 'string', 'expects a string');
  const idx = utf8Starts(s); let a = Math.max(0, Math.floor(st)); if (a >= idx.length) return '';
  const e = n === undefined || n === null ? idx.length : Math.min(idx.length, a + Math.max(0, Math.floor(n)));
  return s.slice(idx[a], e >= idx.length ? s.length : idx[e]);
});
def('codepoints', 1, (s) => Array.from(U.dec(s)).map(c => c.codePointAt(0)));

// ---- JSON
function toJSONv(v) {
  switch (rtype(v)) {
    case 'nil': return null; case 'number': return Number.isFinite(v) ? v : null; case 'bool': return v;
    case 'string': return U.dec(v); case 'array': return v.map(toJSONv);
    case 'map': { const o = {}; for (const [k, x] of v) o[U.dec(String(k))] = toJSONv(x); return o; }
  } return null;
}
function fromJSONv(j) {
  if (j === null || j === undefined) return null;
  if (Array.isArray(j)) return j.map(fromJSONv);
  if (typeof j === 'object') { const m = new RMap(); for (const k of Object.keys(j)) m.set(U.enc(k), fromJSONv(j[k])); return m; }
  if (typeof j === 'string') return U.enc(j);
  return j;
}
def('jsonEncode', -1, (v, pretty) => U.enc(JSON.stringify(toJSONv(v), null, pretty ? 2 : 0)));
def('jsonDecode', 1, (s) => { need('jsonDecode', typeof s === 'string', 'expects a string'); try { return fromJSONv(JSON.parse(U.dec(s))); } catch (e) { throw rerr('E0035', 'jsonDecode: ' + e.message); } });

// ---- ألوان
function hex2rgb(h) {
  h = String(h).trim(); if (h[0] === '#') h = h.slice(1);
  if (h.length === 3) h = h.split('').map(c => c + c).join('');
  if (!/^[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$/.test(h)) throw rerr('E0035', 'invalid color: #' + h);
  return [parseInt(h.slice(0, 2), 16), parseInt(h.slice(2, 4), 16), parseInt(h.slice(4, 6), 16)];
}
const rgb2hex = (r, g, b) => '#' + [r, g, b].map(x => { x = Math.max(0, Math.min(255, Math.round(x))); return (x < 16 ? '0' : '') + x.toString(16).toUpperCase(); }).join('');
function cmix(a, b, t) { const A = hex2rgb(a), Bc = hex2rgb(b); return rgb2hex(A[0] + (Bc[0] - A[0]) * t, A[1] + (Bc[1] - A[1]) * t, A[2] + (Bc[2] - A[2]) * t); }
def('colorMix', 3, cmix);
def('colorLighten', 2, (c, t) => cmix(c, '#ffffff', t));
def('colorDarken', 2, (c, t) => cmix(c, '#000000', t));
def('colorTextOn', 1, (c) => {
  const [r, g, b] = hex2rgb(c).map(v => { v /= 255; return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); });
  return (0.2126 * r + 0.7152 * g + 0.0722 * b) > 0.179 ? '#000000' : '#FFFFFF';
});

// ---- ملفات افتراضية + base64 + وقت
def('writeFile', 2, (p, d) => { R.fs.set(p, strv(d)); if (R.onWrite) R.onWrite(p, strv(d)); return true; });
def('readFile', 1, (p) => { if (R.fs.has(p)) return R.fs.get(p); throw rerr('E0035', 'readFile: file not found: ' + p); });
def('fileExists', 1, (p) => R.fs.has(p));
def('deleteFile', 1, (p) => R.fs.delete(p));
const b64 = {
  enc: (s) => (typeof btoa === 'function') ? btoa(s) : Buffer.from(s, 'latin1').toString('base64'),
  dec: (s) => (typeof atob === 'function') ? atob(s) : Buffer.from(s, 'base64').toString('latin1'),
};
const sec = mkMap({}); const nsFn = (m, n, a, f) => { f.rinName = n; f.arity = a; f.builtin = true; m.set(n, f); };
nsFn(sec, 'base64Encode', 1, (s) => b64.enc(strv(s)));
nsFn(sec, 'base64Decode', 1, (s) => b64.dec(strv(s)));
const timeNs = mkMap({});
nsFn(timeNs, 'ms', 0, () => (typeof performance !== 'undefined' ? performance.now() : Date.now()));
nsFn(timeNs, 'now', 0, () => Date.now() / 1000);

const GLOBALS = () => {
  const g = new Map();
  for (const k in B) g.set(k, B[k]);
  g.set('PI', Math.PI); g.set('E', Math.E); g.set('sec', sec); g.set('time', timeNs);
  return g;
};

function dirOf(p) { const i = String(p).lastIndexOf('/'); return i < 0 ? '' : p.slice(0, i); }
function resolvePath(dir, p) {
  if (/^[a-z]+:\/\//i.test(p) || p[0] === '/') return p;
  const parts = (dir ? dir.split('/') : []).concat(p.split('/')); const out = [];
  for (const x of parts) { if (x === '.' || x === '') { if (out.length === 0 && x === '') out.push(''); continue; } if (x === '..' && out.length && out[out.length - 1] !== '..') out.pop(); else out.push(x); }
  return out.join('/');
}

/* ===== 04-interp.js ===== */
// ============================================================================
//  RinWeb — 04 المفسّر (Interpreter): يحوّل AST إلى مغلّفات (closures) ثم ينفّذها
// ============================================================================
class Env {
  constructor(parent) { this.v = new Map(); this.p = parent || null; }
  lookup(name) { for (let e = this; e; e = e.p) if (e.v.has(name)) return e; return null; }
}
const BRK = { k: 'brk' }, CNT = { k: 'cnt' };
class Ret { constructor(v) { this.v = v; } }

function needsScope(stmts) { return stmts.some(s => s.t === 'let' || s.t === 'fundecl'); }

class Interpreter {
  constructor(opts) {
    opts = opts || {};
    this.globals = new Env(null);
    for (const [k, v] of GLOBALS()) this.globals.v.set(k, v);
    this.imported = new Set();
    this.file = opts.file || '<rin>';
    if (opts.out) R.out = opts.out;
    this.depth = 0;
  }

  // ---------------------------------------------------------- واجهة عامة
  run(src, file) { return this.runAst(parse(src, file), file); }
  runAst(ast, file) {
    R.file = file || this.file;
    const body = ast.body.map(s => this.stmt(s));
    hoist(ast.body, this.globals, this);
    for (const f of body) { const r = f(this.globals); if (r instanceof Ret) return r.v; }
    return null;
  }
  get(name) { const e = this.globals.lookup(name); return e ? e.v.get(name) : undefined; }
  set(name, v) { const e = this.globals.lookup(name) || this.globals; e.v.set(name, v); }
  call(name, args) { const f = this.get(name); return callv(f, args || [], R.line, name); }
  has(name) { return !!this.globals.lookup(name); }

  importLib(path, line) {
    const dir = dirOf(R.file);
    const key = R.importMap[dir + '\0' + path] || (R.libs[path] !== undefined ? path : null);
    if (key === null) throw rerr('E0035', 'import: library `' + U.dec(path) + '` is not loaded', line);
    if (this.imported.has(key)) return;
    this.imported.add(key);
    const src = R.libs[key];
    const saveFile = R.file;
    this.runAst(parse(preprocess(src.src !== undefined ? src.src : src), key), key);
    R.file = saveFile;
  }

  // ---------------------------------------------------------- تعابير
  expr(n) {
    const self = this;
    switch (n.t) {
      case 'num': case 'str': case 'bool': { const v = n.v; return () => v; }
      case 'nil': return () => null;
      case 'lit': { const v = n.v; return () => v; }
      case 'var': {
        const name = n.name, line = n.line;
        return (env) => {
          for (let e = env; e; e = e.p) { const v = e.v.get(name); if (v !== undefined || e.v.has(name)) return v; }
          throw rerr('E0001', 'undefined variable `' + U.dec(name) + '`', line);
        };
      }
      case 'arr': { const it = n.items.map(x => this.expr(x)); return (env) => it.map(f => f(env)); }
      case 'map': {
        const ks = n.entries.map(e => this.expr(e[0])), vs = n.entries.map(e => this.expr(e[1]));
        return (env) => { const m = new RMap(); for (let i = 0; i < ks.length; i++) { const k = ks[i](env); m.set(typeof k === 'string' ? k : strv(k), vs[i](env)); } return m; };
      }
      case 'un': { const e = this.expr(n.e), op = n.op, line = n.line; return (env) => unop(op, e(env), line); }
      case 'bin': {
        const l = this.expr(n.l), r = this.expr(n.r), op = n.op, line = n.line;
        if (op === '+') return (env) => { const a = l(env), b = r(env); return (typeof a === 'number' && typeof b === 'number') ? a + b : binop('+', a, b, line); };
        return (env) => binop(op, l(env), r(env), line);
      }
      case 'log': {
        const l = this.expr(n.l), r = this.expr(n.r);
        return n.op === 'and' ? (env) => { const a = l(env); return truthy(a) ? r(env) : a; } : (env) => { const a = l(env); return truthy(a) ? a : r(env); };
      }
      case 'cond': { const c = this.expr(n.c), a = this.expr(n.a), b = this.expr(n.b); return (env) => truthy(c(env)) ? a(env) : b(env); }
      case 'idx': { const o = this.expr(n.o), i = this.expr(n.i), line = n.line; return (env) => getIndex(o(env), i(env), line); }
      case 'mem': { const o = this.expr(n.o), name = n.name, line = n.line; return (env) => getMember(o(env), name, line); }
      case 'call': {
        const f = this.expr(n.f), args = n.args.map(a => this.expr(a)), line = n.line;
        const nm = n.f.t === 'var' ? n.f.name : (n.f.t === 'mem' ? n.f.name : '');
        return (env) => {
          const fv = f(env);
          const av = new Array(args.length); for (let i = 0; i < args.length; i++) av[i] = args[i](env);
          R.line = line;
          return callv(fv, av, line, nm);
        };
      }
      case 'fn': return this.fnExpr(n);
      case 'assign': return this.assign(n);
    }
    throw new RinError('E0013', 'unknown expression ' + n.t, n.line);
  }

  assign(n) {
    const t = n.target, op = n.op, line = n.line, val = this.expr(n.value);
    const combine = op === '=' ? null : op[0];
    const apply = (old, v) => combine ? binop(combine, old, v, line) : v;
    if (t.t === 'var') {
      const name = t.name;
      return (env) => {
        const e = env.lookup(name);
        if (!e) throw rerr('E0001', 'undefined variable `' + U.dec(name) + '`', line);
        const v = apply(combine ? e.v.get(name) : undefined, val(env)); e.v.set(name, v); return v;
      };
    }
    if (t.t === 'idx') {
      const o = this.expr(t.o), i = this.expr(t.i);
      return (env) => { const ov = o(env), iv = i(env); const v = apply(combine ? getIndex(ov, iv, line) : undefined, val(env)); return setIndex(ov, iv, v, line); };
    }
    const o = this.expr(t.o), name = t.name;
    return (env) => { const ov = o(env); const v = apply(combine ? getMember(ov, name, line) : undefined, val(env)); return setIndex(ov, name, v, line); };
  }

  fnExpr(n) {
    if (n._c) return n._c;
    const params = n.params, np = params.length, name = n.name;
    const bodyStmts = n.body.body.map(s => this.stmt(s));
    const stmts = n.body.body, self = this;
    return n._c = (env) => {
      const f = function (...args) {
        if (args.length !== np) throw rerr('E0007', 'invalid number of arguments for `' + (name ? U.dec(name) : 'function') + '`');
        if (++self.depth > 2400) { self.depth = 0; throw rerr('E0030', 'stack overflow (recursion too deep)'); }
        try {
          const e = new Env(env);
          for (let i = 0; i < np; i++) e.v.set(params[i], args[i]);
          hoist(stmts, e, self);
          for (let i = 0; i < bodyStmts.length; i++) {
            const r = bodyStmts[i](e);
            if (r instanceof Ret) return r.v;
          }
          return null;
        } finally { self.depth--; }
      };
      f.rinName = name; f.arity = np; f.decl = n;
      return f;
    };
  }

  // ---------------------------------------------------------- عبارات
  stmt(n) {
    const line = n.line;
    switch (n.t) {
      case 'expr': { const e = this.expr(n.e); return (env) => { R.line = line; e(env); }; }
      case 'let': {
        const init = n.init ? this.expr(n.init) : null, name = n.name;
        return (env) => { R.line = line; env.v.set(name, init ? init(env) : null); };
      }
      case 'fundecl': return () => {};          // تُرفع (hoist) عند دخول النطاق
      case 'print': { const a = n.args.map(x => this.expr(x)); return (env) => { R.line = line; R.out(a.map(f => strv(f(env))).join(' ') + '\n'); }; }
      case 'import': return () => { R.line = line; this.importLib(n.path, line); };
      case 'block': {
        const body = n.body.map(s => this.stmt(s)), stmts = n.body, sc = needsScope(stmts);
        return (env) => {
          const e = sc ? new Env(env) : env; if (sc) hoist(stmts, e, this);
          for (let i = 0; i < body.length; i++) { const r = body[i](e); if (r !== undefined) return r; }
        };
      }
      case 'if': {
        const c = this.expr(n.cond), a = this.stmt(n.then), b = n.els ? this.stmt(n.els) : null;
        return (env) => { R.line = line; if (truthy(c(env))) return a(env); else if (b) return b(env); };
      }
      case 'while': {
        const c = this.expr(n.cond), body = this.stmt(n.body);
        return (env) => { while (truthy(c(env))) { const r = body(env); if (r === BRK) break; if (r === CNT) continue; if (r instanceof Ret) return r; } };
      }
      case 'for': {
        const init = n.init ? this.stmt(n.init) : null, c = n.cond ? this.expr(n.cond) : null, step = n.step ? this.expr(n.step) : null, body = this.stmt(n.body);
        return (env) => {
          const e = new Env(env); if (init) init(e);
          while (!c || truthy(c(e))) {
            const r = body(e); if (r === BRK) break; if (r instanceof Ret) return r;
            if (step) step(e);
          }
        };
      }
      case 'forin': {
        const it = this.expr(n.iter), body = this.stmt(n.body), name = n.name;
        return (env) => {
          R.line = line;
          for (const x of iterOf(it(env), line)) {
            const e = new Env(env); e.v.set(name, x);
            const r = body(e); if (r === BRK) break; if (r instanceof Ret) return r;
          }
        };
      }
      case 'ret': { const e = n.e ? this.expr(n.e) : null; return (env) => { R.line = line; return new Ret(e ? e(env) : null); }; }
      case 'brk': return () => BRK;
      case 'cont': return () => CNT;
      case 'throw': { const e = this.expr(n.e); return (env) => { R.line = line; const v = e(env); throw new RinError('', strv(v), line, v); }; }
      case 'try': {
        const body = this.stmt(n.body), h = n.handler ? this.stmt(n.handler) : null, fin = n.fin ? this.stmt(n.fin) : null, name = n.name;
        return (env) => {
          try { return body(env); }
          catch (err) {
            if (!h) throw err;
            if (!(err instanceof RinError)) { if (err instanceof RangeError) err = new RinError('E0030', 'stack overflow', R.line); else throw err; }
            const e = new Env(env);
            if (name) e.v.set(name, errToMap(err));
            return h(e);
          } finally { if (fin) fin(env); }
        };
      }
    }
    throw new RinError('E0013', 'unknown statement ' + n.t, n.line);
  }
}

function errToMap(err) {
  const m = new RMap();
  if (err.isThrow) { m.set('value', err.value === undefined ? err.rawMessage : err.value); m.set('message', err.rawMessage); m.set('line', err.line); }
  else { m.set('message', err.message); m.set('line', err.line); m.set('code', err.code); }
  return m;
}

// رفع تعريفات fun إلى بداية النطاق ليمكن استدعاؤها قبل موضع تعريفها
function hoist(stmts, env, interp) {
  for (const s of stmts) if (s.t === 'fundecl') env.v.set(s.name, interp.fnExpr(s.fn)(env));
}

/* ===== 05-preproc.js ===== */
// ============================================================================
//  RinWeb — 05 المعالج المسبق (Preprocessor)
//  • piano.Name { … };            →  let Name = pn_dsl_at("Name", "<نص الكتلة>", <سطر>);
//  • piano.Name(a, b) { … };      →  let Name = pn_dsl_with("Name", "<نص>", <سطر>, {"a": a, "b": b});
//  يحافظ على عدد الأسطر فتبقى أرقام الأخطاء صحيحة. يتجاهل النصوص والتعليقات.
// ============================================================================
function scanBraceEnd(src, open) {            // يرجع فهرس القوس المغلق المطابق ل src[open]=='{'
  let depth = 0, i = open; const n = src.length;
  while (i < n) {
    const ch = src[i];
    if (ch === '"') { i++; while (i < n && src[i] !== '"') { if (src[i] === '\\') i++; i++; } }
    else if (ch === '`') { i++; while (i < n && src[i] !== '`') i++; }
    else if (ch === '/' && src[i + 1] === '/') { while (i < n && src[i] !== '\n') i++; continue; }
    else if (ch === '/' && src[i + 1] === '*') { i += 2; while (i < n && !(src[i] === '*' && src[i + 1] === '/')) i++; i++; }
    else if (ch === '{') depth++;
    else if (ch === '}') { depth--; if (depth === 0) return i; }
    i++;
  }
  return -1;
}
const q = s => '"' + s.replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\n/g, '\\n').replace(/\r/g, '\\r').replace(/\t/g, '\\t') + '"';

function preprocess(src) {
  if (src.indexOf('piano.') < 0) return src;
  let out = '', i = 0, line = 1; const n = src.length;
  const idc = c => /[A-Za-z0-9_\x80-\xff]/.test(c);
  while (i < n) {
    const ch = src[i];
    if (ch === '\n') { line++; out += ch; i++; continue; }
    if (ch === '"') { const s0 = i; i++; while (i < n && src[i] !== '"') { if (src[i] === '\\') i++; if (src[i] === '\n') line++; i++; } i++; out += src.slice(s0, i); continue; }
    if (ch === '`') { const s0 = i; i++; while (i < n && src[i] !== '`') { if (src[i] === '\n') line++; i++; } i++; out += src.slice(s0, i); continue; }
    if (ch === '/' && src[i + 1] === '/') { const s0 = i; while (i < n && src[i] !== '\n') i++; out += src.slice(s0, i); continue; }
    if (ch === '/' && src[i + 1] === '*') { const s0 = i; i += 2; while (i < n && !(src[i] === '*' && src[i + 1] === '/')) { if (src[i] === '\n') line++; i++; } i += 2; out += src.slice(s0, i); continue; }
    if (ch === 'p' && src.startsWith('piano.', i) && (i === 0 || !idc(src[i - 1])) && src[i - 1] !== '.') {
      const m = /^piano\.([A-Za-z_\x80-\xff][A-Za-z0-9_\x80-\xff]*)\s*(\(([^)]*)\))?\s*\{/.exec(src.slice(i, i + 400));
      if (m) {
        const open = i + m[0].length - 1, end = scanBraceEnd(src, open);
        if (end < 0) throw new RinError('E0012', 'unterminated piano block `' + m[1] + '`', line);
        const body = src.slice(open + 1, end), name = m[1];
        const bodyLine = line + (src.slice(i, open + 1).split('\n').length - 1);
        let call;
        if (m[3] !== undefined && m[3].trim() !== '') {
          const vars = m[3].split(',').map(s => s.trim()).filter(Boolean).map(a => q(a) + ': ' + a).join(', ');
          call = 'let ' + name + ' = pn_dsl_with(' + q(name) + ', ' + q(body) + ', ' + bodyLine + ', {' + vars + '});';
        } else call = 'let ' + name + ' = pn_dsl_at(' + q(name) + ', ' + q(body) + ', ' + bodyLine + ');';
        let j = end + 1; while (j < n && (src[j] === ' ' || src[j] === '\t')) j++; if (src[j] === ';') j++;
        const consumed = src.slice(i, j), nl = consumed.split('\n').length - 1;
        out += call + '\n'.repeat(nl); line += nl; i = j; continue;
      }
    }
    out += ch; i++;
  }
  return out;
}

/* ===== 06-compiler.js ===== */
// ============================================================================
//  RinWeb — 06 المصرِّف (Compiler): AST → شيفرة JavaScript مقروءة وسريعة
//  • المتغيّرات المحلية ← let في JS (نطاق كتلي مطابق)، والعلوية ← خصائص كائن العموميات G
//  • الاختبار التفاضلي: ناتج المصرَّف == ناتج المفسّر على كل الاختبارات (test/differential.js)
// ============================================================================
const OPS = {
  add: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a + b : binop('+', a, b, l),
  sub: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a - b : binop('-', a, b, l),
  mul: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a * b : binop('*', a, b, l),
  div: (a, b, l) => binop('/', a, b, l), mod: (a, b, l) => binop('%', a, b, l),
  lt: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a < b : binop('<', a, b, l),
  le: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a <= b : binop('<=', a, b, l),
  gt: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a > b : binop('>', a, b, l),
  ge: (a, b, l) => (typeof a === 'number' && typeof b === 'number') ? a >= b : binop('>=', a, b, l),
  eq: (a, b) => equals(a, b), ne: (a, b) => !equals(a, b),
  not: (v) => !truthy(v), neg: (v, l) => unop('-', v, l), t: truthy,
  gi: getIndex, gm: getMember, iter: iterOf, str: strv,
  si: setIndex,
  sic(o, i, op, rhs, l) { return setIndex(o, i, binop(op, getIndex(o, i, l), rhs, l), l); },
  smc(o, n, op, rhs, l) { return setIndex(o, n, binop(op, getMember(o, n, l), rhs, l), l); },
  mkmap(kv) { const m = new RMap(); for (let i = 0; i < kv.length; i += 2) { const k = kv[i]; m.set(typeof k === 'string' ? k : strv(k), kv[i + 1]); } return m; },
  notfn(f, l, nm) { throw rerr('E0006', '`' + U.dec(nm || show(f)) + '` is not a function', l); },
  undef(nm, l) { throw rerr('E0001', 'undefined variable `' + U.dec(nm) + '`', l); },
  arity(nm) { throw rerr('E0007', 'invalid number of arguments for `' + U.dec(nm || 'function') + '`'); },
  fn(f, name, arity) { f.rinName = name; f.arity = arity; return f; },
  err(e) {
    if (e instanceof RinError) return errToMap(e);
    if (e instanceof RangeError) return errToMap(new RinError('E0030', 'stack overflow', R.line));
    throw e;
  },
  print(a) { R.out(a.map(strv).join(' ') + '\n'); },
  thr(v, l) { throw new RinError('', strv(v), l, v); },
  setg(G, nm, v, l) { if (G[nm] === undefined) throw rerr('E0001', 'undefined variable `' + U.dec(nm) + '`', l); return (G[nm] = v); },
};

function mangle(n) { return 'v_' + n.replace(/[^A-Za-z0-9_]/g, c => '$' + c.charCodeAt(0).toString(16)); }
const js = s => JSON.stringify(s).replace(/\u2028/g, '\\u2028').replace(/\u2029/g, '\\u2029');

class Compiler {
  constructor() { this.scopes = []; this.tmp = 0; this.fnTmps = []; }
  // ---- نطاقات
  push() { this.scopes.push(new Set()); }
  pop() { this.scopes.pop(); }
  declared(n) { return this.scopes.length ? this.scopes[this.scopes.length - 1].has(n) : false; }
  declare(n) { if (this.scopes.length) this.scopes[this.scopes.length - 1].add(n); }
  isLocal(n) { for (let i = this.scopes.length - 1; i >= 0; i--) if (this.scopes[i].has(n)) return true; return false; }
  isTop() { return this.scopes.length === 0; }
  newTmp() { const t = '$t' + (++this.tmp); this.fnTmps[this.fnTmps.length - 1].push(t); return t; }

  unit(ast) {
    this.fnTmps.push([]);
    const hoisted = this.hoistFns(ast.body);
    const body = ast.body.map(s => this.stmt(s)).join('\n');
    const tmps = this.fnTmps.pop();
    return (tmps.length ? 'let ' + tmps.join(',') + ';\n' : '') + hoisted + body;
  }
  hoistFns(stmts) {
    let o = '';
    for (const s of stmts) if (s.t === 'fundecl') {
      if (this.isTop()) o += 'G[' + js(s.name) + '] = ' + this.fn(s.fn) + ';\n';
      else { this.declare(s.name); o += 'let ' + mangle(s.name) + ' = ' + this.fn(s.fn) + ';\n'; }
    }
    return o;
  }
  fn(n) {
    this.push(); this.fnTmps.push([]);
    for (const p of n.params) this.declare(p);
    const hoisted = this.hoistFns(n.body.body);
    const body = n.body.body.map(s => this.stmt(s)).join('\n');
    const tmps = this.fnTmps.pop(); this.pop();
    const ps = n.params.map(mangle).join(', ');
    return '$.fn(function (' + ps + ') {\nif (arguments.length !== ' + n.params.length + ') $.arity(' + js(n.name) + ');\n' +
      (tmps.length ? 'let ' + tmps.join(',') + ';\n' : '') + hoisted + body + '\nreturn null;\n}, ' + js(n.name) + ', ' + n.params.length + ')';
  }

  // ---- عبارات
  stmt(n) {
    const L = '$R.line=' + n.line + ';';
    switch (n.t) {
      case 'expr': return L + this.expr(n.e) + ';';
      case 'let': {
        const init = n.init ? this.expr(n.init) : 'null';
        if (this.isTop()) return L + 'G[' + js(n.name) + '] = ' + init + ';';
        if (this.declared(n.name)) return L + mangle(n.name) + ' = ' + init + ';';
        const r = L + 'let ' + mangle(n.name) + ' = ' + init + ';'; this.declare(n.name); return r;
      }
      case 'fundecl': return '';
      case 'print': return L + '$.print([' + n.args.map(a => this.expr(a)).join(', ') + ']);';
      case 'import': return L + '$.importLib(' + js(n.path) + ', ' + n.line + ');';
      case 'block': { this.push(); const h = this.hoistFns(n.body); const b = n.body.map(s => this.stmt(s)).join('\n'); this.pop(); return '{\n' + h + b + '\n}'; }
      case 'if': return L + 'if ($.t(' + this.expr(n.cond) + ')) ' + this.scoped(n.then) + (n.els ? ' else ' + this.scoped(n.els) : '');
      case 'while': return 'while ($.t(' + this.expr(n.cond) + ')) ' + this.scoped(n.body);
      case 'for': {
        this.push();
        const init = n.init ? this.stmt(n.init) : '';
        const c = n.cond ? '$.t(' + this.expr(n.cond) + ')' : '';
        const st = n.step ? this.expr(n.step) : '';
        const body = this.scoped(n.body);
        this.pop();
        return '{\n' + init + '\nfor (; ' + c + '; ' + st + ') ' + body + '\n}';
      }
      case 'forin': {
        const it = this.expr(n.iter);
        this.push(); this.declare(n.name);
        const body = this.scoped(n.body); this.pop();
        return L + 'for (const $x of $.iter(' + it + ', ' + n.line + ')) { let ' + mangle(n.name) + ' = $x; ' + body + ' }';
      }
      case 'ret': return L + 'return ' + (n.e ? this.expr(n.e) : 'null') + ';';
      case 'brk': return 'break;';
      case 'cont': return 'continue;';
      case 'throw': return L + '$.thr(' + this.expr(n.e) + ', ' + n.line + ');';
      case 'try': {
        let o = 'try ' + this.scoped(n.body);
        if (n.handler) {
          this.push(); if (n.name) this.declare(n.name);
          o += ' catch ($e) { ' + (n.name ? 'let ' + mangle(n.name) + ' = $.err($e); ' : '$.err($e); ') + this.scoped(n.handler) + ' }';
          this.pop();
        }
        if (n.fin) o += ' finally ' + this.scoped(n.fin);
        return o;
      }
    }
    throw new RinError('E0013', 'compiler: unknown statement ' + n.t, n.line);
  }
  scoped(n) { return n.t === 'block' ? this.stmt(n) : '{ ' + (this.push(), '') + this.stmt(n) + (this.pop(), '') + ' }'; }

  ref(name, line) {
    if (this.isLocal(name)) return mangle(name);
    return '(G[' + js(name) + '] !== undefined ? G[' + js(name) + '] : $.undef(' + js(name) + ', ' + line + '))';
  }
  expr(n) {
    switch (n.t) {
      case 'num': return Number.isFinite(n.v) ? (n.v < 0 || Object.is(n.v, -0) ? '(' + n.v + ')' : String(n.v)) : (n.v > 0 ? 'Infinity' : '-Infinity');
      case 'str': return js(n.v);
      case 'bool': return n.v ? 'true' : 'false';
      case 'nil': return 'null';
      case 'var': return this.ref(n.name, n.line);
      case 'arr': return '[' + n.items.map(x => this.expr(x)).join(', ') + ']';
      case 'map': return '$.mkmap([' + n.entries.map(e => this.expr(e[0]) + ', ' + this.expr(e[1])).join(', ') + '])';
      case 'un': return n.op === '!' ? '$.not(' + this.expr(n.e) + ')' : '$.neg(' + this.expr(n.e) + ', ' + n.line + ')';
      case 'bin': {
        const f = { '+': 'add', '-': 'sub', '*': 'mul', '/': 'div', '%': 'mod', '<': 'lt', '<=': 'le', '>': 'gt', '>=': 'ge', '==': 'eq', '!=': 'ne' }[n.op];
        return '$.' + f + '(' + this.expr(n.l) + ', ' + this.expr(n.r) + ', ' + n.line + ')';
      }
      case 'log': { const t = this.newTmp(); return n.op === 'and' ? '(' + t + ' = ' + this.expr(n.l) + ', $.t(' + t + ') ? ' + this.expr(n.r) + ' : ' + t + ')' : '(' + t + ' = ' + this.expr(n.l) + ', $.t(' + t + ') ? ' + t + ' : ' + this.expr(n.r) + ')'; }
      case 'cond': return '($.t(' + this.expr(n.c) + ') ? ' + this.expr(n.a) + ' : ' + this.expr(n.b) + ')';
      case 'idx': return '$.gi(' + this.expr(n.o) + ', ' + this.expr(n.i) + ', ' + n.line + ')';
      case 'mem': return '$.gm(' + this.expr(n.o) + ', ' + js(n.name) + ', ' + n.line + ')';
      case 'call': {
        const t = this.newTmp(); const nm = n.f.t === 'var' || n.f.t === 'mem' ? n.f.name : '';
        return '(' + t + ' = ' + this.expr(n.f) + ', typeof ' + t + " === 'function' ? " + t + '(' + n.args.map(a => this.expr(a)).join(', ') + ') : $.notfn(' + t + ', ' + n.line + ', ' + js(nm) + '))';
      }
      case 'fn': return this.fn(n);
      case 'assign': return this.assign(n);
    }
    throw new RinError('E0013', 'compiler: unknown expression ' + n.t, n.line);
  }
  assign(n) {
    const t = n.target, line = n.line, comb = n.op === '=' ? null : n.op[0];
    const opn = { '+': 'add', '-': 'sub', '*': 'mul', '/': 'div', '%': 'mod' };
    if (t.t === 'var') {
      const cur = this.ref(t.name, line), rhs = comb ? '$.' + opn[comb] + '(' + cur + ', ' + this.expr(n.value) + ', ' + line + ')' : this.expr(n.value);
      if (this.isLocal(t.name)) return '(' + mangle(t.name) + ' = ' + rhs + ')';
      return '$.setg(G, ' + js(t.name) + ', ' + rhs + ', ' + line + ')';
    }
    if (t.t === 'idx') return comb ? '$.sic(' + this.expr(t.o) + ', ' + this.expr(t.i) + ', ' + js(comb) + ', ' + this.expr(n.value) + ', ' + line + ')'
      : '$.si(' + this.expr(t.o) + ', ' + this.expr(t.i) + ', ' + this.expr(n.value) + ', ' + line + ')';
    return comb ? '$.smc(' + this.expr(t.o) + ', ' + js(t.name) + ', ' + js(comb) + ', ' + this.expr(n.value) + ', ' + line + ')'
      : '$.si(' + this.expr(t.o) + ', ' + js(t.name) + ', ' + this.expr(n.value) + ', ' + line + ')';
  }
}

/** يصرِّف مصدر Rin إلى نص JavaScript لدالة (G, $, $R) */
function compileToJS(src, file) {
  const ast = parse(preprocess(U.enc(src)), file);
  return new Compiler().unit(ast);
}

/** بيئة تشغيل للشيفرة المصرَّفة: عمومياتها G (كائن بلا نموذج أولي) */
class CompiledRuntime {
  constructor(opts) {
    opts = opts || {}; this.buffer = [];
    this.G = Object.create(null);
    for (const [k, v] of GLOBALS()) this.G[k] = v;
    this.imported = new Set();
    R.out = opts.out || ((s) => this.buffer.push(s));
    const self = this;
    this.$ = Object.assign({}, OPS, {
      importLib(path, line) {
        const dir = dirOf(R.file);
        const key = R.importMap[dir + '\0' + path] || (R.libs[path] !== undefined ? path : null);
        if (key === null) throw rerr('E0035', 'import: library `' + U.dec(path) + '` is not loaded', line);
        if (self.imported.has(key)) return; self.imported.add(key);
        const src = R.libs[key]; const save = R.file; R.file = key;
        self.exec(U.dec(src.src !== undefined ? src.src : src), key); R.file = save;
      },
    });
  }
  exec(src, file) {
    const code = compileToJS(src, file);
    const f = new Function('G', '$', '$R', code);
    R.file = file || R.file; f(this.G, this.$, R); return null;
  }
  run(src, file) { return this.exec(src, file); }
  call(name, args) { return callv(this.G[name], args || [], R.line, name); }
  get(name) { return this.G[name]; }
  set(name, v) { this.G[name] = v; }
  output() { return U.dec(this.buffer.join('')); }
}

/* ===== 07-indsin.js ===== */
// ============================================================================
//  RinWeb — 07 مترجم indsin للمتصفح
//  وسوم <Column#id prop=…> + قسم <Rin> ⇒ DOM + روابط تفاعلية، فوق وقت التشغيل الرسمي لـ indsin
//  (نفس CSS ونفس الأصناف in-* ونفس جدول الخصائص P) والتعابير يقيّمها محرك Rin.
//  ملاحظة: تطبيق indsin واحد في الصفحة (وقت التشغيل الرسمي كائن وحيد يعتمد المعرّف indsin-root).
// ============================================================================
const KINDS = {
  column:['div','col'],container:['div','box'],row:['div','row'],stack:['div','stack'],box:['div','box'],panel:['div','box'],frame:['div','box'],card:['div','card'],
  grid:['div','grid'],wrap:['div','wrap'],spacer:['div','spacer'],scaffold:['div','scaffold'],splash:['div','splash'],header:['header','header'],topbar:['header','topbar'],
  bottombar:['footer','bottombar'],drawer:['aside','drawer'],menu:['nav','menu'],menuitem:['button','menuitem'],table:['div','table'],tablerow:['div','tablerow'],
  text:['p','text'],button:['button','button'],iconbutton:['button','button'],image:['img','image',1],input:['input','input',1],textfield:['input','input',1],
  textarea:['textarea','input'],checkbox:['input','checkbox',1],switch:['input','switch',1],divider:['hr','divider',1],progress:['progress','progress'],link:['a','link'],
  video:['video','video'],audio:['audio','audio'],webview:['iframe','webview'],dialog:['div','dialog'],modal:['div','dialog'],badge:['span','badge'],tag:['span','tag'],
  chip:['span','tag'],kbd:['kbd','kbd'],avatar:['div','avatar'],select:['select','input'],slider:['input','slider',1],radio:['input','radio',1],list:['ul','list'],
  listitem:['li','listitem'],icon:['span','icon'],search:['input','input',1],date:['input','input',1],time:['input','input',1],banner:['div','banner'],tabs:['div','tabs'],
  tabitem:['button','tabitem'],tooltip:['span','tooltip'],skeleton:['div','skeleton'],spinner:['div','spinner'],accordion:['details','accordion'],section:['section','section'],
  main:['main','main'],article:['article','article'],sidebar:['aside','sidebar'],aside:['aside','sidebar'],footer:['footer','footer'],nav:['nav','nav'],form:['form','form'],
  label:['label','label'],heading:['h2','text'],paragraph:['p','text'],code:['code','code'],codeblock:['pre','code'],quote:['blockquote','quote'],center:['div','center'],
  page:['div','container'],hero:['section','hero'],emptystate:['div','empty'],carousel:['div','carousel'],timeline:['ol','timeline'],timelineitem:['li','timelineitem'],
  sheet:['div','sheet'],fab:['button','fab'],meter:['meter','meter'],rating:['div','rating'],steps:['ol','steps'],breadcrumb:['nav','breadcrumb'],pagination:['nav','pagination'],
  alert:['div','banner'],tabpanel:['div','box'],stat:['div','stat'],progressring:['div','progressring'],sparkline:['div','sparkline'],barchart:['div','barchart'],
  donut:['div','donut'],piano:['img','image',1],datatable:['div','datatable'],dropdown:['details','dropdown'],marquee:['div','marquee'],loop:['div','box'],view:['div','box'],
  // ---- Nasij (نسيج): عناصر إضافية (assets/nasij-widgets.js) ----
  stepper:['div','stepper'],segmented:['div','segmented'],otp:['div','otp'],calendar:['div','calendar'],countdown:['span','countdown'],clock:['span','clock'],gauge:['div','gauge'],
  copy:['button','copy'],markdown:['div','markdown'],typewriter:['p','typewriter'],toast:['div','toast'],bubble:['div','bubble'],dot:['span','dot'],if:['div','if'],
};
const EVENTS = { onTap:'click', onClick:'click', onPress:'click', onChange:'change', onInput:'input', onSubmit:'submit', onFocus:'focus', onBlur:'blur', onHover:'mouseenter',
  onLongPress:'contextmenu', onVisible:'in-visible', onClose:'in-close', onSwipeLeft:'in-swipel', onSwipeRight:'in-swiper', onKey:'keydown', onDone:'in-done', onCopy:'in-copy', onComplete:'in-complete' };
const ROOT_ONLY = new Set(['screen','canvas_width','canvas_height','canvas_bg','dark','theme']);
const SCREENS = { watch:[184,224], phone_small:[360,640], phone:[390,844], phone_large:[430,932], foldable:[673,841], square:[600,600], tablet:[768,1024] };
const ACTIONS = new Set(['increment','decrement','toggle','set','seek','scrollTo','show','hide','enable','disable','select','unselect','focus','blur','reset','submit','multiply','negate','swap','copy']);
const htmlEsc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

// ---------------------------------------------------------------- محلّل الوسوم
function stripComments(s) { return s.replace(/<!--[\s\S]*?-->/g, m => m.replace(/[^\n]/g, '')); }
function matchBrace(src, i) {                 // src[i] == '{'  ⇒ فهرس '}' المطابق (يتجاهل النصوص)
  let d = 0;
  for (; i < src.length; i++) {
    const c = src[i];
    if (c === '"') { i++; while (i < src.length && src[i] !== '"') { if (src[i] === '\\') i++; i++; } }
    else if (c === '`') { i++; while (i < src.length && src[i] !== '`') i++; }
    else if (c === '{') d++;
    else if (c === '}') { d--; if (d === 0) return i; }
  }
  return -1;
}
function parseMarkup(src) {
  const roots = []; const stack = []; let i = 0, line = 1; const n = src.length; let anon = 0;
  const top = () => stack[stack.length - 1];
  const bad = (m, l) => new RinError('E0012', m, l || line);
  while (i < n) {
    if (src[i] === '\n') { line++; i++; continue; }
    if (src[i] !== '<') {
      const j = src.indexOf('<', i); const end = j < 0 ? n : j; const txt = src.slice(i, end);
      if (txt.trim() && top()) top().text.push(txt.trim());
      line += (txt.match(/\n/g) || []).length; i = end; continue;
    }
    if (src[i + 1] === '/') {                                   // وسم إغلاق
      const j = src.indexOf('>', i); const name = src.slice(i + 2, j).trim();
      const t = stack.pop(); if (!t || t.kind.toLowerCase() !== name.toLowerCase()) throw bad('closing tag </' + name + '> does not match' + (t ? ' <' + t.kind + '> opened at line ' + t.line : ''), line);
      i = j + 1; continue;
    }
    const m = /^<([A-Za-z][A-Za-z0-9_]*)(?:#([A-Za-z0-9_\-\x80-\xff]+))?/.exec(src.slice(i, i + 200));
    if (!m) throw bad('unexpected `<`', line);
    const node = { kind: m[1], name: m[2] || '', attrs: [], children: [], text: [], line };
    if (!node.name) node.anon = ++anon;
    i += m[0].length;
    for (;;) {                                                  // السمات
      while (i < n && /\s/.test(src[i])) { if (src[i] === '\n') line++; i++; }
      if (src[i] === '/' && src[i + 1] === '>') { i += 2; node.selfClose = true; break; }
      if (src[i] === '>') { i++; break; }
      if (i >= n) throw bad('unterminated tag <' + node.kind + '>', node.line);
      const am = /^([A-Za-z_][A-Za-z0-9_\-]*)/.exec(src.slice(i, i + 80));
      if (!am) throw bad('unexpected character `' + src[i] + '` in tag <' + node.kind + '>', line);
      i += am[0].length; const a = { key: am[1], line };
      if (src[i] === '=') {
        i++;
        if (src[i] === '{') { const e = matchBrace(src, i); if (e < 0) throw bad('unmatched `{` in attribute ' + a.key, line); a.code = src.slice(i + 1, e); line += (a.code.match(/\n/g) || []).length; i = e + 1; }
        else if (src[i] === '"') { let j = i + 1; while (j < n && src[j] !== '"') { if (src[j] === '\\') j++; j++; } a.code = src.slice(i, j + 1); i = j + 1; }
        else { const vm = /^[^\s>\/]+/.exec(src.slice(i)); a.code = vm ? vm[0] : ''; i += a.code.length; if (!/^-?\d/.test(a.code) && a.code !== 'true' && a.code !== 'false' && a.code !== 'nil') a.code = '"' + a.code + '"'; }
      } else a.code = 'true';
      node.attrs.push(a);
    }
    if (top()) top().children.push(node); else roots.push(node);
    if (!node.selfClose) stack.push(node);
  }
  if (stack.length) throw bad('tag <' + top().kind + '> opened at line ' + top().line + ' is never closed', top().line);
  return roots;
}
function exprAst(code, line) {
  const p = new Parser(lex(code), 'indsin'); const e = p.expr();
  if (p.cur.k !== 'eof') { const q = new Parser(lex(code), 'indsin'); const prog = q.program(); return { t: 'prog', body: prog.body, line }; }
  return e;
}
const isConst = e => (e.t === 'lit' && !!e.const) || e.t === 'num' || e.t === 'str' || e.t === 'bool' || e.t === 'nil' || (e.t === 'un' && isConst(e.e)) || (e.t === 'arr' && e.items.every(isConst));
function litStr(e) { if (!e) return null; if (e.t === 'lit') { if (!e.const) return null; const v = e.v; return typeof v === 'string' ? v : (typeof v === 'number' ? numStr(v) : (typeof v === 'boolean' ? (v ? 'true' : 'false') : null)); } if (e.t === 'str') return e.v; if (e.t === 'num') return numStr(e.v); if (e.t === 'bool') return e.v ? 'true' : 'false'; return null; }

function parseRinAttrs(str) {
  const o = {}; const re = /([A-Za-z_][\w\-]*)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))?/g; let m;
  while ((m = re.exec(str))) o[m[1]] = m[2] !== undefined ? m[2] : (m[3] !== undefined ? m[3] : (m[4] !== undefined ? m[4] : true));
  return o;
}

// ---------------------------------------------------------------- اختصارات النص (Nasij Text Shorthand) — جدول واحد
//   h1…h7   مقاييس العناوين (h1 الأكبر) · g1…g5 درجات الرمادي (g1 أخفّها) · A1…A8 ألوان التمييز (primary, secondary, success, warning, error, info, neutral, highlight)
//   i1…i3   مَيل مائل (i1 italic، i2 ‏12°، i3 ‏20°) · أوزان: t(100) l(300) r(400) m(500) sb(600) b(700) x(800) k(900)
//   زخرفة: s (يتوسّطه خط) u (تسطير) o (خط علوي) · تحويل: up (حروف كبيرة) cap (أوّل الحروف) sc (small-caps) · mono (خط ثابت العرض)
// تُستعمل وسماً <h2 A1>عنوان</h2> أو <b>غامق</b>، أو سمة بلا قيمة <Text h3 b g1>، أو t="h3 b g1" (أو t={expr} حيّة).
// التنفيذ: كل رمز ⇒ صنف in-t-<رمز> (assets/nasij-widgets.css). التركيب حرّ: <Text h2 A3 i1 u>.
const TEXT_TOKENS = (() => {
  const m = {}; const add = (t) => { m[t.toLowerCase()] = t; };
  for (let i = 1; i <= 7; i++) add('h' + i); for (let i = 1; i <= 5; i++) add('g' + i); for (let i = 1; i <= 8; i++) add('A' + i); for (let i = 1; i <= 3; i++) add('i' + i);
  ['t', 'l', 'r', 'm', 'sb', 'b', 'x', 'k', 's', 'u', 'o', 'up', 'cap', 'sc', 'mono'].forEach(add); /* gen */ ["tip1", "tip2", "tip3", "tip4", "tip5", "tip6", "tip7", "tip8", "tip9", "dp1", "dp2", "dp3", "dp4", "dp5", "dp6", "dp7", "hl1", "hl2", "hl3", "hl4", "hl5", "hl6", "hl7", "bx1", "bx2", "bx3", "bx4", "bx5", "gr1", "gr2", "gr3", "gr4", "gr5", "gr6", "an1", "an2", "an3", "an4", "an5", "an6", "an7", "an8", "an9", "fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "al1", "al2", "al3", "btn1", "btn7", "btn13", "btn28", "btn34", "btn2", "btn8", "btn14", "btn29", "btn35", "btn3", "btn9", "btn15", "btn30", "btn36", "btn4", "btn10", "btn16", "btn31", "btn37", "btn5", "btn11", "btn17", "btn32", "btn38", "btn6", "btn12", "btn18", "btn33", "btn39", "btn40", "btn48", "btn41", "btn49", "btn42", "btn50", "btn43", "btn51", "btn44", "btn52", "btn45", "btn53", "btn46", "btn54", "btn47", "btn55", "btn19", "btn20", "btn21", "btn22", "btn23", "btn24", "btn25", "btn26", "btn27", "btn56", "btn57", "btn58", "btn59"].forEach(add); /* end */ return m;
})();
const TEXT_CLASSES = new Set(['text', 'button', 'link', 'badge', 'tag', 'chip', 'label', 'menuitem', 'tabitem', 'bubble', 'typewriter', 'tx']);
for (const t of Object.keys(TEXT_TOKENS)) { const c = TEXT_TOKENS[t]; if (!KINDS[t]) KINDS[t] = /^btn\d+$/.test(t) ? ['button', 'button'] : [/^h[1-6]$/.test(t) ? t : 'span', 'tx']; }   // <h1>…<h7> · <b> · <i2> · <A1> … كوسوم قائمة بذاتها

// ---------------------------------------------------------------- لون الشاشة والثيم
class LinkedMap extends Map {                 // عموميات المفسّر: متغيرات warp تعيش في حالة indsin S
  constructor(S, names) { super(); this.S = S; this.names = names; }
  has(k) { return this.names.has(k) || super.has(k); }
  get(k) { return this.names.has(k) ? fromJS(this.S[U.dec(k)]) : super.get(k); }
  set(k, v) { if (this.names.has(k)) { this.S[U.dec(k)] = toJS(v); return this; } return super.set(k, v); }
}

/** يصرِّف مصدر indsin إلى {html, css, bindings, handlers, rinCode, warps, containers} */
function compileIndsin(source, interp, pre) {
  let rin = '', src = '', roots; const containers = []; const rinBlocks = [];
  const warps = new Set((pre && pre.warps) || []);
  if (pre) roots = pre.roots;                      // شجرة جاهزة (واجهة ui() من Rin)
  else {
    src = stripComments(U.enc(source));
    // <Rin>…</Rin> شيفرة إعداد (تُشغَّل قبل بناء الواجهة) · <Rin defer> أو <Rin ready> بعد بنائها · <Rin src="f.rin" /> ملف خارجي (كـ <script src defer>)
    src = src.replace(/<Rin((?:\s+[^>]*?)?)\/>|<Rin((?:\s+[^>]*?)?)>([\s\S]*?)<\/Rin\s*>/g, (all, a1, a2, c) => {
      const at = parseRinAttrs(a1 !== undefined ? a1 : (a2 || '')); c = c || '';
      if (at.src || at.defer || at.ready) rinBlocks.push({ code: c, src: at.src || null, defer: !!(at.defer || at.ready) });
      else rin += c + '\n';
      return '\n'.repeat((all.match(/\n/g) || []).length);
    });
    rin = rin.replace(/@container\.(storage|api)=([A-Za-z_][A-Za-z0-9_]*)([\s\S]*?)\.end\/container\.\1/g, (_, kind, name, body) => {
      containers.push({ kind, name, body }); return '\n'.repeat((body.match(/\n/g) || []).length);
    });
    rin = rin.replace(/^(\s*)warp\s+([A-Za-z_][A-Za-z0-9_]*)\s*=/gm, (_, sp, n) => { warps.add(n); return sp + 'let ' + n + ' ='; });
    roots = parseMarkup(src);
    if (/<Piano\b|\bpn_[a-z_]+\(|\bpiano\.[A-Za-z_]/.test(src + rin) && !/@import\s+"piano"/.test(rin)) rin = '@import "piano"; ' + rin;
  }
  const warpTags = roots.filter(r => r.kind.toLowerCase() === 'warp');
  for (const w of warpTags) for (const a of w.attrs) warps.add(a.key);
  // <Define name="Price" props="label,amount=0"> … <Slot/> … </Define> ثم <Price label="x" amount={n}>…</Price> — مكوّنات بالوسوم بلا شيفرة Rin
  const defs = new Map();
  roots = roots.filter(r => {
    if (r.kind.toLowerCase() !== 'define') return true;
    const strip = c => (c || '').replace(/^"|"$/g, '');
    const nm = strip((r.attrs.find(a => a.key === 'name') || {}).code), pr = strip((r.attrs.find(a => a.key === 'props') || {}).code);
    if (!nm) throw new RinError('E0012', '<Define> needs name="…"', r.line);
    const props = pr.split(',').map(x => x.trim()).filter(Boolean).map(x => { const i = x.indexOf('='); return i < 0 ? { name: x } : { name: x.slice(0, i).trim(), def: x.slice(i + 1).trim() }; });
    defs.set(nm.toLowerCase(), { name: nm, props, tpl: r.children, text: r.text, line: r.line }); return false;
  });
  const view = roots.filter(r => r.kind !== 'Theme' && r.kind.toLowerCase() !== 'warp');
  if (!view.length) throw new RinError('E0012', 'no UI root element found (expected a tag such as <Column>)', 1);
  const st = { used: new Set(), bindings: [], handlers: [], theme: {}, screen: '', cw: 0, ch: 0, locals: [], warps, containers: new Set([].concat((pre && pre.containers) ? Array.from(pre.containers) : [], containers.map(c => c.name))), diags: [] };
  const uid = (node) => {
    const base = node.name || 'n' + node.anon; let id = 'i-' + base, c = id, k = 2;
    while (st.used.has(c) || (pre && pre.exists && pre.exists(c))) c = id + '-' + k++; st.used.add(c); return c;
  };
  for (const t of roots.filter(r => r.kind === 'Theme')) for (const a of t.attrs) { const e = exprAst(a.code, a.line); const s = litStr(e); if (s !== null && a.key !== 'active' && a.key !== 'dark' && a.key !== 'mode') st.theme[a.key] = s; }
  const isLocal = n => st.locals.some(l => l.has(n));
  const rewriteActions = (e) => {           // increment(x) ⇒ __act("increment","x")
    if (!e || typeof e !== 'object') return e;
    if (e.t === 'call' && e.f.t === 'var' && ACTIONS.has(e.f.name) && !interp.has(e.f.name) && e.args.length && e.args[0].t === 'var')
      return { t: 'call', f: { t: 'var', name: '__act', line: e.line }, args: [{ t: 'str', v: e.f.name }, { t: 'str', v: e.args[0].name }].concat(e.args.slice(1).map(rewriteActions)), line: e.line };
    for (const k of Object.keys(e)) { const v = e[k]; if (Array.isArray(v)) e[k] = v.map(x => (x && typeof x === 'object') ? rewriteActions(x) : x); else if (v && typeof v === 'object' && v.t) e[k] = rewriteActions(v); }
    return e;
  };
  const evalCode = (ast, envf) => {
    ast = rewriteActions(ast);
    if (ast.t === 'prog') { const fs = ast.body.map(s => interp.stmt(s)); return (env) => { let r = null; for (const f of fs) { const x = f(env); if (x instanceof Ret) return x.v; } return r; }; }
    return interp.expr(ast);
  };


  // ---------------------------------------------------------------- مكوّنات Rin: دالة تُرجع شجرة ui() تحلّ محل وسم مخصّص
  const compCounter = { n: 5000 }; let compDepth = 0;
  function findComponent(kind) {
    if (interp.components.has(kind)) return interp.components.get(kind);
    const nm = U.enc(kind); if (interp.has(nm)) { const f = interp.get(nm); if (typeof f === 'function' && !f.builtin) return f; }
    return null;
  }
  function attrValue(a) {                                  // قيمة سمة لمكوّن: ثابتة وقت الترجمة، والمعالجات كسولة
    const ast = a.ast || exprAst(a.code, a.line); const f = evalCode(ast);
    if (EVENTS[a.key] && !(ast.t === 'fn' || ast.t === 'var' || ast.t === 'lit')) { const g = function () { return f(new Env(interp.globals)); }; g.arity = 0; g.rinName = 'handler'; return g; }
    return f(new Env(interp.globals));
  }
  function markupToUi(node) {
    const m = new RMap(); m.set('kind', U.enc(node.kind)); if (node.name) m.set('id', U.enc(node.name));
    const props = new RMap(); for (const a of node.attrs) props.set(U.enc(a.key), attrValue(a)); m.set('props', props);
    const kids = node.text.map(t => t).concat(node.children.map(markupToUi)); m.set('children', kids); return m;
  }
  function expandComponent(v, fn) {
    if (++compDepth > 40) { compDepth = 0; throw new RinError('E0012', 'component `' + v.kind + '` expands recursively without end', v.line); }
    try {
      const props = new RMap(); for (const a of v.attrs) props.set(U.enc(a.key), attrValue(a));
      if (v.text.length && !props.has('text')) props.set('text', v.text.join(' '));
      if (v.name && !props.has('id')) props.set('id', U.enc(v.name));
      const kids = v.text.map(t => t).concat(v.children.map(markupToUi));
      let out = domCall(fn, [props, kids]);
      if (out === null || out === undefined) return null;
      if (Array.isArray(out)) { const w = new RMap(); w.set('kind', 'Container'); w.set('props', new RMap()); w.set('children', out); out = w; }
      return uiNodeFromRin(out, compCounter);
    } finally { compDepth--; }
  }

  // ---------------------------------------------------------------- <Define>/<Slot>: استبدال نصي للخصائص ثم إدراج أبناء موضع الاستدعاء
  let defDepth = 0;
  const substCode = (code, map) => String(code).split(/("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')/).map((p, i) => i % 2 ? p : p.replace(/(?<![.\w])[A-Za-z_]\w*/g, id => Object.prototype.hasOwnProperty.call(map, id) ? map[id] : id)).join('');
  const substText = (t, map) => { let out = '', i = 0; while (i < t.length) { const j = t.indexOf('{', i); if (j < 0) { out += t.slice(i); break; } const e = matchBrace(t, j); if (e < 0) { out += t.slice(i); break; } out += t.slice(i, j + 1) + substCode(t.slice(j + 1, e), map) + '}'; i = e + 1; } return out; };
  function cloneSub(n, map, call) {
    const o = { kind: n.kind, name: n.name, attrs: n.attrs.map(a => ({ key: a.key, line: a.line, code: substCode(a.code, map) })), children: [], text: n.text.map(t => substText(t, map)), line: n.line };
    if (!o.name) o.anon = ++compCounter.n;
    for (const c of n.children) { if (c.kind.toLowerCase() === 'slot') { o.children.push(...call.children); o.text.push(...call.text); } else o.children.push(cloneSub(c, map, call)); }
    return o;
  }
  function expandDefine(v, def) {
    if (++defDepth > 40) { defDepth = 0; throw new RinError('E0012', '<' + def.name + '> expands recursively without end', v.line); }
    try {
      const map = {}; for (const p of def.props) { const a = v.attrs.find(x => x.key === p.name); map[p.name] = '(' + (a ? a.code : (p.def !== undefined ? p.def : 'nil')) + ')'; }
      const kids = def.tpl.map(c => cloneSub(c, map, v));
      const root = kids.length === 1 ? kids[0] : { kind: 'Container', name: '', attrs: [], children: kids, text: [], line: v.line, anon: ++compCounter.n };
      for (const a of v.attrs) if (!def.props.some(p => p.name === a.key)) { const k = root.attrs.findIndex(x => x.key === a.key); const na = { key: a.key, line: a.line, code: a.code }; if (k >= 0) root.attrs[k] = na; else root.attrs.push(na); }
      if (v.name) root.name = v.name;
      return root;
    } finally { defDepth--; }
  }

  function emit(v, depth, isRoot) {
    if (v.kind === 'Each') return emitEach(v, depth);
    const lk = v.kind.toLowerCase();
    if (!KINDS[lk] && defs.has(lk)) return emit(expandDefine(v, defs.get(lk)), depth, isRoot);
    if (lk === 'if') v = Object.assign({}, v, { attrs: v.attrs.map(a => (a.key === 'when' || a.key === 'cond') ? Object.assign({}, a, { key: 'visible', ast: undefined }) : a) });   // <If when={x}> ⇒ visible
    if (!KINDS[lk] && interp.components) {                // مكوّن عرّفته Rin: component("Name", fun(props, kids) {…}) أو fun Name(props) {…}
      const cf = findComponent(v.kind);
      if (cf) { const out = expandComponent(v, cf); return out ? emit(out, depth, isRoot) : ''; }
    }
    const info = KINDS[lk] || ['div', 'custom']; const known = !!KINDS[lk];
    if (!known) st.diags.push('unknown component `' + v.kind + '` → generic <div data-indsin-kind>');
    const id = uid(v); let tag = info[0]; const cls = info[1], isVoid = !!info[2];
    const tc = (cls === 'button' || cls === 'menuitem' || cls === 'tabitem') ? 'label' : 'text';
    let attrs = v.attrs.map(a => ({ key: a.key, line: a.line, ast: a.ast || exprAst(a.code, a.line) }));
    // اختصارات النص: وسم رمزي (<h2>, <b>) أو سمة بلا قيمة (<Text h2 b>) أو t="h2 b" ⇒ أصناف in-t-*
    const tokSet = []; { const kt = TEXT_TOKENS[lk]; if (kt && (info[1] === 'tx' || (info[1] === 'button' && /^btn\d+$/.test(lk)))) tokSet.push(kt); }   // <btn1> ⇒ <button class="in-button in-t-btn1">
    if (TEXT_CLASSES.has(cls)) attrs = attrs.filter(a => {
      const c = TEXT_TOKENS[a.key.toLowerCase()];
      if (c && litStr(a.ast) === 'true') { tokSet.push(c); return false; }
      if (a.key === 't') { const sv = litStr(a.ast); if (sv !== null) { sv.split(/\s+/).forEach(w => { const cc = TEXT_TOKENS[w.toLowerCase()]; if (cc) tokSet.push(cc); }); return false; } }
      return true;
    });
    if (lk === 'piano') {                                   // <Piano scene={Poster} width=… /> ⇒ <Image src={pn_uri(Poster)}>
      attrs = attrs.map(a => a.key === 'scene' ? { key: 'src', line: a.line, ast: { t: 'call', f: { t: 'var', name: 'pn_uri', line: a.line }, args: [a.ast], line: a.line } } : a);
    }
    let staticText = null, staticSrc = null;
    for (const a of attrs) { if (a.key === tc) { const s = litStr(a.ast); if (s !== null) staticText = s; } if (a.key === 'src' || a.key === 'url') { const s = litStr(a.ast); if (s !== null) staticSrc = s; } }
    if (v.text.length && !attrs.some(a => a.key === tc)) {
      const t = v.text.join(' ');
      if (t.indexOf('{') >= 0 && !pre) {               // <Text>Count: {n}</Text> ⇒ "Count: " + (n) تفاعلي
        const parts = []; let i = 0, ok = true;
        while (i < t.length) { const j = t.indexOf('{', i); if (j < 0) { parts.push(JSON.stringify(t.slice(i))); break; } if (j > i) parts.push(JSON.stringify(t.slice(i, j))); const e = matchBrace(t, j); if (e < 0) { ok = false; break; } parts.push('(' + t.slice(j + 1, e) + ')'); i = e + 1; }
        if (ok) { attrs.push({ key: tc, line: v.line, ast: exprAst(parts.length === 1 ? parts[0] : '"" + ' + parts.join(' + '), v.line) }); staticText = null; }
        else { attrs.push({ key: tc, line: v.line, ast: { t: 'str', v: t, line: v.line } }); staticText = t; }
      } else { attrs.push({ key: tc, line: v.line, ast: { t: 'str', v: t, line: v.line } }); staticText = t; }
    }
    let at = ' id="' + id + '" class="in-' + cls + tokSet.map(t => ' in-t-' + t).join('') + '" data-indsin-kind="' + htmlEsc(v.kind) + '"';
    const extra = { checkbox: ' type="checkbox"', switch: ' type="checkbox" role="switch"', radio: ' type="radio"', slider: ' type="range"', button: ' type="button"', menuitem: ' type="button"', fab: ' type="button"',
      dialog: ' role="dialog" aria-modal="true"', sheet: ' role="dialog" aria-modal="true"', table: ' role="table"', tablerow: ' role="row"', banner: ' role="status"', tabs: ' role="tablist"', tabitem: ' type="button" role="tab"',
      carousel: ' role="region" aria-roledescription="carousel"' };
    at += extra[cls] || ''; if (lk === 'tabpanel') at += ' role="tabpanel"';
    if (cls === 'image' && staticSrc) at += ' src="' + htmlEsc(staticSrc) + '"'; if (cls === 'image') at += ' alt=""';
    if (cls === 'text') { const sz = attrs.find(a => a.key === 'size'); const s = sz && litStr(sz.ast); if (s === 'heading') tag = 'h1'; else if (s === 'title') tag = 'h2'; else if (s === 'subtitle') tag = 'h3'; }
    if (cls === 'input' && tag === 'input') {
      const ty = attrs.find(a => a.key === 'type'); if (ty && litStr(ty.ast) !== null) at += ' type="' + htmlEsc(litStr(ty.ast)) + '"';
      if (lk === 'search') at += ' type="search"'; if (lk === 'date') at += ' type="date"'; if (lk === 'time') at += ' type="time"';
    }
    if (lk === 'heading') { const lv = attrs.find(a => a.key === 'level'); const s = lv && litStr(lv.ast); if (s && /^[1-6]$/.test(s)) tag = 'h' + s; }
    const pad = '  '.repeat(depth); let html = pad + '<' + tag + at + '>';
    if (cls === 'accordion' || cls === 'dropdown') { const t = attrs.find(a => a.key === 'title'); html += (cls === 'accordion' ? '<summary class="in-summary">' : '<summary>') + htmlEsc((t && litStr(t.ast)) || '') + '</summary>'; }
    for (const a of attrs) {
      const k = a.key;
      if (EVENTS[k]) {
        const fnref = (a.ast.t === 'var' && !isLocal(a.ast.name)) || a.ast.t === 'lit';
        st.handlers.push({ id, ev: EVENTS[k], code: evalCode(a.ast), fnref, line: a.line, locals: st.locals.length ? st.locals.slice() : null }); continue;
      }
      if (isRoot && (k === 'screen' || k === 'canvas_width' || k === 'canvas_height' || k === 'canvas' || k === 'canvas_bg')) {
        const s = litStr(a.ast);
        if (k === 'screen') st.screen = s; else if (k === 'canvas_width') st.cw = parseInt(s, 10) || 0; else if (k === 'canvas_height') st.ch = parseInt(s, 10) || 0;
        else st.bindings.push({ id: 'indsin-root', key: 'canvas', ast: a.ast, dyn: !isConst(a.ast), f: evalCode(a.ast) });
        continue;
      }
      if (isRoot && ROOT_ONLY.has(k)) continue;
      if (k === 'mask' || k === 'extends' || k === 'style') continue;
      const dyn = !isConst(a.ast);
      st.bindings.push({ id, key: k, ast: a.ast, dyn, f: evalCode(a.ast), locals: st.locals.length ? st.locals.slice() : null });
      const field = ['rating', 'pagination', 'input', 'checkbox', 'switch', 'slider', 'radio', 'stepper', 'segmented', 'otp', 'calendar'].includes(cls);
      if (field && (k === 'value' || k === 'checked' || k === 'page' || (k === 'current' && cls === 'pagination')) && a.ast.t === 'var' && st.warps.has(a.ast.name) && !isLocal(a.ast.name))
        st.handlers.push({ id, ev: '__bind__', bind: [U.dec(a.ast.name), k] });
      if (field && (k === 'value' || k === 'checked') && a.ast.t === 'mem' && a.ast.o.t === 'var' && st.containers.has(a.ast.o.name) && !isLocal(a.ast.o.name))
        st.handlers.push({ id, ev: '__bindc__', bind: [U.dec(a.ast.o.name), U.dec(a.ast.name), k] });
    }
    if (staticText !== null && (tc === 'text' || tc === 'label')) html += htmlEsc(staticText);
    if (isVoid) return html + '\n';
    if (v.children.length) html += '\n';
    for (const c of v.children) html += emit(c, depth + 1, false);
    return html + (v.children.length ? pad : '') + '</' + tag + '>\n';
  }

  function emitEach(v, depth) {
    let list = null, item = 'it', idx = 'i';
    for (const a of v.attrs) { const e = exprAst(a.code, a.line); if (a.key === 'list') list = evalCode(e); else if (a.key === 'item') item = litStr(e) || item; else if (a.key === 'index') idx = litStr(e) || idx; }
    const id = uid(v); const saveB = st.bindings, saveH = st.handlers;
    st.bindings = []; st.handlers = []; st.locals.push(new Set([item, idx]));
    let tpl = ''; for (const c of v.children) tpl += emit(c, 0, false);
    st.locals.pop(); const bs = st.bindings, hs = st.handlers; st.bindings = saveB; st.handlers = saveH;
    st.bindings.push({ id, key: '__each__', each: { list, tpl, bs, hs, item, idx } });
    return '  '.repeat(depth) + '<div id="' + id + '" class="in-each" style="display:contents"></div>\n';
  }

  let html = ''; for (const r of view) html += emit(r, 2, !(pre && pre.fragment));
  const themeCss = ':root{' + Object.keys(st.theme).map(k => '--in-' + k + ':' + st.theme[k] + ';').join('') + '}';
  let w = st.cw, h = st.ch; if (st.screen && SCREENS[st.screen]) { w = SCREENS[st.screen][0]; h = SCREENS[st.screen][1]; }
  const screenCss = (w ? '.in-screen{max-width:' + w + 'px;margin-inline:auto}' : '') + (h ? '.in-screen{min-height:' + h + 'px}' : '');
  const warpInits = []; for (const w of warpTags) for (const a of w.attrs) warpInits.push({ name: a.key, f: evalCode(exprAst(a.code, a.line)) });
  return { html, css: themeCss + screenCss, st, rin, rinBlocks, containers, warps, warpInits, diags: st.diags };
}

/* ===== 08-mount.js ===== */
// ============================================================================
//  RinWeb — 08 تركيب تطبيق indsin في عنصر DOM (يربط المترجم بوقت التشغيل الرسمي)
// ============================================================================
let _INRT = null;
function loadIndsinRuntime() { const IN = new Function('"use strict";\n' + INDSIN_RUNTIME_JS + '\nreturn IN;')(); new Function('IN', NASIJ_WIDGETS_JS)(IN); return IN; }   // + عناصر Nasij

const STORAGE_CFG = new Set(['store', 'storeKey', 'version', 'ttl', 'sync']);
const API_CFG = new Set(['baseUrl', 'path', 'method', 'headers', 'token', 'timeout', 'retry', 'backoff', 'cache', 'every', 'autoload', 'debounce', 'persist', 'pauseHidden', 'query', 'pick', 'body', 'credentials', 'mock', 'append', 'dedupe', 'maxItems', 'stream', 'streamMode']);

/** <Include src="part.indsin" /> — يضمّن ملفاً نصياً (وسوم/Define/Rin) قبل الترجمة، متداخلاً حتى 8 مستويات، مع كشف الدوران */
async function resolveIncludes(src, file, fetcher, chain) {
  chain = chain || [];
  const re = /<Include\s+src\s*=\s*"([^"]+)"\s*\/?>(?:\s*<\/Include>)?/g; let out = '', last = 0, m;
  while ((m = re.exec(src))) {
    const p = resolvePath(dirOf(file || ''), m[1]);
    if (chain.length >= 8 || chain.includes(p)) throw new RinError('E0035', 'Include cycle or too deep: ' + chain.concat(p).join(' → '), 0);
    const t = await fetcher(p); if (t === null || t === undefined) throw new RinError('E0035', 'cannot load <Include src="' + m[1] + '">', 0);
    out += src.slice(last, m.index) + await resolveIncludes(t, p, fetcher, chain.concat(p)); last = m.index + m[0].length;
  }
  return out + src.slice(last);
}

async function mountIndsin(source, target, opts) {
  opts = opts || {};
  if (/<Include\b/.test(source)) source = await resolveIncludes(source, opts.file || '', opts.fetcher || defaultFetcher);
  if (typeof document === 'undefined') throw new Error('mountIndsin requires a DOM');
  const interp = new Interpreter({ out: opts.out || ((s) => console.log(U.dec(s).replace(/\n$/, ''))) });
  const dom = new DomCtx(interp); interp.components = dom.components;       // مكوّنات Rin تُسجَّل هنا قبل الترجمة الثانية
  let compiled = compileIndsin(source, interp);
  const IN = loadIndsinRuntime(); const S = IN.state({});
  const lm = new LinkedMap(S, compiled.warps);
  for (const [k, v] of interp.globals.v) Map.prototype.set.call(lm, k, v);
  interp.globals.v = lm;
  const kick = () => { S.__k = ((S.__k | 0) + 1); };

  // إجراءات indsin العامة (increment(x), toggle(x)…) على أي متغير Rin (warp أو let)
  const num0 = v => (typeof v === 'number' ? v : Number(v) || 0), name = n => n;
  const flag = val => (n) => interp.set(n, val);
  const ACT = {
    increment: (n, d) => interp.set(n, num0(interp.get(n)) + num0(d === undefined ? 1 : d)),
    decrement: (n, d) => interp.set(n, num0(interp.get(n)) - num0(d === undefined ? 1 : d)),
    toggle: (n) => interp.set(n, !truthy(interp.get(n))), set: (n, v) => interp.set(n, v),
    reset: (n, d) => interp.set(n, d !== undefined ? d : (typeof interp.get(n) === 'number' ? 0 : '')),
    multiply: (n, d) => interp.set(n, num0(interp.get(n)) * num0(d === undefined ? 2 : d)), negate: (n) => interp.set(n, -num0(interp.get(n))),
    swap: (a, b) => { const t = interp.get(a); interp.set(a, interp.get(b)); interp.set(b, t); }, copy: (d, s) => interp.set(d, interp.get(s)),
    submit: (n) => interp.set(n + '_submitted', true), seek: (n, v) => interp.set(n, num0(v)), scrollTo: (n, v) => interp.set(n, num0(v)),
  };
  for (const k of ['show', 'enable', 'select', 'focus']) ACT[k] = flag(true);
  for (const k of ['hide', 'disable', 'unselect', 'blur']) ACT[k] = flag(false);
  const act = function (action, n, ...rest) { ACT[action](n, ...rest); return null; };
  act.rinName = '__act'; interp.globals.v.set('__act', act);

  for (const w of compiled.warpInits) S[w.name] = toJS(w.f(interp.globals));   // <warp name={init} /> قبل أي شيفرة

  // الحاويات (container.storage / container.api) ← IN.storage / IN.api
  for (const c of compiled.containers) {
    const body = c.body.replace(/(\b\d+(?:\.\d+)?)(ms|s|m|h)\b/g, '"$1$2"');
    const tmp = new Interpreter({ out: () => {} }); tmp.run(preprocess(body), 'container:' + c.name);
    const cfgNames = c.kind === 'storage' ? STORAGE_CFG : API_CFG, fields = {}, cfg = {};
    for (const m of body.matchAll(/\blet\s+([A-Za-z_][A-Za-z0-9_]*)/g)) (cfgNames.has(m[1]) ? cfg : fields)[m[1]] = toJS(tmp.get(m[1]));
    interp.globals.v.set(c.name, IN[c.kind](c.name, fields, cfg));
  }

  installDomHost((k, v) => interp.globals.v.set(k, v), interp, dom);          // document, ready, el, qs, listen, component…

  // مكتبات @import داخل <Rin> (piano…) ثم تشغيل الشيفرة: الملفات الخارجية <Rin src> أولاً ثم الشيفرة المضمَّنة
  const fetcher = opts.fetcher || defaultFetcher, dir = dirOf(opts.file || '');
  const loadExternal = async (b) => { const p = resolvePath(dir, b.src); const t = await fetcher(p); if (t === null || t === undefined) throw new RinError('E0035', 'cannot load <Rin src="' + b.src + '">', 0); return { text: U.enc(t), file: p }; };
  for (const b of compiled.rinBlocks.filter(x => !x.defer && x.src)) { const { text, file } = await loadExternal(b); await resolveImports(U.dec(text), file, fetcher); interp.run(preprocess(text), file); }
  if (compiled.rin.trim()) {
    await resolveImports(U.dec(compiled.rin), opts.file || '', fetcher);
    interp.run(preprocess(compiled.rin), opts.file || 'indsin');
  }
  // وسوم لم تكن معروفة قبل تشغيل Rin قد تكون مكوّنات عرّفتها Rin الآن: ترجمة ثانية تحلّها
  if (compiled.diags.some(d => /^unknown component/.test(d))) compiled = compileIndsin(source, interp);

  const app = bootIndsin(compiled, interp, target, IN, S, kick);
  dom.attach(app);
  // <Rin defer> و<Rin src defer>: تعمل بعد بناء الواجهة، ثم ready(…) — كالسكربتات المؤجَّلة
  for (const b of compiled.rinBlocks.filter(x => x.defer)) {
    let text = b.code, file = opts.file || 'indsin';
    if (b.src) { const r = await loadExternal(b); text = r.text; file = r.file; }
    if (!String(text).trim()) continue;
    await resolveImports(U.dec(text), file, fetcher);
    try { interp.run(preprocess(text), file); } catch (e) { console.error('[indsin] ' + U.dec(String(e.message)) + (e.line ? ' (line ' + e.line + ')' : '')); }
    kick();
  }
  dom.flushReady();
  return app;
}

/** يبني DOM ويشغّل IN.boot لشيفرة indsin مصرَّفة (مشترك بين الوسوم وواجهة ui() من Rin) */
function bootIndsin(compiled, interp, target, IN, S, kick) {
  const genv = interp.globals;
  const reported = new Set();
  const safe = (f, env, line) => () => { try { return toJS(f(env)); } catch (e) { const k = String(e.message); if (!reported.has(k)) { reported.add(k); console.error('[indsin] ' + U.dec(String(e.message)) + (e.line ? ' (line ' + e.line + ')' : '')); } return null; } };
  const mkEnv = (locals, item, idx) => { const e = new Env(genv); return e; };
  const toB = (b, env) => {
    if (b.each) {
      const E = b.each;
      const mk = (item, i) => { const e = new Env(genv); e.v.set(E.item, fromJS(item)); e.v.set(E.idx, i); return e; };
      return [U.dec(b.id), '__each__', [safe(E.list, genv), U.dec(E.tpl),
        (item, i) => { const e = mk(item, i); return E.bs.map(x => toB(x, e)); },
        (item, i) => { const e = mk(item, i); return E.hs.map(x => toH(x, e)); }]];
    }
    const id = U.dec(b.id), key = U.dec(b.key);
    return [id, key, b.dyn ? safe(b.f, env) : (() => { try { return toJS(b.f(env)); } catch (e) { console.error('[indsin] ' + U.dec(e.message)); return null; } })()];
  };
  const toH = (h, env) => {
    const id = U.dec(h.id);
    if (h.ev === '__bind__' || h.ev === '__bindc__') return [id, h.ev].concat(h.bind);
    return [id, h.ev, (ev) => {
      try {
        const e = new Env(env); e.v.set('__ev', ev);
        const r = h.code(e);
        if (h.fnref && typeof r === 'function') { if (r.arity === 0) r(); else r(ev); }
      } catch (x) { console.error('[indsin] handler: ' + U.dec(String(x.message)) + (x.line ? ' (line ' + x.line + ')' : '')); }
      finally { kick(); }
    }];
  };
  const bindings = compiled.st.bindings.map(b => toB(b, genv));
  const handlers = compiled.st.handlers.map(h => toH(h, genv));

  let style = document.getElementById('indsin-base-css');
  if (!style) { style = document.createElement('style'); style.id = 'indsin-base-css'; document.head.appendChild(style); }
  style.textContent = INDSIN_BASE_CSS + NASIJ_WIDGETS_CSS + compiled.css;
  target.innerHTML = '<div class="in-screen" id="indsin-root">\n' + U.dec(compiled.html) + '</div>';
  IN.widgets.init(target);                  // عناصر Nasij تُهيَّأ قبل boot كي يجد الربط الثنائي صنف in-w
  IN.boot(S, bindings, handlers);
  const app = {
    S, IN, interp, compiled, diags: compiled.diags, kick, target, dom: null,
    destroy() { if (app.dom) app.dom.detach(); target.innerHTML = ''; },
    /** يترجم شجرة وسوم/ui() ويدرجها داخل parent قبل ref ثم يفعّل ربطها ومعالجاتها (يستعمله append/prepend في DOM لـ Rin) */
    mountFragment(roots, parent, ref) {
      const c = compileIndsin('', interp, { roots, warps: compiled.warps, containers: compiled.st.containers, fragment: true, exists: id => !!document.getElementById(id) });
      const t = document.createElement('template'); t.innerHTML = U.dec(c.html);
      const nodes = Array.from(t.content.children);
      for (const n of nodes) parent.insertBefore(n, ref || null);
      IN.widgets.init(parent);
      IN.extend(c.st.bindings.map(b => toB(b, genv)), c.st.handlers.map(h => toH(h, genv)), parent);
      return nodes;
    },
    /** يحذف عنصراً وكل ما تحته ويفكّ ربطه */
    unmount(el) { IN.retract([el].concat(Array.from(el.querySelectorAll('[id]'))).map(e => e.id)); if (el.parentNode) el.parentNode.removeChild(el); },
  };
  return app;
}

/* ===== 09-api.js ===== */
// ============================================================================
//  RinWeb — الواجهة العامة
// ============================================================================
function createRuntime(opts) {
  opts = opts || {};
  const buf = [];
  const interp = new Interpreter({ out: opts.out || ((s) => buf.push(s)), file: opts.file });
  return {
    interp, buffer: buf,
    get(n) { return interp.get(n); }, set(n, v) { interp.set(n, v); }, call(n, a) { return interp.call(n, a); },
    run(src, file) { return interp.run(preprocess(U.enc(src)), file); },
    output() { return U.dec(buf.join('')); },
  };
}
function runSource(src, opts) {
  const rt = createRuntime(opts);
  try { rt.run(src, opts && opts.file); }
  catch (e) { if (e instanceof RinError) { rt.error = e; } else throw e; }
  return rt;
}

// ---------------------------------------------------------------- محمِّل الاستيراد (غير متزامن)
// يجلب كل @import "مسار" متداخلاً قبل التشغيل (التشغيل نفسه متزامن). المكتبات المسمّاة (piano…) تأتي من R.libs/R.libLoaders.
const IMPORT_RE = /(?:^|[;\s}])@import\s+"([^"]+)"/g;
async function resolveImports(src, file, fetcher, seen) {
  seen = seen || new Set(); const dir = dirOf(file || '');
  const names = []; let m; IMPORT_RE.lastIndex = 0;
  const bare = src.replace(/\/\/[^\n]*/g, '');
  while ((m = IMPORT_RE.exec(bare))) names.push(U.enc(m[1]));
  for (const nm of names) {
    const mapKey = dir + '\0' + nm;
    if (R.importMap[mapKey]) continue;
    if (R.libs[nm] !== undefined && !/[\/.]/.test(nm)) continue;                // مكتبة مسجّلة (piano)
    if (!/[\/.]/.test(nm) && R.libLoaders[nm]) { R.libs[nm] = await R.libLoaders[nm](); continue; }
    const cands = [resolvePath(dir, U.dec(nm)), U.dec(nm)];
    let got = null, used = null;
    for (const c of cands) { if (R.libs[c] !== undefined) { got = R.libs[c]; used = c; break; } try { const t = await fetcher(c); if (t !== null && t !== undefined) { got = t; used = c; break; } } catch (_) {} }
    if (got === null) throw new RinError('E0035', 'import: cannot load `' + U.dec(nm) + '`', 0);
    R.importMap[mapKey] = used;
    if (R.libs[used] === undefined) { R.libs[used] = U.enc(got); if (!seen.has(used)) { seen.add(used); await resolveImports(got, used, fetcher, seen); } }
  }
}

/* ===== 10-browser.js ===== */
// ============================================================================
//  RinWeb — 10 المحرك داخل المتصفح: يجعل الصفحة تفهم rin / indsin / piano مباشرة
//    <script type="text/rin">…</script>        ينفّذ Rin       (data-out="#id" لعرض المخرجات، data-compile لاستخدام المصرِّف)
//    <script type="text/nasij">…</script>   (= text/indsin؛ Nasij/نسيج هو الاسم الجديد لـ indsin)
//    <script type="text/indsin">…</script>     يبني واجهة indsin تفاعلية (data-target="#id")
//    <script type="text/piano">…</script>      يرسم مشهد piano كـ SVG   (data-scene="Poster" data-target="#id")
//    <indsin-app src="app.indsin">             <piano-view src="art.pia" scene="Poster">
//  أضف  src="…"  لجلب الملف بدل النص الداخلي. المكتبة piano تُحمَّل تلقائياً عند @import "piano".
// ============================================================================
const Config = { pianoUrl: null, native: null };   // native: '/__rin/run' يفعّل الجسر والاحتياط التلقائي
const _hasDOM = typeof document !== 'undefined' && typeof window !== 'undefined';
const _selfDir = (() => { try { const s = document.currentScript && document.currentScript.src; return s ? s.slice(0, s.lastIndexOf('/') + 1) : ''; } catch (_) { return ''; } })();

async function defaultFetcher(p) {
  if (typeof fetch !== 'function') return null;
  const r = await fetch(p); return r.ok ? await r.text() : null;
}
function registerLib(name, src) { R.libs[name] = U.enc(src); }
R.libLoaders.piano = async () => {
  const url = Config.pianoUrl || (_selfDir + 'piano.bundle.rin');
  const t = await defaultFetcher(url);
  if (t === null) throw new RinError('E0035', 'cannot load piano library from ' + url + ' (set Rin.config.pianoUrl or load rin-piano.js)', 0);
  return U.enc(t);
};

/** يرسل المصدر إلى مفسّر Rin الأصلي عبر الجسر (bin/rinweb-serve.js) */
async function runNative(src, opts) {
  opts = opts || {}; const url = opts.url || Config.native || '/__rin/run';
  const r = await fetch(url, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ src }) });
  const j = await r.json();
  return { ok: !!j.ok, code: j.code, stdout: j.stdout || '', stderr: j.stderr || '', ms: j.ms, engine: 'native' };
}

/** تشغيل Rin كاملاً. opts.engine: 'interp' (افتراضي) | 'compile' | 'native' | 'auto' (النواة أولاً ثم المفسّر الأصلي عند العجز) */
async function runRin(src, opts) {
  opts = opts || {};
  const engine = opts.engine || (opts.compile ? 'compile' : (Config.native ? 'auto' : 'interp'));
  const emit = (s) => { if (opts.out) opts.out(s); else if (typeof console !== 'undefined') console.log(U.dec(s).replace(/\n$/, '')); };
  if (engine === 'native') {
    const r = await runNative(src, opts); const txt = U.enc(r.stdout + (r.ok ? '' : r.stderr));
    if (txt) emit(txt); if (!r.ok) { const e = new RinError('', r.stderr.trim() || 'native interpreter failed', 0); e.native = true; throw e; }
    return { engine: 'native', text: () => r.stdout, native: r };
  }
  const buf = []; const out = (s) => { buf.push(s); };
  try {
    await resolveImports(src, opts.file || '', opts.fetcher || defaultFetcher);
    const rt = engine === 'compile' ? new CompiledRuntime({ out }) : createRuntime({ out, file: opts.file });
    if (opts.host) rt.ui = installUiHost(rt, opts.host);         // Rin فوق indsin: ui(), ui_mount()…
    rt.run(src, opts.file || '<rin>');
    rt.engine = engine === 'compile' ? 'compile' : 'interp'; rt.text = () => U.dec(buf.join(''));
    for (const s of buf) emit(s);
    return rt;
  } catch (e) {
    if (engine === 'auto' && e instanceof RinError) {           // النواة عجزت ⇒ جرّب المفسّر الأصلي (الحكم النهائي لديه)
      const r = await runNative(src, opts); const txt = U.enc(r.stdout + (r.ok ? '' : r.stderr));
      if (txt) emit(txt);
      if (!r.ok) { const ne = new RinError('', r.stderr.trim() || 'native interpreter failed', 0); ne.native = true; ne.jsError = e; throw ne; }
      return { engine: 'native', fallback: e, text: () => r.stdout, native: r };
    }
    for (const s of buf) emit(s);                                // أظهر ما طُبع قبل الخطأ
    throw e;
  }
}

/** يشغّل مصدر piano (.pia/.rin) ويُرجع {svg, name} لمشهد محدد أو آخر كتلة piano.Name */
async function renderPiano(src, opts) {
  opts = opts || {};
  const withImport = /@import\s+"piano"/.test(src) ? src : '@import "piano";\n' + src;
  const written = []; const prev = R.onWrite; R.onWrite = (p, d) => { written.push([p, d]); };
  let rt;
  try { rt = await runRin(withImport, { file: opts.file, out: opts.out || (() => {}), engine: opts.compile ? 'compile' : 'interp' }); }
  finally { R.onWrite = prev; }
  let name = opts.scene;
  if (!name) { const all = [...src.replace(/\/\/[^\n]*/g, '').matchAll(/piano\.([A-Za-z_][A-Za-z0-9_]*)/g)]; if (all.length) name = all[all.length - 1][1]; }
  const get = (n) => rt.get(n);
  let svg = null;
  if (name && get(name) !== undefined && get(name) !== null) svg = rt.call('pn_svg', [get(name)]);
  else { const w = written.filter(x => /\.svg$/i.test(x[0])).pop(); if (w) svg = w[1]; }
  if (svg === null) throw new RinError('E0035', 'piano: no scene found (use piano.Name { … } or the scene option)', 0);
  return { svg: U.dec(svg), name, runtime: rt, written };
}

// ---------------------------------------------------------------- الربط التلقائي بالصفحة
async function _text(el) {
  const src = el.getAttribute('src');
  if (!src) return { text: el.textContent, file: '' };
  const t = await defaultFetcher(src); if (t === null) throw new Error('cannot load ' + src);
  return { text: t, file: src };
}
function _target(el, tag) {
  const sel = el.getAttribute('data-target'); let t = sel ? document.querySelector(sel) : null;
  if (!t) { t = document.createElement(tag || 'div'); el.parentNode.insertBefore(t, el.nextSibling); }
  return t;
}
function _showError(host, e, what) {
  console.error('[rin-web] ' + what + ':', e);
  if (host && host.nodeType === 1) { const d = document.createElement('pre'); d.style.cssText = 'color:#b00020;background:#fdecea;padding:8px;border-radius:6px;white-space:pre-wrap;font:13px monospace;direction:ltr;text-align:left';
    d.textContent = what + ': ' + (e && e.message ? U.dec(String(e.message)) : String(e)) + (e && e.line ? ' (line ' + e.line + ')' : ''); host.appendChild(d); }
}
async function _handleScript(el) {
  const type = (el.getAttribute('type') || '').toLowerCase();
  try {
    if (type === 'text/rin') {
      const { text, file } = await _text(el); const sel = el.getAttribute('data-out'); const o = sel ? document.querySelector(sel) : null;
      const host = { target: () => _target(el) };
      await runRin(text, { file, host, compile: el.hasAttribute('data-compile'), out: (s) => { if (o) o.textContent += U.dec(s); else console.log(U.dec(s).replace(/\n$/, '')); } });
    } else if (type === 'text/indsin' || type === 'text/nasij') {
      const { text, file } = await _text(el); const t = _target(el);
      try { await mountIndsin(text, t, { file }); } catch (e) { _showError(t, e, 'indsin'); }
    } else if (type === 'text/piano') {
      const { text, file } = await _text(el); const t = _target(el);
      try { const r = await renderPiano(text, { file, scene: el.getAttribute('data-scene') || undefined }); t.innerHTML = r.svg; } catch (e) { _showError(t, e, 'piano'); }
    }
  } catch (e) { _showError(el.parentNode, e, 'rin-web'); }
}
async function autoload() {
  const list = Array.from(document.querySelectorAll('script[type="text/rin"],script[type="text/indsin"],script[type="text/nasij"],script[type="text/piano"]'));
  for (const el of list) await _handleScript(el);          // بالترتيب (تعتمد النصوص على بعضها)
}
if (_hasDOM && typeof customElements !== 'undefined') {
  class IndsinApp extends HTMLElement {
    async connectedCallback() {
      try { const src = this.getAttribute('src'); const text = src ? await defaultFetcher(src) : this.textContent; if (text === null) throw new Error('cannot load ' + src);
        this.app = await mountIndsin(text, this, { file: src || '' }); } catch (e) { _showError(this, e, 'indsin-app'); }
    }
  }
  class PianoView extends HTMLElement {
    async connectedCallback() {
      try { const src = this.getAttribute('src'); const text = src ? await defaultFetcher(src) : this.textContent; if (text === null) throw new Error('cannot load ' + src);
        const r = await renderPiano(text, { file: src || '', scene: this.getAttribute('scene') || undefined }); this.innerHTML = r.svg; } catch (e) { _showError(this, e, 'piano-view'); }
    }
  }
  if (!customElements.get('indsin-app')) customElements.define('indsin-app', IndsinApp);
  class NasijApp extends IndsinApp {}                                  // <nasij-app src="app.nasij"> — الاسم الجديد لـ indsin-app
  customElements.define('nasij-app', NasijApp);
  if (!customElements.get('piano-view')) customElements.define('piano-view', PianoView);
}
if (_hasDOM && window.RIN_AUTOLOAD !== false) {
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', () => { autoload(); }); else autoload();
}

/* ===== 11-uihost.js ===== */
// ============================================================================
//  RinWeb — 11 تشغيل Rin فوق indsin
//  برنامج Rin عادي (بلا وسوم) يبني واجهة indsin حيّة بنفسه:
//
//    let n = 0;
//    ui_mount(ui("Column", {padding: 16, gap: 8}, [
//      ui("Text",   {size: "title", text: fun() { return "العدّاد: " + n; }}),     // خاصية دالّة = ربط حيّ
//      ui("Button", {label: "زيادة", onTap: fun() { n += 1; }}),                  // حدث = دالّة
//    ]));
//    ui_every(1000, fun() { n += 1; });                                           // مؤقّت يُحدّث الواجهة
//
//  كل خاصية من خصائص indsin مقبولة (padding, bg, color, radius, hover_bg…) بنفس وقت التشغيل الرسمي.
//  الدوال: ui(kind, props, children) · ui_mount(root[, selector]) · ui_refresh() · ui_every(ms, fn)
//          ui_value(id) · ui_stop() · ui_theme("dark"|"light"|"auto")
// ============================================================================
function uiNodeFromRin(v, counter) {
  if (!(v instanceof RMap)) throw rerr('E0004', 'ui: node must be created with ui(kind, props, children) (got ' + rtype(v) + ')');
  const kind = v.get('kind'), props = v.get('props'), kids = v.get('children');
  if (typeof kind !== 'string') throw rerr('E0004', 'ui: node kind must be a string');
  const id = v.get('id');
  const node = { kind: U.dec(kind), name: typeof id === 'string' ? id : '', attrs: [], children: [], text: [], line: R.line };
  if (!node.name) node.anon = ++counter.n;
  if (props instanceof RMap) for (const [k, val] of props) {
    const key = U.dec(String(k)); let ast;
    if (key === 'id') { node.name = strv(val); delete node.anon; continue; }
    if (typeof val === 'function') ast = (EVENTS[key]) ? { t: 'lit', v: val, line: R.line } : { t: 'call', f: { t: 'lit', v: val }, args: [], line: R.line };
    else ast = { t: 'lit', v: val, const: true, line: R.line };
    node.attrs.push({ key, line: R.line, ast });
  }
  if (Array.isArray(kids)) for (const c of kids) { if (typeof c === 'string' || typeof c === 'number') node.text.push(strv(c)); else if (c !== null) node.children.push(uiNodeFromRin(c, counter)); }
  return node;
}

/** يركّب واجهة ui() في DOM ويُرجع التطبيق. root: عقدة Rin أو قائمة عقد */
function mountUiTree(rootVal, target, interp) {
  const counter = { n: 0 };
  const list = Array.isArray(rootVal) ? rootVal : [rootVal];
  const roots = list.map(r => uiNodeFromRin(r, counter));
  const compiled = compileIndsin('', interp, { roots, warps: [] });
  const IN = loadIndsinRuntime(); const S = IN.state({}); const kick = () => { S.__k = ((S.__k | 0) + 1); };
  return bootIndsin(compiled, interp, target, IN, S, kick);
}

/** يضيف دوال ui_* إلى بيئة تشغيل Rin (مفسّر أو مصرِّف). host: {target: عنصر | () => عنصر} */
function installUiHost(rt, host) {
  host = host || {};
  const interp = rt.interp || new Interpreter({ out: () => {} });      // للتقييم الصغير لعقد lit فقط
  const state = { app: null, timers: [] };
  const dom = new DomCtx(interp); installDomHost((k, v) => rt.set(k, v), interp, dom); state.dom = dom;   // document / ready / el / listen … فوق ui()
  const def = (name, arity, fn) => { fn.rinName = name; fn.arity = arity; fn.builtin = true; rt.set(U.enc(name), fn); };
  const el = () => { let t = typeof host.target === 'function' ? host.target() : host.target; if (!t) throw rerr('E0035', 'ui_mount: no target element'); return t; };
  def('ui', -1, (kind, props, children) => {
    const m = new RMap(); m.set('kind', kind); m.set('props', props === undefined || props === null ? new RMap() : props);
    m.set('children', children === undefined || children === null ? [] : children); return m;
  });
  def('ui_mount', -1, (root, selector) => {
    let t = el();
    if (typeof selector === 'string') { const q = document.querySelector(U.dec(selector)); if (!q) throw rerr('E0035', 'ui_mount: selector not found: ' + selector); t = q; }
    if (state.app) state.app.destroy();
    state.app = mountUiTree(root, t, interp); dom.attach(state.app); dom.flushReady(); return true;
  });
  def('ui_refresh', 0, () => { if (state.app) state.app.kick(); return null; });
  def('ui_every', 2, (ms, fn) => {
    if (typeof fn !== 'function') throw rerr('E0004', 'ui_every expects (milliseconds, function)');
    const h = setInterval(() => { try { fn(); } catch (e) { console.error('[ui_every] ' + U.dec(String(e.message))); } if (state.app) state.app.kick(); }, Math.max(10, ms));
    state.timers.push(h); return state.timers.length;
  });
  def('ui_stop', 0, () => { state.timers.forEach(clearInterval); state.timers = []; return null; });
  def('ui_value', 1, (id) => { const e = document.getElementById('i-' + strv(id)); return e ? (e.type === 'checkbox' ? !!e.checked : fromJS(e.value)) : null; });
  def('ui_theme', 1, (m) => { if (state.app) state.app.IN.theme.set(U.dec(strv(m))); return null; });
  return state;
}

/* ===== 12-dom.js ===== */
// ============================================================================
//  RinWeb — 12 DOM لـ Rin: Rin بالنسبة لـ indsin كما JavaScript بالنسبة لـ HTML
//
//  indsin يصف الواجهة (وسوم + خصائص)، وRin يمنحها السلوك: يبحث عن العناصر، يقرأ ويكتب خصائصها،
//  يربط الأحداث، يضيف عناصر ويحذفها، ويعرّف مكوّنات جديدة بدوال عادية.
//
//    <Rin>
//      ready(fun() {                                   // كـ DOMContentLoaded
//        let btn = document.byId("inc");               // كـ getElementById
//        btn.on("tap", fun(ev) { counter.text = "تم"; });
//        document.on("Button", "tap", fun(ev) { print(ev.current.id); });   // تفويض أحداث
//        document.byId("list").append(ui("Text", {text: "عنصر جديد"}));      // إنشاء ديناميكي
//      });
//    </Rin>
//
//  الكائنات هنا خرائط Rin (RMap) بمسارات قراءة/كتابة خاصة، فتصل الدوال إليها بقيم Rin الأصلية
//  (بدون تحويل JS) وتبقى «arity» الدوال سليمة. كتابة `el.text = …` تمرّ على نفس جدول الخصائص P لوقت تشغيل indsin.
// ============================================================================
const _DOM_EVENTS = { tap: 'click', click: 'click', press: 'click', dbltap: 'dblclick', doubletap: 'dblclick', change: 'change', input: 'input', submit: 'submit',
  focus: 'focus', blur: 'blur', hover: 'mouseenter', leave: 'mouseleave', key: 'keydown', keydown: 'keydown', keyup: 'keyup', longpress: 'contextmenu',
  close: 'in-close', swipeleft: 'in-swipel', swiperight: 'in-swiper', scroll: 'scroll', pointerdown: 'pointerdown', pointerup: 'pointerup' };
const _domEvName = n => { const k = U.dec(String(n)); return _DOM_EVENTS[k.toLowerCase()] || k; };
const _enc = s => (s === null || s === undefined) ? null : U.enc(String(s));
const _dec = s => (typeof s === 'string' ? U.dec(s) : (s === null || s === undefined ? '' : String(s)));
const _isFieldNode = n => n && /^(INPUT|TEXTAREA|SELECT)$/.test(n.tagName);
const _fieldValue = n => {
  if (n.type === 'checkbox' || n.type === 'radio') return !!n.checked;
  if ((n.type === 'range' || n.type === 'number') && n.value !== '') return Number(n.value);
  return _enc(n.value);
};

/** يحوّل محدِّد indsin إلى محدِّد CSS: #name ⇒ id، وKind ⇒ نوع المكوّن (Button, Card…) */
function domSelector(sel) {
  return _dec(sel)
    .replace(/#([A-Za-z0-9_\-~\u0080-\uffff]+)/g, (m, id) => '[id="i-' + id + '"]')
    .replace(/(^|[\s>+~,(])([A-Z][A-Za-z0-9]*)(?![A-Za-z0-9_\-])/g, (m, p, k) => p + '[data-indsin-kind="' + k + '" i]');
}
/** يستدعي دالة Rin بعدد الوسائط الذي تقبله (arity) كي لا ترمي E0007 حين تهمل المعالج وسيط الحدث */
function domCall(fn, args) {
  if (typeof fn !== 'function') return null;
  const n = (typeof fn.arity === 'number' && fn.arity >= 0) ? fn.arity : args.length;
  return fn(...args.slice(0, n));
}

/** خريطة Rin بمسارات get/set مخصّصة: المفاتيح الإضافية (accessors) والدوال (methods) تُحلّ ديناميكياً */
class HostMap extends RMap {
  constructor(getters, setters, methods) { super(); this._g = getters; this._s = setters; this._m = methods; this._cache = Object.create(null); }
  get(k) {
    const key = U.dec(String(k));
    if (this._g && key in this._g) return this._g[key].call(this);
    if (this._m && key in this._m) return this._cache[key] || (this._cache[key] = this._wrapMethod(key));
    return null;
  }
  _wrapMethod(key) { const self = this, f = this._m[key]; const w = function (...a) { return f.call(self, ...a); }; w.rinName = key; w.arity = -1; w.builtin = true; return w; }
  set(k, v) {
    const key = U.dec(String(k));
    if (this._s && key in this._s) { this._s[key].call(this, v); return this; }
    throw rerr('E0004', 'cannot assign property `' + key + '` on a ' + (this._kind || 'host') + ' object (read-only or unknown)');
  }
  has(k) { const key = U.dec(String(k)); return !!((this._g && key in this._g) || (this._m && key in this._m)); }
  get size() { return 0; }
  keys() { return [][Symbol.iterator](); }
  entries() { return [][Symbol.iterator](); }
  [Symbol.iterator]() { return [][Symbol.iterator](); }
  forEach() {}
}

/** سياق DOM لتطبيق indsin واحد (يربط وقت التشغيل بعناصر Rin) */
class DomCtx {
  constructor(interp) {
    this.interp = interp; this.app = null; this.ovr = new Map(); this.wrapped = new Set(); this.wraps = new WeakMap();
    this.readyQ = []; this.isReady = false; this.timers = new Map(); this.timerSeq = 0; this.listeners = []; this.components = new Map(); this.counter = { n: 0 };
    this.dyn = 0;
    this.doc = this._makeDoc();
  }
  // ---- دورة الحياة
  attach(app) { this.app = app; app.dom = this; }                                   // الواجهة بُنيت: document صار يعمل (كـ DOM بعد التحليل)
  flushReady() { this.isReady = true; for (let i = 0; i < this.readyQ.length; i++) this._safe(this.readyQ[i], []); this.readyQ = []; if (this.app) this.app.kick(); }   // كـ DOMContentLoaded
  detach() { this.timers.forEach(h => clearInterval(h)); this.timers.clear(); this.listeners.forEach(l => { try { l.n.removeEventListener(l.ev, l.w, l.cap); } catch (_) {} }); this.listeners = []; this.app = null; this.isReady = false; this.ovr.clear(); this.wrapped.clear(); }
  need() { if (!this.app) throw rerr('E0035', 'indsin DOM is not ready yet: wrap this code in ready(fun() { … }) or use <Rin defer>'); return this.app; }
  _safe(fn, args) {
    try { return domCall(fn, args); }
    catch (e) { console.error('[indsin] ' + (e && e.message ? U.dec(String(e.message)) : String(e)) + (e && e.line ? ' (line ' + e.line + ')' : '')); return null; }
    finally { if (this.app) this.app.kick(); }
  }
  get root() { const a = this.need(); return a.target.querySelector('#indsin-root') || a.target; }

  // ---- التغليف
  /** أقرب عنصر indsin (id يبدأ بـ i-) من عقدة DOM، ملفوفاً كخريطة Rin (واحد لكل عقدة) */
  wrap(node) {
    while (node && node.nodeType === 1 && !(node.id && (node.id.indexOf('i-') === 0 || node.id === 'indsin-root'))) node = node.parentElement;
    if (!node || node.nodeType !== 1) return null;
    let w = this.wraps.get(node); if (!w) { w = this._makeEl(node); this.wraps.set(node, w); } return w;
  }
  all(list) { return Array.from(list).map(n => this.wrap(n)).filter(Boolean); }
  scope(node) { return node || this.root; }
  find(scopeNode, sel) { try { return scopeNode.querySelector(domSelector(sel)); } catch (e) { throw rerr('E0004', 'bad selector `' + _dec(sel) + '`'); } }
  findAll(scopeNode, sel) { try { return scopeNode.querySelectorAll(domSelector(sel)); } catch (e) { throw rerr('E0004', 'bad selector `' + _dec(sel) + '`'); } }

  // ---- كتابة الخصائص عبر جدول P (تبقى فوق ربط warp حتى reset)
  setProp(node, key, val) {
    const IN = this.need().IN, P = IN.P; key = _dec(key);
    if (!this.wrapped.has(key)) {
      const orig = P[key];
      P[key] = (el, v) => { const m = this.ovr.get(el.id); const use = (m && m.has(key)) ? m.get(key) : v; (orig || ((e, x) => { e.dataset['in' + key.replace(/(^|_)(\w)/g, (a, b, c) => c.toUpperCase())] = x; }))(el, use); };
      this.wrapped.add(key);
    }
    let m = this.ovr.get(node.id); if (!m) { m = new Map(); this.ovr.set(node.id, m); }
    const jv = (val !== null && typeof val === 'object') ? toJS(val) : (typeof val === 'string' ? U.dec(val) : val);
    m.set(key, jv); P[key](node, jv);
    if (key === 'value' && _isFieldNode(node)) node.dispatchEvent(new Event('input', { bubbles: true }));       // يزامن warp المربوط ثنائياً
    if (key === 'checked' && _isFieldNode(node)) node.dispatchEvent(new Event('change', { bubbles: true }));
    return jv;
  }
  resetProp(node, key) {
    const m = this.ovr.get(node.id); if (!m) return;
    if (key === undefined || key === null) this.ovr.delete(node.id); else { m.delete(_dec(key)); if (!m.size) this.ovr.delete(node.id); }
    this.need().IN.refresh();
  }

  // ---- إنشاء عناصر من وسوم/ui()
  rootsFrom(arg) {
    const out = [];
    const add = (v) => {
      if (v === null || v === undefined) return;
      if (Array.isArray(v)) { v.forEach(add); return; }
      if (typeof v === 'string') {
        if (/</.test(v)) { for (const r of parseMarkup(stripComments(v))) out.push(r); }
        else out.push({ kind: 'Text', name: '', attrs: [{ key: 'text', line: 0, ast: { t: 'str', v, line: 0 } }], children: [], text: [], line: 0, anon: ++this.counter.n });
        return;
      }
      if (v instanceof RMap && v._isEl) throw rerr('E0004', 'append: pass a ui(...) node or markup string, not an existing element');
      out.push(uiNodeFromRin(v, this.counter));
    };
    add(arg); return out;
  }
  /** يدرج عقداً جديدة قبل ref داخل parent ويفعّل ربطها ومعالجاتها */
  insert(parent, ref, arg) {
    const app = this.need(); const roots = this.rootsFrom(arg); if (!roots.length) return [];
    const nodes = app.mountFragment(roots, parent, ref);
    return nodes.map(n => this.wrap(n)).filter(Boolean);
  }
  removeNode(node) { this.need().unmount(node); this.wraps.delete(node); this.ovr.delete(node.id); }

  // ---- مؤقّتات
  every(ms, fn) { const h = setInterval(() => this._safe(fn, []), Math.max(10, Number(ms) || 0)); const id = ++this.timerSeq; this.timers.set(id, h); return id; }
  after(ms, fn) { const id = ++this.timerSeq; const h = setTimeout(() => { this.timers.delete(id); this._safe(fn, []); }, Math.max(0, Number(ms) || 0)); this.timers.set(id, h); return id; }
  cancel(id) { const h = this.timers.get(id); if (h !== undefined) { clearInterval(h); clearTimeout(h); this.timers.delete(id); return true; } return false; }

  // ---- الأحداث
  listen(node, evName, fn, opts) {
    opts = opts || {}; const ev = _domEvName(evName); const ctx = this;
    const cap = ev === 'focus' || ev === 'blur';
    const w = function (e) {
      if (opts.match) { const t = e.target && e.target.closest ? e.target.closest(opts.match) : null; if (!t || !node.contains(t)) return; e = new Proxy(e, { get: (o, k) => k === '__cur' ? t : (typeof o[k] === 'function' ? o[k].bind(o) : o[k]) }); }
      if (opts.once) node.removeEventListener(ev, w, cap);
      ctx._safe(fn, [ctx._makeEvent(e)]);
    };
    node.addEventListener(ev, w, cap); this.listeners.push({ n: node, ev, fn, w, cap }); return w;
  }
  unlisten(node, evName, fn) {
    const ev = evName === undefined || evName === null ? null : _domEvName(evName); let n = 0;
    this.listeners = this.listeners.filter(l => {
      if (l.n === node && (ev === null || l.ev === ev) && (fn === undefined || fn === null || l.fn === fn)) { node.removeEventListener(l.ev, l.w, l.cap); n++; return false; }
      return true;
    });
    return n;
  }
  _makeEvent(e) {
    const ctx = this, cur = e.__cur || null;
    const m = new HostMap({
      type() { return _enc(e.type); },
      target() { return ctx.wrap(e.target); },
      current() { return ctx.wrap(cur || e.currentTarget || e.target); },
      value() { const t = e.target; if (t && _isFieldNode(t)) return _fieldValue(t); return e.detail === undefined || e.detail === null || typeof e.detail === 'object' ? null : (typeof e.detail === 'string' ? _enc(e.detail) : e.detail); },
      key() { return e.key === undefined ? null : _enc(e.key); },
      x() { return e.clientX === undefined ? null : e.clientX; }, y() { return e.clientY === undefined ? null : e.clientY; },
      shift() { return !!e.shiftKey; }, ctrl() { return !!(e.ctrlKey || e.metaKey); }, alt() { return !!e.altKey; },
    }, null, {
      prevent() { e.preventDefault(); return null; }, stop() { e.stopPropagation(); return null; },
    });
    m._kind = 'event'; return m;
  }

  // ---- عنصر
  _makeEl(node) {
    const ctx = this;
    const kindOf = () => _enc(node.getAttribute('data-indsin-kind') || '');
    const nm = () => node.id.replace(/^i-/, '');
    const textKey = () => (/^(Button|IconButton|MenuItem|TabItem|Fab)$/i.test(node.getAttribute('data-indsin-kind') || '') ? 'label' : 'text');
    const m = new HostMap({
      id() { return _enc(nm()); }, kind() { return kindOf(); }, exists() { return node.isConnected; },
      text() { return _enc(node.textContent); },
      value() { return _isFieldNode(node) ? _fieldValue(node) : _enc(node.textContent); },
      checked() { return !!node.checked; },
      visible() { return !node.hidden; },
      disabled() { return !!node.disabled || node.getAttribute('aria-disabled') === 'true'; },
      parent() { return ctx.wrap(node.parentElement); },
      children() { const out = []; const walk = (p) => { for (const c of p.children) { if (c.id && c.id.indexOf('i-') === 0) out.push(ctx.wrap(c)); else walk(c); } }; walk(node); return out; },
      rect() { const r = node.getBoundingClientRect(); return mkMap({ x: r.x, y: r.y, width: r.width, height: r.height }); },
      classes() { return Array.from(node.classList).filter(c => !/^in-/.test(c)).map(_enc); },
    }, {
      text(v) { ctx.setProp(node, textKey(), v); }, value(v) { ctx.setProp(node, 'value', v); }, checked(v) { ctx.setProp(node, 'checked', v); },
      visible(v) { ctx.setProp(node, 'visible', v); }, disabled(v) { ctx.setProp(node, 'enabled', !truthy(v)); },
    }, {
      // خصائص indsin: set("bg","#fff") أو set({bg:…, radius:12}) — get/reset
      set(k, v) { if (k instanceof RMap) { for (const [a, b] of k) ctx.setProp(node, a, b); } else ctx.setProp(node, k, v); return this; },
      get(k) { const key = _dec(k), mm = ctx.ovr.get(node.id); if (mm && mm.has(key)) return fromJS(mm.get(key)); const a = this._g[key]; return a ? a.call(this) : _enc(node.getAttribute(key)); },
      reset(k) { ctx.resetProp(node, k); return this; },
      attr(k, v) { if (v === undefined) return _enc(node.getAttribute(_dec(k))); if (v === null) node.removeAttribute(_dec(k)); else node.setAttribute(_dec(k), _dec(strv(v))); return this; },
      css(k, v) { const p = _dec(k).replace(/[A-Z]/g, c => '-' + c.toLowerCase()); if (v === undefined) return _enc(getComputedStyle(node).getPropertyValue(p)); node.style.setProperty(p, _dec(strv(v))); return this; },
      // أحداث
      on(ev, fn) { ctx.listen(node, ev, fn); return this; },
      once(ev, fn) { ctx.listen(node, ev, fn, { once: true }); return this; },
      off(ev, fn) { return ctx.unlisten(node, ev, fn); },
      emit(ev, detail) { const n = _domEvName(ev); if (n === 'click') node.click(); else node.dispatchEvent(new CustomEvent(n, { bubbles: true, detail: detail === undefined ? null : toJS(detail) })); return this; },
      // أصناف
      addClass(c) { String(_dec(c)).split(/\s+/).filter(Boolean).forEach(x => node.classList.add(x)); return this; },
      removeClass(c) { String(_dec(c)).split(/\s+/).filter(Boolean).forEach(x => node.classList.remove(x)); return this; },
      toggleClass(c, on) { const x = _dec(c); if (on === undefined) node.classList.toggle(x); else node.classList.toggle(x, !!on); return this; },
      hasClass(c) { return node.classList.contains(_dec(c)); },
      // عرض
      show() { ctx.setProp(node, 'visible', true); return this; }, hide() { ctx.setProp(node, 'visible', false); return this; },
      toggle(on) { ctx.setProp(node, 'visible', on === undefined ? node.hidden : !!on); return this; },
      focus() { node.focus(); return this; }, blur() { node.blur(); return this; }, scrollIntoView() { node.scrollIntoView({ block: 'nearest', behavior: 'smooth' }); return this; },
      animate(name, ms) { ctx.setProp(node, 'animate', name); if (ms !== undefined) ctx.setProp(node, 'duration', ms); return this; },
      // بنية
      append(x) { const r = ctx.insert(node, null, x); return r.length === 1 ? r[0] : r; },
      prepend(x) { const r = ctx.insert(node, node.firstChild, x); return r.length === 1 ? r[0] : r; },
      before(x) { const r = ctx.insert(node.parentElement, node, x); return r.length === 1 ? r[0] : r; },
      after(x) { const r = ctx.insert(node.parentElement, node.nextSibling, x); return r.length === 1 ? r[0] : r; },
      replace(x) { const p = node.parentElement, nx = node.nextSibling; const r = ctx.insert(p, nx, x); ctx.removeNode(node); return r.length === 1 ? r[0] : r; },
      clear() { Array.from(node.children).forEach(c => { if (!(c.tagName === 'SUMMARY')) ctx.removeNode(c); }); return this; },
      remove() { ctx.removeNode(node); return null; },
      query(sel) { return ctx.wrap(ctx.find(node, sel)); },
      queryAll(sel) { return ctx.all(ctx.findAll(node, sel)); },
      closest(sel) { const c = node.parentElement && node.parentElement.closest(domSelector(sel)); return c ? ctx.wrap(c) : null; },
      contains(o) { return !!(o && o._isEl && node !== o._node && node.contains(o._node)); },
    });
    m._kind = 'element'; m._isEl = true; m._node = node; return m;
  }

  // ---- document
  _makeDoc() {
    const ctx = this;
    const m = new HostMap({
      root() { return ctx.wrap(ctx.root); },
      title() { return _enc(document.title); },
      theme() { return ctx.need().IN.theme.isDark() ? U.enc('dark') : U.enc('light'); },
      isReady() { return ctx.isReady; },
      width() { return window.innerWidth; }, height() { return window.innerHeight; },
    }, { title(v) { document.title = _dec(strv(v)); } }, {
      byId(id) { const n = ctx.need().target.querySelector('[id="i-' + _dec(id).replace(/^i-/, '') + '"]'); return n ? ctx.wrap(n) : null; },
      query(sel) { return ctx.wrap(ctx.find(ctx.root, sel)); },
      queryAll(sel) { return ctx.all(ctx.findAll(ctx.root, sel)); },
      kind(k) { return ctx.all(ctx.findAll(ctx.root, U.enc(String(_dec(k))))); },
      ready(fn) { if (ctx.isReady) { const f = () => ctx._safe(fn, []); queueMicrotask(f); } else ctx.readyQ.push(fn); return null; },
      create(kind, props, children) { const n = new RMap(); n.set('kind', kind); n.set('props', props === undefined || props === null ? new RMap() : props); n.set('children', children === undefined || children === null ? [] : children); return n; },
      append(x) { const r = ctx.insert(ctx.root, null, x); return r.length === 1 ? r[0] : r; },
      on(sel, ev, fn) { ctx.listen(ctx.root, ev, fn, { match: domSelector(sel) }); return null; },
      off(ev, fn) { return ctx.unlisten(ctx.root, ev, fn); },
      emit(ev, detail) { ctx.root.dispatchEvent(new CustomEvent(_domEvName(ev), { bubbles: true, detail: detail === undefined ? null : toJS(detail) })); return null; },
      after(ms, fn) { return ctx.after(ms, fn); }, every(ms, fn) { return ctx.every(ms, fn); }, cancel(h) { return ctx.cancel(h); },
      setTheme(mode) { ctx.need().IN.theme.set(_dec(mode)); return null; }, toggleTheme() { ctx.need().IN.theme.toggle(); return null; },
      component(name, fn) { if (typeof fn !== 'function') throw rerr('E0004', 'component(name, fn) expects a function'); ctx.components.set(_dec(name), fn); return null; },
      toast(msg, o) { const a = ctx.need(); const c = o instanceof RMap ? toJS(o) : {}; const h = a.IN.toast(_dec(strv(msg)), { tone: c.tone, duration: c.duration, pos: c.pos }); const m = new HostMap(null, null, { close() { h.close(); return null; } }); return m; },
      refresh() { if (ctx.app) ctx.app.kick(); return null; },
    });
    m._kind = 'document'; return m;
  }
}

/** يثبّت دوال/كائنات DOM في بيئة Rin: set(name, value) تكتب في العمومي (مفسّر أو مصرِّف) */
function installDomHost(set, interp, ctx) {
  ctx = ctx || new DomCtx(interp);
  interp.domCtx = ctx; interp.components = ctx.components;
  const def = (name, arity, fn) => { fn.rinName = name; fn.arity = arity; fn.builtin = true; set(U.enc(name), fn); };
  set(U.enc('document'), ctx.doc);
  def('ui', -1, (kind, props, children) => {                 // ui(kind, props, children): عقدة واجهة (متاحة في وسوم indsin أيضاً)
    const m = new RMap(); m.set('kind', kind); m.set('props', props === undefined || props === null ? new RMap() : props);
    m.set('children', children === undefined || children === null ? [] : children); return m;
  });
  const D = ctx.doc;
  const call = (name) => (...a) => D.get(U.enc(name))(...a);
  def('ready', -1, call('ready')); def('el', 1, call('byId')); def('qs', 1, call('query')); def('qsa', 1, call('queryAll'));
  def('listen', 3, call('on')); def('toast', -1, call('toast')); def('after', 2, call('after')); def('every', 2, call('every')); def('cancel', 1, call('cancel')); def('component', 2, call('component'));
  return ctx;
}

return { version: "0.1.0", lex, parse, preprocess, Parser, Interpreter, Env, RinError, RMap, R, U, B,
  createRuntime, runSource, show, strv, numStr, equals, truthy, rtype, mkMap, toJSONv, fromJSONv,
  compileToJS, Compiler, CompiledRuntime, OPS, errToMap,
resolveImports, dirOf, resolvePath,
compileIndsin, mountIndsin, parseMarkup, LinkedMap, fromJS, toJS,
runRin, renderPiano, registerLib, autoload, config: Config,
runNative,
mountUiTree, installUiHost,
DomCtx, installDomHost, domSelector, HostMap,
mountNasij: mountIndsin, compileNasij: compileIndsin, NASIJ: { name: "Nasij", arabic: "نسيج", legacy: "indsin", extensions: [".nasij", ".nsj", ".indsin"], types: ["text/nasij", "text/indsin"] },

};
});
