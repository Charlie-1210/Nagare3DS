#!/usr/bin/env bash
# Prepara tu música para la 3DS: convierte los FLAC de alta resolución
# (más de 16 bits o más de 48 kHz) a 16 bits / 44.1 kHz, que la Old 3DS
# decodifica sin trabarse. Conserva las etiquetas y la portada. Todo lo
# demás (MP3, imágenes, FLAC normales...) se copia tal cual. La carpeta de
# origen no se modifica.
#
# Uso:   tools/convertir_flac.sh CARPETA_ORIGEN CARPETA_DESTINO
# Ej.:   tools/convertir_flac.sh ~/Música ~/Música-3DS
# Luego copia el contenido de CARPETA_DESTINO a /music en la SD.
#
# Requiere ffmpeg (Arch/EndeavourOS: sudo pacman -S ffmpeg;
# Debian/Ubuntu: sudo apt install ffmpeg; macOS: brew install ffmpeg).
set -euo pipefail

if [ $# -ne 2 ]; then
	echo "Uso: $0 CARPETA_ORIGEN CARPETA_DESTINO" >&2
	exit 1
fi

for cmd in ffmpeg ffprobe; do
	if ! command -v "$cmd" > /dev/null; then
		echo "Falta $cmd. Instálalo (p. ej. sudo pacman -S ffmpeg) y vuelve a intentar." >&2
		exit 1
	fi
done

if [ ! -d "$1" ]; then
	echo "No existe la carpeta: $1" >&2
	exit 1
fi

src=$(cd "$1" && pwd -P)
mkdir -p "$2"
dst=$(cd "$2" && pwd -P)

case "$dst/" in
	"$src"/*)
		rmdir "$dst" 2> /dev/null || true
		echo "La carpeta de destino no puede estar dentro de la de origen." >&2
		exit 1
		;;
esac

# Sin distinguir mayúsculas (.flac, .FLAC...). También sirve en el bash 3 de macOS.
shopt -s nocasematch

convertidos=0
copiados=0
fallas=0

while IFS= read -r -d '' f; do
	rel=${f#"$src"/}
	out="$dst/$rel"
	mkdir -p "$(dirname "$out")"

	case "$f" in
		*.flac)
			info=$(ffprobe -v error -select_streams a:0 \
				-show_entries stream=sample_rate,bits_per_raw_sample,sample_fmt \
				-of default=noprint_wrappers=1 "$f" || true)
			rate=$(sed -n 's/^sample_rate=//p' <<< "$info")
			bits=$(sed -n 's/^bits_per_raw_sample=//p' <<< "$info")
			fmt=$(sed -n 's/^sample_fmt=//p' <<< "$info")

			[[ $rate =~ ^[0-9]+$ ]] || rate=44100
			if ! [[ $bits =~ ^[0-9]+$ ]]; then
				case "$fmt" in
					s16*|u8*) bits=16 ;;
					*)        bits=24 ;;
				esac
			fi

			if [ "$bits" -gt 16 ] || [ "$rate" -gt 48000 ]; then
				# aresample hace en un paso el cambio a 44.1 kHz y a 16 bits,
				# con dither para que no se pierda detalle al quitar bits.
				if ffmpeg -nostdin -v error -y -i "$f" -map 0 \
					-af "aresample=osr=44100:osf=s16:dither_method=triangular" \
					-c:a flac -c:v copy "$out"; then
					echo "convertido: $rel (${bits} bits, ${rate} Hz -> 16 bits, 44100 Hz)"
					convertidos=$((convertidos + 1))
				else
					echo "NO se pudo convertir: $rel (se copia el original)" >&2
					cp -p "$f" "$out"
					fallas=$((fallas + 1))
				fi
				continue
			fi
			;;
	esac

	cp -p "$f" "$out"
	copiados=$((copiados + 1))
done < <(find "$src" -type f ! -name '.*' -print0)

echo
echo "Listo: $convertidos convertidos, $copiados copiados sin cambios, $fallas con error."
echo "Ahora copia el contenido de $dst a la carpeta /music de tu SD."
