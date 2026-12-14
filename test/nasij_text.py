import subprocess, sys, time, os
from playwright.sync_api import sync_playwright
root=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
srv=subprocess.Popen([sys.executable,'-m','http.server','8811','--directory',root],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1)
ok=True
def chk(n,c,i=''):
    global ok; print(('PASS ' if c else 'FAIL ')+n, '' if c else i); ok = ok and bool(c)
try:
  with sync_playwright() as p:
    b=p.chromium.launch(); pg=b.new_page(); logs=[]
    pg.on('pageerror',lambda e:logs.append(str(e))); pg.on('console',lambda m: m.type=='error' and logs.append(m.text))
    pg.goto('http://localhost:8811/demo/nasij-text.html'); pg.wait_for_timeout(800)
    cs=lambda s,p: pg.evaluate("([s,p])=>getComputedStyle(document.querySelector(s))[p]",[s,p])
    fs=[float(cs('#i-a%d'%i,'fontSize')[:-2]) for i in range(1,8)]
    chk('h1..h7 descending sizes', all(fs[i]>fs[i+1] for i in range(6)), fs)
    chk('h tags', [pg.evaluate("document.getElementById('i-a%d').tagName"%i) for i in (1,2,6)]==['H1','H2','H6'])
    chk('h1 bold', cs('#i-a1','fontWeight')=='800')
    op=[cs('#i-g%d'%i,'color') for i in range(1,6)]; chk('g1..g5 distinct fading', len(set(op))==5, op)
    chk('A1 primary vs A5', cs('#i-c1','color')!=cs('#i-c5','color'))
    chk('i2 oblique', 'oblique' in cs('#i-n2','fontStyle') or cs('#i-n2','fontStyle')=='italic', cs('#i-n2','fontStyle'))
    chk('b/r weights', cs('#i-wb','fontWeight')=='700' and cs('#i-wr','fontWeight')=='400')
    chk('s strike / u underline', 'line-through' in cs('#i-ws','textDecorationLine') and 'underline' in cs('#i-wu','textDecorationLine'))
    chk('compose h2 A1 i1 u', all(k in pg.get_attribute('#i-mix','class') for k in ('in-t-h2','in-t-A1','in-t-i1','in-t-u')), pg.get_attribute('#i-mix','class'))
    chk('t="h5 b g1"', all(k in pg.get_attribute('#i-str','class') for k in ('in-t-h5','in-t-b','in-t-g1')))
    chk('dynamic t initial', 'in-t-h4' in pg.get_attribute('#i-dyn','class') and 'in-t-A3' in pg.get_attribute('#i-dyn','class'), pg.get_attribute('#i-dyn','class'))
    pg.click('#i-flip'); pg.wait_for_timeout(200); c=pg.get_attribute('#i-dyn','class')
    chk('dynamic t swaps', 'in-t-h1' in c and 'in-t-A5' in c and 'in-t-h4' not in c, c)
    chk('no errors', not logs, logs); b.close()
finally: srv.terminate()
print('ALL PASS' if ok else 'SOME FAILED'); sys.exit(0 if ok else 1)
