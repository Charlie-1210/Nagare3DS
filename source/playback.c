#include <3ds.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "all.h"
#include "error.h"
#include "file.h"
#include "flac.h"
#include "mp3.h"
#include "opus.h"
#include "playback.h"
#include "vorbis.h"
#include "wav.h"
#include "sid.h"

static volatile bool stop = true;

/**
 * Pause or play current file.
 *
 * \return	True if paused.
 */
bool togglePlayback(void)
{
	bool paused = ndspChnIsPaused(CHANNEL);
	ndspChnSetPaused(CHANNEL, !paused);
	return !paused;
}

/**
 * Stops current playback. Playback thread should exit as a result.
 */
void stopPlayback(void)
{
	stop = true;
}

/**
 * Returns whether music is playing or paused.
 */
bool isPlaying(void)
{
	return !stop;
}

/**
 * Should only be called from a new thread only, and have only one playback
 * thread at time. This function has not been written for more than one
 * playback thread in mind.
 *
 * \param	infoIn	Playback information.
 */
/* Nagare3DS: 4 búferes en vez de 2. Con 2, mientras suena uno hay que decodificar
 * el otro en ~0.2 s; con 4 queda casi 1 s de margen, así una lectura lenta de
 * la SD (p. ej. mientras se cargan portadas) o un FLAC pesado no cortan el
 * sonido. Se llenan dos para empezar rápido y los demás ya sonando. */
#define NBUF		4
#define NBUF_START	2

static bool fillBuffer(struct decoder_fn* decoder, ndspWaveBuf* wb, int16_t* data)
{
	uint64_t read = (*decoder->decode)(data);

	if(read == 0)
		return false;

	if(read > decoder->buffSize)
		read = decoder->buffSize;

	wb->data_vaddr = data;
	wb->nsamples = (u32)(read / (*decoder->channels)());

	/* El DSP lee directo de la RAM: hay que vaciar la caché del CPU ANTES
	 * de entregarle el búfer. */
	DSP_FlushDataCache(data, (u32)(read * sizeof(int16_t)));
	ndspChnWaveBufAdd(CHANNEL, wb);
	return true;
}

static bool buffersBusy(const ndspWaveBuf* wb)
{
	for(int i = 0; i < NBUF; i++)
	{
		if(wb[i].status == NDSP_WBUF_QUEUED || wb[i].status == NDSP_WBUF_PLAYING)
			return true;
	}

	return false;
}

