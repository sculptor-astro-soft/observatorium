/* Observatorium — los planes de la noche. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "nightplan.h"
#include "json.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "sas_compat.h"

static void copy(char *out, size_t n, const char *s) { snprintf(out, n, "%s", s); }

static void add_line(char *out, size_t n, const char *s)
{
    size_t z = strlen(out);
    if (*s && z + strlen(s) + 2 < n) snprintf(out + z, n - z, "%s%s", z ? "\n" : "", s);
}

int np_load(NightPlan *p, const char *path)
{
    memset(p, 0, sizeof *p);
    JVal *r = json_load(path);
    const JVal *l = json_get(r, "objects"), *in = json_get(r, "instruments");
    const char *date = json_str(json_get(r, "date"), "");
    int y, m, d;
    if (strcmp(json_str(json_get(r, "format"), ""), "sculptor-night-plan") || !json_is(l, J_ARR) || strlen(date) != 10 ||
        sscanf(date, "%4d-%2d-%2d", &y, &m, &d) != 3) { json_free(r); return 0; }
    copy(p->id, sizeof p->id, json_str(json_get(r, "id"), ""));
    copy(p->name, sizeof p->name, json_str(json_get(r, "name"), ""));
    copy(p->date, sizeof p->date, date);
    copy(p->place, sizeof p->place, json_str(json_get(r, "place"), ""));
    p->lat = json_num(json_get(r, "lat"), 0);
    p->lon = json_num(json_get(r, "lon"), 0);
    p->from = (long long)json_num(json_get(r, "from"), 0);
    p->to = (long long)json_num(json_get(r, "to"), 0);
    const char *b = path + strlen(path);
    while (b > path && b[-1] != '/' && b[-1] != '\\') b--;
    copy(p->file, sizeof p->file, b);
    p->o = calloc((size_t)(l->n ? l->n : 1), sizeof *p->o);
    for (int i = 0; p->o && i < l->n; i++) {
        const JVal *e = json_at(l, i), *w = json_get(e, "instruments");
        NpObject *o = &p->o[p->n];
        copy(o->id, sizeof o->id, json_str(json_get(e, "id"), ""));
        copy(o->category, sizeof o->category, json_str(json_get(e, "category"), "event"));
        copy(o->object, sizeof o->object, json_str(json_get(e, "object"), ""));
        copy(o->name, sizeof o->name, json_str(json_get(e, "name"), o->id));
        copy(o->detail, sizeof o->detail, json_str(json_get(e, "detail"), ""));
        o->from = (long long)json_num(json_get(e, "from"), 0);
        o->to = (long long)json_num(json_get(e, "to"), 0);
        o->best = (long long)json_num(json_get(e, "best"), (double)o->from);
        o->difficulty = (int)json_num(json_get(e, "difficulty"), -1);
        if (!o->id[0] || o->from <= 0 || o->to < o->from) continue;
        for (int k = 0; json_is(w, J_ARR) && k < w->n; k++) {
            const JVal *g = json_at(in, (int)json_num(json_at(w, k), -1));
            if (!g) continue;
            add_line(o->with, sizeof o->with, json_str(json_get(g, "label"), ""));
            if (!o->scope[0] && !strcmp(json_str(json_get(g, "kind"), ""), "telescope")) copy(o->scope, sizeof o->scope, json_str(json_get(g, "name"), ""));
        }
        p->n++;
    }
    json_free(r);
    return 1;
}

void np_free(NightPlan *p) { free(p->o); memset(p, 0, sizeof *p); }

char *np_dir(const char *dir, const char *date, int make, char *out, size_t n)
{
    snprintf(out, n, "%s/planes", dir);
    if (make) mkdir(out, 0755);
    snprintf(out, n, "%s/planes/%.10s", dir, date);
    if (make) mkdir(out, 0755);
    return out;
}

static int by_name(const void *a, const void *b)
{
    const NightPlan *p = a, *q = b;
    int c = strcmp(p->name, q->name);
    return c ? c : strcmp(p->file, q->file);
}

int np_list(const char *dir, const char *date, NightPlan **out)
{
    char base[900], path[1300];
    int n = 0;
    *out = NULL;
    DIR *d = opendir(np_dir(dir, date, 0, base, sizeof base));
    if (!d) return 0;
    for (struct dirent *e; n < 32 && (e = readdir(d));) {
        size_t z = strlen(e->d_name);
        NightPlan p;
        if (z < 6 || strcmp(e->d_name + z - 5, ".json")) continue;
        snprintf(path, sizeof path, "%s/%s", base, e->d_name);
        if (!np_load(&p, path)) continue;
        NightPlan *q = strncmp(p.date, date, 10) ? NULL : realloc(*out, (size_t)(n + 1) * sizeof *q);
        if (!q) { np_free(&p); continue; }
        *out = q;
        q[n++] = p;
    }
    closedir(d);
    if (n) qsort(*out, (size_t)n, sizeof **out, by_name);
    return n;
}

void np_list_free(NightPlan *p, int n)
{
    for (int i = 0; i < n; i++) np_free(&p[i]);
    free(p);
}

static int by_time(const void *a, const void *b)
{
    const NpObject *p = a, *q = b;
    if (p->from != q->from) return p->from < q->from ? -1 : 1;
    if (p->to != q->to) return p->to > q->to ? -1 : 1;
    return strcmp(p->id, q->id);
}

int np_merge(const NightPlan *p, int n, unsigned which, NpObject **out)
{
    int all = 0, k = 0;
    for (int i = 0; i < n; i++) if (which >> i & 1) all += p[i].n;
    NpObject *o = *out = calloc((size_t)(all ? all : 1), sizeof *o);
    for (int i = 0; o && i < n; i++) {
        if (!(which >> i & 1)) continue;
        for (int j = 0; j < p[i].n; j++) {
            const NpObject *x = &p[i].o[j];
            int q = 0;
            while (q < k && strcmp(o[q].id, x->id)) q++;
            if (q == k) { o[k] = *x; o[k++].plans = 1u << i; continue; }
            NpObject *y = &o[q];
            y->plans |= 1u << i;
            if (x->from < y->from) y->from = x->from;
            if (x->to > y->to) y->to = x->to;
            if (!y->scope[0]) copy(y->scope, sizeof y->scope, x->scope);
            for (const char *w = x->with; *w;) {                /* con qué se ve, sin repetir */
                size_t z = strcspn(w, "\n");
                char one[200];
                snprintf(one, sizeof one, "%.*s", (int)(z < 199 ? z : 199), w);
                int have = 0;
                for (const char *v = y->with; *v && !have;) { size_t u = strcspn(v, "\n"); have = u == z && !strncmp(v, w, z); v += u + (v[u] == '\n'); }
                if (!have) add_line(y->with, sizeof y->with, one);
                w += z + (w[z] == '\n');
            }
        }
    }
    if (k) qsort(o, (size_t)k, sizeof *o, by_time);
    return k;
}

