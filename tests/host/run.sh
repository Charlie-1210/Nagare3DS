#!/bin/sh
# Pruebas en la PC de meta.c, image.c, library.c, jpeg_dc.c, text.c y de la
# fuente coreana romfs/hangul.bcfnt (con AddressSanitizer).
# Requiere: gcc, python3 con Pillow + numpy + mutagen, ffmpeg, Noto Sans CJK
# (fonts-noto-cjk) y las fuentes de libctru (LIBCTRU_SRC) para text.c.
set -e
cd "$(dirname "$0")"
INC=../../include
SRC=../../source
CF="-std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$INC"
gcc $CF -o test_meta test_meta.c $SRC/meta.c
gcc $CF -o test_library test_library.c $SRC/library.c $SRC/meta.c
gcc $CF -O2 -o test_image test_image.c $SRC/image.c $SRC/jpeg_dc.c $SRC/stb_image_impl.c -lm
gcc $CF -fno-sanitize-recover=undefined -o test_jpeg_dc test_jpeg_dc.c $SRC/jpeg_dc.c
gcc $CF -fno-sanitize-recover=undefined -o test_bcfnt test_bcfnt.c -lm
# text.c con una imitación de citro2d (mock/) y el UTF-8 real de libctru
# (LIBCTRU_SRC = carpeta libctru/ del código fuente de libctru)
UTF=${LIBCTRU_SRC:-/home/claude/dkp/libctru/libctru}/source/util/utf
TEXT_TEST=
if [ -f "$UTF/decode_utf8.c" ]; then
	gcc $CF -fno-sanitize-recover=undefined -Imock -o test_text test_text.c mock_c2d.c \
		$UTF/decode_utf8.c $UTF/encode_utf8.c -lm
	TEXT_TEST=1
fi
python3 make_testdata.py /tmp/nagare_test
python3 check_meta.py /tmp/nagare_test
python3 fuzz_meta.py
rm -f /tmp/nagare_tags.bin
./test_library /tmp/nagare_test/music /tmp/nagare_tags.bin
python3 check_meta.py /tmp/nagare_test > /dev/null   # vuelve a dejar las imágenes de referencia
python3 check_image.py
python3 check_jpeg_dc.py
python3 check_bcfnt.py
if [ -n "$TEXT_TEST" ]; then
	python3 check_text.py
else
	echo "(no encontré el código de libctru: se omite la prueba de text.c; usa LIBCTRU_SRC=...)"
fi
