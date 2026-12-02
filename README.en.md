# Nagare3DS — your albums in 3D on the Nintendo 3DS

*[Versión en español → README.md](README.md)*

A music player for the 3DS with a **Cover Flow**-style interface, like the old iPhone/iPod:
your album covers in 3D, with reflections, flipped with the D-Pad, the Circle Pad or your finger.
*Nagare* (流れ) means "flow" or "stream" in Japanese.

It is a fork of [ctrmus](https://github.com/deltabeard/ctrmus) by Deltabeard: its audio engine
(MP3, FLAC, Opus, Vorbis, WAV, SID) is kept and the console-style interface was replaced. It was
previously called **ctrflow**.

![Mockup of both screens](meta/maqueta.png)

*(The picture is a mockup rendered on a PC with the same geometry the app uses; on the console
the text uses the system font.)*

## Features

- **Real 3D Cover Flow** (citro3d): the selected cover faces you, the others fan out to the
  sides, with reflections and smooth animation. Supports **stereoscopic 3D**: with the slider
  up, the centre cover pops out of the screen and the side covers sink in.
- **Smooth edges**: the top screen is rendered with twice the lines and the hardware averages
  them when displaying (anti-aliasing), so the slanted edges of the covers don't look jagged.
- **Automatic covers**: embedded art (ID3 in MP3, FLAC, Ogg Vorbis and Opus) or a `cover.jpg` /
  `folder.jpg` / `front.png` in the folder. If there's none, a coloured vinyl is drawn. Huge
  JPEG covers (3000 px or more, baseline or progressive) are read at 1/8 size so they fit in
  the 3DS memory.
- **Albums and singles like Apple Music**: songs are grouped by their album tag, so every
  single shows up with its own cover even when they share a folder.
- **Fast**: covers are decoded on a background thread (on core 2 on the New 3DS) and cached on
  the SD card as thumbnails; tags are cached too.
- **Audio headroom**: four audio buffers (about one second of sound ahead), so a slow SD read
  doesn't cut the song.
- **Bottom screen**: the album's track list, now playing, progress bar and touch buttons.
- **Japanese and Korean titles**: the system font has kana and kanji; Hangul only ships on
  Korean consoles, so Nagare3DS bundles its own font (Noto Sans CJK KR, all 11,172 syllables).
  It is only loaded when your music has Korean text (about 3 MB of memory) and shares the
  baseline with the rest, so mixed titles like
  "Yes or No (Feat. 허윤진 of LE SSERAFIM & Crush)" show up in full.
- Plays the album in order and moves on to the next track by itself.
- **Lid closed**: keeps playing through headphones and turns the screens off.
- Remembers the last selected album.
- Install it on the **HOME Menu** (CIA) or open it from the Homebrew Launcher (3DSX).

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
| SELECT | Rescan the music (also regenerates the covers) |
| START | Exit |
| Touch | Swipe sideways to flip albums, up/down for the list, tap a track to play it; ⏮ ⏯ ⏭ buttons at the bottom right |

## Organising your music on the SD card

Put your music in `sdmc:/music/` (the same folder ctrmus used). Ideally:

```
music/
  Artist/
    Album/
      01 - Song.mp3
      02 - Another.flac
      cover.jpg        (optional if the songs have embedded art)
  Singles/
    Some single.mp3    (with its own album tag and cover)
    Another single.mp3
```

Albums are built **from each song's "Album" tag**, like Apple Music:

- **Songs from an album** (even if you only have one): they carry the album's name in the
  "Album" tag and its cover. They show up together as that album.
- **Singles**: the "Album" tag holds the single's name (usually the same as the song) and its
  cover. Each one shows up on its own with its cover, even if they all live in the same folder.
- **Songs without an album tag**: they are grouped into an album named after the folder (and
  the artist comes from the parent folder). Loose songs in the root of `music/` go to
  "Canciones sueltas" (loose songs).

To edit tags and covers on a PC you can use [Kid3](https://kid3.kde.org/): fill in Title,
Artist, Album and Album Artist, drag the picture onto the cover box and save. Then press
**SELECT** on the console to regenerate the covers.

## Hi-res FLAC and huge covers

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

For a single file (works on Windows too, with ffmpeg):

```sh
ffmpeg -i "input.flac" -map 0 -af "aresample=osr=44100:osf=s16:dither_method=triangular" -c:a flac -c:v copy "output.flac"
```

## Installing on the 3DS

You need custom firmware (Luma3DS).

**Once:** dump the DSP firmware (without it no homebrew has sound): open Rosalina with
**L + Down + SELECT** → *Miscellaneous options* → *Dump DSP firmware*.

**Option A — HOME Menu (`.cia`):**

1. Copy `Nagare3DS.cia` to the SD card (for example to `sdmc:/cias/`).
2. In **FBI**: *SD* → the folder you used → `Nagare3DS.cia` → *Install CIA*.
3. It shows up on the HOME Menu as **Nagare**, with its icon, like any game.

**Option B — Homebrew Launcher (`.3dsx`):** copy `Nagare3DS.3dsx` to
`sdmc:/3ds/Nagare3DS/Nagare3DS.3dsx` and open it from the Homebrew Launcher.

The first launch takes a moment to read the tags. Nagare3DS keeps its data in
`sdmc:/3ds/Nagare3DS/` (`tags.bin`, `covers/`, `state.txt`); you can delete that folder at any
time and it will be rebuilt.

**Coming from ctrflow:** the new `.cia` replaces the old one on the HOME Menu (no duplicate icon)
and, on first launch, moves your cache and last album from `sdmc:/3ds/ctrflow/` to the new
folder. You can delete `sdmc:/3ds/ctrflow/` afterwards.

## Building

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

**Without installing anything:** every push to GitHub runs the workflow in
`.github/workflows/3ds.yml`, which builds the `.3dsx`, `.cia` and `.3ds` with the official
devkitPro image and uploads them as the **Nagare3DS-build** artifact in the *Actions* tab.

The version number lives in the `Makefile` (`APP_VERSION`).

## Code layout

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

## Tests

`tests/host/run.sh` runs on a PC (gcc, python3 with Pillow, numpy and mutagen, and ffmpeg): it
generates a test library in many tag formats and checks the tag reader, how albums are grouped
and that textures are sampled the same way as the Azahar emulator's rasterizer. The 1/8 JPEG
reader is compared against libjpeg (identical for greyscale, 4:4:4 and 4:2:2). Damaged files are
fuzzed too. The Korean font is checked with an independent reader that mimics libctru (every
syllable present, text read back from the sheets identical to FreeType's), and `text.c` runs
against a citro2d stand-in that really draws: the Korean path must match citro2d exactly when
there is no Korean, plus shared baseline, centring, "…" truncation, decomposed (NFD) Hangul and
30,000 random strings. Noto Sans CJK is needed, and the `text.c` test also uses the libctru
source tree (`LIBCTRU_SRC`; skipped if missing).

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
