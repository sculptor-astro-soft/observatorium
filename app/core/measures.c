/* Observatorium — las medidas de seeing (ver measures.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "measures.h"
#include "json.h"
#include "sastime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "sas_compat.h"

static const char *const FIELD[MS_NVAL] = { "seeing_vt_libre", "seeing_hmnsp99_libre", "seeing_suelo_mo", "seeing_suelo_axp",
                                            "seeing_total_mo", "seeing_total_axp" };

/* ------------------------------------------------------------------ el archivo */
static double num(const JVal *o, const char *key) { return json_num(json_get(o, key), NAN); }
#define COPY(d, o, key) snprintf(d, sizeof d, "%s", json_str(json_get(o, key), ""))

static int find(const MeasureList *l, const char *id)
{
    for (int i = 0; i < l->n; i++) if (!strcmp(l->m[i].id, id)) return i;
    return -1;
}

static void read_forecast(const JVal *p, Measure *m)
{
    const JVal *n = json_get(p, "nodo");
    for (int k = 0; k < MS_NVAL; k++) m->v[k] = NAN;
    m->step_jd = m->node_lat = m->node_lon = NAN;
    if (!json_is(p, J_OBJ)) return;
    COPY(m->cycle, p, "ciclo");
    m->format = (int)json_num(json_get(p, "formato"), 0);
    if (isnan(fc_cycle_jd(m->cycle)) || !sas_parse_iso(json_str(json_get(p, "paso_utc"), ""), &m->step_jd)) { m->cycle[0] = 0; return; }
    m->node_lat = num(n, "lat");
    m->node_lon = num(n, "lon");
    for (int k = 0; k < MS_NVAL; k++) m->v[k] = num(p, FIELD[k]);
    m->paired = 1;
}

/* 0 si le falta algo de lo que no puede faltar. */
static int read_one(const JVal *o, Measure *m)
{
    const JVal *g = json_get(o, "lugar");
    memset(m, 0, sizeof *m);
    COPY(m->id, o, "id");
    COPY(m->night, o, "noche");
    COPY(m->place_id, g, "id");
    COPY(m->place, g, "nombre");
    m->lat = num(g, "lat"); m->lon = num(g, "lon"); m->elev = num(g, "altura_m");
    m->seeing = num(o, "seeing_cenit_500");
    m->raw = num(o, "seeing_medido");
    m->alt = num(o, "altura_objeto");
    COPY(m->filter, o, "filtro");
    m->lambda = num(o, "lambda_nm");
    COPY(m->method, o, "metodo");
    COPY(m->app, o, "app");
    COPY(m->gear, o, "instrumento");
    double d;
    if (!m->id[0] || !sas_parse_iso(json_str(json_get(o, "utc"), ""), &m->jd) || !(m->seeing > 0) || !isfinite(m->seeing) ||
        strlen(m->night) != 10 || !sas_parse_iso(m->night, &d) || !(fabs(m->lat) <= 90) || !(fabs(m->lon) <= 180))
        return 0;
    read_forecast(json_get(o, "pronostico"), m);
    const char *t = json_str(json_get(o, "nota"), "");
    if (*t) m->note = strdup(t);
    return 1;
}

int ms_read(MeasureList *l, const char *path, int *skipped)
{
    JVal *r = json_load(path);
    const JVal *a = json_get(r, "medidas");
    int added = 0, bad = 0, ret = 0;
    if (strcmp(json_str(json_get(r, "format"), ""), MS_FORMAT) || !json_is(a, J_ARR)) ret = -1;
    else if (json_num(json_get(r, "version"), 0) > MS_VERSION) ret = -2;
    for (int i = 0; !ret && i < a->n; i++) {
        Measure m, *q;
        if (!read_one(a->items[i], &m)) { bad++; continue; }
        if (find(l, m.id) >= 0 || !(q = realloc(l->m, sizeof *q * (size_t)(l->n + 1)))) { free(m.note); continue; }
        l->m = q;
        l->m[l->n++] = m;
        added++;
    }
    json_free(r);
    if (skipped) *skipped = bad;
    return ret ? ret : added;
}

static void put_quoted(FILE *f, const char *s)
{
    fputc('"', f);
    for (; s && *s; s++) {
        if (*s == '"' || *s == '\\') fprintf(f, "\\%c", *s);
        else if (*s == '\n') fputs("\\n", f);
        else if ((unsigned char)*s < 0x20) fprintf(f, "\\u%04x", (unsigned char)*s);
        else fputc(*s, f);
    }
    fputc('"', f);
}

/* null: vacío se escribe null */
static void put_text(FILE *f, const char *key, const char *s, int null)
{
    fprintf(f, ", \"%s\": ", key);
    if (null && (!s || !*s)) fputs("null", f);
    else put_quoted(f, s);
}

