// اختبار متصفح لـ Fx Media: مقارنة قبل/بعد · Lightbox · فلاتر · scrim · lazy · Ken Burns
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch(), errs = [];
  const eq = (a, e, m) => { if (a !== e) { console.error(`${m}: expected ${JSON.stringify(e)}, got ${JSON.stringify(a)}`); process.exit(1); } };
  const p = await (await b.newContext({ viewport: { width: 900, height: 800 } })).newPage(); p.on('pageerror', e => errs.push(String(e)));
  await p.goto('file://' + process.argv[2]); await p.waitForTimeout(500);
  // فلتر وملاءمة وتحميل كسول
  eq(await p.$eval('#i-g2', e => e.style.filter), 'grayscale(100%) contrast(125%) brightness(90%)', 'look:noir');
  eq(await p.$eval('#i-g3', e => e.style.filter), 'sepia(25%) saturate(120%) hue-rotate(-10deg) brightness(105%)', 'look:warm+bright105');
  eq(await p.$eval('#i-g4', e => e.style.objectPosition), '50% 0%', 'fpos:top');
  eq(await p.$eval('#i-g1', e => e.style.objectFit), 'cover', 'fit:cover');
  eq(await p.$eval('#i-g1', e => e.getAttribute('loading')), 'lazy', 'lazy');
  // scrim
  eq(await p.$eval('#i-cap', e => e.classList.contains('in-mscrim')), true, 'scrim class');
  eq(/linear-gradient\(to top/.test(await p.$eval('#i-cap', e => e.style.getPropertyValue('--in-mscrim'))), true, 'scrim gradient');
  // Ken Burns
  eq(/14000ms.*in-kenburns/.test(await p.$eval('#i-kb', e => e.style.animation)) , true, 'kenburns anim');
  eq(/alternate/.test(await p.$eval('#i-kb', e => e.style.animation)), true, 'kenburns alternate');
  // مقارنة
  await p.$eval('#i-cmp', e => e.scrollIntoView({ block: 'center' }));
  const bb = await p.$eval('#i-cmp', e => { const r = e.getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; });
  eq(await p.$eval('#i-cmp .in-cmp-handle', e => e.getAttribute('aria-valuenow')), '50', 'compare initial');
  await p.mouse.move(bb.x + bb.w * .5, bb.y + bb.h / 2); await p.mouse.down(); await p.mouse.move(bb.x + bb.w * .25, bb.y + bb.h / 2); await p.mouse.up();
  eq(await p.$eval('#i-cmp .in-cmp-handle', e => e.getAttribute('aria-valuenow')), '25', 'compare drag');
  await p.focus('#i-cmp .in-cmp-handle'); await p.keyboard.press('ArrowRight'); await p.keyboard.press('Shift+ArrowRight');
  eq(await p.$eval('#i-cmp .in-cmp-handle', e => e.getAttribute('aria-valuenow')), '37', 'compare keys');
  eq(await p.$$eval('#i-cmp .in-cmp-lab', l => l.map(x => x.textContent).join('|')), 'قبل|بعد', 'compare labels');
  // Lightbox
  await p.click('#i-g2'); await p.waitForSelector('.in-lb');
  eq(await p.$eval('.in-lb-count', e => e.textContent), '2 / 4', 'lb count');
  await p.keyboard.press('ArrowRight'); eq(await p.$eval('.in-lb-count', e => e.textContent), '3 / 4', 'lb next');
  await p.click('.in-lb-img'); eq(await p.$eval('.in-lb-img', e => e.classList.contains('is-zoom')), true, 'lb zoom');
  await p.keyboard.press('Escape'); eq(await p.$('.in-lb'), null, 'lb closed');
  await p.focus('#i-g1'); await p.keyboard.press('Enter'); await p.waitForSelector('.in-lb');
  eq(await p.$eval('.in-lb-count', e => e.textContent), '1 / 4', 'lb keyboard open');
  await p.keyboard.press('ArrowLeft'); eq(await p.$eval('.in-lb-count', e => e.textContent), '4 / 4', 'lb wrap');
  await p.click('.in-lb', { position: { x: 5, y: 300 } }); eq(await p.$('.in-lb'), null, 'lb backdrop close');
  eq(await p.$eval('#i-g1', e => e.classList.contains('in-shim')), false, 'shimmer cleared after load'); eq(await p.$eval('#i-g1', e => e.classList.contains('is-in') || e.complete), true, 'shimmer reveal');
  // Duotone · Parallax · Slideshow · inview
  eq(await p.$eval('#i-d1', e => e.style.filter.includes('#in-duo-')), true, 'duotone filter url');
  eq(await p.$$eval('#in-duo-defs filter', f => f.length), 2, 'two duotone filters');
  eq(await p.$eval('#in-duo-defs filter feFuncR', f => f.getAttribute('tableValues')), '0.1059 1', 'duotone table R (#1B1B3A>#FFB703 red channel)');
  eq(await p.$eval('#i-pxi', e => e.style.scale), '1.18', 'parallax scale');
  await p.$eval('#i-px', e => e.scrollIntoView({ block: 'start' })); await p.mouse.wheel(0, 120); await p.waitForTimeout(250);
  eq(await p.$eval('#i-pxi', e => /px/.test(e.style.translate)), true, 'parallax translate on scroll');
  await p.$eval('#i-ss', e => e.scrollIntoView({ block: 'center' }));
  eq(await p.$$eval('#i-ss .in-ss-slide', l => l.length), 3, 'slideshow slides');
  eq(await p.$eval('#i-ss .in-ss-dot[aria-current=true]', e => e.getAttribute('aria-label')), 'Slide 1', 'slideshow first');
  await p.mouse.move(5, 5); await p.waitForFunction(() => document.querySelector('#i-ss .in-ss-dot[aria-current=true]').getAttribute('aria-label') === 'Slide 2', null, { timeout: 7000 });
  await p.click('#i-ss .in-ss-dot:nth-child(3)'); eq(await p.$eval('#i-ss .in-ss-slide.is-active figcaption', e => e.textContent), 'محيط', 'slideshow dot + caption');
  await p.focus('#i-ss'); await p.keyboard.press('ArrowRight'); eq(await p.$eval('#i-ss .in-ss-dot[aria-current=true]', e => e.getAttribute('aria-label')), 'Slide 1', 'slideshow wraps with key');
  eq(await p.$eval('#i-vid', e => e.muted + '|' + e.loop), 'true|true', 'inview video muted+loop');
  // LinkCard
  eq(await p.$eval('#i-lc1 .in-lc-main', e => e.tagName + '|' + e.getAttribute('rel') + '|' + e.target), 'A|noopener noreferrer|_blank', 'linkcard anchor');
  eq(await p.$eval('#i-lc1 .in-lc-site', e => e.textContent), 'YouTube · youtu.be', 'linkcard provider');
  eq(await p.$eval('#i-lc3 .in-lc-main', e => e.tagName), 'DIV', 'javascript: link refused');
  await p.$eval('#i-lc1', e => e.scrollIntoView({ block: 'center' })); await p.click('#i-lc1 .in-lc-media');
  eq(await p.$eval('#i-lc1 iframe', e => e.src.startsWith('https://www.youtube-nocookie.com/embed/aqz-KE-bpKQ') + '|' + e.getAttribute('sandbox').includes('allow-scripts')), 'true|true', 'linkcard embed');
  // Gallery
  eq(await p.$$eval('#i-pics img', l => l.length + '|' + l[1].alt), '4|غابة', 'gallery images');
  await p.$eval('#i-pics', e => e.scrollIntoView({ block: 'center' })); await p.click('#i-pics img:nth-child(3)'); await p.waitForSelector('.in-lb');
  eq(await p.$eval('.in-lb-count', e => e.textContent), '3 / 4', 'gallery lightbox group');
  eq(await p.$eval('.in-lb-cap', e => e.textContent), 'محيط', 'gallery caption');
  eq(await p.$eval('.in-lb-dl', e => e.getAttribute('href').startsWith('data:image')), true, 'lb download href');
  await p.click('.in-lb-img'); const z = await p.$eval('.in-lb-img', e => e.getBoundingClientRect().x);
  await p.mouse.move(450, 400); await p.mouse.down(); await p.mouse.move(520, 430, { steps: 4 }); await p.mouse.up();
  eq(await p.$eval('.in-lb-img', e => e.style.getPropertyValue('--tx') !== ''), true, 'lb pan'); eq(await p.$eval('.in-lb-img', e => e.classList.contains('is-zoom')), true, 'pan keeps zoom');
  await p.keyboard.press('Escape');
  // AudioPlayer
  await p.$eval('#i-au', e => e.scrollIntoView({ block: 'center' }));
  eq(await p.$eval('#i-au .in-au-title', e => e.textContent), 'نغمة اختبار', 'audio title');
  await p.waitForFunction(() => document.querySelector('#i-au audio').duration > 19);
  eq(await p.$eval('#i-au .in-au-time', e => e.textContent), '0:00 / 0:20', 'audio duration');
  await p.click('#i-au .in-au-play'); await p.waitForFunction(() => !document.querySelector('#i-au audio').paused);
  eq(await p.$eval('#i-au', e => e.classList.contains('is-playing')), true, 'audio playing');
  await p.click('#i-au2 .in-au-play'); await p.waitForFunction(() => !document.querySelector('#i-au2 audio').paused);
  eq(await p.$eval('#i-au audio', e => e.paused), true, 'one at a time');
  await p.click('#i-au .in-au-speed'); eq(await p.$eval('#i-au audio', e => e.playbackRate), 1.25, 'audio speed');
  await p.click('#i-au [aria-label="Forward 30 seconds"]'); eq(await p.$eval('#i-au audio', e => e.currentTime >= 20 || e.ended), true, 'audio skip');
  eq(errs.length, 0, 'page errors: ' + errs.join(';'));
  await b.close(); console.log('media browser OK');
})().catch(e => { console.error(e); process.exit(1); });
