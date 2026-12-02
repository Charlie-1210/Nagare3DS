/*
 * Nagare3DS - imitación de la parte de texto de citro2d (ver
 * mock/citro2d.h). C2D_TextFontParseLine, C2D_TextFontParse y C2D_DrawText
 * siguen el código de citro2d paso a paso; los glifos se dibujan de verdad
 * en un lienzo leyendo las hojas de los .bcfnt con bcfnt_read.h.
 */
#include <stdarg.h>

#include <citro2d.h>

#include "bcfnt_read.h"

struct C2D_Font_s
{
	struct bfont bf;
	uint8_t     *data;
	FINF_s       finf;
	TGLP_s       tglp;
	float        textScale;
};

struct mock_glyph
{
	int   sheet;
	float xPos, width;
	u32   lineNo, wordNo, cp;
	float tl, tt, tr, tb;
};

struct C2D_TextBuf_s
{
	size_t             glyphCount, glyphBufSize;
	struct mock_glyph *glyphs;
};

static struct C2D_Font_s s_sys;
static char              s_romfs[512];
static int               s_loads;

static struct mock_call *s_calls;
static int               s_ncalls, s_capcalls;
static struct mock_quad *s_quads;
static int               s_nquads, s_capquads;

static const u8 *s_flush_adr;
static u32       s_flush_size;

static float *s_canvas; /* RGB */
static int    s_cw, s_ch;

static void fill_font(struct C2D_Font_s *f)
{
	memset(&f->finf, 0, sizeof(f->finf));
	memset(&f->tglp, 0, sizeof(f->tglp));
	f->finf.lineFeed = (u8)f->bf.line_feed;
	f->finf.alterCharIndex = (u16)f->bf.alter;
	f->finf.defaultWidth.left = (s8)f->bf.def_left;
	f->finf.defaultWidth.glyphWidth = (u8)f->bf.def_gw;
	f->finf.defaultWidth.charWidth = (u8)f->bf.def_cw;
	f->finf.height = (u8)f->bf.height;
	f->finf.width = (u8)f->bf.width;
	f->finf.ascent = (u8)f->bf.ascent;
	f->finf.tglp = &f->tglp;
	f->tglp.cellWidth = (u8)f->bf.cw;
	f->tglp.cellHeight = (u8)f->bf.ch;
	f->tglp.baselinePos = (u8)f->bf.base;
	f->tglp.maxCharWidth = (u8)f->bf.maxw;
	f->tglp.nSheets = (u16)f->bf.nsheets;
	f->tglp.sheetWidth = (u16)f->bf.sw;
	f->tglp.sheetHeight = (u16)f->bf.sh;
	f->tglp.sheetSize = f->bf.sheet_size;
	f->tglp.sheetData = f->data + f->bf.sheet_data;
	f->tglp.nRows = (u16)f->bf.cols;
	f->tglp.nLines = (u16)f->bf.rows;
	f->textScale = 30.0f / f->bf.ch;
}

static bool load_into(struct C2D_Font_s *f, const char *path)
{
	size_t n;

	f->data = bf_load_file(path, &n);
	if (f->data == NULL)
		return false;
	bf_parse(&f->bf, f->data, n);
	fill_font(f);
	return true;
}

void mock_c2d_set_romfs(const char *romfs_dir)
{
	snprintf(s_romfs, sizeof(s_romfs), "%s", romfs_dir);
}

void mock_c2d_init(const char *system_font, const char *romfs_dir)
{
	if (!load_into(&s_sys, system_font))
		bf_die("no se pudo cargar la fuente de sistema de prueba");
	mock_c2d_set_romfs(romfs_dir);
}

static struct C2D_Font_s *F(C2D_Font font)
{
	return font != NULL ? font : &s_sys;
}