/* Punto decimal siempre, cualquiera sea el idioma del sistema. */
static void put_num(FILE *f, const char *key, double v)
{
    char b[40];
    if (!isfinite(v)) snprintf(b, sizeof b, "null");
    else snprintf(b, sizeof b, "%.10g", v);
    for (char *c = b; *c; c++) if (*c == ',') *c = '.';
    fprintf(f, ", \"%s\": %s", key, b);
}

static void put_utc(FILE *f, const char *key, double jd)
{
    char t[40];
    sas_fmt_iso(jd, t, sizeof t, 'T');
    put_text(f, key, t, 0);
}

int ms_write(const MeasureList *l, const char *path, const char *app)
{
    char tmp[1200], t[40];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    sas_fmt_iso(sas_jd_now(), t, sizeof t, 'T');
    fprintf(f, "{\"format\": \"%s\", \"version\": %d", MS_FORMAT, MS_VERSION);
    put_text(f, "exportado", t, 0);
    put_text(f, "app", app, 0);
    fputs(", \"medidas\": [", f);
    for (int i = 0; i < l->n; i++) {
        const Measure *m = &l->m[i];
        fprintf(f, "%s\n {\"id\": ", i ? "," : "");
        put_quoted(f, m->id);
        put_utc(f, "utc", m->jd);
        put_text(f, "noche", m->night, 0);
        fputs(", \"lugar\": {\"id\": ", f);
        put_quoted(f, m->place_id);
        put_text(f, "nombre", m->place, 0);
        put_num(f, "lat", m->lat); put_num(f, "lon", m->lon); put_num(f, "altura_m", m->elev);
        fputc('}', f);
        put_num(f, "seeing_cenit_500", m->seeing);
        put_num(f, "seeing_medido", m->raw);
        put_num(f, "altura_objeto", m->alt);
        put_text(f, "filtro", m->filter[0] ? m->filter : "ninguno", 0);
        if (isfinite(m->lambda)) put_num(f, "lambda_nm", m->lambda);
        put_text(f, "metodo", m->method, 0);
        put_text(f, "app", m->app, 0);
        put_text(f, "instrumento", m->gear, 1);
        put_text(f, "nota", m->note, 1);
        if (!m->paired) fputs(", \"pronostico\": null}", f);
        else {
            fprintf(f, ", \"pronostico\": {\"ciclo\": \"%s\", \"formato\": %d", m->cycle, m->format);
            put_utc(f, "paso_utc", m->step_jd);
            fputs(", \"nodo\": {", f);
            char n[90];
            snprintf(n, sizeof n, "\"lat\": %.2f; \"lon\": %.2f}", m->node_lat, m->node_lon);
            for (char *c = n; *c; c++) if (*c == ',') *c = '.'; else if (*c == ';') *c = ',';
            fputs(n, f);
            for (int k = 0; k < MS_NVAL; k++) put_num(f, FIELD[k], m->v[k]);
            fputs("}}", f);
        }
    }
    fputs("\n]}\n", f);
    int ok = !ferror(f);
    if (fclose(f)) ok = 0;
    if (!ok || rename(tmp, path)) { unlink(tmp); return 0; }
    return 1;
}

void ms_free(MeasureList *l)
{
    for (int i = 0; i < l->n; i++) free(l->m[i].note);
    free(l->m);
    memset(l, 0, sizeof *l);
}

/* ------------------------------------------------------------------ medida y pronóstico */
void ms_night(double jd, const SasSite *s, char out[12])
{
    int y, mo, d, h, mi;
    double sec, off = s->tz[0] ? sas_utc_offset_zone(jd, s->tz) : sas_utc_offset(jd, s->tz_hours);
    sas_cal(jd + off / 24 - 0.5, &y, &mo, &d, &h, &mi, &sec);
    snprintf(out, 12, "%04u-%02u-%02u", (unsigned)y % 10000, (unsigned)mo % 100, (unsigned)d % 100);
}

int ms_pair(Measure *m, const char *dir, const SasSite *s)
{
    if (m->paired) return 1;
    char **p;
    int n = fc_archive_list(dir, s, &p);
    Forecast *f = malloc(sizeof *f);
    for (int i = n - 1; i >= 0; i--) {
        if (f && !m->paired && fc_load(p[i], f) && f->format >= 2 && f->cycle_jd <= m->jd + 1e-6) {
            int b = -1;
            for (int k = 0; k < f->nhours; k++)         /* a igual distancia, el de antes */
                if (b < 0 || fabs(f->h[k].jd - m->jd) < fabs(f->h[b].jd - m->jd) - 1e-6) b = k;
            if (b >= 0 && fabs(f->h[b].jd - m->jd) * 24 <= VENTANA_PASO_H + 1e-4) {
                const FcHour *h = &f->h[b];
                const double v[MS_NVAL] = { h->vt, h->hm, h->gmo, h->gaxp, h->tmo, h->taxp };
                snprintf(m->cycle, sizeof m->cycle, "%s", f->cycle);
                m->format = f->format;
                m->step_jd = h->jd;
                m->node_lat = f->node_lat; m->node_lon = f->node_lon;
                memcpy(m->v, v, sizeof v);
                m->paired = 1;
            }
        }
        free(p[i]);
    }
    free(p);
    free(f);
    return m->paired;
}

