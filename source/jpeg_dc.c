/**
 * Nagare3DS - JPEG a 1/8 leyendo solo los coeficientes DC (ver jpeg_dc.h).
 *
 * Basado en la norma JPEG (ITU-T T.81). Soporta: Huffman baseline/extendido
 * (SOF0, SOF1) y progresivo (SOF2) de 8 bits, 1 o 3 componentes, cualquier
 * submuestreo, marcadores de reinicio y refinamiento sucesivo del DC.
 *
 * El valor de cada bloque es el que da la IDCT con solo el término DC:
 * DC * cuantización / 8 + 128 (igual que libjpeg al escalar a 1/8).
 */
#include <stdlib.h>
#include <string.h>

#include "jpeg_dc.h"

#define MAX_SIDE  8192 /* más grande no es una portada razonable */
#define FAST_BITS 9

struct huff
{
	int     present;
	uint8_t fast_len[1 << FAST_BITS]; /* 0: el código mide más de FAST_BITS */
	uint8_t fast_val[1 << FAST_BITS];
	int32_t maxcode[17];              /* mayor código de cada largo, -1 si no hay */
	int32_t valoff[17];               /* índice en vals = código + valoff[largo] */
	uint8_t vals[256];
};

struct comp
{
	int      id, h, v, tq;
	int      bw, bh; /* bloques por fila y columna, con el relleno de los MCU */
	int      cw, ch; /* bloques que cubren la imagen de verdad */
	int16_t *dc;
	int      pred;
	int      td, ta;
};

struct dec
{
	const uint8_t *p, *end;
	int            q0[4];
	int            q_present[4];
	struct huff    dc[4], ac[4];
	struct comp    c[3];
	int            ncomp;
	int            width, height;
	int            progressive;
	int            frame;
	int            hmax, vmax, mcux, mcuy;
	int            restart;
	int            rgb_ids; /* componentes llamadas 'R', 'G', 'B' */
	/* lector de bits */
	uint32_t       bits;
	int            nbits;
	int            stop; /* se llegó a un marcador o al final: se lee con ceros */
};

/* ------------------------------------------------------------------------ */
/* Tablas de Huffman                                                        */
/* ------------------------------------------------------------------------ */

static int build_huff(struct huff *h, const uint8_t *counts, const uint8_t *vals, int nvals)
{
	int code = 0, k = 0;

	if (nvals > 256)
		return -1;

	memset(h, 0, sizeof(*h));
	memcpy(h->vals, vals, (size_t)nvals);

	for (int l = 1; l <= 16; l++)
	{
		int n = counts[l - 1];

		h->valoff[l] = k - code;
		h->maxcode[l] = n ? code + n - 1 : -1;

		if (code + n > (1 << l))
			return -1; /* tabla imposible */

		for (int i = 0; i < n; i++, code++, k++)
		{
			if (l <= FAST_BITS)
			{
				int shift = FAST_BITS - l;
				int base = code << shift;

				for (int j = 0; j < (1 << shift); j++)
				{
					h->fast_len[base + j] = (uint8_t)l;
					h->fast_val[base + j] = vals[k];
				}
			}
		}

		code <<= 1;
	}

	h->present = 1;
	return 0;
}

/* ------------------------------------------------------------------------ */
/* Lector de bits de los datos comprimidos                                  */
/* ------------------------------------------------------------------------ */

static void bits_reset(struct dec *d)
{
	d->bits = 0;
	d->nbits = 0;
	d->stop = 0;
}

static void bits_fill(struct dec *d)
{
	while (d->nbits <= 24)
	{
		uint32_t b = 0;

		if (!d->stop && d->p < d->end)
		{
			b = *d->p;

			if (b == 0xFF)
			{
				if (d->p + 1 < d->end && d->p[1] == 0x00)
					d->p += 2; /* FF 00 = el byte FF */
				else
				{
					d->stop = 1; /* un marcador: no se consume */
					b = 0;
				}
			}
			else
				d->p++;
		}
		else
			d->stop = 1;

		d->bits |= b << (24 - d->nbits);
		d->nbits += 8;
	}
}

static int get_bits(struct dec *d, int n)
{
	int v;

	if (n <= 0)
		return 0;

	bits_fill(d);
	v = (int)(d->bits >> (32 - n));
	d->bits <<= n;
	d->nbits -= n;
	return v;
}