static int is(const NpObject *o, const char *c) { return !strcmp(o->category, c); }

NpCol np_col(const NpObject *o)
{
    return is(o, "moon") || is(o, "planet") || is(o, "sun") ? NP_PLANETS : is(o, "open") || is(o, "globular") ? NP_CLUSTERS :
           is(o, "nebula") || is(o, "galaxy") ? NP_NEBULAE : is(o, "double") || is(o, "comet") ? NP_DOUBLES : NP_EVENTS;
}

const char *np_log_category(const NpObject *o)
{
    static const char *const SAME[] = { "moon", "planet", "sun", "nebula", "galaxy", "double", "comet", "meteor" };
    for (size_t i = 0; i < sizeof SAME / sizeof *SAME; i++) if (is(o, SAME[i])) return SAME[i];
    if (np_col(o) == NP_CLUSTERS) return "cluster";
    return !strncmp(o->id, "event:jupiter", 13) ? "planet" : "other";
}

int np_lanes(const NpObject *const *o, int n, long long min_ms, int *lane)
{
    long long end[128];
    int nl = 0;
    for (int i = 0; i < n; i++) {
        long long b = o[i]->to - o[i]->from < min_ms ? o[i]->from + min_ms : o[i]->to;
        int l = 0;
        while (l < nl && end[l] > o[i]->from) l++;
        if (l == nl) { if (nl < 128) nl++; else l = 127; }
        end[l] = b;
        lane[i] = l;
    }
    return nl;
}