void playFile(void* infoIn)
{
	struct decoder_fn decoder = { 0 };
	struct playbackInfo_t* info = infoIn;
	/* Nagare3DS: las variables se declaran arriba para que los goto no se
	 * salten inicializaciones. */
	int16_t*		buffer[NBUF] = { NULL };
	ndspWaveBuf		waveBuf[NBUF];
	bool			lastbuf = false;
	int				ret = -1;
	const char*		file = info->file;
	bool			isNdspInit = false;
	bool			failed = false;
	u64				waitStart;

	/* Reset previous stop command */
	stop = false;

	switch(getFileType(file))
	{
		case FILE_TYPE_WAV:
			setWav(&decoder);
			break;

		case FILE_TYPE_FLAC:
			setFlac(&decoder);
			break;

		case FILE_TYPE_OPUS:
			setOpus(&decoder);
			break;

		case FILE_TYPE_MP3:
			setMp3(&decoder);
			break;

		case FILE_TYPE_VORBIS:
			setVorbis(&decoder);
			break;
		
		case FILE_TYPE_SID:
			setSid(&decoder);
			break;

		default:
			goto err;
	}

	if(ndspInit() < 0)
	{
		errno = NDSP_INIT_FAIL;
		goto err;
	}

	isNdspInit = true;

	if((ret = (*decoder.init)(file)) != 0)
	{
		errno = DECODER_INIT_FAIL;
		goto err;
	}

	if((*decoder.channels)() > 2 || (*decoder.channels)() < 1)
	{
		errno = UNSUPPORTED_CHANNELS;
		(*decoder.exit)();
		goto err;
	}

	if(decoder.getFileSamples != NULL)
		info->samples_total = decoder.getFileSamples();

	info->samples_per_second = decoder.rate() * decoder.channels();

	for(int i = 0; i < NBUF; i++)
	{
		buffer[i] = linearAlloc(decoder.buffSize * sizeof(int16_t));
		if(buffer[i] == NULL)
		{
			errno = ENOMEM;
			(*decoder.exit)();
			goto err;
		}
	}

	ndspChnReset(CHANNEL);
	ndspChnWaveBufClear(CHANNEL);
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	ndspChnSetInterp(CHANNEL, NDSP_INTERP_POLYPHASE);
	ndspChnSetRate(CHANNEL, (*decoder.rate)());
	ndspChnSetFormat(CHANNEL,
			(*decoder.channels)() == 2 ? NDSP_FORMAT_STEREO_PCM16 :
			NDSP_FORMAT_MONO_PCM16);

	memset(waveBuf, 0, sizeof(waveBuf));
	for(int i = 0; i < NBUF_START && lastbuf == false; i++)
	{
		if(fillBuffer(&decoder, &waveBuf[i], buffer[i]) == false)
			lastbuf = true;
	}

	/**
	 * There may be a chance that the music has not started by the time we get
	 * to the while loop. So we ensure that music has started here.
	 * Nagare3DS: con pausa y límite de tiempo, para no acaparar el CPU.
	 */
	waitStart = osGetTime();
	while(ndspChnIsPlaying(CHANNEL) == false && buffersBusy(waveBuf) &&
			osGetTime() - waitStart < 2000)
		svcSleepThread(1000 * 1000);

	while(stop == false)
	{
		/* Nagare3DS: 1 ms basta (cada búfer dura más de 180 ms) y evita
		 * despertar este hilo 10 000 veces por segundo. */
		svcSleepThread(1000 * 1000);

		/* When the last buffer has finished playing, break.
		 * Nagare3DS: también si el archivo era más corto que un búfer. */
		if(lastbuf == true)
		{
			if(buffersBusy(waveBuf) == false)
				break;

			continue;
		}

		if(ndspChnIsPaused(CHANNEL) == true)
			continue;

		/* Rellenar los búferes que ya sonaron (DONE) y estrenar los que
		 * aún no se usan (FREE). El orden no importa: cada búfer lleva el
		 * siguiente pedazo de la canción y se forma al final de la cola. */
		for(int i = 0; i < NBUF && lastbuf == false && stop == false; i++)
		{
			if(waveBuf[i].status == NDSP_WBUF_DONE)
			{
				/* The previous block of samples have finished playing,
				 * so accumulate them here. */
				info->samples_played += waveBuf[i].nsamples * decoder.channels();
				waveBuf[i].status = NDSP_WBUF_FREE;
			}

			if(waveBuf[i].status != NDSP_WBUF_FREE)
				continue;

			if(fillBuffer(&decoder, &waveBuf[i], buffer[i]) == false)
				lastbuf = true;
		}
	}

	(*decoder.exit)();
out:
	if(isNdspInit == true)
	{
		ndspChnWaveBufClear(CHANNEL);
		ndspExit();
	}

	for(int i = 0; i < NBUF; i++)
		linearFree(buffer[i]);

	/* Signal Watchdog thread that we've stopped playing.
	 * Nagare3DS: si hubo error, se conserva el código (no se pisa con -1). */
	if(failed == false)
	{
		*info->errInfo->error = -1;
		svcSignalEvent(*info->errInfo->failEvent);
	}

	threadExit(0);
	return;

err:
	failed = true;
	*info->errInfo->error = errno > 0 ? errno : DECODER_INIT_FAIL;
	svcSignalEvent(*info->errInfo->failEvent);
	goto out;
}
