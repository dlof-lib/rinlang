import os as _os
_RW = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))          # tools/rinweb
_REPO = _os.path.dirname(_os.path.dirname(_RW))                            # جذر المستودع
_PIANO = _os.environ.get('PIANO_ROOT', _os.path.join(_os.path.dirname(_REPO), 'piano-1_1_0'))
import subprocess, time, sys, base64, re
from playwright.sync_api import sync_playwright
src = open(_os.path.join(_PIANO,'examples/piano/13_indsin_blocks.rin'), encoding='utf8').read()
html = '''<!doctype html><meta charset=utf-8><script src="/dist/rin-web.js"></script><script src="/dist/rin-piano.js"></script>
<div id="app"></div><script type="text/indsin" data-target="#app">''' + src + '''</script>
<div id="app2"></div><script type="text/indsin" data-target="#app2"><Column#r2><Piano#pp scene={Poster} width=200 height=100 /></Column></script>'''
open(_os.path.join(_RW,'demo','_t13.html'), 'w', encoding='utf8').write(html)
srv = subprocess.Popen([sys.executable, '-m', 'http.server', '8766', '--directory', _RW], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1)
try:
    with sync_playwright() as p:
        b = p.chromium.launch(); pg = b.new_page(); logs = []
        pg.on('console', lambda m: logs.append(m.type + ': ' + m.text)); pg.on('pageerror', lambda e: logs.append('PAGEERROR ' + str(e)))
        pg.goto('http://localhost:8766/demo/_t13.html'); pg.wait_for_timeout(2000)
        art = lambda: pg.get_attribute('#i-art', 'src')
        print('val:', pg.inner_text('#i-val')); a0 = art(); print('art is svg data-uri:', (a0 or '')[:26])
        pg.click('#i-b0'); pg.wait_for_timeout(300); print('after bump:', pg.inner_text('#i-val'), '| image changed:', art() != a0)
        pg.click('#i-b2'); pg.wait_for_timeout(300); print('after ocean:', pg.inner_text('#i-val'))
        svg = base64.b64decode(art().split(',')[1]).decode('utf8'); print('svg starts:', svg[:40].replace('\n', ' '))
        pg.screenshot(path='/tmp/t13.png'); print('\n'.join(l for l in logs if 'error' in l.lower())[:800] or 'no errors'); b.close()
finally: srv.terminate()
