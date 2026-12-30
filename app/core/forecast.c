/* Observatorium — el pronóstico y el brillo de cielo de seeing-model (ver forecast.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "forecast.h"
#include "gettext.h"
#include "sastime.h"

#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "sas_compat.h"

#define BASE "https://sculptor-astro.net/seeing-model/v1"

static const char *base(void)
{
    const char *e = getenv("OBSERVATORIUM_SEEING_MODEL");
    return e && *e ? e : BASE;
}

void fc_latest_url(char *out, size_t n) { snprintf(out, n, "%s/latest.json", base()); }

void fc_cell(double lat, double lon, int *la, int *lo)
{
    lon = lon >= 180 ? lon - 360 : lon;
    *la = (int)floor(fmin(fmax(lat, -90), 89.999));
    *lo = (int)floor(fmin(lon, 179.999));
}

void fc_tile_url(const char *cycle, double lat, double lon, char *out, size_t n)
{
    int la, lo;
    fc_cell(lat, lon, &la, &lo);
    int la10 = (int)floor(la / 10.0) * 10, lo10 = (int)floor(lo / 10.0) * 10;
    snprintf(out, n, "%s/%s/%c%02d/%c%03d/t_%d_%d.json", base(), cycle, la10 < 0 ? 's' : 'n', abs(la10),
             lo10 < 0 ? 'w' : 'e', abs(lo10), la, lo);
}

double fc_cycle_jd(const char *c)
{
    int y, m, d, h;
    if (!c || strlen(c) != 10 || strspn(c, "0123456789") != 10 || sscanf(c, "%4d%2d%2d%2d", &y, &m, &d, &h) != 4 ||
        m < 1 || m > 12 || d < 1 || d > 31 || h > 23)
        return NAN;
    return sas_jd(y, m, d, h, 0, 0);
}

int fc_cycle_before(const char *cycle, int hours, char out[12])
{
    double jd = fc_cycle_jd(cycle), s;
    int y, m, d, h, mi;
    if (isnan(jd)) return 0;
    sas_cal(jd - hours / 24.0 + 1 / 1440.0, &y, &m, &d, &h, &mi, &s);
    snprintf(out, 12, "%04u%02u%02u%02u", (unsigned)y % 10000, (unsigned)m % 100, (unsigned)d % 100, (unsigned)h % 100);
    return 1;
}

int fc_latest_cycle(const char *path, char out[12])
{
    JVal *v = json_load(path);
    const char *c = v ? json_str(json_get(v, "ciclo"), "") : "";
    int ok = !isnan(fc_cycle_jd(c));
    if (ok) snprintf(out, 12, "%s", c);
    if (v) json_free(v);
    return ok;
}

static int newest(const void *a, const void *b) { return strcmp(b, a); }

int fc_latest_cycles(const char *path, char out[][12], int max)
{
    JVal *v = json_load(path);
    const char *c = v ? json_str(json_get(v, "ciclo"), "") : "";
    const JVal *l = json_get(v, "ciclos");
    int n = 0;
    if (max > 0 && !isnan(fc_cycle_jd(c))) {
        snprintf(out[n++], 12, "%s", c);
        for (int i = 0; json_is(l, J_ARR) && i < json_len(l) && n < max; i++) {
            const char *o = json_str(json_at(l, i), "");
            int dup = isnan(fc_cycle_jd(o)) || strcmp(o, c) >= 0;       /* solo los anteriores al que encabeza */
            for (int k = 1; k < n && !dup; k++) dup = !strcmp(out[k], o);
            if (!dup) snprintf(out[n++], 12, "%s", o);
        }
        if (n > 2) qsort(out + 1, (size_t)n - 1, 12, newest);
    }
    if (v) json_free(v);
    return n;
}

/* ------------------------------------------------------------------ las horas */
static double num(const JVal *v, const char *key, int i)
{
    const JVal *a = json_get(v, key), *x = json_is(a, J_ARR) && i < json_len(a) ? json_at(a, i) : NULL;
    return json_is(x, J_NUM) ? x->num : NAN;
}

static int inum(const JVal *v, const char *key, int i)
{
    double x = num(v, key, i);
    return isnan(x) ? -1 : (int)floor(x + 0.5);
}

