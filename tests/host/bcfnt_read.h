/*
 * Nagare3DS - lector de .bcfnt para las pruebas en la PC (test_bcfnt y la
 * imitación de citro2d de test_text).
 *
 * Repite lo que hacen libctru (fontFixPointers, fontGlyphIndexFromCodePoint,
 * fontGetCharWidthInfo, fontCalcGlyphPos) leyendo los campos por su
 * posición: en la PC los punteros miden 8 bytes y no se pueden superponer
 * los structs de la 3DS. Que esas posiciones coinciden con los headers
 * reales lo comprueba tests/arm/bcfnt_layout.c al compilarse para ARM.
 */
#ifndef NAGARE_BCFNT_READ_H
#define NAGARE_BCFNT_READ_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct bfont
{
	const uint8_t *d;
	size_t         n;
	unsigned       line_feed, alter, height, width, ascent;
	int            def_left;
	unsigned       def_gw, def_cw;
	size_t         tglp, cwdh, cmap; /* datos de cada sección (cabecera + 8) */
	unsigned       cw, ch, base, maxw, nsheets, fmt, cols, rows, sw, sh;
	uint32_t       sheet_size, sheet_data;
	unsigned       nglyphs;
};

struct bf_cwi
{
	int      left;
	unsigned gw, cw;
};

struct bf_gpos
{
	int   sheet;
	float left, top, right, bottom; /* coordenadas de textura */
};

static void bf_die(const char *msg)
{
	fprintf(stderr, "ERROR bcfnt: %s\n", msg);
	exit(1);
}

static unsigned bf_rd8(const struct bfont *f, size_t o)
{
	if (o >= f->n)
		bf_die("lectura fuera del archivo");
	return f->d[o];
}

static unsigned bf_rd16(const struct bfont *f, size_t o)
{
	return bf_rd8(f, o) | (bf_rd8(f, o + 1) << 8);
}

static uint32_t bf_rd32(const struct bfont *f, size_t o)
{
	return bf_rd16(f, o) | ((uint32_t)bf_rd16(f, o + 2) << 16);
}

static void bf_magic(const struct bfont *f, size_t data, const char *magic)
{
	if (data < 8 || data > f->n || memcmp(f->d + data - 8, magic, 4) != 0)
		bf_die("sección con firma incorrecta");
}