static int extend(int v, int s)
{
	return (s > 0 && v < (1 << (s - 1))) ? v - (1 << s) + 1 : v;
}

static int decode_huff(struct dec *d, const struct huff *h)
{
	int idx, l;

	bits_fill(d);
	idx = (int)(d->bits >> (32 - FAST_BITS));
	l = h->fast_len[idx];

	if (l == 0)
	{
		for (l = FAST_BITS + 1; l <= 16; l++)
		{
			int32_t code = (int32_t)(d->bits >> (32 - l));

			if (code <= h->maxcode[l])
			{
				int i = code + h->valoff[l];

				if (i < 0 || i > 255)
					return -1;

				d->bits <<= l;
				d->nbits -= l;
				return h->vals[i];
			}
		}

		return -1; /* código que no existe: datos dañados */
	}

	d->bits <<= l;
	d->nbits -= l;
	return h->fast_val[idx];
}

/* Avanza hasta el siguiente marcador (que no sea de reinicio). */
static void skip_to_marker(struct dec *d)
{
	const uint8_t *p = d->p;

	while (p + 1 < d->end)
	{
		if (p[0] != 0xFF)
		{
			p++;
			continue;
		}

		if (p[1] == 0x00 || (p[1] >= 0xD0 && p[1] <= 0xD7))
			p += 2;
		else if (p[1] == 0xFF)
			p++;
		else
			break;
	}

	d->p = p + 1 < d->end ? p : d->end;
	bits_reset(d);
}

/* Tras un intervalo de reinicio viene un marcador RSTn. Devuelve -1 si en su
 * lugar aparece otro marcador (los datos terminaron antes). */
static int restart_marker(struct dec *d)
{
	const uint8_t *p = d->p;

	while (p + 1 < d->end)
	{
		if (p[0] == 0xFF && p[1] >= 0xD0 && p[1] <= 0xD7)
		{
			d->p = p + 2;
			bits_reset(d);
			for (int i = 0; i < d->ncomp; i++)
				d->c[i].pred = 0;
			return 0;
		}

		if (p[0] == 0xFF && p[1] != 0x00 && p[1] != 0xFF)
			break;

		p++;
	}

	d->p = p;
	return -1;
}

/* ------------------------------------------------------------------------ */
/* Bloques                                                                  */
/* ------------------------------------------------------------------------ */

static int16_t clamp16(int v)
{
	return (int16_t)(v < -32768 ? -32768 : (v > 32767 ? 32767 : v));
}

/* El predictor del DC suma diferencias; con datos dañados podría crecer sin
 * límite. Un DC válido de 8 bits nunca pasa de +-2047. */
static int add_pred(int pred, int diff)
{
	pred += diff;
	return pred < -65535 ? -65535 : (pred > 65535 ? 65535 : pred);
}

/* Baseline: el DC se guarda y los 63 AC se leen solo para saltarlos. */
static int block_baseline(struct dec *d, struct comp *c, int16_t *out)
{
	int t = decode_huff(d, &d->dc[c->td]);

	if (t < 0 || t > 15)
		return -1;

	c->pred = add_pred(c->pred, extend(get_bits(d, t), t));
	*out = clamp16(c->pred);

	for (int k = 1; k < 64;)
	{
		int rs = decode_huff(d, &d->ac[c->ta]);
		int r, s;

		if (rs < 0)
			return -1;

		r = rs >> 4;
		s = rs & 15;

		if (s != 0)
		{
			get_bits(d, s);
			k += r + 1;
		}
		else if (r == 15)
			k += 16;
		else
			break; /* fin de bloque */
	}

	return 0;
}

/* Progresivo, primer escaneo DC: se transmite DC >> al. */
static int block_dc_first(struct dec *d, struct comp *c, int al, int16_t *out)
{
	int t = decode_huff(d, &d->dc[c->td]);

	if (t < 0 || t > 15)
		return -1;

	c->pred = add_pred(c->pred, extend(get_bits(d, t), t));
	*out = clamp16(c->pred * (1 << al));
	return 0;
}

/* Progresivo, refinamiento del DC: un bit más por bloque. */
static void block_dc_refine(struct dec *d, int al, int16_t *out)
{
	if (get_bits(d, 1))
		*out = (int16_t)(*out | (1 << al));
}

