/**
 * Nagare3DS - caché de portadas en la GPU (ver covers.h).
 *
 * Reglas para que GPU, hilo principal y cargador no se pisen:
 *  - Solo el hilo principal escribe en la memoria de las texturas, y solo
 *    en covers_update() (después de C3D_FrameBegin, con la GPU ociosa).
 *  - Una ranura en estado LOADING nunca se dibuja.
 *  - El cargador trabaja en búferes propios y entrega el resultado; si la
 *    ranura se reasignó mientras tanto (cambió 'gen'), se descarta.
 */
#include <3ds.h>
#include <citro3d.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "covers.h"
#include "image.h"
#include "meta.h"

#define SLOTS        32
#define RADIUS       9   /* álbumes precargados a cada lado del centro */
#define UPLOADS      2   /* texturas subidas por cuadro como máximo */
#define FADE_MS      220
#define FILE_MAX     (16u * 1024u * 1024u)
#define CACHE_MAGIC  "CFC1"

enum slot_state { SLOT_FREE, SLOT_LOADING, SLOT_READY };

struct slot
{
	C3D_Tex tex;
	int     album;
	u32     gen;
	int     state;
	int     busy;     /* el cargador la está procesando */
	u32     done_gen; /* generación con resultado ya entregado */
	u64     ready_ms;
};

struct result
{
	int slot;
	u32 gen;
	u8 *data;
};

static struct slot           s_slots[SLOTS];
static int                  *s_album_slot; /* álbum -> ranura, o -1 */
static const struct library *s_lib;
static C3D_Tex               s_blank;
static bool                  s_blank_ok;
static LightLock             s_lock;
static LightEvent            s_wake;
static Thread                s_thread;
static volatile bool         s_run;
static volatile int          s_center;
static struct result         s_done[SLOTS];
static int                   s_ndone;
static char                  s_dir[128];
static size_t                s_texbytes;

/* ------------------------------------------------------------------------ */
/* Hilo cargador                                                            */
/* ------------------------------------------------------------------------ */

static uint64_t cover_key(const struct album *al)
{
	/* Si después agregas un cover.jpg a la carpeta, cambia la clave y se
	 * regenera la miniatura. */
	return library_hash(al->folder_image ? al->folder_image : "", al->key);
}

static int read_file(const char *path, u8 **out, size_t *len)
{
	FILE *f = fopen(path, "rb");
	long  n;
	u8   *buf;

	if (f == NULL)
		return -1;

	if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) <= 0 || (size_t)n > FILE_MAX)
	{
		fclose(f);
		return -1;
	}

	rewind(f);
	buf = malloc((size_t)n);
	if (buf == NULL || meta_fread(buf, (size_t)n, f) != (size_t)n)
	{
		free(buf);
		fclose(f);
		return -1;
	}

	fclose(f);
	*out = buf;
	*len = (size_t)n;
	return 0;
}

static bool load_image_file(const char *path, u8 *rgba)
{
	u8    *data;
	size_t len;
	bool   ok;

	if (read_file(path, &data, &len) != 0)
		return false;

	ok = image_cover_from_memory(data, len, rgba) == 0;
	free(data);
	return ok;
}

static bool cache_read(const char *path, u8 *tex)
{
	FILE *f = fopen(path, "rb");
	u8    h[16];
	bool  ok;

	if (f == NULL)
		return false;

	ok = fread(h, 1, 16, f) == 16 && memcmp(h, CACHE_MAGIC, 4) == 0 &&
		h[4] == COVER_SIZE && h[5] == COVER_LEVELS &&
		fread(tex, 1, s_texbytes, f) == s_texbytes;

	fclose(f);
	return ok;
}

static void cache_write(const char *path, const u8 *tex)
{
	char tmp[176];
	FILE *f;
	u8   h[16] = { 'C', 'F', 'C', '1', COVER_SIZE, COVER_LEVELS };
	bool ok;

	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	f = fopen(tmp, "wb");
	if (f == NULL)
		return;

	ok = fwrite(h, 1, 16, f) == 16 && fwrite(tex, 1, s_texbytes, f) == s_texbytes;
	ok = (fclose(f) == 0) && ok;

	if (ok)
	{
		remove(path);
		rename(tmp, path);
	}
	else
		remove(tmp);
}

/* Produce la textura (formato GPU) del álbum. Nunca falla: si no hay
 * portada, usa la genérica del vinil. */
static void load_album(int a, u8 *rgba, u8 *tex)
{
	const struct album *al = &s_lib->albums[a];
	uint64_t            key = cover_key(al);
	char                path[160];
	bool                ok = false;

	snprintf(path, sizeof(path), "%s/%016llx.bin", s_dir, (unsigned long long)key);

	if (cache_read(path, tex))
		return;

	/* Si la carpeta es de un solo álbum, su cover.jpg manda. */
	if (al->folder_image != NULL && al->dir_albums == 1)
		ok = load_image_file(al->folder_image, rgba);

	for (int t = 0; !ok && t < al->ntracks && t < 3; t++)
	{
		struct meta m;

		if (meta_read(al->tracks[t].path, &m, META_PICTURE) == 0 && m.pic != NULL)
			ok = image_cover_from_memory(m.pic, m.pic_len, rgba) == 0;

		meta_free(&m);
	}

	if (!ok && al->folder_image != NULL)
		ok = load_image_file(al->folder_image, rgba);

	if (!ok)
		image_placeholder((uint32_t)(key ^ (key >> 32)), rgba);

	image_to_gpu(rgba, tex);
	cache_write(path, tex);
}

