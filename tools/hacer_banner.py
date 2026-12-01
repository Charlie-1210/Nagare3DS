#!/usr/bin/env python3
"""Vuelve a escribir el texto del banner del menú HOME (meta/banner.png).

Conserva el dibujo de las portadas de la izquierda y reemplaza solo el texto,
por si quieres cambiar el nombre o la frase. Requiere Pillow
(Arch: sudo pacman -S python-pillow; Debian/Ubuntu: sudo apt install python3-pil).

Uso:  python3 tools/hacer_banner.py ["Título"] ["Frase"]
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

TITULO = sys.argv[1] if len(sys.argv) > 1 else "Nagare3DS"
FRASE = sys.argv[2] if len(sys.argv) > 2 else "Música en portadas 3D"
KANJI = "流れ"  # "nagare": flujo, corriente

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
BANNER = os.path.join(RAIZ, "meta", "banner.png")

FONDO = (18, 20, 26, 255)
GRIS = (150, 154, 166, 255)
ACENTO = (150, 160, 185, 255)

# Rutas de Debian/Ubuntu, Arch y Fedora
NEGRITA = ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
           "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
           "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf"]
NORMAL = ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
          "/usr/share/fonts/TTF/DejaVuSans.ttf",
          "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf"]
JAPONES = ["/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
           "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
           "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc"]


def buscar(rutas):
    for r in rutas:
        if os.path.exists(r):
            return r
    return None


def fuente_japonesa(ruta, tam):
    """En el .ttc la variante japonesa (JP) es una de varias."""
    for i in range(10):
        try:
            f = ImageFont.truetype(ruta, tam, index=i)
        except OSError:
            break
        if "JP" in " ".join(f.getname()):
            return f
    return ImageFont.truetype(ruta, tam)


def main():
    negrita, normal = buscar(NEGRITA), buscar(NORMAL)
    if negrita is None or normal is None:
        sys.exit("No encontré la fuente DejaVu Sans (Arch: sudo pacman -S ttf-dejavu).")

    im = Image.open(BANNER).convert("RGBA")
    d = ImageDraw.Draw(im)
    d.rectangle([104, 26, 254, 100], fill=FONDO)  # borra el texto anterior

    x = 111
    ancho = 140
    for tam in range(30, 12, -1):  # el título más grande que quepa
        f = ImageFont.truetype(negrita, tam)
        if d.textlength(TITULO, font=f) <= ancho:
            break
    d.text((x, 58), TITULO, font=f, fill=(255, 255, 255, 255), anchor="ls")

    for tam in (11, 10, 9):
        f = ImageFont.truetype(normal, tam)
        if d.textlength(FRASE, font=f) <= ancho:
            break
    d.text((x + 1, 76), FRASE, font=f, fill=GRIS, anchor="ls")

    japones = buscar(JAPONES)
    if japones is not None:
        d.text((x + 1, 34), KANJI, font=fuente_japonesa(japones, 12), fill=ACENTO, anchor="ls")
    else:
        print("Aviso: sin fuente Noto Sans CJK, el banner va sin 流れ.")

    im.save(BANNER)
    print("Listo:", os.path.normpath(BANNER))


if __name__ == "__main__":
    main()
