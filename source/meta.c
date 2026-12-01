/**
 * Nagare3DS - lector de metadatos y portadas embebidas.
 * Ver meta.h para los formatos soportados.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "meta.h"

/* Límites de seguridad para no reventar la memoria con archivos raros. */
#define PIC_MAX_BYTES   (12u * 1024u * 1024u)
#define READ_CHUNK      (64u * 1024u)

size_t meta_fread(void *dst, size_t n, FILE *f)
{
	uint8_t *p = dst;
	size_t   done = 0;

	while (done < n)
	{
		size_t k = n - done < READ_CHUNK ? n - done : READ_CHUNK;
		size_t r = fread(p + done, 1, k, f);

		done += r;
		if (r != k)
			break;
	}

	return done;
}
#define TAG_MAX_BYTES   (24u * 1024u * 1024u)
#define TEXT_READ_MAX   1024u
#define COMMENTS_MAX    4096u

/* ------------------------------------------------------------------------ */
/* Utilidades                                                               */
/* ------------------------------------------------------------------------ */

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
		((uint32_t)p[2] << 8) | p[3];
}

static uint32_t be24(const uint8_t *p)
{
	return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}

static uint32_t le32(const uint8_t *p)
{
	return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
		((uint32_t)p[1] << 8) | p[0];
}

static uint32_t syncsafe32(const uint8_t *p)
{
	return ((uint32_t)(p[0] & 0x7F) << 21) | ((uint32_t)(p[1] & 0x7F) << 14) |
		((uint32_t)(p[2] & 0x7F) << 7) | (p[3] & 0x7F);
}

/* Búfer de texto UTF-8 con capacidad fija. Si un carácter no cabe, se
 * marca como lleno y ya no se agrega nada (así nunca queda cortado). */
struct sbuf
{
	char  *s;
	size_t cap;
	size_t len;
	int    full;
};

static void sbuf_put(struct sbuf *b, uint32_t cp)
{
	uint8_t tmp[4];
	size_t  n;

	if (b->full)
		return;

	if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
		cp = 0xFFFD;

	if (cp < 0x80)
	{
		tmp[0] = (uint8_t)cp;
		n = 1;
	}
	else if (cp < 0x800)
	{
		tmp[0] = (uint8_t)(0xC0 | (cp >> 6));
		tmp[1] = (uint8_t)(0x80 | (cp & 0x3F));
		n = 2;
	}
	else if (cp < 0x10000)
	{
		tmp[0] = (uint8_t)(0xE0 | (cp >> 12));
		tmp[1] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
		tmp[2] = (uint8_t)(0x80 | (cp & 0x3F));
		n = 3;
	}
	else
	{
		tmp[0] = (uint8_t)(0xF0 | (cp >> 18));
		tmp[1] = (uint8_t)(0x80 | ((cp >> 12) & 0x3F));
		tmp[2] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
		tmp[3] = (uint8_t)(0x80 | (cp & 0x3F));
		n = 4;
	}

	if (b->len + n + 1 > b->cap)
	{
		b->full = 1;
		return;
	}

	memcpy(b->s + b->len, tmp, n);
	b->len += n;
	b->s[b->len] = '\0';
}

/* Quita espacios al final (y al inicio). */
static void trim(char *s)
{
	size_t len = strlen(s);
	size_t start = 0;

	while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
				s[len - 1] == '\r' || s[len - 1] == '\n'))
		s[--len] = '\0';

	while (s[start] == ' ' || s[start] == '\t')
		start++;

	if (start > 0)
		memmove(s, s + start, len - start + 1);
}

/* Copia texto UTF-8 (hasta n bytes o un NUL) sin cortar caracteres. */
static void copy_utf8(char *dst, size_t cap, const char *src, size_t n)
{
	const char *nul = memchr(src, '\0', n);

	if (nul != NULL)
		n = (size_t)(nul - src);

	if (n > cap - 1)
	{
		n = cap - 1;
		/* Si el primer byte que se queda fuera es de continuación,
		 * retrocede para dejar fuera el carácter completo. */
		while (n > 0 && ((uint8_t)src[n] & 0xC0) == 0x80)
			n--;
	}

	memcpy(dst, src, n);
	dst[n] = '\0';
	trim(dst);
}

