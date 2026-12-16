// tests/indsin_lib/web_test.js — يتحقق في متصفح حقيقي (Chromium/playwright) من مكتبة acme على الويب:
//   دوال js (slug/clamp01/hash) + دوال ts المبنية (slugTs/clampTs) + مكوّنات .inson/.inss + <Fun> مضمّنة + CSS خام.
// الاستعمال: node tests/indsin_lib/web_test.js page.html   (تُنتجه run.sh عبر indsin2web)
const { chromium } = require("playwright");
(async () => {
  const b = await chromium.launch(), p = await b.newPage(), errs = [];
  p.on("pageerror", e => errs.push(String(e)));
  p.on("console", m => { if (m.type() === "error") errs.push(m.text()); });
  await p.goto("file://" + process.argv[2]);
  await p.waitForTimeout(300);
  const text = (await p.innerText("#indsin-root")).split("\n").map(s => s.trim()).filter(Boolean);
  const css = await p.evaluate(() => Array.from(document.styleSheets).map(s => Array.from(s.cssRules).map(r => r.cssText).join("")).join(""));
  const libFns = await p.evaluate(() => Object.keys(IN.libs.acme));
  let fail = 0;
  const ok = (c, m) => { if (!c) { fail++; console.log("FAIL", m); } };
  ok(text.includes("hello-world-demo"), "slug من js: " + text);
  ok(text.includes("193485963"), "hash من js مطابق لنتيجة C++");
  ok(text.includes("1"), "clamp01");
  ok(text.includes("Pill") && text.includes("New"), "مكوّنات .inson/.inss");
  ok(["slugTs", "clampTs", "slug", "clamp01", "hash"].every(f => libFns.includes(f)), "دمج تعريفات ts+js لنفس المكتبة: " + libFns);
  ok(css.includes("acme-chip"), "CSS الخام يصل الصفحة");
  ok(css.includes("min-width: 768px"), "@media يبقى في CSS الويب");
  const rinErr = errs.filter(e => !/acme_greet/.test(e)); // acme_greet من ملف .rin: أصلي فقط (متوقَّع)
  ok(rinErr.length === 0, "أخطاء الصفحة: " + rinErr.join(" | "));
  console.log(fail ? fail + " failed" : "web ok (" + text.length + " lines)");
  await b.close(); process.exit(fail ? 1 : 0);
})();
