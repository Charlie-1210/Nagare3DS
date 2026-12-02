# Nagare3DS — tus álbumes en 3D para la Nintendo 3DS

*[English version → README.en.md](README.en.md)*

Reproductor de música para la 3DS con una interfaz al estilo **Cover Flow** de los iPod de antes:
las portadas de tus álbumes en 3D, con reflejo, que pasas con la cruceta, el Circle Pad o el
dedo. *Nagare* (流れ) significa «flujo» o «corriente» en japonés. Está basado en
[ctrmus](https://github.com/deltabeard/ctrmus) de Deltabeard.

![Maqueta de las dos pantallas](meta/maqueta.png)

*(Maqueta hecha en la PC con las mismas medidas que la app.)*

- Tus álbumes con su portada, en un carrusel en 3D (también con el 3D de la consola).
- Reproduce MP3, FLAC, Ogg Vorbis, Opus y WAV, y lee sus etiquetas y portadas.
- Títulos en japonés y coreano.
- Sigue sonando con la tapa cerrada (con audífonos).
- Se instala en el menú HOME como cualquier juego.

## Instalación

### Lo que necesitas

- Una consola de la familia 3DS (3DS, 3DS XL, 2DS, New 3DS, New 3DS XL o New 2DS XL) con
  **custom firmware** (Luma3DS) y la app **FBI**. Si tu consola todavía no lo tiene, sigue la
  guía oficial: [3ds.hacks.guide](https://3ds.hacks.guide/es_ES/).
- Tu música, para copiarla a la tarjeta SD de la consola.

### 1. Instala Nagare3DS

**Opción A: con el código QR** (la consola necesita estar conectada a internet)

1. En la 3DS abre **FBI** y entra a **Remote Install** → **Scan QR Code**.
2. Apunta la cámara a este código y acepta la instalación:

   <img src="meta/qr.png" width="180" alt="Código QR para instalar Nagare3DS con FBI">

**Opción B: copiando el archivo a la SD**

1. Descarga **`Nagare3DS.cia`** de la
   [última versión](https://github.com/Charlie-1210/Nagare3DS/releases/latest) (en *Assets*).
2. Cópialo a la tarjeta SD, por ejemplo a una carpeta llamada `cias`.
3. En la 3DS abre **FBI** → **SD** → `cias` → `Nagare3DS.cia` → **Install CIA**.

En los dos casos, al terminar aparece **Nagare** en el menú HOME.

### 2. Copia tu música

En la raíz de la tarjeta SD crea una carpeta llamada **`music`** y copia ahí tus canciones. Lo
más cómodo es una carpeta por álbum:

```
music/
├── Artista/
│   └── Álbum/
│       ├── 01 - Canción.mp3
│       ├── 02 - Otra canción.flac
│       └── cover.jpg            (portada, opcional)
└── Sencillos/
    └── Canción.mp3
```

### 3. Ábrelo

Abre **Nagare** desde el menú HOME. La primera vez tarda un poco en leer tu música. Si después
agregas o cambias canciones, presiona **SELECT** para que las vuelva a leer.

## Portadas

Nagare3DS usa la portada que viene **dentro** de cada canción (los MP3, FLAC, Ogg y Opus pueden
traerla) o una imagen **`cover.jpg`** (también `folder.jpg` o `front.png`) en la carpeta del
álbum.

Si un álbum sale como un **disco de vinil de color** es porque no encontró portada: muchos
archivos descargados no la traen. Pon un `cover.jpg` en la carpeta del álbum, o agrégala a las
canciones con [Mp3tag](https://www.mp3tag.de/) (Windows) o [Kid3](https://kid3.kde.org/)
(Windows, Linux y Mac), y luego presiona **SELECT** en Nagare.

## Cómo se arman los álbumes

Como en Apple Music, las canciones se juntan por la etiqueta **«Álbum»** de cada archivo, no
por el nombre del archivo:

- Las canciones con el mismo álbum salen juntas, con una sola portada.
- Un sencillo con su propia etiqueta de álbum sale aparte, con su portada, aunque comparta
  carpeta con otras canciones.
- Las canciones sin etiqueta de álbum se juntan en un álbum con el nombre de su carpeta (o
  «Canciones sueltas» si están directo en `music`).

La diferencia con Apple Music es que esto se hace **carpeta por carpeta**: si un mismo álbum
está repartido en dos carpetas, aparece dos veces.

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
| SELECT | Volver a leer la música (también regenera las portadas) |
| START | Salir |
| Táctil | Desliza a los lados para hojear álbumes, arriba/abajo para la lista, toca una canción para reproducirla; botones ⏮ ⏯ ⏭ abajo a la derecha |

## Si algo no funciona

- **No se oye nada o sale un aviso del DSP:** falta el firmware de audio, que se extrae una sola
  vez: abre Rosalina con **L + Abajo + SELECT** → *Miscellaneous options* → *Dump DSP
  firmware*, y vuelve a abrir Nagare.
- **Un FLAC se traba o se corta (sobre todo en la Old 3DS):** es de alta resolución (24 bits,
  48 kHz o más). Conviértelo a 16 bits / 44.1 kHz; en la consola suena igual. Cómo hacerlo:
  [FLAC de alta resolución y portadas gigantes](#flac-de-alta-resolución-y-portadas-gigantes).
- **Sale el vinil aunque la canción sí trae portada:** seguramente es una imagen PNG enorme;
  redúcela a unos 1000 px.
- **Una canción sale en otro álbum o sola:** revisa que la etiqueta «Álbum» esté escrita igual
  en todas las canciones del disco.
- **Instalé una versión nueva y no cambió nada:** revisa que en FBI hayas elegido el
  `Nagare3DS.cia` nuevo y no una copia vieja en otra carpeta de la SD.
- Nagare3DS guarda su caché en `sdmc:/3ds/Nagare3DS/`; puedes borrar esa carpeta cuando quieras
  y se vuelve a generar.

---

## Para usuarios avanzados

### Homebrew Launcher (.3dsx)

En vez del `.cia` puedes descargar `Nagare3DS.3dsx` de la misma release, copiarlo a
`sdmc:/3ds/Nagare3DS/Nagare3DS.3dsx` y abrirlo desde el Homebrew Launcher.

### Si venías de ctrflow

Nagare3DS antes se llamaba **ctrflow**. El `.cia` nuevo reemplaza al anterior en el menú HOME (no se duplica) y, al abrirlo por primera
vez, mueve tu caché y tu último álbum de `sdmc:/3ds/ctrflow/` a `sdmc:/3ds/Nagare3DS/`. Después
puedes borrar `sdmc:/3ds/ctrflow/`.

### Detalles técnicos

Nagare3DS es un *fork* de ctrmus: conserva su motor de audio (MP3, FLAC, Opus, Vorbis, WAV,
SID) y reemplaza su interfaz de consola por esta.

- **Cover Flow en 3D real** (citro3d): portada central al frente, las demás en abanico, reflejo
  y animación suave. Con el **3D estereoscópico** la portada central sale de la pantalla y las
  laterales se hunden.
- **Bordes suavizados**: la pantalla de arriba se dibuja con el doble de líneas y el hardware las
  promedia al mostrarla (antialiasing).
- **Portadas**: imagen embebida (ID3 de MP3, FLAC, Ogg Vorbis y Opus) o `cover.jpg` /
  `folder.jpg` / `front.png`; si la carpeta tiene varios álbumes, cada uno usa la imagen de sus
  canciones. Las JPEG gigantes (3000 px o más, normal o progresivo) se leen a 1/8 de su tamaño
  para que quepan en la memoria. Se decodifican en otro hilo (en la New 3DS en el núcleo 2) y se
  guardan como miniaturas en la SD.
- **Etiquetas**: título, artista, álbum, artista del álbum, número de pista y de disco (se
  ordena por disco y pista). Se guardan en caché (`tags.bin`).
- **Audio con margen**: cuatro búferes (alrededor de un segundo de sonido por delante), así una
  lectura lenta de la SD no corta la canción.
- **Coreano**: la fuente del sistema trae kana y kanji, pero el Hangul solo viene en las
  consolas coreanas, así que Nagare3DS lleva su propia fuente (Noto Sans CJK KR, las 11 172
  sílabas). Solo se carga si tu música tiene algo en coreano (unos 3 MB de memoria) y comparte
  la línea base con el resto del texto.
- Reproduce el álbum en orden, recuerda el último álbum y con la tapa cerrada apaga las
  pantallas.

### FLAC de alta resolución y portadas gigantes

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

Para un solo archivo (sirve igual en Windows con [ffmpeg](https://ffmpeg.org/)):

```sh
ffmpeg -i "entrada.flac" -map 0 -af "aresample=osr=44100:osf=s16:dither_method=triangular" -c:a flac -c:v copy "salida.flac"
```

### Compilar

**Sin instalar nada:** haz un *fork* en GitHub. Cada vez que subes cambios, el workflow de
`.github/workflows/3ds.yml` compila con la imagen oficial de devkitPro y deja el `.3dsx`, el
`.cia` y el `.3ds` en el artefacto **Nagare3DS-build** de la pestaña *Actions*.

**En Windows:** instala devkitPro con su
[instalador gráfico](https://github.com/devkitPro/installer/releases/latest), marcando *3DS
Development*. Abre **MSYS** (Inicio → devkitPro → MSYS), instala con `pacman` los paquetes del
paso 2 de abajo (sin `sudo`, y cambiando `tinyxxd` por `vim`, que trae `xxd`) y compila con
`make`.
Para el `.cia` pon además las versiones para Windows de
[makerom](https://github.com/3DSGuy/Project_CTR/releases) y
[bannertool](https://github.com/Epicpkmn11/bannertool/releases) en `C:\devkitPro\tools\bin`.

**En Linux (Arch / EndeavourOS):**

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

La versión se cambia en el `Makefile` (`APP_VERSION`).

### Cómo está organizado el código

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

### Pruebas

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