/* Texto de ID3: enc 0 = ISO-8859-1, 1 = UTF-16 con BOM, 2 = UTF-16BE,
 * 3 = UTF-8. Solo toma el primer valor (hasta el primer NUL). */
static void id3_text(const uint8_t *p, size_t n, int enc, char *dst, size_t cap)
{
	struct sbuf b = { dst, cap, 0, 0 };
	dst[0] = '\0';

	if (enc == 3)
	{
		copy_utf8(dst, cap, (const char *)p, n);
		return;
	}

	if (enc == 1 || enc == 2)
	{
		int le = (enc == 1);
		size_t i = 0;

		if (n >= 2 && p[0] == 0xFF && p[1] == 0xFE)
		{
			le = 1;
			i = 2;
		}
		else if (n >= 2 && p[0] == 0xFE && p[1] == 0xFF)
		{
			le = 0;
			i = 2;
		}

		while (i + 1 < n)
		{
			uint32_t u = le ? (uint32_t)(p[i] | (p[i + 1] << 8)) :
				(uint32_t)((p[i] << 8) | p[i + 1]);
			i += 2;

			if (u == 0)
				break;

			if (u >= 0xD800 && u <= 0xDBFF && i + 1 < n)
			{
				uint32_t lo = le ? (uint32_t)(p[i] | (p[i + 1] << 8)) :
					(uint32_t)((p[i] << 8) | p[i + 1]);

				if (lo >= 0xDC00 && lo <= 0xDFFF)
				{
					i += 2;
					u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
				}
				else
					u = 0xFFFD;
			}
			else if (u >= 0xD800 && u <= 0xDFFF)
				u = 0xFFFD;

			sbuf_put(&b, u);
		}
	}
	else
	{
		/* ISO-8859-1: cada byte es un code point. */
		for (size_t i = 0; i < n && p[i] != 0; i++)
			sbuf_put(&b, p[i]);
	}

	trim(dst);
}

/* Quita la "desincronización" de ID3 (FF 00 -> FF). Devuelve la nueva
 * longitud; trabaja sobre el mismo búfer. */
static size_t id3_unsync(uint8_t *buf, size_t n)
{
	size_t j = 0;

	for (size_t i = 0; i < n; i++)
	{
		buf[j++] = buf[i];
		if (buf[i] == 0xFF && i + 1 < n && buf[i + 1] == 0x00)
			i++;
	}

	return j;
}

static int parse_int(const char *s)
{
	/* "3", "03", "3/12" -> 3 */
	return (int)strtol(s, NULL, 10);
}

/* Se queda con la mejor imagen: la portada frontal (tipo 3) gana. */
static void take_picture(struct meta *m, const uint8_t *data, size_t n, int type)
{
	uint8_t *copy;

	if (n < 16 || n > PIC_MAX_BYTES)
		return;

	if (m->pic != NULL && (m->pic_type == 3 || type != 3))
		return;

	copy = malloc(n);
	if (copy == NULL)
		return;

	memcpy(copy, data, n);
	free(m->pic);
	m->pic = copy;
	m->pic_len = n;
	m->pic_type = type;
}

/* Bloque PICTURE de FLAC (también va dentro de METADATA_BLOCK_PICTURE). */
static void parse_flac_picture(const uint8_t *b, size_t n, struct meta *m)
{
	size_t   p = 0;
	uint32_t type, len;

	if (n < 32)
		return;

	type = be32(b);
	p = 4;

	len = be32(b + p); /* tipo MIME */
	p += 4;
	if (len > n - p)
		return;
	p += len;

	if (n - p < 4)
		return;
	len = be32(b + p); /* descripción */
	p += 4;
	if (len > n - p)
		return;
	p += len;

	if (n - p < 20)
		return;
	p += 16; /* ancho, alto, profundidad, colores */

	len = be32(b + p);
	p += 4;
	if (len > n - p)
		return;

	take_picture(m, b + p, len, (int)type);
}

