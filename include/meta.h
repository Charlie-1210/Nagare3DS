/**
 * ctrflow - lector de metadatos y portadas embebidas.
 *
 * Soporta:
 *  - MP3 (ID3v2.2 / 2.3 / 2.4 y ID3v1 como respaldo)
 *  - FLAC (VORBIS_COMMENT y bloques PICTURE)
 *  - Ogg Vorbis y Ogg Opus (comentarios + METADATA_BLOCK_PICTURE en base64)
 *
 * No depende de la 3DS: solo usa stdio, así que se puede probar en la PC.
 */
#ifndef CTRFLOW_META_H
#define CTRFLOW_META_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define META_STR_MAX 128

enum meta_flags
{
	META_TAGS    = 1 << 0, /* título, artista, álbum, pista... */
	META_PICTURE = 1 << 1  /* portada embebida (puede pesar varios MB) */
};

struct meta
{
	char title[META_STR_MAX];
	char artist[META_STR_MAX];
	char album[META_STR_MAX];
	char album_artist[META_STR_MAX];
	int  track; /* 0 = desconocido */
	int  disc;  /* 0 = desconocido */

	/* Solo se llena con META_PICTURE. Liberar con meta_free(). */
	uint8_t *pic;
	size_t   pic_len;
	int      pic_type; /* 3 = portada frontal, según ID3/FLAC */
};

/**
 * Lee los metadatos de un archivo de audio.
 * \return 0 si se pudo abrir el archivo (aunque no tenga etiquetas), -1 si no.
 */
int meta_read(const char *path, struct meta *m, int flags);

/** Libera la imagen embebida (si hay). */
void meta_free(struct meta *m);

/** Decodifica base64 (ignora espacios). Devuelve los bytes escritos en out. */
size_t meta_base64_decode(const char *in, size_t len, uint8_t *out);

/**
 * fread en pedazos de 64 KiB. Una portada de varios MB leída de un jalón
 * ocupa la SD por mucho tiempo; en pedazos, el audio puede leer entre uno y
 * otro y no se corta. Devuelve los bytes leídos.
 */
size_t meta_fread(void *dst, size_t n, FILE *f);

#endif
