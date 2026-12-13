import subprocess, sys, time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen([sys.executable,'-m','http.server','8799','--directory',__import__('os').path.dirname(__import__('os').path.dirname(__import__('os').path.abspath(__file__)))],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1)
try:
  with sync_playwright() as p:
    b=p.chromium.launch(); pg=b.new_page(); logs=[]
    pg.on('pageerror',lambda e:logs.append('PAGEERROR '+str(e))); pg.on('console',lambda m: m.type in('error','warning') and logs.append(m.text))
    pg.goto('http://localhost:8799/demo/rin-dom.html'); pg.wait_for_timeout(1200)
    t=lambda s: pg.inner_text(s)
    print('title',t('#i-title'),'| doc.title',pg.title())
    pg.click('#i-inc'); pg.click('#i-inc'); pg.click('#i-dec'); pg.wait_for_timeout(200); print('count',t('#i-title'))
    pg.click('#i-add'); pg.click('#i-add'); pg.wait_for_timeout(200)
    print('rows',pg.eval_on_selector_all('#i-list > *','e=>e.map(x=>x.id+":"+x.textContent+":"+x.classList.contains("added"))'))
    pg.fill('#i-nm','سارة'); pg.wait_for_timeout(200); print('hello',t('#i-hello'),pg.evaluate('getComputedStyle(document.getElementById("i-hello")).color'))
    print('component',pg.evaluate('document.getElementById("i-b1")&&document.getElementById("i-b1").textContent'), pg.eval_on_selector_all('.in-text','e=>e.map(x=>x.textContent).filter(t=>t.startsWith("tag"))'))
    pg.click('#i-title'); pg.wait_for_timeout(200); print('delegated outline',pg.evaluate('document.getElementById("i-title").style.outline'))
    print(logs or 'no errors'); b.close()
finally: srv.terminate()
