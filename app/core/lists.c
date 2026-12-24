/* Observatorium — las listas de observación (ver lists.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "lists.h"
#include "gettext.h"
#include "json.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sas_compat.h"

const char *const LS_KEYS[LS_N] = { "messier", "caldwell", "lunar100", "south_doubles", "north_doubles" };
const char *const LS_NAMES[LS_N] = { "Messier", "Caldwell", "Lunar 100", N_("Dobles australes"), N_("Dobles boreales") };
static const char *const FILES[LS_N] = { "messier.csv", "caldwell.csv", "lunar100.csv", "southern_doubles.csv", "northern_doubles.csv" };
static const char *const PREFIX[LS_N] = { "M", "C", "L", "", "" };

typedef struct { char *text; int num, order; } Name;     /* normalizado */
static ObsList L[LS_N];
static Name *N[LS_N];
static int NN[LS_N];

static char *copy_n(const char *s, size_t n) { char *d = malloc(n + 1); memcpy(d, s, n); d[n] = 0; return d; }

/* ------------------------------------------------------------------ normalizar */
static unsigned next(const unsigned char **s)
{
    const unsigned char *c = *s;
    unsigned u = *c;
    int k = u < 0x80 ? 0 : u < 0xE0 ? 1 : u < 0xF0 ? 2 : 3;
    if (k) u &= 0x3F >> k;
    for (c++; k && (*c & 0xC0) == 0x80; k--) u = u << 6 | (*c++ & 0x3F);
    *s = c;
    return u;
}

/* Las letras con acento de Latin-1 y Latin Extended-A, sin él; un espacio en lo que no es una letra. */
static const char LATIN[] =
    "aaaaaa ceeeeiiii nooooo  uuuuy  aaaaaa ceeeeiiii nooooo  uuuuy y"
    "aaaaaaccccccccdd  eeeeeeeeeegggggggghh  iiiiiiiii   jjkk llllll "
    "   nnnnnn   oooooo  rrrrrrsssssssstttt  uuuuuuuuuuuuwwyyyzzzzzz ";

static const char *const GREEK[] = { "alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta", "iota", "kappa", "lambda",
    "mu", "nu", "xi", "omicron", "pi", "rho", "", "sigma", "tau", "upsilon", "phi", "chi", "psi", "omega" };

char *lists_norm(const char *s, char *out, size_t n)
{
    size_t k = 0;
    int gap = 0;
    const unsigned char *c = (const unsigned char *)s;
#define PUT(ch) do { if (k + 2 < n) { if (gap && k) out[k++] = ' '; gap = 0; if (k + 1 < n) out[k++] = (char)(ch); } } while (0)
    while (*c) {
        unsigned u = next(&c);
        if (u >= 0x391 && u <= 0x3A9) u += 32;
        if (u == 0xB5) u = 0x3BC;                                   /* el signo de micro que ponen algunos teclados */
        if (u >= 0x3B1 && u <= 0x3C9) {
            gap = 1;
            for (const char *g = GREEK[u - 0x3B1]; *g; g++) PUT(*g);
            gap = 1;
        } else if (u < 0x80 && isalnum((int)u)) PUT(tolower((int)u));
        else if (u >= 0xC0 && u < 0x180 && u - 0xC0 < sizeof LATIN - 1 && LATIN[u - 0xC0] != ' ') PUT(LATIN[u - 0xC0]);
        else if (u >= 0x300 && u < 0x370) {}                        /* un acento aparte, como los escribe macOS */
        else gap = 1;
    }
#undef PUT
    out[k] = 0;
    /* «alfa» = «alpha» */
    char *p = out;
    while ((p = strstr(p, "alfa"))) {
        if ((p == out || p[-1] == ' ') && (!p[4] || p[4] == ' ') && strlen(out) + 2 < n) {
            memmove(p + 5, p + 4, strlen(p + 4) + 1);
            memcpy(p, "alpha", 5);
        }
        p += 4;
    }
    return out;
}

/* ------------------------------------------------------------------ leer */
static int longer(const void *a, const void *b)
{
    const Name *x = a, *y = b;
    size_t p = strlen(x->text), q = strlen(y->text);
    return p != q ? (p < q ? 1 : -1) : x->order - y->order;
}

