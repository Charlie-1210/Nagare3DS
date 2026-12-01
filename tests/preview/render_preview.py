# Vista previa del Cover Flow en la PC.
# Compila primero el proyector con la matemática real de citro3d, p. ej.:
#   gcc -O1 -I<citro3d>/include -I../../include -o preview_flow preview_flow.c <citro3d>/source/maths/*.c -lm
# y luego: python3 render_preview.py  (deja /tmp/preview_top.png)
"""Vista previa del Cover Flow usando la proyección real calculada por
preview_flow (matemática de citro3d). Dibuja en 400x240 como la 3DS."""
import subprocess, sys, colorsys, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont

W, H = 400, 240
DJ = "/usr/share/fonts/truetype/dejavu/"

def font(size, bold=False):
    return ImageFont.truetype(DJ + ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"), size)

def fake_cover(i):
    """Portadas inventadas (abstractas) para la maqueta."""
    rnd = random.Random(i * 7919)
    h = rnd.random()
    im = Image.new("RGB", (128, 128))
    d = ImageDraw.Draw(im)
    c1 = tuple(int(255 * v) for v in colorsys.hsv_to_rgb(h, 0.65, 0.9))
    c2 = tuple(int(255 * v) for v in colorsys.hsv_to_rgb((h + 0.5) % 1, 0.7, 0.35))
    for y in range(128):
        t = y / 127
        d.line([(0, y), (127, y)], fill=tuple(int(c1[k] * (1 - t) + c2[k] * t) for k in range(3)))
    kind = i % 4
    if kind == 0:
        for r in range(60, 5, -12):
            d.ellipse([64 - r, 64 - r, 64 + r, 64 + r], outline=(255, 255, 255), width=3)
    elif kind == 1:
        for k in range(6):
            x = rnd.randrange(0, 100); y = rnd.randrange(0, 100); s = rnd.randrange(14, 40)
            d.rectangle([x, y, x + s, y + s], fill=tuple(rnd.randrange(256) for _ in range(3)))
    elif kind == 2:
        d.polygon([(64, 14), (114, 110), (14, 110)], fill=(250, 245, 230))
        d.polygon([(64, 40), (96, 100), (32, 100)], fill=c2)
    else:
        for k in range(0, 128, 16):
            d.line([(0, k), (128, 128 - k)], fill=(255, 255, 255), width=2)
    return im

def homography(src, dst):
    A, B = [], []
    for (x, y), (u, v) in zip(dst, src):
        A += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        B += [u, v]
    return np.linalg.solve(np.array(A, float), np.array(B, float))

def warp(tex, quad):
    w, h = tex.size
    return tex.transform((W, H), Image.PERSPECTIVE, homography([(0, 0), (w, 0), (w, h), (0, h)], quad), Image.BILINEAR)

def render(pos, n, iod, covers, title, artist, now_playing=None):
    out = subprocess.run(["./preview_flow", str(pos), str(n), str(iod)], capture_output=True, text=True, check=True).stdout
    lines = [l for l in out.splitlines() if not l.startswith("#")]
    gap, rh, ra = map(float, out.splitlines()[-1].split()[2:])
    img = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    bg = ImageDraw.Draw(img)
    for y in range(H):  # fondo: degradado arriba
        t = min(1, y / 150)
        bg.line([(0, y), (W, y)], fill=(int(24 * (1 - t)), int(26 * (1 - t)), int(32 * (1 - t)), 255))
    for l in lines:
        v = l.split()
        idx, bright = int(v[0]), float(v[1])
        pts = [(float(v[2 + 3 * k]), float(v[3 + 3 * k])) for k in range(8)]
        tex = covers[idx % len(covers)].convert("RGBA")
        tw, th = tex.size
        # portada: TL, TR, BR, BL = vértices 2, 3, 1, 0
        lit = Image.eval(tex.convert("RGB"), lambda c: int(c * bright)).convert("RGBA")
        layer = warp(lit, [pts[2], pts[3], pts[1], pts[0]])
        img = Image.alpha_composite(img, layer)
        # reflejo: parte de abajo, volteada, con alfa que se desvanece
        rhpx = int(th * rh)
        ref = lit.crop((0, th - rhpx, tw, th)).transpose(Image.FLIP_TOP_BOTTOM)
        alpha = np.linspace(ra, 0, rhpx)[:, None] * np.ones((1, tw))
        a = np.asarray(ref).copy(); a[:, :, 3] = (alpha * 255).astype(np.uint8)
        layer = warp(Image.fromarray(a), [pts[6], pts[7], pts[5], pts[4]])
        img = Image.alpha_composite(img, layer)
    d = ImageDraw.Draw(img)
    f1, f2, f3 = font(14, True), font(12), font(10)
    d.text((W / 2, 196), title, font=f1, fill=(255, 255, 255), anchor="mt")
    d.text((W / 2, 215), artist, font=f2, fill=(150, 152, 160), anchor="mt")
    if now_playing:
        d.text((8, 6), "♪ " + now_playing, font=f3, fill=(140, 142, 150))
    d.text((W - 8, 6), f"{int(round(pos)) + 1} de {n}", font=f3, fill=(90, 92, 100), anchor="ra")
    return img.convert("RGB")

if __name__ == "__main__":
    covers = [fake_cover(i) for i in range(14)]
    covers[5] = Image.open("/tmp/placeholder.png").convert("RGB")
    a = render(6.0, 14, 0, covers, "Álbum de ejemplo", "Artista de ejemplo", "Canción — Artista")
    b = render(6.45, 14, 0, covers, "Álbum de ejemplo", "Artista de ejemplo")
    sheet = Image.new("RGB", (W * 2 + 10, H), (60, 60, 60))
    sheet.paste(a, (0, 0)); sheet.paste(b, (W + 10, 0))
    sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST).save("/tmp/preview_top.png")
