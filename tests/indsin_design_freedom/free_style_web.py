#!/usr/bin/env python3
# نفس ميزات التخصيص الحر على الويب. يحتاج playwright+chromium. الاستعمال: python3 tests/indsin_design_freedom/free_style_web.py
import pathlib, subprocess, tempfile
from playwright.sync_api import sync_playwright
root = pathlib.Path(__file__).resolve().parents[2]
subprocess.run(["bash", str(root / "scripts/build_indsin2web.sh")], check=True, capture_output=True)
out = pathlib.Path(tempfile.mkdtemp()) / "app.html"
subprocess.run([str(root / "build/indsin2web"), str(root / "examples/samples/indsin_free_style_showcase.rin"),
                "-o", str(out), "--lang", "ar", "--dir", "rtl"], check=True)
with sync_playwright() as p:
    b = p.chromium.launch(); g = b.new_page(viewport={"width": 390, "height": 600}, device_scale_factor=2)
    errors = []; g.on("pageerror", lambda e: errors.append(str(e)))
    g.goto(out.as_uri())
    css = lambda i, k: g.eval_on_selector("#i-" + i, f"e => getComputedStyle(e).{k}")
    assert "gradient" in css("hero", "backgroundImage"), "theme gradient"
    assert "gradient" in css("p", "backgroundImage"), "button gradient"
    for i in ("a", "b", "c", "q"):
        assert css(i, "backgroundColor") != "rgba(0, 0, 0, 0)", "color function on " + i
    assert css("c", "paddingLeft") == "44px" and css("c", "marginLeft") == "14px", "per-side spacing"
    assert css("a", "borderTopLeftRadius") == "20px", "type default style"
    assert not errors, errors
    g.screenshot(path=str(out.parent / "web.png"), full_page=True)
    print("OK", out.parent / "web.png")
    b.close()