size_t meta_base64_decode(const char *in, size_t len, uint8_t *out)
{
	uint32_t acc = 0;
	int      bits = 0;
	size_t   o = 0;

	for (size_t i = 0; i < len; i++)
	{
		int c = (unsigned char)in[i];
		int v;

		if (c >= 'A' && c <= 'Z')
			v = c - 'A';
		else if (c >= 'a' && c <= 'z')
			v = c - 'a' + 26;
		else if (c >= '0' && c <= '9')
			v = c - '0' + 52;
		else if (c == '+' || c == '-')
			v = 62;
		else if (c == '/' || c == '_')
			v = 63;
		else if (c == '=')
			break;
		else
			continue; /* espacios, saltos de línea */

		acc = (acc << 6) | (uint32_t)v;
		bits += 6;

		if (bits >= 8)
		{
			bits -= 8;
			out[o++] = (uint8_t)(acc >> bits);
		}
	}

	return o;
}

/* ------------------------------------------------------------------------ */
/* Lectores abstractos (archivo acotado o paquete Ogg)                      */
/* ------------------------------------------------------------------------ */

struct rd
{
	int (*read)(struct rd *r, void *dst, size_t n);
	int (*skip)(struct rd *r, size_t n);
};

/* Lector sobre un archivo, limitado a 'len' bytes. */
struct file_rd
{
	struct rd base;
	FILE     *f;
	size_t    len;
	size_t    pos;
};

static int file_rd_read(struct rd *r, void *dst, size_t n)
{
	struct file_rd *fr = (struct file_rd *)r;

	if (fr->len - fr->pos < n)
		return -1;

	if (n > 0 && meta_fread(dst, n, fr->f) != n)
		return -1;

	fr->pos += n;
	return 0;
}

static int file_rd_skip(struct rd *r, size_t n)
{
	struct file_rd *fr = (struct file_rd *)r;

	if (fr->len - fr->pos < n)
		return -1;

	if (n > 0 && fseek(fr->f, (long)n, SEEK_CUR) != 0)
		return -1;

	fr->pos += n;
	return 0;
}

/* Lector del contenido de UN paquete Ogg que puede abarcar varias páginas. */
struct ogg_rd
{
	struct rd base;
	FILE     *f;
	uint32_t  serial;
	int       have_serial;
	uint8_t   lace[255];
	int       nseg;
	int       seg;
	uint32_t  avail; /* bytes contiguos del paquete en esta página */
	int       ends;  /* el paquete termina después de 'avail' */
	int       pages;
};

static int ogg_load_page(struct ogg_rd *o)
{
	for (;;)
	{
		uint8_t  h[27];
		int      n;
		uint32_t serial;

		if (++o->pages > 4000)
			return -1;

		if (fread(h, 1, 27, o->f) != 27 || memcmp(h, "OggS", 4) != 0)
			return -1;

		n = h[26];
		if (fread(o->lace, 1, (size_t)n, o->f) != (size_t)n)
			return -1;

		serial = le32(h + 14);

		/* Página de otro flujo lógico (multiplexado): se salta. */
		if (o->have_serial && serial != o->serial)
		{
			long body = 0;

			for (int i = 0; i < n; i++)
				body += o->lace[i];

			if (fseek(o->f, body, SEEK_CUR) != 0)
				return -1;

			continue;
		}

		o->serial = serial;
		o->have_serial = 1;
		o->nseg = n;
		o->seg = 0;
		return 0;
	}
}

/* Calcula cuántos bytes del paquete actual siguen contiguos. */
static int ogg_span(struct ogg_rd *o)
{
	uint32_t n = 0;

	while (o->seg >= o->nseg)
	{
		if (ogg_load_page(o) != 0)
			return -1;
	}

	o->ends = 0;
	while (o->seg < o->nseg)
	{
		uint8_t l = o->lace[o->seg++];

		n += l;
		if (l < 255)
		{
			o->ends = 1;
			break;
		}
	}

	o->avail = n;
	return 0;
}

static int ogg_rd_read(struct rd *r, void *dst, size_t n)
{
	struct ogg_rd *o = (struct ogg_rd *)r;
	uint8_t       *d = dst;

	while (n > 0)
	{
		size_t k;

		if (o->avail == 0)
		{
			if (o->ends)
				return -1; /* se acabó el paquete */

			if (ogg_span(o) != 0)
				return -1;

			continue;
		}

		k = n < o->avail ? n : o->avail;
		if (fread(d, 1, k, o->f) != k)
			return -1;

		d += k;
		n -= k;
		o->avail -= (uint32_t)k;
	}

	return 0;
}

