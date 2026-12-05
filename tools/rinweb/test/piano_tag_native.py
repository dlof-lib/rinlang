import os as _os
_RW = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))          # tools/rinweb
_REPO = _os.path.dirname(_os.path.dirname(_RW))                            # جذر المستودع
_PIANO = _os.environ.get('PIANO_ROOT', _os.path.join(_os.path.dirname(_REPO), 'piano-1_1_0'))
import subprocess, time, sys, json, urllib.request
from playwright.sync_api import sync_playwright
RIN_ROOT = _REPO
html = '''<!doctype html><meta charset=utf-8><link rel=icon href=data:,>
<script src="/dist/rin-web.js"></script><script src="/dist/rin-piano.js"></script>
<script>Rin.config.native = '/__rin/run';</script>
<pre id="o1"></pre><pre id="o2"></pre><div id="app"></div>
<script type="text/rin" data-out="#o1">print "core:", 6 * 7;</script>
<script type="text/rin" data-out="#o2">
@container.app = demo
  let name = "x";
.end/container.app
print "native-ok";</script>
<script type="text/indsin" data-target="#app">
<Rin>
piano.Poster {
    $size => "300 120";
    $Bg.Rect => "0 0 300 120" { fill: "#0f172a"; };
    $T.Text => "150 70 'Piano tag'" { size: 26; anchor: "middle"; fill: "#fff"; };
};
</Rin>
<Column#r padding=8><Piano#pp scene={Poster} width=300 height=120 /></Column>
</script>'''
open(_os.path.join(_RW,'demo','_tag.html'), 'w', encoding='utf8').write(html)
chmod = subprocess.run(['chmod', '+x', RIN_ROOT + '/rin-linux-x64/rin'])
srv = subprocess.Popen(['node', 'bin/rinweb-serve.js', '--port', '8767', '--root', RIN_ROOT], cwd=_RW, stdout=subprocess.PIPE, stderr=subprocess.STDOUT); time.sleep(1.2)
try:
    print('info:', urllib.request.urlopen('http://127.0.0.1:8767/__rin/info').read().decode())
    with sync_playwright() as p:
        b = p.chromium.launch(); pg = b.new_page(); logs = []
        pg.on('console', lambda m: logs.append(m.type + ': ' + m.text)); pg.on('pageerror', lambda e: logs.append('PAGEERROR ' + str(e)))
        pg.goto('http://127.0.0.1:8767/demo/_tag.html'); pg.wait_for_timeout(2500)
        print('o1:', pg.inner_text('#o1').strip()); print('o2:', pg.inner_text('#o2').strip()[:120])
        s = pg.get_attribute('#i-pp', 'src'); print('Piano tag src:', (s or 'NONE')[:30])
        print('\n'.join(l for l in logs if 'error' in l.lower())[:600] or 'no errors'); b.close()
finally: srv.terminate()
