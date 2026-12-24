/* Observatorium — ZIP (ver zip.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>
#include "sas_compat.h"

#define BUF 65536
#define MAX_FILE 0x7fffffffUL                   /* 2 GB por archivo: más es un ZIP armado con mala intención */

static unsigned u16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned long u32(const unsigned char *p) { return u16(p) | (unsigned long)u16(p + 2) << 16; }
static void p16(unsigned char *p, unsigned v) { p[0] = v & 255; p[1] = v >> 8 & 255; }
static void p32(unsigned char *p, unsigned long v) { p16(p, v & 0xffff); p16(p + 2, v >> 16 & 0xffff); }

/* ------------------------------------------------------------------ leer */
static int extract(FILE *f, const unsigned char *c, const char *to)
{
    unsigned method = u16(c + 10);
    unsigned long crc = u32(c + 16), csize = u32(c + 20), usize = u32(c + 24), off = u32(c + 42), got = 0, sum = crc32(0, NULL, 0);
    unsigned char h[30], *in = malloc(BUF), *out = malloc(BUF);
    FILE *o = NULL;
    z_stream s;
    int ok = 0, open = 0, end = 0;
    memset(&s, 0, sizeof s);
    if (!in || !out || usize > MAX_FILE || (method != 0 && method != 8)) goto done;
    if (fseeko(f, (off_t)off, SEEK_SET) || fread(h, 1, 30, f) != 30 || u32(h) != 0x04034b50UL) goto done;
    if (fseeko(f, (off_t)(u16(h + 26) + u16(h + 28)), SEEK_CUR)) goto done;
    if (method == 8 && !(open = inflateInit2(&s, -MAX_WBITS) == Z_OK)) goto done;
    if (!(o = fopen(to, "wb"))) goto done;
    while (!end) {
        size_t want = csize < BUF ? csize : BUF, r = want ? fread(in, 1, want, f) : 0;
        if (r != want) goto done;
        csize -= r;
        if (!method) {
            got += r;
            sum = crc32(sum, in, (uInt)r);
            if (r && fwrite(in, 1, r, o) != r) goto done;
            end = !csize;
            continue;
        }
        s.next_in = in;
        s.avail_in = (uInt)r;
        do {
            s.next_out = out;
            s.avail_out = BUF;
            int z = inflate(&s, Z_NO_FLUSH);
            size_t n = BUF - s.avail_out;
            if (z != Z_OK && z != Z_STREAM_END && z != Z_BUF_ERROR) goto done;
            got += n;
            if (got > usize || (n && fwrite(out, 1, n, o) != n)) goto done;
            sum = crc32(sum, out, (uInt)n);
            end = z == Z_STREAM_END;
        } while (!end && !s.avail_out);
        if (!end && !csize) goto done;          /* se acabó antes de tiempo */
    }
    ok = got == usize && sum == crc;
done:
    if (open) inflateEnd(&s);
    if (o && fclose(o)) ok = 0;
    if (o && !ok) remove(to);
    free(in);
    free(out);
    return ok;
}

int zip_extract(const char *path, ZipWhere where, void *data)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int count = -1;
    unsigned char *tail = NULL, *cd = NULL;
    /* el final del directorio central, en los últimos 64 KB */
    if (fseeko(f, 0, SEEK_END)) goto done;
    off_t size = ftello(f);
    size_t nt = size < 65557 ? (size_t)size : 65557;
    if (nt < 22 || !(tail = malloc(nt)) || fseeko(f, size - (off_t)nt, SEEK_SET) || fread(tail, 1, nt, f) != nt) goto done;
    long e = (long)nt - 22;
    while (e >= 0 && u32(tail + e) != 0x06054b50UL) e--;
    if (e < 0) goto done;
    unsigned entries = u16(tail + e + 10);
    unsigned long ncd = u32(tail + e + 12), at = u32(tail + e + 16);
    if ((off_t)at + (off_t)ncd > size || !(cd = malloc(ncd + 1)) || fseeko(f, (off_t)at, SEEK_SET) || fread(cd, 1, ncd, f) != ncd) goto done;
    count = 0;
    unsigned long p = 0;
    for (unsigned k = 0; k < entries; k++) {
        const unsigned char *c = cd + p;
        if (p + 46 > ncd || u32(c) != 0x02014b50UL || p + 46 + u16(c + 28) > ncd) { count = -1; break; }
        unsigned nlen = u16(c + 28);
        char name[512], to[1400];
        if (nlen && nlen < sizeof name && c[46 + nlen - 1] != '/') {
            memcpy(name, c + 46, nlen);
            name[nlen] = 0;
            if (strlen(name) == nlen && where(name, to, sizeof to, data)) {
                if (!extract(f, c, to)) { count = -1; break; }
                count++;
            }
        }
        p += 46 + nlen + u16(c + 30) + u16(c + 32);
    }
done:
    free(tail);
    free(cd);
    fclose(f);
    return count;
}

