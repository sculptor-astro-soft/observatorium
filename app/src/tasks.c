/* Observatorium — los eventos de la noche (core/tasks.h): los recordatorios, con cuenta regresiva y aviso, y las tareas. Se ven
 * en el gráfico de «Esta noche», en la columna izquierda y entre lo anotado en la bitácora abierta. Y el cierre de la noche.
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

static long long now_ms(void) { return log_ms(sas_jd_now()); }

static const SasSite *site(const App *a)
{
    static SasSite none;
    none.tz_hours = NAN;
    return a->cur >= 0 ? &a->st.profile.sites[a->cur] : &none;
}

static void save(App *a)
{
    if (!tasks_save(&a->tasks, app_user_dir())) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudieron guardar los eventos de la noche en %s."), app_user_dir());
}

static void changed(App *a)
{
    save(a);
    tasks_fill(a);
    log_refresh(a);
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

/* Un evento hecho queda en la bitácora como una nota, a la hora en que se hizo. */
static void put_in_log(LogSession *s, Task *t)
{
    LogEntry e;
    char when[24];
    log_entry_init(&e, "note", t->done);
    sas_fmt_iso(log_jd(t->time), when, sizeof when, 'T');
    log_set(&e, "text", t->text);
    if (strchr(t->scopes, '\n')) log_set(&e, "instrumentos", t->scopes);
    else log_scope_set(&e, t->scopes);
    log_set(&e, "tarea", "hecha");
    log_set(&e, "tarea_tipo", t->timer ? "recordatorio" : "tarea");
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
        if (!t->done || !t->keep || t->entry[0] || t->done < s->started - 8 * HOUR || t->done > s->started + 16 * HOUR) continue;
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
        int i = t->keep ? log_open_now(a) : -1;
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

/* Los instrumentos que se pueden elegir: los de la bitácora abierta y los telescopios del perfil. */
static int choices(const App *a, const char **out, int max)
{
    const SasProfile *p = &a->st.profile;
    int i = log_open_now(a), n = i >= 0 ? log_scopes(&a->log[i], out, max) : 0;
    for (int k = 0; k < p->ngear && n < max; k++) {
        int have = strcmp(p->gear[k].kind, "telescope") != 0;
        for (int j = 0; j < n && !have; j++) have = !strcmp(out[j], p->gear[k].name);
        if (!have) out[n++] = p->gear[k].name;
    }
    return n;
}

typedef struct { GtkWidget *timer, *keep, *all, *box; int touched; } EventForm;

/* Un recordatorio es de la observación y va a la bitácora; una tarea, en principio, no. Si se tocó el casillero, queda. */
static void on_kind(GtkToggleButton *b, EventForm *f)
{
    int t = f->touched;
    if (!t) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(f->keep), gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(f->timer)));
    f->touched = t;
}

static void on_keep(GtkToggleButton *b, EventForm *f) { f->touched = 1; }
static void on_all(GtkToggleButton *b, EventForm *f) { gtk_widget_set_sensitive(f->box, !gtk_toggle_button_get_active(b)); }

