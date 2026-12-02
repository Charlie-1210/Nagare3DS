/**
 * Nagare3DS - reproductor de música con Cover Flow para la Nintendo 3DS.
 *
 * Fork de ctrmus - 3DS Music Player, Copyright (C) 2016 Mahyar Koshkouei.
 * Se conserva su motor de reproducción (playback.c y los decodificadores);
 * la interfaz de consola se reemplazó por un Cover Flow en 3D.
 *
 * This program comes with ABSOLUTELY NO WARRANTY and is free software. You are
 * welcome to redistribute it under certain conditions; for details see the
 * LICENSE file.
 */
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "coverflow.h"
#include "covers.h"
#include "error.h"
#include "flowlayout.h"
#include "library.h"
#include "player.h"
#include "ui.h"

#define MUSIC_DIR   "sdmc:/music"
#define APP_DIR     "sdmc:/3ds/Nagare3DS"
#define OLD_APP_DIR "sdmc:/3ds/ctrflow"   /* nombre anterior del proyecto */
#define TAGS_CACHE  APP_DIR "/tags.bin"
#define COVER_CACHE APP_DIR "/covers"
#define STATE_FILE  APP_DIR "/state.txt"

#define TRANSFER_FLAGS(scale) \
	(GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
	 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
	 GX_TRANSFER_SCALING(scale))
#define DISPLAY_TRANSFER_FLAGS TRANSFER_FLAGS(GX_TRANSFER_SCALE_NO)

/* Antialiasing de la pantalla de arriba: se dibuja con el doble de líneas
 * (el búfer de la GPU va girado: 480x400 en vez de 240x400) y al copiarlo a
 * la pantalla el hardware promedia cada par. Suaviza los bordes inclinados de
 * las portadas laterales y de sus reflejos. Si no alcanza la VRAM, se usa la
 * resolución normal. */
#define TOP_AA_WIDTH 480

static const char *MSG_DSP =
	"No se pudo iniciar el audio: falta el firmware del DSP.\n\n"
	"Abre el menú Rosalina (L + Abajo + SELECT), entra a "
	"Miscellaneous options > Dump DSP firmware y vuelve a abrir Nagare.";

static const char *MSG_EMPTY =
	"No encontré música en la SD.\n\n"
	"Copia tus álbumes a la carpeta /music de la tarjeta SD, de "
	"preferencia así:\n  /music/Artista/Álbum/canciones\n\n"
	"Formatos: MP3, FLAC, OGG, Opus y WAV. La portada se toma de la "
	"imagen embebida o de un cover.jpg / folder.jpg en la carpeta.\n\n"
	"SELECT: volver a buscar    START: salir";

static C3D_RenderTarget *s_top[2];
static C3D_RenderTarget *s_bottom;
static struct library    s_lib;
static struct ui_state   st;
static bool              s_covers_ok;

static char  s_toast_buf[400];
static u64   s_toast_until;
static int   s_fail_streak;
static float s_scroll_target;
static float s_cp_accum;
static bool  s_cp_active;

enum touch_mode { T_NONE, T_TAP, T_SCRUB, T_SCROLL };

static struct
{
	enum touch_mode mode;
	int             x0, y0, x, y;
	int             base_sel;
	float           base_scroll;
} s_touch;

/* ------------------------------------------------------------------------ */
/* Utilidades                                                               */
/* ------------------------------------------------------------------------ */

static int clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static void toast(const char *msg, u32 ms)
{
	snprintf(s_toast_buf, sizeof(s_toast_buf), "%s", msg);
	st.toast = s_toast_buf;
	s_toast_until = osGetTime() + ms;
}

static float max_scroll(void)
{
	int n;

	if (s_lib.nalbums == 0)
		return 0.0f;

	n = s_lib.albums[st.sel].ntracks - UI_LIST_ROWS;
	return n > 0 ? (float)n : 0.0f;
}

