#!/usr/bin/env python3
"""
Nagare3DS - genera romfs/hangul.bcfnt, la fuente con las letras coreanas
(Hangul) que la fuente del sistema de la 3DS no trae fuera de Corea.

    python3 tools/hacer_fuente.py                  # usa Noto Sans CJK KR
    python3 tools/hacer_fuente.py --px 24 --juego ksx
    python3 tools/hacer_fuente.py --fuente /ruta/NotoSansKR-Medium.otf --indice 0

Necesita Pillow y numpy (pip install pillow numpy). El .bcfnt ya viene en
el repositorio, así que esto solo hace falta para cambiar tamaño o grosor.

Qué escribe (formato BCFNT versión 3, el mismo que lee libctru/citro2d):
  - CFNT: cabecera del archivo.
  - FINF: datos generales (alto, línea base, carácter de reemplazo). El
    avance del ancho por defecto es el em en píxeles: la app lo usa para
    igualar el tamaño del coreano con el de los kanji del sistema.
  - TGLP: hojas de textura en formato A4 (4 bits de alfa por texel),
    en bloques de 8x8 con orden Morton, la fila de arriba primero (igual
    que las portadas de covers.c y que mkbcfnt de devkitPro).
  - CWDH: margen izquierdo, ancho dibujado y avance de cada glifo.
  - CMAP: de código Unicode a número de glifo (DIRECT si el rango está
    completo, TABLE si tiene huecos, SCAN para sueltos).

El carácter de reemplazo (glifo 0) es un recuadro dibujado aquí; la
interfaz nunca debería mostrarlo porque solo pide a esta fuente lo que sí
tiene.
"""
import argparse
import os
import struct
import sys

try:
    import numpy as np
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    sys.exit("Falta Pillow o numpy: pip install pillow numpy")

FUENTES = [
    # (ruta, índice dentro del .ttc). Primero Medium: a tamaño 3DS se lee
    # mejor que Regular, que queda delgada al reducirse.
    ("/usr/share/fonts/opentype/noto/NotoSansCJK-Medium.ttc", 1),
    ("/usr/share/fonts/noto-cjk/NotoSansCJK-Medium.ttc", 1),
    ("/usr/share/fonts/google-noto-cjk/NotoSansCJK-Medium.ttc", 1),
    ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 1),
    ("/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc", 1),
    ("/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc", 1),
]

PX_DEFECTO = 22  # em de 22 px: a los tamaños de la interfaz siempre se reduce
GPU_A4 = 0xB
# Lados de hoja que probamos. Desde 256 para no terminar con cientos de
# texturas pequeñas (citro2d cambia de textura por cada hoja distinta).
LADOS = (256, 512, 1024)


def codigos(juego):
    """Lista ordenada de códigos a incluir (sin el reemplazo)."""
    jamo = list(range(0x3131, 0x318F))  # letras sueltas: ㄱ ㄴ ... ㆎ
    if juego == "todo":
        silabas = list(range(0xAC00, 0xD7A4))  # las 11 172 sílabas
    else:
        # KS X 1001: las 2 350 sílabas de uso común
        silabas = [c for c in range(0xAC00, 0xD7A4)
                   if len(chr(c).encode("euc_kr", errors="ignore")) == 2]
    return jamo + silabas


def rasterizar(font, px, cps):
    """Devuelve una lista de glifos: (imagen L recortada, izq, arriba, avance)."""
    lado = px * 4
    x0, base = px, px * 3
    lienzo = Image.new("L", (lado, lado), 0)
    dib = ImageDraw.Draw(lienzo)
    glifos = []

    for cp in cps:
        ch = chr(cp)
        lienzo.paste(0, (0, 0, lado, lado))
        dib.text((x0, base), ch, font=font, fill=255, anchor="ls")
        caja = lienzo.getbbox()
        avance = int(round(font.getlength(ch)))
        if caja is None:
            glifos.append((None, 0, 0, avance))
            continue
        l, t, r, b = caja
        glifos.append((lienzo.crop(caja), l - x0, base - t, avance))

    return glifos