/* ------------------------------------------------------------------------ */
/* Escaneos                                                                 */
/* ------------------------------------------------------------------------ */

enum { SCAN_BASELINE, SCAN_DC_FIRST, SCAN_DC_REFINE };

static int do_block(struct dec *d, struct comp *c, int bx, int by, int kind, int al)
{
	int16_t *out;

	if (bx >= c->bw || by >= c->bh)
		return -1;

	out = &c->dc[(size_t)by * c->bw + bx];

	switch (kind)
	{
		case SCAN_BASELINE:
			return block_baseline(d, c, out);
		case SCAN_DC_FIRST:
			return block_dc_first(d, c, al, out);
		default:
			block_dc_refine(d, al, out);
			return 0;
	}
}

static void decode_scan(struct dec *d, struct comp **sc, int ns, int kind, int al)
{
	int left = d->restart;
	int first = 1;

	bits_reset(d);
	for (int i = 0; i < d->ncomp; i++)
		d->c[i].pred = 0;

	if (ns == 1)
	{
		/* Escaneo no intercalado: los bloques de la componente en orden,
		 * solo los que cubren la imagen (sin el relleno de los MCU). */
		struct comp *c = sc[0];

		for (int by = 0; by < c->ch; by++)
		{
			for (int bx = 0; bx < c->cw; bx++)
			{
				if (d->restart > 0 && !first && left == 0)
				{
					if (restart_marker(d) != 0)
						return;
					left = d->restart;
				}

				first = 0;
				if (do_block(d, c, bx, by, kind, al) != 0)
					goto done;
				left--;
			}
		}
	}
	else
	{
		for (int my = 0; my < d->mcuy; my++)
		{
			for (int mx = 0; mx < d->mcux; mx++)
			{
				if (d->restart > 0 && !first && left == 0)
				{
					if (restart_marker(d) != 0)
						return;
					left = d->restart;
				}

				first = 0;
				for (int i = 0; i < ns; i++)
				{
					struct comp *c = sc[i];

					for (int v = 0; v < c->v; v++)
						for (int h = 0; h < c->h; h++)
							if (do_block(d, c, mx * c->h + h, my * c->v + v, kind, al) != 0)
								goto done;
				}
				left--;
			}
		}
	}

done:
	/* Lo que quede (o lo que no se pudo leer) se salta hasta el siguiente
	 * marcador: lo que ya se decodificó se conserva. */
	skip_to_marker(d);
}

/* ------------------------------------------------------------------------ */
/* Segmentos                                                                */
/* ------------------------------------------------------------------------ */

static int parse_sof(struct dec *d, int marker, const uint8_t *s, const uint8_t *e, int alloc)
{
	if (d->frame || e - s < 6 || s[0] != 8)
		return -1;

	d->height = (s[1] << 8) | s[2];
	d->width = (s[3] << 8) | s[4];
	d->ncomp = s[5];
	d->progressive = marker == 0xC2;

	if (d->width == 0 || d->height == 0 || (d->ncomp != 1 && d->ncomp != 3) ||
			e - s < 6 + 3 * d->ncomp)
		return -1;

	d->hmax = d->vmax = 1;
	for (int i = 0; i < d->ncomp; i++)
	{
		struct comp *c = &d->c[i];
		const uint8_t *q = s + 6 + 3 * i;

		c->id = q[0];
		c->h = q[1] >> 4;
		c->v = q[1] & 15;
		c->tq = q[2];

		if (c->h < 1 || c->h > 4 || c->v < 1 || c->v > 4 || c->tq > 3)
			return -1;

		if (c->h > d->hmax)
			d->hmax = c->h;
		if (c->v > d->vmax)
			d->vmax = c->v;
	}

	d->rgb_ids = d->ncomp == 3 && d->c[0].id == 'R' && d->c[1].id == 'G' && d->c[2].id == 'B';
	d->frame = 1;

	if (!alloc)
		return 0;

	if (d->width > MAX_SIDE || d->height > MAX_SIDE)
		return -1;

	d->mcux = (d->width + 8 * d->hmax - 1) / (8 * d->hmax);
	d->mcuy = (d->height + 8 * d->vmax - 1) / (8 * d->vmax);

	for (int i = 0; i < d->ncomp; i++)
	{
		struct comp *c = &d->c[i];
		int px = (d->width * c->h + d->hmax - 1) / d->hmax;
		int py = (d->height * c->v + d->vmax - 1) / d->vmax;

		c->bw = d->mcux * c->h;
		c->bh = d->mcuy * c->v;
		c->cw = (px + 7) / 8;
		c->ch = (py + 7) / 8;
		c->dc = calloc((size_t)c->bw * c->bh, sizeof(int16_t));

		if (c->dc == NULL)
			return -1;
	}

	return 0;
}