/* Desplaza la lista lo justo para que se vea la pista del cursor. */
static void scroll_to_cursor(void)
{
	if (st.cursor < s_scroll_target)
		s_scroll_target = (float)st.cursor;
	if (st.cursor > s_scroll_target + UI_LIST_ROWS - 1)
		s_scroll_target = (float)(st.cursor - (UI_LIST_ROWS - 1));

	s_scroll_target = clampf(s_scroll_target, 0.0f, max_scroll());
}

static void select_album(int a)
{
	if (s_lib.nalbums == 0)
		return;

	a = clampi(a, 0, s_lib.nalbums - 1);
	if (a == st.sel)
		return;

	st.sel = a;
	st.cursor = (a == st.play_album) ? st.play_track : 0;
	s_scroll_target = 0.0f;
	scroll_to_cursor();
	st.list_scroll = s_scroll_target; /* al cambiar de álbum, sin animación */
}

/* ------------------------------------------------------------------------ */
/* Reproducción                                                             */
/* ------------------------------------------------------------------------ */

static void play_track(int album, int track)
{
	const struct album *al;

	if (album < 0 || album >= s_lib.nalbums)
		return;

	al = &s_lib.albums[album];
	if (track < 0 || track >= al->ntracks)
		return;

	if (player_play(al->tracks[track].path) != 0)
	{
		toast("No se pudo iniciar la reproducción.", 2500);
		return;
	}

	st.play_album = album;
	st.play_track = track;
	st.paused = false;

	if (st.sel == album)
	{
		st.cursor = track;
		scroll_to_cursor();
	}
}

static void stop_all(void)
{
	player_stop();
	st.play_album = -1;
	st.play_track = -1;
	st.paused = false;
	st.elapsed = 0.0f;
	st.total = 0.0f;
}

/* user: lo pidió el usuario (en la última canción no hace nada). */
static void next_track(bool user)
{
	const struct album *al;

	if (st.play_album < 0)
		return;

	al = &s_lib.albums[st.play_album];
	if (st.play_track + 1 < al->ntracks)
		play_track(st.play_album, st.play_track + 1);
	else if (!user)
		stop_all();
}

static void prev_track(void)
{
	if (st.play_album < 0)
		return;

	/* Como en el iPod: si ya avanzó un poco, vuelve al inicio de la canción */
	if (player_elapsed() > 3.0f || st.play_track == 0)
		play_track(st.play_album, st.play_track);
	else
		play_track(st.play_album, st.play_track - 1);
}

static void handle_player_events(void)
{
	int ev = player_poll();

	if (ev == PLAYER_FINISHED)
	{
		s_fail_streak = 0;
		next_track(false);
	}
	else if (ev > 0)
	{
		if (ev == NDSP_INIT_FAIL)
		{
			stop_all();
			toast(MSG_DSP, 9000);
		}
		else if (++s_fail_streak < 3)
		{
			toast("No se pudo reproducir esta canción (formato no soportado o archivo "
					"dañado). Pasando a la siguiente...", 2500);
			next_track(false);
		}
		else
		{
			s_fail_streak = 0;
			stop_all();
			toast("No se pudieron reproducir varias canciones seguidas.", 3000);
		}
	}

	st.paused = player_paused();
	if (st.play_album >= 0)
	{
		st.elapsed = player_elapsed();
		st.total = player_total();
	}
}

/* ------------------------------------------------------------------------ */
/* Dibujo                                                                   */
/* ------------------------------------------------------------------------ */

static C3D_RenderTarget *create_top_target(gfx3dSide_t side)
{
	C3D_RenderTarget *t = C3D_RenderTargetCreate(TOP_AA_WIDTH, 400, GPU_RB_RGBA8, GPU_RB_DEPTH16);

	if (t != NULL)
	{
		C3D_RenderTargetSetOutput(t, GFX_TOP, side, TRANSFER_FLAGS(GX_TRANSFER_SCALE_X));
		return t;
	}

	t = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH16);
	if (t != NULL)
		C3D_RenderTargetSetOutput(t, GFX_TOP, side, DISPLAY_TRANSFER_FLAGS);

	return t;
}