static int ogg_rd_skip(struct rd *r, size_t n)
{
	struct ogg_rd *o = (struct ogg_rd *)r;

	while (n > 0)
	{
		size_t k;

		if (o->avail == 0)
		{
			if (o->ends)
				return -1;

			if (ogg_span(o) != 0)
				return -1;

			continue;
		}

		k = n < o->avail ? n : o->avail;
		if (fseek(o->f, (long)k, SEEK_CUR) != 0)
			return -1;

		n -= k;
		o->avail -= (uint32_t)k;
	}

	return 0;
}

/* Salta lo que quede del paquete actual. */
static int ogg_finish_packet(struct ogg_rd *o)
{
	for (;;)
	{
		if (o->avail > 0)
		{
			if (fseek(o->f, (long)o->avail, SEEK_CUR) != 0)
				return -1;

			o->avail = 0;
		}

		if (o->ends)
			return 0;

		if (ogg_span(o) != 0)
			return -1;
	}
}

/* ------------------------------------------------------------------------ */
/* Comentarios Vorbis (FLAC, Ogg Vorbis, Ogg Opus)                          */
/* ------------------------------------------------------------------------ */

static int key_is(const char *key, size_t klen, const char *name)
{
	size_t n = strlen(name);

	if (klen != n)
		return 0;

	for (size_t i = 0; i < n; i++)
	{
		if (toupper((unsigned char)key[i]) != name[i])
			return 0;
	}

	return 1;
}

static int vorbis_comments(struct rd *r, struct meta *m, int flags)
{
	uint8_t  b4[4];
	uint32_t count;

	if (r->read(r, b4, 4) != 0)
		return -1;
	if (r->skip(r, le32(b4)) != 0) /* vendor */
		return -1;
	if (r->read(r, b4, 4) != 0)
		return -1;

	count = le32(b4);
	if (count > COMMENTS_MAX)
		count = COMMENTS_MAX;

	for (uint32_t i = 0; i < count; i++)
	{
		char     head[48];
		uint32_t clen, hn, rest;
		char    *eq;
		size_t   klen, vin;
		char    *dst = NULL;
		int     *num = NULL;
		int      pic = 0; /* 1 = METADATA_BLOCK_PICTURE, 2 = COVERART */

		if (r->read(r, b4, 4) != 0)
			return -1;

		clen = le32(b4);
		hn = clen < sizeof(head) - 1 ? clen : (uint32_t)sizeof(head) - 1;

		if (r->read(r, head, hn) != 0)
			return -1;

		head[hn] = '\0';
		rest = clen - hn;
		eq = memchr(head, '=', hn);

		if (eq == NULL)
		{
			if (r->skip(r, rest) != 0)
				return -1;
			continue;
		}

		klen = (size_t)(eq - head);
		vin = hn - klen - 1;

		if (key_is(head, klen, "TITLE"))
			dst = m->title;
		else if (key_is(head, klen, "ARTIST"))
			dst = m->artist;
		else if (key_is(head, klen, "ALBUM"))
			dst = m->album;
		else if (key_is(head, klen, "ALBUMARTIST") ||
				key_is(head, klen, "ALBUM ARTIST") ||
				key_is(head, klen, "ALBUM_ARTIST"))
			dst = m->album_artist;
		else if (key_is(head, klen, "TRACKNUMBER"))
			num = &m->track;
		else if (key_is(head, klen, "DISCNUMBER"))
			num = &m->disc;
		else if (key_is(head, klen, "METADATA_BLOCK_PICTURE"))
			pic = 1;
		else if (key_is(head, klen, "COVERART"))
			pic = 2;

		if ((dst != NULL || num != NULL) && (flags & META_TAGS) &&
				(dst == NULL || dst[0] == '\0') && (num == NULL || *num == 0))
		{
			char   tmp[META_STR_MAX];
			size_t cap = sizeof(tmp) - 1;
			size_t have = vin < cap ? vin : cap;
			size_t more = rest < cap - have ? rest : cap - have;

			memcpy(tmp, eq + 1, have);
			if (more > 0 && r->read(r, tmp + have, more) != 0)
				return -1;
			if (r->skip(r, rest - more) != 0)
				return -1;

			tmp[have + more] = '\0';

			if (dst != NULL)
				copy_utf8(dst, META_STR_MAX, tmp, have + more);
			else
				*num = parse_int(tmp);
		}
		else if (pic != 0 && (flags & META_PICTURE) &&
				(m->pic == NULL || m->pic_type != 3))
		{
			size_t   vlen = (size_t)clen - klen - 1;
			char    *b64;
			uint8_t *bin;
			size_t   bn;

			if (vlen > (size_t)PIC_MAX_BYTES / 3 * 4 + 1024)
			{
				if (r->skip(r, rest) != 0)
					return -1;
				continue;
			}

			b64 = malloc(vlen + 1);
			bin = malloc(vlen / 4 * 3 + 4);
			if (b64 == NULL || bin == NULL)
			{
				free(b64);
				free(bin);
				if (r->skip(r, rest) != 0)
					return -1;
				continue;
			}

			memcpy(b64, eq + 1, vin);
			if (r->read(r, b64 + vin, rest) != 0)
			{
				free(b64);
				free(bin);
				return -1;
			}

			bn = meta_base64_decode(b64, vlen, bin);
			free(b64);

			if (pic == 1)
				parse_flac_picture(bin, bn, m);
			else
				take_picture(m, bin, bn, 3);

			free(bin);
		}
		else
		{
			if (r->skip(r, rest) != 0)
				return -1;
		}
	}

	return 0;
}

