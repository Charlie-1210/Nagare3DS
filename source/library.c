/**
 * ctrflow - biblioteca musical (ver library.h).
 */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "library.h"
#include "meta.h"

#define MAX_DEPTH      8
#define CACHE_MAGIC    "CFT1"
#define TXT_LOOSE      "Canciones sueltas"
#define TXT_UNKNOWN    "Artista desconocido"
#define TXT_VARIOUS    "Varios artistas"

/* ------------------------------------------------------------------------ */
/* Utilidades                                                               */
/* ------------------------------------------------------------------------ */

uint64_t library_hash(const char *s, uint64_t h)
{
	while (*s)
	{
		h ^= (uint8_t)*s++;
		h *= 0x100000001b3ULL;
	}

	return h;
}

int natcasecmp(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b))
		{
			const char *as, *bs;
			size_t      al, bl;
			int         c;

			while (*a == '0')
				a++;
			while (*b == '0')
				b++;

			as = a;
			bs = b;
			while (isdigit((unsigned char)*a))
				a++;
			while (isdigit((unsigned char)*b))
				b++;

			al = (size_t)(a - as);
			bl = (size_t)(b - bs);
			if (al != bl)
				return al < bl ? -1 : 1;

			c = memcmp(as, bs, al);
			if (c != 0)
				return c;

			continue;
		}

		{
			int ca = tolower((unsigned char)*a);
			int cb = tolower((unsigned char)*b);

			if (ca != cb)
				return ca - cb;
		}

		a++;
		b++;
	}

	return (unsigned char)*a - (unsigned char)*b;
}

/* strdup que acepta NULL (lo trata como ""). */
static char *xstrdup(const char *s)
{
	char *d = strdup(s != NULL ? s : "");

	if (d == NULL)
		d = calloc(1, 1);

	return d;
}

static char *path_join(const char *dir, const char *name)
{
	size_t a = strlen(dir), b = strlen(name);
	char  *p = malloc(a + b + 2);

	if (p == NULL)
		return NULL;

	memcpy(p, dir, a);
	if (a > 0 && dir[a - 1] != '/')
		p[a++] = '/';
	memcpy(p + a, name, b + 1);
	return p;
}

static const char *base_name(const char *path)
{
	const char *s = strrchr(path, '/');
	return s ? s + 1 : path;
}

static const char *ext_of(const char *name)
{
	const char *e = strrchr(name, '.');
	return e ? e + 1 : "";
}

static int is_audio(const char *name)
{
	static const char *exts[] = {
		"mp3", "flac", "ogg", "oga", "opus", "wav", "aif", "aiff", "sid"
	};
	const char *e = ext_of(name);

	for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++)
	{
		if (strcasecmp(e, exts[i]) == 0)
			return 1;
	}

	return 0;
}

static int is_image(const char *name)
{
	const char *e = ext_of(name);

	return strcasecmp(e, "jpg") == 0 || strcasecmp(e, "jpeg") == 0 ||
		strcasecmp(e, "png") == 0;
}

/* Menor = mejor candidata a portada de la carpeta. */
static int image_score(const char *name)
{
	char        base[64];
	size_t      n = 0;
	const char *dot = strrchr(name, '.');

	while (name + n < dot && n < sizeof(base) - 1)
	{
		base[n] = (char)tolower((unsigned char)name[n]);
		n++;
	}
	base[n] = '\0';

	if (!strcmp(base, "cover"))
		return 0;
	if (!strcmp(base, "folder"))
		return 1;
	if (!strcmp(base, "front"))
		return 2;
	if (!strcmp(base, "album") || !strcmp(base, "albumart"))
		return 3;
	if (!strncmp(base, "albumart", 8) && strstr(base, "large"))
		return 4;
	if (strstr(base, "cover") || strstr(base, "front"))
		return 5;
	if (strstr(base, "back") || strstr(base, "inlay") || strstr(base, "tray"))
		return 9;
	if (!strncmp(base, "albumart", 8))
		return 7;

	return 6;
}