/* Como C2D_SceneBegin, pero el área de dibujo siempre mide 400x240 aunque el
 * búfer tenga el doble de líneas por el antialiasing. */
static void top_scene_begin(C3D_RenderTarget *target)
{
	C2D_SceneBegin(target);
	C2D_SceneSize(240, 400, true);
}

static void draw_top(C3D_RenderTarget *target, float iod)
{
	C2D_TargetClear(target, C2D_Color32(0, 0, 0, 255));
	top_scene_begin(target);
	ui_draw_top_background();

	if (s_lib.nalbums > 0)
	{
		/* citro3d directo para el carrusel, luego de vuelta a citro2d */
		C2D_Flush();
		coverflow_draw(st.pos, s_lib.nalbums, iod);
		C2D_Prepare();
		top_scene_begin(target);
		ui_draw_top_overlay(&st);
	}
	else
		ui_draw_message_top("Sin música", "Revisa la pantalla de abajo", NULL);

	C2D_Flush();
}

static void render_frame(void)
{
	float slider = osGet3DSliderState();
	float iod = slider * FLOW_IOD_MAX;

	C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

	/* Justo después de FrameBegin la GPU está libre: momento de subir
	 * las portadas que terminó de cargar el hilo. */
	if (s_covers_ok)
		covers_update(st.sel);

	ui_frame_begin();

	draw_top(s_top[0], -iod);
	if (iod > 0.0f)
		draw_top(s_top[1], iod);

	C2D_TargetClear(s_bottom, C2D_Color32(17, 18, 22, 255));
	C2D_SceneBegin(s_bottom);
	if (s_lib.nalbums > 0)
		ui_draw_bottom(&st);
	else
		ui_draw_message_bottom(MSG_EMPTY);

	C3D_FrameEnd(0);
}

/* Pantalla simple (se usa mientras se escanea la música). */
static void render_message(const char *title, const char *l1, const char *l2, const char *bottom)
{
	C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
	ui_frame_begin();

	for (int eye = 0; eye < 2; eye++)
	{
		C2D_TargetClear(s_top[eye], C2D_Color32(0, 0, 0, 255));
		top_scene_begin(s_top[eye]);
		ui_draw_message_top(title, l1, l2);
	}

	C2D_TargetClear(s_bottom, C2D_Color32(17, 18, 22, 255));
	C2D_SceneBegin(s_bottom);
	ui_draw_message_bottom(bottom);
	C3D_FrameEnd(0);
}

/* ------------------------------------------------------------------------ */
/* Biblioteca                                                               */
/* ------------------------------------------------------------------------ */

static void scan_progress(void *user, int tracks, const char *dir)
{
	u64 *last = user;
	u64  now = osGetTime();
	char line[64];

	if (now - *last < 120)
		return; /* ~8 cuadros por segundo bastan */

	*last = now;
	snprintf(line, sizeof(line), "%d canciones encontradas", tracks);
	render_message("Buscando música...", line, dir,
			"La primera vez tarda un poco: las etiquetas se guardan en caché y los "
			"siguientes arranques son rápidos.");
}

static void load_state(void)
{
	FILE              *f = fopen(STATE_FILE, "r");
	unsigned long long key;

	if (f == NULL)
		return;

	if (fscanf(f, "%llx", &key) == 1)
	{
		int i = library_find_key(&s_lib, (uint64_t)key);

		if (i >= 0)
		{
			st.sel = i;
			st.pos = (float)i;
		}
	}

	fclose(f);
}

static void save_state(void)
{
	FILE *f;

	if (s_lib.nalbums == 0 || (f = fopen(STATE_FILE, "w")) == NULL)
		return;

	fprintf(f, "%016llx\n", (unsigned long long)s_lib.albums[st.sel].key);
	fclose(f);
}

