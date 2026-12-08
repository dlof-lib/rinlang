#!/usr/bin/env python3
"""يولّد أيقونات PNG لملف Cakeafile و.cakepkg بنفس إحداثيات SVG في assets/icons/cakeafile/.
الاستعمال:  python3 tools/gen_cakeafile_icons.py   (يحتاج Pillow)"""
import os
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(__file__), "..", "assets", "icons", "cakeafile")
SS = 16                      # تكبير للتنعيم
S = 64 * SS

def P(v): return v * SS
def rr(d, x, y, w, h, r, fill, outline=None, width=0, corners=None):
    d.rounded_rectangle([P(x), P(y), P(x + w), P(y + h)], radius=P(r), fill=fill, outline=outline, width=P(width) if width else 0, corners=corners)

def rounded_poly(pts, radii):
    """مضلّع محدّب بزوايا مدوّرة (منحنيات تربيعية مُعيَّنة بالعيّنات)."""
    out = []
    n = len(pts)
    for i in range(n):
        p0, p1, p2 = pts[i - 1], pts[i], pts[(i + 1) % n]
        r = radii[i]
        def toward(a, b, dist):
            dx, dy = b[0] - a[0], b[1] - a[1]
            l = (dx * dx + dy * dy) ** .5
            return (a[0] + dx / l * min(dist, l / 2), a[1] + dy / l * min(dist, l / 2))
        a = toward(p1, p0, r); b = toward(p1, p2, r)
        for t in range(0, 9):
            u = t / 8
            x = (1 - u) ** 2 * a[0] + 2 * (1 - u) * u * p1[0] + u * u * b[0]
            y = (1 - u) ** 2 * a[1] + 2 * (1 - u) * u * p1[1] + u * u * b[1]
            out.append((P(x), P(y)))
    return out

C = dict(page="#FFF4E6", edge="#E2B07A", fold="#F4CFA0", choc="#7C3F1D", pink="#F43F5E", white="#FFFFFF",
         blue="#38BDF8", gold="#FBBF24", orange="#F97316", box_r="#FBE3C4")

def flame(d, cx, top, w, h, fill):
    pts = []
    for i in range(0, 21):
        t = i / 20
        pts.append((cx + w / 2 * (1 - t) ** 0 * 0, top))      # مكان مبدئي (يُستبدل)
    # قطرة: قمة مدببة وقاعدة دائرية
    import math
    poly = [(P(cx), P(top))]
    for a in range(-20, 200, 8):
        rad = math.radians(a)
        poly.append((P(cx + math.cos(rad) * w / 2), P(top + h - w / 2 + math.sin(rad) * w / 2)))
    d.polygon(poly, fill=fill)

def cakeafile():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    page = rounded_poly([(8, 3), (39, 3), (54, 18), (54, 61), (8, 61)], [4, 1, 1.5, 4, 4])
    d.polygon(page, fill=C["page"], outline=C["edge"], width=P(2))
    d.polygon(rounded_poly([(39, 3), (39, 18), (54, 18)], [1, 1.5, 1.5]), fill=C["fold"], outline=C["edge"], width=P(2))
    rr(d, 14, 42, 36, 11, 3.5, C["choc"])
    rr(d, 19, 33, 26, 10, 3.5, C["pink"])
    rr(d, 19, 33, 26, 5, 2.5, C["white"], corners=(True, True, False, False))
    for i in range(6):
        cx = 19 + 2.2 + i * 4.32
        d.ellipse([P(cx - 2.2), P(35.6), P(cx + 2.2), P(40.2)], fill=C["white"])
    rr(d, 12, 52.5, 40, 3, 1.5, C["edge"])
    rr(d, 30.6, 25, 2.8, 8.5, 1.2, C["blue"])
    flame(d, 32, 15.5, 6.6, 9.4, C["gold"]); flame(d, 32, 18.8, 2.8, 4.6, C["orange"])
    return im

def cakepkg():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    top = [(32, 9), (56, 20), (32, 31), (8, 20)]
    left = [(8, 20), (32, 31), (32, 57), (8, 46)]
    right = [(32, 31), (56, 20), (56, 46), (32, 57)]
    d.polygon([(P(x), P(y)) for x, y in left], fill=C["page"], outline=C["edge"], width=P(2))
    d.polygon([(P(x), P(y)) for x, y in right], fill=C["box_r"], outline=C["edge"], width=P(2))
    d.polygon([(P(x), P(y)) for x, y in top], fill=C["fold"], outline=C["edge"], width=P(2))
    d.line([(P(20), P(14.5)), (P(44), P(25.5))], fill=C["pink"], width=int(P(4.5)))
    for x, y in ((20, 14.5), (44, 25.5)): d.ellipse([P(x - 2.25), P(y - 2.25), P(x + 2.25), P(y + 2.25)], fill=C["pink"])
    rr(d, 30.7, 3.2, 2.6, 6, 1.1, C["blue"])
    flame(d, 32, 0.2, 3.8, 5.4, C["gold"])
    return im

os.makedirs(OUT, exist_ok=True)
for name, fn in (("cakeafile", cakeafile), ("cakepkg", cakepkg)):
    big = fn()
    for sz in (16, 32, 48, 64, 128, 256, 512):
        big.resize((sz, sz), Image.LANCZOS).save(os.path.join(OUT, f"{name}-{sz}.png"))
    big.resize((256, 256), Image.LANCZOS).save(os.path.join(OUT, f"{name}.ico"), sizes=[(16, 16), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
print("icons written to", os.path.normpath(OUT))
