/*
 * Nagare3DS - pruebas de source/text.c en la PC.
 *
 * Usa la imitación de citro2d de mock_c2d.c (que sigue el código de citro2d
 * y dibuja de verdad leyendo las hojas de los .bcfnt) con dos fuentes:
 *   - romfs/hangul.bcfnt, la que va en la app;
 *   - una "de sistema" de prueba (latín, algo de kana y kanji) que genera
 *     check_text.py, porque la de la 3DS no se puede incluir aquí.
 *
 * Uso: test_text FUENTE_SISTEMA CARPETA_ROMFS CARPETA_SALIDA
 */
#include "../../source/text.c"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int s_fail;

#define CHECK(cond, ...)                                                    \
	do                                                                      \
	{                                                                       \
		if (!(cond))                                                        \
		{                                                                   \
			printf("FALLA línea %d: ", __LINE__);                           \
			printf(__VA_ARGS__);                                            \
			printf("\n");                                                   \
			s_fail++;                                                       \
		}                                                                   \
	} while (0)

#define NEAR(a, b) (fabsf((a) - (b)) < 0.01f)

static const u32 WHITE = 0xFFF6F2F2;

/* ------------------------------------------------------------------------ */

static int decode_all(const char *s, u32 *out, int max)
{
	int n = 0;

	while (*s != '\0' && n < max)
		out[n++] = next_cp_nfc(&s);
	return n;
}

static void test_nfc(void)
{
	static const struct
	{
		const char *in;
		int         n;
		u32         want[6];
	} cases[] = {
		/* ᄒ ᅥ ᆫ (NFD) -> 헌 */
		{ "\xE1\x84\x92\xE1\x85\xA5\xE1\x86\xAB", 1, { 0xD5CC } },
		/* ᄒ ᅥ -> 허, luego "a" */
		{ "\xE1\x84\x92\xE1\x85\xA5" "a", 2, { 0xD5C8, 'a' } },
		/* 허 (ya compuesta) + ᆫ -> 헌 */
		{ "\xED\x97\x88\xE1\x86\xAB", 1, { 0xD5CC } },
		/* 헌 ya tiene final: ᆫ se queda aparte */
		{ "\xED\x97\x8C\xE1\x86\xAB", 2, { 0xD5CC, 0x11AB } },
		/* ᄒ sin vocal */
		{ "\xE1\x84\x92" "b", 2, { 0x1112, 'b' } },
		{ "\xE1\x84\x92", 1, { 0x1112 } },
		/* vocal suelta */
		{ "\xE1\x85\xA5", 1, { 0x1165 } },
		/* ᄀ ᅡ ᆨ -> 각; ᄁ ᅢ -> 깨 */
		{ "\xE1\x84\x80\xE1\x85\xA1\xE1\x86\xA8\xE1\x84\x81\xE1\x85\xA2", 2, { 0xAC01, 0xAE68 } },
		/* bytes inválidos y secuencia cortada al final */
		{ "\xFF" "c\xE1\x84", 4, { 0xFFFD, 'c', 0xFFFD, 0xFFFD } },
	};
	u32 got[16];

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		int n = decode_all(cases[i].in, got, 16);
		int ok = n == cases[i].n;

		for (int k = 0; ok && k < n; k++)
			ok = got[k] == cases[i].want[k];
		CHECK(ok, "composición del caso %zu (n=%d, primero U+%04X)", i, n, n ? got[0] : 0);
	}
}

/* ------------------------------------------------------------------------ */

