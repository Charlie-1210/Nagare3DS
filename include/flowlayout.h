/**
 * Nagare3DS - geometría del Cover Flow.
 *
 * Todo en unidades del mundo: cada portada mide 1x1, la cámara está en el
 * origen mirando hacia -Z. Es solo matemática (sin la 3DS) para poder usar
 * exactamente lo mismo en la vista previa de la PC.
 *
 * Si quieres cambiar el "look", estos son los números a mover.
 */
#ifndef NAGARE_FLOWLAYOUT_H
#define NAGARE_FLOWLAYOUT_H

#include <math.h>

#define FLOW_FOVY_DEG     40.0f  /* campo de visión vertical */
#define FLOW_ANGLE_DEG    68.0f  /* giro de las portadas laterales */
#define FLOW_Z_CENTER    -2.65f  /* profundidad de la portada central */
#define FLOW_Z_SIDE      -3.45f  /* profundidad de las laterales */
#define FLOW_GAP          0.95f  /* distancia del centro a la 1a lateral */
#define FLOW_STEP         0.20f  /* separación entre laterales */
#define FLOW_Y            0.225f  /* altura de las portadas (deja lugar al texto) */
#define FLOW_VISIBLE      7      /* portadas visibles a cada lado */

#define FLOW_REFL_GAP     0.012f /* espacio entre portada y reflejo */
#define FLOW_REFL_H       0.50f  /* alto del reflejo (fracción de la portada) */
#define FLOW_REFL_ALPHA   0.30f  /* opacidad del reflejo junto a la portada */

/* 3D estereoscópico: separación entre ojos con el slider al máximo y
 * distancia del plano de la pantalla (lo que está ahí no "sale" ni "entra"). */
#define FLOW_IOD_MAX      0.45f
#define FLOW_FOCUS        4.70f

struct flow_pose
{
	float x, y, z;
	float angle;  /* radianes, giro sobre Y */
	float bright; /* 0..1 */
};

/* d = índice de la portada - posición actual (puede ser fraccionario) */
static inline void flow_pose_at(float d, struct flow_pose *p)
{
	float t = d < -1.0f ? -1.0f : (d > 1.0f ? 1.0f : d);
	float a = fabsf(d);
	float far = a > 1.0f ? a - 1.0f : 0.0f;

	/* Las laterales "miran" hacia el centro: borde exterior hacia la
	 * cámara (en el lado derecho el ángulo es negativo). */
	p->angle = -t * FLOW_ANGLE_DEG * (3.14159265f / 180.0f);

	if (a <= 1.0f)
		p->x = t * FLOW_GAP;
	else
		p->x = (d > 0 ? 1.0f : -1.0f) * (FLOW_GAP + far * FLOW_STEP);

	p->y = FLOW_Y;
	p->z = FLOW_Z_CENTER + fabsf(t) * (FLOW_Z_SIDE - FLOW_Z_CENTER);

	p->bright = 1.0f - 0.25f * fabsf(t) - 0.05f * far;
	if (p->bright < 0.40f)
		p->bright = 0.40f;
}

#endif