/* Antes el proyecto se llamaba ctrflow y guardaba sus datos en otra carpeta:
 * se mudan la caché de etiquetas, las portadas y el último álbum para no
 * escanear todo de nuevo. Solo se mueve lo que aún no existe en la nueva. */
static void migrate_one(const char *from, const char *to)
{
	struct stat st;

	if (stat(from, &st) == 0 && stat(to, &st) != 0)
		rename(from, to);
}

static void migrate_old_data(void)
{
	migrate_one(OLD_APP_DIR "/tags.bin", TAGS_CACHE);
	migrate_one(OLD_APP_DIR "/state.txt", STATE_FILE);
	migrate_one(OLD_APP_DIR "/covers", COVER_CACHE);
}

static void load_library(bool rescan)
{
	u64 last = 0;

	stop_all();

	if (s_covers_ok)
		covers_exit();
	s_covers_ok = false;

	library_free(&s_lib);
	if (rescan)
		covers_clear_disk_cache(COVER_CACHE);

	render_message("Buscando música...", "", MUSIC_DIR, "");
	library_scan(&s_lib, MUSIC_DIR, TAGS_CACHE, rescan, scan_progress, &last);
	ui_prepare_library(&s_lib);

	memset(&st, 0, sizeof(st));
	st.lib = &s_lib;
	st.play_album = -1;
	st.play_track = -1;
	s_scroll_target = 0.0f;

	if (s_lib.nalbums > 0)
		s_covers_ok = covers_init(&s_lib, COVER_CACHE);
}

/* ------------------------------------------------------------------------ */
/* Entrada                                                                  */
/* ------------------------------------------------------------------------ */

static void handle_touch(u32 kDown, u32 kHeld, u32 kUp)
{
	touchPosition tp;

	if (kDown & KEY_TOUCH)
	{
		hidTouchRead(&tp);
		s_touch.mode = T_TAP;
		s_touch.x0 = s_touch.x = tp.px;
		s_touch.y0 = s_touch.y = tp.py;
		s_touch.base_sel = st.sel;
		s_touch.base_scroll = st.list_scroll;
		return;
	}

	if ((kHeld & KEY_TOUCH) && s_touch.mode != T_NONE)
	{
		int dx, dy;

		hidTouchRead(&tp);
		s_touch.x = tp.px;
		s_touch.y = tp.py;
		dx = s_touch.x - s_touch.x0;
		dy = s_touch.y - s_touch.y0;

		/* Decide qué gesto es en cuanto el dedo se mueve un poco */
		if (s_touch.mode == T_TAP && s_touch.y0 < UI_FOOTER_Y)
		{
			if (abs(dx) > 10 && abs(dx) > abs(dy))
				s_touch.mode = T_SCRUB;
			else if (abs(dy) > 8 && s_touch.y0 >= UI_LIST_Y)
				s_touch.mode = T_SCROLL;
		}

		if (s_touch.mode == T_SCRUB)
		{
			/* Arrastrar a la izquierda avanza, como hojear discos */
			select_album(s_touch.base_sel - (int)lroundf((float)dx / 28.0f));
		}
		else if (s_touch.mode == T_SCROLL)
		{
			st.list_scroll = clampf(s_touch.base_scroll - (float)dy / UI_ROW_H, 0.0f,
					max_scroll());
			s_scroll_target = st.list_scroll;
		}
		return;
	}

	if ((kUp & KEY_TOUCH) && s_touch.mode != T_NONE)
	{
		if (s_touch.mode == T_TAP)
		{
			if (s_touch.y0 >= UI_FOOTER_Y)
			{
				switch (ui_hit_button(s_touch.x0, s_touch.y0))
				{
					case UI_BTN_PREV:
						prev_track();
						break;
					case UI_BTN_NEXT:
						next_track(true);
						break;
					case UI_BTN_PLAY:
						if (player_active())
							player_toggle_pause();
						else
							play_track(st.sel, st.cursor);
						break;
					default:
						break;
				}
			}
			else
			{
				int row = ui_hit_row(&st, s_touch.x0, s_touch.y0);

				if (row >= 0)
				{
					st.cursor = row;
					play_track(st.sel, row);
				}
			}
		}

		s_touch.mode = T_NONE;
	}
}

