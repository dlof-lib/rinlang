import os as _os
_RW = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))          # tools/rinweb
_REPO = _os.path.dirname(_os.path.dirname(_RW))                            # جذر المستودع
_PIANO = _os.environ.get('PIANO_ROOT', _os.path.join(_os.path.dirname(_REPO), 'piano-1_1_0'))
import subprocess, sys, time
from playwright.sync_api import sync_playwright
srv = subprocess.Popen([sys.executable,'-m','http.server','8771','--directory',_RW],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1)
try:
    with sync_playwright() as p:
        b=p.chromium.launch(); pg=b.new_page(viewport={'width':460,'height':700}); logs=[]
        pg.on('pageerror',lambda e:logs.append('PAGEERROR '+str(e))); pg.on('console',lambda m: m.type=='error' and logs.append(m.text))
        pg.goto('http://localhost:8771/demo/rin-on-indsin.html'); pg.wait_for_timeout(1800)
        print('title:',pg.inner_text('#i-title'),'| hello:',pg.inner_text('#i-hello'))
        c0=pg.get_attribute('#i-chart','src')
        pg.click('#i-plus'); pg.click('#i-plus'); pg.wait_for_timeout(300)
        print('after 2 clicks:',pg.inner_text('#i-title'),'| chart changed:',pg.get_attribute('#i-chart','src')!=c0)
        pg.fill('#i-name','سارة'); pg.wait_for_timeout(300); print('typed:',pg.inner_text('#i-hello'))
        t1=pg.inner_text('#i-tick'); pg.wait_for_timeout(700); print('ticker:',t1,'->',pg.inner_text('#i-tick'))
        pg.click('#i-dark'); pg.wait_for_timeout(400); print('theme attr:',pg.evaluate('document.documentElement.getAttribute("data-theme")'))
        pg.screenshot(path='/tmp/roi.png'); print(logs or 'no errors'); b.close()
finally: srv.terminate()
