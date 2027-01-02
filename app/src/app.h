/* Observatorium — la ventana: a la izquierda las fichas y las apps de la suite, en el centro la portada, el
 * pronóstico, el mapa y el archivo, a la derecha los datos del lugar elegido.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_APP_H
#define OB_APP_H

#include <gtk/gtk.h>
#include "../core/forecast.h"
#include "../core/lists.h"
#include "../core/logbook.h"
#include "../core/sntp.h"
#include "../core/tasks.h"
#include "../core/nightplan.h"
#include "mapview.h"
#include "settings.h"

enum { PAGE_HOME, PAGE_PLAN, PAGE_FORECAST, PAGE_MAP, PAGE_ARCHIVE, PAGE_LOG, PAGE_LISTS };
#define MAX_NIGHTS 12

typedef struct {
    GtkWidget *win, *toolbar, *statusbar, *info, *center;
    GtkUIManager *ui;
    GtkActionGroup *actions;

    GtkWidget *tonight, *tonight_label, *places_view, *apps_box;
    GtkListStore *places;

    GtkWidget *home_title, *home_text, *home_graph, *home_close, *home_log, *home_event, *fc_side, *fc_side_note, *home_foot, *home_empty, *home_full;
    GtkWidget *fc_title, *fc_next, *fc_graph, *fc_view, *fc_notes;
    GtkTreeStore *fc_rows;
    MapView *map;
    GtkWidget *map_layer, *map_text;
    GtkListStore *arch_rows;
    GtkWidget *arch_text;

    GtkWidget *place_label, *sky_label, *profile_label, *btn_default, *btn_edit, *btn_remove, *btn_update;

    GtkWidget *clock_bar, *clock_time, *clock_text, *clock_check, *clock_help;
    SntpSample clock;               /* la última comprobación de esta sesión; at = 0, ninguna */
    int        clock_busy, clock_failed;

    /* la bitácora (logpage.c) */
    LogSession *log;                /* todas, de la más nueva a la más vieja */
    int      nlog, log_cur;         /* la elegida, −1 ninguna */
    ListProgress prog;
    char     scope[96];             /* la pestaña de instrumento (ver log_scope); "" = todo */
    GtkWidget *scope_nb;
    TaskList tasks;                 /* las tareas de la noche (tasks.c) */
    GtkWidget *tasks_box, *tasks_sw;
    GtkWidget *left, *log_view, *log_title, *log_bar, *log_box, *log_sw, *log_empty;
    GtkListStore *log_rows;
    GtkWidget *list_combo, *list_bar, *list_view, *list_mark;
    GtkListStore *list_rows;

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
GtkWidget *forecast_side(App *a);               /* el pronóstico de esta noche, para la derecha */
void forecast_side_fill(App *a);
GdkPixbuf *place_thumb(const SasSite *s, const Forecast *f, int night);   /* f NULL: sin pronóstico; night: en rojo */
/* Los textos de una noche, sin marcas: los usa también la línea de comandos. Liberar con g_free. */
char *night_text(const Forecast *f, const FcNight *n, const SasSite *s, int markup);
char *night_brief(const FcNight *n);           /* la noche en un renglón, para las listas; liberar con g_free */
char *sky_text(const FcSky *k);
GtkWidget *page_new(GtkWidget *page);           /* una página desplazable, con sus textos tan anchos como ella */
GtkWidget *label_new(int wrap);                 /* wrap: cuánto más angosta que la página (1 = lo mismo); 0, en un renglón */
void  fmt_local(const SasSite *s, double jd, const char *what, char *out, size_t n);  /* what: "hm", "day", "dayhm" */

/* planpage.c: el plan de la noche, calculado por Ephemerides */
GtkWidget *plan_build(App *a);
void plan_refresh(App *a);                      /* qué está hecho y qué noche es */
void plan_import_ask(App *a);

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

