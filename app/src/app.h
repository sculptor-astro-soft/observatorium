/* Observatorium — la ventana: a la izquierda las fichas y las apps de la suite, en el centro la portada, el
 * pronóstico, el mapa y el archivo, a la derecha los datos del lugar elegido.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_APP_H
#define OB_APP_H

#include <gtk/gtk.h>
#include "../core/forecast.h"
#include "../core/sntp.h"
#include "mapview.h"
#include "settings.h"

enum { PAGE_HOME, PAGE_FORECAST, PAGE_MAP, PAGE_ARCHIVE };
#define MAX_NIGHTS 12

typedef struct {
    GtkWidget *win, *toolbar, *statusbar, *info, *center;
    GtkUIManager *ui;
    GtkActionGroup *actions;

    GtkWidget *tonight, *tonight_label, *places_view, *apps_box;
    GtkListStore *places;

    GtkWidget *home_title, *home_text, *home_graph, *home_next, *home_foot, *home_empty, *home_full;
    GtkWidget *fc_title, *fc_graph, *fc_view, *fc_notes;
    GtkTreeStore *fc_rows;
    MapView *map;
    GtkWidget *map_layer, *map_text;
    GtkListStore *arch_rows;
    GtkWidget *arch_text;

    GtkWidget *place_label, *sky_label, *profile_label, *btn_default, *btn_edit, *btn_remove, *btn_update;

    GtkWidget *clock_bar, *clock_time, *clock_text, *clock_check, *clock_help;
    SntpSample clock;               /* la última comprobación de esta sesión; at = 0, ninguna */
    int        clock_busy, clock_failed;

    Settings st;
    int      cur;                   /* el lugar elegido, −1 ninguno */
    Forecast fc;                    /* el último guardado del lugar elegido */
    int      has_fc;
    FcNight  night[MAX_NIGHTS];
    int      nnights, tonight_i;    /* −1: no queda ninguna */
    double   hover;                 /* JD bajo el puntero en un gráfico; NAN afuera */
    int      full, filling;
    GString *rc;                    /* los gtkrc del sistema, separados por \n */
} App;

/* app.c */
void app_status(App *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void app_apply_theme(App *a);
void app_profile_changed(App *a, int select);   /* vuelve a leer el perfil y elige un lugar (−1: el de por defecto) */
void app_select(App *a, int place);
void app_update(App *a, int force);

/* views.c: el centro y la ficha «Esta noche» */
GtkWidget *home_build(App *a);
GtkWidget *forecast_build(App *a);
GtkWidget *archive_build(App *a);
void views_fill(App *a);
GdkPixbuf *place_thumb(const SasSite *s, const Forecast *f, int night);   /* f NULL: sin pronóstico; night: en rojo */
/* Los textos de una noche, sin marcas: los usa también la línea de comandos. Liberar con g_free. */
char *night_text(const Forecast *f, const FcNight *n, const SasSite *s, int markup);
char *sky_text(const FcSky *k);
void  fmt_local(const SasSite *s, double jd, const char *what, char *out, size_t n);  /* what: "hm", "day", "dayhm" */

/* skymap.c: el mapa de lugares con la capa de brillo */
GtkWidget *skymap_build(App *a);
void skymap_places_changed(App *a);
void skymap_focus(App *a);

/* launcher.c: las otras apps de la suite */
void launcher_fill(App *a);
char *launcher_find(const char *id);            /* la ruta del programa, o NULL si no está instalado */
void open_uri(GtkWidget *w, const char *uri);

/* clock.c: la hora y el desvío del reloj de la PC */
GtkWidget *clock_build(App *a);
void clock_check(App *a);                       /* en otro hilo; no hace nada si ya hay una en curso */
void clock_help(App *a);                        /* cómo poner en hora esta PC */
void clock_log(const SntpSample *s);            /* al registro, reloj.csv */
int  clock_current(App *a, SntpSample *out);    /* el desvío para guardar con algo que se registra ahora; 0 si no hay uno que valga */
void clock_times(double unix_s, char *local, size_t nl, char *utc, size_t nu);
char *clock_offset_text(const SntpSample *s, int brief);   /* «atrasa 0.12 s (±0.02 s)»; brief, sin el ±; liberar con g_free */

/* dialogs.c */
void ob_message(App *a, GtkMessageType t, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int  ob_confirm(App *a, const char *ok, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
void place_dialog(App *a, int i, double lat, double lon);   /* i < 0: uno nuevo, en lat/lon si no son NAN */
void gear_dialog(App *a);
void prefs_dialog(App *a);
void keys_dialog(App *a);
void about_dialog(App *a);
void profile_import(App *a);
void profile_export(App *a);
int  ask_forecast_at_start(App *a);             /* 1 si se pide ahora */

#endif
