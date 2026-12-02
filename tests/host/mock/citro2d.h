/*
 * Nagare3DS - imitación de la parte de texto de citro2d para las pruebas en
 * la PC (implementada en tests/host/mock_c2d.c). Reproduce la lógica de
 * citro2d (C2D_TextFontParseLine, C2D_DrawText sin ajuste de línea) y
 * dibuja de verdad en un lienzo, leyendo las hojas de los .bcfnt.
 */
#ifndef MOCK_CITRO2D_H
#define MOCK_CITRO2D_H
#include <3ds.h>

typedef struct C2D_Font_s    *C2D_Font;
typedef struct C2D_TextBuf_s *C2D_TextBuf;

typedef struct
{
	C2D_TextBuf buf;
	size_t      begin, end;
	float       width;
	u32         lines, words;
	C2D_Font    font;
} C2D_Text;

enum
{
	C2D_AtBaseline = 1 << 0,
	C2D_WithColor = 1 << 1,
	C2D_AlignLeft = 0 << 2,
	C2D_AlignRight = 1 << 2,
	C2D_AlignCenter = 2 << 2,
	C2D_AlignJustified = 3 << 2,
	C2D_AlignMask = 3 << 2,
	C2D_WordWrap = 1 << 4,
};

static inline u32 C2D_Color32(u8 r, u8 g, u8 b, u8 a)
{
	return r | (g << 8) | (b << 16) | ((u32)a << 24);
}

C2D_TextBuf C2D_TextBufNew(size_t maxGlyphs);
void        C2D_TextBufDelete(C2D_TextBuf buf);
void        C2D_TextBufClear(C2D_TextBuf buf);
C2D_Font    C2D_FontLoad(const char *filename);
void        C2D_FontFree(C2D_Font font);
FINF_s     *C2D_FontGetInfo(C2D_Font font);
int         C2D_FontGlyphIndexFromCodePoint(C2D_Font font, u32 codepoint);
void        C2D_FontCalcGlyphPos(C2D_Font font, fontGlyphPos_s *out, int glyphIndex, u32 flags,
		float scaleX, float scaleY);
const char *C2D_TextParse(C2D_Text *text, C2D_TextBuf buf, const char *str);
const char *C2D_TextFontParse(C2D_Text *text, C2D_Font font, C2D_TextBuf buf, const char *str);
void        C2D_TextOptimize(const C2D_Text *text);
void        C2D_DrawText(const C2D_Text *text, u32 flags, float x, float y, float z,
		float scaleX, float scaleY, ...);

/* --- Solo para las pruebas ---------------------------------------------- */

/* Fuente que hace de "sistema" y carpeta que sustituye a "romfs:/". */
void mock_c2d_init(const char *system_font, const char *romfs_dir);
void mock_c2d_set_romfs(const char *romfs_dir);

/* Cada glifo dibujado (en píxeles de pantalla). */
struct mock_quad
{
	float x0, y0, x1, y1;
	int   font;   /* 0 = sistema, 1 = otra (la coreana) */
	u32   cp;
	float base_y; /* línea base de ese glifo en pantalla */
};

struct mock_call
{
	int   font;
	u32   flags;
	float x, y, sx, sy;
	int   first, count; /* en el registro de glifos */
};

void                    mock_log_clear(void);
int                     mock_log_calls(void);
const struct mock_call *mock_log_call(int i);
int                     mock_log_quads(void);
const struct mock_quad *mock_log_quad(int i);
int                     mock_loads(void); /* veces que se cargó una fuente de romfs */

/* ¿Se vació de la caché todo [adr, adr+size)? */
bool mock_flushed(const void *adr, u32 size);

/* Lienzo RGB donde se dibuja todo */
void mock_canvas(int w, int h, u32 bg);
void mock_canvas_save(const char *ppm_path);
#endif