static void read_list(int k, FILE *f)
{
    char line[1024], nm[300];
    int head = 1;
    while (fgets(line, sizeof line, f)) {
        if (head) { head = 0; continue; }
        line[strcspn(line, "\r\n")] = 0;
        char *c[4] = { line, (char *)"", (char *)"", (char *)"" };
        for (int i = 1; i < 4 && c[i - 1]; i++) {
            char *q = strchr(c[i - 1], ',');
            if (!q) break;
            *q = 0;
            c[i] = q + 1;
        }
        if (!atoi(c[0])) continue;
        L[k].it = realloc(L[k].it, sizeof(ListItem) * (size_t)(L[k].n + 1));
        ListItem *it = &L[k].it[L[k].n++];
        it->num = atoi(c[0]);
        it->des = copy_n(c[1], strlen(c[1]));
        it->names = copy_n(c[2], strlen(c[2]));
        snprintf(it->type, sizeof it->type, "%s", c[3]);
        for (char *p = c[2]; *p;) {
            size_t n = strcspn(p, ";");
            char *one = copy_n(p, n);
            lists_norm(one, nm, sizeof nm);
            free(one);
            if (strlen(nm) >= 3) {
                N[k] = realloc(N[k], sizeof(Name) * (size_t)(NN[k] + 1));
                N[k][NN[k]] = (Name){ copy_n(nm, strlen(nm)), it->num, NN[k] };
                NN[k]++;
            }
            p += n + (p[n] == ';');
        }
    }
    if (NN[k]) qsort(N[k], (size_t)NN[k], sizeof(Name), longer);
}

int lists_load(const char *dir)
{
    int ok = 1;
    for (int k = 0; k < LS_N; k++) {
        if (L[k].n) continue;
        char p[1200];
        snprintf(p, sizeof p, "%s/%s", dir, FILES[k]);
        FILE *f = fopen(p, "rb");
        if (!f) { ok = 0; continue; }
        read_list(k, f);
        fclose(f);
        ok &= L[k].n > 0;
    }
    return ok;
}

const ObsList *lists_get(int list) { return &L[list]; }

const ListItem *lists_item(int list, int num)
{
    for (int i = 0; i < L[list].n; i++) if (L[list].it[i].num == num) return &L[list].it[i];
    return NULL;
}

char *lists_label(int list, int num, int other, char *out, size_t n)
{
    const ListItem *it = lists_item(list, num);
    size_t k = 0;
    out[0] = 0;
    if (*PREFIX[list]) k = (size_t)snprintf(out, n, "%s %d", PREFIX[list], num);
    if (!it) return out;
    const char *nm = it->names, *d = strchr(it->des, ';'), *sep = k ? " · " : "";
    if (other && (list == LS_MESSIER || list == LS_CALDWELL || list == LS_LUNAR) && strchr(nm, ';')) nm = strchr(nm, ';') + 1;
    if (*nm) snprintf(out + k, n - k, "%s%.*s", sep, (int)strcspn(nm, ";"), nm);
    else if (d) {                                                   /* NGC1976 → NGC 1976 */
        size_t a = 0, e = strcspn(++d, ";");
        while (a < e && isalpha((unsigned char)d[a])) a++;
        snprintf(out + k, n - k, "%s%.*s %.*s", sep, (int)a, d, (int)(e - a), d + a);
    }
    return out;
}

/* ------------------------------------------------------------------ reconocer */
static int add_hit(ListHit *out, int k, int max, int list, int num)
{
    for (int i = 0; i < k; i++) if (out[i].list == list && out[i].num == num) return k;
    if (k < max) out[k++] = (ListHit){ list, num };
    return k;
}

static int by_designation(const char *des, int moon, ListHit *out, int k, int max)
{
    size_t n = strlen(des);
    for (int l = 0; l < LS_N; l++) {
        if ((l == LS_LUNAR) != moon) continue;
        for (int i = 0; i < L[l].n; i++)
            for (const char *p = L[l].it[i].des; *p;) {
                size_t m = strcspn(p, ";");
                if (m == n && !strncasecmp(p, des, n)) k = add_hit(out, k, max, l, L[l].it[i].num);
                p += m + (p[m] == ';');
            }
    }
    return k;
}