static const char *text(const JVal *v, const char *key, int i)
{
    const JVal *a = json_get(v, key), *x = json_is(a, J_ARR) && i < json_len(a) ? json_at(a, i) : NULL;
    if (json_is(x, J_BOOL)) return x->num ? "true" : "false";
    return json_str(x, "");
}

static int read_hours(const JVal *steps, const JVal *v, Forecast *f)
{
    int n = json_is(steps, J_ARR) ? json_len(steps) : 0;
    f->nhours = 0;
    for (int i = 0; i < n && f->nhours < FC_MAX_HOURS; i++) {
        FcHour *h = &f->h[f->nhours];
        h->jd = f->cycle_jd + json_num(json_at(steps, i), 0) / 24.0;
        h->night = num(v, "dia", i) == 0;
        /* formato 2: cada método aparte */
        h->vt = num(v, "seeing_vt_libre", i);
        h->vt_sd = num(v, "seeing_vt_libre_sigma", i);
        h->hm = num(v, "seeing_hmnsp99_libre", i);
        h->hm_sd = num(v, "seeing_hmnsp99_libre_sigma", i);
        h->gmo = num(v, "seeing_suelo_mo", i);
        h->gaxp = num(v, "seeing_suelo_axp", i);
        h->tmo = num(v, "seeing_total_mo", i);
        h->taxp = num(v, "seeing_total_axp", i);
        h->clouds_sd = num(v, "nubes_total_sigma", i);
        h->temp_sd = num(v, "temp2m_sigma", i);
        h->wind_sd = num(v, "viento10_sigma", i);
        h->jet_sd = num(v, "jet_sigma", i);
        h->water = num(v, "agua_precipitable", i);
        /* formato 1: los campos del servicio anterior, en los pronósticos guardados de entonces */
        h->seeing = num(v, "seeing", i);
        h->see_lo = num(v, "seeing_barra_baja", i);
        h->see_hi = num(v, "seeing_barra_alta", i);
        h->bar_cal = !strcmp(text(v, "seeing_barra_calibrada", i), "true");
        h->transp = num(v, "transp", i);
        int cat = inum(v, "transp_cat", i);
        h->transp_cat = cat >= 1 && cat <= 8 ? cat : 0;
        h->clear = num(v, "despejado_prob", i);
        h->clear_cal = !strcmp(text(v, "calibrada", i), "true");
        h->rain_prob = num(v, "lluvia_prob", i);
        h->cape = num(v, "cape", i);
        snprintf(h->agree, sizeof h->agree, "%.7s", text(v, "acuerdo", i));
        /* los dos */
        h->low = inum(v, "nubes_baja", i);
        h->mid = inum(v, "nubes_media", i);
        h->high = inum(v, "nubes_alta", i);
        h->total = inum(v, "nubes_total", i);
        h->temp = num(v, "temp2m", i);
        if (h->temp > 150) h->temp -= 273.15;      /* el formato 1 la daba en K; el 2, en °C */
        h->rh = num(v, "hr2m", i);
        h->dew_gap = num(v, "rocio_dif", i);
        h->wind = num(v, "viento10", i);
        h->wind_dir = num(v, "viento10_dir", i);
        h->gust = num(v, "rafagas10", i);
        if (isnan(h->gust)) h->gust = num(v, "rafaga", i);
        h->jet = num(v, "jet", i);
        h->rain = num(v, "lluvia", i);
        h->pressure = num(v, "presion", i);
        h->li = f->format >= 2 ? NAN : num(v, "lftx4", i);
        if (isnan(h->li)) h->li = num(v, "lftx", i);
        /* En el formato 2 cada paso de «horas» figura, aunque sus valores sean null (sin dato): se guarda igual. */
        if (f->format >= 2 || !isnan(h->seeing) || h->total >= 0 || !isnan(h->clear)) f->nhours++;
    }
    return f->nhours > 0;
}

/* ------------------------------------------------------------------ el nodo */
static double distance_km(double la1, double lo1, double la2, double lo2)
{
    double dx = remainder(lo2 - lo1, 360.0) * cos((la1 + la2) / 2 * M_PI / 180) * 111.195, dy = (la2 - la1) * 111.195;
    return hypot(dx, dy);
}

typedef struct { double lat, lon, km, elev; int sea; const JVal *v; } Node;

/* La regla del contrato (docs/MOSAICOS.md), la misma de la consulta por lugar del sitio: el nodo más cercano con
 * tierra ≥ 0,5 y, si el grado no tiene ninguno, el más cercano. Así el mismo lugar da los mismos números en la app,
 * en Observatory y en la página. */