static void test_loading(void)
{
	fontGlyphPos_s gp;
	float          sys_em, kor_em;

	CHECK(!s_kor_tried && mock_loads() == 0, "la fuente coreana no debe cargarse al iniciar");

	CHECK(!uses_kor("Hola, mundo"), "latín no usa la fuente coreana");
	CHECK(!uses_kor("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"), "japonés tampoco"); /* 日本語 */
	CHECK(!uses_kor("\xC3\x91" "and\xC3\xBA \xE2\x80\x94 \xE2\x99\xAA"), "ni Ñandú — ♪");
	CHECK(!text_preload("Solo latín"), "text_preload sin coreano sigue buscando");
	CHECK(!s_kor_tried && mock_loads() == 0, "nada de eso debe cargar la fuente");

	CHECK(text_preload("abc \xEA\xB0\x80"), "text_preload con 가 termina"); /* 가 */
	CHECK(s_kor != NULL && mock_loads() == 1, "se cargó una vez");
	if (s_kor != NULL)
	{
		TGLP_s *tg = C2D_FontGetInfo(s_kor)->tglp;

		CHECK(mock_flushed(tg->sheetData, (u32)tg->nSheets * tg->sheetSize),
				"las hojas se vacían de la caché para la GPU");
	}
	CHECK(uses_kor("Feat. \xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84"), "허윤진 usa la coreana");
	CHECK(uses_kor("\xE3\x84\xB1"), "la letra suelta ㄱ también");
	CHECK(!uses_kor("abc\n\xEA\xB0\x80"), "Hangul en la segunda línea no cuenta");
	CHECK(mock_loads() == 1, "no se vuelve a cargar");

	/* El em coreano (guardado como avance por defecto) = avance de 日 */
	C2D_FontCalcGlyphPos(NULL, &gp, C2D_FontGlyphIndexFromCodePoint(NULL, 0x65E5), 0, 1, 1);
	sys_em = gp.xAdvance * s_scale;
	kor_em = C2D_FontGetInfo(s_kor)->defaultWidth.charWidth * s_kor_unit;
	CHECK(C2D_FontGetInfo(s_kor)->defaultWidth.charWidth == 22, "em de hangul.bcfnt");
	CHECK(NEAR(sys_em, kor_em), "em coreano %.3f y 日 %.3f", kor_em, sys_em);
	C2D_FontCalcGlyphPos(s_kor, &gp, C2D_FontGlyphIndexFromCodePoint(s_kor, 0xAC00), 0, 1, 1);
	CHECK(fabsf(gp.xAdvance - 20) < 0.5f, "가 avanza 20 px de 22 (0,92 em): %.1f", gp.xAdvance);
	printf("  escala del coreano: k=%.3f (em del sistema %.2f px a tamaño 1)\n", s_kor_k, sys_em);
}

/* ------------------------------------------------------------------------ */

/* Con texto solo del sistema, el camino mixto debe dibujar exactamente lo
 * mismo que el de siempre (que es citro2d puro). */
static void test_same_as_citro2d(void)
{
	static const char *texts[] = {
		"Hola mundo",
		"Yes or No (Feat. HUH YUNJIN of LE SSERAFIM & Crush)",
		"\xC3\x81rbol \xC3\x91" "and\xC3\xBA \xE2\x80\x94 prueba",
		"  espacios  al  final  ",
		"\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\x82", /* 日本語あ */
		"x",
		"",
		"   ",
	};
	static const float sizes[] = { 0.40f, 0.58f, 0.8f };
	static const float maxws[] = { 0.0f, 380.0f, 100.0f, 31.0f, 4.0f };
	int                cases = 0;

	for (size_t t = 0; t < sizeof(texts) / sizeof(texts[0]); t++)
		for (size_t si = 0; si < 3; si++)
			for (int align = 0; align < 3; align++)
				for (size_t m = 0; m < sizeof(maxws) / sizeof(maxws[0]); m++)
				{
					struct mock_quad a[256];
					int              na, nb;
					float            wa, wb;

					text_frame_begin();
					mock_log_clear();
					wa = draw_text_sys(150, 40, sizes[si], WHITE, align, maxws[m], texts[t]);
					na = mock_log_quads();
					for (int i = 0; i < na && i < 256; i++)
						a[i] = *mock_log_quad(i);

					text_frame_begin();
					mock_log_clear();
					wb = draw_text_mixed(150, 40, sizes[si], WHITE, align, maxws[m], texts[t]);
					nb = mock_log_quads();

					cases++;
					CHECK(na == nb, "glifos %d vs %d en \"%s\"", na, nb, texts[t]);
					for (int i = 0; i < na && i < nb && i < 256; i++)
					{
						const struct mock_quad *b = mock_log_quad(i);

						CHECK(NEAR(a[i].x0, b->x0) && NEAR(a[i].y0, b->y0) && NEAR(a[i].x1, b->x1) &&
								a[i].cp == b->cp,
								"glifo %d de \"%s\" (tam %.2f, alin %d, máx %.0f): x %.3f vs %.3f",
								i, texts[t], sizes[si], align, maxws[m], a[i].x0, b->x0);
					}

					/* draw_text_sys no descuenta los espacios que quita al cortar */
					if (!NEAR(wa, wb))
					{
						float sp = glyph_adv(' ') * s_scale * sizes[si];
						float k = (wa - wb) / sp;

						CHECK(k > 0.5f && fabsf(k - roundf(k)) < 0.01f,
								"ancho %.3f vs %.3f en \"%s\"", wa, wb, texts[t]);
					}
				}
	printf("  %d casos iguales a citro2d con la fuente del sistema\n", cases);
}