static int parse_dqt(struct dec *d, const uint8_t *s, const uint8_t *e)
{
	while (s < e)
	{
		int pq = s[0] >> 4, tq = s[0] & 15;
		int size = pq ? 128 : 64;

		if (pq > 1 || tq > 3 || e - s < 1 + size)
			return -1;

		/* Solo hace falta el primer valor: el del coeficiente DC. */
		d->q0[tq] = pq ? (s[1] << 8) | s[2] : s[1];
		d->q_present[tq] = 1;
		s += 1 + size;
	}

	return 0;
}

static int parse_dht(struct dec *d, const uint8_t *s, const uint8_t *e)
{
	while (s < e)
	{
		int tc = s[0] >> 4, th = s[0] & 15, total = 0;

		if (tc > 1 || th > 3 || e - s < 17)
			return -1;

		for (int i = 0; i < 16; i++)
			total += s[1 + i];

		if (total > 256 || e - s < 17 + total)
			return -1;

		if (build_huff(tc ? &d->ac[th] : &d->dc[th], s + 1, s + 17, total) != 0)
			return -1;

		s += 17 + total;
	}

	return 0;
}

static int parse_sos(struct dec *d, const uint8_t *s, const uint8_t *e)
{
	struct comp *sc[3];
	int          ns, ss, ah, al, kind;

	if (!d->frame || e - s < 1)
		return -1;

	ns = s[0];
	if (ns < 1 || ns > d->ncomp || e - s < 1 + 2 * ns + 3)
		return -1;

	for (int i = 0; i < ns; i++)
	{
		int id = s[1 + 2 * i], t = s[2 + 2 * i];

		sc[i] = NULL;
		for (int j = 0; j < d->ncomp; j++)
			if (d->c[j].id == id)
				sc[i] = &d->c[j];

		if (sc[i] == NULL || (t >> 4) > 3 || (t & 15) > 3)
			return -1;

		sc[i]->td = t >> 4;
		sc[i]->ta = t & 15;
	}

	ss = s[1 + 2 * ns];
	ah = s[3 + 2 * ns] >> 4;
	al = s[3 + 2 * ns] & 15;

	if (d->progressive)
	{
		if (ss != 0)
		{
			/* Escaneo AC: no hace falta para la imagen a 1/8. */
			skip_to_marker(d);
			return 0;
		}

		kind = ah ? SCAN_DC_REFINE : SCAN_DC_FIRST;
		if (al > 13)
			return -1;
	}
	else
	{
		kind = SCAN_BASELINE;
		al = 0;
	}

	for (int i = 0; i < ns; i++)
	{
		if (kind != SCAN_DC_REFINE && !d->dc[sc[i]->td].present)
			return -1;
		if (kind == SCAN_BASELINE && !d->ac[sc[i]->ta].present)
			return -1;
	}

	decode_scan(d, sc, ns, kind, al);
	return 0;
}

