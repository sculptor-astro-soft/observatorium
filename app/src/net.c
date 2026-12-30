/* Observatorium — bajar y archivar el pronóstico (ver net.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "net.h"
#include "version.h"
#include "../core/forecast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../core/sas_compat.h"

#define AGENT "Observatorium/" OB_VERSION " (sculptor-astro.net)"

/* ------------------------------------------------------------------ la cola */
typedef struct { char *url, *dest, *tmp; NetDone done; gpointer data; } Job;
static GQueue queue = G_QUEUE_INIT;
static Job *busy;

static void next(void);

static void job_free(Job *j) { g_free(j->url); g_free(j->dest); g_free(j->tmp); g_free(j); }

static void finish(Job *j, int ok)
{
    struct stat st;
    ok = ok && stat(j->tmp, &st) == 0 && st.st_size > 0 && rename(j->tmp, j->dest) == 0;
    if (!ok) unlink(j->tmp);
    busy = NULL;
    if (j->done) j->done(j->dest, ok, j->data);
    job_free(j);
    next();
}

static void on_child(GPid pid, gint status, gpointer p)
{
    g_spawn_close_pid(pid);
    finish(p, WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static gboolean on_failed(gpointer p) { finish(p, 0); return FALSE; }

static int have_tool(void)
{
    char *c = g_find_program_in_path("curl"), *w = c ? NULL : g_find_program_in_path("wget");
    int ok = c || w;
    g_free(c);
    g_free(w);
    return ok;
}

static gboolean spawn(char **argv, GPid *pid)
{
#ifdef _WIN32
    void *proc = NULL;
    if (sas_spawn_bg(argv, 0, &proc) != 0) return FALSE;
    *pid = proc;
    return TRUE;
#else
    return g_spawn_async(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_STDOUT_TO_DEV_NULL |
                         G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, pid, NULL);
#endif
}

/* El servidor guarda los mosaicos en gzip: pedirlos así es bajar cuatro veces menos. No todo curl trae zlib. */
static int curl_gzip(const char *curl)
{
    static int yes = -1;
#ifdef _WIN32
    yes = 0;
#endif
    if (yes < 0) {
        char *argv[] = { (char *)curl, "--version", NULL }, *out = NULL;
        yes = g_spawn_sync(NULL, argv, NULL, G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, &out, NULL, NULL, NULL) && out && strstr(out, "libz");
        g_free(out);
    }
    return yes;
}

static void next(void)
{
    if (busy || !(busy = g_queue_pop_head(&queue))) return;
    Job *j = busy;
    char *curl = g_find_program_in_path("curl"), *wget = curl ? NULL : g_find_program_in_path("wget");
    const char *c[] = { curl, "-fsSL", "-A", AGENT, "--connect-timeout", "15", "--max-time", "60", "-o", j->tmp, j->url,
                        curl && curl_gzip(curl) ? "--compressed" : NULL, NULL };
    const char *w[] = { wget, "-q", "-U", AGENT, "-T", "30", "-t", "1", "-O", j->tmp, j->url, NULL };
    GPid pid;
    if ((curl || wget) && spawn((char **)(curl ? c : w), &pid)) g_child_watch_add(pid, on_child, j);
    else g_idle_add(on_failed, j);
    g_free(curl);
    g_free(wget);
}

void net_get(const char *url, const char *dest, NetDone done, gpointer data)
{
    Job *j = g_new0(Job, 1);
    char *dir = g_path_get_dirname(dest);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);
    j->url = g_strdup(url);
    j->dest = g_strdup(dest);
    j->tmp = g_strdup_printf("%s.%d.part", dest, (int)getpid());
    j->done = done;
    j->data = data;
    g_queue_push_tail(&queue, j);
    next();
}

/* ------------------------------------------------------------------ la caché */
char *tile_cache_path(const char *cycle, double lat, double lon)
{
    int la, lo;
    fc_cell(lat, lon, &la, &lo);
    return g_strdup_printf("%s/mosaicos/%s/t_%d_%d.json", app_cache_dir(), cycle, la, lo);
}

static char *latest_path(void) { return g_build_filename(app_cache_dir(), "latest.json", NULL); }

int cached_cycle(char out[12])
{
    char *p = latest_path();
    int ok = fc_latest_cycle(p, out);
    g_free(p);
    return ok;
}

/* De los mosaicos bajados queda solo el último ciclo (lo que importa ya está archivado). */
static void clean_cache(const char *keep)
{
    char *d = g_build_filename(app_cache_dir(), "mosaicos", NULL);
    GDir *g = g_dir_open(d, 0, NULL);
    const char *name;
    while (g && (name = g_dir_read_name(g)))
        if (strlen(name) == 10 && strcmp(name, keep)) {
            char *p = g_build_filename(d, name, NULL);
            sas_rmtree(p);
            g_free(p);
        }
    if (g) g_dir_close(g);
    g_free(d);
}

/* ------------------------------------------------------------------ la actualización */
static struct {
    int running, force, place, k, ncycles, saved, got_latest, missing, n;
    char (*list)[12];                   /* los ciclos que nombra latest.json, del más nuevo al más viejo */
    char *out;                          /* por lugar: el servicio no tiene su mosaico */
    SasSite *site;                      /* copia: el perfil puede cambiar mientras tanto */
    char latest[12], cycle[12];
    UpdateDone done;
    gpointer data;
} U;

static void step(void);

static void end(UpdateResult r)
{
    UpdateDone done = U.done;
    gpointer data = U.data;
    int saved = U.saved;
    if (U.latest[0]) clean_cache(U.latest);
    g_free(U.site);
    g_free(U.list);
    g_free(U.out);
    memset(&U, 0, sizeof U);
    if (done) done(r, saved, data);
}

/* Archiva un mosaico para todos los lugares de ese grado que no lo tengan. */
static int keep_tile(const char *path)
{
    JVal *t = json_load(path);
    int any = 0, la, lo, la0, lo0;
    if (!t) return 0;
    fc_cell(U.site[U.place].lat, U.site[U.place].lon, &la0, &lo0);
    for (int i = 0; i < U.n; i++) {
        fc_cell(U.site[i].lat, U.site[i].lon, &la, &lo);
        if (la != la0 || lo != lo0) continue;
        int had = fc_archived(app_user_dir(), &U.site[i], U.cycle);
        if ((!had || (U.force && !U.k)) && fc_archive(app_user_dir(), &U.site[i], t)) { any = 1; U.saved += !had; }
        else if (had) any = 1;
    }
    json_free(t);
    return any;
}

static void on_tile(const char *dest, int ok, gpointer d)
{
    ok = ok && keep_tile(dest);
    if (!U.k && ok) U.got_latest = 1;
    if (!U.k && !ok) {
        /* si no está en el último, no se insiste con ese grado en los anteriores */
        int la, lo, la0, lo0;
        U.missing = 1;
        fc_cell(U.site[U.place].lat, U.site[U.place].lon, &la0, &lo0);
        for (int i = 0; i < U.n; i++) {
            fc_cell(U.site[i].lat, U.site[i].lon, &la, &lo);
            if (la == la0 && lo == lo0) U.out[i] = 1;
        }
    }
    U.place++;
    step();
}

static void step(void)
{
    for (;;) {
        if (U.place >= U.n) {
            U.place = 0;
            if (++U.k >= U.ncycles) {
                end(U.missing && !U.got_latest ? UP_NO_TILE : U.saved || U.force ? UP_OK : UP_CURRENT);
                return;
            }
            snprintf(U.cycle, sizeof U.cycle, "%s", U.list[U.k]);
        }
        if (U.out[U.place]) { U.place++; continue; }
        const SasSite *s = &U.site[U.place];
        if ((U.force && !U.k) || !fc_archived(app_user_dir(), s, U.cycle)) {
            char url[700];
            char *dest = tile_cache_path(U.cycle, s->lat, s->lon);
            fc_tile_url(U.cycle, s->lat, s->lon, url, sizeof url);
            net_get(url, dest, on_tile, NULL);
            g_free(dest);
            return;
        }
        if (!U.k) U.got_latest = 1;
        U.place++;
    }
}

static void on_latest(const char *dest, int ok, gpointer d)
{
    U.ncycles = ok ? fc_latest_cycles(dest, U.list, FC_MAX_CYCLES) : 0;
    if (!U.ncycles) { end(UP_NO_NET); return; }
    snprintf(U.latest, sizeof U.latest, "%s", U.list[0]);
    snprintf(U.cycle, sizeof U.cycle, "%s", U.latest);
    step();
}

static gboolean no_tool(gpointer d) { end(UP_NO_TOOL); return FALSE; }

int update_running(void) { return U.running; }

int update_start(const SasProfile *p, int force, UpdateDone done, gpointer data)
{
    if (U.running || p->nsites < 1) return 0;
    memset(&U, 0, sizeof U);
    U.running = 1;
    U.force = force;
    U.done = done;
    U.data = data;
    U.n = p->nsites;
    U.site = g_memdup(p->sites, (guint)(sizeof *p->sites * (size_t)p->nsites));
    U.list = g_malloc0(sizeof *U.list * FC_MAX_CYCLES);
    U.out = g_malloc0((gsize)U.n);
    if (!have_tool()) { g_idle_add(no_tool, NULL); return 1; }
    char url[600], *dest = latest_path();
    fc_latest_url(url, sizeof url);
    net_get(url, dest, on_latest, NULL);
    g_free(dest);
    return 1;
}
