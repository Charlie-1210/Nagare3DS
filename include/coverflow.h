/**
 * Nagare3DS - render del Cover Flow en la pantalla superior (citro3d).
 */
#ifndef NAGARE_COVERFLOW_H
#define NAGARE_COVERFLOW_H

#include <stdbool.h>

bool coverflow_init(void);
void coverflow_exit(void);

/**
 * Dibuja el carrusel sobre el destino actual (llamar después de
 * C2D_Flush(); al terminar hay que llamar C2D_Prepare() antes de volver a
 * dibujar con citro2d).
 *
 * \param pos  posición continua (0 = primer álbum; 2.5 = entre el 3 y el 4)
 * \param n    número de álbumes
 * \param iod  separación ocular con signo (negativa = ojo izquierdo)
 */
void coverflow_draw(float pos, int n, float iod);

#endif
