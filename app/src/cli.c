/* Observatorium — la línea de comandos: los lugares, la noche y pedir el pronóstico.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "cli.h"
#include "app.h"
#include "i18n.h"
#include "net.h"
#include "version.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const ACTS[] = { "--places", "--forecast", "--update", "--clock", "--log", "--log-export", "--log-import", "--version", "--help", "-h", NULL };

int cli_wanted(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
        for (int k = 0; ACTS[k]; k++) if (!strcmp(argv[i], ACTS[k])) return 1;
    return 0;
}

static void usage(void)
{
    printf(_("Uso: observatorium [opción]\n"
             "  (sin opciones)       abre la ventana\n"
             "  --places             los lugares del perfil compartido\n"
             "  --forecast [LUGAR]   el último pronóstico guardado (por omisión, el lugar por defecto)\n"
             "  --update             pide el pronóstico de todos los lugares y lo guarda\n"
             "  --clock              la hora y el desvío del reloj de la PC contra UTC, por NTP\n"
             "  --log                las sesiones de la bitácora\n"
             "  --log-export ARCHIVO todas las sesiones en un ZIP, el respaldo de Observing Log\n"
             "  --log-import ARCHIVO suma las sesiones y adendas nuevas de un ZIP; no reemplaza ninguna\n"
             "  --version, --help\n"));
}

typedef struct { GMainLoop *loop; int r, saved; } Up;

static void done(UpdateResult r, int saved, gpointer d)
{
    Up *u = d;
    u->r = r;
    u->saved = saved;
    g_main_loop_quit(u->loop);
}

static int update(const SasProfile *p)
{
    if (p->nsites < 1) { fprintf(stderr, "%s\n", _("No hay lugares en el perfil: agregá uno desde la ventana.")); return 1; }
    Up u = { g_main_loop_new(NULL, FALSE), 0, 0 };
    update_start(p, 0, done, &u);
    g_main_loop_run(u.loop);
    g_main_loop_unref(u.loop);
    if (u.r == UP_NO_TOOL) fprintf(stderr, "%s\n", _("Hace falta curl o wget para pedir el pronóstico."));
    else if (u.r == UP_NO_NET) fprintf(stderr, "%s\n", _("El servidor del pronóstico no respondió."));
    else if (u.r == UP_NO_TILE) fprintf(stderr, "%s\n", _("El servicio no tiene pronóstico para tus lugares."));
    else if (!u.saved) printf("%s\n", _("El pronóstico ya está al día."));
    else printf(ngettext("%d pronóstico nuevo guardado\n", "%d pronósticos nuevos guardados\n", (unsigned long)u.saved), u.saved);
    return u.r == UP_OK || u.r == UP_CURRENT ? 0 : 1;
}

static int forecast(const SasProfile *p, const char *name)
{
    int k = p->current;
    if (name) {
        for (k = p->nsites - 1; k >= 0; k--)
            if (!g_ascii_strcasecmp(p->sites[k].name, name) || !strcmp(p->sites[k].id, name)) break;
        if (k < 0) { fprintf(stderr, _("No hay ningún lugar «%s» en el perfil.\n"), name); return 1; }
    }
    if (k < 0) { fprintf(stderr, "%s\n", _("No hay lugares en el perfil: agregá uno desde la ventana.")); return 1; }
    const SasSite *s = &p->sites[k];
    Forecast *f = g_new(Forecast, 1);
    FcNight n[MAX_NIGHTS];
    if (!fc_load_last(app_user_dir(), s, f)) {
        fprintf(stderr, _("Todavía no hay pronóstico guardado de %s: observatorium --update\n"), s->name);
        g_free(f);
        return 1;
    }
    int nn = fc_nights(f, n, MAX_NIGHTS), i = fc_tonight(f, n, nn, sas_jd_now());
    char *sk = sky_text(&f->sky);
    printf(_("%s · pronóstico con los datos de las %s UTC\n%s\n"), s->name, f->cycle, sk);
    g_free(sk);
    for (; i >= 0 && i < nn; i++) {
        char d[32], *t = night_text(f, &n[i], s, 0);
        fmt_local(s, f->h[n[i].first].jd - 0.5, "day"   /* la fecha del atardecer */, d, sizeof d);
        printf(_("\nNoche del %s\n%s\n"), d, t);
        g_free(t);
    }
    g_free(f);
    return 0;
}

