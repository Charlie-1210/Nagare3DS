#!/bin/sh
# Pruebas en la PC de meta.c, image.c y library.c (con AddressSanitizer).
# Requiere: gcc, python3 con Pillow + numpy + mutagen, y ffmpeg.
set -e
cd "$(dirname "$0")"
INC=../../include
SRC=../../source
CF="-std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$INC"
gcc $CF -o test_meta test_meta.c $SRC/meta.c
gcc $CF -o test_library test_library.c $SRC/library.c $SRC/meta.c
gcc $CF -O2 -o test_image test_image.c $SRC/image.c $SRC/jpeg_dc.c $SRC/stb_image_impl.c -lm
gcc $CF -fno-sanitize-recover=undefined -o test_jpeg_dc test_jpeg_dc.c $SRC/jpeg_dc.c
python3 make_testdata.py /tmp/nagare_test
python3 check_meta.py /tmp/nagare_test
python3 fuzz_meta.py
rm -f /tmp/nagare_tags.bin
./test_library /tmp/nagare_test/music /tmp/nagare_tags.bin
python3 check_meta.py /tmp/nagare_test > /dev/null   # vuelve a dejar las imágenes de referencia
python3 check_image.py
python3 check_jpeg_dc.py
