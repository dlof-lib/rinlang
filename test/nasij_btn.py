# اختبار أزرار Nasij btn1…btn59 في الويب (RinWeb). التشغيل: python3 test/nasij_btn.py
import subprocess, sys, time, os
from playwright.sync_api import sync_playwright
root=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
srv=subprocess.Popen([sys.executable,'-m','http.server','8812','--directory',root],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1)
ok=True
def chk(n,c,i=''):
    global ok; print(('PASS ' if c else 'FAIL ')+n, '' if c else i); ok = ok and bool(c)
try:
  with sync_playwright() as p:
    b=p.chromium.launch(); pg=b.new_page(); logs=[]
    pg.on('pageerror',lambda e:logs.append(str(e))); pg.on('console',lambda m: m.type=='error' and logs.append(m.text))
    pg.goto('http://localhost:8812/demo/nasij-btn.html'); pg.wait_for_timeout(800)
    cs=lambda s,p: pg.evaluate("([s,p])=>getComputedStyle(document.querySelector(s))[p]",[s,p])
    tags=[pg.evaluate("document.getElementById('i-b%d').tagName"%i) for i in range(1,60)]
    chk('btn1..btn27 are real <button>', tags==['BUTTON']*59, tags)
    chk('class in-button + in-t-btnN', all(('in-button' in pg.get_attribute('#i-b%d'%i,'class').split() and 'in-t-btn%d'%i in pg.get_attribute('#i-b%d'%i,'class').split()) for i in range(1,60)))
    chk('type=button', pg.get_attribute('#i-b1','type')=='button')
    chk('label text', pg.inner_text('#i-b9')=='btn9' and pg.inner_text('#i-b57')=='57')
    fills=[cs('#i-b%d'%i,'backgroundColor') for i in range(1,7)]; chk('btn1..6 distinct fills', len(set(fills))==6, fills)
    chk('btn1 = primary fill, white text', cs('#i-b1','color')=='rgb(255, 255, 255)' and fills[0]!='rgba(0, 0, 0, 0)')
    chk('btn4 warning has dark text', cs('#i-b4','color')=='rgb(26, 26, 26)', cs('#i-b4','color'))
    chk('btn7..12 outline: transparent bg + inset ring', all(cs('#i-b%d'%i,'backgroundColor')=='rgba(0, 0, 0, 0)' and 'inset' in cs('#i-b%d'%i,'boxShadow') for i in range(7,13)))
    chk('btn7 text = btn1 fill colour', cs('#i-b7','color')==fills[0])
    chk('btn13..18 ghost: transparent, no ring', all(cs('#i-b%d'%i,'backgroundColor')=='rgba(0, 0, 0, 0)' and cs('#i-b%d'%i,'boxShadow')=='none' for i in range(13,19)))
    chk('btn19 link underline', 'underline' in cs('#i-b19','textDecorationLine'))
    chk('btn20 gradient', 'linear-gradient' in cs('#i-b20','backgroundImage'), cs('#i-b20','backgroundImage'))
    chk('btn22 pill / btn23 square', cs('#i-b22','borderTopLeftRadius') in ('999px','3.35544e+07px') or float(cs('#i-b22','borderTopLeftRadius')[:-2])>=100, cs('#i-b22','borderTopLeftRadius'))
    chk('btn23 square', cs('#i-b23','borderTopLeftRadius')=='0px')
    hs=[float(cs('#i-b%d'%i,'minHeight')[:-2]) for i in (24,25,1,26,27)]
    chk('btn24..27 sizes ascend (xs<small<default<large<xl)', all(hs[i]<hs[i+1] for i in range(4)), hs)
    chk('attr form <Button btn7 btn25>', all(k in pg.get_attribute('#i-mixA','class') for k in ('in-t-btn7','in-t-btn25')), pg.get_attribute('#i-mixA','class'))
    chk('t="btn2 btn22" form', all(k in pg.get_attribute('#i-mixB','class') for k in ('in-t-btn2','in-t-btn22')))
    chk('explicit attr/other css still composes', 'in-t-btn1' in pg.get_attribute('#i-win','class'))
    pg.evaluate("document.getElementById('i-dis').disabled=true"); pg.hover('#i-dis', force=True); pg.wait_for_timeout(250)
    chk('disabled keeps base dimming, no hover filter', cs('#i-dis','opacity')=='0.5' and cs('#i-dis','filter')=='none', (cs('#i-dis','opacity'), cs('#i-dis','filter')))
    bg0=cs('#i-b7','backgroundColor'); pg.hover('#i-b7'); pg.wait_for_timeout(250)
    chk('outline hover tints background', cs('#i-b7','backgroundColor')!=bg0, (bg0, cs('#i-b7','backgroundColor')))
    pg.click('#i-inc'); pg.click('#i-inc'); pg.wait_for_timeout(200)
    chk('onTap works on <btn3>', pg.inner_text('#i-cnt')=='Count: 2', pg.inner_text('#i-cnt'))
    # ---- 28–59 + تخصيص ----
    chk('soft: tinted bg, text = accent', 'rgba' in cs('#i-b28','backgroundColor') or 'color(srgb' in cs('#i-b28','backgroundColor') or 'color-mix' in cs('#i-b28','backgroundColor'), cs('#i-b28','backgroundColor'))
    chk('raised has coloured shadow', cs('#i-b34','boxShadow')!='none')
    ex=[cs('#i-b%d'%i,'backgroundColor') for i in range(40,48)]; chk('btn40..47 distinct', len(set(ex))==8, ex)
    chk('btn48..55 outline', all(cs('#i-b%d'%i,'backgroundColor')=='rgba(0, 0, 0, 0)' and 'inset' in cs('#i-b%d'%i,'boxShadow') for i in range(48,56)))
    chk('btn56 full width', pg.evaluate("document.getElementById('i-b56').getBoundingClientRect().width >= document.getElementById('i-root').getBoundingClientRect().width-40"))
    r=pg.evaluate("(()=>{const r=document.getElementById('i-b57').getBoundingClientRect();return [r.width,r.height]})()"); chk('btn57 circle', abs(r[0]-r[1])<1 and cs('#i-b57','borderTopLeftRadius')=='50%', r)
    chk('btn58/59 radius', cs('#i-b58','borderTopLeftRadius')=='16px' and cs('#i-b59','borderTopLeftRadius')=='24px')
    chk('accent recolours fill', cs('#i-c1','backgroundColor')=='rgb(255, 87, 34)' and cs('#i-c1','color')=='rgb(255, 255, 255)', (cs('#i-c1','backgroundColor'),cs('#i-c1','color')))
    chk('accent recolours outline (text+ring)', cs('#i-c2','color')=='rgb(0, 188, 212)' and 'rgb(0, 188, 212)' in cs('#i-c2','boxShadow'), (cs('#i-c2','color'),cs('#i-c2','boxShadow')))
    chk('accent light tone -> dark text (plain Button)', cs('#i-c4','backgroundColor')=='rgb(255, 214, 0)' and cs('#i-c4','color')=='rgb(26, 26, 26)', (cs('#i-c4','backgroundColor'),cs('#i-c4','color')))
    h5=float(cs('#i-c5','minHeight')[:-2]); chk('size=large works on web (52px) + shape=pill', h5==52 and float(cs('#i-c5','borderTopLeftRadius')[:-2])>=100, (h5, cs('#i-c5','borderTopLeftRadius')))
    chk('Button shape=pill size=small accent', cs('#i-c6','minHeight')=='34px' and cs('#i-c6','backgroundColor')=='rgb(103, 58, 183)')
    pg.hover('#i-c1'); pg.wait_for_timeout(250); chk('hover keeps accent hue', cs('#i-c1','backgroundColor')=='rgb(255, 87, 34)' and cs('#i-c1','filter')!='none')
    chk('no errors', not logs, logs); b.close()
finally: srv.terminate()
print('ALL PASS' if ok else 'SOME FAILED'); sys.exit(0 if ok else 1)
