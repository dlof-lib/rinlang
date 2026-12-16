// acme-web.js — نفس واجهة plugin الـ C++ (acme.slug/clamp01/hash) لكن بـ JavaScript لصفحة الويب،
// فيعمل الكود نفسه {acme.slug(t)} على الأصلي وعلى الويب. `Indsin` يمرّره وقت تشغيل الصفحة.
Indsin.defineLibrary("acme", {
  functions: {
    slug: function (s) {
      var o = "", dash = false;
      for (const ch of String(s)) {
        if (/[A-Za-z0-9\u0080-￿]/.test(ch)) { o += ch.toLowerCase(); dash = false; }
        else if (!dash && o) { o += "-"; dash = true; }
      }
      return o.replace(/-+$/, "");
    },
    clamp01: function (v) { return Math.min(1, Math.max(0, v)); },
    hash: function (s) { var h = 5381; for (const b of new TextEncoder().encode(String(s))) h = (h * 33 + b) % 1000000007; return h; },
  },
});
