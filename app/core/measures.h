/* Observatorium — las medidas de seeing del observador, con lo que pronosticaba seeing-model para cada una, y la
 * corrección del pronóstico para un lugar y un equipo.
 *
 * El archivo es el formato común de la familia, «sculptor-medidas-seeing» versión 1: el mismo que usan Observatory y las
 * apps que miden. Un cambio de campos sube la versión. Nada de esto sale de la computadora: se mueve a mano.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. Sin GTK ni GLib. */
#ifndef OB_MEASURES_H
#define OB_MEASURES_H

#include <stddef.h>
#include "forecast.h"
#include "profile.h"

#define MS_FORMAT  "sculptor-medidas-seeing"
#define MS_VERSION 1

/* Parámetros de diseño, los mismos en Observatory, para revisar cuando haya medidas reales. */
#define NOCHES_MINIMAS      5       /* noches distintas con medida emparejada para ofrecer la corrección */
#define K_ENTRADA           10      /* el término se multiplica por n / (n + k), con n = noches */
#define ERROR_MAXIMO_FACTOR 0.1     /* error estándar máximo de c (en logaritmo natural) */
#define SIGMAS_CAPA_LOCAL   3       /* la media de J_local tiene que superar estos errores estándar */
#define CASI_IGUALES        0.10    /* diferencia relativa entre dispersiones bajo la que las formas no se distinguen */
#define VENTANA_PASO_H      1.5     /* distancia máxima, en horas, entre la medida y el paso */

/* Los seis valores del mosaico, en el orden del contrato. */
enum { MS_VT, MS_HMNSP99, MS_SUELO_MO, MS_SUELO_AXP, MS_TOTAL_MO, MS_TOTAL_AXP, MS_NVAL };

typedef struct {
    char   id[48];                  /* UUID */
    double jd;                      /* UTC */
    char   night[12];               /* AAAA-MM-DD: la fecha local del atardecer */
    char   place_id[48], place[64];
    double lat, lon, elev;          /* grados, Este positiva; m */
    double seeing;                  /* en el cenit a 500 nm, ″ */
    double raw;                     /* como se midió, ″; NAN si no se sabe */
    double alt;                     /* altura del objeto, grados */
    char   filter[48];              /* "ninguno" si no hubo */
    double lambda;                  /* nm; NAN si no está */
    char   method[24], app[24];
    char   gear[128];               /* el telescopio y la cámara; "" si no está */
    char  *note;                    /* NULL si no hay */
    /* lo pronosticado para esa hora */
    int    paired;
    char   cycle[12];
    int    format;
    double step_jd, node_lat, node_lon;
    double v[MS_NVAL];              /* ″, tal como vinieron; NAN donde el mosaico traía null */
} Measure;

typedef struct { int n; Measure *m; } MeasureList;

/* Lee un archivo y agrega sus medidas a la lista; las que ya están (por id) no se duplican. Devuelve cuántas agregó, o
 * −1 si no es de este formato, −2 si es de una versión más nueva. skipped: cuántas no se entendieron. */
int  ms_read(MeasureList *l, const char *path, int *skipped);
/* La escribe entera (temporal y renombrar). app: la que exporta. 1 si se pudo. */
int  ms_write(const MeasureList *l, const char *path, const char *app);
void ms_free(MeasureList *l);

/* La noche de una hora: la fecha local del atardecer (de mediodía a mediodía). */
void ms_night(double jd, const SasSite *s, char out[12]);
/* Empareja con los pronósticos guardados del lugar: el ciclo más nuevo que no sea posterior a la medida y que tenga un
 * paso a VENTANA_PASO_H o menos; sin interpolar. 0 (y sin pronóstico) si no hay. No toca una ya emparejada. */
int  ms_pair(Measure *m, const char *dir, const SasSite *s);

typedef enum { MS_FACTOR, MS_LOCAL } MsForm;
typedef enum { MS_OK, MS_FEW, MS_SCATTERED } MsState;   /* se ofrece; faltan noches; muy dispersas */

/* La corrección de un total, con las medidas de un lugar y un equipo. */
typedef struct {
    int     nights, measures;
    double  weight;                 /* n / (n + K_ENTRADA) */
    double  c, c_se;                /* factor: la media de ln(medido / pronosticado), sin el peso, y su error estándar */
    double  j, j_se;                /* capa local: la media de J_local (″^5/3), sin el peso, y su error estándar */
    int     local_valid;            /* 0 si la media de J_local no es positiva */
    double  sd_factor, sd_local;    /* dispersión de ln(medido / corregido); NAN si no se puede */
    int     alike;                  /* las medidas no alcanzan para distinguir las dos formas */
    MsForm  chosen;                 /* la que eligió la cuenta */
    MsState state[2];               /* si cada forma se puede ofrecer (por si el observador la cambia a mano) */
} MsFit;

/* total: MS_TOTAL_MO o MS_TOTAL_AXP. gear NULL: cualquier equipo. */
MsFit  ms_fit(const MeasureList *l, const char *place_id, const char *gear, int total);
/* El pronóstico corregido con una de las dos formas, ya con el peso; NAN si esa forma no vale. */
double ms_correct(const MsFit *f, MsForm form, double seeing);
/* El seeing local que resultó, ″, ya con el peso; NAN si esa forma no vale. */
double ms_local(const MsFit *f);

#endif
