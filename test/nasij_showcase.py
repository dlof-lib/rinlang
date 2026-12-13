import subprocess, sys, time, os
from playwright.sync_api import sync_playwright
root=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
srv=subprocess.Popen([sys.executable,'-m','http.server','8801','--directory',root],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1)
ok=True
def chk(name,cond,info=''):
    global ok; print(('PASS ' if cond else 'FAIL ')+name, info if not cond else ''); ok = ok and bool(cond)
try:
  with sync_playwright() as p:
    b=p.chromium.launch(); ctx=b.new_context(permissions=['clipboard-read','clipboard-write']); pg=ctx.new_page(); logs=[]
    pg.on('pageerror',lambda e:logs.append('PAGEERROR '+str(e))); pg.on('console',lambda m: m.type=='error' and logs.append(m.text))
    pg.goto('http://localhost:%d/demo/nasij-showcase.html'%8801); pg.wait_for_timeout(1000)
    T=lambda s: pg.inner_text(s).strip()
    chk('stepper initial', T('#i-st .in-stepper-val')=='2' and 'الكمية: 2' in T('#i-qtyTxt'), T('#i-qtyTxt'))
    pg.click('#i-st .in-stepper-btn >> nth=1'); pg.wait_for_timeout(200)
    chk('stepper two-way', 'الكمية: 3' in T('#i-qtyTxt') and T('#i-g .in-gauge-val')=='30%', T('#i-qtyTxt')+'|'+T('#i-g .in-gauge-val'))
    pg.click('#i-sg button:has-text("Team")'); pg.wait_for_timeout(200); chk('segmented', 'الخطة: Team' in T('#i-planTxt'), T('#i-planTxt'))
    pg.click('#i-otp input >> nth=0'); pg.keyboard.type('1234'); pg.wait_for_timeout(200); chk('otp', 'الرمز: 1234' in T('#i-codeTxt'), T('#i-codeTxt'))
    pg.click('#i-cal button[data-date="2026-12-10"]'); pg.wait_for_timeout(200); chk('calendar', 'التاريخ: 2026-12-10' in T('#i-dateTxt'), T('#i-dateTxt'))
    chk('calendar min disabled', pg.is_disabled('#i-cal button[data-date="2026-11-30"]') if pg.query_selector('#i-cal button[data-date="2026-11-30"]') else True)
    chk('countdown', T('#i-cd') in ('01:30','01:29','01:28','01:27'), T('#i-cd')); chk('clock', len(T('#i-clk'))==5 and ':' in T('#i-clk'), T('#i-clk'))
    html=pg.inner_html('#i-md'); chk('markdown', '<h1>' in html and '<strong>' in html and '<li>' in html and '<script>' not in html and '&lt;script&gt;' in html, html[:200])
    chk('typewriter', T('#i-tw')=='مرحباً بك', T('#i-tw')); chk('bubble', pg.get_attribute('#i-b1','data-from')=='me')
    chk('dot pulse', 'is-pulse' in pg.get_attribute('#i-dot','class'))
    pg.click('#i-cp'); pg.wait_for_timeout(200); chk('copy', pg.evaluate('navigator.clipboard.readText()')=='hello-nasij' and 'Copied' in T('#i-cp'), T('#i-cp'))
    chk('Define+Slot', 'قهوة' in T('#i-pl') and '6 ر.س' in T('#i-pa') and pg.query_selector('#i-p1 #i-d2') is not None, T('#i-pa'))
    chk('If hidden', pg.is_hidden('#i-vipBox')); pg.click('#i-vipBtn'); pg.wait_for_timeout(200); chk('If shown', pg.is_visible('#i-vipBox'))
    pg.click('#i-tbtn'); pg.wait_for_timeout(200); chk('toast el', pg.locator('.in-toast-item').count()==1 and 'تم الحفظ' in T('.in-toast-item'))
    pg.wait_for_timeout(1300); chk('toast closes', pg.locator('.in-toast-item').count()==0)
    pg.click('#i-t2'); pg.wait_for_timeout(200); chk('toast from Rin', 'من Rin' in T('.in-toast-item'))
    chk('no errors', not logs, logs); b.close()
finally: srv.terminate()
print('ALL PASS' if ok else 'SOME FAILED'); sys.exit(0 if ok else 1)
