/*
 * Nagare3DS - revisa un .bcfnt con el lector de bcfnt_read.h (que imita a
 * libctru) y dibuja texto leyendo sus hojas como lo haría citro2d.
 *
 * Uso:
 *   test_bcfnt FUENTE info
 *   test_bcfnt FUENTE cubre DESDE HASTA       todos con glifo propio (hex)
 *   test_bcfnt FUENTE falta CODIGO...         deben dar el de reemplazo (hex)
 *   test_bcfnt FUENTE glifos "texto"          métricas de cada carácter
 *   test_bcfnt FUENTE dibuja SALIDA.pgm ESCALA FILTRO "texto"
 *              FILTRO: 0 = vecino más cercano, 1 = bilineal (como la GPU)
 */
#include "bcfnt_read.h"

static uint32_t next_cp(const char **ps)
{
	const uint8_t *p = (const uint8_t *)*ps;
	uint32_t       cp;
	int            n;

	if (p[0] < 0x80)
		cp = p[0], n = 1;
	else if ((p[0] & 0xE0) == 0xC0)
		cp = p[0] & 0x1F, n = 2;
	else if ((p[0] & 0xF0) == 0xE0)
		cp = p[0] & 0x0F, n = 3;
	else
		cp = p[0] & 0x07, n = 4;

	for (int i = 1; i < n; i++)
	{
		if ((p[i] & 0xC0) != 0x80)
			bf_die("UTF-8 inválido");
		cp = (cp << 6) | (p[i] & 0x3F);
	}

	*ps += n;
	return cp;
}

static void render(const struct bfont *f, const char *out, float scale, int bilinear,
		const char *s)
{
	const int   margin = 4;
	float       pen = 0.0f;
	const char *p = s;
	int         w, h;
	float      *img;
	FILE       *fp;

	while (*p)
		pen += bf_char_width(f, bf_glyph_index(f, next_cp(&p))).cw;

	w = (int)ceilf(pen * scale) + 2 * margin + 8;
	h = (int)ceilf(f->ch * scale) + 2 * margin;
	img = calloc((size_t)w * h, sizeof(float));
	if (img == NULL)
		bf_die("sin memoria");

	/* Como C2D_DrawText con C2D_AtBaseline: la celda empieza baseline
	 * píxeles (escalados) arriba de la línea base. */
	float base_y = margin + f->base * scale;

	pen = 0.0f;
	for (p = s; *p;)
	{
		int            gi = bf_glyph_index(f, next_cp(&p));
		struct bf_cwi  cw = bf_char_width(f, gi);
		struct bf_gpos gp = bf_glyph_pos(f, gi);
		float          qx0 = margin + scale * (pen + cw.left);
		float          qx1 = qx0 + scale * cw.gw;
		float          qy0 = base_y - scale * f->base;
		float          qy1 = qy0 + scale * f->ch;

		for (int y = (int)floorf(qy0); y < (int)ceilf(qy1); y++)
		{
			float cy = y + 0.5f;

			if (y < 0 || y >= h || cy < qy0 || cy >= qy1)
				continue;
			for (int x = (int)floorf(qx0); x < (int)ceilf(qx1); x++)
			{
				float cx = x + 0.5f, u, v, a;

				if (x < 0 || x >= w || cx < qx0 || cx >= qx1)
					continue;
				u = gp.left + (cx - qx0) / (qx1 - qx0) * (gp.right - gp.left);
				v = gp.top + (cy - qy0) / (qy1 - qy0) * (gp.bottom - gp.top);
				a = bf_sample(f, gp.sheet, u, v, bilinear);
				img[(size_t)y * w + x] = a + img[(size_t)y * w + x] * (1.0f - a);
			}
		}

		pen += cw.cw;
	}

	fp = fopen(out, "wb");
	if (fp == NULL)
		bf_die("no se pudo escribir la imagen");
	fprintf(fp, "P5\n%d %d\n255\n", w, h);
	for (size_t i = 0; i < (size_t)w * h; i++)
		fputc((int)lroundf(img[i] * 255.0f), fp);
	fclose(fp);
	free(img);
	printf("margen=%d base_y=%.2f\n", margin, base_y);
}

int main(int argc, char **argv)
{
	struct bfont f;
	uint8_t     *data;
	size_t       n;

	if (argc < 3)
		bf_die("uso: test_bcfnt FUENTE info|cubre|falta|glifos|dibuja ...");

	data = bf_load_file(argv[1], &n);
	if (data == NULL)
		bf_die("no se pudo leer la fuente");
	bf_parse(&f, data, n);

	if (strcmp(argv[2], "info") == 0)
	{
		printf("glifos=%u celda=%ux%u base=%u maxw=%u hojas=%u hoja=%ux%u cols=%u filas=%u "
				"reemplazo=%u ascent=%u alto=%u salto=%u\n",
				f.nglyphs, f.cw, f.ch, f.base, f.maxw, f.nsheets, f.sw, f.sh, f.cols, f.rows,
				f.alter, f.ascent, f.height, f.line_feed);

		/* Cada glifo debe caber en su celda */
		for (unsigned g = 0; g < f.nglyphs; g++)
		{
			struct bf_cwi w = bf_char_width(&f, (int)g);

			if (w.gw > f.cw)
				bf_die("glifo más ancho que la celda");
			if (w.cw > f.maxw)
				bf_die("avance mayor que maxCharWidth");
		}
	}
	else if (strcmp(argv[2], "cubre") == 0 && argc == 5)
	{
		unsigned long a = strtoul(argv[3], NULL, 16), b = strtoul(argv[4], NULL, 16);

		for (unsigned long cp = a; cp <= b; cp++)
		{
			int gi = bf_glyph_index(&f, (uint32_t)cp);

			if (gi < 0 || (unsigned)gi == f.alter || (unsigned)gi >= f.nglyphs)
			{
				fprintf(stderr, "U+%04lX sin glifo propio (%d)\n", cp, gi);
				return 1;
			}
			if (bf_char_width(&f, gi).cw == 0)
			{
				fprintf(stderr, "U+%04lX sin avance\n", cp);
				return 1;
			}
		}
		printf("U+%04lX..U+%04lX: %lu con glifo\n", a, b, b - a + 1);
	}
	else if (strcmp(argv[2], "falta") == 0)
	{
		for (int i = 3; i < argc; i++)
		{
			unsigned long cp = strtoul(argv[i], NULL, 16);

			if (bf_glyph_index(&f, (uint32_t)cp) != (int)f.alter)
			{
				fprintf(stderr, "U+%04lX debería faltar\n", cp);
				return 1;
			}
		}
		printf("%d códigos sin glifo, como se esperaba\n", argc - 3);
	}
	else if (strcmp(argv[2], "glifos") == 0 && argc == 4)
	{
		for (const char *p = argv[3]; *p;)
		{
			uint32_t      cp = next_cp(&p);
			int           gi = bf_glyph_index(&f, cp);
			struct bf_cwi w = bf_char_width(&f, gi);

			printf("%04X %d %d %u %u\n", cp, gi, w.left, w.gw, w.cw);
		}
	}
	else if (strcmp(argv[2], "dibuja") == 0 && argc == 7)
		render(&f, argv[3], (float)atof(argv[4]), atoi(argv[5]), argv[6]);
	else
		bf_die("modo desconocido");

	free(data);
	return 0;
}