/* Valida el archivo y lee la cabecera. Sale con error si algo no cuadra. */
static void bf_parse(struct bfont *f, const uint8_t *d, size_t n)
{
	unsigned guard;

	memset(f, 0, sizeof(*f));
	f->d = d;
	f->n = n;

	if (n < 0x54 || memcmp(d, "CFNT", 4) != 0)
		bf_die("no es un CFNT");
	if (bf_rd16(f, 4) != 0xFEFF || bf_rd16(f, 6) != 0x14)
		bf_die("BOM o tamaño de cabecera incorrectos");
	if (bf_rd32(f, 8) != 0x03000000)
		bf_die("versión distinta de 3");
	if (bf_rd32(f, 12) != n)
		bf_die("el tamaño declarado no coincide con el archivo");

	/* FINF va justo después de la cabecera (CFNT_s.finf) */
	if (memcmp(d + 0x14, "FINF", 4) != 0)
		bf_die("falta FINF");
	f->line_feed = bf_rd8(f, 0x14 + 0x09);
	f->alter = bf_rd16(f, 0x14 + 0x0A);
	f->def_left = (int8_t)bf_rd8(f, 0x14 + 0x0C);
	f->def_gw = bf_rd8(f, 0x14 + 0x0D);
	f->def_cw = bf_rd8(f, 0x14 + 0x0E);
	f->tglp = bf_rd32(f, 0x14 + 0x10);
	f->cwdh = bf_rd32(f, 0x14 + 0x14);
	f->cmap = bf_rd32(f, 0x14 + 0x18);
	f->height = bf_rd8(f, 0x14 + 0x1C);
	f->width = bf_rd8(f, 0x14 + 0x1D);
	f->ascent = bf_rd8(f, 0x14 + 0x1E);

	bf_magic(f, f->tglp, "TGLP");
	bf_magic(f, f->cwdh, "CWDH");
	bf_magic(f, f->cmap, "CMAP");

	f->cw = bf_rd8(f, f->tglp + 0);
	f->ch = bf_rd8(f, f->tglp + 1);
	f->base = bf_rd8(f, f->tglp + 2);
	f->maxw = bf_rd8(f, f->tglp + 3);
	f->sheet_size = bf_rd32(f, f->tglp + 4);
	f->nsheets = bf_rd16(f, f->tglp + 8);
	f->fmt = bf_rd16(f, f->tglp + 0x0A);
	f->cols = bf_rd16(f, f->tglp + 0x0C);
	f->rows = bf_rd16(f, f->tglp + 0x0E);
	f->sw = bf_rd16(f, f->tglp + 0x10);
	f->sh = bf_rd16(f, f->tglp + 0x12);
	f->sheet_data = bf_rd32(f, f->tglp + 0x14);

	if (f->fmt != 0xB)
		bf_die("las hojas no son A4");
	if (f->sheet_size != f->sw * f->sh / 2)
		bf_die("tamaño de hoja incorrecto para A4");
	if ((f->sw & (f->sw - 1)) || (f->sh & (f->sh - 1)) || f->sw < 8 || f->sh < 8 ||
			f->sw > 1024 || f->sh > 1024)
		bf_die("lado de hoja inválido para la GPU");
	if (f->sheet_data % 0x80)
		bf_die("las hojas no están alineadas a 0x80");
	if ((uint64_t)f->sheet_data + (uint64_t)f->nsheets * f->sheet_size > n)
		bf_die("las hojas se salen del archivo");
	if (f->cols == 0 || f->rows == 0 || f->cols * (f->cw + 1) > f->sw ||
			f->rows * (f->ch + 1) > f->sh)
		bf_die("las celdas no caben en la hoja");
	if (f->base > f->ch)
		bf_die("línea base fuera de la celda");

	/* Recorre las cadenas como fontFixPointers: next == 0 termina */
	guard = 0;
	for (size_t w = f->cwdh; w != 0; w = bf_rd32(f, w + 4))
	{
		unsigned s = bf_rd16(f, w), e = bf_rd16(f, w + 2);

		if (++guard > 1000 || w % 4)
			bf_die("cadena CWDH inválida");
		bf_magic(f, w, "CWDH");
		if (e < s || w + 8 + 3 * (size_t)(e - s + 1) > n)
			bf_die("bloque CWDH fuera del archivo");
		if (e + 1 > f->nglyphs)
			f->nglyphs = e + 1;
	}

	guard = 0;
	for (size_t c = f->cmap; c != 0; c = bf_rd32(f, c + 8))
	{
		unsigned b = bf_rd16(f, c), e = bf_rd16(f, c + 2), m = bf_rd16(f, c + 4);
		size_t   end = 0;

		if (++guard > 1000 || c % 4)
			bf_die("cadena CMAP inválida");
		bf_magic(f, c, "CMAP");
		if (e < b)
			bf_die("CMAP con rango al revés");
		if (m == 0)
			end = c + 14;
		else if (m == 1)
			end = c + 12 + 2 * (size_t)(e - b + 1);
		else if (m == 2)
			end = c + 14 + 4 * (size_t)bf_rd16(f, c + 12);
		else
			bf_die("método de CMAP desconocido");
		if (end > n)
			bf_die("CMAP fuera del archivo");
	}

	if (f->nglyphs > f->nsheets * f->cols * f->rows)
		bf_die("más glifos que espacio en las hojas");
	if (f->alter != 0xFFFF && f->alter >= f->nglyphs)
		bf_die("el glifo de reemplazo no existe");
}

/* fontGlyphIndexFromCodePoint */
static int bf_glyph_index(const struct bfont *f, uint32_t cp)
{
	unsigned ret = 0xFFFF;

	if (cp < 0x10000)
	{
		for (size_t c = f->cmap; c != 0; c = bf_rd32(f, c + 8))
		{
			unsigned b = bf_rd16(f, c), e = bf_rd16(f, c + 2), m = bf_rd16(f, c + 4);

			if (cp < b || cp > e)
				continue;
			if (m == 0)
			{
				ret = bf_rd16(f, c + 12) + (cp - b);
				break;
			}
			if (m == 1)
			{
				ret = bf_rd16(f, c + 12 + 2 * (cp - b));
				break;
			}

			unsigned cnt = bf_rd16(f, c + 12), j;

			for (j = 0; j < cnt; j++)
				if (bf_rd16(f, c + 14 + 4 * j) == cp)
					break;
			if (j < cnt)
			{
				ret = bf_rd16(f, c + 16 + 4 * j);
				break;
			}
		}
	}

	if (ret == 0xFFFF)
		return f->alter == 0xFFFF ? -1 : (int)f->alter;
	return (int)ret;
}

