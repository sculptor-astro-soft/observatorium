/* Observatorium — las tareas de la noche: en el gráfico de «Esta noche», en la columna izquierda con su cuenta regresiva,
 * y el cierre de la noche, que las junta con la bitácora.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/sastime.h"
#include "../core/skynight.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

#define HOUR 3600000LL

static const char *const COMMON[] = { N_("Tomar flats"), N_("Tomar darks y bias"), N_("Enfocar"), N_("Empezar la captura"), N_("Cambiar de objeto"),
                                      N_("Guardar el equipo") };

static long long now_ms(void) { return log_ms(sas_jd_now()); }

static const SasSite *site(const App *a)
{
    static SasSite none;
    none.tz_hours = NAN;
    return a->cur >= 0 ? &a->st.profile.sites[a->cur] : &none;
}

static void save(App *a)
{
    if (!tasks_save(&a->tasks, app_user_dir())) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudieron guardar las tareas en %s."), app_user_dir());
}

static void changed(App *a)
{
    save(a);
    tasks_fill(a);
    gtk_widget_queue_draw(a->home_graph);
}

/* Las que se ven: las que faltan y las de las últimas doce horas. */
int task_shown(const Task *t) { return t->time > now_ms() - 12 * HOUR; }

/* ------------------------------------------------------------------ la bitácora de la noche */
/* La sesión abierta de esta noche; −1 si no hay. */
int log_open_now(const App *a)
{
    long long now = now_ms();
    for (int i = 0; i < a->nlog; i++) if (!a->log[i].finished && now - a->log[i].started < 16 * HOUR) return i;
    return -1;
}

/* Una tarea hecha queda en la bitácora como una nota, a la hora en que se hizo. */
static void put_in_log(LogSession *s, Task *t)
{
    LogEntry e;
    char when[24];
    log_entry_init(&e, "note", t->done);
    sas_fmt_iso(log_jd(t->time), when, sizeof when, 'T');
    log_set(&e, "text", t->text);
    log_set(&e, "telescope", t->scope);
    log_set(&e, "tarea", "hecha");
    log_set(&e, "tarea_prevista", when);
    log_add(s, &e);
    snprintf(t->session, sizeof t->session, "%s", s->id);
    snprintf(t->entry, sizeof t->entry, "%s", e.id);
    log_entry_free(&e);
}

/* Al empezar una bitácora entran las que ya se hicieron esta noche (los flats del atardecer, por ejemplo). 1 si hubo. */
int tasks_into_log(App *a, LogSession *s)
{
    int n = 0;
    if (s->finished) return 0;
    for (int i = 0; i < a->tasks.n; i++) {
        Task *t = &a->tasks.t[i];
        if (!t->done || t->entry[0] || t->done < s->started - 8 * HOUR || t->done > s->started + 16 * HOUR) continue;
        put_in_log(s, t);
        n++;
    }
    if (n) save(a);
    return n;
}

static void set_done(App *a, const char *id, int done)
{
    Task *t = tasks_find(&a->tasks, id);
    if (!t || done == (t->done != 0)) return;
    if (done) {
        t->done = now_ms();
        t->told = 1;
        int i = log_open_now(a);
        if (i >= 0) {
            put_in_log(&a->log[i], t);
            char s[64], what[160];
            snprintf(s, sizeof s, "%s", a->log[i].name);
            snprintf(what, sizeof what, "%s", t->text);
            save(a);
            if (!log_save(&a->log[i], app_user_dir())) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar la bitácora en %s."), app_user_dir());
            log_reload(a, NULL);
            app_status(a, _("«%s» quedó anotada en «%s»"), what, s);
        }
    } else {
        /* se desmarca: su nota se va, si la bitácora sigue abierta */
        t->done = 0;
        for (int i = 0; t->entry[0] && i < a->nlog; i++) {
            if (strcmp(a->log[i].id, t->session) || a->log[i].finished) continue;
            if (log_remove(&a->log[i], t->entry)) log_save(&a->log[i], app_user_dir());
            t->entry[0] = t->session[0] = 0;
            save(a);
            log_reload(a, NULL);
            break;
        }
    }
    changed(a);
}

