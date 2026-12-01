/**
 * Nagare3DS - render del Cover Flow (ver coverflow.h y flowlayout.h).
 */
#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "coverflow.h"
#include "covers.h"
#include "flowlayout.h"

/* Generados por el sistema de compilación a partir de coverflow.v.pica
 * (los declaramos aquí para no depender del orden de compilación). */
extern const u8  coverflow_shbin[];
extern const u32 coverflow_shbin_len;

struct vertex
{
	float pos[3];
	float tc[2];
	float clr[4];
};

/* Portada (4 vértices) + reflejo (4 vértices), en tiras de triángulos.
 * La GPU guarda las texturas "de cabeza": v = 1 es la parte de arriba. */
static const struct vertex k_quad[8] = {
	{ { -0.5f, -0.5f, 0.0f }, { 0.0f, 0.0f }, { 1, 1, 1, 1 } },
	{ {  0.5f, -0.5f, 0.0f }, { 1.0f, 0.0f }, { 1, 1, 1, 1 } },
	{ { -0.5f,  0.5f, 0.0f }, { 0.0f, 1.0f }, { 1, 1, 1, 1 } },
	{ {  0.5f,  0.5f, 0.0f }, { 1.0f, 1.0f }, { 1, 1, 1, 1 } },

	/* Reflejo: la parte baja de la portada, volteada y desvaneciéndose */
	{ { -0.5f, -0.5f - FLOW_REFL_GAP - FLOW_REFL_H, 0.0f }, { 0.0f, FLOW_REFL_H }, { 1, 1, 1, 0 } },
	{ {  0.5f, -0.5f - FLOW_REFL_GAP - FLOW_REFL_H, 0.0f }, { 1.0f, FLOW_REFL_H }, { 1, 1, 1, 0 } },
	{ { -0.5f, -0.5f - FLOW_REFL_GAP, 0.0f }, { 0.0f, 0.0f }, { 1, 1, 1, FLOW_REFL_ALPHA } },
	{ {  0.5f, -0.5f - FLOW_REFL_GAP, 0.0f }, { 1.0f, 0.0f }, { 1, 1, 1, FLOW_REFL_ALPHA } },
};

static u32            *s_shader_copy;
static DVLB_s         *s_dvlb;
static shaderProgram_s s_prog;
static bool            s_prog_ok;
static int             s_uProj, s_uMv, s_uTint;
static C3D_AttrInfo    s_attr;
static C3D_BufInfo     s_buf;
static struct vertex  *s_vbo;

bool coverflow_init(void)
{
	/* Copia alineada del binario del shader (DVLB_ParseFile lee palabras
	 * de 32 bits y guarda punteros al búfer, así que debe vivir siempre). */
	s_shader_copy = malloc(coverflow_shbin_len);
	if (s_shader_copy == NULL)
		return false;

	memcpy(s_shader_copy, coverflow_shbin, coverflow_shbin_len);
	s_dvlb = DVLB_ParseFile(s_shader_copy, coverflow_shbin_len);
	if (s_dvlb == NULL)
		return false;

	shaderProgramInit(&s_prog);
	shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]);
	s_prog_ok = true;

	s_uProj = shaderInstanceGetUniformLocation(s_prog.vertexShader, "projection");
	s_uMv = shaderInstanceGetUniformLocation(s_prog.vertexShader, "modelView");
	s_uTint = shaderInstanceGetUniformLocation(s_prog.vertexShader, "tint");

	AttrInfo_Init(&s_attr);
	AttrInfo_AddLoader(&s_attr, 0, GPU_FLOAT, 3); /* v0 = posición */
	AttrInfo_AddLoader(&s_attr, 1, GPU_FLOAT, 2); /* v1 = textura */
	AttrInfo_AddLoader(&s_attr, 2, GPU_FLOAT, 4); /* v2 = color */

	s_vbo = linearAlloc(sizeof(k_quad));
	if (s_vbo == NULL)
		return false;

	memcpy(s_vbo, k_quad, sizeof(k_quad));
	GSPGPU_FlushDataCache(s_vbo, sizeof(k_quad));

	BufInfo_Init(&s_buf);
	BufInfo_Add(&s_buf, s_vbo, sizeof(struct vertex), 3, 0x210);
	return true;
}

