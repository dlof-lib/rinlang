import os as _os
_RW = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))          # tools/rinweb
_REPO = _os.path.dirname(_os.path.dirname(_RW))                            # جذر المستودع
_PIANO = _os.environ.get('PIANO_ROOT', _os.path.join(_os.path.dirname(_REPO), 'piano-1_1_0'))
import subprocess, time, sys
from playwright.sync_api import sync_playwright
srv = subprocess.Popen([sys.executable, '-m', 'http.server', '8765', '--directory', _RW], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(1)
try:
    with sync_playwright() as p:
        b = p.chromium.launch(); pg = b.new_page(viewport={'width': 480, 'height': 1100})
        logs = []; pg.on('console', lambda m: logs.append(m.type + ': ' + m.text)); pg.on('pageerror', lambda e: logs.append('PAGEERROR ' + str(e)))
        pg.goto('http://localhost:8765/demo/index.html'); pg.wait_for_timeout(2500)
        print('OUT:', pg.inner_text('#out'))
        print('SVG in #art:', pg.eval_on_selector('#art', 'e => e.innerHTML.slice(0,80)'))
        print('Title:', pg.inner_text('#i-Title') if pg.query_selector('#i-Title') else 'MISSING')
        if pg.query_selector('#i-Plus'):
            pg.click('#i-Plus'); pg.click('#i-Plus'); pg.wait_for_timeout(300)
            print('after 2 clicks:', pg.inner_text('#i-Title'), '|', pg.inner_text('#i-Info'), '| input =', pg.input_value('#i-Name'))
            pg.fill('#i-Name', '7'); pg.wait_for_timeout(300); print('after typing 7:', pg.inner_text('#i-Title'))
            pg.click('#i-Rst'); pg.wait_for_timeout(300); print('after reset:', pg.inner_text('#i-Title'))
            print('chart src prefix:', pg.get_attribute('#i-Chart', 'src')[:40] if pg.get_attribute('#i-Chart','src') else None)
        pg.screenshot(path='/tmp/demo.png', full_page=True)
        print('\n'.join(l for l in logs if 'error' in l.lower() or 'PAGEERROR' in l)[:1500] or 'no console errors')
        b.close()
finally:
    srv.terminate()
