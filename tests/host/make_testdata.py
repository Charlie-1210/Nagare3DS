#!/usr/bin/env python3
"""Genera una biblioteca de prueba con portadas embebidas en varios formatos."""
import io, os, shutil, struct, subprocess, sys, base64, json, hashlib
from PIL import Image, ImageDraw
from mutagen.id3 import ID3, TIT2, TPE1, TALB, TPE2, TRCK, TPOS, APIC, ID3NoHeaderError
from mutagen.flac import FLAC, Picture
from mutagen.oggvorbis import OggVorbis
from mutagen.oggopus import OggOpus

ROOT = sys.argv[1] if len(sys.argv) > 1 else "/tmp/nagare_test"
MUSIC = os.path.join(ROOT, "music")
shutil.rmtree(ROOT, ignore_errors=True)
os.makedirs(MUSIC)
expect = {}  # ruta -> dict esperado

def img(color, w, h, fmt="JPEG", progressive=False, label=""):
    im = Image.new("RGB", (w, h), color)
    d = ImageDraw.Draw(im)
    for i in range(0, max(w, h), 40):
        d.line([(i, 0), (0, i)], fill=(255 - color[0], 255 - color[1], 255 - color[2]), width=6)
    d.rectangle([w // 4, h // 4, w // 2, h // 2], fill=(250, 250, 250))
    b = io.BytesIO()
    if fmt == "JPEG":
        im.save(b, "JPEG", quality=88, progressive=progressive)
    else:
        im.save(b, "PNG")
    return b.getvalue()

def tone(path, codec, secs=1):
    args = ["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i", f"sine=frequency=440:duration={secs}", "-ac", "2"]
    args += {"mp3": ["-c:a", "libmp3lame", "-b:a", "64k"], "flac": ["-c:a", "flac"],
             "vorbis": ["-c:a", "libvorbis", "-q:a", "1"], "opus": ["-c:a", "libopus", "-b:a", "48k"],
             "wav": ["-c:a", "pcm_s16le"]}[codec]
    subprocess.run(args + ["-map_metadata", "-1", path], check=True)

def md5(b): return hashlib.md5(b).hexdigest()

def mp3(path, v, title, artist, album, track, pic=None, pictype=3, extra=None, albumartist=None, disc=None):
    tone(path, "mp3")
    try: t = ID3(path)
    except ID3NoHeaderError: t = ID3()
    t.delete(path); t = ID3()
    enc = 1 if v == 3 else 3  # UTF-16 en v2.3, UTF-8 en v2.4
    t.add(TIT2(encoding=enc, text=title)); t.add(TPE1(encoding=enc, text=artist)); t.add(TALB(encoding=enc, text=album))
    if track: t.add(TRCK(encoding=enc, text=track))
    if disc: t.add(TPOS(encoding=enc, text=disc))
    if albumartist: t.add(TPE2(encoding=enc, text=albumartist))
    if extra:  # una imagen "contraportada" antes de la portada frontal
        t.add(APIC(encoding=enc, mime="image/jpeg", type=4, desc="atrás", data=extra))
    if pic: t.add(APIC(encoding=enc, mime="image/jpeg", type=pictype, desc="Portada", data=pic))
    t.save(path, v2_version=v)

# 1) Artista Uno / Primer Álbum : MP3 v2.3 UTF-16 con japonés, pistas desordenadas
d = os.path.join(MUSIC, "Artista Uno", "Primer Álbum"); os.makedirs(d)
p1 = img((200, 40, 60), 600, 600, progressive=True)
back = img((10, 10, 200), 300, 300)
for fn, title, trk in [("01 - a.mp3", "初音ミクの歌", "1/10"), ("02 - b.mp3", "Canción dos", "2/10"), ("10 - c.mp3", "Último 🎵", "10/10")]:
    path = os.path.join(d, fn)
    mp3(path, 3, title, "Artista Uno", "Primer Álbum", trk, pic=p1, extra=back)
    expect[path] = dict(title=title, artist="Artista Uno", album="Primer Álbum", track=int(trk.split('/')[0]), pic=md5(p1), pictype=3)

# 2) Artista Uno / Segundo : FLAC con PICTURE y además cover.jpg en la carpeta
d = os.path.join(MUSIC, "Artista Uno", "Segundo"); os.makedirs(d)
p2 = img((30, 160, 90), 800, 500, fmt="PNG")  # no cuadrada
for i, title in enumerate(["Uno", "Dos"], 1):
    path = os.path.join(d, f"{i}.flac"); tone(path, "flac")
    f = FLAC(path); f["TITLE"] = title; f["ARTIST"] = "Artista Uno"; f["ALBUM"] = "Segundo"; f["TRACKNUMBER"] = str(i); f["DISCNUMBER"] = "1"
    pic = Picture(); pic.type = 3; pic.mime = "image/png"; pic.desc = "x"; pic.data = p2; f.add_picture(pic); f.save()
    expect[path] = dict(title=title, artist="Artista Uno", album="Segundo", track=i, disc=1, pic=md5(p2), pictype=3)
open(os.path.join(d, "cover.jpg"), "wb").write(img((240, 200, 20), 500, 500))
open(os.path.join(d, "back.jpg"), "wb").write(img((0, 0, 0), 100, 100))

# 3) Vocaloid / Album Opus : Opus con imagen grande (varias páginas Ogg)
d = os.path.join(MUSIC, "Vocaloid", "Album Opus"); os.makedirs(d)
big = img((120, 30, 200), 1400, 1400, progressive=False)
noise = os.urandom(400_000)  # para forzar un comentario grande
for i, title in enumerate(["IA - Ia", "Kagerou"], 1):
    path = os.path.join(d, f"{i:02d} track.opus"); tone(path, "opus")
    o = OggOpus(path); o["title"] = title; o["artist"] = "IA"; o["album"] = "ARIA ON THE PLANETES"; o["tracknumber"] = str(i)
    o["comment"] = base64.b64encode(noise).decode()  # comentario gigante antes de la imagen
    pic = Picture(); pic.type = 3; pic.mime = "image/jpeg"; pic.data = big
    o["metadata_block_picture"] = [base64.b64encode(pic.write()).decode()]
    o.save()
    expect[path] = dict(title=title, artist="IA", album="ARIA ON THE PLANETES", track=i, pic=md5(big), pictype=3)

# 4) Vocaloid / Album Vorbis
d = os.path.join(MUSIC, "Vocaloid", "Album Vorbis"); os.makedirs(d)
p4 = img((10, 120, 220), 300, 300)
path = os.path.join(d, "song.ogg"); tone(path, "vorbis")
o = OggVorbis(path); o["TITLE"] = "Vorbis Song"; o["ARTIST"] = "Miku"; o["ALBUM"] = "Vorbis Album"; o["ALBUMARTIST"] = "Varios"
pic = Picture(); pic.type = 3; pic.mime = "image/jpeg"; pic.data = p4
o["METADATA_BLOCK_PICTURE"] = [base64.b64encode(pic.write()).decode()]; o.save()
expect[path] = dict(title="Vorbis Song", artist="Miku", album="Vorbis Album", album_artist="Varios", pic=md5(p4), pictype=3)

# 5) Mezcla: carpeta con varios álbumes y formatos raros de ID3
d = os.path.join(MUSIC, "Mezcla"); os.makedirs(d)
p5 = img((90, 90, 90), 256, 256, fmt="PNG")
path = os.path.join(d, "x1.mp3"); mp3(path, 4, "Cuatro", "Banda A", "Álbum A", "3", pic=p5, disc="2/2")
expect[path] = dict(title="Cuatro", artist="Banda A", album="Álbum A", track=3, disc=2, pic=md5(p5), pictype=3)
path = os.path.join(d, "x2.mp3"); mp3(path, 4, "Otra de A", "Banda A", "Álbum A", "1")
expect[path] = dict(title="Otra de A", artist="Banda A", album="Álbum A", track=1)
# solo ID3v1
path = os.path.join(d, "v1.mp3"); tone(path, "mp3")
raw = open(path, "rb").read()
tag = b"TAG" + b"Viejito".ljust(30, b"\0") + "Señor".encode("latin-1").ljust(30, b"\0") + b"Album B".ljust(30, b"\0") + b"1999" + b"comentario".ljust(28, b"\0") + b"\0\x07" + b"\x0c"
open(path, "wb").write(raw + tag)
expect[path] = dict(title="Viejito", artist="Señor", album="Album B", track=7)
# ID3v2.2 a mano (TT2/TP1/TAL/TRK/PIC)
def frame22(fid, data): return fid + struct.pack(">I", len(data))[1:] + data
def syncsafe(n): return bytes([(n >> 21) & 0x7f, (n >> 14) & 0x7f, (n >> 7) & 0x7f, n & 0x7f])
p6 = img((0, 200, 200), 200, 200)
frames = frame22(b"TT2", b"\x00Vieja Escuela\x00") + frame22(b"TP1", b"\x00Banda C") + frame22(b"TAL", b"\x00Album C") + frame22(b"TRK", b"\x005/9")
frames += frame22(b"PIC", b"\x00JPG\x03desc\x00" + p6)
body = frames + b"\x00" * 64
path = os.path.join(d, "v22.mp3"); tone(path, "mp3")
open(path, "wb").write(b"ID3\x02\x00\x00" + syncsafe(len(body)) + body + open(path, "rb").read())
expect[path] = dict(title="Vieja Escuela", artist="Banda C", album="Album C", track=5, pic=md5(p6), pictype=3)
# ID3v2.3 con desincronización global (FF 00) + encabezado extendido
def frame23(fid, data, flags=0): return fid + struct.pack(">IH", len(data), flags) + data
def unsync(b):
    out = bytearray(); i = 0
    while i < len(b):
        out.append(b[i])
        if b[i] == 0xFF and (i + 1 == len(b) or b[i + 1] == 0 or b[i + 1] >= 0xE0): out.append(0)
        i += 1
    return bytes(out)
p7 = img((255, 255, 255), 128, 128)  # JPEG lleno de FF
frames = frame23(b"TIT2", b"\x00Desincronizada") + frame23(b"TPE1", b"\x00Banda D") + frame23(b"TALB", b"\x00Album D")
frames += frame23(b"APIC", b"\x00image/jpeg\x00\x03\x00" + p7)
ext = struct.pack(">I", 6) + b"\x00\x00" + b"\x00\x00\x00\x00"
body = unsync(ext + frames + b"\x00" * 32)
path = os.path.join(d, "v23u.mp3"); tone(path, "mp3")
open(path, "wb").write(b"ID3\x03\x00\xC0" + syncsafe(len(body)) + body + open(path, "rb").read())
expect[path] = dict(title="Desincronizada", artist="Banda D", album="Album D", pic=md5(p7), pictype=3)
# ID3v2.4 escrito con tamaños NO syncsafe (bug de programas viejos)
p8 = img((200, 100, 0), 400, 400)
def frame24bad(fid, data): return fid + struct.pack(">IH", len(data), 0) + data
frames = frame24bad(b"TIT2", b"\x03Tamanio malo") + frame24bad(b"APIC", b"\x00image/jpeg\x00\x03\x00" + p8) + frame24bad(b"TPE1", b"\x03Banda E") + frame24bad(b"TALB", b"\x03Album E")
body = frames + b"\x00" * 16
path = os.path.join(d, "v24bad.mp3"); tone(path, "mp3")
open(path, "wb").write(b"ID3\x04\x00\x00" + syncsafe(len(body)) + body + open(path, "rb").read())
expect[path] = dict(title="Tamanio malo", artist="Banda E", album="Album E", pic=md5(p8), pictype=3)

# 6) Sin etiquetas: WAV en carpeta sin nada
d = os.path.join(MUSIC, "Sin Etiquetas"); os.makedirs(d)
for fn in ["03 - Tercera.wav", "1 - Primera.wav", "2_Segunda.wav", "1979.wav"]:
    path = os.path.join(d, fn); tone(path, "wav"); expect[path] = dict(title="", artist="", album="")

# 7) Archivo suelto en la raíz + carpeta oculta (se ignora)
path = os.path.join(MUSIC, "suelta.mp3"); mp3(path, 3, "Suelta", "Nadie", "", None)
expect[path] = dict(title="Suelta", artist="Nadie", album="")
os.makedirs(os.path.join(MUSIC, ".oculta")); tone(os.path.join(MUSIC, ".oculta", "no.mp3"), "mp3")
# ... y un sencillo con su propia etiqueta, también en la raíz: sale como su propio álbum
path = os.path.join(MUSIC, "sencillo.mp3"); mp3(path, 4, "Sencillo", "Alguien", "Sencillo Raiz", "3")
expect[path] = dict(title="Sencillo", artist="Alguien", album="Sencillo Raiz", track=3)

# 8) Variadas: canciones sin álbum + un sencillo con su propia etiqueta. Como en
#    Apple Music, el sencillo sale aparte (con su portada) y el resto va con el
#    nombre de la carpeta.
d = os.path.join(MUSIC, "Variadas"); os.makedirs(d)
for fn, title, artist in [("Banda Tierra.mp3", "Banda", "Banda Tierra Sagrada"), ("Golden brown.mp3", "Golden", "Mashup"), ("Yeyo.mp3", "Yeyo", "Baby V")]:
    path = os.path.join(d, fn); mp3(path, 3, title, artist, "", None)
    expect[path] = dict(title=title, artist=artist, album="")
path = os.path.join(d, "I Wanna Be Yours.mp3")
mp3(path, 4, "I Wanna Be Yours (Violin Version)", "NIKOLAUS", "I Wanna Be Yours (Violin Version)", "1", albumartist="NIKOLAUS")
expect[path] = dict(title="I Wanna Be Yours (Violin Version)", artist="NIKOLAUS", album="I Wanna Be Yours (Violin Version)", album_artist="NIKOLAUS", track=1)

# 9) Dos álbumes en una carpeta, más una canción sin álbum y un sencillo
d = os.path.join(MUSIC, "Dos Albumes"); os.makedirs(d)
for fn, title, album, trk in [("f1.mp3", "F uno", "Album F", "1"), ("f2.mp3", "F dos", "Album F", "2"),
                              ("g1.mp3", "G uno", "Album G", "1"), ("g2.mp3", "G dos", "Album G", "2"),
                              ("h1.mp3", "H sencillo", "Album H", "5")]:
    path = os.path.join(d, fn); mp3(path, 4, title, "Banda F", album, trk)
    expect[path] = dict(title=title, artist="Banda F", album=album, track=int(trk))
path = os.path.join(d, "z.mp3"); mp3(path, 4, "Sin album", "Banda F", "", None)
expect[path] = dict(title="Sin album", artist="Banda F", album="")

# 10) Álbum con una pista extra que trae otra etiqueta (sale como otro álbum)
d = os.path.join(MUSIC, "Con Extra"); os.makedirs(d)
for i in (1, 2, 3):
    path = os.path.join(d, f"{i:02d}.mp3"); mp3(path, 4, f"X {i}", "Banda X", "Album X", str(i), albumartist="Banda X")
    expect[path] = dict(title=f"X {i}", artist="Banda X", album="Album X", album_artist="Banda X", track=i)
path = os.path.join(d, "00 extra.mp3"); mp3(path, 4, "Extra", "Invitado", "Album X (Bonus)", "1", albumartist="Otro")
expect[path] = dict(title="Extra", artist="Invitado", album="Album X (Bonus)", album_artist="Otro", track=1)

json.dump(expect, open(os.path.join(ROOT, "expect.json"), "w"), ensure_ascii=False, indent=1)
print("archivos:", len(expect))
