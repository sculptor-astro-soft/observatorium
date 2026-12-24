/* Observatorium — los datos de una observación según el tipo de objeto, con los mismos códigos que Observing Log
 * (ObsDetails.kt), y la línea de texto que los resume. Sin GTK ni GLib.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_OBS_H
#define OB_OBS_H

#include <stddef.h>
#include "logbook.h"

typedef struct { const char *code, *label; } ObsOpt;        /* label (N_) */
typedef struct { const ObsOpt *o; int n; } ObsOpts;

typedef enum { OS_CATEGORY, OS_INSTRUMENT, OS_QUALITY, OS_MINUTES, OS_WITH, OS_SPLIT, OS_YESNO, OS_COLORS, OS_METHOD, OS_BRIGHT, OS_SATBRIGHT,
               OS_MODE, OS_SATELLITE, OS_ANTONIADI, OS_TRANSPARENCY, OS_PHOTO, OS_SOURCE, OS_SHOWER, OS_SUB, OS_TRAIN, OS_FLARE, OS_TECHNIQUE } ObsSet;
ObsOpts obs_opts(ObsSet s);
/* El tipo de objeto («abierto», «globular»…) y lo que se puede ver, según la categoría y, en los planetas, cuál es. */
ObsOpts obs_subs(const char *category);
ObsOpts obs_details(const char *category, const char *object);
const char *obs_label(ObsSet s, const char *code);          /* traducida; el código si no se conoce */
int  obs_faint(const char *category);                       /* objetos en los que cuenta la visión indirecta */

/* Qué es, por el nombre: "planet" para Júpiter, "nebula" para M 42, "moon" para Copérnico…; "" si no se sabe. */
const char *obs_guess(const char *object);

/* «Bien · 15–30 min · Bandas, Lunas»; vacío si no hay nada. */
char *obs_summary(const LogEntry *e, char *out, size_t n);
/* «Refractor 80/1200 · 10 mm · 120×»; vacío si no hay nada. */
char *obs_setup(const LogEntry *e, char *out, size_t n);

/* Las lluvias de meteoros activas en una fecha, la del máximo más cercano primero. Devuelve cuántas. */
int    obs_showers(double jd, const char **codes, int max);
/* THZ = N · r^(6,5 − ML) / (Tef · sen h). NAN si el radiante está a menos de 10° o falta algo. */
double obs_zhr(const char *shower, int n, double teff_min, double lm, double jd_mid, double lat, double lon);

#endif