/* ------------------------------------------------------------------ escribir */
struct ZipW {
    FILE *f;
    char path[1100], tmp[1110];
    unsigned char *cd;
    size_t ncd;
    unsigned n;
    int bad;
};

ZipW *zipw_open(const char *path)
{
    ZipW *z = calloc(1, sizeof *z);
    if (!z) return NULL;
    snprintf(z->path, sizeof z->path, "%s", path);
    snprintf(z->tmp, sizeof z->tmp, "%s.tmp", path);
    if (!(z->f = fopen(z->tmp, "wb+"))) { free(z); return NULL; }
    return z;
}

/* De la memoria o de un archivo: uno de los dos. El encabezado se completa al final, cuando se saben los tamaños. */
static int add(ZipW *z, const char *name, const unsigned char *p, size_t n, FILE *in)
{
    if (z->bad || z->n >= 65535) return !(z->bad = 1);
    off_t at = ftello(z->f);
    size_t nlen = strlen(name);
    unsigned char h[30] = { 0 }, *ib = malloc(BUF), *ob = malloc(BUF);
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    p32(h, 0x04034b50UL);
    p16(h + 4, 20);
    p16(h + 6, 0x0800);                         /* los nombres, en UTF-8 */
    p16(h + 8, 8);
    p16(h + 10, (unsigned)(t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec / 2));
    p16(h + 12, (unsigned)((t.tm_year < 80 ? 0 : t.tm_year - 80) << 9 | (t.tm_mon + 1) << 5 | t.tm_mday));
    p16(h + 26, (unsigned)nlen);
    z_stream s;
    memset(&s, 0, sizeof s);
    unsigned long crc = crc32(0, NULL, 0);
    unsigned long long total = 0, packed = 0;
    int open = 0, last = 0;
    z->bad = 1;                                 /* hasta que se demuestre lo contrario */
    if (!ib || !ob || fwrite(h, 1, 30, z->f) != 30 || fwrite(name, 1, nlen, z->f) != nlen) goto done;
    if (!(open = deflateInit2(&s, 6, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK)) goto done;
    while (!last) {
        size_t r;
        if (in) {
            r = fread(ib, 1, BUF, in);
            if (ferror(in)) goto done;
            last = r < BUF;
        } else {
            r = n < BUF ? n : BUF;
            if (r) memcpy(ib, p, r);
            p += r;
            n -= r;
            last = !n;
        }
        total += r;
        crc = crc32(crc, ib, (uInt)r);
        s.next_in = ib;
        s.avail_in = (uInt)r;
        do {
            s.next_out = ob;
            s.avail_out = BUF;
            deflate(&s, last ? Z_FINISH : Z_NO_FLUSH);
            size_t w = BUF - s.avail_out;
            packed += w;
            if (w && fwrite(ob, 1, w, z->f) != w) goto done;
        } while (!s.avail_out);
    }
    if (total > MAX_FILE || (unsigned long long)at + packed > 0xfffffff0ULL) goto done;
    p32(h + 14, crc);
    p32(h + 18, (unsigned long)packed);
    p32(h + 22, (unsigned long)total);
    if (fseeko(z->f, at, SEEK_SET) || fwrite(h, 1, 30, z->f) != 30 || fseeko(z->f, 0, SEEK_END)) goto done;
    unsigned char *cd = realloc(z->cd, z->ncd + 46 + nlen);
    if (!cd) goto done;
    z->cd = cd;
    cd += z->ncd;
    memset(cd, 0, 46);
    p32(cd, 0x02014b50UL);
    p16(cd + 4, 20);
    memcpy(cd + 6, h + 4, 26);                  /* versión, marcas, método, fecha, CRC, tamaños y largo del nombre */
    p32(cd + 42, (unsigned long)at);
    memcpy(cd + 46, name, nlen);
    z->ncd += 46 + nlen;
    z->n++;
    z->bad = 0;
done:
    if (open) deflateEnd(&s);
    free(ib);
    free(ob);
    return !z->bad;
}

int zipw_mem(ZipW *z, const char *name, const void *p, size_t n) { return add(z, name, p, n, NULL); }

int zipw_file(ZipW *z, const char *name, const char *path)
{
    FILE *in = fopen(path, "rb");
    if (!in) return !(z->bad = 1);
    int ok = add(z, name, NULL, 0, in);
    fclose(in);
    return ok;
}

int zipw_close(ZipW *z)
{
    unsigned char e[22] = { 0 };
    off_t at = ftello(z->f);
    p32(e, 0x06054b50UL);
    p16(e + 8, z->n);
    p16(e + 10, z->n);
    p32(e + 12, (unsigned long)z->ncd);
    p32(e + 16, (unsigned long)at);
    int ok = !z->bad && (!z->ncd || fwrite(z->cd, 1, z->ncd, z->f) == z->ncd) && fwrite(e, 1, 22, z->f) == 22;
    if (fclose(z->f)) ok = 0;
    if (ok && rename(z->tmp, z->path)) ok = 0;
    if (!ok) remove(z->tmp);
    free(z->cd);
    free(z);
    return ok;
}