/* fontGetCharWidthInfo */
static struct bf_cwi bf_char_width(const struct bfont *f, int gi)
{
	struct bf_cwi r = { f->def_left, f->def_gw, f->def_cw };

	for (size_t w = f->cwdh; w != 0; w = bf_rd32(f, w + 4))
	{
		int s = (int)bf_rd16(f, w), e = (int)bf_rd16(f, w + 2);

		if (gi < s || gi > e)
			continue;
		r.left = (int8_t)bf_rd8(f, w + 8 + 3 * (size_t)(gi - s));
		r.gw = bf_rd8(f, w + 9 + 3 * (size_t)(gi - s));
		r.cw = bf_rd8(f, w + 10 + 3 * (size_t)(gi - s));
		break;
	}
	return r;
}

/* fontCalcGlyphPos (parte de texturas) */
static struct bf_gpos bf_glyph_pos(const struct bfont *f, int gi)
{
	struct bf_gpos p;
	struct bf_cwi  w = bf_char_width(f, gi);
	int            per = (int)(f->cols * f->rows);
	int            in = gi % per;
	int            line = in / (int)f->cols, row = in % (int)f->cols;
	float          tx = (float)(row * (int)(f->cw + 1) + 1) / f->sw;
	float          ty = 1.0f - (float)(line * (int)(f->ch + 1) + 1) / f->sh;

	p.sheet = gi / per;
	p.left = tx;
	p.top = ty;
	p.right = tx + (float)w.gw / f->sw;
	p.bottom = ty - (float)f->ch / f->sh;
	return p;
}

/* Texel (x, y desde arriba) de una hoja: bloques de 8x8 en orden Morton,
 * igual que image_tile_offset() de las portadas (probado en la consola). */
static float bf_texel(const struct bfont *f, int sheet, int x, int y)
{
	uint32_t morton, idx;
	unsigned b;

	if (sheet < 0 || sheet >= (int)f->nsheets || x < 0 || y < 0 ||
			x >= (int)f->sw || y >= (int)f->sh)
		return 0.0f; /* GPU_CLAMP_TO_BORDER con borde transparente */

	morton = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) |
		((x & 4) << 2) | ((y & 4) << 3);
	idx = ((((uint32_t)y >> 3) * (f->sw >> 3) + ((uint32_t)x >> 3)) << 6) | morton;
	b = bf_rd8(f, f->sheet_data + (size_t)sheet * f->sheet_size + idx / 2);
	return (float)((idx & 1) ? (b >> 4) : (b & 15)) / 15.0f;
}

/* Muestreo como la GPU: v = 1 es la fila de arriba. */
static float bf_sample(const struct bfont *f, int sheet, float u, float v, int bilinear)
{
	float s = u * f->sw, t = (1.0f - v) * f->sh;

	if (!bilinear)
		return bf_texel(f, sheet, (int)floorf(s), (int)floorf(t));

	s -= 0.5f;
	t -= 0.5f;

	int   x0 = (int)floorf(s), y0 = (int)floorf(t);
	float fx = s - x0, fy = t - y0;

	return (bf_texel(f, sheet, x0, y0) * (1 - fx) + bf_texel(f, sheet, x0 + 1, y0) * fx) * (1 - fy) +
		(bf_texel(f, sheet, x0, y0 + 1) * (1 - fx) + bf_texel(f, sheet, x0 + 1, y0 + 1) * fx) * fy;
}

/* Lee un archivo entero (para las pruebas). */
static uint8_t *bf_load_file(const char *path, size_t *n)
{
	FILE    *fp = fopen(path, "rb");
	uint8_t *d;
	long     len;

	if (fp == NULL)
		return NULL;
	fseek(fp, 0, SEEK_END);
	len = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	d = len > 0 ? malloc((size_t)len) : NULL;
	if (d == NULL || fread(d, 1, (size_t)len, fp) != (size_t)len)
	{
		free(d);
		fclose(fp);
		return NULL;
	}
	fclose(fp);
	*n = (size_t)len;
	return d;
}

#endif
