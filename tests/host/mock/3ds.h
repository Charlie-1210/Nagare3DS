/*
 * Nagare3DS - imitación mínima de <3ds.h> para probar text.c en la PC.
 * Los structs de fuentes tienen los mismos campos que los de libctru, pero
 * con la disposición nativa de la PC (el archivo se lee aparte, con
 * bcfnt_read.h).
 */
#ifndef MOCK_3DS_H
#define MOCK_3DS_H
#include <3ds/types.h>
#include <3ds/util/utf.h>

typedef s32 Result;

/* Registra lo que se vacía de la caché (ver mock_flushed en citro2d.h) */
Result GSPGPU_FlushDataCache(const void *adr, u32 size);

typedef struct
{
	s8 left;
	u8 glyphWidth;
	u8 charWidth;
} charWidthInfo_s;

typedef struct
{
	u8  cellWidth, cellHeight, baselinePos, maxCharWidth;
	u32 sheetSize;
	u16 nSheets, sheetFmt, nRows, nLines, sheetWidth, sheetHeight;
	u8 *sheetData;
} TGLP_s;

typedef struct
{
	u32             signature, sectionSize;
	u8              fontType, lineFeed;
	u16             alterCharIndex;
	charWidthInfo_s defaultWidth;
	u8              encoding;
	TGLP_s         *tglp;
	void           *cwdh, *cmap;
	u8              height, width, ascent, padding;
} FINF_s;

typedef struct
{
	int   sheetIndex;
	float xOffset, xAdvance, width;
	struct
	{
		float left, top, right, bottom;
	} texcoord;
	struct
	{
		float left, top, right, bottom;
	} vtxcoord;
} fontGlyphPos_s;
#endif
