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
        snprintf(t->scope, sizeof t->scope, "%s", json_str(json_get(o, "instrument"), ""));
        snprintf(t->session, sizeof t->session, "%s", json_str(json_get(o, "session"), ""));
        snprintf(t->entry, sizeof t->entry, "%s", json_str(json_get(o, "entry"), ""));
        t->time = (long long)json_num(json_get(o, "time"), 0);
        t->done = (long long)json_num(json_get(o, "done"), 0);
        t->told = json_bool(json_get(o, "told"), 0);
    }
    json_free(a);
    sort(l);
}

static void put(FILE *f, const char *key, const char *s)
{
    if (!*s) return;
    fprintf(f, ", \"%s\": \"", key);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') fputc('\\', f);
        fputc((unsigned char)*s < 0x20 ? ' ' : *s, f);
    }
    fputc('"', f);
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
        put(f, "instrument", q->scope);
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

Task *tasks_add(TaskList *l, const char *text, const char *scope, long long time)
{
    char id[12];
    LogEntry e;                                 /* el mismo tipo de id que las entradas */
    log_entry_init(&e, "note", time);
    snprintf(id, sizeof id, "%.11s", e.id);
    log_entry_free(&e);
    Task *t = push(l);
    memcpy(t->id, id, sizeof id);
    snprintf(t->text, sizeof t->text, "%s", text);
    snprintf(t->scope, sizeof t->scope, "%s", scope);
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