/* "01 - Canción.mp3" -> "Canción" (solo si no hay etiqueta de título). */
static char *title_from_filename(const char *name)
{
	const char *dot = strrchr(name, '.');
	size_t      len = dot ? (size_t)(dot - name) : strlen(name);
	size_t      i = 0, j;
	char       *t;

	while (i < len && i < 3 && isdigit((unsigned char)name[i]))
		i++;

	if (i > 0 && i < len)
	{
		j = i;
		while (j < len && name[j] == ' ')
			j++;

		if (j < len && (name[j] == '-' || name[j] == '.' || name[j] == '_'))
		{
			j++;
			while (j < len && name[j] == ' ')
				j++;
		}
		else if (j == i)
			j = 0; /* "1979.mp3" o "2Pac..." se quedan igual */

		if (j > 0 && j < len)
		{
			name += j;
			len -= j;
		}
	}

	t = malloc(len + 1);
	if (t == NULL)
		return xstrdup(name);

	memcpy(t, name, len);
	t[len] = '\0';
	return t;
}

/* ------------------------------------------------------------------------ */
/* Etiquetas en bruto y caché                                               */
/* ------------------------------------------------------------------------ */

struct tags
{
	char *path;
	char *title;
	char *artist;
	char *album;
	char *album_artist;
	int   track;
	int   disc;
};

static void tags_free(struct tags *t)
{
	free(t->path);
	free(t->title);
	free(t->artist);
	free(t->album);
	free(t->album_artist);
}

struct tagvec
{
	struct tags *v;
	int          n;
	int          cap;
};

static int tagvec_push(struct tagvec *tv, const struct tags *t)
{
	if (tv->n == tv->cap)
	{
		int          cap = tv->cap ? tv->cap * 2 : 256;
		struct tags *nv = realloc(tv->v, sizeof(*nv) * (size_t)cap);

		if (nv == NULL)
			return -1;

		tv->v = nv;
		tv->cap = cap;
	}

	tv->v[tv->n++] = *t;
	return 0;
}

static void tagvec_free(struct tagvec *tv)
{
	for (int i = 0; i < tv->n; i++)
		tags_free(&tv->v[i]);

	free(tv->v);
	memset(tv, 0, sizeof(*tv));
}

struct tagcache
{
	struct tagvec vec;
	int          *table; /* índice en vec o -1 */
	uint32_t      tsize; /* potencia de 2 */
};

static int read_str(FILE *f, char **out)
{
	uint8_t  b[2];
	uint16_t n;
	char    *s;

	if (fread(b, 1, 2, f) != 2)
		return -1;

	n = (uint16_t)(b[0] | (b[1] << 8));
	s = malloc((size_t)n + 1);
	if (s == NULL)
		return -1;

	if (n > 0 && fread(s, 1, n, f) != n)
	{
		free(s);
		return -1;
	}

	s[n] = '\0';
	*out = s;
	return 0;
}

static int write_str(FILE *f, const char *s)
{
	size_t  n = strlen(s);
	uint8_t b[2];

	if (n > 0xFFFF)
		n = 0xFFFF;

	b[0] = (uint8_t)(n & 0xFF);
	b[1] = (uint8_t)(n >> 8);
	return (fwrite(b, 1, 2, f) == 2 && fwrite(s, 1, n, f) == n) ? 0 : -1;
}

static int read_i32(FILE *f, int *v)
{
	uint8_t b[4];

	if (fread(b, 1, 4, f) != 4)
		return -1;

	*v = (int)((uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) |
			((uint32_t)b[3] << 24));
	return 0;
}

static int write_i32(FILE *f, int v)
{
	uint32_t u = (uint32_t)v;
	uint8_t  b[4] = { (uint8_t)u, (uint8_t)(u >> 8), (uint8_t)(u >> 16), (uint8_t)(u >> 24) };

	return fwrite(b, 1, 4, f) == 4 ? 0 : -1;
}