/* ------------------------------------------------------------------------ */
/* ID3v2                                                                    */
/* ------------------------------------------------------------------------ */

static int id3_frame_id_ok(const uint8_t *p, int n)
{
	for (int i = 0; i < n; i++)
	{
		if (!((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= '0' && p[i] <= '9')))
			return 0;
	}

	return 1;
}

/* ¿Lo que hay en p (quedan 'avail' bytes de etiqueta) parece el inicio de
 * otro cuadro, relleno o el final exacto de la etiqueta? */
static int id3_next_ok(const uint8_t *p, size_t avail)
{
	size_t n;

	if (avail == 0)
		return 1;

	if (avail >= 10 && id3_frame_id_ok(p, 4))
		return 1;

	/* Relleno: todo en ceros (revisamos hasta 16 bytes) */
	n = avail < 16 ? avail : 16;
	for (size_t i = 0; i < n; i++)
	{
		if (p[i] != 0)
			return 0;
	}

	return 1;
}

/* Versión para cuando leemos del archivo: mira 'skip' bytes adelante sin
 * mover la posición. */
static int id3_next_ok_file(FILE *f, size_t skip, size_t avail)
{
	uint8_t buf[16];
	size_t  n = avail < sizeof(buf) ? avail : sizeof(buf);
	long    here = ftell(f);
	int     ok = 0;

	if (fseek(f, (long)skip, SEEK_CUR) == 0 && fread(buf, 1, n, f) == n)
		ok = id3_next_ok(buf, avail < sizeof(buf) ? avail : sizeof(buf));

	fseek(f, here, SEEK_SET);
	return ok;
}

static void parse_apic(const uint8_t *d, size_t dn, int ver, struct meta *m)
{
	size_t p = 1;
	int    enc, type;

	if (dn < 4)
		return;

	enc = d[0];

	if (ver == 2)
		p += 3; /* "JPG" / "PNG" */
	else
	{
		while (p < dn && d[p] != 0) /* tipo MIME */
			p++;
		p++;
	}

	if (p >= dn)
		return;

	type = d[p++];

	/* Descripción terminada en NUL (doble NUL en UTF-16). */
	if (enc == 1 || enc == 2)
	{
		while (p + 1 < dn && !(d[p] == 0 && d[p + 1] == 0))
			p += 2;
		p += 2;
	}
	else
	{
		while (p < dn && d[p] != 0)
			p++;
		p++;
	}

	if (p >= dn)
		return;

	take_picture(m, d + p, dn - p, type);
}

/* Lee la etiqueta ID3v2 que empieza en la posición actual del archivo.
 * Al terminar, deja el archivo justo después de la etiqueta. */
