/* Observatorium — la bitácora (ver logbook.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "logbook.h"
#include "json.h"
#include "zip.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "sas_compat.h"

#define FORMAT "bitacora-session"
#define MANIFEST "bitacora.json"
#define GEAR "equipment.json"
#define MARKS "lists_manual.json"

double    log_jd(long long ms) { return (double)ms / 86400000.0 + 2440587.5; }
long long log_ms(double jd) { return (long long)floor((jd - 2440587.5) * 86400000.0 + 0.5); }

static char *copy_str(const char *s) { char *d = malloc(strlen(s ? s : "") + 1); return strcpy(d, s ? s : ""); }

static unsigned rnd(void)
{
    static int seeded;
    if (!seeded) {
        struct timeval t;
        gettimeofday(&t, NULL);
        srand((unsigned)t.tv_sec ^ (unsigned)t.tv_usec << 10 ^ (unsigned)getpid());
        seeded = 1;
    }
    return ((unsigned)rand() & 0x7fff) << 15 ^ ((unsigned)rand() & 0x7fff);
}

static void stamp(long long ms, char *out, size_t n)
{
    time_t t = (time_t)(ms / 1000);
    struct tm l;
    localtime_r(&t, &l);
    strftime(out, n, "%Y%m%d-%H%M%S", &l);
}

/* Como safeName de Android; además, ninguna carpeta ni archivo empieza con un punto. */
static void safe(const char *s, char *out, size_t n)
{
    size_t k = 0;
    for (; *s && k + 1 < n; s++, k++) out[k] = isalnum((unsigned char)*s) || *s == '_' || *s == '-' || (*s == '.' && k) ? *s : '_';
    out[k] = 0;
}

/* ------------------------------------------------------------------ entradas */
void log_entry_init(LogEntry *e, const char *type, long long time)
{
    memset(e, 0, sizeof *e);
    snprintf(e->id, sizeof e->id, "%04x%04x", rnd() & 0xffff, rnd() & 0xffff);
    snprintf(e->type, sizeof e->type, "%s", type);
    e->time = time;
}

void log_entry_free(LogEntry *e)
{
    for (int i = 0; i < e->nf; i++) { free(e->f[i].key); free(e->f[i].val); }
    free(e->f);
    free(e->file);
    memset(e, 0, sizeof *e);
}

void log_entry_copy(LogEntry *to, const LogEntry *from)
{
    *to = *from;
    to->f = NULL;
    to->nf = 0;
    to->file = from->file ? copy_str(from->file) : NULL;
    for (int i = 0; i < from->nf; i++) log_set(to, from->f[i].key, from->f[i].val);
}

const char *log_get(const LogEntry *e, const char *key)
{
    for (int i = 0; i < e->nf; i++) if (!strcmp(e->f[i].key, key)) return e->f[i].val;
    return "";
}

void log_set(LogEntry *e, const char *key, const char *val)
{
    int i = 0;
    while (i < e->nf && strcmp(e->f[i].key, key)) i++;
    if (!val || !*val) {
        if (i == e->nf) return;
        free(e->f[i].key);
        free(e->f[i].val);
        memmove(e->f + i, e->f + i + 1, sizeof *e->f * (size_t)(e->nf - i - 1));
        e->nf--;
        return;
    }
    char *v = copy_str(val);                         /* antes de liberar: val puede ser el mismo texto */
    if (i == e->nf) {
        e->f = realloc(e->f, sizeof *e->f * (size_t)(e->nf + 1));
        e->f[e->nf++] = (LogField){ copy_str(key), v };
    } else { free(e->f[i].val); e->f[i].val = v; }
}

