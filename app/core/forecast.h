/* Observatorium — el pronóstico y el brillo de cielo del servicio seeing-model (sculptor-astro.net/seeing-model).
 *
 * El contrato es docs/MOSAICOS.md de seeing-model, formato 2. Un mosaico cubre 1°×1° con sus 16 nodos de 0,25°: el
 * servidor solo se entera de un cuadrado de unos 100 km, sin identificadores. Las reglas:
 *   - el nodo es el más cercano con tierra ≥ 0,5 y, si el grado no tiene ninguno, el más cercano (como la consulta
 *     por lugar del sitio: el mismo lugar da los mismos números en todos lados);
 *   - no hay un campo «seeing» y ningún método es «el» seeing: van lado a lado, cada uno con su nombre, y no se
 *     promedian ni se mezclan; los totales no son sumas;
 *   - los «_sigma» son la dispersión entre modelos, no una barra de error calibrada;
 *   - lo que nombra «del_gfs» es de un solo modelo, y se dice;
 *   - null es «sin dato»: no se rellena ni se interpola;
 *   - el punto de rocío es temp2m − rocio_dif (la definición de rocio_dif).
 * Los pronósticos del servicio anterior (formato 1) que ya estaban guardados se siguen leyendo, con sus campos de
 * entonces, y se muestran marcados «servicio anterior».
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
    /* formato 2: el seeing en el cenit a 500 nm (″), cada método aparte; NAN si falta */
    double vt, vt_sd, hm, hm_sd;                /* atmósfera libre: Vernin-Tatarski y HMNSP99 (media y dispersión) */
    double gmo, gaxp;                           /* capa de suelo (GFS): Monin-Obukhov y AXP (este, solo de noche) */
    double tmo, taxp;                           /* la libre VT más cada capa de suelo */
    double clouds_sd, temp_sd, wind_sd, jet_sd; /* dispersión entre modelos */
    double water;                               /* agua precipitable, mm */
    /* formato 1 (el servicio anterior): solo en los pronósticos guardados de entonces */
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
    int    format;                              /* 2 el servicio actual; 1 el anterior (pronósticos guardados) */
    char   models[160];                         /* los de la media, separados por coma: "aifs,arpege,gem,gfs,icon,ifs" */
    char   runs[320];                           /* "gfs 2026122912 · ifs 2026122900 · …" */
    char   gfs[320];                            /* los campos de «del_gfs», separados por coma */
    char   credits[640];
    double node_lat, node_lon, node_km, node_elev;
    int    sea;                                 /* ninguno de los nodos era de tierra */
    int    nhours;
    FcHour h[FC_MAX_HOURS];
    FcSky  sky;
} Forecast;

/* Una noche: las horas seguidas con night, de h[first] a h[last], y su resumen. */
typedef struct {
    int    first, last, format;
    double vt, hm, gmo, gaxp, tmo, taxp;        /* formato 2: la mediana de cada método, aparte */
    double vt_sd, hm_sd;                        /* la mediana de la dispersión entre modelos */
    double clouds_sd, water;                    /* medias */
    double seeing, see_lo, see_hi;              /* formato 1: medianas */
    int    bar_cal, transp_cat, single;
    double transp, clouds, clear;               /* medias */
    double li, cape;                            /* lo más inestable; NAN si falta */
    int    unstable;                            /* formato 2 (lifted index del GFS, como la página del servicio): 0;
                                                 * 1 de 0 a −3 K, algo inestable; 2 desde −3 K, inestable.
                                                 * formato 1: 1 desde −2 K o 1000 J/kg; 2 desde −6 K o 2500 J/kg */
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
#define FC_MAX_CYCLES 64
/* Los ciclos que se pueden pedir según un latest.json («ciclos»), del más nuevo al más viejo: primero siempre «ciclo».
 * Cuántos; 0 si no es un latest.json. */
int  fc_latest_cycles(const char *path, char out[][12], int max);

/* El formato que esta versión lee del servicio. */
#define FC_FORMAT_NOW 2

/* Lee un mosaico y elige el nodo del lugar. 0 si no sirve. elev en m (no entra en la elección del nodo). */
int  fc_from_tile(const JVal *tile, double lat, double lon, double elev, Forecast *f);
int  fc_nights(const Forecast *f, FcNight *out, int max);
/* Si un campo del contrato es del GFS solo, según «del_gfs». */
int  fc_gfs_only(const Forecast *f, const char *field);
/* Las clases del lifted index (formato 2): 0, 1 o 2, como unstable. */
int  fc_li_class(double li);
/* La primera noche que no terminó en jd; −1 si no hay. */
int  fc_tonight(const Forecast *f, const FcNight *n, int nn, double jd);

/* Archiva el nodo del lugar de un mosaico. 1 si quedó guardado. dir: la carpeta de datos de la app. */
int  fc_archive(const char *dir, const SasSite *s, const JVal *tile);
/* 1 si está guardado con su procedencia; uno del formato 2 sin ella (lo guardó una versión anterior) se pide de nuevo. */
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
int         fc_mag_digits(double mag);          /* los decimales con que vino: 1 o 2 */
double      fc_bortle_from(int i);              /* el brillo desde el que vale, mag/arcsec²; NAN en la última */
const char *fc_bortle_class(int i);             /* "1" … "4.5" … "8–9" */
const char *fc_bortle_name(int i);              /* en español, para _() */
/* La grilla de ~1 km del bloque «cielo» de un mosaico, de norte a sur y de oeste a este; NAN sin dato. */
typedef struct { double lat, lon, deg; int rows, cols; float *mag; } SkyGrid;
int  fc_sky_grid(const JVal *tile, SkyGrid *g);
void fc_sky_grid_free(SkyGrid *g);

/* Los nombres de la transparencia (categorías 1–8 de 7Timer!), en español, para _(); solo para el formato 1. */
const char *fc_transp_name(int cat);

#endif
