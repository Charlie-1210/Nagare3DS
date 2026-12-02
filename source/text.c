/**
 * Nagare3DS - texto (ver text.h).
 *
 * La fuente del sistema de la 3DS trae latín, kana y kanji, pero el coreano
 * (Hangul) solo en las consolas coreanas. Para las demás llevamos
 * romfs:/hangul.bcfnt (Noto Sans CJK KR, convertida con
 * tools/hacer_fuente.py) y cada línea que la necesita se parte en tramos:
 * uno por fuente, cada uno con su C2D_Text, todos sobre la misma línea base.
 * Los textos sin coreano siguen el camino de siempre (draw_text_sys).
 */
#include <3ds.h>
#include <citro2d.h>
#include <string.h>

#include "text.h"

#define TEXT_Z       0.5f
#define TEXT_GLYPHS  6144
#define HANGUL_FONT  "romfs:/hangul.bcfnt"
#define MIX_MAX      160 /* caracteres por línea cuando hay coreano */

static C2D_TextBuf s_buf;
static float       s_scale;        /* escala interna de citro2d: 30 / alto de celda */
static float       s_adv[128];     /* avance de los caracteres ASCII */
static float       s_ellipsis_adv;
static float       s_sys_base;     /* línea base del sistema bajo y, a tamaño 1 */

/* Fuente coreana: se carga la primera vez que un texto la necesita. */
static C2D_Font    s_kor;
static bool        s_kor_tried;
static bool        s_sys_hangul;   /* consola coreana: el sistema ya trae Hangul */
static int         s_kor_alter;    /* su glifo de reemplazo (= "no lo tengo") */
static float       s_kor_k;        /* escala extra: el em coreano = el del sistema */
static float       s_kor_unit;     /* avance de la fuente -> píxeles, a tamaño 1 */

enum { F_SYS, F_KOR };

/* ------------------------------------------------------------------------ */
/* Caracteres y fuentes                                                     */
/* ------------------------------------------------------------------------ */

static float glyph_adv_raw(u32 cp)
{
	fontGlyphPos_s gp;

	C2D_FontCalcGlyphPos(NULL, &gp, C2D_FontGlyphIndexFromCodePoint(NULL, cp), 0, 1.0f, 1.0f);
	return gp.xAdvance;
}

static float glyph_adv(u32 cp)
{
	return cp < 128 ? s_adv[cp] : glyph_adv_raw(cp);
}

static u32 next_cp(const char **ps)
{
	const uint8_t *p = (const uint8_t *)*ps;
	uint32_t       cp;
	ssize_t        n = decode_utf8(&cp, p);

	if (n <= 0)
	{
		cp = 0xFFFD;
		n = 1;
	}

	*ps += n;
	return cp;
}

/**
 * Como next_cp, pero junta el Hangul descompuesto (NFD, frecuente en
 * nombres de archivo creados en una Mac): ᄒ + ᅥ -> 허, y 허 + ᆫ -> 헌.
 */
static u32 next_cp_nfc(const char **ps)
{
	u32         cp = next_cp(ps);
	const char *q = *ps;
	u32         n;

	if (cp >= 0x1100 && cp <= 0x1112) /* consonante inicial */
	{
		n = next_cp(&q);
		if (n < 0x1161 || n > 0x1175) /* sin vocal detrás: se queda suelta */
			return cp;
		cp = 0xAC00 + ((cp - 0x1100) * 21 + (n - 0x1161)) * 28;
		*ps = q;
	}

	if (cp >= 0xAC00 && cp <= 0xD7A3 && (cp - 0xAC00) % 28 == 0) /* sílaba sin final */
	{
		q = *ps;
		n = next_cp(&q);
		if (n >= 0x11A8 && n <= 0x11C2) /* consonante final */
		{
			cp += n - 0x11A7;
			*ps = q;
		}
	}

	return cp;
}