void log_setf(LogEntry *e, const char *key, const char *fmt, ...)
{
    char b[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    log_set(e, key, b);
}

int log_has(const LogEntry *e, const char *key, const char *code)
{
    const char *s = log_get(e, key);
    size_t n = strlen(code);
    while (*s) {
        size_t k = strcspn(s, " ");
        if (k == n && !strncmp(s, code, n)) return 1;
        s += k + strspn(s + k, " ");
    }
    return 0;
}

/* ------------------------------------------------------------------ sesiones */
void log_session_init(LogSession *s, const char *name, long long started)
{
    char t[24];
    memset(s, 0, sizeof *s);
    stamp(started, t, sizeof t);
    snprintf(s->id, sizeof s->id, "%s-%04x", t, rnd() & 0xffff);
    s->name = copy_str(name);
    s->place = copy_str("");
    s->started = started;
    s->lat = s->lon = NAN;
}

static void strings_free(char **l, int n)
{
    for (int i = 0; i < n; i++) free(l[i]);
    free(l);
}

void log_strings_set(char ***list, int *n, char *const *from, int nfrom)
{
    char **l = nfrom > 0 ? malloc(sizeof *l * (size_t)nfrom) : NULL;
    int k = 0;
    for (int i = 0; i < nfrom; i++) if (from[i] && *from[i]) l[k++] = copy_str(from[i]);
    strings_free(*list, *n);
    *list = l;
    *n = k;
}

void log_session_free(LogSession *s)
{
    free(s->name);
    free(s->place);
    strings_free(s->scope, s->nscope);
    strings_free(s->tag, s->ntag);
    for (int i = 0; i < s->ne; i++) log_entry_free(&s->e[i]);
    free(s->e);
    memset(s, 0, sizeof *s);
}

static void strings_read(const JVal *a, char ***list, int *n)
{
    int k = json_len(a);
    char **l = calloc((size_t)k + 1, sizeof *l);
    for (int i = 0; i < k; i++) l[i] = (char *)json_str(json_at(a, i), "");
    log_strings_set(list, n, l, k);
    free(l);
}

int log_load(LogSession *s, const char *path)
{
    memset(s, 0, sizeof *s);
    JVal *o = json_load(path), *v = json_get(o, "entries");
    const char *id = json_str(json_get(o, "id"), "");
    if (!json_is(o, J_OBJ) || !*id || !json_is(json_get(o, "startedAt"), J_NUM)) { json_free(o); return 0; }
    snprintf(s->id, sizeof s->id, "%s", id);
    s->name = copy_str(json_str(json_get(o, "name"), ""));
    s->place = copy_str(json_str(json_get(o, "place"), ""));
    s->started = (long long)json_num(json_get(o, "startedAt"), 0);
    s->finished = (long long)json_num(json_get(o, "finishedAt"), 0);
    s->lat = json_num(json_get(o, "lat"), NAN);
    s->lon = json_num(json_get(o, "lon"), NAN);
    strings_read(json_get(o, "telescopes"), &s->scope, &s->nscope);
    strings_read(json_get(o, "tags"), &s->tag, &s->ntag);
    int n = json_len(v);
    s->e = calloc((size_t)n + 1, sizeof *s->e);
    for (int i = 0; i < n; i++) {
        const JVal *q = json_at(v, i), *d = json_get(q, "data");
        const char *eid = json_str(json_get(q, "id"), "");
        if (!*eid) continue;
        LogEntry *e = &s->e[s->ne++];
        snprintf(e->id, sizeof e->id, "%s", eid);
        snprintf(e->type, sizeof e->type, "%s", json_str(json_get(q, "type"), "note"));
        e->time = (long long)json_num(json_get(q, "time"), (double)s->started);
        e->addendum = json_bool(json_get(q, "addendum"), 0);
        const char *file = json_str(json_get(q, "file"), "");
        if (*file) e->file = copy_str(file);
        for (int k = 0; json_is(d, J_OBJ) && k < d->n; k++) {
            const JVal *x = d->items[k];
            char b[40];
            if (json_is(x, J_STR)) log_set(e, d->keys[k], x->str);
            else if (json_is(x, J_NUM)) { snprintf(b, sizeof b, "%.10g", x->num); log_set(e, d->keys[k], b); }
            else if (json_is(x, J_BOOL)) log_set(e, d->keys[k], x->num ? "true" : "false");
        }
    }
    json_free(o);
    return 1;
}

static void put_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        if (*c == '"' || *c == '\\') fprintf(f, "\\%c", *c);
        else if (*c == '\n') fputs("\\n", f);
        else if (*c < 0x20) fprintf(f, "\\u%04x", *c);
        else fputc(*c, f);
    }
    fputc('"', f);
}

static void put_strings(FILE *f, const char *key, char *const *l, int n)
{
    fprintf(f, " \"%s\": [", key);
    for (int i = 0; i < n; i++) { if (i) fputs(", ", f); put_str(f, l[i]); }
    fputs("],\n", f);
}

