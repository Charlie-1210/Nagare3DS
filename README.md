# ctrflow — Cover Flow para la Nintendo 3DS

Reproductor de música para la 3DS con la interfaz **Cover Flow** de los iPhone/iPod de antes:
las portadas de tus álbumes en 3D, con reflejo, que pasas con la cruceta, el Circle Pad o el
dedo. Es un *fork* de [ctrmus](https://github.com/deltabeard/ctrmus) de Deltabeard: se conserva
su motor de audio (MP3, FLAC, Opus, Vorbis, WAV, SID) y se reemplazó la interfaz de consola.

![Maqueta de las dos pantallas](meta/maqueta.png)

*(La imagen es una maqueta generada en la PC con la misma geometría y medidas que usa el
programa; en la consola la letra es la fuente del sistema.)*

## Qué tiene

- **Cover Flow en 3D real** (citro3d): portada central al frente, las demás en abanico, reflejo
  y animación suave. Usa el **3D estereoscópico**: con el slider arriba la portada central sale
  de la pantalla y las laterales se hunden.
- **Portadas automáticas**: toma la imagen embebida (ID3 de MP3, FLAC, Ogg Vorbis y Opus) o un
  `cover.jpg` / `folder.jpg` / `front.png` de la carpeta. Si no hay, dibuja un vinil de color.
- **Rápido**: las portadas se decodifican en otro hilo (en la New 3DS en el núcleo 2) y se
  guardan como miniaturas en la SD; las etiquetas también se guardan en caché.
- **Pantalla de abajo**: lista de canciones del álbum, lo que suena, barra de progreso y
  botones táctiles. Títulos en japonés se ven bien (fuente del sistema).
- Reproduce el álbum en orden y pasa sola a la siguiente canción.
- **Con la tapa cerrada** sigue sonando (audífonos) y apaga las pantallas.
- Recuerda el último álbum que tenías seleccionado.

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
| SELECT | Volver a escanear la música |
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
```

Un álbum = una carpeta + la etiqueta "álbum". Si en una carpeta hay canciones de varios álbumes,
se separan solas. Si no hay etiquetas, el álbum se llama como la carpeta y el artista como la
carpeta de arriba.

## Instalar en la 3DS

Necesitas custom firmware (Luma3DS) y el Homebrew Launcher.

1. Copia `ctrflow.3dsx` a `sdmc:/3ds/ctrflow/ctrflow.3dsx`.
2. **Una sola vez:** vuelca el firmware del DSP (sin esto no hay sonido en ningún homebrew):
   abre Rosalina con **L + Abajo + SELECT** → *Miscellaneous options* → *Dump DSP firmware*.
3. Abre ctrflow desde el Homebrew Launcher. La primera vez tarda un poco en leer las etiquetas.

ctrflow guarda sus cosas en `sdmc:/3ds/ctrflow/` (`tags.bin`, `covers/`, `state.txt`). Puedes
borrar esa carpeta cuando quieras; se vuelve a generar.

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

4. Compila solo el `.3dsx` (no necesita makerom ni bannertool):

   ```sh
   make 3dsx
   ```

   Queda en `output/3ds-arm/3ds/ctrflow/ctrflow.3dsx`. Con `make` a secas también se generan
   `.cia` y `.3ds`, pero para eso necesitas `makerom` y `bannertool`.

**Sin instalar nada:** si subes el proyecto a GitHub, el workflow de `.github/workflows/3ds.yml`
lo compila con la imagen oficial de devkitPro y deja el `.3dsx`, `.cia` y `.3ds` como artefacto.

## Cómo está organizado el código

| Archivo | Qué hace |
|---|---|
| `source/main.c` | Arranque, ciclo principal, controles, cola de reproducción |
| `source/coverflow.c` + `coverflow.v.pica` | Dibujo del carrusel en 3D (citro3d + shader de vértices) |
| `include/flowlayout.h` | **La geometría del Cover Flow**: ángulos, separación, reflejo, intensidad del 3D |
| `source/covers.c` | Texturas de portadas: hilo cargador, caché en SD, subida a la GPU |
| `source/image.c` | Decodifica JPEG/PNG (stb_image), recorta, reduce, mipmaps, formato de la GPU |
| `source/meta.c` | Lee etiquetas y portadas embebidas (ID3v2/v1, FLAC, Vorbis, Opus) |
| `source/library.c` | Escanea `/music`, arma álbumes, ordena, caché de etiquetas |
| `source/ui.c` | Textos, pantalla de abajo, botones táctiles (citro2d) |
| `source/player.c` | Control del hilo de reproducción de ctrmus |
| `source/playback.c` y decodificadores | Motor de audio original de ctrmus (con pequeños arreglos) |

¿Quieres cambiar el look? Mueve los números de `include/flowlayout.h` (`FLOW_ANGLE_DEG`,
`FLOW_STEP`, `FLOW_REFL_ALPHA`, `FLOW_IOD_MAX`...).

### Arreglos hechos al motor de ctrmus

- El código de error ya no se sobrescribe con "terminó", así ctrflow puede avisarte si falta el
  firmware del DSP o si un archivo no se puede reproducir.
- Se vacía la caché del CPU **antes** de entregarle cada búfer al DSP.
- Se corrigió el conteo de muestras del segundo búfer (el tiempo transcurrido salía mal).
- El hilo de audio revisa cada 1 ms en vez de cada 0.1 ms (menos carga para la interfaz).

## Pruebas

En `tests/` hay pruebas que corren en la PC (no necesitan la consola):

- `tests/host/`: genera una biblioteca de prueba (MP3 v2.2/2.3/2.4, FLAC, Ogg, Opus, con
  japonés, emoji, desincronización ID3 e imágenes de varios tamaños) y verifica el lector de
  etiquetas, el escaneo y que la textura se muestree derecha **igual que el rasterizador del
  emulador Azahar**. Incluye fuzzing del lector con archivos dañados.
- `tests/preview/`: proyecta el carrusel con la matemática real de citro3d y dibuja una vista
  previa de la pantalla superior.
- `tests/check_arm.sh`: compila todo para ARM11 contra los headers de libctru/citro2d/citro3d
  (para revisar sin devkitPro; con devkitPro instalado basta con `make 3dsx`).

Para correr las pruebas de la PC: `tests/host/run.sh` (necesita gcc, python3 con Pillow,
numpy y mutagen, y ffmpeg).

## Créditos y licencia

- [ctrmus](https://github.com/deltabeard/ctrmus) © 2016 Mahyar Koshkouei (Deltabeard) — GPLv3.
  El README original está en `README.ctrmus.md`.
- [stb_image](https://github.com/nothings/stb) de Sean Barrett — dominio público / MIT.
- [dr_libs](https://github.com/mackron/dr_libs) de David Reid — dominio público / MIT-0.
- libctru, citro3d y citro2d de devkitPro.

ctrflow se distribuye bajo la misma licencia **GPLv3** (ver `LICENSE`).
