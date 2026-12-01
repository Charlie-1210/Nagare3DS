/**
 * Nagare3DS - interfaz 2D con citro2d (ver ui.h).
 *
 * Todo se dibuja con la fuente del sistema de la 3DS, que incluye kana y
 * kanji, así que los títulos en japonés se ven bien.
 */
#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "covers.h"
#include "image.h"
#include "ui.h"

#define Z            0.5f
#define TEXT_GLYPHS  6144

/* Colores (se calculan en ui_init) */
static u32 C_BG, C_PANEL, C_LINE, C_TEXT, C_TEXT2, C_DIM, C_ACCENT, C_SEL,
	C_BAR, C_SHADE;

static C2D_TextBuf s_buf;
static float       s_scale;        /* escala interna de citro2d: 30 / alto de celda */
static float       s_adv[128];     /* avance de los caracteres ASCII */
static float       s_ellipsis_adv;

static const Tex3DS_SubTexture s_cover_sub = {
	COVER_SIZE, COVER_SIZE, 0.0f, 1.0f, 1.0f, 0.0f
};

/* ------------------------------------------------------------------------ */
/* Texto                                                                    */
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

static float text_width(const char *s, float size)
{
	float w = 0.0f;

	while (*s && *s != '\n')
		w += glyph_adv(next_cp(&s));

	return w * s_scale * size;
}

/**
 * Dibuja una línea de texto. Si no cabe en maxw, la corta con "…".
 * align: 0 = izquierda (x es el borde izquierdo), 1 = centro, 2 = derecha.
 */
static float draw_text(float x, float y, float size, u32 color, int align, float maxw,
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
	C2D_DrawText(&t, flags, x, y, Z, size, size, color);
	return w;
}

static void draw_wrapped(float x, float y, float size, u32 color, float width, const char *s)
{
	C2D_Text t;

	C2D_TextParse(&t, s_buf, s);
	C2D_TextOptimize(&t);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, x, y, Z, size, size, color, width);
}