static void write_session(FILE *f, const LogSession *s)
{
    fputs("{\n \"format\": \"" FORMAT "\",\n \"version\": 1,\n \"id\": ", f);
    put_str(f, s->id);
    fputs(",\n \"name\": ", f);
    put_str(f, s->name);
    fprintf(f, ",\n \"startedAt\": %lld,\n", s->started);
    if (s->finished) fprintf(f, " \"finishedAt\": %lld,\n", s->finished);
    if (!isnan(s->lat) && !isnan(s->lon)) fprintf(f, " \"lat\": %.10g,\n \"lon\": %.10g,\n", s->lat, s->lon);
    fputs(" \"place\": ", f);
    put_str(f, s->place);
    fputs(",\n", f);
    put_strings(f, "telescopes", s->scope, s->nscope);
    put_strings(f, "tags", s->tag, s->ntag);
    fputs(" \"entries\": [", f);
    for (int i = 0; i < s->ne; i++) {
        const LogEntry *e = &s->e[i];
        fputs(i ? ",\n  {\n   \"id\": " : "\n  {\n   \"id\": ", f);
        put_str(f, e->id);
        fprintf(f, ",\n   \"time\": %lld,\n   \"type\": ", e->time);
        put_str(f, e->type);
        fputs(",\n   \"data\": {", f);
        for (int k = 0; k < e->nf; k++) {
            fputs(k ? ",\n    " : "\n    ", f);
            put_str(f, e->f[k].key);
            fputs(": ", f);
            put_str(f, e->f[k].val);
        }
        fputs(e->nf ? "\n   }" : "}", f);
        if (e->file) { fputs(",\n   \"file\": ", f); put_str(f, e->file); }
        if (e->addendum) fputs(",\n   \"addendum\": true", f);
        fputs("\n  }", f);
    }
    fputs(s->ne ? "\n ]\n}\n" : "]\n}\n", f);
}

static int mkdirs(const char *path)
{
    char d[1200];
    snprintf(d, sizeof d, "%s", path);
    for (char *c = d + 1; *c; c++) {
        if (!SAS_IS_SEP(*c)) continue;
        char k = *c;
        *c = 0;
        mkdir(d, 0755);
        *c = k;
    }
    return mkdir(d, 0755) == 0 || errno == EEXIST;
}

char *log_dir(const char *dir, const char *id, char *out, size_t n)
{
    char b[80];
    safe(id, b, sizeof b);
    snprintf(out, n, "%s/sessions/%s", dir, b);
    return out;
}

char *log_media(const char *dir, const LogSession *s, const char *file, char *out, size_t n)
{
    char d[1000], b[200];
    safe(file, b, sizeof b);
    snprintf(out, n, "%s/%s", log_dir(dir, s->id, d, sizeof d), b);
    return out;
}

static int save_in(const LogSession *s, const char *d)
{
    char p[1100], t[1110];
    if (!mkdirs(d)) return 0;
    snprintf(p, sizeof p, "%s/session.json", d);
    snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    write_session(f, s);
    int ok = !fflush(f) && !fsync(fileno(f)) && !ferror(f);
    if (fclose(f)) ok = 0;
    if (ok && rename(t, p)) ok = 0;
    if (!ok) remove(t);
    return ok;
}

int log_save(const LogSession *s, const char *dir)
{
    char d[1000];
    return save_in(s, log_dir(dir, s->id, d, sizeof d));
}

static int by_date(const void *a, const void *b)
{
    long long x = ((const LogSession *)a)->started, y = ((const LogSession *)b)->started;
    return x < y ? 1 : x > y ? -1 : strcmp(((const LogSession *)b)->id, ((const LogSession *)a)->id);
}

int log_list(const char *dir, LogSession **out)
{
    char d[1000], p[1300];
    int n = 0;
    *out = NULL;
    snprintf(d, sizeof d, "%s/sessions", dir);
    DIR *h = opendir(d);
    struct dirent *q;
    while (h && (q = readdir(h))) {
        size_t l = strlen(q->d_name);
        if (q->d_name[0] == '.' || (l > 9 && !strcmp(q->d_name + l - 9, ".anterior"))) continue;
        snprintf(p, sizeof p, "%s/%s/session.json", d, q->d_name);
        LogSession s;
        if (!log_load(&s, p)) continue;
        *out = realloc(*out, sizeof **out * (size_t)(n + 1));
        (*out)[n++] = s;
    }
    if (h) closedir(h);
    if (n) qsort(*out, (size_t)n, sizeof **out, by_date);
    return n;
}