C2D_TextBuf C2D_TextBufNew(size_t maxGlyphs)
{
	C2D_TextBuf b = calloc(1, sizeof(*b));

	if (b == NULL)
		return NULL;
	b->glyphs = calloc(maxGlyphs, sizeof(*b->glyphs));
	b->glyphBufSize = maxGlyphs;
	return b;
}

void C2D_TextBufDelete(C2D_TextBuf buf)
{
	if (buf != NULL)
		free(buf->glyphs);
	free(buf);
}

void C2D_TextBufClear(C2D_TextBuf buf)
{
	buf->glyphCount = 0;
}

C2D_Font C2D_FontLoad(const char *filename)
{
	struct C2D_Font_s *f = calloc(1, sizeof(*f));
	char               path[1024];

	if (f == NULL)
		return NULL;
	if (strncmp(filename, "romfs:/", 7) == 0)
		snprintf(path, sizeof(path), "%s/%s", s_romfs, filename + 7);
	else
		snprintf(path, sizeof(path), "%s", filename);

	if (!load_into(f, path))
	{
		free(f);
		return NULL;
	}
	s_loads++;
	return f;
}

void C2D_FontFree(C2D_Font font)
{
	if (font != NULL)
		free(font->data);
	free(font);
}

FINF_s *C2D_FontGetInfo(C2D_Font font)
{
	return &F(font)->finf;
}

int C2D_FontGlyphIndexFromCodePoint(C2D_Font font, u32 codepoint)
{
	return bf_glyph_index(&F(font)->bf, codepoint);
}

/* fontCalcGlyphPos de libctru */
void C2D_FontCalcGlyphPos(C2D_Font font, fontGlyphPos_s *out, int glyphIndex, u32 flags,
		float scaleX, float scaleY)
{
	const struct bfont *bf = &F(font)->bf;
	struct bf_cwi       w = bf_char_width(bf, glyphIndex);
	struct bf_gpos      p = bf_glyph_pos(bf, glyphIndex);

	(void)flags;
	(void)scaleY;
	out->sheetIndex = p.sheet;
	out->xOffset = scaleX * w.left;
	out->xAdvance = scaleX * w.cw;
	out->width = scaleX * w.gw;
	out->texcoord.left = p.left;
	out->texcoord.top = p.top;
	out->texcoord.right = p.right;
	out->texcoord.bottom = p.bottom;
}

/* C2D_TextFontParseLine de citro2d (más el código, para las pruebas) */
static const char *parse_line(C2D_Text *text, C2D_Font font, C2D_TextBuf buf, const char *str,
		u32 lineNo)
{
	const uint8_t *p = (const uint8_t *)str;
	u32            wordNum = 0;
	bool           lastWasWhitespace = true;

	text->font = font;
	text->buf = buf;
	text->begin = buf->glyphCount;
	text->width = 0.0f;

	while (buf->glyphCount < buf->glyphBufSize)
	{
		uint32_t       code;
		ssize_t        units = decode_utf8(&code, p);
		fontGlyphPos_s gd;

		if (units == -1)
		{
			code = 0xFFFD;
			units = 1;
		}
		else if (code == 0 || code == '\n')
			break;
		p += units;

		C2D_FontCalcGlyphPos(font, &gd, C2D_FontGlyphIndexFromCodePoint(font, code), 0, 1.0f, 1.0f);
		if (gd.width > 0.0f)
		{
			struct mock_glyph *g = &buf->glyphs[buf->glyphCount++];

			g->sheet = gd.sheetIndex;
			g->xPos = text->width + gd.xOffset;
			g->lineNo = lineNo;
			g->wordNo = wordNum;
			g->width = gd.width;
			g->cp = code;
			g->tl = gd.texcoord.left;
			g->tt = gd.texcoord.top;
			g->tr = gd.texcoord.right;
			g->tb = gd.texcoord.bottom;
			lastWasWhitespace = false;
		}
		else if (!lastWasWhitespace)
		{
			wordNum++;
			lastWasWhitespace = true;
		}
		text->width += gd.xAdvance;
	}

	if (!lastWasWhitespace)
		wordNum++;

	text->end = buf->glyphCount;
	text->width *= F(font)->textScale;
	text->lines = 1;
	text->words = wordNum;
	return (const char *)p;
}