static void cache_load(struct tagcache *c, const char *path)
{
	FILE   *f;
	char    magic[4];
	int     count;

	memset(c, 0, sizeof(*c));

	if (path == NULL || (f = fopen(path, "rb")) == NULL)
		return;

	setvbuf(f, NULL, _IOFBF, 16 * 1024);

	if (fread(magic, 1, 4, f) != 4 || memcmp(magic, CACHE_MAGIC, 4) != 0 ||
			read_i32(f, &count) != 0 || count < 0 || count > 200000)
	{
		fclose(f);
		return;
	}

	for (int i = 0; i < count; i++)
	{
		struct tags t;

		memset(&t, 0, sizeof(t));
		if (read_str(f, &t.path) || read_str(f, &t.title) || read_str(f, &t.artist) ||
				read_str(f, &t.album) || read_str(f, &t.album_artist) ||
				read_i32(f, &t.track) || read_i32(f, &t.disc))
		{
			tags_free(&t);
			break;
		}

		if (tagvec_push(&c->vec, &t) != 0)
		{
			tags_free(&t);
			break;
		}
	}

	fclose(f);

	/* Tabla hash: ruta -> índice */
	c->tsize = 64;
	while (c->tsize < (uint32_t)c->vec.n * 2)
		c->tsize *= 2;

	c->table = malloc(sizeof(int) * c->tsize);
	if (c->table == NULL)
	{
		c->tsize = 0;
		return;
	}

	for (uint32_t i = 0; i < c->tsize; i++)
		c->table[i] = -1;

	for (int i = 0; i < c->vec.n; i++)
	{
		uint32_t h = (uint32_t)library_hash(c->vec.v[i].path, LIBRARY_HASH_INIT) & (c->tsize - 1);

		while (c->table[h] != -1)
			h = (h + 1) & (c->tsize - 1);

		c->table[h] = i;
	}
}

static const struct tags *cache_find(const struct tagcache *c, const char *path)
{
	uint32_t h;

	if (c->tsize == 0)
		return NULL;

	h = (uint32_t)library_hash(path, LIBRARY_HASH_INIT) & (c->tsize - 1);
	while (c->table[h] != -1)
	{
		const struct tags *t = &c->vec.v[c->table[h]];

		if (strcmp(t->path, path) == 0)
			return t;

		h = (h + 1) & (c->tsize - 1);
	}

	return NULL;
}

static void cache_free(struct tagcache *c)
{
	tagvec_free(&c->vec);
	free(c->table);
	memset(c, 0, sizeof(*c));
}

static void cache_save(const struct tagvec *tv, const char *path)
{
	char *tmp;
	FILE *f;
	int   ok = 1;

	if (path == NULL || (tmp = malloc(strlen(path) + 5)) == NULL)
		return;

	sprintf(tmp, "%s.tmp", path);
	f = fopen(tmp, "wb");
	if (f == NULL)
	{
		free(tmp);
		return;
	}

	setvbuf(f, NULL, _IOFBF, 16 * 1024);

	if (fwrite(CACHE_MAGIC, 1, 4, f) != 4 || write_i32(f, tv->n) != 0)
		ok = 0;

	for (int i = 0; ok && i < tv->n; i++)
	{
		const struct tags *t = &tv->v[i];

		if (write_str(f, t->path) || write_str(f, t->title) || write_str(f, t->artist) ||
				write_str(f, t->album) || write_str(f, t->album_artist) ||
				write_i32(f, t->track) || write_i32(f, t->disc))
			ok = 0;
	}

	if (fclose(f) != 0)
		ok = 0;

	if (ok)
	{
		remove(path); /* en FAT, rename no sobrescribe */
		rename(tmp, path);
	}
	else
		remove(tmp);

	free(tmp);
}

/* ------------------------------------------------------------------------ */
/* Escaneo                                                                  */
/* ------------------------------------------------------------------------ */

struct scan
{
	struct library     *lib;
	int                 cap;
	struct tagcache     cache;
	int                 rescan;
	struct tagvec       all; /* todo lo leído, para guardar la caché */
	library_progress_fn cb;
	void               *user;
};

struct namelist
{
	char **v;
	int    n;
	int    cap;
};