void log_list_free(LogSession *s, int n)
{
    for (int i = 0; i < n; i++) log_session_free(&s[i]);
    free(s);
}

int log_delete(const char *dir, const char *id)
{
    char d[1000];
    return *id && sas_rmtree(log_dir(dir, id, d, sizeof d)) == 0;
}

/* ------------------------------------------------------------------ las reglas */
static void append(LogSession *s, const LogEntry *e, int at)
{
    s->e = realloc(s->e, sizeof *s->e * (size_t)(s->ne + 1));
    memmove(s->e + at + 1, s->e + at, sizeof *s->e * (size_t)(s->ne - at));
    s->ne++;
    log_entry_copy(&s->e[at], e);
}

void log_add(LogSession *s, const LogEntry *e)
{
    int at = s->ne;
    if (!s->finished) while (at > 0 && s->e[at - 1].time > e->time) at--;
    append(s, e, at);
    s->e[at].addendum = s->finished != 0;
}

int log_can_change(const LogSession *s, const LogEntry *e) { return !s->finished || e->addendum; }

int log_find(const LogSession *s, const char *id)
{
    for (int i = 0; i < s->ne; i++) if (!strcmp(s->e[i].id, id)) return i;
    return -1;
}

static void drop(LogSession *s, int i)
{
    log_entry_free(&s->e[i]);
    memmove(s->e + i, s->e + i + 1, sizeof *s->e * (size_t)(s->ne - i - 1));
    s->ne--;
}

int log_replace(LogSession *s, const LogEntry *e)
{
    int i = log_find(s, e->id);
    if (i < 0 || s->finished) return 0;
    LogEntry n;
    log_entry_copy(&n, e);                      /* antes de borrar la otra: puede ser la misma */
    drop(s, i);
    log_add(s, &n);
    log_entry_free(&n);
    return 1;
}

int log_remove(LogSession *s, const char *id)
{
    int i = log_find(s, id);
    if (i < 0 || !log_can_change(s, &s->e[i])) return 0;
    drop(s, i);
    return 1;
}

void log_seal(LogSession *s, long long time) { if (!s->finished) s->finished = time; }

const char *log_scope(const LogEntry *e)
{
    const char *i = log_get(e, "instrument");
    return !strcmp(i, "eye") ? "@eye" : !strcmp(i, "binocular") ? "@binocular" : log_get(e, "telescope");
}

void log_scope_set(LogEntry *e, const char *scope)
{
    int at = scope[0] == '@';
    log_set(e, "instrument", at ? scope + 1 : "");
    log_set(e, "telescope", at ? "" : scope);
}

int log_is_of(const LogEntry *e, const char *scope)
{
    const char *l = log_get(e, "instrumentos"), *own = log_scope(e);
    size_t n = strlen(scope);
    if (!n || !strcmp(own, scope) || !strcmp(e->type, "cond") || !strcmp(e->type, "weather")) return 1;
    while (*l) {
        size_t z = strcspn(l, "\n");
        if (z == n && !strncmp(l, scope, n)) return 1;
        l += z + (l[z] == '\n');
    }
    return *log_get(e, "tarea") && !*own && !*log_get(e, "instrumentos");
}

static int add_scope(const char **out, int n, int max, const char *s)
{
    for (int i = 0; i < n; i++) if (!strcmp(out[i], s)) return n;
    if (*s && n < max) out[n++] = s;
    return n;
}

int log_scopes(const LogSession *s, const char **out, int max)
{
    int n = 0;
    for (int i = 0; i < s->nscope; i++) n = add_scope(out, n, max, s->scope[i]);
    for (int i = 0; i < s->ne; i++) n = add_scope(out, n, max, log_scope(&s->e[i]));
    return n;
}

int log_last_setup(const LogSession *s, const char *scope)
{
    for (int i = s->ne - 1; i >= 0; i--) {
        const LogEntry *e = &s->e[i];
        if (scope && strcmp(log_scope(e), scope)) continue;
        if (!strcmp(e->type, "equip") || (!strcmp(e->type, "obs") && (*log_get(e, "telescope") || *log_get(e, "instrument")))) return i;
    }
    return -1;
}

