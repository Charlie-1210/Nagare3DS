/* Prueba de meta.c en la PC: imprime los campos separados por tabuladores y
 * guarda la imagen embebida para que el script de Python compare el md5. */
#include <stdio.h>
#include <string.h>
#include "meta.h"

int main(int argc, char **argv)
{
	for (int i = 1; i < argc; i++)
	{
		struct meta m, t;
		char        out[512];

		meta_read(argv[i], &m, META_TAGS | META_PICTURE);
		meta_read(argv[i], &t, META_TAGS); /* modo "solo texto" (streaming) */

		int same = !strcmp(m.title, t.title) && !strcmp(m.artist, t.artist) &&
			!strcmp(m.album, t.album) && !strcmp(m.album_artist, t.album_artist) &&
			m.track == t.track && m.disc == t.disc && t.pic == NULL;

		snprintf(out, sizeof(out), "/tmp/ctrflow_pic_%d.bin", i);
		if (m.pic)
		{
			FILE *f = fopen(out, "wb");
			fwrite(m.pic, 1, m.pic_len, f);
			fclose(f);
		}

		printf("%s\t%s\t%s\t%s\t%s\t%d\t%d\t%zu\t%d\t%s\t%d\n", argv[i], m.title, m.artist,
				m.album, m.album_artist, m.track, m.disc, m.pic_len, m.pic_type,
				m.pic ? out : "-", same);
		meta_free(&m);
		meta_free(&t);
	}
	return 0;
}