def recuadro(px, arriba, abajo):
    """Glifo de reemplazo: un rectángulo hueco del tamaño de una sílaba."""
    w = max(4, int(px * 0.8))
    h = max(4, arriba + abajo - 2)
    img = Image.new("L", (w, h), 0)
    ImageDraw.Draw(img).rectangle((0, 0, w - 1, h - 1), outline=255,
                                  width=max(1, px // 12))
    return (img, max(1, (px - w) // 2), arriba - 1, px)


def elegir_hojas(n, cw, ch):
    """Tamaño de hoja que ocupa menos bytes en total (empate: menos hojas)."""
    mejor = None
    for w in LADOS:
        for h in LADOS:
            cols, filas = w // (cw + 1), h // (ch + 1)
            if cols == 0 or filas == 0:
                continue
            hojas = -(-n // (cols * filas))
            total = hojas * w * h // 2
            clave = (total, hojas)
            if mejor is None or clave < mejor[0]:
                mejor = (clave, w, h, cols, filas, hojas)
    return mejor[1:]


def orden_morton():
    """Para cada posición 0..63 de un bloque, su (x, y) dentro del bloque."""
    xs, ys = [], []
    for i in range(64):
        xs.append((i & 1) | ((i >> 1) & 2) | ((i >> 2) & 4))
        ys.append(((i >> 1) & 1) | ((i >> 2) & 2) | ((i >> 3) & 4))
    return np.array(ys), np.array(xs)


def hoja_a4(alfa, oy, ox):
    """alfa: arreglo HxW de 0..255 -> bytes A4 en bloques de 8x8."""
    h, w = alfa.shape
    q = (alfa.astype(np.uint16) + 8) // 17  # 0..255 -> 0..15
    bloques = q.reshape(h // 8, 8, w // 8, 8).transpose(0, 2, 1, 3)
    texeles = bloques[:, :, oy, ox].reshape(-1)  # bloque a bloque, orden Z
    pares = texeles.reshape(-1, 2)
    return (pares[:, 0] | (pares[:, 1] << 4)).astype(np.uint8).tobytes()


def mapas(cps, primero):
    """CMAP: [(inicio, fin, método, datos)] con el glifo de cada código."""
    bloques = {}
    for i, cp in enumerate(cps):
        if 0xAC00 <= cp <= 0xD7A3:
            clave = "silabas"
        elif 0x3131 <= cp <= 0x318E:
            clave = "jamo"
        else:
            clave = "otros"
        bloques.setdefault(clave, []).append((cp, primero + i))

    salida = []
    for clave in ("silabas", "jamo", "otros"):
        par = bloques.get(clave)
        if not par:
            continue
        ini, fin = par[0][0], par[-1][0]
        seguido = all(c == ini + k and g == par[0][1] + k for k, (c, g) in enumerate(par))
        if clave != "otros" and seguido:
            salida.append((ini, fin, 0, struct.pack("<HH", par[0][1], 0)))
        elif clave != "otros":
            tabla = [0xFFFF] * (fin - ini + 1)
            for c, g in par:
                tabla[c - ini] = g
            datos = struct.pack("<%dH" % len(tabla), *tabla)
            if len(tabla) % 2:
                datos += b"\0\0"
            salida.append((ini, fin, 1, datos))
        else:
            datos = struct.pack("<H", len(par))
            for c, g in par:
                datos += struct.pack("<HH", c, g)
            datos += b"\0\0"
            salida.append((ini, fin, 2, datos))
    return salida


def construir(font, px, cps):
    glifos = rasterizar(font, px, cps)

    arriba = max(g[2] for g in glifos if g[0] is not None)
    abajo = max(g[0].height - g[2] for g in glifos if g[0] is not None)
    glifos.insert(0, recuadro(px, arriba, abajo))

    cw = max(g[0].width for g in glifos if g[0] is not None)
    ch = arriba + abajo
    max_avance = max(g[3] for g in glifos)
    n = len(glifos)

    if cw > 255 or ch > 255 or max_avance > 255:
        sys.exit("Tamaño demasiado grande para el formato (máx. 255 px)")

    w, h, cols, filas, nhojas, = elegir_hojas(n, cw, ch)
    por_hoja = cols * filas
    hojas = [np.zeros((h, w), np.uint8) for _ in range(nhojas)]
    anchos = bytearray()

    for i, (img, izq, sube, avance) in enumerate(glifos):
        ancho = 0
        if img is not None:
            hoja = hojas[i // por_hoja]
            fila, col = divmod(i % por_hoja, cols)
            x = col * (cw + 1) + 1
            y = fila * (ch + 1) + 1 + (arriba - sube)
            a = np.asarray(img, np.uint8)
            hoja[y:y + a.shape[0], x:x + a.shape[1]] = a
            ancho = a.shape[1]
        if not -128 <= izq <= 127:
            sys.exit("Margen izquierdo fuera de rango en el glifo %d" % i)
        anchos += struct.pack("<bBB", izq, ancho, avance)

    oy, ox = orden_morton()
    datos_hojas = b"".join(hoja_a4(hj, oy, ox) for hj in hojas)
    tam_hoja = w * h // 2
    cmaps = mapas(cps, 1)

    # Posiciones dentro del archivo
    off_finf = 0x14
    off_tglp = off_finf + 0x20
    off_hojas = (off_tglp + 0x20 + 0x7F) & ~0x7F  # la GPU quiere 0x80
    off_cwdh = off_hojas + len(datos_hojas)
    tam_cwdh = 0x10 + ((len(anchos) + 3) & ~3)
    off_cmap = off_cwdh + tam_cwdh
    tams_cmap = [0x14 + len(d) for (_, _, _, d) in cmaps]
    total = off_cmap + sum(tams_cmap)

    out = bytearray(total)
    struct.pack_into("<4sHHIII", out, 0, b"CFNT", 0xFEFF, 0x14, 0x03000000,
                     total, 3 + len(cmaps))
    struct.pack_into("<4sIBBHbBBBIIIBBBB", out, off_finf,
                     b"FINF", 0x20,
                     1,                 # tipo de fuente
                     ch,                # salto de línea
                     0,                 # glifo de reemplazo: el recuadro
                     0, 0, px,          # ancho por defecto: su avance = em (lo usa text.c)
                     1,                 # codificación (UTF-16, como el sistema)
                     off_tglp + 8, off_cwdh + 8, off_cmap + 8,
                     ch, cw, arriba, 0)
    struct.pack_into("<4sIBBBBIHHHHHHI", out, off_tglp,
                     b"TGLP", 0x20, cw, ch, arriba, max_avance,
                     tam_hoja, nhojas, GPU_A4, cols, filas, w, h, off_hojas)
    out[off_hojas:off_hojas + len(datos_hojas)] = datos_hojas
    struct.pack_into("<4sIHHI", out, off_cwdh, b"CWDH", tam_cwdh, 0, n - 1, 0)
    out[off_cwdh + 0x10:off_cwdh + 0x10 + len(anchos)] = anchos

    pos = off_cmap
    for k, ((ini, fin, metodo, datos), tam) in enumerate(zip(cmaps, tams_cmap)):
        siguiente = pos + tam + 8 if k + 1 < len(cmaps) else 0
        struct.pack_into("<4sIHHHHI", out, pos, b"CMAP", tam, ini, fin, metodo, 0, siguiente)
        out[pos + 0x14:pos + tam] = datos
        pos += tam

    info = {
        "glifos": n, "celda": (cw, ch), "linea_base": arriba,
        "hoja": (w, h), "por_hoja": por_hoja, "hojas": nhojas, "bytes": total,
    }
    return bytes(out), info


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--fuente", help="archivo .ttf/.otf/.ttc con Hangul")
    ap.add_argument("--indice", type=int, default=None, help="cara dentro del .ttc")
    ap.add_argument("--px", type=int, default=PX_DEFECTO, help="tamaño del em en píxeles")
    ap.add_argument("--juego", choices=("todo", "ksx"), default="todo",
                    help="todo = 11 172 sílabas; ksx = 2 350 de uso común")
    ap.add_argument("--salida", default=os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "romfs", "hangul.bcfnt"))
    args = ap.parse_args()

    ruta, indice = args.fuente, args.indice
    if ruta is None:
        for r, i in FUENTES:
            if os.path.exists(r):
                ruta, indice = r, i
                break
        else:
            sys.exit("No encontré Noto Sans CJK; usa --fuente RUTA [--indice N]")
    if indice is None:
        indice = 0

    font = ImageFont.truetype(ruta, size=args.px, index=indice,
                              layout_engine=ImageFont.Layout.BASIC)
    datos, info = construir(font, args.px, codigos(args.juego))

    os.makedirs(os.path.dirname(os.path.abspath(args.salida)), exist_ok=True)
    with open(args.salida, "wb") as f:
        f.write(datos)

    print("Fuente: %s (cara %d), %d px" % (ruta, indice, args.px))
    print("%(glifos)d glifos, celda %(celda)s, línea base %(linea_base)d" % info)
    print("%d hojas de %dx%d (%d glifos c/u), %.2f MB" % (
        info["hojas"], info["hoja"][0], info["hoja"][1], info["por_hoja"],
        info["bytes"] / 1048576.0))
    print("Escrito:", os.path.normpath(args.salida))


if __name__ == "__main__":
    main()