/* «M 42», «Messier 42», «NGC 1976», «Caldwell 80», «Mel 22», «L 5»…: una palabra (o dos) y el número, pegado o no. */
static int designations(const char *norm, int moon, ListHit *out, int k, int max)
{
    static const struct { const char *word, *pre; int digits, lunar; } D[] = { { "m", "M", 3, 0 }, { "messier", "M", 3, 0 }, { "ngc", "NGC", 4, 0 },
        { "ic", "IC", 4, 0 }, { "c", "C", 3, 0 }, { "caldwell", "C", 3, 0 }, { "mel", "MEL", 3, 0 }, { "melotte", "MEL", 3, 0 }, { "sh2", "SH2-", 3, 0 },
        { "sh 2", "SH2-", 3, 0 }, { "wnc", "WNC", 2, 0 }, { "winnecke", "WNC", 2, 0 }, { "l", "L", 3, 1 }, { "lunar", "L", 3, 1 } };
    for (const char *p = norm; *p;) {
        for (size_t i = 0; i < sizeof D / sizeof *D; i++) {
            size_t n = strlen(D[i].word);
            if (strncmp(p, D[i].word, n) || (D[i].lunar && !moon)) continue;
            const char *q = p + n + (p[n] == ' ');
            size_t d = strspn(q, "0123456789");
            if (!d || d > (size_t)D[i].digits || (q[d] && q[d] != ' ')) continue;
            char b[24];
            snprintf(b, sizeof b, "%s%d", D[i].pre, atoi(q));
            k = by_designation(b, moon, out, k, max);
        }
        p += strcspn(p, " ");
        p += *p == ' ';
    }
    return k;
}

int lists_match(const char *object, const char *cat, ListHit *out, int max)
{
    char t[600], nm[320];
    int moon = !strcmp(cat, "moon"), k = 0;
    lists_norm(object, t + 1, sizeof t - 2);
    t[0] = ' ';
    if (!t[1]) return moon ? add_hit(out, 0, max, LS_LUNAR, 1) : 0;
    static const char *const NONE[] = { "planet", "sun", "comet", "meteor", "satellite" };
    for (int i = 0; i < 5; i++) if (!strcmp(cat, NONE[i])) return 0;
    k = designations(t + 1, moon, out, k, max);
    if (moon) k = add_hit(out, k, max, LS_LUNAR, 1);                /* cualquier observación de la Luna es L 1 */
    strcat(t, " ");
    int dbl = !strcmp(cat, "double") || !strcmp(cat, "star"), deep = !moon && !dbl;
    int any = deep && strcmp(cat, "cluster") && strcmp(cat, "nebula") && strcmp(cat, "galaxy");
    const int use[LS_N] = { deep, deep, moon, dbl || any, dbl || any };
    for (int l = 0; l < LS_N; l++) {
        if (!use[l]) continue;
        for (int i = 0; i < NN[l]; i++) {
            snprintf(nm, sizeof nm, " %s ", N[l][i].text);
            if (strstr(t, nm)) { k = add_hit(out, k, max, l, N[l][i].num); break; }
        }
    }
    return k;
}

const char *lists_type(const char *object, const char *cat)
{
    ListHit h[16];
    int n = *object ? lists_match(object, cat, h, 16) : 0;
    for (int i = 0; i < n; i++) {
        const ListItem *it = lists_item(h[i].list, h[i].num);
        if (it && it->type[0]) return it->type;
    }
    return "";
}

/* ------------------------------------------------------------------ el avance */
typedef struct { ListMark m; int order; } Event;

static int by_time(const void *a, const void *b)
{
    const Event *x = a, *y = b;
    return x->m.time < y->m.time ? -1 : x->m.time > y->m.time ? 1 : x->order - y->order;
}

static void push(Event **e, int *n, int *cap, const ListMark *m)
{
    if (*n == *cap) *e = realloc(*e, sizeof **e * (size_t)(*cap = *cap ? 2 * *cap : 64));
    (*e)[*n] = (Event){ *m, *n };
    ++*n;
}

static void manual_read(const char *path, Event **e, int *n, int *cap)
{
    JVal *a = json_load(path);
    for (int i = 0; json_is(a, J_ARR) && i < a->n; i++) {
        const JVal *o = json_at(a, i);
        ListMark m;
        memset(&m, 0, sizeof m);
        const char *key = json_str(json_get(o, "list"), "");
        for (m.list = 0; m.list < LS_N && strcmp(LS_KEYS[m.list], key); m.list++) {}
        m.num = (int)json_num(json_get(o, "num"), 0);
        m.time = (long long)json_num(json_get(o, "time"), 0);
        snprintf(m.session, sizeof m.session, "%s", json_str(json_get(o, "session"), ""));
        if (m.list < LS_N && m.num > 0) push(e, n, cap, &m);
    }
    json_free(a);
}