/* ------------------------------------------------------------------ la corrección */
#define P53 (5.0 / 3.0)
#define P35 (3.0 / 5.0)

/* Lo de una noche: las medias de sus medidas. Así cada noche cuenta una vez. */
typedef struct { char night[12]; int n; double ln, j, corr; } Night;

static double mean_sd(const Night *q, int n, size_t field, double *sd)
{
    double m = 0, s = 0;
    #define AT(i) (*(const double *)((const char *)&q[i] + field))
    for (int i = 0; i < n; i++) m += AT(i) / n;
    for (int i = 0; i < n; i++) s += (AT(i) - m) * (AT(i) - m);
    #undef AT
    *sd = n > 1 ? sqrt(s / (n - 1)) : NAN;
    return m;
}

static int takes(const Measure *m, const char *place, const char *gear, int total)
{
    return m->paired && m->v[total] > 0 && !strcmp(m->place_id, place) && (!gear || !strcmp(m->gear, gear));
}

MsFit ms_fit(const MeasureList *l, const char *place, const char *gear, int total)
{
    MsFit r;
    Night *q = calloc((size_t)(l->n ? l->n : 1), sizeof *q);
    int n = 0;
    double sd;
    memset(&r, 0, sizeof r);
    r.c = r.c_se = r.j = r.j_se = r.sd_factor = r.sd_local = NAN;
    r.state[MS_FACTOR] = r.state[MS_LOCAL] = MS_FEW;
    for (int i = 0; q && i < l->n; i++) {
        const Measure *m = &l->m[i];
        int k = 0;
        if (!takes(m, place, gear, total)) continue;
        while (k < n && strcmp(q[k].night, m->night)) k++;
        if (k == n) snprintf(q[n++].night, sizeof q[0].night, "%s", m->night);
        q[k].n++;
        q[k].ln += log(m->seeing / m->v[total]);
        q[k].j += pow(m->seeing, P53) - pow(m->v[total], P53);
        r.measures++;
    }
    r.nights = n;
    if (!n) { free(q); return r; }
    for (int k = 0; k < n; k++) { q[k].ln /= q[k].n; q[k].j /= q[k].n; }
    r.weight = (double)n / (n + K_ENTRADA);
    r.c = mean_sd(q, n, offsetof(Night, ln), &sd);
    r.c_se = sd / sqrt(n);
    r.sd_factor = sd;                               /* un factor corre todas las noches igual: no cambia la dispersión */
    r.j = mean_sd(q, n, offsetof(Night, j), &sd);
    r.j_se = sd / sqrt(n);
    r.local_valid = r.j > 0;
    if (r.local_valid) {
        for (int i = 0; i < l->n; i++) {
            const Measure *m = &l->m[i];
            int k = 0;
            if (!takes(m, place, gear, total)) continue;
            while (strcmp(q[k].night, m->night)) k++;
            q[k].corr += log(m->seeing / ms_correct(&r, MS_LOCAL, m->v[total])) / q[k].n;
        }
        mean_sd(q, n, offsetof(Night, corr), &r.sd_local);
        if (n > 1) r.alike = fabs(r.sd_factor - r.sd_local) <= CASI_IGUALES * fmax(r.sd_factor, r.sd_local);
        r.chosen = r.alike || r.sd_local < r.sd_factor ? MS_LOCAL : MS_FACTOR;
    }
    if (n >= NOCHES_MINIMAS) {
        r.state[MS_FACTOR] = r.c_se < ERROR_MAXIMO_FACTOR ? MS_OK : MS_SCATTERED;
        r.state[MS_LOCAL] = r.local_valid && r.j > SIGMAS_CAPA_LOCAL * r.j_se ? MS_OK : MS_SCATTERED;
    }
    free(q);
    return r;
}

double ms_correct(const MsFit *f, MsForm form, double seeing)
{
    if (!f->nights || !(seeing > 0)) return NAN;
    if (form == MS_FACTOR) return seeing * exp(f->c * f->weight);
    return f->local_valid ? pow(pow(seeing, P53) + f->j * f->weight, P35) : NAN;
}

double ms_local(const MsFit *f) { return f->nights && f->local_valid ? pow(f->j * f->weight, P35) : NAN; }