/* id NULL: uno nuevo a esa hora; timer: recordatorio o tarea. */
static void dialog(App *a, const char *id, long long time, int timer, const char *text)
{
    const Task *t = id ? tasks_find(&a->tasks, id) : NULL;
    if (id && !t) return;
    char h[16], keep[12] = "", names[16][96];
    const char *sc[16];
    int n = choices(a, sc, 16);
    GtkWidget *ck[16];
    EventForm f;
    memset(&f, 0, sizeof f);
    /* copias: con el diálogo abierto la bitácora se puede volver a leer */
    for (int i = 0; i < n; i++) g_strlcpy(names[i], sc[i], sizeof names[i]);
    if (t) { time = t->time; timer = t->timer; snprintf(keep, sizeof keep, "%s", t->id); }
    GtkWidget *d = gtk_dialog_new_with_buttons(t ? _("Corregir") : timer ? _("Agregar un recordatorio") : _("Agregar una tarea"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, t ? GTK_STOCK_OK : GTK_STOCK_ADD, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    GtkWidget *tb = gtk_table_new(6, 2, FALSE), *v = gtk_vbox_new(FALSE, 0), *iv = gtk_vbox_new(FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(tb), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), tb, TRUE, TRUE, 0);
    GtkWidget *e = ob_row(tb, 0, _("Qué hay que hacer:"), gtk_entry_new());
    gtk_widget_set_size_request(e, 300, -1);
    if (t || text) gtk_entry_set_text(GTK_ENTRY(e), t ? t->text : text);
    GtkWidget *when = ob_row(tb, 1, _("Hora local:"), gtk_entry_new());
    hm(a, time, h, sizeof h);
    gtk_entry_set_text(GTK_ENTRY(when), h);
    f.timer = gtk_radio_button_new_with_label(NULL, _("Recordatorio: con cuenta regresiva y aviso a la hora"));
    GtkWidget *task = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(f.timer), _("Tarea: algo aparte de la observación, sin cronómetro"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(timer ? f.timer : task), TRUE);
    gtk_box_pack_start(GTK_BOX(v), f.timer, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), task, FALSE, FALSE, 0);
    ob_row(tb, 2, _("Qué es:"), v);
    f.all = gtk_check_button_new_with_label(_("Todos: un evento transversal a la noche"));
    f.box = gtk_vbox_new(FALSE, 0);
    gtk_box_pack_start(GTK_BOX(iv), f.all, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(iv), f.box, FALSE, FALSE, 0);
    for (int i = 0; i < n; i++) {
        char *l = scope_label(names[i]);
        ck[i] = gtk_check_button_new_with_label(l);
        g_free(l);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ck[i]), t && t->scopes[0] && tasks_is_of(t, names[i]));
        gtk_box_pack_start(GTK_BOX(f.box), ck[i], FALSE, FALSE, 0);
    }
    g_signal_connect(f.all, "toggled", G_CALLBACK(on_all), &f);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(f.all), !t || !t->scopes[0]);
    ob_row(tb, 3, _("Instrumentos:"), iv);
    f.keep = ob_row(tb, 4, "", gtk_check_button_new_with_label(_("Guardar también en la bitácora al hacerlo")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(f.keep), t ? t->keep : timer);
    f.touched = t != NULL;
    g_signal_connect(f.keep, "toggled", G_CALLBACK(on_keep), &f);
    g_signal_connect(f.timer, "toggled", G_CALLBACK(on_kind), &f);
    gtk_widget_show_all(d);
    gtk_widget_grab_focus(e);
    while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        long long ms;
        char *x = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(e))));
        if (!*x || !read_hm(a, gtk_entry_get_text(GTK_ENTRY(when)), time, &ms)) {
            ob_message(a, GTK_MESSAGE_WARNING, _("Escribí qué hay que hacer y la hora, por ejemplo 20:35."));
            g_free(x);
            continue;
        }
        if (!strcmp(gtk_entry_get_text(GTK_ENTRY(when)), h)) ms = time;
        GString *in = g_string_new(NULL);
        if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(f.all)))
            for (int i = 0; i < n; i++)
                if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ck[i]))) g_string_append_printf(in, "%s%s", in->len ? "\n" : "", names[i]);
        /* se busca de nuevo: con el diálogo abierto la lista pudo cambiar */
        Task *q = keep[0] ? tasks_find(&a->tasks, keep) : tasks_add(&a->tasks, x, 1, ms);
        if (q) {
            snprintf(q->text, sizeof q->text, "%s", x);
            snprintf(q->scopes, sizeof q->scopes, "%s", in->str);
            q->timer = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(f.timer));
            q->keep = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(f.keep));
            if (q->time != ms) tasks_move(&a->tasks, keep, ms);
        }
        g_string_free(in, TRUE);
        g_free(x);
        changed(a);
        break;
    }
    gtk_widget_destroy(d);
}

void task_dialog(App *a, const char *id, long long time, int timer) { dialog(a, id, time, timer, NULL); }
void task_dialog_text(App *a, const char *text, long long time) { dialog(a, NULL, time, 1, text); }