/* Lo que trae hangul.bcfnt: letras sueltas (ㄱ, ㅏ...) y las 11 172 sílabas. */
static bool hangul_cp(u32 cp)
{
	return (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0x3131 && cp <= 0x318E);
}

static bool sys_has(u32 cp)
{
	FINF_s *fi = C2D_FontGetInfo(NULL);
	int     idx = C2D_FontGlyphIndexFromCodePoint(NULL, cp);

	return idx >= 0 && fi != NULL && idx != fi->alterCharIndex;
}

/** Carga la fuente coreana (una sola vez) y calcula su escala. */
static bool kor_ready(void)
{
	FINF_s        *fi;
	fontGlyphPos_s gp;
	float          sys_em = 0.0f, kor_em;

	if (s_kor_tried)
		return s_kor != NULL;
	s_kor_tried = true;

	s_kor = C2D_FontLoad(HANGUL_FONT);
	if (s_kor == NULL)
		return false; /* sin romfs o sin memoria: se verán "?" como antes */

	fi = C2D_FontGetInfo(s_kor);

	/* citro2d lee el archivo con el CPU y no vacía su caché: sin esto la GPU
	 * podría leer partes de las hojas que aún no llegan a la memoria (sobre
	 * todo con la caché L2 de la New 3DS). */
	GSPGPU_FlushDataCache(fi->tglp->sheetData, (u32)fi->tglp->nSheets * fi->tglp->sheetSize);

	s_kor_alter = fi->alterCharIndex;
	s_kor_unit = 30.0f / fi->tglp->cellHeight; /* la misma cuenta que citro2d */

	/* Hangul y kanji se diseñan sobre el mismo cuadro (em). En la fuente del
	 * sistema el em es el avance de un kanji (日); en hangul.bcfnt lo guarda
	 * tools/hacer_fuente.py como ancho por defecto (sus sílabas avanzan
	 * menos: 0,92 em en Noto Sans CJK KR). */
	if (sys_has(0x65E5))
	{
		C2D_FontCalcGlyphPos(NULL, &gp, C2D_FontGlyphIndexFromCodePoint(NULL, 0x65E5), 0,
				1.0f, 1.0f);
		sys_em = gp.xAdvance * s_scale;
	}
	if (fi->defaultWidth.charWidth > 0)
		kor_em = fi->defaultWidth.charWidth * s_kor_unit;
	else
	{
		C2D_FontCalcGlyphPos(s_kor, &gp, C2D_FontGlyphIndexFromCodePoint(s_kor, 0xAC00), 0,
				1.0f, 1.0f);
		kor_em = gp.xAdvance * s_kor_unit;
	}

	s_kor_k = (sys_em > 0.0f && kor_em > 0.0f) ? sys_em / kor_em : 1.0f;
	if (s_kor_k < 0.6f)
		s_kor_k = 0.6f;
	if (s_kor_k > 1.4f)
		s_kor_k = 1.4f;
	s_kor_unit *= s_kor_k;
	return true;
}

/** Fuente con la que se dibuja un carácter. */
static int font_of(u32 cp)
{
	int idx;

	if (!hangul_cp(cp) || s_sys_hangul || !kor_ready())
		return F_SYS;

	idx = C2D_FontGlyphIndexFromCodePoint(s_kor, cp);
	return (idx >= 0 && idx != s_kor_alter) ? F_KOR : F_SYS;
}

/**
 * ¿La primera línea de s lleva algo que vaya con la fuente coreana?
 * Filtro rápido: todo ese Hangul empieza en UTF-8 con un byte >= 0xE1.
 */
static bool uses_kor(const char *s)
{
	const char *p;

	if (s_sys_hangul)
		return false;

	for (p = s; *p != '\0' && *p != '\n' && (u8)*p < 0xE1; p++)
		;
	if (*p == '\0' || *p == '\n')
		return false;

	while (*s != '\0' && *s != '\n')
		if (font_of(next_cp_nfc(&s)) == F_KOR)
			return true;

	return false;
}

/* ------------------------------------------------------------------------ */
/* Dibujo                                                                   */
/* ------------------------------------------------------------------------ */

