/* Proyecta el Cover Flow con las mismas matrices de citro3d que usa la 3DS y
 * escribe las esquinas de cada portada en pixeles de la pantalla superior
 * (400x240, como la ve el usuario). */
#include <stdio.h>
#include <stdlib.h>
#include <c3d/maths.h>
#include "flowlayout.h"

static void project(const C3D_Mtx *P, const C3D_Mtx *M, float x, float y, float *ox, float *oy, float *ow)
{
	C3D_FVec v = FVec4_New(x, y, 0.0f, 1.0f), m, c;
	m = Mtx_MultiplyFVec4(M, v);
	c = Mtx_MultiplyFVec4(P, m);
	/* La pantalla superior está "acostada": el eje X del framebuffer (240)
	 * es el vertical del usuario y el Y (400) el horizontal. */
	float nx = c.x / c.w, ny = c.y / c.w;
	*ox = (1.0f - ny) * 0.5f * 400.0f;
	*oy = (1.0f - nx) * 0.5f * 240.0f;
	*ow = c.w;
}

int main(int argc, char **argv)
{
	float pos = atof(argv[1]);
	int   n = atoi(argv[2]);
	float iod = atof(argv[3]);
	C3D_Mtx P;
	int idx[64], cnt = 0;

	Mtx_PerspStereoTilt(&P, C3D_AngleFromDegrees(FLOW_FOVY_DEG), C3D_AspectRatioTop, 0.1f, 50.0f, iod, FLOW_FOCUS, false);

	for (int i = (int)floorf(pos) - FLOW_VISIBLE; i <= (int)ceilf(pos) + FLOW_VISIBLE; i++)
		if (i >= 0 && i < n) idx[cnt++] = i;
	/* de atrás hacia adelante */
	for (int a = 1; a < cnt; a++)
		for (int b = a; b > 0 && fabsf(idx[b] - pos) > fabsf(idx[b - 1] - pos); b--)
		{ int t = idx[b]; idx[b] = idx[b - 1]; idx[b - 1] = t; }

	static const float q[8][2] = {
		{-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f},
		{-0.5f, -0.5f - FLOW_REFL_GAP - FLOW_REFL_H}, {0.5f, -0.5f - FLOW_REFL_GAP - FLOW_REFL_H},
		{-0.5f, -0.5f - FLOW_REFL_GAP}, {0.5f, -0.5f - FLOW_REFL_GAP} };

	for (int k = 0; k < cnt; k++)
	{
		struct flow_pose p;
		C3D_Mtx M;
		flow_pose_at(idx[k] - pos, &p);
		Mtx_Identity(&M);
		Mtx_Translate(&M, p.x, p.y, p.z, true);
		Mtx_RotateY(&M, p.angle, true);
		printf("%d %.4f", idx[k], p.bright);
		for (int v = 0; v < 8; v++)
		{
			float x, y, w;
			project(&P, &M, q[v][0], q[v][1], &x, &y, &w);
			printf(" %.3f %.3f %.3f", x, y, w);
		}
		printf("\n");
	}
	printf("# refl %f %f %f\n", FLOW_REFL_GAP, FLOW_REFL_H, FLOW_REFL_ALPHA);
	return 0;
}
