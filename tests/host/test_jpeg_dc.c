/* Prueba de jpeg_dc.c en la PC.
 *   test_jpeg_dc ARCHIVO.jpg SALIDA.ppm   decodifica a 1/8 y guarda un PPM
 *   test_jpeg_dc --fuzz ARCHIVO.jpg N      N versiones dañadas al azar
 *                                          (con AddressSanitizer: no debe
 *                                          haber ni un error de memoria) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jpeg_dc.h"

static uint8_t *read_all(const char *path, size_t *len)
{
	FILE    *f = fopen(path, "rb");
	long     n;
	uint8_t *buf;

	if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) <= 0)
		return NULL;
	rewind(f);
	buf = malloc((size_t)n);
	if (buf == NULL || fread(buf, 1, (size_t)n, f) != (size_t)n)
		return NULL;
	fclose(f);
	*len = (size_t)n;
	return buf;
}

int main(int argc, char **argv)
{
	size_t   len;
	uint8_t *data, *rgb;
	int      w, h, pw, ph, prog;

	if (argc == 4 && strcmp(argv[1], "--fuzz") == 0)
	{
		int      n = atoi(argv[3]), ok = 0;
		uint8_t *copy;

		data = read_all(argv[2], &len);
		if (data == NULL)
			return 2;
		copy = malloc(len);
		srand(12345);

		for (int i = 0; i < n; i++)
		{
			size_t l = len;

			memcpy(copy, data, len);
			switch (i % 3)
			{
				case 0: /* algunos bytes al azar */
					for (int k = 0; k < 1 + rand() % 8; k++)
						copy[rand() % len] = (uint8_t)rand();
					break;
				case 1: /* cortado */
					l = (size_t)rand() % len;
					break;
				default: /* un pedazo repetido en otro lado */
				{
					size_t a = (size_t)rand() % len, b = (size_t)rand() % len;
					size_t m = (size_t)(rand() % 64);
					if (a + m < len && b + m < len)
						memmove(copy + b, copy + a, m);
				}
			}

			if (jpeg_dc_decode(copy, l, &rgb, &w, &h) == 0)
			{
				ok++;
				free(rgb);
			}
		}

		printf("fuzz %s: %d de %d se decodificaron (el resto se rechazó sin fallar)\n", argv[2], ok, n);
		free(copy);
		free(data);
		return 0;
	}

	if (argc != 3)
		return 2;

	data = read_all(argv[1], &len);
	if (data == NULL)
		return 2;

	if (jpeg_dc_info(data, len, &pw, &ph, &prog) != 0)
	{
		printf("info: no es JPEG\n");
		return 1;
	}

	if (jpeg_dc_decode(data, len, &rgb, &w, &h) != 0)
	{
		printf("decode: falló\n");
		return 1;
	}

	{
		FILE *f = fopen(argv[2], "wb");
		fprintf(f, "P6\n%d %d\n255\n", w, h);
		fwrite(rgb, 1, (size_t)w * h * 3, f);
		fclose(f);
	}

	printf("%dx%d %s -> %dx%d\n", pw, ph, prog ? "progresivo" : "baseline", w, h);
	free(rgb);
	free(data);
	return 0;
}
