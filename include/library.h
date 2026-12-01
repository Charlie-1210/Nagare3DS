/**
 * ctrflow - biblioteca musical.
 *
 * Recorre la carpeta de música y arma la lista de álbumes:
 *  - Un álbum = carpeta + etiqueta "álbum" (si en una carpeta hay canciones
 *    de varios álbumes, se separan; si no hay etiquetas, el álbum se llama
 *    como la carpeta).
 *  - Si no hay artista en las etiquetas y la estructura es
 *    música/Artista/Álbum, se usa el nombre de la carpeta padre.
 *
 * Las etiquetas leídas se guardan en una caché para que los siguientes
 * arranques sean rápidos (la SD de la 3DS es lenta abriendo archivos).
 *
 * No depende de la 3DS: se puede probar en la PC.
 */
#ifndef CTRFLOW_LIBRARY_H
#define CTRFLOW_LIBRARY_H

#include <stdint.h>

struct track
{
	char *path;
	char *title;
	char *artist; /* NULL si coincide con el artista del álbum */
	int   track;
	int   disc;
};

struct album
{
	char         *title;
	char         *artist;
	char         *dir;
	char         *folder_image; /* cover.jpg, folder.png... o NULL */
	int           dir_albums;   /* álbumes que comparten la carpeta */
	struct track *tracks;
	int           ntracks;
	uint64_t      key;          /* identifica al álbum entre arranques */
};

struct library
{
	struct album *albums;
	int           nalbums;
	int           ntracks;
};

/* Llamada durante el escaneo para mostrar progreso. */
typedef void (*library_progress_fn)(void *user, int tracks, const char *dir);

/**
 * Escanea 'root' recursivamente.
 * \param cache_path  Archivo de caché de etiquetas (NULL = sin caché).
 * \param rescan      Si no es 0, ignora la caché y lee todo de nuevo.
 * \return Número de álbumes encontrados, o -1 si no se pudo abrir 'root'.
 */
int library_scan(struct library *lib, const char *root, const char *cache_path,
		int rescan, library_progress_fn cb, void *user);

void library_free(struct library *lib);

/** Índice del álbum con esa clave, o -1. */
int library_find_key(const struct library *lib, uint64_t key);

/** FNV-1a de 64 bits (encadenable: pasa el resultado anterior como h). */
uint64_t library_hash(const char *s, uint64_t h);
#define LIBRARY_HASH_INIT 0xcbf29ce484222325ULL

/** Comparación "natural" sin distinguir mayúsculas: "2" < "10". */
int natcasecmp(const char *a, const char *b);

#endif
