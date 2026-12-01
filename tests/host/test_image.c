#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "image.h"

static unsigned char *slurp(const char *p, size_t *n)
{
	FILE *f = fopen(p, "rb"); if (!f) return NULL;
	fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); rewind(f);
	unsigned char *b = malloc(*n); if (fread(b, 1, *n, f) != *n) { fclose(f); free(b); return NULL; }
	fclose(f); return b;
}

int main(int argc, char **argv)
{
	/* uso: test_image entrada.jpg salida_rgba salida_gpu [semilla_placeholder salida_ph] */
	size_t n;
	unsigned char *data = slurp(argv[1], &n);
	unsigned char *rgba = malloc(COVER_RGBA_BYTES), *work = malloc(COVER_RGBA_BYTES);
	unsigned char *tex = malloc(image_tex_bytes());
	if (!data || image_cover_from_memory(data, n, rgba) != 0) { puts("decode FAIL"); return 1; }
	FILE *f = fopen(argv[2], "wb"); fwrite(rgba, 1, COVER_RGBA_BYTES, f); fclose(f);
	memcpy(work, rgba, COVER_RGBA_BYTES);
	image_to_gpu(work, tex);
	f = fopen(argv[3], "wb"); fwrite(tex, 1, image_tex_bytes(), f); fclose(f);
	if (argc > 5) {
		image_placeholder((unsigned)atoi(argv[4]), rgba);
		f = fopen(argv[5], "wb"); fwrite(rgba, 1, COVER_RGBA_BYTES, f); fclose(f);
	}
	/* basura no debe tronar */
	unsigned char junk[100]; memset(junk, 0xFF, sizeof junk);
	printf("junk -> %d, tex_bytes=%zu\n", image_cover_from_memory(junk, sizeof junk, rgba), image_tex_bytes());
	free(data); free(rgba); free(work); free(tex);
	return 0;
}