static float text_width(const char *s, float size)
{
	float w = 0.0f;

	while (*s && *s != '\n')
		w += glyph_adv(next_cp(&s));

	return w * s_scale * size;
}

/** Texto solo con la fuente del sistema (el caso normal). */
static float draw_text_sys(float x, float y, float size, u32 color, int align, float maxw,
		const char *s)
{
	char        tmp[256];
	const char *str = s;
	float       w = text_width(s, size);
	C2D_Text    t;
	u32         flags = C2D_WithColor;

	if (maxw > 0.0f && w > maxw)
	{
		float       ell = s_ellipsis_adv * s_scale * size;
		float       acc = 0.0f;
		const char *p = s;
		size_t      keep = 0;

		while (*p && *p != '\n')
		{
			const char *before = p;
			float       a = glyph_adv(next_cp(&p)) * s_scale * size;

			if (acc + a + ell > maxw || (size_t)(p - s) > sizeof(tmp) - 4)
			{
				p = before;
				break;
			}

			acc += a;
			keep = (size_t)(p - s);
		}

		while (keep > 0 && s[keep - 1] == ' ')
			keep--;

		memcpy(tmp, s, keep);
		memcpy(tmp + keep, "\xE2\x80\xA6", 4); /* "…" y el NUL */
		str = tmp;
		w = acc + ell;
	}

	if (align == 1)
		flags |= C2D_AlignCenter;
	else if (align == 2)
		flags |= C2D_AlignRight;

	C2D_TextParse(&t, s_buf, str);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, flags, x, y, TEXT_Z, size, size, color);
	return w;
}

struct mix_glyph
{
	u32   cp;
	int   font;
	float adv; /* avance en pantalla */
	float ink; /* borde derecho de la tinta desde la pluma (< 0: sin tinta) */
};

static void mix_measure(struct mix_glyph *g, u32 cp, int font, float size)
{
	C2D_Font       f = font == F_KOR ? s_kor : NULL;
	float          unit = (font == F_KOR ? s_kor_unit : s_scale) * size;
	fontGlyphPos_s gp;

	C2D_FontCalcGlyphPos(f, &gp, C2D_FontGlyphIndexFromCodePoint(f, cp), 0, 1.0f, 1.0f);
	g->cp = cp;
	g->font = font;
	g->adv = gp.xAdvance * unit;
	g->ink = gp.width > 0.0f ? (gp.xOffset + gp.width) * unit : -1.0f;
}

/**
 * Texto con coreano: un tramo por fuente, cada uno con su C2D_Text. Mide,
 * corta con "…" y alinea igual que draw_text_sys.
 */
