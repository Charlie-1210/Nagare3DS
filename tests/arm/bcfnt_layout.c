/*
 * Nagare3DS - comprueba al compilar para ARM que las posiciones que usan
 * tools/hacer_fuente.py y tests/host/test_bcfnt.c son las de los structs
 * reales de libctru (font.h). No genera código.
 */
#include <3ds.h>
#include <stddef.h>

#define AT(type, field, off) \
	_Static_assert(offsetof(type, field) == (off), #type "." #field " no está en " #off)

_Static_assert(sizeof(charWidthInfo_s) == 3, "charWidthInfo_s mide 3 bytes");
_Static_assert(sizeof(FINF_s) == 0x20, "FINF_s mide 0x20 bytes");
_Static_assert(GPU_A4 == 0xB, "GPU_A4 vale 0xB");

AT(CFNT_s, finf, 0x14);
AT(FINF_s, lineFeed, 0x09);
AT(FINF_s, alterCharIndex, 0x0A);
AT(FINF_s, defaultWidth, 0x0C);
AT(FINF_s, encoding, 0x0F);
AT(FINF_s, tglp, 0x10);
AT(FINF_s, cwdh, 0x14);
AT(FINF_s, cmap, 0x18);
AT(FINF_s, height, 0x1C);
AT(FINF_s, width, 0x1D);
AT(FINF_s, ascent, 0x1E);
AT(TGLP_s, cellHeight, 0x01);
AT(TGLP_s, baselinePos, 0x02);
AT(TGLP_s, maxCharWidth, 0x03);
AT(TGLP_s, sheetSize, 0x04);
AT(TGLP_s, nSheets, 0x08);
AT(TGLP_s, sheetFmt, 0x0A);
AT(TGLP_s, nRows, 0x0C);
AT(TGLP_s, nLines, 0x0E);
AT(TGLP_s, sheetWidth, 0x10);
AT(TGLP_s, sheetHeight, 0x12);
AT(TGLP_s, sheetData, 0x14);
AT(CWDH_s, endIndex, 0x02);
AT(CWDH_s, next, 0x04);
AT(CWDH_s, widths, 0x08);
AT(CMAP_s, codeEnd, 0x02);
AT(CMAP_s, mappingMethod, 0x04);
AT(CMAP_s, next, 0x08);
AT(CMAP_s, indexOffset, 0x0C);
AT(CMAP_s, indexTable, 0x0C);
AT(CMAP_s, nScanEntries, 0x0C);
AT(CMAP_s, scanEntries, 0x0E);
