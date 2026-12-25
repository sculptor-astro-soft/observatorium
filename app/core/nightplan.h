/* Observatorium — los planes de la noche, calculados por Ephemerides (ephemerides --plan … --json; el formato está en su
 * src/planjson.h). Acá solo se leen: se muestran como guía y se marca lo que ya se observó. Sin GTK ni GLib.
 *
 *     <dir>/planes/<fecha>/<id>.json     cada plan importado, tal como lo calculó Ephemerides
 *     <dir>/planes/<fecha>/hechos.txt    lo marcado como hecho sin anotarlo: un id por renglón
 *
 * La fecha es la de la tarde de la noche. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_NIGHTPLAN_H
#define OB_NIGHTPLAN_H

#include <stddef.h>
#include "logbook.h"

typedef enum { NP_PLANETS, NP_CLUSTERS, NP_NEBULAE, NP_DOUBLES, NP_EVENTS, NP_COLS } NpCol;

typedef struct {
    char      id[128];              /* no depende del idioma: "M 42", "saturn" */
    char      category[12];         /* la de Ephemerides: open, globular, planet… */
    char      object[128];          /* el nombre corto, para la bitácora; "" en un fenómeno sin objeto */
    char      name[200], detail[200];
    long long from, to, best;       /* ms, UTC; un fenómeno puntual tiene from = to */
    int       difficulty;           /* 0 fácil, 1 moderado, 2 difícil; −1 si no corresponde */
    char      with[400];            /* con qué se ve, separados por \n */
    char      scope[96];            /* el primer telescopio que le sirve, por su nombre en el perfil; "" si no lleva */
    unsigned  plans;                /* en cuáles de los planes está (un bit por plan) */
} NpObject;

typedef struct {
    char      id[64], name[128], date[12], place[96], file[80];
    double    lat, lon;
    long long from, to;
    NpObject *o;
    int       n;
} NightPlan;

/* 1 si es una noche calculada por Ephemerides y se entiende. */
int  np_load(NightPlan *p, const char *path);
void np_free(NightPlan *p);
/* Los de una fecha, por nombre. Se liberan con np_list_free. */
int  np_list(const char *dir, const char *date, NightPlan **out);
void np_list_free(NightPlan *p, int n);
/* La carpeta de una fecha (la crea si make). */
char *np_dir(const char *dir, const char *date, int make, char *out, size_t n);

/* Los objetos de los planes de which (un bit por plan), por hora de comienzo: uno que está en varios sale una sola vez, con
 * la ventana que los abarca. Devuelve cuántos; *out se libera con free. */
int  np_merge(const NightPlan *p, int n, unsigned which, NpObject **out);
NpCol np_col(const NpObject *o);
/* La categoría de la bitácora (core/obs.h) que le corresponde. */
const char *np_log_category(const NpObject *o);

/* Reparte en carriles los que se superponen (o viene por hora de comienzo). min_ms: lo menos que ocupa uno. Devuelve cuántos carriles. */
int  np_lanes(const NpObject *const *o, int n, long long min_ms, int *lane);

/* La primera entrada de estas sesiones que lo observó entre from y to: la que se envió desde el plan ("plan_objeto") o una con
 * el mismo nombre, sin contar mayúsculas ni tildes. NULL si no hay. */
const LogEntry *np_seen(const NpObject *o, const LogSession *s, int ns, long long from, long long to);
int  np_same_name(const char *a, const char *b);

/* Lo hecho sin anotar. */
int  np_marked(const char *dir, const char *date, const char *id);
int  np_mark(const char *dir, const char *date, const char *id, int on);       /* 1 si se pudo */

#endif