static void names_push(struct namelist *l, const char *s)
{
	char *d;

	if (l->n == l->cap)
	{
		int    cap = l->cap ? l->cap * 2 : 32;
		char **nv = realloc(l->v, sizeof(char *) * (size_t)cap);

		if (nv == NULL)
			return;

		l->v = nv;
		l->cap = cap;
	}

	d = strdup(s);
	if (d != NULL)
		l->v[l->n++] = d;
}

static void names_free(struct namelist *l)
{
	for (int i = 0; i < l->n; i++)
		free(l->v[i]);

	free(l->v);
	memset(l, 0, sizeof(*l));
}

static int cmp_names(const void *a, const void *b)
{
	return natcasecmp(*(char *const *)a, *(char *const *)b);
}

static int cmp_tracks(const void *pa, const void *pb)
{
	const struct track *a = pa, *b = pb;
	int                 da = a->disc > 0 ? a->disc : 1;
	int                 db = b->disc > 0 ? b->disc : 1;

	if (da != db)
		return da - db;

	if (a->track > 0 && b->track > 0 && a->track != b->track)
		return a->track - b->track;

	if (a->track > 0 && b->track == 0)
		return -1;

	if (a->track == 0 && b->track > 0)
		return 1;

	return natcasecmp(base_name(a->path), base_name(b->path));
}

static int artist_rank(const char *artist)
{
	return strcmp(artist, TXT_UNKNOWN) == 0 ? 1 : 0;
}

static int cmp_albums(const void *pa, const void *pb)
{
	const struct album *a = pa, *b = pb;
	int                 ra = artist_rank(a->artist), rb = artist_rank(b->artist);
	int                 c;

	if (ra != rb)
		return ra - rb;

	c = natcasecmp(a->artist, b->artist);
	if (c != 0)
		return c;

	c = natcasecmp(a->title, b->title);
	if (c != 0)
		return c;

	return strcmp(a->dir, b->dir);
}

static struct album *new_album(struct scan *sc)
{
	struct library *lib = sc->lib;

	if (lib->nalbums == sc->cap)
	{
		int           cap = sc->cap ? sc->cap * 2 : 64;
		struct album *nv = realloc(lib->albums, sizeof(*nv) * (size_t)cap);

		if (nv == NULL)
			return NULL;

		lib->albums = nv;
		sc->cap = cap;
	}

	memset(&lib->albums[lib->nalbums], 0, sizeof(struct album));
	return &lib->albums[lib->nalbums++];
}

static void read_tags(struct scan *sc, const char *path, struct tags *t)
{
	const struct tags *c = sc->rescan ? NULL : cache_find(&sc->cache, path);

	memset(t, 0, sizeof(*t));

	if (c != NULL)
	{
		t->path = xstrdup(path);
		t->title = xstrdup(c->title);
		t->artist = xstrdup(c->artist);
		t->album = xstrdup(c->album);
		t->album_artist = xstrdup(c->album_artist);
		t->track = c->track;
		t->disc = c->disc;
	}
	else
	{
		struct meta m;

		meta_read(path, &m, META_TAGS);
		t->path = xstrdup(path);
		t->title = xstrdup(m.title);
		t->artist = xstrdup(m.artist);
		t->album = xstrdup(m.album);
		t->album_artist = xstrdup(m.album_artist);
		t->track = m.track;
		t->disc = m.disc;
		meta_free(&m);
	}
}

/* Reparte en álbumes las canciones de una carpeta. Llega group[i] agrupado
 * por la etiqueta de álbum y sale el grupo definitivo; tag[g] es la etiqueta
 * que da título al grupo g, o NULL si se titula con el nombre de la carpeta.
 * Devuelve cuántos grupos quedaron.
 *
 * Regla: cada carpeta es un álbum, salvo que tenga dos o más álbumes «de
 * verdad» (la misma etiqueta en 2+ canciones). Así, un sencillo que trae su
 * propia etiqueta dentro de una carpeta de canciones variadas no aparece
 * como un álbum aparte. Con varios álbumes de verdad, cada uno va por su
 * lado y lo demás (sin etiqueta o de una sola canción) se junta con el
 * nombre de la carpeta. En la raíz de la música siempre se separan.
 *
 * count, rep y map son espacio de trabajo de al menos ngroups enteros. */