static int parse_id3v2(FILE *f, struct meta *m, int flags)
{
	uint8_t  h[10];
	int      ver;
	uint8_t  tflags;
	uint32_t size, end;
	uint8_t *whole = NULL;
	size_t   len, pos = 0;
	int      hdrlen;
	long     tag_start = ftell(f);

	if (fread(h, 1, 10, f) != 10 || memcmp(h, "ID3", 3) != 0)
		return -1;

	ver = h[3];
	tflags = h[5];
	size = syncsafe32(h + 6);
	end = 10 + size + ((ver == 4 && (tflags & 0x10)) ? 10 : 0);

	/* Versión desconocida o compresión de v2.2: se ignora la etiqueta. */
	if (ver < 2 || ver > 4 || (ver == 2 && (tflags & 0x40)) ||
			size > TAG_MAX_BYTES)
		goto out;

	/* Con portada (o desincronización global de v2.2/2.3) leemos la
	 * etiqueta completa a memoria; si solo queremos texto, vamos
	 * leyendo cuadro por cuadro y saltando lo demás. */
	if ((flags & META_PICTURE) || (ver < 4 && (tflags & 0x80)))
	{
		whole = malloc(size ? size : 1);
		if (whole == NULL)
			goto out;

		len = meta_fread(whole, size, f);
		if (ver < 4 && (tflags & 0x80))
			len = id3_unsync(whole, len);
	}
	else
		len = size;

	hdrlen = (ver == 2) ? 6 : 10;

	/* Encabezado extendido */
	if (tflags & 0x40)
	{
		uint8_t  e[4];
		uint32_t esz;

		if (len < 4)
			goto out;

		if (whole != NULL)
			memcpy(e, whole, 4);
		else if (fread(e, 1, 4, f) != 4)
			goto out;

		pos = 4;
		esz = (ver == 4) ? syncsafe32(e) : be32(e);

		if (ver == 4)
		{
			if (esz < 4 || esz > len)
				goto out;
			pos = esz;
		}
		else
		{
			if (esz > len - 4)
				goto out;
			pos = 4 + esz;
		}

		if (whole == NULL && fseek(f, tag_start + 10 + (long)pos, SEEK_SET) != 0)
			goto out;
	}

	while (len - pos >= (size_t)hdrlen)
	{
		uint8_t  fh[10];
		char     id[5] = { 0 };
		uint32_t fsize;
		uint16_t fflags = 0;
		char    *dst = NULL;
		int     *num = NULL;
		int      is_pic = 0;
		size_t   pre = 0;
		int      f_unsync = 0;
		uint8_t *payload;
		uint8_t *alloc = NULL;
		size_t   want;

		if (whole != NULL)
			memcpy(fh, whole + pos, (size_t)hdrlen);
		else if (fread(fh, 1, (size_t)hdrlen, f) != (size_t)hdrlen)
			break;

		pos += (size_t)hdrlen;

		if (fh[0] == 0)
			break; /* relleno */

		if (ver == 2)
		{
			memcpy(id, fh, 3);
			fsize = be24(fh + 3);
		}
		else
		{
			memcpy(id, fh, 4);
			fsize = (ver == 4) ? syncsafe32(fh + 4) : be32(fh + 4);
			fflags = (uint16_t)((fh[8] << 8) | fh[9]);

			/* Algunos programas viejos escriben v2.4 con tamaños que no
			 * son "syncsafe". Si con el tamaño syncsafe el siguiente
			 * cuadro no tiene sentido pero con el normal sí, usamos el
			 * normal. */
			if (ver == 4 && be32(fh + 4) != fsize)
			{
				uint32_t alt = be32(fh + 4);
				int      ok_ss = 0, ok_alt = 0;

				if (fsize <= len - pos)
					ok_ss = whole != NULL ?
						id3_next_ok(whole + pos + fsize, len - pos - fsize) :
						id3_next_ok_file(f, fsize, len - pos - fsize);

				if (alt <= len - pos)
					ok_alt = whole != NULL ?
						id3_next_ok(whole + pos + alt, len - pos - alt) :
						id3_next_ok_file(f, alt, len - pos - alt);

				if (!ok_ss && ok_alt)
					fsize = alt;
			}
		}

		if (fsize > len - pos)
			break; /* etiqueta dañada */

		if (!strcmp(id, "TIT2") || !strcmp(id, "TT2"))
			dst = m->title;
		else if (!strcmp(id, "TPE1") || !strcmp(id, "TP1"))
			dst = m->artist;
		else if (!strcmp(id, "TALB") || !strcmp(id, "TAL"))
			dst = m->album;
		else if (!strcmp(id, "TPE2") || !strcmp(id, "TP2"))
			dst = m->album_artist;
		else if (!strcmp(id, "TRCK") || !strcmp(id, "TRK"))
			num = &m->track;
		else if (!strcmp(id, "TPOS") || !strcmp(id, "TPA"))
			num = &m->disc;
		else if (!strcmp(id, "APIC") || !strcmp(id, "PIC"))
			is_pic = 1;

		if (ver == 3)
		{
			if (fflags & 0x00C0) /* comprimido o cifrado */
				dst = NULL, num = NULL, is_pic = 0;
			if (fflags & 0x0020)
				pre += 1; /* identificador de grupo */
		}
		else if (ver == 4)
		{
			if (fflags & 0x000C) /* comprimido o cifrado */
				dst = NULL, num = NULL, is_pic = 0;
			if (fflags & 0x0040)
				pre += 1;
			if (fflags & 0x0001)
				pre += 4; /* indicador de longitud */
			if ((fflags & 0x0002) || (tflags & 0x80))
				f_unsync = 1;
		}

		if (((dst != NULL || num != NULL) && !(flags & META_TAGS)) ||
				(is_pic && !(flags & META_PICTURE)) ||
				(dst != NULL && dst[0] != '\0') || (num != NULL && *num != 0) ||
				(dst == NULL && num == NULL && !is_pic))
		{
			/* No nos interesa: saltar. */
			pos += fsize;
			if (whole == NULL && fseek(f, (long)fsize, SEEK_CUR) != 0)
				break;
			continue;
		}

		want = fsize;
		if (!is_pic && want > TEXT_READ_MAX)
			want = TEXT_READ_MAX;

		if (whole != NULL)
			payload = whole + pos;
		else
		{
			alloc = malloc(want ? want : 1);
			if (alloc == NULL)
				break;

			if (meta_fread(alloc, want, f) != want ||
					(fsize > want && fseek(f, (long)(fsize - want), SEEK_CUR) != 0))
			{
				free(alloc);
				break;
			}

			payload = alloc;
		}

		pos += fsize;

		if (pre < want)
		{
			uint8_t *d = payload + pre;
			size_t   dn = want - pre;

			if (f_unsync)
				dn = id3_unsync(d, dn);

			if (is_pic)
				parse_apic(d, dn, ver, m);
			else if (dn >= 1)
			{
				char tmp[META_STR_MAX];

				id3_text(d + 1, dn - 1, d[0], tmp, sizeof(tmp));

				if (dst != NULL)
					strcpy(dst, tmp);
				else
					*num = parse_int(tmp);
			}
		}

		free(alloc);
	}

out:
	free(whole);
	fseek(f, tag_start + (long)end, SEEK_SET);
	return 0;
}

