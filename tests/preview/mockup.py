"""Maqueta de ambas pantallas (las coordenadas copian las de ui.c)."""
import math
import os
from PIL import Image, ImageDraw, ImageFont
from render_preview import render, fake_cover, font

CJK = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc"
def f(size, bold=False):  # escala de citro2d: ~30 px por 1.0
    return font(max(8, round(size * 26)), bold)

BG, PANEL, LINE = (17, 18, 22), (26, 27, 33), (46, 48, 56)
TEXT, TEXT2, DIM, ACCENT, SEL, BAR = (242, 242, 246), (152, 155, 166), (98, 101, 112), (70, 160, 255), (38, 64, 108), (58, 60, 70)

covers = [fake_cover(i) for i in range(14)]
covers[5] = Image.open("/tmp/placeholder.png").convert("RGB")
top = render(6.0, 14, 0, covers, "Álbum de ejemplo", "Artista de ejemplo", None)
d = ImageDraw.Draw(top)
d.text((8, 4), "♪", font=f(0.40), fill=TEXT2)
d.text((20, 4), "Canción dos", font=f(0.40), fill=TEXT2)
d.text((20 + d.textlength("Canción dos", font=f(0.40)) + 8, 4), "Artista de ejemplo", font=f(0.40), fill=DIM)

bot = Image.new("RGB", (320, 240), BG)
d = ImageDraw.Draw(bot)
tracks = ["Introducción", "Canción dos", "Noche en la ciudad", "Ventana", "Lluvia de verano", "Interludio", "Final feliz", "Bonus"]
scroll, cursor, playing = 0, 1, 1
for i, t in enumerate(tracks[:7]):
    y = 52 + (i - scroll) * 24
    if i == cursor: d.rectangle([3, y + 1, 3 + 306, y + 22], fill=SEL)
    if i == playing:
        for k, h in enumerate([9, 12, 6]):
            d.rectangle([19 + k * 5, y + 17 - h, 21 + k * 5, y + 17], fill=ACCENT)
    else:
        d.text((32, y + 5), str(i + 1), font=f(0.42), fill=DIM, anchor="ra")
    d.text((40, y + 4), t, font=f(0.5), fill=ACCENT if i == playing else TEXT)
d.rectangle([313, 55, 315, 193], fill=PANEL); d.rectangle([313, 55, 315, 55 + 100], fill=BAR)
d.rectangle([0, 0, 320, 51], fill=PANEL); d.line([0, 51, 320, 51], fill=LINE)
bot.paste(covers[6].resize((44, 44)), (5, 4))
d.text((57, 5), "Álbum de ejemplo", font=f(0.56), fill=TEXT)
d.text((57, 28), "Artista de ejemplo", font=f(0.44), fill=TEXT2)
d.text((314, 29), "8 canciones", font=f(0.40), fill=DIM, anchor="ra")
d.rectangle([0, 196, 320, 240], fill=PANEL); d.line([0, 196, 320, 196], fill=LINE)
d.text((8, 199), "Canción dos", font=f(0.46), fill=TEXT)
d.text((228, 217), "1:23 / 3:45", font=f(0.40), fill=DIM, anchor="ra")
d.text((8, 217), "Artista de ejemplo", font=f(0.40), fill=TEXT2)
d.rectangle([8, 233, 228, 235], fill=BAR); d.rectangle([8, 233, 8 + 220 * 0.37, 235], fill=ACCENT)
c = TEXT
d.rectangle([243, 212, 244, 223], fill=c); d.polygon([(245, 218), (256, 212), (256, 224)], fill=c)  # anterior
d.rectangle([273, 211, 276, 224], fill=c); d.rectangle([279, 211, 282, 224], fill=c)               # pausa
d.rectangle([311, 212, 312, 223], fill=c); d.polygon([(311, 218), (300, 212), (300, 224)], fill=c)  # siguiente

# consola: pantalla de arriba (400x240) centrada sobre la de abajo (320x240)
S = 2
W = 400 * S + 60
out = Image.new("RGB", (W, 240 * S * 2 + 90), (34, 36, 42))
dd = ImageDraw.Draw(out)
dd.rounded_rectangle([10, 10, W - 10, 240 * S + 50], 24, fill=(52, 54, 62))
out.paste(top.resize((400 * S, 240 * S), Image.NEAREST), (30, 30))
bx = (W - 320 * S) // 2
dd.rounded_rectangle([bx - 20, 240 * S + 60, bx + 320 * S + 20, 240 * S * 2 + 80], 24, fill=(52, 54, 62))
out.paste(bot.resize((320 * S, 240 * S), Image.NEAREST), (bx, 240 * S + 70))
out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "meta", "maqueta.png"))
print(out.size)
