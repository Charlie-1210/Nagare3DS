import subprocess, sys, io
import numpy as np
from PIL import Image
S = 128

def sample_like_azahar(buf, size, x, v):
    """Copia del muestreo de Azahar (sw_rasterizer.cpp + texture_decode.cpp):
    t = alto - 1 - v*alto; bloque = t//8 filas de bloques; dentro del bloque,
    MortonInterleave con xlut/ylut; RGBA8 se decodifica como (b3, b2, b1, b0)."""
    xlut = [0x00, 0x01, 0x04, 0x05, 0x10, 0x11, 0x14, 0x15]
    ylut = [0x00, 0x02, 0x08, 0x0a, 0x20, 0x22, 0x28, 0x2a]
    t = size - 1 - min(int(v * size), size - 1)
    stride = size * 8 * 4                      # bytes por fila de bloques
    tile = (t // 8) * stride + (x // 8) * 64 * 4
    o = tile + (xlut[x % 8] + ylut[t % 8]) * 4
    b = buf[o:o + 4]
    return (b[3], b[2], b[1], b[0])

def untile(buf, size):
    """Reconstruye la imagen tal como se vería en un quad con v=1 arriba
    (como nuestros vértices y citro2d)."""
    img = np.zeros((size, size, 4), np.uint8)
    for row in range(size):                    # fila desde arriba
        v = 1.0 - (row + 0.5) / size
        for x in range(size):
            img[row, x] = sample_like_azahar(buf, size, x, v)
    return img, size * size * 4

def check(path, tag, tol=1.5):
    r = subprocess.run(["./test_image", path, "/tmp/o_rgba", "/tmp/o_gpu", "77", "/tmp/o_ph"], capture_output=True, text=True)
    print(r.stdout.strip())
    got = np.frombuffer(open("/tmp/o_rgba", "rb").read(), np.uint8).reshape(S, S, 4)
    im = Image.open(path).convert("RGB"); w, h = im.size; s = min(w, h)
    ref = np.asarray(im.crop(((w - s) // 2, (h - s) // 2, (w - s) // 2 + s, (h - s) // 2 + s)).resize((S, S), Image.BOX)).astype(int)
    diff = np.abs(got[:, :, :3].astype(int) - ref)
    print(f"{tag}: {w}x{h} -> 128 | dif. media vs PIL BOX = {diff.mean():.3f}, máx = {diff.max()}")
    gpu = open("/tmp/o_gpu", "rb").read()
    level = got.copy(); off = 0; size = S; ok = True
    for lv in range(5):
        un, used = untile(gpu[off:], size)
        same = np.array_equal(un, level)
        ok &= same
        print(f"   nivel {lv} ({size}x{size}): {'idéntico' if same else 'DIFERENTE'}")
        off += used
        if lv < 4:
            l = level.astype(int)
            level = ((l[0::2, 0::2] + l[0::2, 1::2] + l[1::2, 0::2] + l[1::2, 1::2] + 2) >> 2).astype(np.uint8)
            size //= 2
    print(f"   bytes totales {off} == {len(gpu)}: {off == len(gpu)}")
    Image.fromarray(got[:, :, :3]).save(f"/tmp/cover_{tag}.png")
    ph = np.frombuffer(open("/tmp/o_ph", "rb").read(), np.uint8).reshape(S, S, 4)
    Image.fromarray(ph[:, :, :3]).save("/tmp/placeholder.png")
    return ok and diff.mean() < tol

import json

# test_meta guarda la portada del archivo número N (en el orden de
# check_meta.py) como /tmp/nagare_pic_N.bin; se busca por nombre para que
# agregar archivos de prueba no mueva los números.
MUSIC = "/tmp/nagare_test/music/"
PATHS = sorted(json.load(open("/tmp/nagare_test/expect.json")))

def pic(rel):
    return f"/tmp/nagare_pic_{PATHS.index(MUSIC + rel) + 1}.bin"

res = []
res.append(check(MUSIC + "Artista Uno/Segundo/cover.jpg", "jpg500"))
res.append(check(pic("Artista Uno/Segundo/1.flac"), "png800x500"))            # PNG no cuadrada (FLAC)
res.append(check(pic("Vocaloid/Album Opus/01 track.opus"), "jpg1400"))         # JPEG grande (Opus)
res.append(check(pic("Artista Uno/Primer Álbum/01 - a.mp3"), "progresivo"))    # JPEG progresivo (MP3)

# Portadas gigantes: van por jpeg_dc.c (1/8). Con un degradado y círculos,
# el resultado a 128 px debe parecerse al de reducir la imagen completa. A
# 1/8 se pierde algo de nitidez (y el recorte cae en la rejilla de 8 px), así
# que se tolera más diferencia que decodificando completo.
def gigante(w, h, progressive, path):
    yy, xx = np.mgrid[0:h, 0:w]
    arr = np.stack([xx * 255 // w, yy * 255 // h, (xx + yy) * 255 // (w + h)], -1).astype(np.uint8)
    im = Image.fromarray(arr)
    from PIL import ImageDraw
    d = ImageDraw.Draw(im)
    for k in range(6):
        r = min(w, h) // (3 + k)
        d.ellipse([w // 2 - r, h // 2 - r, w // 2 + r, h // 2 + r], outline=(255 - 40 * k, 40 * k, 200), width=max(4, r // 10))
    im.save(path, "JPEG", quality=92, progressive=progressive)
    return path

res.append(check(gigante(3000, 3000, True, "/tmp/nagare_big_prog.jpg"), "gigante3000_prog", 1.5))
res.append(check(gigante(2400, 1800, False, "/tmp/nagare_big_base.jpg"), "gigante2400_base", 4.0))
res.append(check(gigante(1200, 1200, True, "/tmp/nagare_mid_prog.jpg"), "mediana1200_prog", 4.0))
print("TODO OK" if all(res) else "HAY FALLAS")