static int choose_node(const JVal *tile, double lat, double lon, Node *best)
{
    const JVal *pts = json_get(tile, "puntos");
    if (!json_is(pts, J_OBJ)) return 0;
    double bl = INFINITY, ba = INFINITY;
    Node land, any;
    memset(&land, 0, sizeof land);
    memset(&any, 0, sizeof any);
    for (int i = 0; i < pts->n; i++) {
        double la, lo;
        if (sscanf(pts->keys[i], "%lf,%lf", &la, &lo) != 2 || !json_is(pts->items[i], J_OBJ)) continue;
        const JVal *v = pts->items[i];
        Node n = { la, lo, distance_km(lat, lon, la, lo),
                   json_num(json_get(v, "altura"), json_num(json_get(v, "orografia"), json_num(json_get(v, "orografia_m"), NAN))), 0, v };
        n.sea = !(json_num(json_get(v, "tierra"), 1) >= 0.5);
        if (!n.sea && n.km < bl) { bl = n.km; land = n; }
        if (n.km < ba) { ba = n.km; any = n; }
    }
    if (land.v) { *best = land; return 1; }
    if (any.v) { *best = any; return 1; }
    return 0;
}

int fc_gfs_only(const Forecast *f, const char *field)
{
    size_t n = strlen(field);
    for (const char *c = f->gfs; (c = strstr(c, field)); c += n)
        if ((c == f->gfs || c[-1] == ',') && (c[n] == ',' || !c[n])) return 1;
    return 0;
}

int fc_li_class(double li) { return isnan(li) || li >= 0 ? 0 : li > -3 ? 1 : 2; }

/* Una lista de textos de JSON, unida con sep. */
static void join_strings(const JVal *a, const char *sep, char *out, size_t n)
{
    out[0] = 0;
    size_t k = 0;
    for (int i = 0; json_is(a, J_ARR) && i < json_len(a); i++) {
        const char *t = json_str(json_at(a, i), "");
        if (!*t) continue;
        int w = snprintf(out + k, k < n ? n - k : 0, "%s%s", k ? sep : "", t);
        if (w < 0 || k + (size_t)w >= n) break;
        k += (size_t)w;
    }
}

/* La cabecera del formato 2: formato, modelos, corridas, del_gfs y créditos. Sin «formato»: el servicio anterior. */
static void read_head(const JVal *v, Forecast *f)
{
    /* una versión anterior guardaba el formato 2 sin decirlo: se lo reconoce por sus campos */
    f->format = (int)json_num(json_get(v, "formato"), json_get(json_get(v, "valores"), "seeing_vt_libre") ? 2 : 1);
    join_strings(json_get(v, "modelos"), ",", f->models, sizeof f->models);
    join_strings(json_get(v, "del_gfs"), ",", f->gfs, sizeof f->gfs);
    snprintf(f->credits, sizeof f->credits, "%s", json_str(json_get(v, "creditos"), ""));
    const JVal *r = json_get(v, "corridas");
    size_t k = 0;
    f->runs[0] = 0;
    for (int i = 0; json_is(r, J_OBJ) && i < r->n; i++) {
        char list[96];
        join_strings(r->items[i], ", ", list, sizeof list);
        int w = snprintf(f->runs + k, sizeof f->runs - k, "%s%s %s", k ? " · " : "", r->keys[i], list);
        if (w < 0 || k + (size_t)w >= sizeof f->runs) break;
        k += (size_t)w;
    }
}

/* ------------------------------------------------------------------ el brillo */
static double grid_value(const JVal *a, int k) { const JVal *x = json_at(a, k); return json_is(x, J_NUM) ? x->num : NAN; }

/* La grilla del brillo: la de centésimas si viene (la que pide el contrato para la clase de Bortle) y si no, la de décimas. */
static const JVal *sky_cells(const JVal *b, int count, double *scale)
{
    const JVal *c = json_get(b, "brillo_centesimas"), *d = json_get(b, "brillo");
    if (json_is(c, J_ARR) && json_len(c) >= count) { *scale = 100; return c; }
    *scale = 10;
    return json_is(d, J_ARR) && json_len(d) >= count ? d : NULL;
}

