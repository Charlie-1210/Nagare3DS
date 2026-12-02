#!/usr/bin/env python3
"""
Nagare3DS - prueba la fuente coreana romfs/hangul.bcfnt con el lector
independiente test_bcfnt (imita a libctru/citro2d):

  1. estructura del archivo y que todas las sílabas y letras tengan glifo;
  2. que lo que no es coreano dé el glifo de reemplazo (así la interfaz
     sabe que debe usar la fuente del sistema);
  3. que margen, ancho y avance de cada glifo coincidan con FreeType;
  4. que el texto dibujado leyendo las hojas (bloques Morton, A4) sea igual
     al que dibuja Pillow con la misma fuente, salvo el redondeo a 4 bits.

Los pasos 3 y 4 regeneran la fuente con tools/hacer_fuente.py y necesitan
Noto Sans CJK; si no está en la PC se omiten.
"""
import importlib.util
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.normpath(os.path.join(AQUI, "..", ".."))
LECTOR = os.path.join(AQUI, "test_bcfnt")
FUENTE = os.path.join(RAIZ, "romfs", "hangul.bcfnt")
REGEN = "/tmp/nagare_hangul.bcfnt"
TEXTO = "허윤진가나다똠뷁햏쀍ㄱㅎㅏㆎ힣"


def lector(*args):
    r = subprocess.run([LECTOR] + list(args), capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("test_bcfnt %s: %s" % (" ".join(args[:2]), r.stderr.strip()))
    return r.stdout


def estructura(ruta):
    info = lector(ruta, "info").strip()
    print("  " + info)
    print("  " + lector(ruta, "cubre", "AC00", "D7A3").strip())
    print("  " + lector(ruta, "cubre", "3131", "318E").strip())
    # ASCII, espacio, kanji, jamo combinable, reemplazo, fuera del BMP
    print("  " + lector(ruta, "falta", "41", "20", "3F", "4E00", "1100", "FFFD",
                        "D7A4", "1F600").strip())
    return dict(kv.split("=") for kv in info.split())


def cargar_generador():
    spec = importlib.util.spec_from_file_location(
        "hacer_fuente", os.path.join(RAIZ, "tools", "hacer_fuente.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def metricas(ruta, font):
    """Compara (izq, ancho, avance) de una muestra contra FreeType."""
    muestra = [chr(c) for c in range(0x3131, 0x318F)]
    muestra += [chr(c) for c in range(0xAC00, 0xD7A4, 37)] + ["힣"]
    filas = lector(ruta, "glifos", "".join(muestra)).split("\n")
    lado = 120
    malos = 0
    for ch, fila in zip(muestra, filas):
        cp, gi, izq, ancho, avance = fila.split()
        img = Image.new("L", (lado, lado), 0)
        ImageDraw.Draw(img).text((30, 90), ch, font=font, fill=255, anchor="ls")
        caja = img.getbbox()
        esperado = (0, 0) if caja is None else (caja[0] - 30, caja[2] - caja[0])
        if caja is None:
            esperado = (int(izq), 0)  # en blanco: el margen no importa
        if (int(izq), int(ancho)) != esperado or int(avance) != round(font.getlength(ch)):
            malos += 1
            print("  métricas distintas en U+%s: %s vs %s" % (cp, (izq, ancho, avance), esperado))
    if malos:
        sys.exit("FALLA: %d glifos con métricas distintas" % malos)
    print("  métricas de %d glifos iguales a FreeType" % len(muestra))


def dibujo(ruta, font):
    """El texto leído de las hojas debe ser idéntico al de Pillow (en 4 bits)."""
    salida = "/tmp/nagare_bcfnt_texto.pgm"
    datos = lector(ruta, "dibuja", salida, "1", "0", TEXTO).split()
    margen = int(datos[0].split("=")[1])
    base_y = float(datos[1].split("=")[1])
    leido = np.asarray(Image.open(salida), np.int32)

    ref = Image.new("L", (leido.shape[1], leido.shape[0]), 0)
    dib = ImageDraw.Draw(ref)
    pluma = 0
    for ch in TEXTO:
        dib.text((margen + pluma, int(base_y)), ch, font=font, fill=255, anchor="ls")
        pluma += int(round(font.getlength(ch)))
    ref = (np.asarray(ref, np.int32) + 8) // 17 * 17

    dif = np.abs(leido - ref)
    print("  texto de %d glifos: diferencia máx %d, píxeles distintos %d de %d" % (
        len(TEXTO), dif.max(), int((dif > 0).sum()), dif.size))
    if dif.max() > 0:
        Image.fromarray(np.uint8(np.minimum(dif * 4, 255))).save("/tmp/nagare_bcfnt_dif.png")
        sys.exit("FALLA: el texto leído de las hojas no coincide (ver /tmp/nagare_bcfnt_dif.png)")

    # Vista previa como la GPU (bilineal) a dos tamaños, solo para mirarla
    for esc in ("0.6", "1.3"):
        lector(ruta, "dibuja", "/tmp/nagare_bcfnt_%s.pgm" % esc, esc, "1", TEXTO)


def main():
    if not os.path.exists(FUENTE):
        sys.exit("No existe %s (genera con tools/hacer_fuente.py)" % FUENTE)

    print("romfs/hangul.bcfnt:")
    estructura(FUENTE)

    gen = cargar_generador()
    ruta = next((r for r, _ in gen.FUENTES if os.path.exists(r)), None)
    if ruta is None:
        print("  (sin Noto Sans CJK en esta PC: se omiten métricas y dibujo)")
        return

    subprocess.run([sys.executable, os.path.join(RAIZ, "tools", "hacer_fuente.py"),
                    "--salida", REGEN], check=True, capture_output=True)
    with open(FUENTE, "rb") as a, open(REGEN, "rb") as b:
        igual = a.read() == b.read()
    print("regenerada con la configuración por defecto: %s" % (
        "idéntica a la del repositorio" if igual else
        "DISTINTA (otra versión de Pillow/FreeType o de la fuente)"))

    indice = next(i for r, i in gen.FUENTES if r == ruta)
    font = ImageFont.truetype(ruta, size=gen.PX_DEFECTO, index=indice,
                              layout_engine=ImageFont.Layout.BASIC)
    estructura(REGEN)
    metricas(REGEN, font)
    dibujo(REGEN, font)
    print("OK fuente coreana")


if __name__ == "__main__":
    main()
