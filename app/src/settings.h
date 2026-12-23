/* Observatorium — preferencias (~/.config/observatorium/desktop.ini), el perfil compartido y las carpetas.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_SETTINGS_H
#define OB_SETTINGS_H

#include "../core/profile.h"

/* El pronóstico al abrir: nada se conecta sin que el usuario lo pida o lo acepte. */
enum { AT_START_NEVER = 0, AT_START_ASK = 1, AT_START_AUTO = 2 };

typedef struct {
    int splash, classic_theme, night, at_start, clock_at_start;
    SasProfile profile;                 /* ~/.config/sculptor-astro-soft/profile.json, el de toda la familia */
} Settings;

void settings_load(Settings *s);
void settings_save(const Settings *s);          /* solo desktop.ini */
/* Cambios al perfil: begin lo vuelve a leer (otra app pudo cambiarlo); se edita s->profile; commit lo guarda.
 * 1 si se pudo. */
void settings_profile_begin(Settings *s);
int  settings_profile_commit(Settings *s);

const char *app_datadir(void);                  /* los datos incluidos: mapas, temas, fuentes */
const char *app_user_dir(void);                 /* ~/.local/share/observatorium */
const char *app_cache_dir(void);                /* ~/.cache/observatorium */

/* La diferencia de la hora local de un lugar con UTC (h) en jd. */
double site_offset(const SasSite *s, double jd);

#endif