/* La primera foto del cielo; si no, una imagen de Planetary Stacker; si no, cualquier foto. */
const char *log_cover(const LogSession *s)
{
    const char *any = NULL, *planet = NULL;
    for (int i = 0; i < s->ne; i++) {
        const LogEntry *e = &s->e[i];
        if (!e->file) continue;
        if (!strcmp(e->type, "photo")) {
            if (!strcmp(log_get(e, "kind"), "sky")) return e->file;
            if (!any) any = e->file;
        } else if (!planet && !strcmp(e->type, "res") && !strcmp(log_get(e, "source"), "planetary") && !strncmp(log_get(e, "mime"), "image/", 6))
            planet = e->file;
    }
    return planet ? planet : any;
}

/* ------------------------------------------------------------------ archivos */
static int copy_file(const char *from, const char *to)
{
    FILE *a = fopen(from, "rb"), *b = a ? fopen(to, "wb") : NULL;
    char buf[32768];
    size_t n;
    int ok = b != NULL;
    while (ok && (n = fread(buf, 1, sizeof buf, a))) ok = fwrite(buf, 1, n, b) == n;
    if (a && ferror(a)) ok = 0;
    if (b && fclose(b)) ok = 0;
    if (a) fclose(a);
    if (b && !ok) remove(to);
    return ok;
}

int log_attach(const char *dir, const LogSession *s, const char *from, long long time, char *name, size_t n)
{
    char d[1000], t[24], ext[12] = "", p[1300];
    const char *base = sas_last_sep(from), *dot = strrchr(base ? base : from, '.');
    if (dot && strlen(dot) < sizeof ext) {
        safe(dot + 1, ext, sizeof ext);
        for (char *c = ext; *c; c++) *c = (char)tolower((unsigned char)*c);
    }
    if (!mkdirs(log_dir(dir, s->id, d, sizeof d))) return 0;
    stamp(time, t, sizeof t);
    for (int k = 1; k < 1000; k++) {
        char num[8] = "";
        if (k > 1) snprintf(num, sizeof num, "-%d", k);
        snprintf(name, n, "%s%s.%s", t, num, *ext ? ext : "bin");
        snprintf(p, sizeof p, "%s/%s", d, name);
        if (access(p, F_OK)) return copy_file(from, p);
    }
    return 0;
}

/* ------------------------------------------------------------------ exportar */
static void put_num(FILE *f, const char *key, double v) { if (!isnan(v)) fprintf(f, ", \"%s\": %.10g", key, v); }

int log_export(const char *dir, const char *path, char *const *ids, int nids, const LogGear *g, int ng)
{
    LogSession *all = NULL;
    int n = log_list(dir, &all), ok = 1, k = 0;
    char *buf = NULL, p[1400], d[1000], name[400];
    size_t len = 0;
    char *in = calloc((size_t)n + 1, 1);
    for (int i = 0; i < n; i++) {
        in[i] = !ids;
        for (int j = 0; j < nids; j++) if (!strcmp(ids[j], all[i].id)) in[i] = 1;
    }
    ZipW *z = zipw_open(path);
    if (!z) { free(in); log_list_free(all, n); return 0; }
    FILE *f = open_memstream(&buf, &len);
    struct timeval now;
    gettimeofday(&now, NULL);
    fprintf(f, "{\n \"format\": \"bitacora-backup\",\n \"version\": 1,\n \"created\": %lld,\n \"sessions\": [",
            (long long)now.tv_sec * 1000 + now.tv_usec / 1000);
    for (int i = 0; i < n; i++) if (in[i]) { if (k++) fputs(", ", f); put_str(f, all[i].id); }
    fputs("]\n}\n", f);
    fclose(f);
    ok &= zipw_mem(z, MANIFEST, buf, len);
    free(buf);
    snprintf(p, sizeof p, "%s/" MARKS, dir);
    if (!access(p, F_OK)) ok &= zipw_file(z, MARKS, p);
    if (ng > 0) {
        f = open_memstream(&buf, &len);
        fputs("[", f);
        for (int i = 0; i < ng; i++) {
            fprintf(f, "%s\n {\"id\": \"gear-%d\", \"kind\": ", i ? "," : "", i + 1);
            put_str(f, g[i].kind);
            fputs(", \"name\": ", f);
            put_str(f, g[i].name);
            put_num(f, "aperture", g[i].aperture);
            put_num(f, "focal", g[i].focal);
            put_num(f, "afov", g[i].afov);
            put_num(f, "factor", g[i].factor);
            fputs("}", f);
        }
        fputs("\n]\n", f);
        fclose(f);
        ok &= zipw_mem(z, GEAR, buf, len);
        free(buf);
    }
    for (int i = 0; i < n && ok; i++) {
        if (!in[i]) continue;
        DIR *h = opendir(log_dir(dir, all[i].id, d, sizeof d));
        struct dirent *q;
        while (h && (q = readdir(h))) {
            struct stat st;
            size_t l = strlen(q->d_name);
            if (q->d_name[0] == '.' || (l > 4 && !strcmp(q->d_name + l - 4, ".tmp"))) continue;
            snprintf(p, sizeof p, "%s/%s", d, q->d_name);
            if (sas_stat(p, &st) || !S_ISREG(st.st_mode)) continue;
            snprintf(name, sizeof name, "sessions/%s/%s", sas_last_sep(d) + 1, q->d_name);
            ok &= zipw_file(z, name, p);
        }
        if (h) closedir(h);
    }
    ok &= zipw_close(z);
    free(in);
    log_list_free(all, n);
    return ok;
}