/* ID3v1 al final del archivo: solo rellena lo que falte. */
static void parse_id3v1(FILE *f, struct meta *m)
{
	uint8_t t[128];

	if (fseek(f, -128, SEEK_END) != 0 || fread(t, 1, 128, f) != 128 ||
			memcmp(t, "TAG", 3) != 0)
		return;

	if (m->title[0] == '\0')
		id3_text(t + 3, 30, 0, m->title, META_STR_MAX);
	if (m->artist[0] == '\0')
		id3_text(t + 33, 30, 0, m->artist, META_STR_MAX);
	if (m->album[0] == '\0')
		id3_text(t + 63, 30, 0, m->album, META_STR_MAX);
	if (m->track == 0 && t[125] == 0 && t[126] != 0)
		m->track = t[126];
}

/* ------------------------------------------------------------------------ */
/* FLAC y Ogg                                                               */
/* ------------------------------------------------------------------------ */

/* El archivo debe estar justo después de "fLaC". */
static int parse_flac(FILE *f, struct meta *m, int flags)
{
	for (int guard = 0; guard < 256; guard++)
	{
		uint8_t  bh[4];
		int      last, type;
		uint32_t len;
		long     start;

		if (fread(bh, 1, 4, f) != 4)
			return -1;

		last = bh[0] & 0x80;
		type = bh[0] & 0x7F;
		len = be24(bh + 1);
		start = ftell(f);

		if (type == 4) /* VORBIS_COMMENT */
		{
			struct file_rd fr = { { file_rd_read, file_rd_skip }, f, len, 0 };
			vorbis_comments(&fr.base, m, flags);
		}
		else if (type == 6 && (flags & META_PICTURE) && len <= PIC_MAX_BYTES + 4096 &&
				(m->pic == NULL || m->pic_type != 3))
		{
			uint8_t *buf = malloc(len ? len : 1);

			if (buf != NULL)
			{
				if (meta_fread(buf, len, f) == len)
					parse_flac_picture(buf, len, m);
				free(buf);
			}
		}

		if (fseek(f, start + (long)len, SEEK_SET) != 0)
			return -1;

		if (last)
			break;
	}

	return 0;
}

