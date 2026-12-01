#include <stdio.h>
#include <stdlib.h>
#include "library.h"

static int calls;
static void progress(void *u, int n, const char *dir) { (void)u; (void)n; (void)dir; calls++; }

int main(int argc, char **argv)
{
	struct library lib;
	int n = library_scan(&lib, argv[1], argc > 2 ? argv[2] : NULL, argc > 3, progress, NULL);
	printf("albums=%d tracks=%d progress_calls=%d\n", n, lib.ntracks, calls);
	for (int i = 0; i < lib.nalbums; i++)
	{
		struct album *a = &lib.albums[i];
		printf("[%d] %s — %s  (dir=%s, img=%s, comparten=%d, key=%016llx)\n", i, a->artist, a->title,
			a->dir + 21, a->folder_image ? a->folder_image + 21 : "-", a->dir_albums, (unsigned long long)a->key);
		for (int j = 0; j < a->ntracks; j++)
			printf("     d%d #%-2d %-28s %s\n", a->tracks[j].disc, a->tracks[j].track, a->tracks[j].title,
				a->tracks[j].artist ? a->tracks[j].artist : "");
	}
	if (lib.nalbums > 0)
		printf("find_key(album 3) = %d\n", library_find_key(&lib, lib.albums[3].key));
	library_free(&lib);
	return 0;
}