const char *C2D_TextFontParse(C2D_Text *text, C2D_Font font, C2D_TextBuf buf, const char *str)
{
	text->font = font;
	text->buf = buf;
	text->begin = buf->glyphCount;
	text->width = 0.0f;
	text->words = 0;
	text->lines = 0;

	for (;;)
	{
		C2D_Text temp;

		str = parse_line(&temp, font, buf, str, text->lines++);
		text->words += temp.words;
		if (temp.width > text->width)
			text->width = temp.width;
		if (!str || *str != '\n')
			break;
		str++;
	}

	text->end = buf->glyphCount;
	return str;
}

const char *C2D_TextParse(C2D_Text *text, C2D_TextBuf buf, const char *str)
{
	return C2D_TextFontParse(text, NULL, buf, str);
}

void C2D_TextOptimize(const C2D_Text *text)
{
	(void)text; /* solo cambia el orden de dibujo */
}

static void put_quad(const struct C2D_Font_s *f, const struct mock_glyph *g, float qx0, float qy0,
		float qx1, float qy1, u32 color)
{
	float r = (color & 0xFF) / 255.0f, gg = ((color >> 8) & 0xFF) / 255.0f;
	float b = ((color >> 16) & 0xFF) / 255.0f, a = ((color >> 24) & 0xFF) / 255.0f;

	if (s_canvas == NULL || qx1 <= qx0 || qy1 <= qy0)
		return;

	for (int y = (int)floorf(qy0); y < (int)ceilf(qy1); y++)
	{
		float cy = y + 0.5f;

		if (y < 0 || y >= s_ch || cy < qy0 || cy >= qy1)
			continue;
		for (int x = (int)floorf(qx0); x < (int)ceilf(qx1); x++)
		{
			float  cx = x + 0.5f, u, v, al;
			float *px;

			if (x < 0 || x >= s_cw || cx < qx0 || cx >= qx1)
				continue;
			u = g->tl + (cx - qx0) / (qx1 - qx0) * (g->tr - g->tl);
			v = g->tt + (cy - qy0) / (qy1 - qy0) * (g->tb - g->tt);
			al = bf_sample(&f->bf, g->sheet, u, v, 1) * a;
			px = &s_canvas[((size_t)y * s_cw + x) * 3];
			px[0] = px[0] * (1 - al) + r * al;
			px[1] = px[1] * (1 - al) + gg * al;
			px[2] = px[2] * (1 - al) + b * al;
		}
	}
}