static void read_sky(const JVal *tile, double lat, double lon, FcSky *s)
{
    const JVal *b = json_get(tile, "cielo"), *g, *t = json_get(b, "tendencia");
    double scale;
    s->mag = s->trend = NAN;
    s->year = (int)json_num(json_get(b, "anio"), 0);
    s->provisional = json_bool(json_get(json_get(tile, "brillo_de_cielo"), "provisional"), 1);
    int rows = (int)json_num(json_get(b, "filas"), 0), cols = (int)json_num(json_get(b, "columnas"), 0);
    double deg = json_num(json_get(b, "grados"), 1), la = json_num(json_get(b, "lat"), NAN), lo = json_num(json_get(b, "lon"), NAN);
    if (rows < 1 || cols < 1 || rows > 2000 || cols > 2000 || isnan(la) || isnan(lo) || !(g = sky_cells(b, rows * cols, &scale))) return;
    double fy = (la + deg - lat) / deg, fx = (lon - lo) / deg;
    if (fy < 0 || fy >= 1 || fx < 0 || fx >= 1) return;
    double raw = grid_value(g, (int)(fy * rows) * cols + (int)(fx * cols));
    if (!(raw > 0)) return;
    s->mag = raw / scale;
    int tr = (int)json_num(json_get(b, "filas_tendencia"), 0), tc = (int)json_num(json_get(b, "columnas_tendencia"), 0);
    if (tr > 0 && tc > 0 && json_is(t, J_ARR) && json_len(t) >= tr * tc)
        s->trend = grid_value(t, (int)(fy * tr) * tc + (int)(fx * tc)) / json_num(json_get(b, "escala_tendencia"), 100);
}

int fc_sky_grid(const JVal *tile, SkyGrid *g)
{
    const JVal *b = json_get(tile, "cielo"), *a;
    double scale;
    memset(g, 0, sizeof *g);
    g->rows = (int)json_num(json_get(b, "filas"), 0);
    g->cols = (int)json_num(json_get(b, "columnas"), 0);
    g->deg = json_num(json_get(b, "grados"), 1);
    g->lat = json_num(json_get(b, "lat"), NAN);
    g->lon = json_num(json_get(b, "lon"), NAN);
    if (g->rows < 1 || g->cols < 1 || g->rows > 2000 || g->cols > 2000 || isnan(g->lat) || isnan(g->lon) ||
        !(a = sky_cells(b, g->rows * g->cols, &scale)))
        return 0;
    g->mag = malloc(sizeof(float) * (size_t)g->rows * (size_t)g->cols);
    if (!g->mag) return 0;
    for (int k = 0; k < g->rows * g->cols; k++) {
        double raw = grid_value(a, k);
        g->mag[k] = raw > 0 ? (float)(raw / scale) : NAN;
    }
    return 1;
}

void fc_sky_grid_free(SkyGrid *g) { free(g->mag); memset(g, 0, sizeof *g); }

static const struct { double from; const char *cls, *name; } BORTLE[] = {
    { 21.90, "1", N_("cielo oscuro excelente") }, { 21.50, "2", N_("cielo oscuro típico") },
    { 21.30, "3", N_("cielo rural") }, { 20.80, "4", N_("transición rural/suburbana") },
    { 20.10, "4.5", N_("suburbano/transición") }, { 19.10, "5", N_("cielo suburbano") },
    { 18.00, "6–7", N_("suburbano brillante / transición urbana") }, { -99, "8–9", N_("cielo urbano") } };

int fc_bortle(double mag)
{
    int i = 0;
    while (i < 7 && !(mag > BORTLE[i].from - 1e-4)) i++;      /* 21,3 guardado en float es apenas menos que 21,3 */
    return i;
}

int fc_mag_digits(double mag) { return fabs(mag * 10 - floor(mag * 10 + 0.5)) < 1e-3 ? 1 : 2; }
double fc_bortle_from(int i) { return i < 0 || i > 6 ? NAN : BORTLE[i].from; }
const char *fc_bortle_class(int i) { return BORTLE[i < 0 ? 0 : i > 7 ? 7 : i].cls; }
const char *fc_bortle_name(int i) { return BORTLE[i < 0 ? 0 : i > 7 ? 7 : i].name; }

const char *fc_transp_name(int cat)
{
    static const char *const N[] = { "—", N_("excelente"), N_("muy buena"), N_("buena"), N_("bastante buena"), N_("regular"),
                                     N_("floja"), N_("mala"), N_("muy mala") };
    return N[cat >= 1 && cat <= 8 ? cat : 0];
}