static void fmt_time(char *out, size_t n, float secs)
{
	int s = secs > 0 ? (int)secs : 0;

	if (s >= 3600)
		snprintf(out, n, "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
	else
		snprintf(out, n, "%d:%02d", s / 60, s % 60);
}

/* ------------------------------------------------------------------------ */
/* Inicio y fin                                                             */
/* ------------------------------------------------------------------------ */

bool ui_init(void)
{
	FINF_s *finf;

	C_BG = C2D_Color32(17, 18, 22, 255);
	C_PANEL = C2D_Color32(26, 27, 33, 255);
	C_LINE = C2D_Color32(46, 48, 56, 255);
	C_TEXT = C2D_Color32(242, 242, 246, 255);
	C_TEXT2 = C2D_Color32(152, 155, 166, 255);
	C_DIM = C2D_Color32(98, 101, 112, 255);
	C_ACCENT = C2D_Color32(70, 160, 255, 255);
	C_SEL = C2D_Color32(38, 64, 108, 255);
	C_BAR = C2D_Color32(58, 60, 70, 255);
	C_SHADE = C2D_Color32(0, 0, 0, 170);

	/* Crear el búfer también carga la fuente del sistema. */
	s_buf = C2D_TextBufNew(TEXT_GLYPHS);
	if (s_buf == NULL)
		return false;

	finf = C2D_FontGetInfo(NULL);
	s_scale = (finf != NULL && finf->tglp != NULL && finf->tglp->cellHeight > 0) ?
		30.0f / finf->tglp->cellHeight : 1.0f;

	for (u32 c = 0; c < 128; c++)
		s_adv[c] = (c >= 32 && c < 127) ? glyph_adv_raw(c) : 0.0f;

	s_ellipsis_adv = glyph_adv_raw(0x2026);
	return true;
}

void ui_exit(void)
{
	if (s_buf != NULL)
		C2D_TextBufDelete(s_buf);
	s_buf = NULL;
}

void ui_frame_begin(void)
{
	C2D_TextBufClear(s_buf);
}

/* ------------------------------------------------------------------------ */
/* Pantalla superior                                                        */
/* ------------------------------------------------------------------------ */

void ui_draw_top_background(void)
{
	u32 top = C2D_Color32(27, 29, 37, 255);
	u32 black = C2D_Color32(0, 0, 0, 255);

	C2D_DrawRectangle(0, 0, Z, 400, 150, top, top, black, black);
	C2D_DrawRectSolid(0, 150, Z, 400, 90, black);
}

void ui_draw_top_overlay(const struct ui_state *st)
{
	const struct library *lib = st->lib;
	const struct album   *al;
	int                   c;
	float                 frac, a;
	char                  buf[320];

	if (lib->nalbums == 0)
		return;

	c = (int)lroundf(st->pos);
	if (c < 0)
		c = 0;
	if (c >= lib->nalbums)
		c = lib->nalbums - 1;

	al = &lib->albums[c];

	/* El título se desvanece a la mitad del cambio de álbum */
	frac = fabsf(st->pos - (float)c);
	a = 1.0f - frac * 2.4f;
	if (a < 0.0f)
		a = 0.0f;

	draw_text(200, 186, 0.58f, C2D_Color32(242, 242, 246, (u8)(255 * a)), 1, 380, al->title);
	draw_text(200, 207, 0.46f, C2D_Color32(152, 155, 166, (u8)(255 * a)), 1, 380, al->artist);

	if (st->play_album >= 0 && st->play_album < lib->nalbums)
	{
		const struct album *pa = &lib->albums[st->play_album];
		const struct track *tr = &pa->tracks[st->play_track];
		float               tw;

		if (st->paused)
		{
			C2D_DrawRectSolid(9, 6, Z, 2, 8, C_TEXT2);
			C2D_DrawRectSolid(13, 6, Z, 2, 8, C_TEXT2);
		}
		else
			draw_text(8, 4, 0.40f, C_TEXT2, 0, 0, "\u266A"); /* ♪ */

		tw = draw_text(20, 4, 0.40f, C_TEXT2, 0, 200, tr->title);
		draw_text(28 + tw, 4, 0.40f, C_DIM, 0, 290 - tw,
				tr->artist != NULL ? tr->artist : pa->artist);
	}

	snprintf(buf, sizeof(buf), "%d de %d", c + 1, lib->nalbums);
	draw_text(392, 4, 0.40f, C_DIM, 2, 0, buf);
}

void ui_draw_message_top(const char *title, const char *line1, const char *line2)
{
	ui_draw_top_background();
	draw_text(200, 78, 0.8f, C_TEXT, 1, 380, title);
	if (line1 != NULL)
		draw_text(200, 120, 0.5f, C_TEXT2, 1, 380, line1);
	if (line2 != NULL)
		draw_text(200, 142, 0.42f, C_DIM, 1, 380, line2);
}

/* ------------------------------------------------------------------------ */
/* Pantalla inferior                                                        */
/* ------------------------------------------------------------------------ */

/* Mini ecualizador animado para la canción que suena. */
static void draw_eq(float x, float y, bool paused)
{
	float t = (float)(osGetTime() % 100000) / 1000.0f;

	for (int i = 0; i < 3; i++)
	{
		float h = paused ? 4.0f :
			4.0f + 8.0f * (0.5f + 0.5f * sinf(t * (6.0f + i * 1.7f) + i * 1.3f));

		C2D_DrawRectSolid(x + i * 5.0f, y + 12.0f - h, Z, 3.0f, h, C_ACCENT);
	}
}

static void draw_btn_prev(float cx, float cy, u32 c)
{
	C2D_DrawRectSolid(cx - 7, cy - 6, Z, 2, 12, c);
	C2D_DrawTriangle(cx - 5, cy, c, cx + 6, cy - 6, c, cx + 6, cy + 6, c, Z);
}

static void draw_btn_next(float cx, float cy, u32 c)
{
	C2D_DrawRectSolid(cx + 5, cy - 6, Z, 2, 12, c);
	C2D_DrawTriangle(cx + 5, cy, c, cx - 6, cy - 6, c, cx - 6, cy + 6, c, Z);
}

static void draw_btn_play(float cx, float cy, bool playing, u32 c)
{
	if (playing)
	{
		C2D_DrawRectSolid(cx - 5, cy - 7, Z, 4, 14, c);
		C2D_DrawRectSolid(cx + 1, cy - 7, Z, 4, 14, c);
	}
	else
		C2D_DrawTriangle(cx - 5, cy - 7, c, cx + 7, cy, c, cx - 5, cy + 7, c, Z);
}

static void draw_dialog(const char *text, const char *hint)
{
	C2D_DrawRectSolid(0, 0, Z, 320, 240, C_SHADE);
	C2D_DrawRectSolid(16, 52, Z, 288, 136, C_LINE);
	C2D_DrawRectSolid(17, 53, Z, 286, 134, C_PANEL);
	draw_wrapped(30, 64, 0.46f, C_TEXT, 260, text);
	if (hint != NULL)
		draw_text(160, 162, 0.46f, C_TEXT2, 1, 270, hint);
}

void ui_draw_bottom(const struct ui_state *st)
{
	const struct library *lib = st->lib;
	const struct album   *al;
	bool                  playing = st->play_album >= 0;
	bool                  scrollbar;
	char                  buf[320];
	int                   first;
	C3D_Tex              *tex;

	C2D_DrawRectSolid(0, 0, Z, 320, 240, C_BG);

	if (lib->nalbums == 0)
		return;

	al = &lib->albums[st->sel];
	scrollbar = al->ntracks > UI_LIST_ROWS;

	/* 1. Lista (va primero: encabezado y pie la tapan al desplazarse) */
	first = (int)floorf(st->list_scroll);
	if (first < 0)
		first = 0;

	for (int i = first; i < al->ntracks && i <= first + UI_LIST_ROWS; i++)
	{
		const struct track *tr = &al->tracks[i];
		float               y = UI_LIST_Y + ((float)i - st->list_scroll) * UI_ROW_H;
		bool                now = playing && st->play_album == st->sel && st->play_track == i;
		float               maxw = (scrollbar ? 306.0f : 312.0f) - 40.0f;

		if (i == st->cursor)
			C2D_DrawRectSolid(3, y + 1, Z, scrollbar ? 306 : 314, UI_ROW_H - 2, C_SEL);

		if (now)
			draw_eq(19, y + 5, st->paused);
		else
		{
			snprintf(buf, sizeof(buf), "%d", tr->track > 0 ? tr->track : i + 1);
			draw_text(32, y + 5, 0.42f, C_DIM, 2, 0, buf);
		}

		if (tr->artist != NULL)
		{
			/* Compilación: "Título — Artista", con el artista más tenue */
			float tw = draw_text(40, y + 4, 0.5f, now ? C_ACCENT : C_TEXT, 0, maxw * 0.62f,
					tr->title);
			snprintf(buf, sizeof(buf), "  %s", tr->artist);
			draw_text(40 + tw, y + 6, 0.42f, C_DIM, 0, maxw - tw, buf);
		}
		else
			draw_text(40, y + 4, 0.5f, now ? C_ACCENT : C_TEXT, 0, maxw, tr->title);
	}

	if (scrollbar)
	{
		float track_h = UI_ROW_H * UI_LIST_ROWS - 6;
		float h = track_h * UI_LIST_ROWS / al->ntracks;
		float max_scroll = (float)(al->ntracks - UI_LIST_ROWS);
		float y;

		if (h < 12)
			h = 12;

		y = UI_LIST_Y + 3 + (track_h - h) * (st->list_scroll / max_scroll);
		C2D_DrawRectSolid(313, UI_LIST_Y + 3, Z, 3, track_h, C_PANEL);
		C2D_DrawRectSolid(313, y, Z, 3, h, C_BAR);
	}

	/* 2. Encabezado: miniatura, álbum, artista */
	C2D_DrawRectSolid(0, 0, Z, 320, UI_HEADER_H, C_PANEL);
	C2D_DrawRectSolid(0, UI_HEADER_H - 1, Z, 320, 1, C_LINE);

	tex = covers_get(st->sel, NULL);
	if (tex != NULL)
	{
		C2D_Image img = { tex, &s_cover_sub };
		C2D_DrawImageAt(img, 5, 4, Z, NULL, 44.0f / COVER_SIZE, 44.0f / COVER_SIZE);
	}
	else
		C2D_DrawRectSolid(5, 4, Z, 44, 44, C_BAR);

	draw_text(57, 5, 0.56f, C_TEXT, 0, 258, al->title);
	snprintf(buf, sizeof(buf), "%d %s", al->ntracks, al->ntracks == 1 ? "canción" : "canciones");
	{
		float cw = draw_text(314, 29, 0.40f, C_DIM, 2, 0, buf);
		draw_text(57, 28, 0.44f, C_TEXT2, 0, 250 - cw, al->artist);
	}

	/* 3. Pie: lo que suena, tiempo, progreso y botones */
	C2D_DrawRectSolid(0, UI_FOOTER_Y, Z, 320, 240 - UI_FOOTER_Y, C_PANEL);
	C2D_DrawRectSolid(0, UI_FOOTER_Y, Z, 320, 1, C_LINE);

	if (playing && st->play_album < lib->nalbums)
	{
		const struct album *pa = &lib->albums[st->play_album];
		const struct track *tr = &pa->tracks[st->play_track];
		char                t1[16], t2[16];
		float               frac = st->total > 0.0f ? st->elapsed / st->total : 0.0f;

		if (frac > 1.0f)
			frac = 1.0f;

		draw_text(8, 199, 0.46f, C_TEXT, 0, 222, tr->title);

		fmt_time(t1, sizeof(t1), st->elapsed);
		if (st->total > 0.0f)
		{
			fmt_time(t2, sizeof(t2), st->total);
			snprintf(buf, sizeof(buf), "%s / %s", t1, t2);
		}
		else
			snprintf(buf, sizeof(buf), "%s", t1);

		{
			float tw = draw_text(228, 217, 0.40f, C_DIM, 2, 0, buf);
			draw_text(8, 217, 0.40f, C_TEXT2, 0, 214 - tw,
					tr->artist != NULL ? tr->artist : pa->artist);
		}

		C2D_DrawRectSolid(8, 233, Z, 220, 3, C_BAR);
		C2D_DrawRectSolid(8, 233, Z, 220 * frac, 3, C_ACCENT);
	}
	else
	{
		draw_text(8, 200, 0.44f, C_DIM, 0, 222, "Nada en reproducción");
		draw_text(8, 218, 0.40f, C_DIM, 0, 222,
				"\uE000 Reproducir  \uE002 Pausa  \uE004\uE005 Pista");
	}

	{
		u32 c = playing ? C_TEXT : C_DIM;

		draw_btn_prev(250, 218, c);
		draw_btn_play(278, 218, playing && !st->paused, c);
		draw_btn_next(306, 218, c);
	}

	/* 4. Diálogos */
	if (st->confirm)
		draw_dialog("¿Volver a escanear la música?\n\nSe leen otra vez todas las etiquetas "
				"y portadas (útil si cambiaste archivos en la SD).",
				"\uE000 Sí    \uE001 No");
	else if (st->toast != NULL)
		draw_dialog(st->toast, NULL);
}

void ui_draw_message_bottom(const char *text)
{
	C2D_DrawRectSolid(0, 0, Z, 320, 240, C_BG);
	draw_wrapped(16, 18, 0.46f, C_TEXT2, 288, text);
}

/* ------------------------------------------------------------------------ */
/* Táctil                                                                   */
/* ------------------------------------------------------------------------ */

int ui_hit_row(const struct ui_state *st, int px, int py)
{
	const struct album *al;
	int                 i;

	(void)px;

	if (st->lib->nalbums == 0 || py < UI_LIST_Y || py >= UI_FOOTER_Y)
		return -1;

	al = &st->lib->albums[st->sel];
	i = (int)floorf(st->list_scroll + (float)(py - UI_LIST_Y) / UI_ROW_H);
	return (i >= 0 && i < al->ntracks) ? i : -1;
}

int ui_hit_button(int px, int py)
{
	if (py < UI_FOOTER_Y)
		return UI_BTN_NONE;

	if (px >= 236 && px < 264)
		return UI_BTN_PREV;
	if (px >= 264 && px < 292)
		return UI_BTN_PLAY;
	if (px >= 292)
		return UI_BTN_NEXT;

	return UI_BTN_NONE;
}
