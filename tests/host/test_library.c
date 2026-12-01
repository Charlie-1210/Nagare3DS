#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "library.h"

static int calls;
static void progress(void *u, int n, const char *dir) { (void)u; (void)n; (void)dir; calls++; }

/* Cómo deben quedar agrupadas las carpetas de make_testdata.py */
struct want
{
	const char *title;
	int         ntracks;
	const char *artist;
	int         dir_albums;
	const char *order[4]; /* primeras pistas, en orden (NULL = no revisar) */
};

static const struct want wants[] = {
	/* Como Apple Music: lo que no tiene etiqueta de álbum va con el nombre de
	 * la carpeta, y un sencillo con su propia etiqueta sale aparte */
	{ "Variadas",          3, "Varios artistas", 2, { "Banda", "Golden", "Yeyo" } },
	{ "I Wanna Be Yours (Violin Version)", 1, "NIKOLAUS", 2, { "I Wanna Be Yours (Violin Version)" } },
	/* varios álbumes en una carpeta: uno por etiqueta */
	{ "Album F",           2, "Banda F",         4, { "F uno", "F dos" } },
	{ "Album G",           2, "Banda F",         4, { "G uno", "G dos" } },
	{ "Album H",           1, "Banda F",         4, { "H sencillo" } },
	{ "Dos Albumes",       1, "Banda F",         4, { "Sin album" } },
	{ "Album X",           3, "Banda X",         2, { "X 1", "X 2", "X 3" } },
	{ "Album X (Bonus)",   1, "Otro",            2, { "Extra" } },
	/* raíz de /music */
	{ "Canciones sueltas", 1, "Nadie",           2, { "Suelta" } },
	{ "Sencillo Raiz",     1, "Alguien",         2, { "Sencillo" } },
	/* ID3 raros: cada etiqueta es su álbum; el disco 2 va después del 1 */
	{ "Álbum A",           2, "Banda A",         5, { "Otra de A", "Cuatro" } },
	{ "Album B",           1, "Señor",           5, { "Viejito" } },
	{ "Album C",           1, "Banda C",         5, { "Vieja Escuela" } },
	{ "Album D",           1, "Banda D",         5, { "Desincronizada" } },
	{ "Album E",           1, "Banda E",         5, { "Tamanio malo" } },
	/* carpeta con un solo archivo: usa su etiqueta, no el nombre de la carpeta */
	{ "Vorbis Album",      1, "Varios",          1, { "Vorbis Song" } },
	{ "Sin Etiquetas",     4, "Artista desconocido", 1, { "Primera", "Segunda", "Tercera", "1979" } },
	{ "Primer Álbum",      3, "Artista Uno",     1, { NULL } },
};

static int check(const struct library *lib)
{
	int fails = 0;

	for (size_t w = 0; w < sizeof(wants) / sizeof(wants[0]); w++)
	{
		const struct want  *e = &wants[w];
		const struct album *a = NULL;

		for (int i = 0; i < lib->nalbums; i++)
			if (strcmp(lib->albums[i].title, e->title) == 0)
				a = &lib->albums[i];

		if (a == NULL)
		{
			printf("FALLA: no existe el álbum «%s»\n", e->title);
			fails++;
			continue;
		}

		if (a->ntracks != e->ntracks || strcmp(a->artist, e->artist) != 0 || a->dir_albums != e->dir_albums)
		{
			printf("FALLA: «%s»: %d pistas, artista «%s», comparten=%d (esperaba %d, «%s», %d)\n",
				e->title, a->ntracks, a->artist, a->dir_albums, e->ntracks, e->artist, e->dir_albums);
			fails++;
		}

		for (int j = 0; j < 4 && e->order[j] != NULL; j++)
		{
			if (j >= a->ntracks || strcmp(a->tracks[j].title, e->order[j]) != 0)
			{
				printf("FALLA: «%s» pista %d es «%s», esperaba «%s»\n", e->title, j,
					j < a->ntracks ? a->tracks[j].title : "-", e->order[j]);
				fails++;
			}
		}
	}

	printf("agrupación: %d fallas\n", fails);
	return fails;
}

int main(int argc, char **argv)
{
	struct library lib;
	int            fails;
	int            n = library_scan(&lib, argv[1], argc > 2 ? argv[2] : NULL, argc > 3, progress, NULL);

	printf("albums=%d tracks=%d progress_calls=%d\n", n, lib.ntracks, calls);
	for (int i = 0; i < lib.nalbums; i++)
	{
		struct album *a = &lib.albums[i];
		const char   *rel = strstr(a->dir, "/music");

		printf("[%d] %s — %s  (dir=%s, img=%s, comparten=%d, key=%016llx)\n", i, a->artist, a->title,
			rel ? rel : a->dir, a->folder_image ? strrchr(a->folder_image, '/') + 1 : "-", a->dir_albums,
			(unsigned long long)a->key);
		for (int j = 0; j < a->ntracks; j++)
			printf("     d%d #%-2d %-36s %s\n", a->tracks[j].disc, a->tracks[j].track, a->tracks[j].title,
				a->tracks[j].artist ? a->tracks[j].artist : "");
	}
	if (lib.nalbums > 3)
		printf("find_key(album 3) = %d\n", library_find_key(&lib, lib.albums[3].key));

	fails = check(&lib);
	library_free(&lib);
	return fails ? 1 : 0;
}
