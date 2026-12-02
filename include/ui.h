/**
 * Nagare3DS - interfaz 2D (citro2d): textos sobre el carrusel, pantalla
 * inferior con la lista de canciones y controles táctiles.
 */
#ifndef NAGARE_UI_H
#define NAGARE_UI_H

#include <stdbool.h>
#include <citro2d.h>

#include "library.h"

/* Geometría de la pantalla inferior (320x240) */
#define UI_HEADER_H   52
#define UI_ROW_H      24
#define UI_LIST_Y     UI_HEADER_H
#define UI_LIST_ROWS  6
#define UI_FOOTER_Y   (UI_LIST_Y + UI_ROW_H * UI_LIST_ROWS) /* 196 */

enum ui_button
{
	UI_BTN_NONE = 0,
	UI_BTN_PREV,
	UI_BTN_PLAY,
	UI_BTN_NEXT
};

struct ui_state
{
	const struct library *lib;

	float pos;         /* posición animada del carrusel */
	int   sel;         /* álbum seleccionado (destino de la animación) */
	int   cursor;      /* pista resaltada en la lista */
	float list_scroll; /* primera fila visible (animada, puede ser fracción) */

	int   play_album;  /* -1 = nada */
	int   play_track;
	bool  paused;
	float elapsed;
	float total;

	const char *toast;   /* mensaje temporal (o NULL) */
	bool        confirm; /* diálogo "¿reescanear?" abierto */
};

bool ui_init(void);
void ui_exit(void);

/** Llamar al inicio de cada cuadro (limpia el texto del cuadro anterior). */
void ui_frame_begin(void);

/**
 * Tras cargar la biblioteca: si algún título o artista está en coreano,
 * carga ya la fuente de Hangul (romfs:/hangul.bcfnt) para no hacerlo a
 * mitad de una animación. Si no, no gasta memoria en ella.
 */
void ui_prepare_library(const struct library *lib);

/* Pantalla superior: fondo (antes del carrusel) y textos (después). */
void ui_draw_top_background(void);
void ui_draw_top_overlay(const struct ui_state *st);

/* Pantalla inferior completa. */
void ui_draw_bottom(const struct ui_state *st);

/* Pantallas sencillas: escaneo, biblioteca vacía... */
void ui_draw_message_top(const char *title, const char *line1, const char *line2);
void ui_draw_message_bottom(const char *text);

/* Táctil */
int  ui_hit_row(const struct ui_state *st, int px, int py); /* pista o -1 */
int  ui_hit_button(int px, int py);                         /* enum ui_button */

#endif
