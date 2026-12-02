# Nagare3DS — your albums in 3D on the Nintendo 3DS

*[Versión en español → README.md](README.md)*

A music player for the 3DS with a **Cover Flow**-style interface, like the old iPods: your album
covers in 3D, with reflections, flipped with the D-Pad, the Circle Pad or your finger. *Nagare*
(流れ) means "flow" or "stream" in Japanese. It is based on
[ctrmus](https://github.com/deltabeard/ctrmus) by Deltabeard.

![Mockup of both screens](meta/maqueta.png)

*(Mockup rendered on a PC with the same measurements as the app.)*

- Your albums with their covers, in a 3D carousel (the console's 3D works too).
- Plays MP3, FLAC, Ogg Vorbis, Opus and WAV, and reads their tags and covers.
- Japanese and Korean titles.
- Keeps playing with the lid closed (with headphones).
- Installs on the HOME Menu like any game.

## Installation

### What you need

- A console from the 3DS family (3DS, 3DS XL, 2DS, New 3DS, New 3DS XL or New 2DS XL) with
  **custom firmware** (Luma3DS) and the **FBI** app. If your console doesn't have it yet, follow
  the official guide: [3ds.hacks.guide](https://3ds.hacks.guide/).
- Your music, to copy onto the console's SD card.

### 1. Install Nagare3DS

**Option A: with the QR code** (the console must be connected to the internet)

1. On the 3DS open **FBI** and go to **Remote Install** → **Scan QR Code**.
2. Point the camera at this code and accept the installation:

   <img src="meta/qr.png" width="180" alt="QR code to install Nagare3DS with FBI">

**Option B: copying the file to the SD card**

1. Download **`Nagare3DS.cia`** from the
   [latest release](https://github.com/Charlie-1210/Nagare3DS/releases/latest) (under *Assets*).
2. Copy it to the SD card, for example into a folder called `cias`.
3. On the 3DS open **FBI** → **SD** → `cias` → `Nagare3DS.cia` → **Install CIA**.

Either way, **Nagare** shows up on the HOME Menu when it's done.

### 2. Copy your music

In the root of the SD card create a folder called **`music`** and copy your songs into it. One
folder per album is the easiest:

```
music/
├── Artist/
│   └── Album/
│       ├── 01 - Song.mp3
│       ├── 02 - Another song.flac
│       └── cover.jpg            (cover, optional)
└── Singles/
    └── Song.mp3
```

### 3. Open it

Open **Nagare** from the HOME Menu. The first launch takes a moment to read your music. If you
add or change songs later, press **SELECT** to read them again.

## Covers

Nagare3DS uses the cover stored **inside** each song (MP3, FLAC, Ogg and Opus files can carry
one) or a **`cover.jpg`** picture (also `folder.jpg` or `front.png`) in the album's folder.

If an album shows up as a **coloured vinyl record**, no cover was found: many downloaded files
don't include one. Put a `cover.jpg` in the album's folder, or add the picture to the songs
with [Mp3tag](https://www.mp3tag.de/en/) (Windows) or [Kid3](https://kid3.kde.org/) (Windows,
Linux and Mac), then press **SELECT** in Nagare.

## How albums are built

Like Apple Music, songs are grouped by each file's **"Album"** tag, not by the file name:

- Songs with the same album show up together, with a single cover.
- A single with its own album tag shows up on its own, with its cover, even when it shares a
  folder with other songs.
- Songs without an album tag are grouped into an album named after their folder (or
  "Canciones sueltas", loose songs, when they sit directly in `music`).

The difference from Apple Music is that this happens **folder by folder**: if the same album is
split across two folders, it shows up twice.

## Controls

| Button | Action |
|---|---|
| ◀ ▶ / Circle Pad | Change album (the Circle Pad speeds up the further you push it) |
| ZL / ZR | Jump 10 albums (New 3DS) |
| ▲ ▼ | Move in the track list |
| A | Play the selected track |
| X | Pause / resume |
| Y | Stop |
| L / R | Previous / next track |
| B | Go back to the album that's playing (or close a message) |
| SELECT | Read the music again (also regenerates the covers) |
| START | Exit |
| Touch | Swipe sideways to flip albums, up/down for the list, tap a track to play it; ⏮ ⏯ ⏭ buttons at the bottom right |

## Troubleshooting

- **No sound, or a DSP warning:** the audio firmware is missing; it only has to be dumped once:
  open Rosalina with **L + Down + SELECT** → *Miscellaneous options* → *Dump DSP firmware*, then
  open Nagare again.
- **A FLAC file stutters or cuts out (mostly on the Old 3DS):** it's hi-res (24-bit, 48 kHz or
  more). Convert it to 16-bit / 44.1 kHz; it sounds the same on the console. How:
  [Hi-res FLAC and huge covers](#hi-res-flac-and-huge-covers).
- **The vinyl shows up although the song has a cover:** it's probably a huge PNG picture; shrink
  it to about 1000 px.
- **A song lands in the wrong album, or on its own:** check that the "Album" tag is written the
  same way in every song of the record.
- **I installed a new version and nothing changed:** make sure you picked the new
  `Nagare3DS.cia` in FBI and not an old copy in another folder of the SD card.
- Nagare3DS keeps its cache in `sdmc:/3ds/Nagare3DS/`; you can delete that folder at any time and
  it will be rebuilt.

---

## For advanced users

### Homebrew Launcher (.3dsx)

Instead of the `.cia` you can download `Nagare3DS.3dsx` from the same release, copy it to
`sdmc:/3ds/Nagare3DS/Nagare3DS.3dsx` and open it from the Homebrew Launcher.

### Coming from ctrflow

Nagare3DS used to be called **ctrflow**. The new `.cia` replaces the old one on the HOME Menu
(no duplicate icon) and, on first launch, moves your cache and last album from
`sdmc:/3ds/ctrflow/` to `sdmc:/3ds/Nagare3DS/`. You can delete `sdmc:/3ds/ctrflow/` afterwards.

### Technical details

Nagare3DS is a fork of ctrmus: it keeps its audio engine (MP3, FLAC, Opus, Vorbis, WAV, SID)
and replaces its console-style interface with this one.

- **Real 3D Cover Flow** (citro3d): the selected cover faces you, the others fan out to the
  sides, with reflections and smooth animation. With **stereoscopic 3D** the centre cover pops
  out of the screen and the side covers sink in.
- **Smooth edges**: the top screen is rendered with twice the lines and the hardware averages
  them when displaying (anti-aliasing).
- **Covers**: embedded art (ID3 in MP3, FLAC, Ogg Vorbis and Opus) or `cover.jpg` /
  `folder.jpg` / `front.png`; when a folder holds several albums, each one uses its songs'
  pictures. Huge JPEGs (3000 px or more, baseline or progressive) are read at 1/8 size so they
  fit in memory. They are decoded on a background thread (on core 2 on the New 3DS) and cached
  on the SD card as thumbnails.
- **Tags**: title, artist, album, album artist, track and disc number (tracks are sorted by
  disc and track). They are cached in `tags.bin`.
- **Audio headroom**: four audio buffers (about one second of sound ahead), so a slow SD read
  doesn't cut the song.
- **Korean**: the system font has kana and kanji, but Hangul only ships on Korean consoles, so
  Nagare3DS bundles its own font (Noto Sans CJK KR, all 11,172 syllables). It is only loaded
  when your music has Korean text (about 3 MB of memory) and shares the baseline with the rest.
- Plays the album in order, remembers the last album and turns the screens off with the lid
  closed.

### Hi-res FLAC and huge covers

"Hi-res" FLAC files (24-bit, 48 kHz or more) are much heavier to decode and stutter on an
**Old 3DS**. Convert them to 16-bit / 44.1 kHz; on the 3DS speaker or headphones there's no
audible difference.

Those albums usually come with huge covers too (3000 px or more). Nagare3DS reads JPEG ones at
1/8 size, but such a PNG doesn't fit in the 3DS memory and the vinyl shows up instead. Shrinking
them to 1000 px is enough.

On Linux or macOS, this script copies your music to another folder doing both things only where
needed (tags are kept; everything else is copied as is):

```sh
tools/convertir_flac.sh ~/Music ~/Music-3DS
```

For a single file (works on Windows too, with [ffmpeg](https://ffmpeg.org/)):

```sh
ffmpeg -i "input.flac" -map 0 -af "aresample=osr=44100:osf=s16:dither_method=triangular" -c:a flac -c:v copy "output.flac"
```

### Building

**Without installing anything:** fork the repository on GitHub. Every push runs the workflow in
`.github/workflows/3ds.yml`, which builds the `.3dsx`, `.cia` and `.3ds` with the official
devkitPro image and uploads them as the **Nagare3DS-build** artifact in the *Actions* tab.

**On Windows:** install devkitPro with its
[graphical installer](https://github.com/devkitPro/installer/releases/latest), ticking *3DS
Development*. Open **MSYS** (Start → devkitPro → MSYS), install the packages from step 1 below
with `pacman` (no `sudo`) plus `vim`, which provides `xxd`, and build with `make`. For the
`.cia`, also put the Windows builds of [makerom](https://github.com/3DSGuy/Project_CTR/releases)
and [bannertool](https://github.com/Epicpkmn11/bannertool/releases) in `C:\devkitPro\tools\bin`.

**On Linux / macOS:**

1. Install devkitPro following its [Getting Started guide](https://devkitpro.org/wiki/Getting_Started),
   then the 3DS packages:

   ```sh
   sudo dkp-pacman -S --needed 3ds-dev citro2d citro3d 3ds-mpg123 3ds-libopus 3ds-opusfile \
       3ds-libogg 3ds-libvorbisidec 3ds-libsidplay
   ```

   (On Arch-based distros use `pacman` instead of `dkp-pacman`.) The Makefile also needs `xxd`
   (on Arch: `tinyxxd`).

2. Build the `.3dsx`:

   ```sh
   make 3dsx
   ```

   It ends up in `output/3ds-arm/3ds/Nagare3DS/Nagare3DS.3dsx`.

3. The `.cia` also needs `makerom` and `bannertool` in your `PATH` (see the commands in the
   Spanish README, or the GitHub workflow), then:

   ```sh
   make cia
   ```

   It ends up in `output/3ds-arm/Nagare3DS.cia`. Plain `make` builds everything (`.3dsx`, `.cia`,
   `.3ds` and a `.zip`).

The version number lives in the `Makefile` (`APP_VERSION`).

### Code layout

| File | What it does |
|---|---|
| `source/main.c` | Startup, main loop, controls, play queue |
| `source/coverflow.c` + `coverflow.v.pica` | Draws the 3D carousel (citro3d + vertex shader) |
| `include/flowlayout.h` | **The Cover Flow geometry**: angles, spacing, reflection, 3D depth |
| `source/covers.c` | Cover textures: loader thread, SD cache, GPU upload |
| `source/image.c` | JPEG/PNG decoding (stb_image), crop, downscale, mipmaps, GPU format |
| `source/jpeg_dc.c` | Reads huge JPEG covers at 1/8 size (DC coefficients only) with little memory |
| `source/meta.c` | Reads tags and embedded art (ID3v2/v1, FLAC, Vorbis, Opus) |
| `source/library.c` | Scans `/music`, builds albums, sorts, tag cache |
| `source/ui.c` | Bottom screen, top-screen text, touch buttons (citro2d) |
| `source/text.c` | Text: system font + Korean font on the same line, "…" truncation |
| `romfs/hangul.bcfnt` | The Korean font already converted to the 3DS format (built into the app) |
| `source/player.c` | Controls ctrmus' playback thread |
| `source/playback.c` and decoders | ctrmus' original audio engine (with fixes) |
| `tools/convertir_flac.sh` | Converts hi-res FLAC to 16-bit / 44.1 kHz and shrinks huge covers |
| `tools/hacer_banner.py` | Rewrites the text of the HOME Menu banner |
| `tools/hacer_fuente.py` | Builds `romfs/hangul.bcfnt` from Noto Sans CJK (size and weight adjustable) |

Want a different look? Tweak the numbers in `include/flowlayout.h` (`FLOW_ANGLE_DEG`,
`FLOW_STEP`, `FLOW_REFL_ALPHA`, `FLOW_IOD_MAX`...).

### Tests

`tests/host/run.sh` runs on a PC (gcc, python3 with Pillow, numpy and mutagen, and ffmpeg): it
generates a test library in many tag formats and checks the tag reader, how albums are grouped
and that textures are sampled the same way as the Azahar emulator's rasterizer. The 1/8 JPEG
reader is compared against libjpeg (identical for greyscale, 4:4:4 and 4:2:2). Damaged files are
fuzzed too. The Korean font is checked with an independent reader that mimics libctru (every
syllable present, text read back from the sheets identical to FreeType's), and `text.c` runs
against a citro2d stand-in that really draws: the Korean path must match citro2d exactly when
there is no Korean, plus shared baseline, centring, "…" truncation, decomposed (NFD) Hangul and
30,000 random strings. Noto Sans CJK is needed, and the `text.c` test also uses the libctru
source tree (`LIBCTRU_SRC`; skipped if missing). `tests/check_arm.sh` compiles everything for
ARM11 against the libctru/citro2d/citro3d headers.

## Credits and licence

- [ctrmus](https://github.com/deltabeard/ctrmus) © 2016 Mahyar Koshkouei (Deltabeard) and
  contributors — GPLv3. Nagare3DS started as a fork of ctrmus; its original README is in
  `README.ctrmus.md`.
- The banner music is a modified version of
  ["Rad Adventure" by Scott Holmes](http://freemusicarchive.org/music/Scott_Holmes/) (the same
  one ctrmus uses).
- [stb_image](https://github.com/nothings/stb) by Sean Barrett — public domain / MIT.
- [dr_libs](https://github.com/mackron/dr_libs) by David Reid — public domain / MIT-0.
- libctru, citro3d and citro2d by devkitPro.
- [Noto Sans CJK](https://github.com/notofonts/noto-cjk) © 2014-2021 Adobe — SIL Open Font
  License 1.1. Its Korean cut (KR Medium) is converted to a bitmap font in
  `romfs/hangul.bcfnt`; the full licence is in `romfs/LICENSE-hangul.txt` (also inside the app).

Nagare3DS is released under the same **GPLv3** licence (see `LICENSE`).

*Cover Flow is a trademark of Apple Inc. This project is not affiliated with Apple; the name only
describes the style of the interface.*
