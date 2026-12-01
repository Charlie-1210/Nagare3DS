/**
 * ctrflow - control de reproducción.
 *
 * Envuelve el hilo de reproducción original de ctrmus (playback.c) para
 * que la interfaz solo tenga que decir "toca esto", "pausa" o "para".
 */
#ifndef CTRFLOW_PLAYER_H
#define CTRFLOW_PLAYER_H

#include <stdbool.h>

enum player_event
{
	PLAYER_IDLE = 0,     /* no hay nada sonando */
	PLAYER_PLAYING = -2, /* sigue sonando (o en pausa) */
	PLAYER_FINISHED = -1 /* la canción terminó sola */
	/* cualquier valor > 0 es un código de error (errno o los de error.h) */
};

void  player_init(void);
void  player_exit(void);

/** Detiene lo que suene y empieza 'path'. 0 si se pudo crear el hilo. */
int   player_play(const char *path);
void  player_stop(void);

/** Pausa/reanuda. Devuelve true si quedó en pausa. */
bool  player_toggle_pause(void);

bool  player_active(void);
bool  player_paused(void);

/** Revisa el hilo; llamar una vez por cuadro. Ver enum player_event. */
int   player_poll(void);

float player_elapsed(void); /* segundos */
float player_total(void);   /* segundos, 0 si se desconoce */

#endif