static void loader_thread(void *arg)
{
	u8 *rgba = malloc(COVER_RGBA_BYTES);

	(void)arg;

	while (s_run)
	{
		int slot = -1, album = -1, best = INT_MAX;
		u32 gen = 0;
		u8 *tex = NULL;

		LightLock_Lock(&s_lock);
		for (int i = 0; i < SLOTS; i++)
		{
			struct slot *s = &s_slots[i];
			int          d;

			if (s->state != SLOT_LOADING || s->busy || s->done_gen == s->gen)
				continue;

			d = abs(s->album - s_center);
			if (d < best)
			{
				best = d;
				slot = i;
			}
		}

		if (slot >= 0)
		{
			s_slots[slot].busy = 1;
			album = s_slots[slot].album;
			gen = s_slots[slot].gen;
		}
		LightLock_Unlock(&s_lock);

		if (slot < 0)
		{
			LightEvent_Wait(&s_wake);
			continue;
		}

		if (rgba != NULL)
			tex = malloc(s_texbytes);

		if (tex != NULL)
			load_album(album, rgba, tex);

		LightLock_Lock(&s_lock);
		s_slots[slot].busy = 0;
		if (tex != NULL && s_slots[slot].gen == gen && s_ndone < SLOTS)
		{
			s_done[s_ndone].slot = slot;
			s_done[s_ndone].gen = gen;
			s_done[s_ndone].data = tex;
			s_ndone++;
			s_slots[slot].done_gen = gen;
			tex = NULL;
		}
		else if (tex == NULL)
		{
			/* Sin memoria: esperamos un poco en vez de girar en vacío. */
			LightLock_Unlock(&s_lock);
			svcSleepThread(50 * 1000 * 1000ULL);
			continue;
		}
		LightLock_Unlock(&s_lock);

		free(tex);
	}

	free(rgba);
}

/* ------------------------------------------------------------------------ */
/* API                                                                      */
/* ------------------------------------------------------------------------ */

static bool tex_init(C3D_Tex *t)
{
	if (!C3D_TexInitMipmap(t, COVER_SIZE, COVER_SIZE, GPU_RGBA8))
		return false;

	C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR);
	C3D_TexSetFilterMipmap(t, GPU_LINEAR);
	C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
	return true;
}

static void make_blank(void)
{
	u8 *rgba = malloc(COVER_RGBA_BYTES);

	if (rgba == NULL || !tex_init(&s_blank))
	{
		free(rgba);
		return;
	}

	/* Gris oscuro con un marco sutil */
	for (int y = 0; y < COVER_SIZE; y++)
	{
		for (int x = 0; x < COVER_SIZE; x++)
		{
			u8 *p = rgba + ((size_t)y * COVER_SIZE + x) * 4;
			int edge = x < 2 || y < 2 || x >= COVER_SIZE - 2 || y >= COVER_SIZE - 2;
			u8  v = (u8)(edge ? 70 : 38 + (y * 10) / COVER_SIZE);

			p[0] = v;
			p[1] = v;
			p[2] = (u8)(v + 4);
			p[3] = 255;
		}
	}

	image_to_gpu(rgba, s_blank.data);
	C3D_TexFlush(&s_blank);
	free(rgba);
	s_blank_ok = true;
}

static void mkdirs(const char *path)
{
	char tmp[128];

	snprintf(tmp, sizeof(tmp), "%s", path);
	for (char *p = tmp + 1; *p; p++)
	{
		if (*p == '/' && p[-1] != ':')
		{
			*p = '\0';
			mkdir(tmp, 0777);
			*p = '/';
		}
	}
	mkdir(tmp, 0777);
}

bool covers_init(const struct library *lib, const char *cache_dir)
{
	s32 prio = 0x30;

	s_lib = lib;
	s_texbytes = image_tex_bytes();
	snprintf(s_dir, sizeof(s_dir), "%s", cache_dir);
	mkdirs(s_dir);

	s_album_slot = malloc(sizeof(int) * (size_t)(lib->nalbums > 0 ? lib->nalbums : 1));
	if (s_album_slot == NULL)
		return false;

	for (int i = 0; i < lib->nalbums; i++)
		s_album_slot[i] = -1;

	memset(s_slots, 0, sizeof(s_slots));
	for (int i = 0; i < SLOTS; i++)
	{
		s_slots[i].album = -1;
		if (!tex_init(&s_slots[i].tex))
			return false;

		/* Nuestro formato debe coincidir byte a byte con el de citro3d */
		if (C3D_TexCalcTotalSize(s_slots[i].tex.size, s_slots[i].tex.maxLevel) != s_texbytes)
			return false;
	}

	make_blank();

	LightLock_Init(&s_lock);
	LightEvent_Init(&s_wake, RESET_ONESHOT);
	s_ndone = 0;
	s_center = 0;
	s_run = true;

	/* Prioridad un poco más baja que el hilo principal: solo trabaja
	 * cuando la interfaz está esperando a la GPU o al VBlank. */
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	prio = prio + 1 > 0x3F ? 0x3F : prio + 1;

	s_thread = NULL;
	{
		bool isNew3DS = false;

		/* En la New 3DS usamos el núcleo 2 si está disponible. */
		APT_CheckNew3DS(&isNew3DS);
		if (isNew3DS)
			s_thread = threadCreate(loader_thread, NULL, 64 * 1024, prio, 2, false);
	}

	if (s_thread == NULL)
		s_thread = threadCreate(loader_thread, NULL, 64 * 1024, prio, -2, false);

	return s_thread != NULL;
}