/* Devuelve true si hay que reescanear la biblioteca. */
static bool handle_input(u32 kDown, u32 kHeld, u32 kUp, u32 kRepeat, float dt)
{
	int           sel = st.sel;
	int           cursor = st.cursor;
	circlePosition cp;

	if (st.confirm)
	{
		if (kDown & KEY_A)
		{
			st.confirm = false;
			return true;
		}
		if (kDown & (KEY_B | KEY_SELECT))
			st.confirm = false;
		return false;
	}

	if (kDown & KEY_SELECT)
	{
		/* Sin música no hay nada que perder: busca de nuevo directo. */
		if (s_lib.nalbums == 0)
			return true;

		st.confirm = true;
		return false;
	}

	if (s_lib.nalbums == 0)
		return false;

	/* Un mensaje en pantalla se cierra con B o tocando la pantalla. */
	if (st.toast != NULL && (kDown & (KEY_B | KEY_TOUCH)))
	{
		st.toast = NULL;
		return false;
	}

	/* Álbumes: cruceta, ZL/ZR (saltos de 10) y Circle Pad (analógico) */
	if (kRepeat & KEY_DLEFT)
		sel--;
	if (kRepeat & KEY_DRIGHT)
		sel++;
	if (kDown & KEY_ZL)
		sel -= 10;
	if (kDown & KEY_ZR)
		sel += 10;

	hidCircleRead(&cp);
	if (abs(cp.dx) > 40)
	{
		float speed = 3.0f + (float)(abs(cp.dx) - 40) / 115.0f * 15.0f; /* álbumes/s */

		if (!s_cp_active)
		{
			/* Al empujar responde de inmediato con un álbum */
			sel += cp.dx > 0 ? 1 : -1;
			s_cp_accum = 0.0f;
			s_cp_active = true;
		}

		s_cp_accum += (cp.dx > 0 ? speed : -speed) * dt;
		while (s_cp_accum >= 1.0f)
		{
			sel++;
			s_cp_accum -= 1.0f;
		}
		while (s_cp_accum <= -1.0f)
		{
			sel--;
			s_cp_accum += 1.0f;
		}
	}
	else
		s_cp_active = false;

	select_album(sel);

	/* Lista de canciones */
	if (kRepeat & (KEY_DUP | KEY_CPAD_UP))
		cursor--;
	if (kRepeat & (KEY_DDOWN | KEY_CPAD_DOWN))
		cursor++;

	cursor = clampi(cursor, 0, s_lib.albums[st.sel].ntracks - 1);
	if (cursor != st.cursor)
	{
		st.cursor = cursor;
		scroll_to_cursor();
	}

	if (kDown & KEY_A)
		play_track(st.sel, st.cursor);

	if (kDown & KEY_X)
	{
		if (player_active())
			player_toggle_pause();
		else
			play_track(st.sel, st.cursor);
	}

	if (kDown & KEY_Y)
		stop_all();

	if ((kDown & KEY_B) && st.play_album >= 0)
	{
		/* Regresa al álbum que está sonando */
		select_album(st.play_album);
		st.cursor = st.play_track;
		scroll_to_cursor();
	}

	if (kDown & KEY_L)
		prev_track();
	if (kDown & KEY_R)
		next_track(true);

	handle_touch(kDown, kHeld, kUp);
	return false;
}

/* ------------------------------------------------------------------------ */
/* Programa principal                                                       */
/* ------------------------------------------------------------------------ */