/* ------------------------------------------------------------------ importar */
typedef struct { const char *tmp; int manifest; } Where;

/* Solo lo que tiene un respaldo: el manifiesto, el equipo, las marcas y sessions/<id>/<archivo>. */
static int where(const char *name, char *out, size_t n, void *data)
{
    Where *w = data;
    char b[512], *p[4];
    int k = 0;
    if (!strcmp(name, MANIFEST)) w->manifest = 1;
    if (!strcmp(name, MANIFEST) || !strcmp(name, GEAR) || !strcmp(name, MARKS)) { snprintf(out, n, "%s/%s", w->tmp, name); return 1; }
    snprintf(b, sizeof b, "%s", name);
    for (char *c = b; *c; c++) if (*c == '\\') *c = '/';
    for (char *c = b; c && k < 4; k++) { p[k] = c; c = strchr(c, '/'); if (c) *c++ = 0; }
    if (k != 3 || strcmp(p[0], "sessions") || !*p[1] || !*p[2]) return 0;
    char id[80], file[200];
    safe(p[1], id, sizeof id);
    safe(p[2], file, sizeof file);
    if (strcmp(id, p[1]) || strcmp(file, p[2])) return 0;     /* un nombre que ninguna de las dos apps escribe */
    snprintf(out, n, "%s/sessions/%s", w->tmp, id);
    if (!mkdirs(out)) return 0;
    snprintf(out, n, "%s/sessions/%s/%s", w->tmp, id, file);
    return 1;
}

static int same_entry(const LogEntry *a, const LogEntry *b)
{
    if (a->time != b->time || a->nf != b->nf || strcmp(a->type, b->type) || strcmp(a->file ? a->file : "", b->file ? b->file : "")) return 0;
    for (int i = 0; i < a->nf; i++) if (strcmp(log_get(b, a->f[i].key), a->f[i].val)) return 0;
    return 1;
}

static void classify(LogImportItem *it, const char *dir)
{
    char d[1000], p[1100];
    LogSession m;
    snprintf(p, sizeof p, "%s/session.json", log_dir(dir, it->s.id, d, sizeof d));
    if (!log_load(&m, p)) { it->kind = LI_NEW; return; }
    const LogSession *z = &it->s;
    if (m.finished && !z->finished) it->kind = LI_KEEP;
    else if (m.finished) {
        for (int i = 0; i < z->ne; i++) it->fresh += z->e[i].addendum && log_find(&m, z->e[i].id) < 0;
        it->kind = it->fresh ? LI_ADDENDA : LI_SAME;
    } else {
        int diff = z->finished || m.ne != z->ne || strcmp(m.name, z->name) || strcmp(m.place, z->place);
        for (int i = 0; i < m.ne; i++) {
            int k = log_find(z, m.e[i].id);
            if (k < 0) it->fresh++;
            diff |= k < 0 || !same_entry(&m.e[i], &z->e[k]);
        }
        it->kind = diff ? LI_ASK : LI_SAME;
    }
    log_session_free(&m);
}

