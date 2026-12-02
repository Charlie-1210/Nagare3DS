/**
 * Nagare3DS - texto con citro2d: la fuente del sistema y, para el coreano,
 * romfs:/hangul.bcfnt (la del sistema solo trae Hangul en las consolas
 * coreanas). Una línea con coreano se dibuja en tramos, uno por fuente.
 */
#ifndef NAGARE_TEXT_H
#define NAGARE_TEXT_H

#include <stdbool.h>
#include <3ds/types.h>

/** Crea el búfer de glifos (con él se carga la fuente del sistema). */
bool  text_init(void);
void  text_exit(void);

/** Al inicio de cada cuadro: libera los glifos del cuadro anterior. */
void  text_frame_begin(void);

/**
 * Dibuja una línea (y = parte de arriba). Si no cabe en maxw (> 0) la corta
 * con "…". align: 0 = izquierda, 1 = centro, 2 = derecha (x es ese borde o
 * el centro). Devuelve el ancho ocupado.
 */
float text_line(float x, float y, float size, u32 color, int align, float maxw, const char *s);

/** Párrafo con salto de línea automático. Solo fuente del sistema: es para
 * los mensajes de la propia app. */
void  text_wrapped(float x, float y, float size, u32 color, float width, const char *s);

/**
 * Si s lleva coreano, carga ya la fuente de Hangul. Devuelve true cuando ya
 * no hace falta revisar más textos (se cargó, falló o la consola ya trae
 * Hangul en su fuente).
 */
bool  text_preload(const char *s);

#endif