static int regroup(const struct tags *t, int n, int *group, int ngroups,
		int split, int *count, int *rep, int *map, const char **tag)
{
	int real = 0, best = -1, total = 0, loose = -1, k = 0;

	for (int g = 0; g < ngroups; g++)
	{
		count[g] = 0;
		rep[g] = -1;
		map[g] = -1;
	}

	for (int i = 0; i < n; i++)
	{
		int g = group[i];

		if (g < 0)
			continue;

		if (rep[g] < 0)
			rep[g] = i;
		count[g]++;
		total++;
	}

	for (int g = 0; g < ngroups; g++)
	{
		if (count[g] == 0 || t[rep[g]].album[0] == '\0')
			continue;

		if (count[g] >= 2)
			real++;
		if (best < 0 || count[g] > count[best])
			best = g;
	}

	if (!split && real <= 1)
	{
		/* Toda la carpeta es un álbum: se titula con la etiqueta que tenga
		 * más de la mitad de las canciones (una carpeta con un solo archivo
		 * también usa la suya); si no, con el nombre de la carpeta. */
		if (total == 0)
			return 0;

		tag[0] = (best >= 0 && 2 * count[best] > total) ? t[rep[best]].album : NULL;
		for (int i = 0; i < n; i++)
			if (group[i] >= 0)
				group[i] = 0;

		return 1;
	}

	for (int i = 0; i < n; i++)
	{
		int g = group[i];

		if (g < 0)
			continue;

		if (count[g] >= 2 && t[rep[g]].album[0] != '\0')
		{
			if (map[g] < 0)
			{
				map[g] = k;
				tag[k++] = t[rep[g]].album;
			}
			group[i] = map[g];
		}
		else
		{
			if (loose < 0)
			{
				loose = k;
				tag[k++] = NULL;
			}
			group[i] = loose;
		}
	}

	return k;
}

static void process_dir(struct scan *sc, const char *dir, const char *dir_name,
		const char *parent_name, int depth, struct namelist *audio,
		struct namelist *images)
{
	struct tags *t = calloc((size_t)audio->n, sizeof(*t));
	int         *group = calloc((size_t)audio->n, sizeof(int));
	int         *work = calloc(3 * ((size_t)audio->n + 1), sizeof(int));
	const char **gtag = calloc((size_t)audio->n + 1, sizeof(char *));
	int          ngroups = 0;
	const char  *best_img = NULL;
	int          best_score = 1000;

	if (t == NULL || group == NULL || work == NULL || gtag == NULL)
	{
		free(t);
		free(group);
		free(work);
		free(gtag);
		return;
	}

	/* 1. Etiquetas de cada archivo */
	for (int i = 0; i < audio->n; i++)
	{
		char *path = path_join(dir, audio->v[i]);

		if (path == NULL)
			continue;

		read_tags(sc, path, &t[i]);
		free(path);

		sc->lib->ntracks++;
		if (sc->cb != NULL)
			sc->cb(sc->user, sc->lib->ntracks, dir_name);
	}

	/* 2. Agrupar por etiqueta de álbum (sin distinguir mayúsculas) */
	for (int i = 0; i < audio->n; i++)
	{
		group[i] = -1;
		if (t[i].path == NULL)
			continue;

		for (int j = 0; j < i; j++)
		{
			if (t[j].path != NULL && strcasecmp(t[j].album, t[i].album) == 0)
			{
				group[i] = group[j];
				break;
			}
		}

		if (group[i] == -1)
			group[i] = ngroups++;
	}

	/* 2b. Una carpeta = un álbum, salvo que tenga varios álbumes completos */
	ngroups = regroup(t, audio->n, group, ngroups, depth == 0, work,
			work + audio->n + 1, work + 2 * (audio->n + 1), gtag);