/* logpage.c: la bitácora y las listas */
GtkWidget *log_build_side(App *a);              /* la pestaña de la izquierda */
GtkWidget *log_build(App *a);
GtkWidget *lists_build(App *a);
void log_reload(App *a, const char *id);        /* vuelve a leer todo y elige una sesión (NULL: la misma) */
int  log_commit(App *a);                        /* guarda la elegida y la muestra; 0 (y avisa) si no se pudo */
LogSession *log_current(App *a);                /* NULL si no hay ninguna elegida */
void log_new(App *a);
void log_edit(App *a);
void log_delete_ask(App *a);
void log_export_ask(App *a, int all);
void log_import_ask(App *a);
void log_tonight(App *a);                       /* la de esta noche: la abierta, o una nueva */
void log_place(const App *a, const LogSession *s, SasSite *out);   /* el lugar de una sesión, para sus horas locales */

void log_refresh(App *a);                      /* vuelve a mostrar la elegida, con los eventos de la noche */
void log_events_tick(App *a);                  /* la cuenta regresiva de los que se ven ahí */
void log_add_ask(App *a);                      /* la ventana «Agregar a la noche» */
void log_show(App *a, const char *id);          /* elige una sesión y va a su página */
char *log_summary(App *a, const LogSession *s); /* la noche en unas líneas, con marcas; liberar con g_free */
char *scope_label(const char *scope);           /* el nombre de un instrumento; liberar con g_free */

/* tasks.c: los eventos de la noche (recordatorios y tareas) y su cierre */
GtkWidget *tasks_build(App *a);
void tasks_start(App *a);                       /* las lee y arranca la cuenta regresiva */
void tasks_fill(App *a);
int  task_shown(const Task *t);
void tasks_menu(App *a, const char *id, long long time, GdkEventButton *e);
void task_dialog(App *a, const char *id, long long time, int timer);
void task_dialog_text(App *a, const char *text, long long time);      /* un recordatorio con el texto ya puesto */
void task_new(App *a, int timer);              /* desde un botón: a la hora que viene */
void task_done(App *a, const char *id, int done);
void task_drop(App *a, const char *id);
char *task_when(App *a, const Task *t);        /* la hora, la cuenta regresiva y de qué instrumentos es; liberar con g_free */
int  tasks_into_log(App *a, LogSession *s);
int  log_open_now(const App *a);                /* la bitácora abierta de esta noche; −1 si no hay */
void night_close(App *a, const char *id);       /* NULL: la abierta */
void night_dont_ask(const char *id);

/* logdlg.c: lo que se agrega a una bitácora. e NULL: una entrada nueva; si no, se corrige esa. */
int  log_session_dialog(App *a, LogSession *s, int is_new);
void log_observation(App *a, const LogEntry *e);
/* Una desde el plan, con el objeto ya puesto; plan: de cuáles viene. 1 si se guardó. */
int  log_observation_plan(App *a, const NpObject *o, const char *plan);
void log_observation_with(App *a, const char *technique);       /* una nueva: "visual", "planetary", "ccd" o "photo" */
void log_conditions(App *a, const LogEntry *e);
void log_startest(App *a, const LogEntry *e);
void log_equipment(App *a, const LogEntry *e);
void log_note(App *a, const LogEntry *e);
void log_photo(App *a);
void log_resource(App *a);
void log_edit_entry(App *a, const LogEntry *e); /* el diálogo que corresponda */
int  log_editable(const LogEntry *e);

/* dialogs.c */
GtkWidget *ob_row(GtkWidget *t, int r, const char *label, GtkWidget *w);
int  ob_read_num(GtkWidget *e, double lo, double hi, double *v);   /* punto o coma; vacío: NAN; 0 si no se entiende */
char *ob_choose_file(App *a, const char *title, int save, const char *name);
void ob_message(App *a, GtkMessageType t, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int  ob_confirm(App *a, const char *ok, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
void place_dialog(App *a, int i, double lat, double lon);   /* i < 0: uno nuevo, en lat/lon si no son NAN */
/* Un equipo nuevo para el perfil. camera: "", "planetary", "ccd" o "photo". 1 si se guardó, con su nombre en name. */
int  gear_new(App *a, GtkWidget *parent, const char *kind, const char *camera, char *name, size_t n);
void gear_dialog(App *a);
void prefs_dialog(App *a);
void keys_dialog(App *a);
void help_dialog(App *a);
void about_dialog(App *a);
void profile_import(App *a);
void profile_export(App *a);
int  ask_forecast_at_start(App *a);             /* 1 si se pide ahora */

#endif