/* ------------------------------------------------------------------ agregar y corregir */
static void hm(const App *a, long long ms, char *out, size_t n) { fmt_local(site(a), log_jd(ms), "hm", out, n); }

/* La hora local escrita, en la fecha más cercana a near. 0 si no se entiende. */
static int read_hm(const App *a, const char *text, long long near, long long *ms)
{
    int h, m, n = 0;
    if (sscanf(text, " %d : %d %n", &h, &m, &n) != 2 || text[n] || h < 0 || h > 23 || m < 0 || m > 59) return 0;
    double jd = log_jd(near), off = site_offset(site(a), jd) / 24, day = floor(jd + off - 0.5) + 0.5, best = NAN;
    for (int k = -1; k <= 1; k++) {
        double t = day + k + (h + m / 60.0) / 24 - off;
        if (isnan(best) || fabs(t - jd) < fabs(best - jd)) best = t;
    }
    *ms = log_ms(best);
    return 1;
}

/* id NULL: una nueva a esa hora. */
void task_dialog(App *a, const char *id, long long time)
{
    const Task *t = id ? tasks_find(&a->tasks, id) : NULL;
    const SasProfile *p = &a->st.profile;
    if (id && !t) return;
    char h[16], keep[12] = "";
    if (t) { time = t->time; snprintf(keep, sizeof keep, "%s", t->id); }
    GtkWidget *d = gtk_dialog_new_with_buttons(t ? _("Corregir la tarea") : _("Una tarea para esta noche"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    GtkWidget *tb = gtk_table_new(3, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(tb), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), tb, TRUE, TRUE, 0);
    GtkWidget *what = ob_row(tb, 0, _("Qué hay que hacer:"), gtk_combo_box_entry_new_text()), *e = gtk_bin_get_child(GTK_BIN(what));
    for (guint i = 0; i < G_N_ELEMENTS(COMMON); i++) gtk_combo_box_append_text(GTK_COMBO_BOX(what), _(COMMON[i]));
    gtk_entry_set_activates_default(GTK_ENTRY(e), TRUE);
    gtk_widget_set_size_request(what, 280, -1);
    if (t) gtk_entry_set_text(GTK_ENTRY(e), t->text);
    GtkWidget *when = ob_row(tb, 1, _("Hora local:"), gtk_entry_new());
    hm(a, time, h, sizeof h);
    gtk_entry_set_text(GTK_ENTRY(when), h);
    GtkWidget *sc = ob_row(tb, 2, _("Instrumento:"), gtk_combo_box_new_text());
    gtk_combo_box_append_text(GTK_COMBO_BOX(sc), "—");
    int k = 0, n = 1;
    for (int i = 0; i < p->ngear; i++) {
        if (strcmp(p->gear[i].kind, "telescope")) continue;
        gtk_combo_box_append_text(GTK_COMBO_BOX(sc), p->gear[i].name);
        if (t && !strcmp(p->gear[i].name, t->scope)) k = n;
        n++;
    }
    if (t && t->scope[0] && !k) { gtk_combo_box_append_text(GTK_COMBO_BOX(sc), t->scope); k = n; }
    gtk_combo_box_set_active(GTK_COMBO_BOX(sc), k);
    gtk_widget_show_all(d);
    while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        long long ms;
        char *x = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(e))));
        if (!*x || !read_hm(a, gtk_entry_get_text(GTK_ENTRY(when)), time, &ms)) {
            ob_message(a, GTK_MESSAGE_WARNING, _("Escribí qué hay que hacer y la hora, por ejemplo 20:35."));
            g_free(x);
            continue;
        }
        char *g = gtk_combo_box_get_active(GTK_COMBO_BOX(sc)) > 0 ? gtk_combo_box_get_active_text(GTK_COMBO_BOX(sc)) : NULL;
        /* se busca de nuevo: con el diálogo abierto la lista pudo cambiar */
        Task *q = keep[0] ? tasks_find(&a->tasks, keep) : NULL;
        if (q) {
            snprintf(q->text, sizeof q->text, "%s", x);
            snprintf(q->scope, sizeof q->scope, "%s", g ? g : "");
            if (strcmp(gtk_entry_get_text(GTK_ENTRY(when)), h)) tasks_move(&a->tasks, keep, ms);
        } else tasks_add(&a->tasks, x, g ? g : "", !strcmp(gtk_entry_get_text(GTK_ENTRY(when)), h) ? time : ms);
        g_free(g);
        g_free(x);
        changed(a);
        break;
    }
    gtk_widget_destroy(d);
}