	/* 3. Imagen de la carpeta */
	for (int i = 0; i < images->n; i++)
	{
		int s = image_score(images->v[i]);

		if (s < best_score)
		{
			best_score = s;
			best_img = images->v[i];
		}
	}

	/* 4. Un álbum por grupo */
	for (int g = 0; g < ngroups; g++)
	{
		struct album *al;
		const char   *title_tag = gtag[g]; /* NULL: título = carpeta */
		const char   *aa = NULL;  /* artista del álbum (etiqueta) */
		const char   *common = NULL;
		int           aa_mixed = 0;
		int           many = 0;
		int           n = 0;

		for (int i = 0; i < audio->n; i++)
		{
			if (group[i] != g)
				continue;

			n++;

			if (title_tag != NULL)
			{
				/* Álbum con etiqueta: mandan sus canciones, no las que se le
				 * juntaron de otros álbumes. */
				if (strcasecmp(t[i].album, title_tag) != 0)
					continue;
				if (aa == NULL && t[i].album_artist[0] != '\0')
					aa = t[i].album_artist;
			}
			else
			{
				/* Carpeta de canciones variadas: el artista del álbum solo
				 * cuenta si todas lo tienen igual (un sencillo no manda). */
				if (t[i].album_artist[0] == '\0')
					aa_mixed = 1;
				else if (aa == NULL)
					aa = t[i].album_artist;
				else if (strcasecmp(aa, t[i].album_artist) != 0)
					aa_mixed = 1;
			}

			if (t[i].artist[0] != '\0')
			{
				if (common == NULL)
					common = t[i].artist;
				else if (strcasecmp(common, t[i].artist) != 0)
					many = 1;
			}
		}

		if (aa_mixed)
			aa = NULL;

		if (n == 0 || (al = new_album(sc)) == NULL)
			continue;

		if (title_tag != NULL)
			al->title = xstrdup(title_tag);
		else
			al->title = xstrdup(depth == 0 ? TXT_LOOSE : dir_name);

		if (aa != NULL)
			al->artist = xstrdup(aa);
		else if (common != NULL && !many)
			al->artist = xstrdup(common);
		else if (many)
			al->artist = xstrdup(TXT_VARIOUS);
		else if (depth >= 2 && parent_name != NULL)
			al->artist = xstrdup(parent_name);
		else
			al->artist = xstrdup(TXT_UNKNOWN);

		al->dir = xstrdup(dir);
		al->folder_image = best_img ? path_join(dir, best_img) : NULL;
		al->dir_albums = ngroups; /* grupos ya definitivos */
		al->key = library_hash(al->title, library_hash("\x1f", library_hash(dir, LIBRARY_HASH_INIT)));
		al->tracks = calloc((size_t)n, sizeof(struct track));

		if (al->tracks == NULL)
		{
			sc->lib->nalbums--;
			free(al->title);
			free(al->artist);
			free(al->dir);
			free(al->folder_image);
			continue;
		}

		for (int i = 0; i < audio->n; i++)
		{
			struct track *tr;
			int           moved;

			if (group[i] != g)
				continue;

			/* Canción que trae la etiqueta de otro álbum: su número de pista
			 * no significa nada aquí, se ordena por nombre de archivo. */
			moved = t[i].album[0] != '\0' &&
				(title_tag == NULL || strcasecmp(t[i].album, title_tag) != 0);

			tr = &al->tracks[al->ntracks++];
			tr->path = xstrdup(t[i].path);
			tr->title = t[i].title[0] ? xstrdup(t[i].title) :
				title_from_filename(base_name(t[i].path));
			tr->artist = (t[i].artist[0] && strcasecmp(t[i].artist, al->artist) != 0) ?
				xstrdup(t[i].artist) : NULL;
			tr->track = moved ? 0 : t[i].track;
			tr->disc = moved ? 0 : t[i].disc;
		}

		qsort(al->tracks, (size_t)al->ntracks, sizeof(struct track), cmp_tracks);
	}

