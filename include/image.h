/**
 * Nagare3DS - procesamiento de portadas.
 *
 * Decodifica JPEG/PNG (stb_image), recorta al centro en cuadrado, reduce a
 * COVER_SIZE x COVER_SIZE, genera mipmaps y los acomoda en el formato
 * "tileado" (Morton 8x8) que usa la GPU PICA200 de la 3DS.
 *
 * No depende de la 3DS: se puede probar en la PC.
 */
#ifndef NAGARE_IMAGE_H
#define NAGARE_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#define COVER_SIZE   128
#define COVER_LEVELS 5 /* 128, 64, 32, 16, 8 (mínimo de la GPU: 8x8) */

/* Bytes de una imagen RGBA de COVER_SIZE x COVER_SIZE. */
#define COVER_RGBA_BYTES ((size_t)COVER_SIZE * COVER_SIZE * 4)

/**
 * Decodifica una imagen en memoria y la deja en out_rgba (RGBA8, fila 0 =
 * arriba). Devuelve 0 si salió bien.
 */
int image_cover_from_memory(const uint8_t *data, size_t len, uint8_t *out_rgba);

/** Portada genérica (degradado + disco de vinil) con color según 'seed'. */
void image_placeholder(uint32_t seed, uint8_t *out_rgba);

/** Bytes que ocupa la textura con todos sus mipmaps (formato RGBA8). */
size_t image_tex_bytes(void);

/**
 * Genera los mipmaps y escribe la textura en formato de la GPU.
 * 'rgba' se usa como espacio de trabajo y queda modificado.
 * 'out' debe medir image_tex_bytes().
 */
void image_to_gpu(uint8_t *rgba, uint8_t *out);

/** Offset (en texeles) de (x, y) dentro de una textura tileada de ancho w.
 *  y = fila en memoria (la 0 es la que la GPU muestrea con v = 1).
 *  Expuesto para pruebas. */
uint32_t image_tile_offset(uint32_t x, uint32_t y, uint32_t w);

#endif