/* ------------------------------------------------------------------ el mosaico */
int fc_from_tile(const JVal *tile, double lat, double lon, double elev, Forecast *f)
{
    memset(f, 0, sizeof *f);
    const char *c = json_str(json_get(tile, "ciclo"), "");
    f->cycle_jd = fc_cycle_jd(c);
    Node n;
    (void)elev;
    if (isnan(f->cycle_jd) || !choose_node(tile, lat, lon, &n)) return 0;
    snprintf(f->cycle, sizeof f->cycle, "%s", c);
    read_head(tile, f);
    f->node_lat = n.lat; f->node_lon = n.lon; f->node_km = n.km; f->node_elev = n.elev; f->sea = n.sea;
    read_sky(tile, lat, lon, &f->sky);
    return read_hours(json_get(tile, "horas"), n.v, f);
}

static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

/* stat 0: la mediana; 1: la media. NAN sin datos. */
static double summary(double *v, int n, int mean)
{
    int k = 0;
    double s = 0;
    for (int i = 0; i < n; i++) if (!isnan(v[i])) { s += v[i]; v[k++] = v[i]; }
    if (!k) return NAN;
    if (mean) return s / k;
    qsort(v, (size_t)k, sizeof *v, cmp);
    return k % 2 ? v[k / 2] : (v[k / 2 - 1] + v[k / 2]) / 2;
}

int fc_nights(const Forecast *f, FcNight *out, int max)
{
    int nn = 0;
    for (int i = 0; i < f->nhours && nn < max; i++) {
        if (!f->h[i].night) continue;
        FcNight *n = &out[nn++];
        memset(n, 0, sizeof *n);
        n->first = i;
        n->format = f->format;
        while (i + 1 < f->nhours && f->h[i + 1].night) i++;
        n->last = i;
        enum { SEE, LO, HI, TR, CAT, CL, CLEAR, VT, HM, GMO, GAXP, TMO, TAXP, VTSD, HMSD, CLSD, WATER, NV };
        double v[NV][FC_MAX_HOURS];
        int k = n->last - n->first + 1;
        n->li = n->cape = NAN;
        for (int j = 0; j < k; j++) {
            const FcHour *h = &f->h[n->first + j];
            v[SEE][j] = h->seeing; v[LO][j] = h->see_lo; v[HI][j] = h->see_hi; v[TR][j] = h->transp;
            v[CAT][j] = h->transp_cat ? h->transp_cat : NAN; v[CL][j] = h->total >= 0 ? h->total : NAN; v[CLEAR][j] = h->clear;
            v[VT][j] = h->vt; v[HM][j] = h->hm; v[GMO][j] = h->gmo; v[GAXP][j] = h->gaxp; v[TMO][j] = h->tmo; v[TAXP][j] = h->taxp;
            v[VTSD][j] = h->vt_sd; v[HMSD][j] = h->hm_sd; v[CLSD][j] = h->clouds_sd; v[WATER][j] = h->water;
            n->bar_cal |= h->bar_cal;
            n->single |= !strcmp(h->agree, "solo");
            if (!isnan(h->li) && !(h->li >= n->li)) n->li = h->li;
            if (!isnan(h->cape) && !(h->cape <= n->cape)) n->cape = h->cape;
        }
        n->seeing = summary(v[SEE], k, 0); n->see_lo = summary(v[LO], k, 0); n->see_hi = summary(v[HI], k, 0);
        n->transp = summary(v[TR], k, 1);
        double cat = summary(v[CAT], k, 0);
        n->transp_cat = isnan(cat) ? 0 : (int)floor(cat + 0.5);
        n->clouds = summary(v[CL], k, 1);
        n->clear = summary(v[CLEAR], k, 1);
        n->vt = summary(v[VT], k, 0); n->hm = summary(v[HM], k, 0);
        n->gmo = summary(v[GMO], k, 0); n->gaxp = summary(v[GAXP], k, 0);
        n->tmo = summary(v[TMO], k, 0); n->taxp = summary(v[TAXP], k, 0);
        n->vt_sd = summary(v[VTSD], k, 0); n->hm_sd = summary(v[HMSD], k, 0);
        n->clouds_sd = summary(v[CLSD], k, 1); n->water = summary(v[WATER], k, 1);
        if (f->format >= 2) n->unstable = fc_li_class(n->li);
        else n->unstable = n->li <= -6 || n->cape >= 2500 ? 2 : n->li <= -2 || n->cape >= 1000 ? 1 : 0;
    }
    return nn;
}