	/* 5. Guardar las etiquetas para la caché (cede la memoria) */
	for (int i = 0; i < audio->n; i++)
	{
		if (t[i].path == NULL)
			continue;

		if (tagvec_push(&sc->all, &t[i]) != 0)
			tags_free(&t[i]);
	}

	free(t);
	free(group);
	free(work);
	free(gtag);
}

static void scan_dir(struct scan *sc, const char *dir, const char *parent_name, int depth)
{
	DIR            *dp;
	struct dirent  *ep;
	struct namelist audio = { 0 }, images = { 0 }, subdirs = { 0 };
	const char     *dir_name = base_name(dir);

	if ((dp = opendir(dir)) == NULL)
		return;

	while ((ep = readdir(dp)) != NULL)
	{
		const char *name = ep->d_name;
		int         is_dir;

		if (name[0] == '.')
			continue; /* ".", "..", ocultos y "._basura" de macOS */

#ifdef DT_DIR
		if (ep->d_type == DT_DIR)
			is_dir = 1;
		else if (ep->d_type == DT_REG)
			is_dir = 0;
		else
#endif
		{
			struct stat st;
			char       *p = path_join(dir, name);

			is_dir = (p != NULL && stat(p, &st) == 0 && S_ISDIR(st.st_mode));
			free(p);
		}

		if (is_dir)
			names_push(&subdirs, name);
		else if (is_audio(name))
			names_push(&audio, name);
		else if (is_image(name))
			names_push(&images, name);
	}

	closedir(dp);

	if (audio.n > 1)
		qsort(audio.v, (size_t)audio.n, sizeof(char *), cmp_names);
	if (images.n > 1)
		qsort(images.v, (size_t)images.n, sizeof(char *), cmp_names);
	if (subdirs.n > 1)
		qsort(subdirs.v, (size_t)subdirs.n, sizeof(char *), cmp_names);

	if (audio.n > 0)
		process_dir(sc, dir, dir_name, parent_name, depth, &audio, &images);

	for (int i = 0; i < subdirs.n && depth < MAX_DEPTH; i++)
	{
		char *sub = path_join(dir, subdirs.v[i]);

		if (sub != NULL)
		{
			scan_dir(sc, sub, depth >= 1 ? dir_name : NULL, depth + 1);
			free(sub);
		}
	}

	names_free(&audio);
	names_free(&images);
	names_free(&subdirs);
}

int library_scan(struct library *lib, const char *root, const char *cache_path,
		int rescan, library_progress_fn cb, void *user)
{
	struct scan sc;
	DIR        *dp;

	memset(lib, 0, sizeof(*lib));

	if ((dp = opendir(root)) == NULL)
		return -1;
	closedir(dp);

	memset(&sc, 0, sizeof(sc));
	sc.lib = lib;
	sc.rescan = rescan;
	sc.cb = cb;
	sc.user = user;

	if (!rescan)
		cache_load(&sc.cache, cache_path);

	scan_dir(&sc, root, NULL, 0);

	if (lib->nalbums > 1)
		qsort(lib->albums, (size_t)lib->nalbums, sizeof(struct album), cmp_albums);

	if (cache_path != NULL)
		cache_save(&sc.all, cache_path);

	cache_free(&sc.cache);
	tagvec_free(&sc.all);
	return lib->nalbums;
}

void library_free(struct library *lib)
{
	for (int i = 0; i < lib->nalbums; i++)
	{
		struct album *a = &lib->albums[i];

		for (int j = 0; j < a->ntracks; j++)
		{
			free(a->tracks[j].path);
			free(a->tracks[j].title);
			free(a->tracks[j].artist);
		}

		free(a->tracks);
		free(a->title);
		free(a->artist);
		free(a->dir);
		free(a->folder_image);
	}

	free(lib->albums);
	memset(lib, 0, sizeof(*lib));
}

int library_find_key(const struct library *lib, uint64_t key)
{
	for (int i = 0; i < lib->nalbums; i++)
	{
		if (lib->albums[i].key == key)
			return i;
	}

	return -1;
}
