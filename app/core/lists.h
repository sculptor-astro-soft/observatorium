/* Observatorium — las listas de observación: Messier, Caldwell, Lunar 100 y las dobles de cada hemisferio. Los CSV y el
 * reconocimiento de los objetos son los de Observing Log (Lists.kt), para que el avance dé lo mismo en los dos lados.
 * Sin GTK ni GLib.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_LISTS_H
#define OB_LISTS_H

#include "logbook.h"

enum { LS_MESSIER, LS_CALDWELL, LS_LUNAR, LS_SOUTH, LS_NORTH, LS_N };

typedef struct {
    int   num;
    char *des, *names;              /* separados por ; */
    char  type[24];                 /* "globular", "planetary"…; vacío si la lista no lo trae */
} ListItem;

typedef struct { int n; ListItem *it; } ObsList;
typedef struct { int list, num; } ListHit;

extern const char *const LS_KEYS[LS_N];     /* "messier"… */
extern const char *const LS_NAMES[LS_N];    /* «Messier»… (N_) */

/* La primera vez: lee los CSV de dir. 1 si están todas. */
int  lists_load(const char *dir);
const ObsList  *lists_get(int list);
const ListItem *lists_item(int list, int num);
/* «M 42 · Orion Nebula», «L 5 · Copernicus», «α Centauri (Rigil Kentaurus)»; other: el segundo nombre, si hay (español) */
char *lists_label(int list, int num, int other, char *out, size_t n);

/* En minúsculas, sin acentos, las letras griegas escritas, y solo letras y números separados por un espacio. */
char *lists_norm(const char *s, char *out, size_t n);
/* De qué objetos de las listas es una observación, por lo que dice el objeto y su categoría. Devuelve cuántos. */
int  lists_match(const char *object, const char *category, ListHit *out, int max);
/* El tipo de un objeto de cielo profundo que está en las listas; "" si no. */
const char *lists_type(const char *object, const char *category);

/* El avance: la primera vez que se vio cada objeto. */
typedef struct {
    int       list, num;
    long long time;
    char      session[64], entry[40];       /* entry "": marcado a mano */
    int       count;                        /* cuántos llevaba la lista con este */
} ListMark;

typedef struct { int n, count[LS_N]; ListMark *m; } ListProgress;

void lists_progress(const LogSession *s, int n, const char *dir, ListProgress *p);
void lists_progress_free(ListProgress *p);
const ListMark *lists_seen(const ListProgress *p, int list, int num);
/* Marcar a mano (time > 0) o quitar la marca (0), en lists_manual.json. 1 si se pudo. */
int  lists_mark(const char *dir, int list, int num, long long time);
/* Suma las marcas de otro lists_manual.json; de cada objeto queda la más vieja. */
int  lists_marks_merge(const char *dir, const char *path);

#endif
