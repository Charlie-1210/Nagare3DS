/**
 * Nagare3DS - JPEG a 1/8 de su tamaño, leyendo solo los coeficientes DC.
 *
 * Una portada de 3000x3000 necesita entre 40 y 50 MB para decodificarse
 * completa, más de lo que le queda a la app en la 3DS. Aquí cada bloque de
 * 8x8 píxeles se convierte en un solo píxel con su promedio (el coeficiente
 * DC): 3000x3000 sale a 375x375 usando menos de 1 MB, y de sobra alcanza
 * para la portada de 128 px. Funciona con JPEG normal (baseline) y
 * progresivo; del progresivo solo se leen los escaneos DC y el resto se
 * salta sin decodificar.
 *
 * No depende de la 3DS: se puede probar en la PC.
 */
#ifndef NAGARE_JPEG_DC_H
#define NAGARE_JPEG_DC_H

#include <stddef.h>
#include <stdint.h>

/**
 * Lee el tamaño de un JPEG sin decodificarlo. *progressive queda en 1 si es
 * progresivo. Devuelve 0 si es un JPEG que jpeg_dc_decode puede leer.
 */
int jpeg_dc_info(const uint8_t *data, size_t len, int *w, int *h, int *progressive);

/**
 * Decodifica a 1/8. Deja en *out un búfer RGB (liberarlo con free) de
 * *ow x *oh píxeles, que son ceil(ancho / 8) x ceil(alto / 8).
 * Devuelve 0 si salió bien.
 */
int jpeg_dc_decode(const uint8_t *data, size_t len, uint8_t **out, int *ow, int *oh);

#endif
