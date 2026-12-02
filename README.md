# Nagare3DS — tus álbumes en 3D para la Nintendo 3DS

*[English version → README.en.md](README.en.md)*

Reproductor de música para la 3DS con una interfaz al estilo **Cover Flow** de los iPhone/iPod de
antes: las portadas de tus álbumes en 3D, con reflejo, que pasas con la cruceta, el Circle Pad o
el dedo. *Nagare* (流れ) significa «flujo» o «corriente» en japonés.

Es un *fork* de [ctrmus](https://github.com/deltabeard/ctrmus) de Deltabeard: se conserva su motor
de audio (MP3, FLAC, Opus, Vorbis, WAV, SID) y se reemplazó la interfaz de consola. Antes se
llamaba **ctrflow**.

![Maqueta de las dos pantallas](meta/maqueta.png)

*(La imagen es una maqueta generada en la PC con la misma geometría y medidas que usa el
programa; en la consola la letra es la fuente del sistema.)*

## Qué tiene

- **Cover Flow en 3D real** (citro3d): portada central al frente, las demás en abanico, reflejo
  y animación suave. Usa el **3D estereoscópico**: con el slider arriba la portada central sale
  de la pantalla y las laterales se hunden.
- **Bordes suavizados**: la pantalla de arriba se dibuja con el doble de líneas y el hardware las
  promedia al mostrarla (antialiasing), así las orillas inclinadas de las portadas no se ven
  dentadas.
- **Portadas automáticas**: toma la imagen embebida (ID3 de MP3, FLAC, Ogg Vorbis y Opus) o un
  `cover.jpg` / `folder.jpg` / `front.png` de la carpeta. Si no hay, dibuja un vinil de color.
  Las portadas JPEG gigantes (3000 px o más, normal o progresivo) se leen a 1/8 de su tamaño
  para que quepan en la memoria de la 3DS.
- **Álbumes y sencillos como en Apple Music**: se agrupan por la etiqueta de álbum, así cada
  sencillo sale con su propia portada aunque compartan carpeta.
- **Rápido**: las portadas se decodifican en otro hilo (en la New 3DS en el núcleo 2) y se
  guardan como miniaturas en la SD; las etiquetas también se guardan en caché.
- **Audio con margen**: cuatro búferes (alrededor de un segundo de sonido por delante), así una
  lectura lenta de la SD no corta la canción.
- **Pantalla de abajo**: lista de canciones del álbum, lo que suena, barra de progreso y
  botones táctiles.
- **Títulos en japonés y coreano**: la fuente del sistema trae kana y kanji; para el Hangul,
  que solo viene en las consolas coreanas, Nagare3DS lleva su propia fuente (Noto Sans CJK KR,
  las 11 172 sílabas). Solo se carga si tu música tiene algo en coreano (ocupa unos 3 MB de
  memoria) y se alinea con el resto del texto, así que títulos mezclados como
  «Yes or No (Feat. 허윤진 of LE SSERAFIM & Crush)» se leen completos.
- Reproduce el álbum en orden y pasa sola a la siguiente canción.
- **Con la tapa cerrada** sigue sonando (audífonos) y apaga las pantallas.
- Recuerda el último álbum que tenías seleccionado.
- Se puede instalar en el **menú HOME** (CIA) o abrir desde el Homebrew Launcher (3DSX).

## Controles

| Botón | Acción |
|---|---|
| ◀ ▶ / Circle Pad | Cambiar de álbum (el Circle Pad acelera según qué tanto lo empujes) |
| ZL / ZR | Saltar 10 álbumes (New 3DS) |
| ▲ ▼ | Moverse en la lista de canciones |
| A | Reproducir la canción seleccionada |
| X | Pausa / reanudar |
| Y | Detener |
| L / R | Canción anterior / siguiente |
| B | Volver al álbum que está sonando (o cerrar un mensaje) |
| SELECT | Volver a escanear la música (también regenera las portadas) |
| START | Salir |
| Táctil | Desliza a los lados para hojear álbumes, arriba/abajo para la lista, toca una canción para reproducirla; botones ⏮ ⏯ ⏭ abajo a la derecha |

## Cómo organizar la música en la SD

Pon tus canciones en `sdmc:/music/` (la misma carpeta que usaba ctrmus). Lo ideal:

```
music/
  Artista/
    Álbum/
      01 - Canción.mp3
      02 - Otra.flac
      cover.jpg        (opcional si las canciones ya traen portada)
  Sencillos/
    Canción suelta.mp3   (con su propia etiqueta de álbum y su portada)
    Otra canción.mp3
```

Los álbumes se arman **con la etiqueta «Álbum»** de cada canción, como en Apple Music:

- **Canciones de un álbum** (aunque solo tengas una): llevan el nombre del álbum en la etiqueta
  «Álbum» y su portada. Aparecen juntas como ese álbum.
- **Sencillos**: en «Álbum» va el nombre del sencillo (casi siempre igual que la canción) y su
  portada. Cada uno sale aparte con la suya, aunque estén todos en la misma carpeta.
- **Canciones sin etiqueta de álbum**: se juntan en un álbum con el nombre de la carpeta (y el
  artista sale de la carpeta de arriba). Las que estén sueltas en la raíz de `music/` van a
  "Canciones sueltas".

Para poner etiquetas y portadas en la PC sirve [Kid3](https://kid3.kde.org/): llenas Título,
Artista, Álbum y Artista del álbum, arrastras la imagen al recuadro de portada y guardas. Después,
en la consola, presiona **SELECT** para que se regeneren las portadas.

## FLAC de alta resolución y portadas gigantes

Los FLAC "Hi-Res" (24 bits, 48 kHz o más) pesan mucho más de decodificar y en la **Old 3DS** se
traban. Conviértelos a 16 bits / 44.1 kHz: en la bocina o en audífonos de la 3DS no se nota la
diferencia.

Esos álbumes suelen traer además portadas enormes (3000 px o más). Nagare3DS lee las JPEG a 1/8
de su tamaño, pero una PNG así no cabe en la memoria de la 3DS y en su lugar sale el disco de
vinil. Basta con reducirlas a 1000 px.

En Linux o macOS, este script copia tu música a otra carpeta haciendo las dos cosas solo donde
hace falta (conserva las etiquetas; lo demás se copia tal cual):

```sh
tools/convertir_flac.sh ~/Música ~/Música-3DS
```

Para un solo archivo (sirve igual en Windows con ffmpeg):

```sh
ffmpeg -i "entrada.flac" -map 0 -af "aresample=osr=44100:osf=s16:dither_method=triangular" -c:a flac -c:v copy "salida.flac"
```

## Instalar en la 3DS

Necesitas custom firmware (Luma3DS).

**Una sola vez:** vuelca el firmware del DSP (sin esto no hay sonido en ningún homebrew): abre
Rosalina con **L + Abajo + SELECT** → *Miscellaneous options* → *Dump DSP firmware*.

**Opción A — en el menú HOME (`.cia`):**

1. Copia `Nagare3DS.cia` a la SD (por ejemplo a `sdmc:/cias/`).
2. En **FBI**: *SD* → carpeta donde lo pusiste → `Nagare3DS.cia` → *Install CIA*.
3. Aparece en el menú HOME como **Nagare**, con su ícono, como cualquier juego.

**Opción B — Homebrew Launcher (`.3dsx`):** copia `Nagare3DS.3dsx` a
`sdmc:/3ds/Nagare3DS/Nagare3DS.3dsx` y ábrelo desde el Homebrew Launcher.

La primera vez tarda un poco en leer las etiquetas. Nagare3DS guarda sus cosas en
`sdmc:/3ds/Nagare3DS/` (`tags.bin`, `covers/`, `state.txt`); puedes borrar esa carpeta cuando
quieras y se vuelve a generar.

**Si venías de ctrflow:** el `.cia` nuevo reemplaza al anterior en el menú HOME (no se duplica) y,
al abrirlo por primera vez, mueve tu caché y tu último álbum de `sdmc:/3ds/ctrflow/` a la carpeta
nueva. Después puedes borrar `sdmc:/3ds/ctrflow/`.

## Compilar (Arch / EndeavourOS)

1. Agrega los repositorios de devkitPro (según su wiki oficial):

   ```sh
   sudo pacman-key --recv BC26F752D25B92CE272E0F44F7FD5492264BB9D0 --keyserver keyserver.ubuntu.com
   sudo pacman-key --lsign BC26F752D25B92CE272E0F44F7FD5492264BB9D0
   sudo pacman -U https://pkg.devkitpro.org/devkitpro-keyring.pkg.tar.zst
   ```

   y al final de `/etc/pacman.conf`:

   ```ini
   [dkp-libs]
   Server = https://pkg.devkitpro.org/packages

   [dkp-linux]
   Server = https://pkg.devkitpro.org/packages/linux/$arch/
   ```

2. Instala el toolchain, las librerías de audio y `xxd` (lo usa el Makefile para el shader):

   ```sh
   sudo pacman -Syu
   sudo pacman -S --needed 3ds-dev citro2d citro3d 3ds-mpg123 3ds-libopus 3ds-opusfile \
       3ds-libogg 3ds-libvorbisidec 3ds-libsidplay tinyxxd
   ```

3. Variables de entorno (cierra sesión y vuelve a entrar, o en bash):

   ```sh
   export DEVKITPRO=/opt/devkitpro
   export DEVKITARM=$DEVKITPRO/devkitARM
   export PATH=$DEVKITPRO/tools/bin:$PATH
   ```

   En fish: `set -Ux DEVKITPRO /opt/devkitpro`, `set -Ux DEVKITARM /opt/devkitpro/devkitARM` y
   `fish_add_path /opt/devkitpro/tools/bin`.

4. Compila el `.3dsx`:

   ```sh
   make 3dsx
   ```

   Queda en `output/3ds-arm/3ds/Nagare3DS/Nagare3DS.3dsx`.

5. Para el `.cia` (menú HOME) hacen falta `makerom` y `bannertool`. Una sola vez:

   ```sh
   cd /tmp
   curl -LO https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.18.4/makerom-v0.18.4-ubuntu_x86_64.zip
   curl -LO https://github.com/Epicpkmn11/bannertool/releases/download/v1.2.2/bannertool.zip
   sudo unzip -j -o makerom-v0.18.4-ubuntu_x86_64.zip -d /opt/devkitpro/tools/bin
   sudo unzip -j -o bannertool.zip 'linux-x86_64/bannertool' -d /opt/devkitpro/tools/bin
   sudo chmod +x /opt/devkitpro/tools/bin/makerom /opt/devkitpro/tools/bin/bannertool
   cd -
   ```

   y luego:

   ```sh
   make cia
   ```

   Queda en `output/3ds-arm/Nagare3DS.cia`. (Con `make` a secas se genera todo: `.3dsx`, `.cia`,
   `.3ds` y un `.zip`.)

**Sin instalar nada:** cada vez que subes cambios a GitHub, el workflow de
`.github/workflows/3ds.yml` lo compila con la imagen oficial de devkitPro y deja el `.3dsx`, el
`.cia` y el `.3ds` en el artefacto **Nagare3DS-build** de la pestaña *Actions*.

La versión se cambia en el `Makefile` (`APP_VERSION`).

## Cómo está organizado el código

| Archivo | Qué hace |
|---|---|
| `source/main.c` | Arranque, ciclo principal, controles, cola de reproducción |
| `source/coverflow.c` + `coverflow.v.pica` | Dibujo del carrusel en 3D (citro3d + shader de vértices) |
| `include/flowlayout.h` | **La geometría del Cover Flow**: ángulos, separación, reflejo, intensidad del 3D |
| `source/covers.c` | Texturas de portadas: hilo cargador, caché en SD, subida a la GPU |
| `source/image.c` | Decodifica JPEG/PNG (stb_image), recorta, reduce, mipmaps, formato de la GPU |
| `source/jpeg_dc.c` | Lee portadas JPEG gigantes a 1/8 (solo los coeficientes DC), con poca memoria |
| `source/meta.c` | Lee etiquetas y portadas embebidas (ID3v2/v1, FLAC, Vorbis, Opus) |
| `source/library.c` | Escanea `/music`, arma álbumes, ordena, caché de etiquetas |
| `source/ui.c` | Pantalla de abajo, textos de arriba, botones táctiles (citro2d) |
| `source/text.c` | Texto: fuente del sistema + fuente coreana en la misma línea, cortes con «…» |
| `romfs/hangul.bcfnt` | La fuente coreana ya convertida al formato de la 3DS (va dentro de la app) |
| `source/player.c` | Control del hilo de reproducción de ctrmus |
| `source/playback.c` y decodificadores | Motor de audio original de ctrmus (con arreglos) |
| `tools/convertir_flac.sh` | Convierte FLAC de alta resolución a 16 bits / 44.1 kHz y reduce portadas gigantes |
| `tools/hacer_banner.py` | Vuelve a escribir el texto del banner del menú HOME |
| `tools/hacer_fuente.py` | Genera `romfs/hangul.bcfnt` desde Noto Sans CJK (tamaño y grosor ajustables) |

¿Quieres cambiar el look? Mueve los números de `include/flowlayout.h` (`FLOW_ANGLE_DEG`,
`FLOW_STEP`, `FLOW_REFL_ALPHA`, `FLOW_IOD_MAX`...).

### Arreglos hechos al motor de ctrmus

- Cuatro búferes de audio en vez de dos (y los de FLAC del doble de tamaño): casi un segundo de
  margen. Arranca con dos para que la música empiece rápido.
- Se vacía la caché del CPU **antes** de entregarle cada búfer al DSP.
- El código de error ya no se sobrescribe con "terminó", así Nagare3DS puede avisarte si falta
  el firmware del DSP o si un archivo no se puede reproducir.
- Un archivo más corto que un búfer ya no deja el reproductor esperando para siempre.
- Se corrigió el conteo de muestras (el tiempo transcurrido salía mal).
- El hilo de audio revisa cada 1 ms en vez de cada 0.1 ms (menos carga para la interfaz).
- Las portadas grandes se leen de la SD en pedazos de 64 KiB, para no hacer esperar al audio.

## Pruebas

En `tests/` hay pruebas que corren en la PC (no necesitan la consola):

- `tests/host/`: genera una biblioteca de prueba (MP3 v2.2/2.3/2.4, FLAC, Ogg, Opus, con
  japonés, emoji, desincronización ID3 e imágenes de varios tamaños) y verifica el lector de
  etiquetas, cómo se agrupan los álbumes y que la textura se muestree derecha **igual que el
  rasterizador del emulador Azahar**. El lector de JPEG a 1/8 se compara contra libjpeg (sale
  idéntico en gris, 4:4:4 y 4:2:2). Incluye fuzzing con archivos dañados.
- `tests/host/` también revisa la fuente coreana con un lector propio que imita a libctru:
  todas las sílabas presentes y el texto leído de las hojas igual píxel por píxel al de
  FreeType. Y prueba `text.c` con una imitación de citro2d que dibuja de verdad: que el camino
  con coreano dibuje exactamente lo mismo que citro2d cuando no hay coreano, la línea base
  común, el centrado, los cortes con «…», el Hangul descompuesto (NFD) y 30 000 textos al azar.
- `tests/preview/`: proyecta el carrusel con la matemática real de citro3d y dibuja una vista
  previa de la pantalla superior.
- `tests/check_arm.sh`: compila todo para ARM11 contra los headers de libctru/citro2d/citro3d
  (para revisar sin devkitPro; con devkitPro instalado basta con `make 3dsx`).

Para correr las pruebas de la PC: `tests/host/run.sh` (necesita gcc, python3 con Pillow,
numpy y mutagen, ffmpeg y Noto Sans CJK; la prueba de `text.c` además usa el código fuente de
libctru, indicado con `LIBCTRU_SRC`, y si no está se omite).

## Créditos y licencia

- [ctrmus](https://github.com/deltabeard/ctrmus) © 2016 Mahyar Koshkouei (Deltabeard) y
  colaboradores — GPLv3. Nagare3DS nació como fork de ctrmus; su README original está en
  `README.ctrmus.md`.
- La música del banner es una versión modificada de
  ["Rad Adventure" de Scott Holmes](http://freemusicarchive.org/music/Scott_Holmes/) (la misma
  que usa ctrmus).
- [stb_image](https://github.com/nothings/stb) de Sean Barrett — dominio público / MIT.
- [dr_libs](https://github.com/mackron/dr_libs) de David Reid — dominio público / MIT-0.
- libctru, citro3d y citro2d de devkitPro.
- [Noto Sans CJK](https://github.com/notofonts/noto-cjk) © 2014-2021 Adobe — SIL Open Font
  License 1.1. Su versión coreana (KR Medium) va convertida a mapa de bits en
  `romfs/hangul.bcfnt`; la licencia completa está en `romfs/LICENSE-hangul.txt` (también va
  dentro de la app).

Nagare3DS se distribuye bajo la misma licencia **GPLv3** (ver `LICENSE`).

*Cover Flow es una marca de Apple Inc. Este proyecto no tiene relación con Apple; el nombre solo
describe el estilo de la interfaz.*
