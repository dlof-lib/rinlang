// RinWeb: نفس رموز Fx Media والعناصر الجديدة عبر ui("Compare"|"Gallery"|"AudioPlayer"|"LinkCard", …)
const { chromium } = require('playwright'), path = require('path');
(async () => {
  const b = await chromium.launch(), p = await b.newPage(), errs = []; p.on('pageerror', e => errs.push(String(e)));
  await p.route('http://slow.test/**', r => setTimeout(() => r.fulfill({ contentType: 'image/svg+xml', body: '<svg xmlns="http://www.w3.org/2000/svg" width="4" height="4"/>' }), 900));
  await p.goto('file://' + path.join(__dirname, 'rinweb_media.html'), { waitUntil: 'domcontentloaded' }); await p.waitForTimeout(400);
  if (!(await p.$eval('#slow, #i-slow', e => e.classList.contains('in-shim')))) { console.error('shimmer not shown while loading'); process.exit(1); }
  await p.waitForFunction(() => document.querySelector('#slow, #i-slow').classList.contains('is-in'), null, { timeout: 5000 });
  if (await p.$eval('#slow, #i-slow', e => e.classList.contains('in-shim'))) { console.error('shimmer not cleared'); process.exit(1); }
  const r = await p.evaluate(() => ({ cmp: document.querySelector('.in-cmp-handle')?.getAttribute('aria-valuenow'), filt: document.querySelector('img[loading]')?.style.filter,
    lb: document.querySelector('[data-lightbox]')?.dataset.lightbox, gal: document.querySelectorAll('.in-gallery img').length, au: document.querySelector('.in-au-title')?.textContent, lc: document.querySelector('.in-lc-site')?.textContent }));
  const exp = { cmp: '30', filt: 'grayscale(100%) contrast(125%) brightness(90%)', lb: 'g', gal: 2, au: 'T', lc: 'YouTube · youtu.be' };
  for (const k in exp) if (r[k] !== exp[k] || errs.length) { console.error('rinweb media:', k, JSON.stringify(r), errs); process.exit(1); }
  await b.close(); console.log('rinweb media OK');
})();