/* Recorre los segmentos. Con info_only se detiene en el encabezado (SOF). */
static int parse(struct dec *d, const uint8_t *data, size_t len, int info_only)
{
	if (data == NULL || len < 4 || data[0] != 0xFF || data[1] != 0xD8)
		return -1;

	d->p = data + 2;
	d->end = data + len;

	for (;;)
	{
		const uint8_t *s, *e;
		int            m, seglen;

		while (d->p < d->end && *d->p != 0xFF)
			d->p++; /* basura entre segmentos: se tolera */
		while (d->p < d->end && *d->p == 0xFF)
			d->p++;
		if (d->p >= d->end)
			break;

		m = *d->p++;

		if (m == 0xD9)
			break; /* EOI */
		if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7))
			continue; /* marcadores sin longitud */

		if (d->end - d->p < 2)
			return -1;

		seglen = (d->p[0] << 8) | d->p[1];
		if (seglen < 2 || seglen > d->end - d->p)
			return -1;

		s = d->p + 2;
		e = d->p + seglen;
		d->p = e;

		switch (m)
		{
			case 0xC0:
			case 0xC1:
			case 0xC2:
				if (parse_sof(d, m, s, e, !info_only) != 0)
					return -1;
				if (info_only)
					return 0;
				break;

			case 0xC3: case 0xC5: case 0xC6: case 0xC7:
			case 0xC9: case 0xCA: case 0xCB:
			case 0xCD: case 0xCE: case 0xCF:
				return -1; /* sin pérdida, jerárquico o aritmético: no */

			case 0xC4:
				if (parse_dht(d, s, e) != 0)
					return -1;
				break;

			case 0xDB:
				if (parse_dqt(d, s, e) != 0)
					return -1;
				break;

			case 0xDD:
				if (e - s < 2)
					return -1;
				d->restart = (s[0] << 8) | s[1];
				break;

			case 0xDA:
				if (parse_sos(d, s, e) != 0)
					return -1;
				break;

			default:
				break; /* APPn, COM, etc. */
		}
	}

	return d->frame ? 0 : -1;
}

static void dec_free(struct dec *d)
{
	for (int i = 0; i < 3; i++)
		free(d->c[i].dc);
}

/* ------------------------------------------------------------------------ */
/* API                                                                      */
/* ------------------------------------------------------------------------ */

int jpeg_dc_info(const uint8_t *data, size_t len, int *w, int *h, int *progressive)
{
	struct dec *d = calloc(1, sizeof(*d));
	int         ret;

	if (d == NULL)
		return -1;

	ret = parse(d, data, len, 1);
	if (ret == 0)
	{
		*w = d->width;
		*h = d->height;
		*progressive = d->progressive;
	}

	free(d);
	return ret;
}

static uint8_t clamp8(int v)
{
	return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

int jpeg_dc_decode(const uint8_t *data, size_t len, uint8_t **out, int *ow, int *oh)
{
	struct dec *d = calloc(1, sizeof(*d));
	uint8_t    *rgb;
	int         w, h;

	if (d == NULL)
		return -1;

	if (parse(d, data, len, 0) != 0)
	{
		dec_free(d);
		free(d);
		return -1;
	}

	for (int i = 0; i < d->ncomp; i++)
	{
		if (!d->q_present[d->c[i].tq])
		{
			dec_free(d);
			free(d);
			return -1;
		}
	}

	w = (d->width + 7) / 8;
	h = (d->height + 7) / 8;
	rgb = malloc((size_t)w * h * 3);
	if (rgb == NULL)
	{
		dec_free(d);
		free(d);
		return -1;
	}

	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			int      v[3];
			uint8_t *o = rgb + ((size_t)y * w + x) * 3;

			for (int i = 0; i < d->ncomp; i++)
			{
				const struct comp *c = &d->c[i];
				int bx = x * c->h / d->hmax;
				int by = y * c->v / d->vmax;
				int t;

				if (bx >= c->bw)
					bx = c->bw - 1;
				if (by >= c->bh)
					by = c->bh - 1;

				/* IDCT con solo el DC: DC * q / 8 + 128 (redondeo de libjpeg) */
				t = c->dc[(size_t)by * c->bw + bx] * d->q0[c->tq];
				v[i] = 128 + ((t + 4) >> 3);
			}

			if (d->ncomp == 1)
				o[0] = o[1] = o[2] = clamp8(v[0]);
			else if (d->rgb_ids)
			{
				o[0] = clamp8(v[0]);
				o[1] = clamp8(v[1]);
				o[2] = clamp8(v[2]);
			}
			else
			{
				/* YCbCr (JFIF) -> RGB en punto fijo de 16 bits */
				int yy = clamp8(v[0]) << 16;
				int cb = clamp8(v[1]) - 128;
				int cr = clamp8(v[2]) - 128;

				o[0] = clamp8((yy + 91881 * cr + 32768) >> 16);
				o[1] = clamp8((yy - 22554 * cb - 46802 * cr + 32768) >> 16);
				o[2] = clamp8((yy + 116130 * cb + 32768) >> 16);
			}
		}
	}

	dec_free(d);
	free(d);
	*out = rgb;
	*ow = w;
	*oh = h;
	return 0;
}
