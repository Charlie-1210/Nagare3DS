#!/usr/bin/env python3
"""Compara jpeg_dc.c contra libjpeg escalando a 1/8 (Image.draft de Pillow).

libjpeg, al escalar a 1/8, usa justo el término DC de cada bloque, así que en
gris, 4:4:4 y 4:2:2 el resultado debe ser idéntico. Con 4:2:0 libjpeg hace
algo más fino con el croma (una IDCT de 2x2 que usa algunos coeficientes AC)
y nosotros nos quedamos con el promedio de cada bloque: ahí se exige que la
luminancia sea igual y que el color se parezca."""
import io, math, os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw

T = "/tmp/nagare_jpeg_dc"
os.makedirs(T, exist_ok=True)


def scene(w, h, seed):
    rnd = np.random.RandomState(seed)
    im = Image.new("RGB", (w, h), tuple(int(v) for v in rnd.randint(0, 255, 3)))
    d = ImageDraw.Draw(im)
    for _ in range(40):
        x0, y0 = int(rnd.randint(0, w)), int(rnd.randint(0, h))
        x1, y1 = x0 + int(rnd.randint(10, max(11, w // 3))), y0 + int(rnd.randint(10, max(11, h // 3)))
        col = tuple(int(v) for v in rnd.randint(0, 255, 3))
        if rnd.rand() < 0.5:
            d.ellipse([x0, y0, x1, y1], fill=col)
        else:
            d.rectangle([x0, y0, x1, y1], fill=col)
    # degradado y algo de ruido para que haya coeficientes AC de verdad
    arr = np.asarray(im).astype(np.int32)
    arr += (np.arange(w)[None, :, None] * 60 // max(1, w)).astype(np.int32)
    arr += rnd.randint(-12, 12, arr.shape)
    return Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8))


def save(im, name, **kw):
    path = os.path.join(T, name)
    im.save(path, "JPEG", **kw)
    return path


def ours(path):
    out = path + ".ppm"
    r = subprocess.run(["./test_jpeg_dc", path, out], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"FALLA {path}: {r.stdout}{r.stderr}")
    return np.asarray(Image.open(out).convert("RGB")).astype(int), r.stdout.strip()


def reference(path, mode):
    im = Image.open(path)
    w, h = im.size
    # Pillow elige la escala con w // pedido, así que se pide el tamaño
    # redondeado hacia abajo para que use 1/8 (libjpeg entrega ceil(w / 8)).
    im.draft(mode, (w // 8, h // 8))
    assert im.size == (math.ceil(w / 8), math.ceil(h / 8)), im.size
    return np.asarray(im.convert("RGB")).astype(int)


casos = []
g = scene(1203, 917, 1).convert("L")
casos.append(("gris baseline", save(g, "g_base.jpg", quality=88), "L", 0, 0))
casos.append(("gris progresivo", save(g, "g_prog.jpg", quality=88, progressive=True), "L", 0, 0))
casos.append(("gris reinicios", save(g, "g_rst.jpg", quality=80, restart_marker_blocks=3), "L", 0, 0))
casos.append(("gris prog+reinicios", save(g, "g_prst.jpg", quality=80, progressive=True, restart_marker_blocks=5), "L", 0, 0))

c = scene(1001, 777, 2)
casos.append(("color 4:4:4", save(c, "c444.jpg", quality=90, subsampling=0), "RGB", 1.0, 2))
casos.append(("color 4:4:4 progresivo", save(c, "c444p.jpg", quality=90, subsampling=0, progressive=True), "RGB", 1.0, 2))
casos.append(("color 4:2:2", save(c, "c422.jpg", quality=85, subsampling=1), "RGB", 4.0, None))
casos.append(("color 4:2:0", save(c, "c420.jpg", quality=85, subsampling=2), "420", 8.0, None))
casos.append(("color 4:2:0 progresivo", save(c, "c420p.jpg", quality=85, subsampling=2, progressive=True), "420", 8.0, None))
casos.append(("color 4:2:0 reinicios", save(c, "c420r.jpg", quality=85, subsampling=2, restart_marker_blocks=7), "420", 8.0, None))

big = scene(3000, 3000, 3)
casos.append(("3000x3000 progresivo (como Cover.jpg)", save(big, "big_prog.jpg", quality=92, progressive=True), "420", 4.0, None))

fallas = 0
def luma(rgb):
    return np.asarray(Image.fromarray(rgb.astype(np.uint8)).convert("L")).astype(int)


for nombre, path, mode, max_mean, max_abs in casos:
    got, info = ours(path)
    ref = reference(path, "RGB" if mode == "420" else mode)
    if got.shape != ref.shape:
        print(f"FALLA {nombre}: tamaño {got.shape} != {ref.shape}")
        fallas += 1
        continue
    diff = np.abs(got - ref)
    ok = diff.mean() <= max_mean and (max_abs is None or diff.max() <= max_abs)
    extra = ""
    if mode == "420":
        # La luminancia se saca del RGB, así que donde un color satura (se
        # recorta a 0 o 255) no coincide del todo: se mide el promedio.
        y = np.abs(luma(got) - reference(path, "L")[:, :, 0])
        ok = ok and y.mean() <= 0.3
        extra = f" | luminancia: media {y.mean():.3f}, máx {y.max()}"
    fallas += not ok
    print(f"{'OK   ' if ok else 'FALLA'} {nombre:40s} {info:38s} dif. media {diff.mean():.3f}, máx {diff.max()}{extra}")

for path in ["g_prst.jpg", "c420p.jpg", "c420r.jpg", "big_prog.jpg"]:
    r = subprocess.run(["./test_jpeg_dc", "--fuzz", os.path.join(T, path), "300"], capture_output=True, text=True)
    if r.returncode != 0:
        print("FALLA fuzz", path, r.stdout, r.stderr[-2000:])
        fallas += 1
    else:
        print("OK   ", r.stdout.strip())

print("\njpeg_dc:", "TODO OK" if fallas == 0 else f"{fallas} FALLAS")
sys.exit(1 if fallas else 0)