int main(int argc, char **argv)
{
	bool ptmu_ok, lcd_ok;
	bool lid_closed = false, backlight_off = false;
	bool sleep_allowed = true;
	u64  last = osGetTime();
	u32  frame = 0;

	(void)argc;
	(void)argv;

	osSetSpeedupEnable(true); /* 804 MHz en la New 3DS */
	romfsInit();               /* fuente coreana (hangul.bcfnt) */
	gfxInitDefault();
	gfxSet3D(true);
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();

	s_top[0] = create_top_target(GFX_LEFT);
	s_top[1] = create_top_target(GFX_RIGHT);
	s_bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

	ui_init();
	coverflow_init();
	player_init();

	/* Repetición de botones: 300 ms de espera y luego ~12 por segundo */
	hidSetRepeatParameters(18, 5);

	mkdir("sdmc:/3ds", 0777);
	mkdir(APP_DIR, 0777);
	migrate_old_data();

	ptmu_ok = R_SUCCEEDED(ptmuInit());
	lcd_ok = R_SUCCEEDED(gspLcdInit());

	st.play_album = -1;
	load_library(false);
	load_state();

	while (aptMainLoop())
	{
		u64   now = osGetTime();
		float dt = clampf((float)(now - last) / 1000.0f, 0.0f, 0.1f);
		u32   kDown, kHeld, kUp, kRepeat;

		last = now;
		frame++;

		hidScanInput();
		kDown = hidKeysDown();
		kHeld = hidKeysHeld();
		kUp = hidKeysUp();
		kRepeat = hidKeysDownRepeat();

		if (kDown & KEY_START)
			break;

		handle_player_events();

		/* Mientras suena música no dejamos que la consola se duerma al
		 * cerrar la tapa (para seguir escuchando con audífonos). */
		if (sleep_allowed == player_active())
		{
			sleep_allowed = !player_active();
			aptSetSleepAllowed(sleep_allowed);
		}

		/* Con la tapa cerrada: pantallas apagadas y sin dibujar */
		if (ptmu_ok && (frame % 15) == 0)
		{
			u8 shell = 1;

			if (R_SUCCEEDED(PTMU_GetShellState(&shell)))
				lid_closed = (shell == 0);
		}

		if (lcd_ok && lid_closed != backlight_off)
		{
			if (lid_closed)
				GSPLCD_PowerOffBacklight(GSPLCD_SCREEN_BOTH);
			else
				GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTH);
			backlight_off = lid_closed;
		}

		if (lid_closed)
		{
			gspWaitForVBlank();
			continue;
		}

		if (st.toast != NULL && now > s_toast_until)
			st.toast = NULL;

		if (handle_input(kDown, kHeld, kUp, kRepeat, dt))
		{
			load_library(true);
			continue;
		}

		/* Animaciones: el carrusel y la lista "alcanzan" su destino */
		st.pos += ((float)st.sel - st.pos) * (1.0f - expf(-dt * 9.0f));
		if (fabsf((float)st.sel - st.pos) < 0.001f)
			st.pos = (float)st.sel;

		if (s_touch.mode != T_SCROLL)
		{
			st.list_scroll += (s_scroll_target - st.list_scroll) * (1.0f - expf(-dt * 14.0f));
			if (fabsf(s_scroll_target - st.list_scroll) < 0.002f)
				st.list_scroll = s_scroll_target;
		}

		render_frame();
	}

	save_state();
	player_exit();

	if (s_covers_ok)
		covers_exit();

	coverflow_exit();
	ui_exit();
	library_free(&s_lib);

	if (lcd_ok)
	{
		if (backlight_off)
			GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTH);
		gspLcdExit();
	}

	if (ptmu_ok)
		ptmuExit();

	C2D_Fini();
	C3D_Fini();
	gfxExit();
	romfsExit();
	return 0;
}