/* ------------------------------------------------------------------ los menús */
static void menu_item(GtkWidget *m, const char *text, GCallback cb, App *a, const char *id, long long time, int n)
{
    GtkWidget *i = text ? gtk_menu_item_new_with_label(text) : gtk_separator_menu_item_new();
    if (cb) {
        long long *t = g_new(long long, 1);
        *t = time;
        g_object_set_data_full(G_OBJECT(i), "time", t, g_free);
        g_object_set_data_full(G_OBJECT(i), "id", g_strdup(id), g_free);
        g_object_set_data(G_OBJECT(i), "n", GINT_TO_POINTER(n));
        g_signal_connect(i, "activate", cb, a);
    } else gtk_widget_set_sensitive(i, FALSE);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), i);
}

#define ID(w) ((const char *)g_object_get_data(G_OBJECT(w), "id"))
#define TIME(w) (*(long long *)g_object_get_data(G_OBJECT(w), "time"))
static void on_quick(GtkWidget *w, App *a) { tasks_add(&a->tasks, _(COMMON[GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "n"))]), "", TIME(w)); changed(a); }
static void on_other(GtkWidget *w, App *a) { task_dialog(a, NULL, TIME(w)); }
static void on_change(GtkWidget *w, App *a) { task_dialog(a, ID(w), 0); }
static void on_toggle(GtkWidget *w, App *a) { Task *t = tasks_find(&a->tasks, ID(w)); if (t) set_done(a, ID(w), !t->done); }
static void on_drop(GtkWidget *w, App *a) { tasks_remove(&a->tasks, ID(w)); changed(a); }

static void on_later(GtkWidget *w, App *a)
{
    const Task *t = tasks_find(&a->tasks, ID(w));
    if (!t) return;
    long long now = now_ms();
    tasks_move(&a->tasks, ID(w), MAX(t->time, now) + 10 * 60000);
    changed(a);
}

