/**
 * Nagare3DS - procesamiento de portadas (ver image.h).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "image.h"
#include "jpeg_dc.h"
#include "stb_image.h"

/* Portadas enormes: decodificarlas completas no cabe en la memoria de la 3DS
 * (una de 3000x3000 pide 40-50 MB y a la app le quedan unos 30). Un JPEG así
 * se lee a 1/8 con jpeg_dc.c: cada bloque de 8x8 se vuelve un píxel, que de
 * sobra alcanza para 128 px. El progresivo, completo, pide todavía más
 * memoria; por eso su límite es menor. */
#define BIG_PIXELS      2500000u /* ~1580 x 1580 */
#define BIG_PIXELS_PROG 1200000u /* ~1095 x 1095 */
#define DC_MIN_SIDE     1024     /* a 1/8 deben quedar al menos 128 px */

/* ------------------------------------------------------------------------ */
/* Remuestreo por área (calidad decente al reducir mucho)                   */
/* ------------------------------------------------------------------------ */

#define WBITS 14

struct axis
{
	int       k;     /* máximo de contribuciones por muestra */
	int      *start; /* primera muestra de origen */
	int      *count;
	uint16_t *w;     /* dst * k pesos que suman 1 << WBITS */
};

static void axis_free(struct axis *ax)
{
	free(ax->start);
	free(ax->count);
	free(ax->w);
}

static int axis_build(struct axis *ax, int src, int dst)
{
	double scale = (double)src / dst;

	ax->k = (int)ceil(scale) + 2;
	ax->start = malloc(sizeof(int) * dst);
	ax->count = malloc(sizeof(int) * dst);
	ax->w = calloc((size_t)dst * ax->k, sizeof(uint16_t));

	if (ax->start == NULL || ax->count == NULL || ax->w == NULL)
	{
		axis_free(ax);
		return -1;
	}

	for (int i = 0; i < dst; i++)
	{
		double    a = i * scale;
		double    b = (i + 1) * scale;
		int       j0 = (int)floor(a);
		int       j1 = (int)ceil(b);
		int       n = 0;
		uint32_t  sum = 0;
		uint16_t *w = ax->w + (size_t)i * ax->k;

		if (j1 > src)
			j1 = src;
		if (j1 <= j0)
			j1 = j0 + 1;

		for (int j = j0; j < j1 && n < ax->k; j++, n++)
		{
			double lo = a > j ? a : j;
			double hi = b < j + 1 ? b : j + 1;
			double f = (hi - lo) / (b - a);

			if (f < 0)
				f = 0;

			w[n] = (uint16_t)(f * (1 << WBITS) + 0.5);
			sum += w[n];
		}

		/* Ajusta el último peso para que sumen exactamente 1.0 */
		if (n > 0)
			w[n - 1] = (uint16_t)(w[n - 1] + (int)((1 << WBITS) - sum));

		ax->start[i] = j0;
		ax->count[i] = n;
	}

	return 0;
}

/* Recorta al centro (cuadrado) y reduce/amplía a COVER_SIZE (RGB -> RGBA). */
static int resample_square(const uint8_t *rgb, int w, int h, uint8_t *out)
{
	int         side = w < h ? w : h;
	int         ox = (w - side) / 2;
	int         oy = (h - side) / 2;
	struct axis ax;
	uint16_t   *mid;

	if (axis_build(&ax, side, COVER_SIZE) != 0)
		return -1;

	/* mid: 'side' filas x COVER_SIZE columnas x 3 canales, en 8.8 */
	mid = malloc((size_t)side * COVER_SIZE * 3 * sizeof(uint16_t));
	if (mid == NULL)
	{
		axis_free(&ax);
		return -1;
	}

	/* Pasada horizontal */
	for (int y = 0; y < side; y++)
	{
		const uint8_t *row = rgb + ((size_t)(oy + y) * w + ox) * 3;
		uint16_t      *dst = mid + (size_t)y * COVER_SIZE * 3;

		for (int x = 0; x < COVER_SIZE; x++)
		{
			const uint16_t *wt = ax.w + (size_t)x * ax.k;
			const uint8_t  *p = row + (size_t)ax.start[x] * 3;
			uint32_t        r = 0, g = 0, b = 0;

			for (int t = 0; t < ax.count[x]; t++, p += 3)
			{
				r += (uint32_t)wt[t] * p[0];
				g += (uint32_t)wt[t] * p[1];
				b += (uint32_t)wt[t] * p[2];
			}

			dst[x * 3 + 0] = (uint16_t)((r + (1 << 5)) >> (WBITS - 8));
			dst[x * 3 + 1] = (uint16_t)((g + (1 << 5)) >> (WBITS - 8));
			dst[x * 3 + 2] = (uint16_t)((b + (1 << 5)) >> (WBITS - 8));
		}
	}

	/* Pasada vertical (mismo eje: la imagen es cuadrada) */
	for (int y = 0; y < COVER_SIZE; y++)
	{
		const uint16_t *wt = ax.w + (size_t)y * ax.k;

		for (int x = 0; x < COVER_SIZE; x++)
		{
			uint32_t r = 0, g = 0, b = 0;

			for (int t = 0; t < ax.count[y]; t++)
			{
				const uint16_t *p = mid + ((size_t)(ax.start[y] + t) * COVER_SIZE + x) * 3;

				r += (uint32_t)wt[t] * p[0];
				g += (uint32_t)wt[t] * p[1];
				b += (uint32_t)wt[t] * p[2];
			}

			r = (r + (1u << (WBITS + 7))) >> (WBITS + 8);
			g = (g + (1u << (WBITS + 7))) >> (WBITS + 8);
			b = (b + (1u << (WBITS + 7))) >> (WBITS + 8);

			out[((size_t)y * COVER_SIZE + x) * 4 + 0] = (uint8_t)(r > 255 ? 255 : r);
			out[((size_t)y * COVER_SIZE + x) * 4 + 1] = (uint8_t)(g > 255 ? 255 : g);
			out[((size_t)y * COVER_SIZE + x) * 4 + 2] = (uint8_t)(b > 255 ? 255 : b);
			out[((size_t)y * COVER_SIZE + x) * 4 + 3] = 255;
		}
	}

	free(mid);
	axis_free(&ax);
	return 0;
}