const ListMark *lists_seen(const ListProgress *p, int list, int num)
{
    for (int i = 0; i < p->n; i++) if (p->m[i].list == list && p->m[i].num == num) return &p->m[i];
    return NULL;
}

void lists_progress(const LogSession *s, int n, const char *dir, ListProgress *p)
{
    Event *e = NULL;
    int ne = 0, cap = 0;
    char path[1100];
    memset(p, 0, sizeof *p);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < s[i].ne; j++) {
            const LogEntry *x = &s[i].e[j];
            ListHit h[16];
            if (strcmp(x->type, "obs")) continue;
            const char *cat = log_get(x, "category");
            int k = lists_match(log_get(x, "object"), *cat ? cat : "other", h, 16);
            for (int q = 0; q < k; q++) {
                ListMark m = { h[q].list, h[q].num, x->time, "", "", 0 };
                snprintf(m.session, sizeof m.session, "%s", s[i].id);
                snprintf(m.entry, sizeof m.entry, "%s", x->id);
                push(&e, &ne, &cap, &m);
            }
        }
    snprintf(path, sizeof path, "%s/lists_manual.json", dir);
    manual_read(path, &e, &ne, &cap);
    if (ne) qsort(e, (size_t)ne, sizeof *e, by_time);
    p->m = malloc(sizeof *p->m * (size_t)(ne + 1));
    for (int i = 0; i < ne; i++) {
        if (lists_seen(p, e[i].m.list, e[i].m.num)) continue;
        p->m[p->n] = e[i].m;
        p->m[p->n++].count = ++p->count[e[i].m.list];
    }
    free(e);
}

void lists_progress_free(ListProgress *p) { free(p->m); memset(p, 0, sizeof *p); }

static int manual_write(const char *dir, const Event *e, int n)
{
    char p[1100], t[1110];
    snprintf(p, sizeof p, "%s/lists_manual.json", dir);
    snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    int k = 0;
    fputs("[", f);
    for (int i = 0; i < n; i++) {
        if (e[i].m.time <= 0) continue;
        fprintf(f, "%s\n {\"list\": \"%s\", \"num\": %d, \"time\": %lld", k++ ? "," : "", LS_KEYS[e[i].m.list], e[i].m.num, e[i].m.time);
        /* de qué sesión, solo si es un id de los que escriben las apps */
        if (e[i].m.session[0] && !e[i].m.session[strspn(e[i].m.session, "0123456789abcdefABCDEF-")]) fprintf(f, ", \"session\": \"%s\"", e[i].m.session);
        fputs("}", f);
    }
    fputs("\n]\n", f);
    int ok = !ferror(f);
    if (fclose(f)) ok = 0;
    if (ok && rename(t, p)) ok = 0;
    if (!ok) remove(t);
    return ok;
}

/* add: lo que se suma; de cada objeto queda la marca más vieja. */
static int merge(const char *dir, Event *add, int nadd, int list, int num)
{
    Event *e = NULL;
    int n = 0, cap = 0, k = 0;
    char p[1100];
    snprintf(p, sizeof p, "%s/lists_manual.json", dir);
    manual_read(p, &e, &n, &cap);
    for (int i = 0; i < nadd; i++) push(&e, &n, &cap, &add[i].m);
    if (n) qsort(e, (size_t)n, sizeof *e, by_time);
    for (int i = 0; i < n; i++) {
        int dupl = e[i].m.list == list && e[i].m.num == num;        /* la que se quita */
        for (int j = 0; j < k && !dupl; j++) dupl = e[j].m.list == e[i].m.list && e[j].m.num == e[i].m.num;
        if (!dupl) e[k++] = e[i];
    }
    int ok = manual_write(dir, e, k);
    free(e);
    return ok;
}

int lists_mark(const char *dir, int list, int num, long long time)
{
    Event x;
    memset(&x, 0, sizeof x);
    if (time <= 0) return merge(dir, NULL, 0, list, num);
    x.m.list = list;
    x.m.num = num;
    x.m.time = time;
    return merge(dir, &x, 1, -1, 0);
}

int lists_marks_merge(const char *dir, const char *path)
{
    Event *e = NULL;
    int n = 0, cap = 0;
    manual_read(path, &e, &n, &cap);
    int ok = !n || merge(dir, e, n, -1, 0);
    free(e);
    return ok;
}
