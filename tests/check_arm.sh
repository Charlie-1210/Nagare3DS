#!/bin/sh
# Compila las fuentes para ARM11 (como devkitARM) contra los headers reales de
# libctru/citro3d/citro2d, con -Werror. No enlaza: solo verifica tipos/APIs.
D=${DKP_SRC:-/home/claude/dkp}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
FLAGS="-isystem $D/shim -march=armv6k -mfpu=vfp -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations \
 -ffast-math -D__3DS__ -DPATH_MAX=1024 -std=gnu11 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
 -isystem $D/shim -I$D/libctru/libctru/include -I$D/citro3d/include -I$D/citro2d/include -I$ROOT/include"
fail=0
for f in "$@"; do
	if arm-none-eabi-gcc $FLAGS -c -o /tmp/check_$(basename "$f").o "$ROOT/source/$f"; then
		echo "OK   $f ($(arm-none-eabi-size /tmp/check_$(basename "$f").o | awk 'NR==2{print $1+$2+$3}') bytes)"
	else
		echo "FALLA $f"; fail=1
	fi
done
# Comprobaciones que solo compilan (p. ej. posiciones de los structs de fuentes)
for f in "$ROOT"/tests/arm/*.c; do
	if arm-none-eabi-gcc $FLAGS -c -o /tmp/check_$(basename "$f").o "$f"; then
		echo "OK   tests/arm/$(basename "$f")"
	else
		echo "FALLA tests/arm/$(basename "$f")"; fail=1
	fi
done
exit $fail
