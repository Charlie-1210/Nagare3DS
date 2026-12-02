#!/usr/bin/env bash
# Prepara tu música para la 3DS, copiándola a otra carpeta:
#  - Los FLAC de alta resolución (más de 16 bits o más de 48 kHz) se convierten
#    a 16 bits / 44.1 kHz, que la Old 3DS decodifica sin trabarse.
#  - Las portadas de más de 1000 px (cover.jpg de la carpeta o la que viene
#    dentro de un FLAC) se reducen: la 3DS no tiene memoria para abrir una
#    imagen de 3000 px y en su lugar mostraría el disco de vinil.
#  - Se conservan las etiquetas. Todo lo demás se copia tal cual y la carpeta
#    de origen no se modifica.
#
# Uso:   tools/convertir_flac.sh CARPETA_ORIGEN CARPETA_DESTINO
# Ej.:   tools/convertir_flac.sh ~/Música ~/Música-3DS
# Luego copia el contenido de CARPETA_DESTINO a /music en la SD.
#
# Requiere ffmpeg (Arch/EndeavourOS: sudo pacman -S ffmpeg;
# Debian/Ubuntu: sudo apt install ffmpeg; macOS: brew install ffmpeg).
set -euo pipefail

MAX_PX=1000
ESCALA="scale=w=$MAX_PX:h=$MAX_PX:force_original_aspect_ratio=decrease:force_divisible_by=2"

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

# Lado mayor de la primera imagen (o portada embebida) del archivo; 0 si no hay.
lado_mayor() {
	local wh w h
	wh=$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height \
		-of csv=p=0:s=x "$1" 2> /dev/null | head -n 1 || true)
	w=${wh%x*}
	h=${wh#*x}
	[[ $w =~ ^[0-9]+$ ]] || w=0
	[[ $h =~ ^[0-9]+$ ]] || h=0
	if [ "$w" -gt "$h" ]; then echo "$w"; else echo "$h"; fi
}

convertidos=0
portadas=0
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

			audio=0
			pic=0
			if [ "$bits" -gt 16 ] || [ "$rate" -gt 48000 ]; then audio=1; fi
			if [ "$(lado_mayor "$f")" -gt "$MAX_PX" ]; then pic=1; fi

			if [ $audio = 1 ] || [ $pic = 1 ]; then
				args=(-map 0)
				if [ $audio = 1 ]; then
					# aresample hace en un paso el cambio a 44.1 kHz y a 16 bits,
					# con dither para que no se pierda detalle al quitar bits.
					args+=(-af "aresample=osr=44100:osf=s16:dither_method=triangular" -c:a flac)
				else
					args+=(-c:a copy)
				fi
				if [ $pic = 1 ]; then
					args+=(-c:v mjpeg -q:v 2 -vf "$ESCALA" -disposition:v attached_pic)
				else
					args+=(-c:v copy)
				fi

				if ffmpeg -nostdin -v error -y -i "$f" "${args[@]}" "$out"; then
					que=""
					[ $audio = 1 ] && que="${bits} bits, ${rate} Hz -> 16 bits, 44100 Hz"
					[ $pic = 1 ] && que="${que:+$que; }portada reducida a ${MAX_PX} px"
					echo "convertido: $rel ($que)"
					convertidos=$((convertidos + 1))
				else
					echo "NO se pudo convertir: $rel (se copia el original)" >&2
					cp -p "$f" "$out"
					fallas=$((fallas + 1))
				fi
				continue
			fi
			;;

		*.jpg|*.jpeg|*.png)
			if [ "$(lado_mayor "$f")" -gt "$MAX_PX" ]; then
				calidad=()
				case "$f" in *.png) ;; *) calidad=(-q:v 2) ;; esac
				if ffmpeg -nostdin -v error -y -i "$f" -vf "$ESCALA" "${calidad[@]}" "$out"; then
					echo "portada reducida: $rel"
					portadas=$((portadas + 1))
				else
					echo "NO se pudo reducir: $rel (se copia la original)" >&2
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
echo "Listo: $convertidos FLAC convertidos, $portadas portadas reducidas, $copiados copiados sin cambios, $fallas con error."
echo "Ahora copia el contenido de $dst a la carpeta /music de tu SD."