/* Desde un botón: a la hora que viene, redondeada. */
void task_new(App *a, int timer)
{
    long long t = now_ms() + HOUR / 2;
    task_dialog(a, NULL, t - t % 300000, timer);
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
static void on_add(GtkWidget *w, App *a) { task_dialog(a, NULL, TIME(w), GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "n"))); }
static void on_change(GtkWidget *w, App *a) { task_dialog(a, ID(w), 0, 0); }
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
    menu_item(m, t->done ? _("Todavía no está hecho") : _("Hecho"), G_CALLBACK(on_toggle), a, t->id, 0, 0);
    if (!t->done) {
        menu_item(m, _("Posponer 10 minutos"), G_CALLBACK(on_later), a, t->id, 0, 0);
        menu_item(m, _("Corregir…"), G_CALLBACK(on_change), a, t->id, 0, 0);
    }
    menu_item(m, _("Quitar"), G_CALLBACK(on_drop), a, t->id, 0, 0);
}

/* El clic derecho en el gráfico: sobre un evento (id), lo suyo; y siempre, agregar uno a esa hora. */
void tasks_menu(App *a, const char *id, long long time, GdkEventButton *e)
{
    GtkWidget *m = gtk_menu_new();
    const Task *t = id ? tasks_find(&a->tasks, id) : NULL;
    char h[16], b[80];
    if (t) { items_of(m, a, t); menu_item(m, NULL, NULL, a, NULL, 0, 0); }
    hm(a, time, h, sizeof h);
    snprintf(b, sizeof b, _("Agregar un recordatorio a las %s…"), h);
    menu_item(m, b, G_CALLBACK(on_add), a, NULL, time, 1);
    snprintf(b, sizeof b, _("Agregar una tarea a las %s…"), h);
    menu_item(m, b, G_CALLBACK(on_add), a, NULL, time, 0);
    popup(m, e);
}

/* Lo mismo, para los botones que tiene en la bitácora. */
void task_done(App *a, const char *id, int done) { set_done(a, id, done); }
void task_drop(App *a, const char *id) { tasks_remove(&a->tasks, id); changed(a); }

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

static void on_add_log(GtkButton *b, App *a) { log_add_ask(a); }
static void on_see_log(GtkButton *b, App *a) { log_tonight(a); }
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

/* «20:35 · faltan 2 h 05 min · Refractor 80/1200, ETX-90»: la cuenta regresiva es de los recordatorios. */
char *task_when(App *a, const Task *t)
{
    char h[16], c[48];
    hm(a, t->done ? t->done : t->time, h, sizeof h);
    GString *g = g_string_new(h);
    if (t->done) g_string_append_printf(g, " · %s", _("hecho"));
    else if (t->timer) g_string_append_printf(g, " · %s", tasks_countdown(t->time - now_ms(), c, sizeof c));
    else g_string_append_printf(g, " · %s", _("tarea"));
    for (const char *s = t->scopes; *s;) {
        size_t z = strcspn(s, "\n");
        char *one = g_strndup(s, z), *l = scope_label(one);
        g_string_append_printf(g, "%s%s", s == t->scopes ? " · " : ", ", l);
        g_free(l);
        g_free(one);
        s += z + (s[z] == '\n');
    }
    return g_string_free(g, FALSE);
}

static void row_text(App *a, GtkWidget *l, const Task *t)
{
    long long left = t->time - now_ms();
    char *when = task_when(a, t);
    /* lo que toca ahora, en negrita y con color; lo hecho, tachado */
    int due = !t->done && left <= 0, soon = !t->done && t->timer && left > 0 && left < 10 * 60000;
    const char *col = a->st.night ? "#ff4040" : "#b02000";
    char *m = g_markup_printf_escaped(t->done ? "<s>%s</s>\n<small>%s</small>" : due || soon ? "<b>%s</b>\n<small>%s</small>" : "%s\n<small>%s</small>", t->text, when);
    char *x = due ? g_strdup_printf("<span foreground=\"%s\">%s</span>", col, m) : g_strdup(m);
    if (strcmp(gtk_label_get_label(GTK_LABEL(l)), x)) gtk_label_set_markup(GTK_LABEL(l), x);
    g_free(x);
    g_free(m);
    g_free(when);
}