/* Una letra del español (y vecinos) sin su tilde y en minúscula; adelanta s. */
static int plain(const char **s)
{
    static const struct { const char *u; char c; } T[] = { { "á", 'a' }, { "é", 'e' }, { "í", 'i' }, { "ó", 'o' }, { "ú", 'u' }, { "ü", 'u' }, { "ñ", 'n' }, { "ã", 'a' },
        { "ê", 'e' }, { "è", 'e' }, { "ç", 'c' }, { "Á", 'a' }, { "É", 'e' }, { "Í", 'i' }, { "Ó", 'o' }, { "Ú", 'u' }, { "Ü", 'u' }, { "Ñ", 'n' } };
    while (**s == ' ') (*s)++;                      /* «M42» y «M 42» son lo mismo */
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!strncmp(*s, T[i].u, 2)) { *s += 2; return T[i].c; }
    int c = (unsigned char)**s;
    if (c) (*s)++;
    return c < 0x80 ? tolower(c) : c;
}

int np_same_name(const char *a, const char *b)
{
    int any = 0;
    for (;; any = 1) {
        int x = plain(&a), y = plain(&b);
        if (x != y) return 0;
        if (!x) return any;
    }
}

const LogEntry *np_seen(const NpObject *o, const LogSession *s, int ns, long long from, long long to)
{
    int event = np_col(o) == NP_EVENTS;             /* un tránsito de Ío no queda hecho por haber mirado Júpiter */
    for (int i = 0; i < ns; i++) {
        if (s[i].started > to || s[i].started < from - 24 * 3600000LL) continue;
        for (int j = 0; j < s[i].ne; j++) {
            const LogEntry *e = &s[i].e[j];
            if (strcmp(e->type, "obs") || e->time < from || e->time > to) continue;
            if (!strcmp(log_get(e, "plan_objeto"), o->id)) return e;
            if (is(o, "moon") && !strcmp(log_get(e, "category"), "moon")) return e;     /* Copérnico es la Luna */
            if (!event && (np_same_name(log_get(e, "object"), o->object) || np_same_name(log_get(e, "object"), o->id) || np_same_name(log_get(e, "object"), o->name))) return e;
        }
    }
    return NULL;
}

/* ------------------------------------------------------------------ lo hecho sin anotar */
static char *marks(const char *dir, const char *date, char *path, size_t n)
{
    char base[900];
    snprintf(path, n, "%s/hechos.txt", np_dir(dir, date, 0, base, sizeof base));
    FILE *f = fopen(path, "rb");
    char *t = calloc(1, 65536);
    if (f) { if (t) t[fread(t, 1, 65535, f)] = 0; fclose(f); }
    return t;
}

static const char *find_line(const char *t, const char *id)
{
    size_t n = strlen(id);
    while (t && *t) {
        size_t z = strcspn(t, "\n");
        if (z == n && !strncmp(t, id, n)) return t;
        t += z + (t[z] == '\n');
    }
    return NULL;
}

int np_marked(const char *dir, const char *date, const char *id)
{
    char path[1000], *t = marks(dir, date, path, sizeof path);
    int r = find_line(t, id) != NULL;
    free(t);
    return r;
}

int np_mark(const char *dir, const char *date, const char *id, int on)
{
    char path[1000], tmp[1010], base[900], *t = marks(dir, date, path, sizeof path);
    const char *at = find_line(t, id);
    if (!t || (at != NULL) == (on != 0)) { free(t); return t != NULL; }
    np_dir(dir, date, 1, base, sizeof base);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { free(t); return 0; }
    if (on) fprintf(f, "%s%s\n", t, id);
    else {
        fwrite(t, 1, (size_t)(at - t), f);
        at += strcspn(at, "\n");
        fputs(*at ? at + 1 : at, f);
    }
    int ok = !ferror(f);
    ok = fclose(f) == 0 && ok && rename(tmp, path) == 0;
    if (!ok) remove(tmp);
    free(t);
    return ok;
}