/* ------------------------------------------------------------------------ */

static float max_x1(void)
{
	float m = -1e9f;

	for (int i = 0; i < mock_log_quads(); i++)
		if (mock_log_quad(i)->x1 > m)
			m = mock_log_quad(i)->x1;
	return m;
}

static void test_mixed(void)
{
	const char *title = "Yes or No (Feat. \xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84 of LE SSERAFIM & Crush)";
	float       w, x0, base;
	int         kor = 0;

	/* Título centrado como en la pantalla superior */
	text_frame_begin();
	mock_log_clear();
	w = text_line(200, 186, 0.58f, WHITE, 1, 380, title);

	CHECK(mock_log_calls() == 3, "tres tramos (sistema, coreano, sistema): %d", mock_log_calls());
	if (mock_log_calls() == 3)
		CHECK(mock_log_call(0)->font == 0 && mock_log_call(1)->font == 1 &&
				mock_log_call(2)->font == 0, "fuentes de los tramos");
	CHECK(w > 0 && w <= 380, "ancho %.2f", w);

	base = mock_log_quad(0)->base_y;
	CHECK(NEAR(base, 186 + s_sys_base * 0.58f), "línea base del sistema");
	for (int i = 0; i < mock_log_quads(); i++)
	{
		const struct mock_quad *q = mock_log_quad(i);

		CHECK(NEAR(q->base_y, base), "glifo U+%04X fuera de la línea base (%.3f vs %.3f)",
				q->cp, q->base_y, base);
		if (q->font == 1)
			kor++;
	}
	CHECK(kor == 3, "tres sílabas coreanas: %d", kor);

	/* Centrado igual que citro2d: inicio de la pluma + tinta derecha */
	x0 = mock_log_call(0)->x;
	CHECK(NEAR((x0 + max_x1()) / 2, 200), "centrado: %.3f", (x0 + max_x1()) / 2);

	/* Los tramos van uno tras otro: el coreano empieza donde termina el
	 * avance de "Yes or No (Feat. " y cada sílaba avanza lo suyo. */
	if (mock_log_calls() == 3)
	{
		const struct mock_call *kc = mock_log_call(1);
		const char             *p = "Yes or No (Feat. ";
		float                   pen = 0.0f, unit = 0.58f * s_kor_unit;

		while (*p)
			pen += glyph_adv(next_cp(&p));
		CHECK(NEAR(kc->x, x0 + pen * s_scale * 0.58f), "inicio del tramo coreano %.3f vs %.3f",
				kc->x, x0 + pen * s_scale * 0.58f);

		pen = 0.0f;
		for (int i = kc->first; i < kc->first + kc->count; i++)
		{
			const struct mock_quad *q = mock_log_quad(i);
			fontGlyphPos_s          gp;

			C2D_FontCalcGlyphPos(s_kor, &gp, C2D_FontGlyphIndexFromCodePoint(s_kor, q->cp), 0, 1, 1);
			CHECK(NEAR(q->x0, kc->x + (pen + gp.xOffset) * unit), "sílaba U+%04X en %.3f",
					q->cp, q->x0);
			pen += gp.xAdvance;
		}
		CHECK(NEAR(mock_log_call(2)->x, kc->x + pen * unit), "el último tramo sigue al coreano");
	}

	/* Cortado con "…" */
	text_frame_begin();
	mock_log_clear();
	w = text_line(10, 0, 0.5f, WHITE, 0, 120, title);
	CHECK(w <= 120.01f, "cortado: ancho %.2f", w);
	CHECK(mock_log_quad(mock_log_quads() - 1)->cp == 0x2026 &&
			mock_log_quad(mock_log_quads() - 1)->font == 0, "termina en … del sistema");
	CHECK(max_x1() <= 10 + 120 + 1, "la tinta no pasa del máximo: %.2f", max_x1());

	/* Corte justo dentro del coreano */
	text_frame_begin();
	mock_log_clear();
	w = text_line(0, 0, 0.5f, WHITE, 0, 95, title);
	CHECK(w <= 95.01f, "cortado en el coreano: %.2f", w);

	/* Alineado a la derecha: la tinta termina en x */
	text_frame_begin();
	mock_log_clear();
	text_line(392, 4, 0.40f, WHITE, 2, 0, "\xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84"); /* 허윤진 */
	CHECK(mock_log_calls() == 1 && mock_log_call(0)->font == 1, "solo un tramo coreano");
	CHECK(NEAR(max_x1(), 392), "derecha: %.3f", max_x1());

	/* Espacio entre sílabas: el espacio va con la fuente del sistema */
	text_frame_begin();
	mock_log_clear();
	text_line(0, 0, 0.5f, WHITE, 0, 0, "\xEA\xB0\x80 \xEB\x82\x98"); /* 가 나 */
	CHECK(mock_log_calls() == 2 && mock_log_quads() == 2, "가 y 나 sin dibujar el espacio");
	if (mock_log_calls() == 2)
	{
		float gap = mock_log_call(1)->x - mock_log_call(0)->x;
		fontGlyphPos_s gp;
		float          want;

		C2D_FontCalcGlyphPos(s_kor, &gp, C2D_FontGlyphIndexFromCodePoint(s_kor, 0xAC00), 0, 1, 1);
		want = 0.5f * (gp.xAdvance * s_kor_unit + glyph_adv(' ') * s_scale);

		CHECK(NEAR(gap, want), "posición de 나: %.3f vs %.3f", gap, want);
	}

	/* Hangul descompuesto (NFD) se dibuja como una sílaba */
	text_frame_begin();
	mock_log_clear();
	text_line(0, 0, 0.5f, WHITE, 0, 0, "\xE1\x84\x92\xE1\x85\xA5\xE1\x86\xAB"); /* ᄒ ᅥ ᆫ */
	CHECK(mock_log_quads() == 1 && mock_log_quad(0)->cp == 0xD5CC, "NFD -> 헌");
}

