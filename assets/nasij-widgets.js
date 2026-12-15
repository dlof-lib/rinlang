/* Nasij (نسيج) — حزمة العناصر الإضافية فوق وقت تشغيل indsin الرسمي.
 * stepper · segmented · otp · calendar · countdown · clock · gauge · copy · markdown · typewriter · toast · bubble · dot
 * تُحقن بعد تحميل IN: كل عنصر يسجّل init(el) وخصائصه، وتُوجَّه P[key] إليه بحسب نوع العنصر.
 * العناصر ذات القيمة (stepper/segmented/otp/calendar) تُصدر in-change (للربط الثنائي مع warp) وchange (للمعالج onChange). */
(function (IN) {
  "use strict";
  const P = IN.P, REG = Object.create(null), wrapped = new Set();
  // النوع = أول صنف in-<kind> مسجَّل بالضبط (فلا تُحسب الأجزاء الداخلية مثل in-stepper-btn عناصر stepper)
  const kindOf = el => { const cl = el.classList; if (cl) for (let i = 0; i < cl.length; i++) { const c = cl[i]; if (c.indexOf("in-") === 0 && REG[c.slice(3)]) return c.slice(3); } return ""; };
  const mk = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
  const num = (v, d) => { const n = Number(v); return isFinite(n) && v !== "" && v !== null && v !== undefined ? n : (d === undefined ? 0 : d); };
  const truthy = v => v === true || v === "true" || v === 1 || v === "1" || v === "on" || v === "yes";
  const REDUCED = () => { try { return matchMedia("(prefers-reduced-motion: reduce)").matches; } catch (e) { return false; } };
  const emit = (el, v) => { el.dispatchEvent(new CustomEvent("in-change", { bubbles: true, detail: v })); el.dispatchEvent(new CustomEvent("change", { bubbles: true, detail: v })); };
  const FALLBACK = (el, key, v) => { el.dataset["in" + key.replace(/(^|_)(\w)/g, (m, a, b) => b.toUpperCase())] = v; };
  const pad = (n, w) => String(Math.trunc(n)).padStart(w || 2, "0");
  const iso = d => d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate());
  const parseISO = s => { const m = /^(\d{4})-(\d{2})-(\d{2})/.exec(String(s || "")); return m ? new Date(+m[1], +m[2] - 1, +m[3]) : null; };

  function define(kind, def) {
    REG[kind] = def;
    Object.keys(def.props || {}).forEach(key => {
      if (wrapped.has(key)) return; wrapped.add(key);
      const orig = P[key];
      P[key] = (el, v, ...rest) => {
        const w = REG[kindOf(el)];
        if (w && w.props && w.props[key]) { ensure(el, w); w.props[key](el, v); return; }
        (orig || ((e, x) => FALLBACK(e, key, x)))(el, v, ...rest);
      };
    });
  }
  function ensure(el, w) { if (el._nw) return; el._nw = 1; el.classList.add("in-w"); if (w.init) w.init(el); }
  function init(root) {
    (root || document).querySelectorAll("[class*='in-']").forEach(el => { const w = REG[kindOf(el)]; if (w) ensure(el, w); });
    if (root && root.nodeType === 1) { const w = REG[kindOf(root)]; if (w) ensure(root, w); }
  }

  // ---------------------------------------------------------------- stepper: − 5 +
  define("stepper", {
    init(el) {
      el._c = { v: 0, min: -Infinity, max: Infinity, step: 1 }; el.tabIndex = 0; el.setAttribute("role", "spinbutton");
      const m = mk("button", "in-stepper-btn", "−"), p = mk("button", "in-stepper-btn", "+"), v = mk("span", "in-stepper-val", "0");
      m.type = p.type = "button"; m.setAttribute("aria-label", "decrease"); p.setAttribute("aria-label", "increase");
      el.replaceChildren(m, v, p);
      const by = d => { const c = el._c; set(el, c.v + d * c.step, true); };
      m.addEventListener("click", () => by(-1)); p.addEventListener("click", () => by(1));
      el.addEventListener("keydown", e => { if (e.key === "ArrowUp" || e.key === "ArrowRight") { by(1); e.preventDefault(); } else if (e.key === "ArrowDown" || e.key === "ArrowLeft") { by(-1); e.preventDefault(); } });
      function set(el, n, fire) { const c = el._c; n = Math.min(c.max, Math.max(c.min, n)); const ch = n !== c.v; c.v = n; paint(el); if (fire && ch) emit(el, n); }
      el._set = set; paint(el);
    },
    props: {
      value: (el, v) => { el._set(el, num(v), false); },
      min: (el, v) => { el._c.min = num(v, -Infinity); el._set(el, el._c.v, false); paint(el); },
      max: (el, v) => { el._c.max = num(v, Infinity); el._set(el, el._c.v, false); paint(el); },
      step: (el, v) => { el._c.step = num(v, 1) || 1; },
    },
  });
  function paint(el) {
    const c = el._c, [m, v, p] = el.children; v.textContent = String(c.v);
    m.disabled = c.v <= c.min; p.disabled = c.v >= c.max; el.setAttribute("aria-valuenow", c.v);
  }

  // ---------------------------------------------------------------- segmented: أزرار متجاورة، واحد نشط
  define("segmented", {
    init(el) { el._c = { items: [], v: null }; el.setAttribute("role", "radiogroup"); },
    props: {
      items: (el, v) => { el._c.items = typeof v === "string" ? v.split(",").map(x => x.trim()).filter(Boolean) : (v || []).map(String); drawSeg(el); },
      value: (el, v) => { el._c.v = v == null ? null : String(v); drawSeg(el); },
    },
  });
  function drawSeg(el) {
    const c = el._c; el.replaceChildren();
    c.items.forEach((t, i) => {
      const b = mk("button", "in-seg-btn" + (String(c.v) === t ? " is-active" : ""), t); b.type = "button"; b.setAttribute("role", "radio"); b.setAttribute("aria-checked", String(c.v) === t ? "true" : "false");
      b.addEventListener("click", () => { if (c.v === t) return; c.v = t; drawSeg(el); emit(el, t); });
      el.appendChild(b);
    });
  }

  // ---------------------------------------------------------------- otp: خانات رمز التحقق
  define("otp", {
    init(el) { el._c = { n: 6, v: "", mask: false }; el.setAttribute("role", "group"); drawOtp(el); },
    props: {
      digits: (el, v) => { el._c.n = Math.max(1, Math.min(12, Math.trunc(num(v, 6)))); drawOtp(el); },
      value: (el, v) => { el._c.v = String(v == null ? "" : v).replace(/\s/g, "").slice(0, el._c.n); fillOtp(el); },
      masked: (el, v) => { el._c.mask = truthy(v); drawOtp(el); },
    },
  });
  function fillOtp(el) { Array.from(el.children).forEach((b, i) => { b.value = el._c.v[i] || ""; }); }
  function drawOtp(el) {
    const c = el._c; el.replaceChildren();
    for (let i = 0; i < c.n; i++) {
      const b = mk("input", "in-otp-cell"); b.type = c.mask ? "password" : "text"; b.inputMode = "numeric"; b.maxLength = 1; b.autocomplete = i ? "off" : "one-time-code"; b.setAttribute("aria-label", "digit " + (i + 1));
      b.addEventListener("input", () => { const cells = Array.from(el.children); const v = b.value.replace(/\D/g, "").slice(-1); b.value = v; sync(); if (v && cells[i + 1]) cells[i + 1].focus(); });
      b.addEventListener("keydown", e => { const cells = Array.from(el.children); if (e.key === "Backspace" && !b.value && cells[i - 1]) { cells[i - 1].focus(); cells[i - 1].value = ""; sync(); } else if (e.key === "ArrowLeft" && cells[i - 1]) cells[i - 1].focus(); else if (e.key === "ArrowRight" && cells[i + 1]) cells[i + 1].focus(); });
      b.addEventListener("paste", e => { const t = (e.clipboardData || window.clipboardData).getData("text").replace(/\D/g, "").slice(0, c.n); if (!t) return; e.preventDefault(); Array.from(el.children).forEach((x, k) => { x.value = t[k] || ""; }); sync(); const cells = Array.from(el.children); (cells[Math.min(t.length, c.n - 1)] || b).focus(); });
      el.appendChild(b);
    }
    fillOtp(el);
    function sync() { const v = Array.from(el.children).map(x => x.value).join(""); if (v === c.v) return; c.v = v; emit(el, v); if (v.length === c.n) el.dispatchEvent(new CustomEvent("in-complete", { bubbles: true, detail: v })); }
  }

  // ---------------------------------------------------------------- calendar: شهر قابل للاختيار
  define("calendar", {
    init(el) { const t = new Date(); el._c = { v: null, y: t.getFullYear(), m: t.getMonth(), min: null, max: null, ws: 0, loc: undefined }; drawCal(el); },
    props: {
      value: (el, v) => { const d = parseISO(v); el._c.v = d ? iso(d) : null; if (d) { el._c.y = d.getFullYear(); el._c.m = d.getMonth(); } drawCal(el); },
      month: (el, v) => { const m = /^(\d{4})-(\d{2})/.exec(String(v)); if (m) { el._c.y = +m[1]; el._c.m = +m[2] - 1; drawCal(el); } },
      min: (el, v) => { const d = parseISO(v); el._c.min = d ? iso(d) : null; drawCal(el); },
      max: (el, v) => { const d = parseISO(v); el._c.max = d ? iso(d) : null; drawCal(el); },
      week_start: (el, v) => { el._c.ws = ((Math.trunc(num(v, 0)) % 7) + 7) % 7; drawCal(el); },
      locale: (el, v) => { el._c.loc = v ? String(v) : undefined; drawCal(el); },
    },
  });
  function drawCal(el) {
    const c = el._c; if (!c) return; el.replaceChildren();
    const fm = new Intl.DateTimeFormat(c.loc, { month: "long", year: "numeric" }), fw = new Intl.DateTimeFormat(c.loc, { weekday: "short" });
    const head = mk("div", "in-cal-head"), prev = mk("button", "in-cal-nav", "‹"), next = mk("button", "in-cal-nav", "›"), title = mk("span", "in-cal-title", fm.format(new Date(c.y, c.m, 1)));
    prev.type = next.type = "button"; prev.setAttribute("aria-label", "previous month"); next.setAttribute("aria-label", "next month");
    prev.addEventListener("click", () => { c.m--; if (c.m < 0) { c.m = 11; c.y--; } drawCal(el); });
    next.addEventListener("click", () => { c.m++; if (c.m > 11) { c.m = 0; c.y++; } drawCal(el); });
    head.append(prev, title, next); el.appendChild(head);
    const grid = mk("div", "in-cal-grid"); grid.setAttribute("role", "grid");
    for (let i = 0; i < 7; i++) grid.appendChild(mk("span", "in-cal-dow", fw.format(new Date(2023, 0, 1 + ((i + c.ws) % 7)))));   // 2023-01-01 = الأحد
    const first = new Date(c.y, c.m, 1), lead = (first.getDay() - c.ws + 7) % 7, days = new Date(c.y, c.m + 1, 0).getDate(), today = iso(new Date());
    for (let i = 0; i < lead; i++) grid.appendChild(mk("span", "in-cal-pad"));
    for (let d = 1; d <= days; d++) {
      const s = iso(new Date(c.y, c.m, d)), b = mk("button", "in-cal-day" + (s === c.v ? " is-active" : "") + (s === today ? " is-today" : ""), String(d)); b.type = "button"; b.dataset.date = s;
      if ((c.min && s < c.min) || (c.max && s > c.max)) b.disabled = true;
      b.setAttribute("aria-pressed", s === c.v ? "true" : "false");
      b.addEventListener("click", () => { c.v = s; drawCal(el); emit(el, s); });
      grid.appendChild(b);
    }
    el.appendChild(grid);
  }

  // ---------------------------------------------------------------- countdown / clock
  const fmtDur = (ms, f) => {
    ms = Math.max(0, ms); const t = Math.ceil(ms / 1000), d = Math.floor(t / 86400), h = Math.floor(t % 86400 / 3600), m = Math.floor(t % 3600 / 60), s = t % 60;
    if (f === "dhms") return d + "d " + pad(h) + ":" + pad(m) + ":" + pad(s);
    if (f === "hms") return pad(Math.floor(t / 3600)) + ":" + pad(m) + ":" + pad(s);
    return pad(Math.floor(t / 60)) + ":" + pad(s);
  };
  define("countdown", {
    init(el) { el._c = { end: null, fmt: "ms", run: true, done: false, left: 0 }; el.setAttribute("role", "timer"); el._t = setInterval(() => { if (!el.isConnected) { clearInterval(el._t); return; } tick(el); }, 250); tick(el); },
    props: {
      seconds: (el, v) => { el._c.end = Date.now() + num(v) * 1000; el._c.done = false; el._c.left = num(v) * 1000; tick(el); },
      to: (el, v) => { const t = typeof v === "number" ? v : Date.parse(v); el._c.end = isFinite(t) ? t : null; el._c.done = false; tick(el); },
      format: (el, v) => { el._c.fmt = String(v || "ms"); tick(el); },
      running: (el, v) => { const c = el._c, r = truthy(v) || v === undefined; if (!r && c.run && c.end) c.left = c.end - Date.now(); if (r && !c.run) c.end = Date.now() + c.left; c.run = r; },
    },
  });
  function tick(el) {
    const c = el._c; if (!c) return; const left = c.end == null ? 0 : (c.run ? c.end - Date.now() : c.left);
    el.textContent = fmtDur(left, c.fmt);
    if (c.end != null && c.run && left <= 0 && !c.done) { c.done = true; el.dispatchEvent(new CustomEvent("in-done", { bubbles: true })); }
  }
  define("clock", {
    init(el) { el._c = { fmt: "HH:mm:ss", tz: undefined, loc: undefined }; el._t = setInterval(() => { if (!el.isConnected) { clearInterval(el._t); return; } drawClock(el); }, 1000); drawClock(el); },
    props: { format: (el, v) => { el._c.fmt = String(v || "HH:mm:ss"); drawClock(el); }, tz: (el, v) => { el._c.tz = v ? String(v) : undefined; drawClock(el); }, locale: (el, v) => { el._c.loc = v ? String(v) : undefined; drawClock(el); } },
  });
  function drawClock(el) {
    const c = el._c; let parts;
    try { parts = Object.fromEntries(new Intl.DateTimeFormat("en-GB", { timeZone: c.tz, hour12: false, year: "numeric", month: "2-digit", day: "2-digit", hour: "2-digit", minute: "2-digit", second: "2-digit" }).formatToParts(new Date()).map(p => [p.type, p.value])); } catch (e) { parts = {}; }
    const H = parts.hour === "24" ? "00" : parts.hour;
    el.textContent = c.fmt.replace(/YYYY|MM|DD|HH|mm|ss/g, t => ({ YYYY: parts.year, MM: parts.month, DD: parts.day, HH: H, mm: parts.minute, ss: parts.second })[t] || t);
  }

  // ---------------------------------------------------------------- gauge: عدّاد نصف دائري
  define("gauge", {
    init(el) {
      el._c = { v: 0, min: 0, max: 100, unit: "", label: "" }; el.setAttribute("role", "meter");
      el.innerHTML = '<svg viewBox="0 0 120 70" aria-hidden="true"><path class="in-gauge-bg" d="M10 60 A50 50 0 0 1 110 60" pathLength="100"/><path class="in-gauge-fg" d="M10 60 A50 50 0 0 1 110 60" pathLength="100" stroke-dasharray="0 100"/></svg><div class="in-gauge-val"></div><div class="in-gauge-lbl"></div>';
      paintGauge(el);
    },
    props: {
      value: (el, v) => { el._c.v = num(v); paintGauge(el); }, min: (el, v) => { el._c.min = num(v); paintGauge(el); }, max: (el, v) => { el._c.max = num(v, 100); paintGauge(el); },
      unit: (el, v) => { el._c.unit = v == null ? "" : String(v); paintGauge(el); }, label: (el, v) => { el._c.label = v == null ? "" : String(v); paintGauge(el); },
    },
  });
  function paintGauge(el) {
    const c = el._c, span = (c.max - c.min) || 1, r = Math.min(1, Math.max(0, (c.v - c.min) / span));
    el.querySelector(".in-gauge-fg").setAttribute("stroke-dasharray", (r * 100).toFixed(2) + " 100");
    el.querySelector(".in-gauge-val").textContent = (Number.isInteger(c.v) ? c.v : c.v.toFixed(1)) + c.unit; el.querySelector(".in-gauge-lbl").textContent = c.label;
    el.setAttribute("aria-valuenow", c.v); el.setAttribute("aria-valuemin", c.min); el.setAttribute("aria-valuemax", c.max);
  }

  // ---------------------------------------------------------------- copy: زر نسخ إلى الحافظة
  define("copy", {
    init(el) {
      el._c = { text: "", label: "Copy", done: "Copied ✓" }; el.type = "button"; el.textContent = el._c.label;
      el.addEventListener("click", async () => {
        const t = el._c.text; let ok = false;
        try { await navigator.clipboard.writeText(t); ok = true; } catch (e) { try { const a = mk("textarea"); a.value = t; a.style.cssText = "position:fixed;opacity:0"; document.body.appendChild(a); a.select(); ok = document.execCommand("copy"); a.remove(); } catch (e2) {} }
        el.textContent = ok ? el._c.done : "✗"; el.classList.toggle("is-done", ok); el.dispatchEvent(new CustomEvent("in-copy", { bubbles: true, detail: t }));
        clearTimeout(el._rt); el._rt = setTimeout(() => { el.textContent = el._c.label; el.classList.remove("is-done"); }, 1500);
      });
    },
    props: { text: (el, v) => { el._c.text = v == null ? "" : String(v); }, label: (el, v) => { el._c.label = String(v); if (!el.classList.contains("is-done")) el.textContent = el._c.label; }, done: (el, v) => { el._c.done = String(v); } },
  });

  // ---------------------------------------------------------------- markdown: مجموعة آمنة (يُهرَّب كل شيء قبل التحويل)
  const esc = s => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  const safeUrl = u => /^(https?:|mailto:|#|\/|\.\/|\.\.\/)/i.test(u) ? u : "#";
  function inline(s) {
    const codes = []; s = s.replace(/`([^`]+)`/g, (m, c) => { codes.push(c); return "\u0000" + (codes.length - 1) + "\u0000"; });
    s = esc(s).replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, (m, t, u) => '<a href="' + safeUrl(u.replace(/&amp;/g, "&")) + '" rel="noopener noreferrer" target="_blank">' + t + "</a>")
      .replace(/\*\*([^*]+)\*\*/g, "<strong>$1</strong>").replace(/(^|[^*])\*([^*\s][^*]*)\*/g, "$1<em>$2</em>").replace(/~~([^~]+)~~/g, "<del>$1</del>");
    return s.replace(/\u0000(\d+)\u0000/g, (m, i) => "<code>" + esc(codes[+i]) + "</code>");
  }
  function md(src) {
    const L = String(src).replace(/\r\n?/g, "\n").split("\n"); let out = "", i = 0;
    while (i < L.length) {
      const l = L[i];
      if (/^```/.test(l)) { const b = []; i++; while (i < L.length && !/^```/.test(L[i])) b.push(L[i++]); i++; out += "<pre><code>" + esc(b.join("\n")) + "</code></pre>"; continue; }
      if (/^\s*\|.*\|\s*$/.test(l) && /^\s*\|?\s*:?-{3,}/.test(L[i + 1] || "")) { const row = (r, t) => "<tr>" + r.trim().replace(/^\||\|$/g, "").split("|").map(c => "<" + t + ">" + inline(c.trim()) + "</" + t + ">").join("") + "</tr>"; let h = "<table>" + row(l, "th"); i += 2; while (i < L.length && /^\s*\|/.test(L[i])) h += row(L[i++], "td"); out += h + "</table>"; continue; }
      let m;
      if ((m = /^(#{1,6})\s+(.*)$/.exec(l))) { out += "<h" + m[1].length + ">" + inline(m[2]) + "</h" + m[1].length + ">"; i++; continue; }
      if (/^(-{3,}|\*{3,})\s*$/.test(l)) { out += "<hr>"; i++; continue; }
      if (/^>\s?/.test(l)) { const b = []; while (i < L.length && /^>\s?/.test(L[i])) b.push(L[i++].replace(/^>\s?/, "")); out += "<blockquote>" + inline(b.join(" ")) + "</blockquote>"; continue; }
      if (/^\s*[-*+]\s+/.test(l) || /^\s*\d+[.)]\s+/.test(l)) { const ord = /^\s*\d+/.test(l), b = []; while (i < L.length && (ord ? /^\s*\d+[.)]\s+/ : /^\s*[-*+]\s+/).test(L[i])) b.push("<li>" + inline(L[i++].replace(/^\s*(?:[-*+]|\d+[.)])\s+/, "")) + "</li>"); out += (ord ? "<ol>" : "<ul>") + b.join("") + (ord ? "</ol>" : "</ul>"); continue; }
      if (!l.trim()) { i++; continue; }
      const b = []; while (i < L.length && L[i].trim() && !/^(#{1,6}\s|```|>|\s*[-*+]\s|\s*\d+[.)]\s|-{3,}$)/.test(L[i])) b.push(L[i++]); out += "<p>" + inline(b.join(" ")) + "</p>";
    }
    return out;
  }
  define("markdown", { props: { text: (el, v) => { el.innerHTML = md(v == null ? "" : v); }, src: (el, v) => { fetch(v).then(r => r.ok ? r.text() : "# الملف غير موجود").then(t => { el.innerHTML = md(t); el.dispatchEvent(new CustomEvent("md:done", { bubbles: true })); }); } } });

  // ---------------------------------------------------------------- typewriter
  define("typewriter", {
    init(el) { el._c = { text: "", speed: 40, loop: false, cur: true }; },
    props: {
      speed: (el, v) => { el._c.speed = Math.max(5, num(v, 40)); }, loop: (el, v) => { el._c.loop = truthy(v); }, cursor: (el, v) => { el._c.cur = !(v === false || v === "false"); el.classList.toggle("no-cursor", !el._c.cur); },
      text: (el, v) => {
        const c = el._c; c.text = v == null ? "" : String(v); clearTimeout(el._tw); el.setAttribute("aria-label", c.text);
        if (REDUCED()) { el.textContent = c.text; return; }
        let i = 0; el.textContent = "";
        const step = () => { el.textContent = c.text.slice(0, ++i); if (i < c.text.length) el._tw = setTimeout(step, c.speed); else { el.dispatchEvent(new CustomEvent("in-done", { bubbles: true })); if (c.loop) el._tw = setTimeout(() => { i = 0; step(); }, 1200); } };
        el._tw = setTimeout(step, c.speed);
      },
    },
  });

  // ---------------------------------------------------------------- bubble / dot (CSS + خصائص بسيطة)
  define("bubble", { props: { from: (el, v) => { el.dataset.from = v === "me" || v === "out" ? "me" : "them"; }, time: (el, v) => { el.dataset.time = v == null ? "" : String(v); }, name: (el, v) => { el.dataset.name = v == null ? "" : String(v); } } });
  define("dot", { props: { pulse: (el, v) => { el.classList.toggle("is-pulse", truthy(v)); }, label: (el, v) => { el.setAttribute("aria-label", String(v)); el.title = String(v); } } });

  // ---------------------------------------------------------------- toast: رسالة عابرة (عنصر show={flag} أو IN.toast(msg, opts))
  function stack() { let s = document.querySelector(".in-toasts"); if (!s) { s = mk("div", "in-toasts"); s.setAttribute("role", "status"); s.setAttribute("aria-live", "polite"); document.body.appendChild(s); } return s; }
  function toast(msg, o) {
    o = o || {}; const t = mk("div", "in-toast-item" + (o.tone ? " tone-" + o.tone : ""), String(msg)); const s = stack(); s.dataset.pos = o.pos || "bottom"; s.appendChild(t);
    const kill = () => { t.classList.add("is-out"); setTimeout(() => { t.remove(); if (o.onClose) o.onClose(); }, REDUCED() ? 0 : 200); };
    t.addEventListener("click", kill); const d = o.duration === undefined ? 3000 : o.duration; if (d > 0) setTimeout(kill, d);
    return { close: kill };
  }
  define("toast", {
    init(el) { el._c = { text: "", tone: "", dur: 3000, pos: "bottom" }; el.hidden = true; },
    props: {
      text: (el, v) => { el._c.text = v == null ? "" : String(v); }, tone: (el, v) => { el._c.tone = String(v || ""); }, duration: (el, v) => { el._c.dur = num(v, 3000); }, position: (el, v) => { el._c.pos = String(v || "bottom"); },
      show: (el, v) => { const on = truthy(v); if (on && !el._open) { el._open = true; el._h = toast(el._c.text || el.textContent, { tone: el._c.tone, duration: el._c.dur, pos: el._c.pos, onClose: () => { el._open = false; el.dispatchEvent(new CustomEvent("in-close", { bubbles: true })); } }); } else if (!on && el._open && el._h) { el._h.close(); } },
    },
  });

  // ---- اختصارات النص الحيّة: t={expr} أو el.set("t", "h2 b A1") ⇒ تبديل أصناف in-t-* (نفس جدول TEXT_TOKENS في المترجم)
  const TOK = (() => { const m = {}, add = t => { m[t.toLowerCase()] = t; }; for (let i = 1; i <= 7; i++) add("h" + i); for (let i = 1; i <= 5; i++) add("g" + i); for (let i = 1; i <= 8; i++) add("A" + i); for (let i = 1; i <= 3; i++) add("i" + i); ["t", "l", "r", "m", "sb", "b", "x", "k", "s", "u", "o", "up", "cap", "sc", "mono"].forEach(add); /* gen */ ["tip1", "tip2", "tip3", "tip4", "tip5", "tip6", "tip7", "tip8", "tip9", "dp1", "dp2", "dp3", "dp4", "dp5", "dp6", "dp7", "hl1", "hl2", "hl3", "hl4", "hl5", "hl6", "hl7", "bx1", "bx2", "bx3", "bx4", "bx5", "gr1", "gr2", "gr3", "gr4", "gr5", "gr6", "an1", "an2", "an3", "an4", "an5", "an6", "an7", "an8", "an9", "fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "al1", "al2", "al3", "btn1", "btn7", "btn13", "btn28", "btn34", "btn2", "btn8", "btn14", "btn29", "btn35", "btn3", "btn9", "btn15", "btn30", "btn36", "btn4", "btn10", "btn16", "btn31", "btn37", "btn5", "btn11", "btn17", "btn32", "btn38", "btn6", "btn12", "btn18", "btn33", "btn39", "btn40", "btn48", "btn41", "btn49", "btn42", "btn50", "btn43", "btn51", "btn44", "btn52", "btn45", "btn53", "btn46", "btn54", "btn47", "btn55", "btn19", "btn20", "btn21", "btn22", "btn23", "btn24", "btn25", "btn26", "btn27", "btn56", "btn57", "btn58", "btn59"].forEach(add); /* end */ return m; })();
  P.t = (el, v) => { (el._tt || []).forEach(c => el.classList.remove(c)); el._tt = String(v == null ? "" : v).split(/\s+/).map(w => TOK[w.toLowerCase()]).filter(Boolean).map(t => "in-t-" + t); el._tt.forEach(c => el.classList.add(c)); };
  IN.widgets = { init, define, toast, md, kinds: () => Object.keys(REG), textTokens: () => Object.keys(TOK).map(k => TOK[k]) };
  IN.toast = toast;
})(IN);