static void popup(GtkWidget *m, GdkEventButton *e)
{
    gtk_widget_show_all(m);
    g_signal_connect(m, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    gtk_menu_popup(GTK_MENU(m), NULL, NULL, NULL, NULL, e ? e->button : 0, e ? e->time : gtk_get_current_event_time());
}

static void items_of(GtkWidget *m, App *a, const Task *t)
{
    char h[16], b[200];
    hm(a, t->time, h, sizeof h);
    snprintf(b, sizeof b, "%s · %s", h, t->text);
    menu_item(m, b, NULL, a, NULL, 0, 0);
    menu_item(m, t->done ? _("Todavía no la hice") : _("Hecha"), G_CALLBACK(on_toggle), a, t->id, 0, 0);
    if (!t->done) {
        menu_item(m, _("Posponer 10 minutos"), G_CALLBACK(on_later), a, t->id, 0, 0);
        menu_item(m, _("Corregir…"), G_CALLBACK(on_change), a, t->id, 0, 0);
    }
    menu_item(m, _("Quitar"), G_CALLBACK(on_drop), a, t->id, 0, 0);
}

/* El clic derecho en el gráfico: sobre una tarea (id), lo suyo; y siempre, agregar una a esa hora. */
void tasks_menu(App *a, const char *id, long long time, GdkEventButton *e)
{
    GtkWidget *m = gtk_menu_new();
    const Task *t = id ? tasks_find(&a->tasks, id) : NULL;
    char h[16], b[80];
    if (t) { items_of(m, a, t); menu_item(m, NULL, NULL, a, NULL, 0, 0); }
    hm(a, time, h, sizeof h);
    snprintf(b, sizeof b, _("Agregar a las %s:"), h);
    menu_item(m, b, NULL, a, NULL, 0, 0);
    for (guint i = 0; i < G_N_ELEMENTS(COMMON); i++) menu_item(m, _(COMMON[i]), G_CALLBACK(on_quick), a, NULL, time, (int)i);
    menu_item(m, _("Otra tarea…"), G_CALLBACK(on_other), a, NULL, time, 0);
    popup(m, e);
}

/* ------------------------------------------------------------------ la columna izquierda */
static void on_check(GtkToggleButton *b, App *a) { set_done(a, ID(b), gtk_toggle_button_get_active(b)); }

static gboolean on_row_press(GtkWidget *w, GdkEventButton *e, App *a)
{
    const Task *t = tasks_find(&a->tasks, ID(w));
    if (e->button != 3 || !t) return FALSE;
    GtkWidget *m = gtk_menu_new();
    items_of(m, a, t);
    popup(m, e);
    return TRUE;
}

static void on_new_task(GtkButton *b, App *a)
{
    long long t = now_ms() + HOUR;
    task_dialog(a, NULL, t - t % 300000);
}

static void on_close(GtkButton *b, App *a) { night_close(a, NULL); }

/* Cuándo sale el Sol en la noche de una sesión (ms). */
static long long sunrise(const App *a, const LogSession *s)
{
    SkyNight k;
    SasSite pl;
    log_place(a, s, &pl);
    if (isnan(s->lat)) pl = *site(a);
    sn_night(log_jd(s->started), pl.lat, pl.lon, &k);
    return isnan(k.sunrise) ? s->started + 10 * HOUR : log_ms(k.sunrise);
}

static void row_text(App *a, GtkWidget *l, const Task *t)
{
    char h[16], c[48];
    long long left = t->time - now_ms();
    hm(a, t->done ? t->done : t->time, h, sizeof h);
    if (t->done) snprintf(c, sizeof c, "%s", _("hecha"));
    else tasks_countdown(left, c, sizeof c);
    /* lo que toca ahora, en negrita y con color; lo hecho, tachado */
    int due = !t->done && left <= 0, soon = !t->done && left > 0 && left < 10 * 60000;
    const char *col = a->st.night ? "#ff4040" : "#b02000";
    char *m = g_markup_printf_escaped(t->done ? "<s>%s</s>\n<small>%s · %s%s%s</small>" : due || soon ? "<b>%s</b>\n<small>%s · %s%s%s</small>" :
                                      "%s\n<small>%s · %s%s%s</small>", t->text, h, c, t->scope[0] ? " · " : "", t->scope);
    char *x = due ? g_strdup_printf("<span foreground=\"%s\">%s</span>", col, m) : g_strdup(m);
    if (strcmp(gtk_label_get_label(GTK_LABEL(l)), x)) gtk_label_set_markup(GTK_LABEL(l), x);
    g_free(x);
    g_free(m);
}

static void close_text(App *a, GtkWidget *l)
{
    int i = log_open_now(a);
    char h[16], c[48];
    if (i < 0) return;
    long long t = sunrise(a, &a->log[i]);
    hm(a, t, h, sizeof h);
    tasks_countdown(t - now_ms(), c, sizeof c);
    char *m = g_markup_printf_escaped(_("Cerrar la noche…\n<small>sale el Sol %s · %s</small>"), h, c);
    if (strcmp(gtk_label_get_label(GTK_LABEL(l)), m)) gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
}

static guint pending;

static gboolean fill_now(gpointer d)
{
    App *a = d;
    pending = 0;
    gtk_widget_set_visible(a->home_close, log_open_now(a) >= 0);
    GList *l = gtk_container_get_children(GTK_CONTAINER(a->tasks_box));
    for (GList *k = l; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(l);
    int n = 0;
    for (int i = 0; i < a->tasks.n; i++) {
        const Task *t = &a->tasks.t[i];
        if (!task_shown(t)) continue;
        GtkWidget *b = gtk_check_button_new(), *x = gtk_label_new("");
        gtk_misc_set_alignment(GTK_MISC(x), 0, 0.5);
        gtk_label_set_ellipsize(GTK_LABEL(x), PANGO_ELLIPSIZE_END);
        gtk_widget_set_size_request(x, 184, -1);            /* si no, GTK 2 lo deja en el mínimo */
        gtk_container_add(GTK_CONTAINER(b), x);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(b), t->done != 0);
        gtk_widget_set_tooltip_text(b, _("Marcala al hacerla: queda anotada en la bitácora de la noche. Clic derecho: posponer, corregir o quitar"));
        g_object_set_data_full(G_OBJECT(b), "id", g_strdup(t->id), g_free);
        g_object_set_data(G_OBJECT(b), "text", x);
        g_signal_connect(b, "toggled", G_CALLBACK(on_check), a);
        g_signal_connect(b, "button-press-event", G_CALLBACK(on_row_press), a);
        row_text(a, x, t);
        gtk_box_pack_start(GTK_BOX(a->tasks_box), b, FALSE, FALSE, 0);
        n++;
    }
    if (log_open_now(a) >= 0) {
        GtkWidget *b = gtk_button_new(), *x = gtk_label_new("");
        gtk_misc_set_alignment(GTK_MISC(x), 0, 0.5);
        gtk_container_add(GTK_CONTAINER(b), x);
        gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
        g_object_set_data(G_OBJECT(b), "close", x);
        g_signal_connect(b, "clicked", G_CALLBACK(on_close), a);
        close_text(a, x);
        gtk_box_pack_start(GTK_BOX(a->tasks_box), b, FALSE, FALSE, 0);
        n++;
    }
    if (!n) {
        GtkWidget *x = gtk_label_new(NULL);
        char *m = g_markup_printf_escaped("<small>%s</small>", _("Clic derecho en el gráfico de esta noche, a la hora que quieras."));
        gtk_label_set_markup(GTK_LABEL(x), m);
        g_free(m);
        gtk_label_set_line_wrap(GTK_LABEL(x), TRUE);
        gtk_misc_set_alignment(GTK_MISC(x), 0, 0);
        gtk_widget_set_size_request(x, 200, -1);
        gtk_box_pack_start(GTK_BOX(a->tasks_box), x, FALSE, FALSE, 0);
    }
    gtk_widget_show_all(a->tasks_box);
    GtkRequisition r;
    gtk_widget_size_request(a->tasks_box, &r);
    gtk_widget_set_size_request(a->tasks_sw, -1, MIN(r.height + 2, 136));       /* hasta tres y pico; después, con barra */
    return FALSE;
}

/* En un rato libre: la llaman también los propios renglones, que se rehacen. */
void tasks_fill(App *a) { if (!pending) pending = g_idle_add(fill_now, a); }

GtkWidget *tasks_build(App *a)
{
    GtkWidget *f = gtk_frame_new(NULL), *h = gtk_hbox_new(FALSE, 4), *v = gtk_vbox_new(FALSE, 2), *b = gtk_button_new_with_label("+");
    gtk_box_pack_start(GTK_BOX(h), gtk_label_new(_("Tareas de la noche")), FALSE, FALSE, 0);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(b, _("Agregar una tarea"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_new_task), a);
    gtk_box_pack_start(GTK_BOX(h), b, FALSE, FALSE, 0);
    gtk_frame_set_label_widget(GTK_FRAME(f), h);
    a->tasks_box = v;
    a->tasks_sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(a->tasks_sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(a->tasks_sw), v);
    gtk_viewport_set_shadow_type(GTK_VIEWPORT(gtk_bin_get_child(GTK_BIN(a->tasks_sw))), GTK_SHADOW_NONE);
    gtk_container_add(GTK_CONTAINER(f), a->tasks_sw);
    return f;
}

/* ------------------------------------------------------------------ los avisos */
/* Una ventanita que no traba lo demás. */
static GtkWidget *notice(App *a, const char *title, const char *text)
{
    GtkWidget *d = gtk_dialog_new();
    gtk_window_set_title(GTK_WINDOW(d), "Observatorium");
    gtk_window_set_transient_for(GTK_WINDOW(d), GTK_WINDOW(a->win));
    gtk_window_set_position(GTK_WINDOW(d), GTK_WIN_POS_CENTER_ON_PARENT);
    gtk_window_set_resizable(GTK_WINDOW(d), FALSE);
    gtk_window_set_focus_on_map(GTK_WINDOW(d), FALSE);      /* lo que se esté escribiendo sigue */
    char *m = g_markup_printf_escaped("<big><b>%s</b></big>\n%s", title, text);
    GtkWidget *l = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_misc_set_padding(GTK_MISC(l), 16, 12);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), l, TRUE, TRUE, 0);
    gtk_window_set_urgency_hint(GTK_WINDOW(a->win), TRUE);
    gdk_beep();
    return d;
}

