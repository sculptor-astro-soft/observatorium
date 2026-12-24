/* Observatorium — la bitácora: las sesiones de observación, en el mismo formato que Observing Log de Android
 * (Model.kt y Store.kt: "format": "bitacora-session", versión 1). Sin GTK ni GLib.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 *     <dir>/sessions/<id>/session.json      la sesión
 *     <dir>/sessions/<id>/<archivos>        fotos, notas de voz y resultados de otras apps
 *     <dir>/lists_manual.json               lo marcado a mano en las listas
 *
 * Las reglas del documento de campo son las de Android: con la sesión abierta se agrega y se corrige; una vez sellada,
 * lo escrito no cambia y solo se suman adendas con su fecha. Android pierde las claves que no conoce en la raíz y en
 * cada entrada, pero conserva todo lo de "data", siempre como texto: lo propio del escritorio va ahí. */
#ifndef OB_LOGBOOK_H
#define OB_LOGBOOK_H

#include <stddef.h>

typedef struct { char *key, *val; } LogField;

typedef struct {
    char      id[40];
    long long time;                 /* ms desde 1970, UTC */
    char      type[12];             /* note, obs, cond, photo, voice, equip, weather, res */
    LogField *f;
    int       nf;
    char     *file;                 /* en la carpeta de la sesión; NULL si no tiene */
    int       addendum;
} LogEntry;

typedef struct {
    char      id[64];
    char     *name, *place;
    long long started, finished;    /* ms; finished 0: abierta */
    double    lat, lon;             /* NAN si no se saben */
    char    **scope, **tag;
    int       nscope, ntag;
    LogEntry *e;
    int       ne;
} LogSession;

/* ------------------------------------------------------------------ una entrada */
void        log_entry_init(LogEntry *e, const char *type, long long time);     /* con un id nuevo */
void        log_entry_free(LogEntry *e);
void        log_entry_copy(LogEntry *to, const LogEntry *from);
const char *log_get(const LogEntry *e, const char *key);                       /* "" si no está */
void        log_set(LogEntry *e, const char *key, const char *val);            /* "" o NULL la quita */
void        log_setf(LogEntry *e, const char *key, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int         log_has(const LogEntry *e, const char *key, const char *code);     /* código en una lista separada por espacios */

/* ------------------------------------------------------------------ una sesión */
void log_session_init(LogSession *s, const char *name, long long started);
void log_session_free(LogSession *s);
void log_strings_set(char ***list, int *n, char *const *from, int nfrom);      /* telescopios y palabras clave */
int  log_load(LogSession *s, const char *json_path);                           /* 1 si se pudo */
int  log_save(const LogSession *s, const char *dir);                           /* con un temporal; 1 si se pudo */
char *log_dir(const char *dir, const char *id, char *out, size_t n);           /* la carpeta de una sesión */
char *log_media(const char *dir, const LogSession *s, const char *file, char *out, size_t n);
/* Todas, de la más nueva a la más vieja. Devuelve cuántas; se liberan con log_list_free. */
int  log_list(const char *dir, LogSession **out);
void log_list_free(LogSession *s, int n);
int  log_delete(const char *dir, const char *id);

/* Las reglas. Agregar: en su lugar por la hora si está abierta; si está sellada, al final y como adenda. */
void log_add(LogSession *s, const LogEntry *e);
int  log_can_change(const LogSession *s, const LogEntry *e);                   /* corregirla o quitarla */
int  log_replace(LogSession *s, const LogEntry *e);                            /* la del mismo id; solo abierta */
int  log_remove(LogSession *s, const char *entry_id);
void log_seal(LogSession *s, long long time);
int  log_find(const LogSession *s, const char *entry_id);                      /* −1 si no está */
/* El instrumento de la última observación o cambio de equipo, para proponerlo en la siguiente; −1 si no hubo.
 * scope: solo con ese instrumento (ver log_scope); NULL, con cualquiera. */
int  log_last_setup(const LogSession *s, const char *scope);
/* Con qué instrumento es una entrada: el nombre del telescopio, "@eye", "@binocular", o "" si no es de ninguno. Las fotos y
 * las notas también pueden llevarlo (Android conserva la clave). */
const char *log_scope(const LogEntry *e);
void log_scope_set(LogEntry *e, const char *scope);
/* 1 si se ve en la pestaña de ese instrumento: es suya, o es de todos (las condiciones, el tiempo y los eventos
 * transversales) o de varios ("instrumentos", separados por \n) y él es uno. */
int log_is_of(const LogEntry *e, const char *scope);
/* Los instrumentos de una sesión: los de sus datos y los que aparecen en las entradas. Devuelve cuántos. */
int  log_scopes(const LogSession *s, const char **out, int max);
const char *log_cover(const LogSession *s);                                    /* la foto de la ficha, o NULL */

/* Copia un archivo a la carpeta de la sesión, con la hora como nombre. 1 si se pudo; en name, cómo quedó. */
int  log_attach(const char *dir, const LogSession *s, const char *from, long long time, char *name, size_t n);

/* ------------------------------------------------------------------ respaldo ZIP, el de Observing Log */
typedef struct { char kind[16], name[96]; double aperture, focal, afov, factor; } LogGear;

/* ids NULL: todas. 1 si se pudo; si no, no queda ningún archivo a medias. */
int  log_export(const char *dir, const char *path, char *const *ids, int nids, const LogGear *g, int ng);

typedef enum {
    LI_NEW,         /* no está acá: se copia */
    LI_SAME,        /* no trae nada nuevo */
    LI_ADDENDA,     /* las dos selladas: se suman sus adendas nuevas */
    LI_ASK,         /* la de acá está abierta y la del ZIP es distinta: decide el usuario */
    LI_KEEP         /* la de acá está sellada y la del ZIP no: la de acá no se toca */
} LogImportKind;

typedef struct {
    LogSession    s;
    LogImportKind kind;
    int           fresh;            /* adendas nuevas, o entradas de acá que el ZIP no tiene (LI_ASK) */
} LogImportItem;

typedef struct {
    char           tmp[900];
    LogImportItem *it;
    int            n;
    LogGear       *gear;
    int            ngear;
    int            marks;           /* trae lo marcado a mano */
} LogImport;

int  log_import_open(LogImport *im, const char *dir, const char *path);        /* 1 si es un respaldo de Observing Log */
/* La aplica. replace: en LI_ASK, quedarse con la del ZIP. 1 si cambió algo, −1 si no se pudo escribir. */
int  log_import_apply(const LogImport *im, const char *dir, int i, int replace);
void log_import_close(LogImport *im);

double    log_jd(long long ms);
long long log_ms(double jd);

#endif
