/* Nagare3DS - imitación de <3ds/util/utf.h>: las funciones son las reales
 * de libctru (decode_utf8.c y encode_utf8.c se compilan con la prueba). */
#ifndef MOCK_3DS_UTF_H
#define MOCK_3DS_UTF_H
#include <3ds/types.h>

ssize_t decode_utf8(uint32_t *out, const uint8_t *in);
ssize_t encode_utf8(uint8_t *out, uint32_t in);
#endif