static void on_due(GtkDialog *d, int r, App *a)
{
    char id[12];
    snprintf(id, sizeof id, "%s", ID(d));
    gtk_window_set_urgency_hint(GTK_WINDOW(a->win), FALSE);
    gtk_widget_destroy(GTK_WIDGET(d));
    if (r == 1) set_done(a, id, 1);
    if (r == 2 && tasks_find(&a->tasks, id)) { tasks_move(&a->tasks, id, now_ms() + 10 * 60000); changed(a); }
}

static void on_dawn(GtkDialog *d, int r, App *a)
{
    char id[64];
    snprintf(id, sizeof id, "%s", ID(d));
    gtk_window_set_urgency_hint(GTK_WINDOW(a->win), FALSE);
    gtk_widget_destroy(GTK_WIDGET(d));
    if (r == 1) night_close(a, id);
}

static GHashTable *asked;               /* las sesiones por las que ya se preguntó */

static void ask_dawn(App *a, const LogSession *s)
{
    char *t = g_strdup_printf(_("«%s» sigue abierta. ¿La cerramos? Se repasan las tareas pendientes y se sella."), s->name);
    GtkWidget *d = notice(a, _("Salió el Sol"), t);
    g_free(t);
    gtk_dialog_add_buttons(GTK_DIALOG(d), _("Más tarde"), 2, _("Cerrar la noche…"), 1, NULL);
    g_object_set_data_full(G_OBJECT(d), "id", g_strdup(s->id), g_free);
    g_signal_connect(d, "response", G_CALLBACK(on_dawn), a);
    gtk_widget_show_all(d);
}