/* C2D_DrawText de citro2d, sin C2D_WordWrap ni C2D_AlignJustified */
void C2D_DrawText(const C2D_Text *text, u32 flags, float x, float y, float z, float scaleX,
		float scaleY, ...)
{
	const struct C2D_Font_s *f = F(text->font);
	struct mock_glyph       *begin = &text->buf->glyphs[text->begin];
	struct mock_glyph       *end = &text->buf->glyphs[text->end];
	float                    widths[64] = { 0 };
	float                    glyphH, dispY;
	u32                      color = 0xFF000000;
	va_list                  va;
	struct mock_call        *call;

	(void)z;
	if (text->words == 0)
		return;

	scaleX *= f->textScale;
	scaleY *= f->textScale;
	glyphH = scaleY * f->bf.ch;
	dispY = ceilf(scaleY * f->bf.line_feed);

	va_start(va, scaleY);
	if (flags & C2D_AtBaseline)
		y -= scaleY * f->bf.base;
	if (flags & C2D_WithColor)
		color = va_arg(va, u32);
	if (flags & C2D_WordWrap)
		(void)va_arg(va, double);
	va_end(va);

	if (text->lines > 64)
		bf_die("demasiadas líneas para la imitación");
	for (struct mock_glyph *g = begin; g != end; g++)
		if (g->xPos + g->width > widths[g->lineNo])
			widths[g->lineNo] = g->xPos + g->width;

	if (s_ncalls == s_capcalls)
	{
		s_capcalls = s_capcalls ? s_capcalls * 2 : 64;
		s_calls = realloc(s_calls, (size_t)s_capcalls * sizeof(*s_calls));
	}
	call = &s_calls[s_ncalls++];
	call->font = text->font != NULL;
	call->flags = flags;
	call->x = x;
	call->y = y;
	call->sx = scaleX;
	call->sy = scaleY;
	call->first = s_nquads;
	call->count = 0;

	for (struct mock_glyph *g = begin; g != end; g++)
	{
		float gx, gy = y + dispY * g->lineNo;

		switch (flags & C2D_AlignMask)
		{
		case C2D_AlignRight:
			gx = x + scaleX * (g->xPos - widths[g->lineNo]);
			break;
		case C2D_AlignCenter:
			gx = x + scaleX * (g->xPos - widths[g->lineNo] / 2);
			break;
		default:
			gx = x + scaleX * g->xPos;
			break;
		}

		if (s_nquads == s_capquads)
		{
			s_capquads = s_capquads ? s_capquads * 2 : 256;
			s_quads = realloc(s_quads, (size_t)s_capquads * sizeof(*s_quads));
		}
		s_quads[s_nquads].x0 = gx;
		s_quads[s_nquads].y0 = gy;
		s_quads[s_nquads].x1 = gx + scaleX * g->width;
		s_quads[s_nquads].y1 = gy + glyphH;
		s_quads[s_nquads].font = text->font != NULL;
		s_quads[s_nquads].cp = g->cp;
		s_quads[s_nquads].base_y = gy + scaleY * f->bf.base;
		s_nquads++;
		call->count++;

		put_quad(f, g, gx, gy, gx + scaleX * g->width, gy + glyphH, color);
	}
}

Result GSPGPU_FlushDataCache(const void *adr, u32 size)
{
	s_flush_adr = adr;
	s_flush_size = size;
	return 0;
}

bool mock_flushed(const void *adr, u32 size)
{
	const u8 *a = adr;

	return s_flush_adr != NULL && a >= s_flush_adr && a + size <= s_flush_adr + s_flush_size;
}

void mock_log_clear(void)
{
	s_ncalls = 0;
	s_nquads = 0;
}

int mock_log_calls(void)
{
	return s_ncalls;
}

const struct mock_call *mock_log_call(int i)
{
	return &s_calls[i];
}

int mock_log_quads(void)
{
	return s_nquads;
}

const struct mock_quad *mock_log_quad(int i)
{
	return &s_quads[i];
}

int mock_loads(void)
{
	return s_loads;
}

void mock_canvas(int w, int h, u32 bg)
{
	free(s_canvas);
	s_cw = w;
	s_ch = h;
	s_canvas = malloc((size_t)w * h * 3 * sizeof(float));
	for (int i = 0; i < w * h; i++)
	{
		s_canvas[i * 3 + 0] = (bg & 0xFF) / 255.0f;
		s_canvas[i * 3 + 1] = ((bg >> 8) & 0xFF) / 255.0f;
		s_canvas[i * 3 + 2] = ((bg >> 16) & 0xFF) / 255.0f;
	}
}

void mock_canvas_save(const char *ppm_path)
{
	FILE *fp = fopen(ppm_path, "wb");

	if (fp == NULL)
		bf_die("no se pudo guardar el lienzo");
	fprintf(fp, "P6\n%d %d\n255\n", s_cw, s_ch);
	for (int i = 0; i < s_cw * s_ch * 3; i++)
		fputc((int)lroundf(s_canvas[i] * 255.0f), fp);
	fclose(fp);
}