static int cover_from_jpeg_dc(const uint8_t *data, size_t len, uint8_t *out_rgba)
{
	uint8_t *rgb;
	int      w, h, ret;

	if (jpeg_dc_decode(data, len, &rgb, &w, &h) != 0)
		return -1;

	ret = (w >= 8 && h >= 8) ? resample_square(rgb, w, h, out_rgba) : -1;
	free(rgb);
	return ret;
}

int image_cover_from_memory(const uint8_t *data, size_t len, uint8_t *out_rgba)
{
	int      w, h, comp;
	int      jw = 0, jh = 0, prog = 0, jpeg;
	uint8_t *rgb;
	int      ret;

	if (data == NULL || len == 0 || len > 0x7FFFFFFF)
		return -1;

	jpeg = jpeg_dc_info(data, len, &jw, &jh, &prog) == 0;
	if (jpeg)
	{
		size_t px = (size_t)jw * (size_t)jh;

		/* Si falla (p. ej. un JPEG en CMYK), se intenta igual con stb. */
		if ((px > BIG_PIXELS || (prog && px > BIG_PIXELS_PROG)) &&
				cover_from_jpeg_dc(data, len, out_rgba) == 0)
			return 0;
	}

	rgb = stbi_load_from_memory(data, (int)len, &w, &h, &comp, 3);
	if (rgb == NULL)
	{
		/* stb no pudo (lo normal: se quedó sin memoria): un JPEG grande
		 * todavía se puede leer a 1/8. */
		if (jpeg && jw >= DC_MIN_SIDE && jh >= DC_MIN_SIDE)
			return cover_from_jpeg_dc(data, len, out_rgba);
		return -1;
	}

	if (w < 8 || h < 8)
	{
		stbi_image_free(rgb);
		return -1;
	}

	ret = resample_square(rgb, w, h, out_rgba);
	stbi_image_free(rgb);
	return ret;
}

/* ------------------------------------------------------------------------ */
/* Portada genérica                                                         */
/* ------------------------------------------------------------------------ */

static void hsv(float h, float s, float v, float *r, float *g, float *b)
{
	float i = floorf(h * 6.0f);
	float f = h * 6.0f - i;
	float p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);

	switch (((int)i) % 6)
	{
		case 0: *r = v; *g = t; *b = p; break;
		case 1: *r = q; *g = v; *b = p; break;
		case 2: *r = p; *g = v; *b = t; break;
		case 3: *r = p; *g = q; *b = v; break;
		case 4: *r = t; *g = p; *b = v; break;
		default: *r = v; *g = p; *b = q; break;
	}
}

static float clampf(float x, float lo, float hi)
{
	return x < lo ? lo : (x > hi ? hi : x);
}

