/**
 * Nagare3DS - caché de portadas en la GPU.
 *
 * Hay un número fijo de "ranuras" de textura. Cada cuadro se asignan a los
 * álbumes cercanos al centro del Cover Flow y un hilo en segundo plano las
 * llena (de la caché en la SD o decodificando la imagen). Así el carrusel
 * nunca se traba aunque una portada tarde en decodificarse.
 */
#ifndef NAGARE_COVERS_H
#define NAGARE_COVERS_H

#include <stdbool.h>
#include <citro3d.h>

#include "library.h"

/** cache_dir: carpeta donde se guardan las miniaturas (se crea si falta). */
bool covers_init(const struct library *lib, const char *cache_dir);
void covers_exit(void);

/**
 * Llamar una vez por cuadro, justo DESPUÉS de C3D_FrameBegin (en ese momento
 * la GPU ya terminó el cuadro anterior y es seguro reescribir texturas).
 */
void covers_update(int center);

/** Textura del álbum o NULL si todavía no está lista. fade va de 0 a 1. */
C3D_Tex *covers_get(int album, float *fade);

/** Textura gris para portadas que aún están cargando. */
C3D_Tex *covers_blank(void);

/** Borra las miniaturas guardadas (llamar sin covers_init activo). */
void covers_clear_disk_cache(const char *cache_dir);

#endif