/* ------------------------------------------------------------------------ */

static void test_missing_font(const char *romfs)
{
	text_exit();
	mock_c2d_set_romfs("/no/existe");
	text_init();

	text_frame_begin();
	mock_log_clear();
	text_line(0, 0, 0.5f, WHITE, 0, 0, "\xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84");
	CHECK(s_kor_tried && s_kor == NULL, "sin romfs no hay fuente coreana");
	CHECK(mock_log_quads() == 3 && mock_log_quad(0)->font == 0,
			"sin la fuente se dibujan los reemplazos del sistema, como antes");
	CHECK(text_preload("\xEA\xB0\x80"), "y no se vuelve a intentar");

	text_exit();
	mock_c2d_set_romfs(romfs);
	text_init();
}

/* ------------------------------------------------------------------------ */

static void test_fuzz(void)
{
	static const char *tok[] = {
		"a", "Z", " ", "  ", ".", "\xED\x97\x88", "\xEC\x9C\xA4", "\xEC\xA7\x84", "\xEA\xB0\x80",
		"\xED\x9E\xA3", "\xE3\x84\xB1", "\xE3\x86\x8E", "\xE1\x84\x92", "\xE1\x85\xA5",
		"\xE1\x86\xAB", "\xE6\x97\xA5", "\xE2\x80\xA6", "\xC3\xB1", "\xFF", "\xE1\x84", "\xC3",
		"\xF0\x9F\x98\x80", "\n", "\xEF\xBF\xBD", "\xE3\x81\x82",
	};
	char buf[1200];
	int  ntok = (int)(sizeof(tok) / sizeof(tok[0]));

	srand(12345);
	for (int it = 0; it < 30000; it++)
	{
		size_t len = 0;
		int    n = rand() % 260;
		float  size = 0.3f + (rand() % 100) / 100.0f;
		float  maxw = (rand() % 3) ? (float)(rand() % 420) : 0.0f;
		int    align = rand() % 3;
		float  w;

		for (int k = 0; k < n; k++)
		{
			const char *t = tok[rand() % ntok];
			size_t      l = strlen(t);

			if (len + l >= sizeof(buf))
				break;
			memcpy(buf + len, t, l);
			len += l;
		}
		buf[len] = '\0';

		if (it % 40 == 0)
			text_frame_begin();
		mock_log_clear();
		w = text_line((float)(rand() % 400), (float)(rand() % 240), size, WHITE, align, maxw, buf);

		CHECK(isfinite(w) && w >= 0.0f, "ancho inválido");
		if (maxw > 0.0f)
			CHECK(w <= fmaxf(maxw, s_ellipsis_adv * s_scale * size) + 0.01f,
					"ancho %.2f > máximo %.2f", w, maxw);
		if (s_fail > 20)
			return;
	}
	printf("  30000 textos al azar sin errores de memoria\n");
}