int fc_tonight(const Forecast *f, const FcNight *n, int nn, double jd)
{
    for (int i = 0; i < nn; i++)
        if (f->h[n[i].last].jd + 1 / 24.0 >= jd) return i;
    return -1;
}

/* ------------------------------------------------------------------ el archivo */
static void put_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        if (*c == '"' || *c == '\\') fprintf(f, "\\%c", *c);
        else if (*c < 0x20) fprintf(f, "\\u%04x", *c);
        else fputc(*c, f);
    }
    fputc('"', f);
}

static void put_val(FILE *f, const JVal *v)
{
    if (!v || v->type == J_NULL) fputs("null", f);
    else if (v->type == J_BOOL) fputs(v->num ? "true" : "false", f);
    else if (v->type == J_NUM) fprintf(f, "%.10g", v->num);
    else if (v->type == J_STR) put_str(f, v->str ? v->str : "");
    else {
        int obj = v->type == J_OBJ;
        fputc(obj ? '{' : '[', f);
        for (int i = 0; i < v->n; i++) {
            if (i) fputc(',', f);
            if (obj) { put_str(f, v->keys[i]); fputc(':', f); }
            put_val(f, v->items[i]);
        }
        fputc(obj ? '}' : ']', f);
    }
}

/* El id del lugar viene del perfil, quizá escrito por otra app: en una ruta van solo letras, números, - y _. */
static void place_dir(const char *dir, const SasSite *s, char *out, size_t n)
{
    char id[48];
    int k = 0;
    for (const char *c = s->id; *c && k < (int)sizeof id - 1; c++)
        id[k++] = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' ? *c : '_';
    id[k] = 0;
    snprintf(out, n, "%s/pronosticos/%s", dir, k ? id : "_");
}

static void archive_path(const char *dir, const SasSite *s, const char *cycle, char *out, size_t n)
{
    char d[1100];
    place_dir(dir, s, d, sizeof d);
    snprintf(out, n, "%s/%.6s/%s.json", d, cycle, cycle);
}

static int mkdirs_for(const char *path)
{
    char d[1300];
    snprintf(d, sizeof d, "%s", path);
    for (char *c = d + 1; *c; c++)
        if (SAS_IS_SEP(*c)) {
            char was = *c;
            *c = 0;
            if (mkdir(d, 0755) && errno != EEXIST && errno != EACCES) return 0;
            *c = was;
        }
    return 1;
}

int fc_archived(const char *dir, const SasSite *s, const char *cycle)
{
    char p[1300];
    archive_path(dir, s, cycle, p, sizeof p);
    if (access(p, R_OK)) return 0;
    JVal *v = json_load(p);
    int whole = v && (json_get(v, "formato") || !json_get(json_get(v, "valores"), "seeing_vt_libre"));
    if (v) json_free(v);
    return whole;
}