/* Una sesión recién creada con fecha de una noche que ya pasó no se ofrece cerrar: se la está pasando en limpio. */
void night_dont_ask(const char *id)
{
    if (!asked) asked = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    g_hash_table_insert(asked, g_strdup(id), GINT_TO_POINTER(1));
}

static gboolean tick(gpointer d)
{
    App *a = d;
    long long now = now_ms();
    int fired = 0;
    static int minute = -1;
    GList *l = gtk_container_get_children(GTK_CONTAINER(a->tasks_box));
    for (GList *k = l; k; k = k->next) {
        const Task *t = ID(k->data) ? tasks_find(&a->tasks, ID(k->data)) : NULL;
        GtkWidget *c = g_object_get_data(G_OBJECT(k->data), "close");
        if (t) row_text(a, g_object_get_data(G_OBJECT(k->data), "text"), t);
        if (c) close_text(a, c);
    }
    g_list_free(l);
    /* con un diálogo abierto los avisos esperan */
    if (gtk_grab_get_current()) return TRUE;
    for (int i = 0; i < a->tasks.n && !fired; i++) {
        Task *t = &a->tasks.t[i];
        if (t->told || t->done || t->time > now) continue;
        t->told = fired = 1;
        if (now - t->time > 2 * HOUR) continue;             /* de cuando la app estaba cerrada: ya se ve en la lista */
        char h[16], *x;
        hm(a, t->time, h, sizeof h);
        x = g_strdup_printf("%s%s%s", h, t->scope[0] ? " · " : "", t->scope);
        GtkWidget *w = notice(a, t->text, x);
        g_free(x);
        gtk_dialog_add_buttons(GTK_DIALOG(w), _("Cerrar el aviso"), 3, _("Posponer 10 minutos"), 2, _("Hecha"), 1, NULL);
        g_object_set_data_full(G_OBJECT(w), "id", g_strdup(t->id), g_free);
        g_signal_connect(w, "response", G_CALLBACK(on_due), a);
        gtk_widget_show_all(w);
    }
    if (fired) save(a);
    if (now / 60000 % 1000000 == minute) return TRUE;       /* lo que sigue, una vez por minuto */
    minute = (int)(now / 60000 % 1000000);
    if (gtk_notebook_get_current_page(GTK_NOTEBOOK(a->center)) == PAGE_HOME) gtk_widget_queue_draw(a->home_graph);
    for (int i = 0; i < a->nlog; i++) {
        const LogSession *s = &a->log[i];
        if (s->finished || (asked && g_hash_table_lookup(asked, s->id)) || sunrise(a, s) > now) continue;
        night_dont_ask(s->id);
        ask_dawn(a, s);
        break;
    }
    return TRUE;
}