int log_import_open(LogImport *im, const char *dir, const char *path)
{
    memset(im, 0, sizeof *im);
    snprintf(im->tmp, sizeof im->tmp, "%s/importar.tmp", dir);
    sas_rmtree(im->tmp);
    Where w = { im->tmp, 0 };
    if (!mkdirs(im->tmp) || zip_extract(path, where, &w) < 0 || !w.manifest) { log_import_close(im); return 0; }
    LogSession *l;
    int n = log_list(im->tmp, &l);
    im->it = calloc((size_t)n + 1, sizeof *im->it);
    im->n = n;
    for (int i = 0; i < n; i++) { im->it[i].s = l[i]; classify(&im->it[i], dir); }
    free(l);
    char p[1000];
    snprintf(p, sizeof p, "%s/" GEAR, im->tmp);
    JVal *g = json_load(p);
    im->gear = calloc((size_t)json_len(g) + 1, sizeof *im->gear);
    for (int i = 0; json_is(g, J_ARR) && i < g->n; i++) {
        const JVal *o = json_at(g, i);
        LogGear *k = &im->gear[im->ngear];
        snprintf(k->kind, sizeof k->kind, "%s", json_str(json_get(o, "kind"), "other"));
        snprintf(k->name, sizeof k->name, "%s", json_str(json_get(o, "name"), ""));
        k->aperture = json_num(json_get(o, "aperture"), NAN);
        k->focal = json_num(json_get(o, "focal"), NAN);
        k->afov = json_num(json_get(o, "afov"), NAN);
        k->factor = json_num(json_get(o, "factor"), NAN);
        if (*k->name) im->ngear++;
    }
    json_free(g);
    snprintf(p, sizeof p, "%s/" MARKS, im->tmp);
    im->marks = !access(p, F_OK);
    return 1;
}

int log_import_apply(const LogImport *im, const char *dir, int i, int replace)
{
    const LogImportItem *it = &im->it[i];
    char from[1000], to[1000], p[1100], b[80];
    safe(it->s.id, b, sizeof b);
    snprintf(from, sizeof from, "%s/sessions/%s", im->tmp, b);
    log_dir(dir, it->s.id, to, sizeof to);
    if (it->kind == LI_ADDENDA) {
        LogSession m;
        snprintf(p, sizeof p, "%s/session.json", to);
        if (!log_load(&m, p)) return -1;
        int ok = 1;
        for (int k = 0; k < it->s.ne && ok; k++) {
            const LogEntry *e = &it->s.e[k];
            if (!e->addendum || log_find(&m, e->id) >= 0) continue;
            LogEntry c;
            log_entry_copy(&c, e);
            if (e->file) {                      /* con otro nombre si acá ya hay un archivo que se llama igual */
                char name[80];
                log_media(im->tmp, &it->s, e->file, p, sizeof p);
                if (!access(p, F_OK)) {
                    ok = log_attach(dir, &m, p, e->time, name, sizeof name);
                    free(c.file);
                    c.file = copy_str(name);
                }
            }
            if (ok) log_add(&m, &c);
            log_entry_free(&c);
        }
        ok = ok && log_save(&m, dir);
        log_session_free(&m);
        return ok ? 1 : -1;
    }
    if (it->kind != LI_NEW && !(it->kind == LI_ASK && replace)) return 0;
    /* la carpeta entera, de una vez: la anterior se aparta y vuelve si algo falla */
    char old[1010];
    snprintf(old, sizeof old, "%s.anterior", to);
    snprintf(p, sizeof p, "%s/sessions", dir);
    mkdirs(p);
    sas_rmtree(old);
    int had = !rename(to, old);
    if (rename(from, to)) { if (had) rename(old, to); return -1; }
    if (had) sas_rmtree(old);
    return 1;
}

void log_import_close(LogImport *im)
{
    for (int i = 0; i < im->n; i++) log_session_free(&im->it[i].s);
    free(im->it);
    free(im->gear);
    if (im->tmp[0]) sas_rmtree(im->tmp);
    memset(im, 0, sizeof *im);
}