/* ------------------------------------------------------------------------ */

static void preview(const char *outdir)
{
	char path[512];
	u32  bg = C2D_Color32(20, 21, 27, 255);
	u32  c2 = C2D_Color32(152, 155, 166, 255), dim = C2D_Color32(98, 101, 112, 255);
	const char *title = "Yes or No (Feat. \xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84 of LE SSERAFIM & Crush)";

	/* Pantalla superior (como ui_draw_top_overlay) */
	mock_canvas(400, 240, bg);
	text_frame_begin();
	text_line(200, 186, 0.58f, WHITE, 1, 380, title);
	text_line(200, 207, 0.46f, c2, 1, 380, "\xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84, Crush");
	{
		float tw = text_line(20, 4, 0.40f, c2, 0, 200, "\xEB\x82\x98\xEC\x9D\x98 \xEB\x85\xB8\xEB\x9E\x98 (My Song)");
		text_line(28 + tw, 4, 0.40f, dim, 0, 290 - tw, "\xEC\x95\x84\xEC\x9D\xB4\xEC\x9C\xA0 IU");
	}
	text_line(392, 4, 0.40f, dim, 2, 0, "3 de 12");
	text_line(200, 120, 0.5f, c2, 1, 380, "Prueba: \xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4 ABC \xE6\x97\xA5\xE6\x9C\xAC \xE3\x84\xB1\xE3\x85\x8F");
	snprintf(path, sizeof(path), "%s/nagare_texto_arriba.ppm", outdir);
	mock_canvas_save(path);

	/* Pantalla inferior: encabezado y filas de la lista */
	mock_canvas(320, 240, bg);
	text_frame_begin();
	text_line(57, 5, 0.56f, WHITE, 0, 258, title);
	text_line(57, 28, 0.44f, c2, 0, 200, "\xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84");
	text_line(314, 29, 0.40f, dim, 2, 0, "1 canci\xC3\xB3n");
	for (int i = 0; i < 5; i++)
	{
		static const char *rows[] = {
			"Yes or No (Feat. \xED\x97\x88\xEC\x9C\xA4\xEC\xA7\x84 of LE SSERAFIM & Crush)",
			"\xEB\xB0\xA4\xED\x8E\xB8\xEC\xA7\x80 (Through the Night)",
			"\xEC\x82\xAC\xEB\x9E\x91\xEC\x9D\xB4 \xEC\x9E\x98 (With Oh Hyuk)",
			"Normal Latin Title",
			"\xE5\xA4\x9C\xE3\x81\xAB\xE9\xA7\x86\xE3\x81\x91\xE3\x82\x8B",
		};
		char num[16];

		snprintf(num, sizeof(num), "%d", i + 1);
		text_line(32, 57 + i * 24, 0.42f, dim, 2, 0, num);
		text_line(40, 56 + i * 24, 0.5f, i == 0 ? C2D_Color32(70, 160, 255, 255) : WHITE, 0, 272,
				rows[i]);
	}
	snprintf(path, sizeof(path), "%s/nagare_texto_abajo.ppm", outdir);
	mock_canvas_save(path);
}

int main(int argc, char **argv)
{
	if (argc != 4)
	{
		fprintf(stderr, "uso: test_text FUENTE_SISTEMA CARPETA_ROMFS CARPETA_SALIDA\n");
		return 2;
	}

	mock_c2d_init(argv[1], argv[2]);
	if (!text_init())
	{
		fprintf(stderr, "text_init falló\n");
		return 1;
	}
	CHECK(!s_sys_hangul, "la fuente de prueba del sistema no trae Hangul");

	test_nfc();
	test_loading();
	test_same_as_citro2d();
	test_mixed();
	test_missing_font(argv[2]);
	test_fuzz();
	preview(argv[3]);
	text_exit();

	if (s_fail)
	{
		printf("%d fallas\n", s_fail);
		return 1;
	}
	printf("OK text.c\n");
	return 0;
}