int fc_archive(const char *dir, const SasSite *s, const JVal *tile)
{
    Forecast *fc = malloc(sizeof *fc);
    Node n;
    if (!fc || !fc_from_tile(tile, s->lat, s->lon, s->height, fc) || !choose_node(tile, s->lat, s->lon, &n)) {
        free(fc);
        return 0;
    }
    char p[1300], tmp[1320];
    archive_path(dir, s, fc->cycle, p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = mkdirs_for(p) ? fopen(tmp, "w") : NULL;
    if (!f) { free(fc); return 0; }
    fprintf(f, "{\"format\":\"%s\",\"version\":1,\"ciclo\":\"%s\",\n\"lugar\":{\"id\":", FC_FORMAT, fc->cycle);
    put_str(f, s->id);
    fputs(",\"nombre\":", f);
    put_str(f, s->name);
    fprintf(f, ",\"lat\":%.10g,\"lon\":%.10g,\"altura_m\":%.10g},\n\"nodo\":{\"lat\":%.10g,\"lon\":%.10g,\"km\":%.1f,\"mar\":%s",
            s->lat, s->lon, s->height, n.lat, n.lon, n.km, n.sea ? "true" : "false");
    if (!isnan(n.elev)) fprintf(f, ",\"orografia_m\":%.10g", n.elev);
    fputs("}", f);
    static const char *const HEAD[] = { "formato", "modelos", "corridas", "del_gfs", "version_metodo", "metodo", "modelo",
                                        "capa_suelo", "lambda_nm", "cenit", "creditos", "procedencia", "horas" };
    for (size_t i = 0; i < sizeof HEAD / sizeof *HEAD; i++) {
        const JVal *v = json_get(tile, HEAD[i]);
        if (v) { fprintf(f, ",\n\"%s\":", HEAD[i]); put_val(f, v); }
    }
    fputs(",\n\"valores\":", f);
    put_val(f, n.v);
    if (!isnan(fc->sky.mag)) {
        fprintf(f, ",\n\"cielo\":{\"mag\":%.10g,\"anio\":%d,\"provisional\":%s", fc->sky.mag, fc->sky.year,
                fc->sky.provisional ? "true" : "false");
        if (!isnan(fc->sky.trend)) fprintf(f, ",\"tendencia\":%.10g", fc->sky.trend);
        fputs("}", f);
    }
    fputs("}\n", f);
    free(fc);
    int ok = !ferror(f);
    if (fclose(f)) ok = 0;
    if (!ok || rename(tmp, p)) { unlink(tmp); return 0; }
    return 1;
}

int fc_load(const char *path, Forecast *f)
{
    memset(f, 0, sizeof *f);
    JVal *v = json_load(path);
    if (!v) return 0;
    const char *c = json_str(json_get(v, "ciclo"), "");
    const JVal *n = json_get(v, "nodo"), *s = json_get(v, "cielo");
    f->cycle_jd = fc_cycle_jd(c);
    int ok = !strcmp(json_str(json_get(v, "format"), ""), FC_FORMAT) && !isnan(f->cycle_jd);
    snprintf(f->cycle, sizeof f->cycle, "%.11s", c);
    f->node_lat = json_num(json_get(n, "lat"), NAN);
    f->node_lon = json_num(json_get(n, "lon"), NAN);
    f->node_km = json_num(json_get(n, "km"), NAN);
    f->node_elev = json_num(json_get(n, "orografia_m"), NAN);
    f->sea = json_bool(json_get(n, "mar"), 0);
    f->sky.mag = json_num(json_get(s, "mag"), NAN);
    f->sky.trend = json_num(json_get(s, "tendencia"), NAN);
    f->sky.year = (int)json_num(json_get(s, "anio"), 0);
    f->sky.provisional = json_bool(json_get(s, "provisional"), 1);
    read_head(v, f);
    ok = ok && read_hours(json_get(v, "horas"), json_get(v, "valores"), f);
    json_free(v);
    return ok;
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int fc_archive_list(const char *dir, const SasSite *s, char ***paths)
{
    char d[1100], m[1200];
    int n = 0, cap = 0;
    *paths = NULL;
    place_dir(dir, s, d, sizeof d);
    DIR *a = opendir(d);
    if (!a) return 0;
    for (struct dirent *e; (e = readdir(a));) {
        if (strlen(e->d_name) != 6 || strspn(e->d_name, "0123456789") != 6) continue;
        snprintf(m, sizeof m, "%s/%.6s", d, e->d_name);
        DIR *b = opendir(m);
        if (!b) continue;
        for (struct dirent *g; (g = readdir(b));) {
            if (strlen(g->d_name) != 15 || strspn(g->d_name, "0123456789") != 10 || strcmp(g->d_name + 10, ".json")) continue;
            if (n == cap) {
                char **r = realloc(*paths, sizeof *r * (size_t)(cap = cap ? cap * 2 : 32));
                if (!r) break;
                *paths = r;
            }
            size_t len = strlen(m) + 20;
            char *p = malloc(len);
            if (!p) break;
            snprintf(p, len, "%s/%.15s", m, g->d_name);
            (*paths)[n++] = p;
        }
        closedir(b);
    }
    closedir(a);
    if (n) qsort(*paths, (size_t)n, sizeof **paths, by_name);
    return n;
}

int fc_load_last(const char *dir, const SasSite *s, Forecast *f)
{
    char **p;
    int n = fc_archive_list(dir, s, &p), ok = 0;
    for (int i = n - 1; i >= 0; i--) {
        if (!ok) ok = fc_load(p[i], f);
        free(p[i]);
    }
    free(p);
    return ok;
}