/* 0: en hora; 1: no contestó nadie; 2: a más de medio segundo */
static int clock_cli(void)
{
    char loc[48], utc[24];
    SntpSample s;
    int ok = sntp_measure(&s);
    clock_times(sntp_now(), loc, sizeof loc, utc, sizeof utc);
    printf("%s · %s\n", loc, utc);
    if (!ok) { fprintf(stderr, "%s\n", _("No contestó ningún servidor de hora: no hay conexión, o la red bloquea NTP (UDP 123).")); return 1; }
    char *t = clock_offset_text(&s, 0);
    printf(_("El reloj de la PC %s, por NTP (%s)\n"), t, s.server);
    g_free(t);
    clock_log(&s);
    if (fabs(s.offset) <= SNTP_ALERT) return 0;
    fprintf(stderr, "%s\n", _("El reloj de la PC está a más de medio segundo de UTC: conviene ponerlo en hora antes de medir."));
    return 2;
}

static int log_cli(void)
{
    LogSession *s;
    int n = log_list(app_user_dir(), &s);
    for (int i = 0; i < n; i++) {
        char t[24];
        sas_fmt_iso(log_jd(s[i].started), t, sizeof t, ' ');
        printf("%s  %s UTC  %-9s %3d  %s%s%s\n", s[i].id, t, s[i].finished ? _("sellada") : _("abierta"), s[i].ne, s[i].name, *s[i].place ? " · " : "", s[i].place);
    }
    if (!n) printf("%s\n", _("Todavía no hay sesiones en la bitácora."));
    log_list_free(s, n);
    return 0;
}

static int log_import_cli(const char *path)
{
    LogImport im;
    int fresh = 0, add = 0, same = 0, bad = 0;
    if (!log_import_open(&im, app_user_dir(), path)) { fprintf(stderr, _("«%s» no es un respaldo de bitácoras, o está dañado.\n"), path); return 1; }
    for (int i = 0; i < im.n; i++) {
        int r = log_import_apply(&im, app_user_dir(), i, 0);
        if (r < 0) bad++;
        else if (!r) same++;
        else if (im.it[i].kind == LI_ADDENDA) add += im.it[i].fresh;
        else fresh++;
        if (im.it[i].kind == LI_ASK) fprintf(stderr, _("«%s» está abierta acá y es distinta: importala desde la ventana para elegir.\n"), im.it[i].s.name);
    }
    char p[1000];
    snprintf(p, sizeof p, "%s/lists_manual.json", im.tmp);
    if (im.marks && !lists_marks_merge(app_user_dir(), p)) bad++;
    log_import_close(&im);
    printf(_("Importado: %d bitácoras y %d adendas. Sin cambios: %d.\n"), fresh, add, same);
    if (bad) fprintf(stderr, _("No se pudo guardar en %s.\n"), app_user_dir());
    return bad != 0;
}

int cli_run(int argc, char **argv)
{
    Settings st;
    settings_load(&st);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); return 0; }
        if (!strcmp(argv[i], "--version")) { printf("Observatorium %s\n", OB_VERSION); return 0; }
        if (!strcmp(argv[i], "--clock")) return clock_cli();
        if (!strcmp(argv[i], "--log")) return log_cli();
        if (!strcmp(argv[i], "--log-export") && i + 1 < argc) {
            if (log_export(app_user_dir(), argv[i + 1], NULL, 0, NULL, 0)) return 0;
            fprintf(stderr, _("No se pudo escribir «%s».\n"), argv[i + 1]);
            return 1;
        }
        if (!strcmp(argv[i], "--log-import") && i + 1 < argc) return log_import_cli(argv[i + 1]);
        if (!strcmp(argv[i], "--update")) return update(&st.profile);
        if (!strcmp(argv[i], "--forecast")) return forecast(&st.profile, i + 1 < argc ? argv[i + 1] : NULL);
        if (!strcmp(argv[i], "--places")) {
            for (int k = 0; k < st.profile.nsites; k++) {
                const SasSite *s = &st.profile.sites[k];
                printf("%c %-24s %9.4f %10.4f %5.0f m  %s\n", k == st.profile.current ? '*' : ' ', s->name, s->lat, s->lon, s->height, s->tz);
            }
            return 0;
        }
    }
    usage();
    return 1;
}
