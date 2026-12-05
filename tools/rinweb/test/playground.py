import os as _os
_RW = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))          # tools/rinweb
_REPO = _os.path.dirname(_os.path.dirname(_RW))                            # جذر المستودع
_PIANO = _os.environ.get('PIANO_ROOT', _os.path.join(_os.path.dirname(_REPO), 'piano-1_1_0'))
import subprocess, time
from playwright.sync_api import sync_playwright
R=_REPO
srv = subprocess.Popen(['node','bin/rinweb-serve.js','--port','8769','--root',R],cwd=_RW,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1.2)
try:
    with sync_playwright() as p:
        b=p.chromium.launch(); pg=b.new_page(viewport={'width':520,'height':1000}); logs=[]
        pg.on('pageerror',lambda e:logs.append(str(e))); pg.on('console',lambda m: m.type=='error' and 'favicon' not in m.text and logs.append(m.text))
        pg.goto('http://127.0.0.1:8769/demo/playground.html')
        for eng in ['interp','compile','native']:
            pg.select_option('#eng',eng); pg.click('#run'); pg.wait_for_timeout(900); print(eng,'->',pg.inner_text('#st'),'|',pg.inner_text('#out').split('\n')[0])
        pg.click('#cmp'); pg.wait_for_timeout(1500); print('compare ->',pg.inner_text('#st'))
        pg.select_option('#ex','piano'); pg.dispatch_event('#ex','change'); pg.click('#run'); pg.wait_for_timeout(800); print('piano ->',pg.inner_text('#st'),'| svg:',pg.eval_on_selector('#view','e=>!!e.querySelector("svg")'))
        pg.select_option('#ex','indsin'); pg.dispatch_event('#ex','change'); pg.click('#run'); pg.wait_for_timeout(1200)
        t0=pg.inner_text('#i-t'); pg.click('#i-b'); pg.wait_for_timeout(300); print('indsin ->',t0,'=>',pg.inner_text('#i-t'),'| img:',(pg.get_attribute('#i-p','src') or '')[:22])
        pg.screenshot(path='/tmp/pg.png'); print(logs or 'no errors'); b.close()
finally: srv.terminate()
