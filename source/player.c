/**
 * Nagare3DS - control de reproducción (ver player.h).
 */
#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "error.h"
#include "playback.h"
#include "player.h"

static struct playbackInfo_t s_info;
static struct errInfo_t      s_err;
static volatile int          s_error;
static Handle                s_event;
static Thread                s_thread;

void player_init(void)
{
	memset(&s_info, 0, sizeof(s_info));
	svcCreateEvent(&s_event, RESET_ONESHOT);
	s_err.error = &s_error;
	s_err.failEvent = &s_event;
	s_info.errInfo = &s_err;
	s_error = 0;
	s_thread = NULL;
}

static void join_thread(void)
{
	if (s_thread != NULL)
	{
		stopPlayback();
		threadJoin(s_thread, U64_MAX);
		threadFree(s_thread);
		s_thread = NULL;
	}

	/* Un "terminó" provocado por nosotros no debe avanzar de canción. */
	s_error = 0;
	svcClearEvent(s_event);
}

void player_exit(void)
{
	join_thread();
	svcCloseHandle(s_event);
}

int player_play(const char *path)
{
	s32 prio = 0x30;

	join_thread();

	if (strlen(path) >= sizeof(s_info.file))
		return -1;

	strcpy(s_info.file, path);
	s_info.samples_total = 0;
	s_info.samples_played = 0;
	s_info.samples_per_second = 0;
	s_error = 0;

	/* Igual que ctrmus: el audio va con más prioridad que la interfaz. */
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	s_thread = threadCreate(playFile, &s_info, 32 * 1024, prio - 1, -2, false);
	return s_thread != NULL ? 0 : -1;
}

void player_stop(void)
{
	join_thread();
}

bool player_active(void)
{
	return s_thread != NULL;
}

bool player_toggle_pause(void)
{
	if (s_thread == NULL)
		return false;

	return togglePlayback();
}

bool player_paused(void)
{
	return s_thread != NULL && ndspChnIsPaused(CHANNEL);
}

int player_poll(void)
{
	int e;

	if (s_thread == NULL)
		return PLAYER_IDLE;

	e = s_error;
	if (e == 0)
		return PLAYER_PLAYING;

	/* El hilo terminó (solo o por error): lo recogemos. */
	threadJoin(s_thread, U64_MAX);
	threadFree(s_thread);
	s_thread = NULL;
	s_error = 0;
	svcClearEvent(s_event);

	return e == -1 ? PLAYER_FINISHED : e;
}

float player_elapsed(void)
{
	if (s_info.samples_per_second == 0)
		return 0.0f;

	return (float)s_info.samples_played / (float)s_info.samples_per_second;
}

float player_total(void)
{
	if (s_info.samples_per_second == 0)
		return 0.0f;

	return (float)s_info.samples_total / (float)s_info.samples_per_second;
}