void tasks_start(App *a)
{
    tasks_load(&a->tasks, app_user_dir());
    tasks_fill(a);
    g_timeout_add(1000, tick, a);
}

/* ------------------------------------------------------------------ cerrar la noche */
/* Repasa la noche de una sesión (NULL: la abierta): qué pasó con cada tarea pendiente, una nota final, y la sella. */
void night_close(App *a, const char *id)
{
    int i = id ? -1 : log_open_now(a);
    for (int k = 0; id && k < a->nlog; k++) if (!strcmp(a->log[k].id, id)) i = k;
    if (i < 0 || a->log[i].finished) return;
    char sid[64];
    snprintf(sid, sizeof sid, "%s", a->log[i].id);
    log_show(a, sid);
    LogSession *s = log_current(a);
    if (!s) return;
    enum { MISSED, DONE, NEXT, DROP };
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Cerrar la noche"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               _("Dejarla abierta"), 2, _("Cerrar y sellar"), 1, NULL);
    GtkWidget *v = gtk_vbox_new(FALSE, 8), *sum = gtk_label_new(NULL);
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), v, TRUE, TRUE, 0);
    char *m = log_summary(a, s);
    gtk_label_set_markup(GTK_LABEL(sum), m);
    g_free(m);
    gtk_misc_set_alignment(GTK_MISC(sum), 0, 0);
    gtk_box_pack_start(GTK_BOX(v), sum, FALSE, FALSE, 0);
    /* las pendientes de esa noche */
    GPtrArray *ids = g_ptr_array_new_with_free_func(g_free), *combo = g_ptr_array_new();
    GtkWidget *t = gtk_table_new(1, 2, FALSE);
    long long until = MAX(sunrise(a, s) + 4 * HOUR, s->started + HOUR);
    for (int k = 0; k < a->tasks.n; k++) {
        const Task *q = &a->tasks.t[k];
        if (q->done || q->time < s->started - 8 * HOUR || q->time > until) continue;
        char h[16];
        hm(a, q->time, h, sizeof h);
        char *lb = g_strdup_printf("%s · %s:", h, q->text);
        GtkWidget *c = ob_row(t, (int)ids->len, lb, gtk_combo_box_new_text());
        g_free(lb);
        gtk_combo_box_append_text(GTK_COMBO_BOX(c), _("No se hizo"));
        gtk_combo_box_append_text(GTK_COMBO_BOX(c), _("Se hizo"));
        gtk_combo_box_append_text(GTK_COMBO_BOX(c), _("Pasarla a la próxima noche, a la misma hora"));
        gtk_combo_box_append_text(GTK_COMBO_BOX(c), _("Quitarla sin anotar nada"));
        gtk_combo_box_set_active(GTK_COMBO_BOX(c), MISSED);
        g_ptr_array_add(ids, g_strdup(q->id));
        g_ptr_array_add(combo, c);
    }
    if (ids->len) {
        GtkWidget *f = gtk_frame_new(_("Tareas pendientes"));
        gtk_container_add(GTK_CONTAINER(f), t);
        gtk_box_pack_start(GTK_BOX(v), f, FALSE, FALSE, 0);
    } else { g_object_ref_sink(t); g_object_unref(t); }
    GtkWidget *nl = gtk_label_new(_("Para terminar, si querés, cómo estuvo la noche:")), *sw = gtk_scrolled_window_new(NULL, NULL), *tv = gtk_text_view_new();
    gtk_misc_set_alignment(GTK_MISC(nl), 0, 0.5);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(tv), FALSE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_widget_set_size_request(sw, 460, 70);
    gtk_box_pack_start(GTK_BOX(v), nl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    GtkWidget *w = gtk_label_new(_("Al sellarla, lo escrito ya no cambia. Después solo se le suman adendas, cada una con su fecha. No se puede deshacer."));
    gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
    gtk_widget_set_size_request(w, 460, -1);
    gtk_misc_set_alignment(GTK_MISC(w), 0, 0);
    gtk_box_pack_start(GTK_BOX(v), w, FALSE, FALSE, 0);
    gtk_widget_show_all(d);
    if (gtk_dialog_run(GTK_DIALOG(d)) == 1) {
        long long now = now_ms(), end = MIN(now, MAX(sunrise(a, s), s->started));       /* las notas quedan en esa noche */
        for (int k = 0; k < s->ne; k++) end = MAX(end, s->e[k].time);
        GString *miss = g_string_new(NULL);
        for (guint k = 0; k < ids->len; k++) {
            Task *q = tasks_find(&a->tasks, ids->pdata[k]);
            int r = gtk_combo_box_get_active(GTK_COMBO_BOX(combo->pdata[k]));
            if (!q) continue;
            if (r == DONE) { q->done = MIN(q->time, now); q->told = 1; put_in_log(s, q); }
            else if (r == NEXT) {
                long long t = q->time + 24 * HOUR;
                while (t < now) t += 24 * HOUR;
                tasks_move(&a->tasks, q->id, t);
            }
            else {
                if (r == MISSED) g_string_append_printf(miss, "%s%s", miss->len ? ", " : "", q->text);
                tasks_remove(&a->tasks, q->id);
            }
        }
        if (miss->len) {
            LogEntry e;
            char *x = g_strdup_printf(_("Quedó sin hacer: %s."), miss->str);
            log_entry_init(&e, "note", end);
            log_set(&e, "text", x);
            log_set(&e, "tarea", "pendiente");
            log_add(s, &e);
            log_entry_free(&e);
            g_free(x);
        }
        g_string_free(miss, TRUE);
        GtkTextIter p, q;
        GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
        gtk_text_buffer_get_bounds(b, &p, &q);
        char *x = g_strstrip(gtk_text_buffer_get_text(b, &p, &q, FALSE));
        if (*x) {
            LogEntry e;
            log_entry_init(&e, "note", end);
            log_set(&e, "text", x);
            log_add(s, &e);
            log_entry_free(&e);
        }
        g_free(x);
        log_seal(s, now);
        if (log_commit(a)) { changed(a); app_status(a, _("Noche cerrada: la bitácora quedó sellada.")); }
        else { tasks_free(&a->tasks); tasks_load(&a->tasks, app_user_dir()); tasks_fill(a); }
    }
    g_ptr_array_free(ids, TRUE);
    g_ptr_array_free(combo, TRUE);
    gtk_widget_destroy(d);
}