static float draw_text_mixed(float x, float y, float size, u32 color, int align, float maxw,
		const char *s)
{
	struct mix_glyph g[MIX_MAX + 1];
	char             tmp[(MIX_MAX + 1) * 4 + 1];
	int              n = 0;
	float            w = 0.0f, pen, ink = 0.0f;
	bool             more;

	while (*s != '\0' && *s != '\n' && n < MIX_MAX)
	{
		u32 cp = next_cp_nfc(&s);

		mix_measure(&g[n], cp, font_of(cp), size);
		w += g[n++].adv;
	}
	more = *s != '\0' && *s != '\n';

	if (maxw > 0.0f && (w > maxw || more))
	{
		float ell = s_ellipsis_adv * s_scale * size;
		float acc = 0.0f;
		int   keep = 0;

		while (keep < n && acc + g[keep].adv + ell <= maxw)
			acc += g[keep++].adv;
		while (keep > 0 && g[keep - 1].cp == ' ')
			acc -= g[--keep].adv;

		mix_measure(&g[keep], 0x2026, F_SYS, size); /* "…" */
		n = keep + 1;
		w = acc + ell;
	}

	/* Borde derecho de la tinta, que es lo que usa citro2d para centrar */
	pen = 0.0f;
	for (int i = 0; i < n; i++)
	{
		if (g[i].ink >= 0.0f && pen + g[i].ink > ink)
			ink = pen + g[i].ink;
		pen += g[i].adv;
	}

	if (align == 1)
		x -= ink * 0.5f;
	else if (align == 2)
		x -= ink;

	/* El tramo del sistema se dibuja como siempre (y = arriba de la celda);
	 * el coreano se apoya en la misma línea base. */
	pen = 0.0f;
	for (int i = 0; i < n;)
	{
		int      f = g[i].font;
		float    start = pen;
		char    *o = tmp;
		C2D_Text t;

		for (; i < n && g[i].font == f; i++)
		{
			ssize_t u = encode_utf8((uint8_t *)o, g[i].cp);

			if (u > 0)
				o += u;
			pen += g[i].adv;
		}
		*o = '\0';

		if (f == F_KOR)
		{
			C2D_TextFontParse(&t, s_kor, s_buf, tmp);
			C2D_TextOptimize(&t);
			C2D_DrawText(&t, C2D_WithColor | C2D_AtBaseline, x + start, y + s_sys_base * size,
					TEXT_Z, size * s_kor_k, size * s_kor_k, color);
		}
		else
		{
			C2D_TextParse(&t, s_buf, tmp);
			C2D_TextOptimize(&t);
			C2D_DrawText(&t, C2D_WithColor, x + start, y, TEXT_Z, size, size, color);
		}
	}

	return w;
}

/**
 * Dibuja una línea de texto. Si no cabe en maxw, la corta con "…".
 * align: 0 = izquierda (x es el borde izquierdo), 1 = centro, 2 = derecha.
 * Devuelve el ancho ocupado.
 */
float text_line(float x, float y, float size, u32 color, int align, float maxw,
		const char *s)
{
	if (uses_kor(s))
		return draw_text_mixed(x, y, size, color, align, maxw, s);
	return draw_text_sys(x, y, size, color, align, maxw, s);
}

/* Párrafos con salto de línea automático. Solo para mensajes de la propia
 * app (en español), así que basta la fuente del sistema. */
void text_wrapped(float x, float y, float size, u32 color, float width, const char *s)
{
	C2D_Text t;

	C2D_TextParse(&t, s_buf, s);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, x, y, TEXT_Z, size, size, color, width);
}

/* ------------------------------------------------------------------------ */
/* Inicio y fin                                                             */
/* ------------------------------------------------------------------------ */

bool text_init(void)
{
	FINF_s *finf;

	/* Crear el búfer también carga la fuente del sistema. */
	s_buf = C2D_TextBufNew(TEXT_GLYPHS);
	if (s_buf == NULL)
		return false;

	finf = C2D_FontGetInfo(NULL);
	s_scale = (finf != NULL && finf->tglp != NULL && finf->tglp->cellHeight > 0) ?
		30.0f / finf->tglp->cellHeight : 1.0f;
	s_sys_base = (finf != NULL && finf->tglp != NULL) ? s_scale * finf->tglp->baselinePos : 0.0f;

	for (u32 c = 0; c < 128; c++)
		s_adv[c] = (c >= 32 && c < 127) ? glyph_adv_raw(c) : 0.0f;

	s_ellipsis_adv = glyph_adv_raw(0x2026);
	s_sys_hangul = sys_has(0xAC00) && sys_has(0xD55C); /* 가 y 한 */
	return true;
}

void text_exit(void)
{
	if (s_buf != NULL)
		C2D_TextBufDelete(s_buf);
	s_buf = NULL;

	if (s_kor != NULL)
		C2D_FontFree(s_kor);
	s_kor = NULL;
	s_kor_tried = false;
}

void text_frame_begin(void)
{
	C2D_TextBufClear(s_buf);
}

bool text_preload(const char *s)
{
	if (s_kor_tried || s_sys_hangul)
		return true;

	uses_kor(s); /* carga la fuente si encuentra Hangul que dibujar */
	return s_kor_tried;
}