void coverflow_exit(void)
{
	if (s_prog_ok)
		shaderProgramFree(&s_prog);
	if (s_dvlb != NULL)
		DVLB_Free(s_dvlb);
	if (s_vbo != NULL)
		linearFree(s_vbo);
	free(s_shader_copy);

	s_prog_ok = false;
	s_dvlb = NULL;
	s_vbo = NULL;
	s_shader_copy = NULL;
}

/* citro2d deja su propio estado en la GPU: hay que reponer el nuestro. */
static void bind_state(void)
{
	C3D_TexEnv *env;

	C3D_BindProgram(&s_prog);
	C3D_SetAttrInfo(&s_attr);
	C3D_SetBufInfo(&s_buf);

	/* color = textura * color del vértice (incluye el alfa del reflejo) */
	env = C3D_GetTexEnv(0);
	C3D_TexEnvInit(env);
	C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
	C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);

	for (int i = 1; i < 6; i++)
		C3D_TexEnvInit(C3D_GetTexEnv(i));

	/* Sin prueba de profundidad: dibujamos de atrás hacia adelante. */
	C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
	C3D_CullFace(GPU_CULL_NONE);
	C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
			GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
			GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

void coverflow_draw(float pos, int n, float iod)
{
	C3D_Mtx proj;
	int     idx[2 * FLOW_VISIBLE + 4];
	int     cnt = 0;
	int     first, last;

	if (!s_prog_ok || n <= 0)
		return;

	bind_state();

	Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(FLOW_FOVY_DEG), C3D_AspectRatioTop,
			0.1f, 50.0f, iod, FLOW_FOCUS, false);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_uProj, &proj);

	first = (int)floorf(pos) - FLOW_VISIBLE;
	last = (int)ceilf(pos) + FLOW_VISIBLE;
	if (first < 0)
		first = 0;
	if (last > n - 1)
		last = n - 1;

	for (int i = first; i <= last && cnt < (int)(sizeof(idx) / sizeof(idx[0])); i++)
		idx[cnt++] = i;

	/* De la más lejana a la central (las de enfrente tapan a las de atrás) */
	for (int a = 1; a < cnt; a++)
	{
		for (int b = a; b > 0 && fabsf(idx[b] - pos) > fabsf(idx[b - 1] - pos); b--)
		{
			int t = idx[b];
			idx[b] = idx[b - 1];
			idx[b - 1] = t;
		}
	}

	for (int k = 0; k < cnt; k++)
	{
		struct flow_pose p;
		C3D_Mtx          mv;
		C3D_Tex         *tex;
		float            fade = 1.0f;
		float            b;

		flow_pose_at((float)idx[k] - pos, &p);

		tex = covers_get(idx[k], &fade);
		if (tex == NULL)
		{
			tex = covers_blank();
			fade = 1.0f;
			if (tex == NULL)
				continue;
		}

		Mtx_Identity(&mv);
		Mtx_Translate(&mv, p.x, p.y, p.z, true);
		Mtx_RotateY(&mv, p.angle, true);
		C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_uMv, &mv);

		/* Al terminar de cargar, la portada "aparece" desde oscuro. */
		b = p.bright * (0.35f + 0.65f * fade);
		C3D_FVUnifSet(GPU_VERTEX_SHADER, s_uTint, b, b, b, 1.0f);

		C3D_TexBind(0, tex);
		C3D_DrawArrays(GPU_TRIANGLE_STRIP, 0, 4);
		C3D_DrawArrays(GPU_TRIANGLE_STRIP, 4, 4);
	}
}
