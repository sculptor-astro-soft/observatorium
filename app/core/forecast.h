/* Observatorium — el pronóstico y el brillo de cielo del servicio seeing-model (sculptor-astro.net/seeing-model).
 *
 * El contrato es el README de seeing-model (§3) y la cabecera de cada mosaico. Un mosaico cubre 1°×1° con sus nodos
 * de 0,25°: el servidor solo se entera de un cuadrado de unos 100 km, sin identificadores. Las reglas:
 *   - el nodo es, de los cuatro que rodean el lugar, el de tierra con el menor distancia + desnivel/10 (km, m);
 *   - las nubes no llevan barra: su confianza es la probabilidad de despejado;
 *   - «acuerdo: solo» no es más certeza; una barra sin calibrar es provisoria.
 *
 * Lo que se archiva es el nodo del lugar tal como vino (sin recortar campos), un JSON por ciclo:
 *     <datos>/pronosticos/<id del lugar>/<AAAAMM>/<ciclo>.json
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. Sin GTK ni GLib. */
#ifndef OB_FORECAST_H
#define OB_FORECAST_H

#include <stddef.h>
#include "json.h"
#include "profile.h"

#define FC_MAX_HOURS 64
#define FC_FORMAT "observatorium-pronostico"

typedef struct {
    double jd;                                  /* UTC */
    int    night;                               /* 1 de noche según el propio pronóstico */
    double seeing, see_lo, see_hi;              /* ″ en el cenit a 500 nm, y su barra ±1σ; NAN si falta */
    int    bar_cal;                             /* 0: barra provisoria */
    double transp; int transp_cat;              /* mag por masa de aire; 1 (la mejor) – 8, 0 si falta */
    double clear; int clear_cal;                /* probabilidad de despejado, 0–1 */
    int    low, mid, high, total;               /* nubes, %; −1 si falta */
    double temp, rh, dew_gap;                   /* °C, %, K */
    double wind, wind_dir, gust, jet;           /* m/s; de dónde sopla, grados; ráfagas (cuando se publiquen) */
    double rain, rain_prob, pressure;           /* mm/h; 0–1 y hPa (cuando se publiquen) */
    double li, cape;                            /* K (las 4 mejores capas, si está) y J/kg */
    char   agree[8];                            /* "alto", "medio", "bajo", "solo" o "" */
} FcHour;

typedef struct {
    double mag, trend;                          /* mag/″² en el cenit; cambio por año (+ más oscuro); NAN si falta */
    int    year, provisional;
} FcSky;

typedef struct {
    char   cycle[12];                           /* "2026122212" */
    double cycle_jd;
    double node_lat, node_lon, node_km, node_elev;
    int    sea;                                 /* ninguno de los nodos era de tierra */
    int    nhours;
    FcHour h[FC_MAX_HOURS];
    FcSky  sky;
} Forecast;

/* Una noche: las horas seguidas con night, de h[first] a h[last], y su resumen. */
typedef struct {
    int    first, last;
    double seeing, see_lo, see_hi;              /* medianas */
    int    bar_cal, transp_cat, single;
    double transp, clouds, clear;               /* medias */
    double li, cape;                            /* lo más inestable; NAN si falta */
    int    unstable;                            /* 0; 1 desde −2 K o 1000 J/kg; 2 desde −6 K o 2500 J/kg */
} FcNight;

/* Las direcciones, bajo $OBSERVATORIUM_SEEING_MODEL o https://sculptor-astro.net/seeing-model/v1. */
void fc_latest_url(char *out, size_t n);
void fc_tile_url(const char *cycle, double lat, double lon, char *out, size_t n);
/* El grado de un lugar: −34.8, −55.9 → −35, −56. */
void fc_cell(double lat, double lon, int *la, int *lo);
/* El JD de un ciclo "AAAAMMDDHH"; NAN si no lo es. */
double fc_cycle_jd(const char *cycle);
/* El ciclo de hours horas antes. 1 si se pudo. */
int  fc_cycle_before(const char *cycle, int hours, char out[12]);
/* El último ciclo de un latest.json. 1 si lo tiene. */
int  fc_latest_cycle(const char *path, char out[12]);

/* Lee un mosaico y elige el nodo del lugar. 0 si no sirve. elev en m. */
int  fc_from_tile(const JVal *tile, double lat, double lon, double elev, Forecast *f);
int  fc_nights(const Forecast *f, FcNight *out, int max);
/* La primera noche que no terminó en jd; −1 si no hay. */
int  fc_tonight(const Forecast *f, const FcNight *n, int nn, double jd);

/* Archiva el nodo del lugar de un mosaico. 1 si quedó guardado. dir: la carpeta de datos de la app. */
int  fc_archive(const char *dir, const SasSite *s, const JVal *tile);
int  fc_archived(const char *dir, const SasSite *s, const char *cycle);
/* Lee un archivo guardado. */
int  fc_load(const char *path, Forecast *f);
/* El último guardado de un lugar. 0 si no hay. */
int  fc_load_last(const char *dir, const SasSite *s, Forecast *f);
/* Los ciclos guardados de un lugar, en orden; cuántos (liberar con free cada uno y la lista). */
int  fc_archive_list(const char *dir, const SasSite *s, char ***paths);

/* ------------------------------------------------------------------ brillo de cielo */
/* La clase de Bortle de un brillo (Martínez-Ledesma et al. 2019, la tabla del contrato): 0 (la 1) … 7 (la 8–9). */
int         fc_bortle(double mag);
double      fc_bortle_from(int i);              /* el brillo desde el que vale, mag/arcsec²; NAN en la última */
const char *fc_bortle_class(int i);             /* "1" … "4.5" … "8–9" */
const char *fc_bortle_name(int i);              /* en español, para _() */
/* La grilla de ~1 km del bloque «cielo» de un mosaico, de norte a sur y de oeste a este; NAN sin dato. */
typedef struct { double lat, lon, deg; int rows, cols; float *mag; } SkyGrid;
int  fc_sky_grid(const JVal *tile, SkyGrid *g);
void fc_sky_grid_free(SkyGrid *g);

/* Los nombres de la transparencia (categorías 1–8 de 7Timer!), en español, para _(). */
const char *fc_transp_name(int cat);

#endif