void covers_exit(void)
{
	if (s_thread != NULL)
	{
		s_run = false;
		LightEvent_Signal(&s_wake);
		threadJoin(s_thread, U64_MAX);
		threadFree(s_thread);
		s_thread = NULL;
	}

	for (int i = 0; i < s_ndone; i++)
		free(s_done[i].data);
	s_ndone = 0;

	for (int i = 0; i < SLOTS; i++)
	{
		if (s_slots[i].tex.data != NULL)
			C3D_TexDelete(&s_slots[i].tex);
	}
	memset(s_slots, 0, sizeof(s_slots));

	if (s_blank_ok)
		C3D_TexDelete(&s_blank);
	s_blank_ok = false;

	free(s_album_slot);
	s_album_slot = NULL;
	s_lib = NULL;
}

/* Ranura libre, o la del álbum más lejano fuera de la ventana. */
static int pick_slot(int center)
{
	int victim = -1, far = RADIUS;

	for (int i = 0; i < SLOTS; i++)
	{
		int d;

		if (s_slots[i].album < 0)
			return i;

		d = abs(s_slots[i].album - center);
		if (d > far)
		{
			far = d;
			victim = i;
		}
	}

	return victim;
}

void covers_update(int center)
{
	int  n;
	int  uploads = 0;
	bool added = false;

	if (s_lib == NULL || (n = s_lib->nalbums) == 0)
		return;

	if (center < 0)
		center = 0;
	if (center >= n)
		center = n - 1;

	LightLock_Lock(&s_lock);
	s_center = center;

	/* 1. Subir lo que el cargador terminó */
	for (int i = 0; i < s_ndone;)
	{
		struct result *r = &s_done[i];
		struct slot   *s = &s_slots[r->slot];
		bool           stale = (s->gen != r->gen || s->state != SLOT_LOADING);

		if (!stale && uploads >= UPLOADS)
		{
			i++;
			continue;
		}

		if (!stale)
		{
			memcpy(s->tex.data, r->data, s_texbytes);
			C3D_TexFlush(&s->tex);
			s->state = SLOT_READY;
			s->ready_ms = osGetTime();
			uploads++;
		}

		free(r->data);
		s_done[i] = s_done[--s_ndone];
	}

	/* 2. Asignar ranuras: centro, +1, -1, +2, -2... */
	for (int k = 0; k <= 2 * RADIUS; k++)
	{
		int          a = center + ((k & 1) ? (k + 1) / 2 : -(k / 2));
		int          v;
		struct slot *s;

		if (a < 0 || a >= n || s_album_slot[a] >= 0)
			continue;

		v = pick_slot(center);
		if (v < 0)
			break;

		s = &s_slots[v];
		if (s->album >= 0)
			s_album_slot[s->album] = -1;

		s->album = a;
		s->gen++;
		s->state = SLOT_LOADING;
		s_album_slot[a] = v;
		added = true;
	}
	LightLock_Unlock(&s_lock);

	if (added)
		LightEvent_Signal(&s_wake);
}

C3D_Tex *covers_get(int album, float *fade)
{
	int          i;
	struct slot *s;
	u64          dt;

	if (s_lib == NULL || album < 0 || album >= s_lib->nalbums)
		return NULL;

	i = s_album_slot[album];
	if (i < 0)
		return NULL;

	s = &s_slots[i];
	if (s->state != SLOT_READY)
		return NULL;

	if (fade != NULL)
	{
		dt = osGetTime() - s->ready_ms;
		*fade = dt >= FADE_MS ? 1.0f : (float)dt / FADE_MS;
	}

	return &s->tex;
}

C3D_Tex *covers_blank(void)
{
	return s_blank_ok ? &s_blank : NULL;
}

void covers_clear_disk_cache(const char *cache_dir)
{
	DIR           *dp = opendir(cache_dir);
	struct dirent *ep;
	char           path[512];

	if (dp == NULL)
		return;

	while ((ep = readdir(dp)) != NULL)
	{
		const char *e = strrchr(ep->d_name, '.');

		if (e != NULL && (strcmp(e, ".bin") == 0 || strcmp(e, ".tmp") == 0))
		{
			snprintf(path, sizeof(path), "%s/%s", cache_dir, ep->d_name);
			remove(path);
		}
	}

	closedir(dp);
}
