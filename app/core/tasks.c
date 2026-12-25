/* Observatorium — las tareas de la noche (ver tasks.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "tasks.h"
#include "gettext.h"
#include "json.h"
#include "logbook.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "sas_compat.h"

static int by_time(const void *a, const void *b)
{
    const Task *x = a, *y = b;
    return x->time < y->time ? -1 : x->time > y->time ? 1 : strcmp(x->id, y->id);
}

static void sort(TaskList *l) { if (l->n) qsort(l->t, (size_t)l->n, sizeof *l->t, by_time); }

static Task *push(TaskList *l)
{
    l->t = realloc(l->t, sizeof *l->t * (size_t)(l->n + 1));
    memset(&l->t[l->n], 0, sizeof *l->t);
    return &l->t[l->n++];
}

void tasks_load(TaskList *l, const char *dir)
{
    char p[1100];
    memset(l, 0, sizeof *l);
    snprintf(p, sizeof p, "%s/tareas.json", dir);
    JVal *a = json_load(p);
    for (int i = 0; json_is(a, J_ARR) && i < a->n; i++) {
        const JVal *o = json_at(a, i);
        const char *id = json_str(json_get(o, "id"), ""), *text = json_str(json_get(o, "text"), "");
        if (!*id || !*text || tasks_find(l, id)) continue;
        Task *t = push(l);
        snprintf(t->id, sizeof t->id, "%s", id);
        snprintf(t->text, sizeof t->text, "%s", text);
        const JVal *in = json_get(o, "instruments");
        snprintf(t->scopes, sizeof t->scopes, "%s", json_str(json_get(o, "instrument"), ""));       /* como se guardaba al principio */
        for (int k = 0; json_is(in, J_ARR) && k < in->n; k++) {
            size_t z = strlen(t->scopes);
            const char *s = json_str(json_at(in, k), "");
            if (*s && z + strlen(s) + 2 < sizeof t->scopes) snprintf(t->scopes + z, sizeof t->scopes - z, "%s%s", z ? "\n" : "", s);
        }
        t->timer = strcmp(json_str(json_get(o, "kind"), "reminder"), "task") != 0;
        t->keep = json_bool(json_get(o, "log"), 1);
        snprintf(t->session, sizeof t->session, "%s", json_str(json_get(o, "session"), ""));
        snprintf(t->entry, sizeof t->entry, "%s", json_str(json_get(o, "entry"), ""));
        t->time = (long long)json_num(json_get(o, "time"), 0);
        t->done = (long long)json_num(json_get(o, "done"), 0);
        t->told = json_bool(json_get(o, "told"), 0);
    }
    json_free(a);
    sort(l);
}

static void put_str(FILE *f, const char *s, size_t n)
{
    fputc('"', f);
    for (; n && *s; s++, n--) {
        if (*s == '"' || *s == '\\') fputc('\\', f);
        fputc((unsigned char)*s < 0x20 ? ' ' : *s, f);
    }
    fputc('"', f);
}

static void put(FILE *f, const char *key, const char *s)
{
    if (!*s) return;
    fprintf(f, ", \"%s\": ", key);
    put_str(f, s, strlen(s));
}

int tasks_save(const TaskList *l, const char *dir)
{
    char p[1100], t[1110];
    long long old = ((long long)time(NULL) - 60 * 86400LL) * 1000;
    int k = 0;
    mkdir(dir, 0755);
    snprintf(p, sizeof p, "%s/tareas.json", dir);
    snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    fputs("[", f);
    for (int i = 0; i < l->n; i++) {
        const Task *q = &l->t[i];
        if (q->time < old) continue;
        fprintf(f, "%s\n {\"time\": %lld", k++ ? "," : "", q->time);
        put(f, "id", q->id);
        put(f, "text", q->text);
        put(f, "kind", q->timer ? "reminder" : "task");
        fprintf(f, ", \"log\": %s", q->keep ? "true" : "false");
        if (q->scopes[0]) {
            fputs(", \"instruments\": [", f);
            for (const char *s = q->scopes; *s;) {
                size_t z = strcspn(s, "\n");
                put_str(f, s, z);
                s += z + (s[z] == '\n');
                if (*s) fputs(", ", f);
            }
            fputs("]", f);
        }
        put(f, "session", q->session);
        put(f, "entry", q->entry);
        if (q->done) fprintf(f, ", \"done\": %lld", q->done);
        if (q->told) fputs(", \"told\": true", f);
        fputs("}", f);
    }
    fputs("\n]\n", f);
    int ok = !ferror(f);
    if (fclose(f)) ok = 0;
    if (ok && rename(t, p)) ok = 0;
    if (!ok) remove(t);
    return ok;
}

void tasks_free(TaskList *l) { free(l->t); memset(l, 0, sizeof *l); }

Task *tasks_find(TaskList *l, const char *id)
{
    for (int i = 0; i < l->n; i++) if (!strcmp(l->t[i].id, id)) return &l->t[i];
    return NULL;
}

Task *tasks_add(TaskList *l, const char *text, int timer, long long time)
{
    char id[12];
    LogEntry e;                                 /* el mismo tipo de id que las entradas */
    log_entry_init(&e, "note", time);
    snprintf(id, sizeof id, "%.11s", e.id);
    log_entry_free(&e);
    Task *t = push(l);
    memcpy(t->id, id, sizeof id);
    snprintf(t->text, sizeof t->text, "%s", text);
    t->timer = t->keep = timer;
    t->time = time;
    sort(l);
    return tasks_find(l, id);
}

void tasks_remove(TaskList *l, const char *id)
{
    Task *t = tasks_find(l, id);
    if (!t) return;
    memmove(t, t + 1, sizeof *t * (size_t)(l->t + l->n - t - 1));
    l->n--;
}

void tasks_move(TaskList *l, const char *id, long long time)
{
    Task *t = tasks_find(l, id);
    if (!t) return;
    t->time = time;
    t->told = 0;
    sort(l);
}

int tasks_is_of(const Task *t, const char *scope)
{
    size_t n = strlen(scope);
    if (!t->scopes[0] || !n) return 1;
    for (const char *s = t->scopes; *s;) {
        size_t z = strcspn(s, "\n");
        if (z == n && !strncmp(s, scope, n)) return 1;
        s += z + (s[z] == '\n');
    }
    return 0;
}

const Task *tasks_next(const TaskList *l, long long now)
{
    for (int i = 0; i < l->n; i++) if (!l->t[i].done && l->t[i].time > now) return &l->t[i];
    return NULL;
}

char *tasks_in(long long left, char *out, int n)
{
    long long m = (left + 59999) / 60000;
    size_t z = (size_t)n;
    if (left < 60000) snprintf(out, z, "%s", _("en menos de un minuto"));
    else if (m < 60) snprintf(out, z, _("en %lld min"), m);
    else snprintf(out, z, _("en %lld h %02lld min"), m / 60, m % 60);
    return out;
}

char *tasks_countdown(long long left, char *out, int n)
{
    long long s = left >= 0 ? (left + 999) / 1000 : -left / 1000, m = s / 60;
    size_t z = (size_t)n;
    if (left > 0 && m >= 60) snprintf(out, z, _("faltan %lld h %02lld min"), m / 60, m % 60);
    else if (left > 0) snprintf(out, z, _("faltan %lld:%02lld"), m, s % 60);
    else if (s < 60) snprintf(out, z, "%s", _("¡ahora!"));
    else if (m < 60) snprintf(out, z, _("hace %lld min"), m);
    else snprintf(out, z, _("hace %lld h %02lld min"), m / 60, m % 60);
    return out;
}
