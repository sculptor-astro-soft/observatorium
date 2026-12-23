/* Observatorium — preferencias, perfil compartido y carpetas (ver settings.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "settings.h"

#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../core/sastime.h"
#include "../core/sas_compat.h"

#ifndef DATADIR
#define DATADIR "/usr/local/share/observatorium"
#endif

static char *ini_path(void)
{
    char base[700];
    return g_build_filename(sas_user_config_dir(base, sizeof base), "observatorium", "desktop.ini", NULL);
}

static int geti(GKeyFile *k, const char *key, int def)
{
    GError *e = NULL;
    int v = g_key_file_get_integer(k, "app", key, &e);
    if (e) { g_error_free(e); return def; }
    return v;
}

void settings_load(Settings *s)
{
    memset(s, 0, sizeof *s);
    s->splash = 1;
    s->at_start = AT_START_ASK;
    char *p = ini_path();
    GKeyFile *k = g_key_file_new();
    if (g_key_file_load_from_file(k, p, G_KEY_FILE_NONE, NULL)) {
        s->splash = geti(k, "splash", 1);
        s->classic_theme = geti(k, "theme", 0);
        s->night = geti(k, "night", 0);
        s->clock_at_start = geti(k, "clock_at_start", 0) != 0;
        s->at_start = geti(k, "forecast_at_start", AT_START_ASK);
        if (s->at_start < AT_START_NEVER || s->at_start > AT_START_AUTO) s->at_start = AT_START_ASK;
    }
    g_key_file_free(k);
    g_free(p);
    sas_profile_load(&s->profile, sas_profile_path());
}

void settings_save(const Settings *s)
{
    char *p = ini_path(), *dir = g_path_get_dirname(p);
    g_mkdir_with_parents(dir, 0755);
    GKeyFile *k = g_key_file_new();
    g_key_file_set_integer(k, "app", "splash", s->splash);
    g_key_file_set_integer(k, "app", "theme", s->classic_theme);
    g_key_file_set_integer(k, "app", "night", s->night);
    g_key_file_set_integer(k, "app", "forecast_at_start", s->at_start);
    g_key_file_set_integer(k, "app", "clock_at_start", s->clock_at_start);
    gsize len;
    char *data = g_key_file_to_data(k, &len, NULL);
    g_file_set_contents(p, data, (gssize)len, NULL);
    g_free(data);
    g_key_file_free(k);
    g_free(dir);
    g_free(p);
}

void settings_profile_begin(Settings *s)
{
    SasProfile fresh;
    if (sas_profile_load(&fresh, sas_profile_path())) {
        sas_profile_free(&s->profile);
        s->profile = fresh;
    } else sas_profile_free(&fresh);
}

int settings_profile_commit(Settings *s)
{
    int ok = sas_profile_save(&s->profile, sas_profile_path(), "observatorium");
    settings_profile_begin(s);
    return ok;
}

double site_offset(const SasSite *s, double jd)
{
    return s->tz[0] ? sas_utc_offset_zone(jd, s->tz) : sas_utc_offset(jd, s->tz_hours);
}

static int has_data(const char *dir)
{
    char p[1200];
    struct stat st;
    snprintf(p, sizeof p, "%s/map/world.txt", dir);
    return stat(p, &st) == 0;
}

const char *app_datadir(void)
{
    static char d[1024];
    if (d[0]) return d;
    const char *env = getenv("OBSERVATORIUM_SHARE");
    if (env && has_data(env)) { snprintf(d, sizeof d, "%s", env); return d; }
#ifndef _WIN32
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) n = readlink("/proc/curproc/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        char *up = g_path_get_dirname(exe);
        static const char *const REL[] = { "data", "../share/observatorium" };
        for (int i = 0; i < 2 && !d[0]; i++) {
            char *c = g_build_filename(up, REL[i], NULL);
            if (has_data(c)) snprintf(d, sizeof d, "%s", c);
            g_free(c);
        }
        g_free(up);
        if (d[0]) return d;
    }
#endif
    char top[700];
    if (sas_prog_dir(top, sizeof top)) snprintf(d, sizeof d, "%s\\share\\observatorium", top);
    else snprintf(d, sizeof d, "%s", DATADIR);
    return d;
}

const char *app_user_dir(void)
{
    static char d[1024];
    const char *env = getenv("OBSERVATORIUM_DATA");
    char base[700];
    if (!d[0]) {
        if (env && *env) snprintf(d, sizeof d, "%s", env);
        else snprintf(d, sizeof d, "%s/observatorium", sas_user_data_dir(base, sizeof base));
    }
    return d;
}

const char *app_cache_dir(void)
{
    static char d[1024];
    char base[700];
    if (!d[0]) snprintf(d, sizeof d, "%s/observatorium", sas_user_cache_dir(base, sizeof base));
    return d;
}