static int parse_ogg(FILE *f, struct meta *m, int flags)
{
	struct ogg_rd o;
	uint8_t       id[8];
	int           opus;

	memset(&o, 0, sizeof(o));
	o.base.read = ogg_rd_read;
	o.base.skip = ogg_rd_skip;
	o.f = f;

	/* Paquete 0: encabezado de identificación */
	if (ogg_span(&o) != 0 || o.base.read(&o.base, id, 8) != 0)
		return -1;

	if (memcmp(id, "OpusHead", 8) == 0)
		opus = 1;
	else if (id[0] == 1 && memcmp(id + 1, "vorbis", 6) == 0)
		opus = 0;
	else
		return 0; /* FLAC en Ogg, Speex, etc.: sin etiquetas */

	if (ogg_finish_packet(&o) != 0)
		return -1;

	/* Paquete 1: comentarios */
	if (ogg_span(&o) != 0)
		return -1;

	if (opus)
	{
		if (o.base.read(&o.base, id, 8) != 0 || memcmp(id, "OpusTags", 8) != 0)
			return -1;
	}
	else
	{
		if (o.base.read(&o.base, id, 7) != 0 || id[0] != 3 ||
				memcmp(id + 1, "vorbis", 6) != 0)
			return -1;
	}

	return vorbis_comments(&o.base, m, flags);
}

/* ------------------------------------------------------------------------ */
/* API pública                                                              */
/* ------------------------------------------------------------------------ */

int meta_read(const char *path, struct meta *m, int flags)
{
	FILE   *f;
	uint8_t magic[4];

	memset(m, 0, sizeof(*m));

	f = fopen(path, "rb");
	if (f == NULL)
		return -1;

	/* En la 3DS cada lectura al SD es cara: un búfer más grande ayuda. */
	setvbuf(f, NULL, _IOFBF, 8 * 1024);

	if (fread(magic, 1, 4, f) != 4)
	{
		fclose(f);
		return -1;
	}

	rewind(f);

	if (memcmp(magic, "ID3", 3) == 0)
	{
		uint8_t mm[4];

		parse_id3v2(f, m, flags);

		/* FLAC con ID3 al inicio (raro, pero existe) */
		if (fread(mm, 1, 4, f) == 4 && memcmp(mm, "fLaC", 4) == 0)
			parse_flac(f, m, flags);
		else if ((flags & META_TAGS) &&
				(m->title[0] == '\0' || m->artist[0] == '\0' || m->album[0] == '\0'))
			parse_id3v1(f, m);
	}
	else if (memcmp(magic, "fLaC", 4) == 0)
	{
		fseek(f, 4, SEEK_SET);
		parse_flac(f, m, flags);
	}
	else if (memcmp(magic, "OggS", 4) == 0)
		parse_ogg(f, m, flags);
	else if (flags & META_TAGS)
		parse_id3v1(f, m);

	fclose(f);
	return 0;
}

void meta_free(struct meta *m)
{
	free(m->pic);
	m->pic = NULL;
	m->pic_len = 0;
	m->pic_type = 0;
}
