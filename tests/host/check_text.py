#!/usr/bin/env python3
"""
Nagare3DS - prueba source/text.c (fuente del sistema + coreano) con la
imitación de citro2d de mock_c2d.c.

La fuente del sistema de la 3DS no se puede incluir, así que se genera una
de prueba con Noto Sans CJK JP (latín, algo de kana y kanji, "…" y "♪") en
el mismo formato. Luego corre test_text y deja vistas previas en
/tmp/nagare_texto_arriba.png y /tmp/nagare_texto_abajo.png.
Sin Noto Sans CJK en la PC, la prueba se omite.
"""
import importlib.util
import os
import subprocess
import sys

from PIL import Image, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.normpath(os.path.join(AQUI, "..", ".."))
SISTEMA = "/tmp/nagare_sistema_prueba.bcfnt"


def cargar_generador():
    spec = importlib.util.spec_from_file_location(
        "hacer_fuente", os.path.join(RAIZ, "tools", "hacer_fuente.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    gen = cargar_generador()
    ruta = next((r for r, _ in gen.FUENTES if os.path.exists(r)), None)
    if ruta is None:
        print("(sin Noto Sans CJK en esta PC: se omite la prueba de text.c)")
        return

    # Cara 0 = japonés. Tamaño parecido al de la fuente de la consola.
    font = ImageFont.truetype(ruta, size=24, index=0, layout_engine=ImageFont.Layout.BASIC)
    cps = list(range(0x20, 0x7F)) + list(range(0xA0, 0x100))
    cps += [0x2014, 0x2026, 0x266A, 0x3042, 0x3051, 0x306B, 0x308B,
            0x591C, 0x65E5, 0x672C, 0x8A9E, 0x99C6]
    datos, info = gen.construir(font, 24, sorted(cps))
    with open(SISTEMA, "wb") as f:
        f.write(datos)
    print("fuente de sistema de prueba: %(glifos)d glifos, celda %(celda)s" % info)

    r = subprocess.run([os.path.join(AQUI, "test_text"), SISTEMA,
                        os.path.join(RAIZ, "romfs"), "/tmp"], text=True)
    if r.returncode != 0:
        sys.exit("FALLA test_text")

    for nombre in ("arriba", "abajo"):
        img = Image.open("/tmp/nagare_texto_%s.ppm" % nombre)
        img = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
        img.save("/tmp/nagare_texto_%s.png" % nombre)


if __name__ == "__main__":
    main()