void image_placeholder(uint32_t seed, uint8_t *out)
{
	const float c = COVER_SIZE * 0.5f;
	const float disc_r = COVER_SIZE * 0.37f;
	const float label_r = COVER_SIZE * 0.135f;
	const float hole_r = COVER_SIZE * 0.022f;
	float       hue = (float)(seed % 360u) / 360.0f;
	float       r1, g1, b1, r2, g2, b2, lr, lg, lb;

	hsv(hue, 0.55f, 0.62f, &r1, &g1, &b1);
	hsv(fmodf(hue + 0.07f, 1.0f), 0.70f, 0.20f, &r2, &g2, &b2);
	hsv(fmodf(hue + 0.5f, 1.0f), 0.45f, 0.85f, &lr, &lg, &lb);

	for (int y = 0; y < COVER_SIZE; y++)
	{
		for (int x = 0; x < COVER_SIZE; x++)
		{
			float    t = (float)(x + y) / (2.0f * (COVER_SIZE - 1));
			float    r = r1 + (r2 - r1) * t;
			float    g = g1 + (g2 - g1) * t;
			float    b = b1 + (b2 - b1) * t;
			float    dx = x + 0.5f - c, dy = y + 0.5f - c;
			float    d = sqrtf(dx * dx + dy * dy);
			float    disc = clampf(disc_r - d + 0.5f, 0.0f, 1.0f);
			uint8_t *o = out + ((size_t)y * COVER_SIZE + x) * 4;

			if (disc > 0.0f)
			{
				/* Vinil: negro con surcos y un brillo diagonal */
				float ang = atan2f(dy, dx);
				float groove = 0.5f + 0.5f * sinf(d * 2.4f);
				float shine = powf(fabsf(cosf(ang - 0.785f)), 12.0f) * 0.20f;
				float v = 0.07f + 0.035f * groove + shine;
				float lab = clampf(label_r - d + 0.5f, 0.0f, 1.0f);
				float hole = clampf(hole_r - d + 0.5f, 0.0f, 1.0f);
				float vr = v, vg = v, vb = v * 1.08f;

				vr = vr + (lr - vr) * lab;
				vg = vg + (lg - vg) * lab;
				vb = vb + (lb - vb) * lab;

				vr = vr + (r - vr) * hole;
				vg = vg + (g - vg) * hole;
				vb = vb + (b - vb) * hole;

				r = r + (vr - r) * disc;
				g = g + (vg - g) * disc;
				b = b + (vb - b) * disc;
			}

			o[0] = (uint8_t)(clampf(r, 0, 1) * 255.0f + 0.5f);
			o[1] = (uint8_t)(clampf(g, 0, 1) * 255.0f + 0.5f);
			o[2] = (uint8_t)(clampf(b, 0, 1) * 255.0f + 0.5f);
			o[3] = 255;
		}
	}
}

/* ------------------------------------------------------------------------ */
/* Formato de textura de la GPU                                             */
/* ------------------------------------------------------------------------ */

size_t image_tex_bytes(void)
{
	size_t total = 0;

	for (int l = 0, s = COVER_SIZE; l < COVER_LEVELS; l++, s /= 2)
		total += (size_t)s * s * 4;

	return total;
}

uint32_t image_tile_offset(uint32_t x, uint32_t y, uint32_t w)
{
	/* Dentro de cada bloque de 8x8 los texeles van en orden Z (Morton):
	 * bits de x en posiciones pares y de y en impares. */
	uint32_t morton = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) |
		((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);

	return (((y >> 3) * (w >> 3) + (x >> 3)) << 6) | morton;
}

static void tile_level(const uint8_t *rgba, int size, uint8_t *out)
{
	for (int y = 0; y < size; y++)
	{
		/* La PICA200 muestrea la fila t = alto - 1 - v*alto: la primera
		 * fila en memoria corresponde a v = 1, que es la parte de ARRIBA
		 * de la portada en nuestros vértices (y en citro2d). Por eso la
		 * fila 0 de la imagen va tal cual al inicio, sin voltear.
		 * (Comprobado contra el rasterizador por software de Azahar.) */
		uint32_t gy = (uint32_t)y;

		for (int x = 0; x < size; x++)
		{
			const uint8_t *p = rgba + ((size_t)y * size + x) * 4;
			uint8_t       *o = out + (size_t)image_tile_offset((uint32_t)x, gy, (uint32_t)size) * 4;

			/* GPU_RGBA8: palabra 0xRRGGBBAA en little endian = A, B, G, R */
			o[0] = p[3];
			o[1] = p[2];
			o[2] = p[1];
			o[3] = p[0];
		}
	}
}

void image_to_gpu(uint8_t *rgba, uint8_t *out)
{
	size_t off = 0;
	int    size = COVER_SIZE;

	for (int level = 0; level < COVER_LEVELS; level++)
	{
		tile_level(rgba, size, out + off);
		off += (size_t)size * size * 4;

		if (level + 1 < COVER_LEVELS)
		{
			int half = size / 2;

			/* Reduce 2x2 -> 1 en el mismo búfer (escribe siempre detrás
			 * de lo que lee, así que es seguro). */
			for (int y = 0; y < half; y++)
			{
				for (int x = 0; x < half; x++)
				{
					const uint8_t *a = rgba + ((size_t)(2 * y) * size + 2 * x) * 4;
					const uint8_t *b = a + (size_t)size * 4;
					uint8_t       *o = rgba + ((size_t)y * half + x) * 4;

					for (int ch = 0; ch < 4; ch++)
						o[ch] = (uint8_t)((a[ch] + a[ch + 4] + b[ch] + b[ch + 4] + 2) >> 2);
				}
			}

			size = half;
		}
	}
}
