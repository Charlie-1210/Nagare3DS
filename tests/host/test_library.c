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
	/* un sencillo con etiqueta propia dentro de una carpeta variada se queda en ella */
	{ "Variadas",          4, "Varios artistas", 1, { "Banda", "Golden", "I Wanna Be Yours (Violin Version)", "Yeyo" } },
	/* dos álbumes completos en una carpeta se separan; lo demás va con el nombre de la carpeta */
	{ "Album F",           2, "Banda F",         3, { "F uno", "F dos" } },
	{ "Album G",           2, "Banda F",         3, { "G uno", "G dos" } },
	{ "Dos Albumes",       2, "Banda F",         3, { "H sencillo", "Sin album" } },
	/* pista extra con otra etiqueta: se une al álbum y va al final */
	{ "Album X",           4, "Banda X",         1, { "X 1", "X 2", "X 3", "Extra" } },
	/* raíz de /music */
	{ "Canciones sueltas", 2, "Varios artistas", 1, { "Sencillo", "Suelta" } },
	{ "Mezcla",            6, "Varios artistas", 1, { "Viejito" } },
	/* carpeta con un solo archivo: usa su etiqueta, no el nombre de la carpeta */
	{ "Vorbis Album",      1, "Varios",          1, { "Vorbis Song" } },
	{ "Sin Etiquetas",     4, "Artista desconocido", 1, { "Primera", "Segunda", "Tercera", "1979" } },
	{ "Primer Álbum",      3, "Artista Uno",     1, { NULL } },
};

/* Estos sencillos ya no deben salir como álbum aparte */
static const char *const unwanted[] = {
	"I Wanna Be Yours (Violin Version)", "Album H", "Album X (Bonus)", "Sencillo Raiz", "Álbum A",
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

	for (size_t u = 0; u < sizeof(unwanted) / sizeof(unwanted[0]); u++)
	{
		for (int i = 0; i < lib->nalbums; i++)
		{
			if (strcmp(lib->albums[i].title, unwanted[u]) == 0)
			{
				printf("FALLA: «%s» salió como álbum aparte\n", unwanted[u]);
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