/* Junto al gráfico: lo próximo que viene. Sin nada pendiente, lo que hace el Sol. */
static void next_text(App *a)
{
    long long now = now_ms();
    const Task *t = tasks_next(&a->tasks, now);
    char in[48], *m = NULL;
    const char *col = a->st.night ? "#ff3030" : "#a05800";
    if (t && t->time - now < 24 * HOUR)
        m = g_markup_printf_escaped(_("<span foreground=\"%s\"><b>Próximo evento: %s, %s</b></span>"), col, t->text, tasks_in(t->time - now, in, sizeof in));
    else if (a->cur >= 0) {
        SkyNight k;
        const SasSite *s = site(a);
        sn_night(log_jd(now), s->lat, s->lon, &k);
        const double at[8] = { k.sunset, k.civil[0], k.nautical[0], k.dusk, k.dawn, k.nautical[1], k.civil[1], k.sunrise };
        static const char *const WHAT[8] = { N_("se pone el Sol"), N_("termina el crepúsculo civil"), N_("termina el crepúsculo náutico"), N_("empieza la noche cerrada"),
            N_("termina la noche cerrada"), N_("empieza el crepúsculo náutico"), N_("empieza el crepúsculo civil"), N_("sale el Sol") };
        for (int i = 0; i < 8 && !m; i++)
            if (!isnan(at[i]) && log_ms(at[i]) > now) m = g_markup_printf_escaped(_("Próximo evento: %s, %s"), _(WHAT[i]), tasks_in(log_ms(at[i]) - now, in, sizeof in));
    }
    if (!m) m = g_strdup("");
    if (strcmp(gtk_label_get_label(GTK_LABEL(a->home_event)), m)) gtk_label_set_markup(GTK_LABEL(a->home_event), m);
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
    next_text(a);
    gtk_widget_set_visible(a->home_close, log_open_now(a) >= 0);
    GList *l = gtk_container_get_children(GTK_CONTAINER(a->tasks_box));
    for (GList *k = l; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(l);
    int n = 0;
    for (int i = 0; i < 2 * a->tasks.n; i++) {              /* primero lo que falta; después, lo hecho */
        const Task *t = &a->tasks.t[i % a->tasks.n];
        if (!task_shown(t) || (t->done != 0) != (i >= a->tasks.n)) continue;
        GtkWidget *b = gtk_check_button_new(), *x = gtk_label_new("");
        gtk_misc_set_alignment(GTK_MISC(x), 0, 0.5);
        gtk_label_set_ellipsize(GTK_LABEL(x), PANGO_ELLIPSIZE_END);
        gtk_widget_set_size_request(x, 184, -1);            /* si no, GTK 2 lo deja en el mínimo */
        gtk_container_add(GTK_CONTAINER(b), x);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(b), t->done != 0);
        gtk_widget_set_tooltip_text(b, t->keep ? _("Marcalo al hacerlo: queda en la bitácora de la noche. Clic derecho: posponer, corregir o quitar") :
                                    _("Marcalo al hacerlo. Este no se guarda en la bitácora. Clic derecho: posponer, corregir o quitar"));
        g_object_set_data_full(G_OBJECT(b), "id", g_strdup(t->id), g_free);
        g_object_set_data(G_OBJECT(b), "text", x);
        g_signal_connect(b, "toggled", G_CALLBACK(on_check), a);
        g_signal_connect(b, "button-press-event", G_CALLBACK(on_row_press), a);
        row_text(a, x, t);
        gtk_box_pack_start(GTK_BOX(a->tasks_box), b, FALSE, FALSE, 0);
        n++;
    }
    /* lo que se envió desde el plan, lo último primero: es de la bitácora, acá solo se ve */
    const LogSession *s = log_open_now(a) >= 0 ? &a->log[log_open_now(a)] : NULL;
    for (int i = s ? s->ne - 1 : -1; i >= 0; i--) {
        const LogEntry *e = &s->e[i];
        if (!*log_get(e, "plan_objeto")) continue;
        GtkWidget *b = gtk_button_new(), *x = gtk_label_new(NULL);
        char h[16], *l = scope_label(log_scope(e));
        hm(a, e->time, h, sizeof h);
        char *m = g_markup_printf_escaped("✓ <s>%s</s>\n<small>%s · %s%s%s</small>", *log_get(e, "object") ? log_get(e, "object") : _("Observación"), h, _("del plan"), *l ? " · " : "", l);
        gtk_label_set_markup(GTK_LABEL(x), m);
        g_free(m);
        g_free(l);
        gtk_misc_set_alignment(GTK_MISC(x), 0, 0.5);
        gtk_label_set_ellipsize(GTK_LABEL(x), PANGO_ELLIPSIZE_END);
        gtk_widget_set_size_request(x, 184, -1);
        gtk_container_add(GTK_CONTAINER(b), x);
        gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
        gtk_widget_set_tooltip_text(b, _("Observado, desde el plan. Un clic lo muestra en la bitácora"));
        g_signal_connect(b, "clicked", G_CALLBACK(on_see_log), a);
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
        char *m = g_markup_printf_escaped("<small>%s</small>", _("Recordatorios y tareas: con el botón de abajo, o clic derecho en el gráfico de esta noche."));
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
    gtk_widget_set_size_request(a->tasks_sw, -1, MIN(r.height + 2, a->win->allocation.height < 840 ? 136 : 190));     /* después, con barra; en una pantalla baja, menos */
    return FALSE;
}

/* En un rato libre: la llaman también los propios renglones, que se rehacen. */
void tasks_fill(App *a) { if (!pending) pending = g_idle_add(fill_now, a); }

/* La ventana cambió de alto: si cruza el límite, la lista se acomoda. */
static gboolean on_height(GtkWidget *w, GdkEventConfigure *e, App *a)
{
    static int tall = -1;
    if ((e->height >= 840) != tall) { tall = e->height >= 840; tasks_fill(a); }
    return FALSE;
}

GtkWidget *tasks_build(App *a)
{
    GtkWidget *f = gtk_frame_new(_("Progreso de la noche")), *o = gtk_vbox_new(FALSE, 3), *v = gtk_vbox_new(FALSE, 2), *b = gtk_button_new(), *l = gtk_label_new(NULL);
    char *m = g_markup_printf_escaped("<b><big>+</big>  %s</b>", _("Agregar a la noche…"));
    gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    gtk_container_add(GTK_CONTAINER(b), l);
    gtk_widget_set_tooltip_text(b, _("Una observación, las condiciones, una nota, un recordatorio… (+)"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_add_log), a);
    a->tasks_box = v;
    a->tasks_sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(a->tasks_sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(a->tasks_sw), v);
    gtk_viewport_set_shadow_type(GTK_VIEWPORT(gtk_bin_get_child(GTK_BIN(a->tasks_sw))), GTK_SHADOW_NONE);
    gtk_box_pack_start(GTK_BOX(o), a->tasks_sw, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(o), b, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(f), o);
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
    char *t = g_strdup_printf(_("«%s» sigue abierta. ¿La cerramos? Se repasa lo pendiente y se sella."), s->name);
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
    next_text(a);
    log_events_tick(a);
    /* con un diálogo abierto los avisos esperan */
    if (gtk_grab_get_current()) return TRUE;
    static long long shown = -1;
    if (now / 60000 != shown) { shown = now / 60000; plan_refresh(a); forecast_side_fill(a); }
    for (int i = 0; i < a->tasks.n && !fired; i++) {
        Task *t = &a->tasks.t[i];
        if (t->told || t->done || t->time > now) continue;
        t->told = fired = 1;
        if (now - t->time > 2 * HOUR) continue;             /* de cuando la app estaba cerrada: ya se ve en la lista */
        if (!t->timer) { app_status(a, _("Es la hora: %s"), t->text); continue; }       /* una tarea no interrumpe */
        char *x = task_when(a, t);
        GtkWidget *w = notice(a, t->text, x);
        g_free(x);
        gtk_dialog_add_buttons(GTK_DIALOG(w), _("Cerrar el aviso"), 3, _("Posponer 10 minutos"), 2, _("Hecho"), 1, NULL);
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
    g_signal_connect(a->win, "configure-event", G_CALLBACK(on_height), a);
    log_refresh(a);                             /* la bitácora se leyó antes: le faltan los pendientes */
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
        gtk_combo_box_append_text(GTK_COMBO_BOX(c), _("Pasarlo a la próxima noche, a la misma hora"));
        gtk_combo_box_append_text(GTK_COMBO_BOX(c), _("Quitarlo sin anotar nada"));
        gtk_combo_box_set_active(GTK_COMBO_BOX(c), q->keep ? MISSED : DROP);
        g_ptr_array_add(ids, g_strdup(q->id));
        g_ptr_array_add(combo, c);
    }
    if (ids->len) {
        GtkWidget *f = gtk_frame_new(_("Quedó pendiente"));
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
            if (r == DONE) { q->done = MIN(q->time, now); q->told = 1; if (q->keep) put_in_log(s, q); }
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
