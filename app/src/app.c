/* Observatorium — la ventana principal (ver app.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "app_icon.h"
#include "cli.h"
#include "i18n.h"
#include "net.h"
#include "ob_icons.h"
#include "sculptor_icons.h"
#include "splash.h"
#include "splash_img.h"
#include "version.h"
#include "../core/datasets.h"
#include "../core/sastime.h"

#include <gdk/gdkkeysyms.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../core/sas_compat.h"

enum { P_THUMB, P_TEXT, P_INDEX, P_COLS };

void app_status(App *a, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    guint id = gtk_statusbar_get_context_id(GTK_STATUSBAR(a->statusbar), "main");
    gtk_statusbar_pop(GTK_STATUSBAR(a->statusbar), id);
    gtk_statusbar_push(GTK_STATUSBAR(a->statusbar), id, s);
    g_free(s);
}

void app_apply_theme(App *a)
{
    char **sys = g_strsplit(a->rc->str, "\n", -1);
    GPtrArray *f = g_ptr_array_new();
    for (int i = 0; sys[i]; i++) if (sys[i][0]) g_ptr_array_add(f, sys[i]);
    char *c = g_build_filename(app_datadir(), "themes", "classic.gtkrc", NULL), *n = g_build_filename(app_datadir(), "themes", "night.gtkrc", NULL);
    if (a->st.classic_theme) g_ptr_array_add(f, c);
    if (a->st.night) g_ptr_array_add(f, n);
    g_ptr_array_add(f, NULL);
    gtk_rc_set_default_files((char **)f->pdata);
    gtk_rc_reparse_all_for_settings(gtk_settings_get_default(), TRUE);
    gtk_rc_reset_styles(gtk_settings_get_default());
    g_ptr_array_free(f, TRUE);
    g_strfreev(sys);
    g_free(c);
    g_free(n);
    mapview_set_night(a->st.night);
    if (a->toolbar) sculptor_toolbar_apply(a->toolbar, a->st.night);
    if (a->win) gtk_widget_queue_draw(a->win);
}

/* ------------------------------------------------------------------ el lugar elegido */
static void set_sensitive(App *a, const char *action, int on)
{
    gtk_action_set_sensitive(gtk_action_group_get_action(a->actions, action), on);
}

static void side_fill(App *a)
{
    const SasProfile *p = &a->st.profile;
    const SasSite *s = a->cur >= 0 ? &p->sites[a->cur] : NULL;
    if (s) {
        char off[24];
        double o = site_offset(s, sas_jd_now());
        int m = (int)floor(fabs(o) * 60 + 0.5);
        snprintf(off, sizeof off, m % 60 ? "UTC%c%d:%02d" : "UTC%c%d", o < 0 ? '-' : '+', m / 60 % 100, m % 60);
        GString *g = g_string_new(NULL);
        char *t = g_markup_printf_escaped("<b>%s</b>\n%.3f°, %.3f°, %.0f m\n%s%s%s", s->name, s->lat, s->lon, s->height, off,
                                          s->tz[0] ? " · " : "", s->tz);
        g_string_append(g, t);
        g_free(t);
        if (a->cur == p->current) g_string_append_printf(g, "\n<i>%s</i>", _("El lugar por defecto"));
        gtk_label_set_markup(GTK_LABEL(a->place_label), g->str);
        g_string_free(g, TRUE);
        g = g_string_new(NULL);
        if (a->has_fc) { char *k = sky_text(&a->fc.sky); g_string_append(g, k); g_free(k); }
        if (s->bortle > 0 || s->sqm > 0 || s->nelm > 0) {
            g_string_append(g, g->len ? "\n\n" : "");
            g_string_append(g, _("Lo tuyo:"));
            if (s->bortle > 0) g_string_append_printf(g, _("\nBortle %g"), s->bortle);
            if (s->sqm > 0) g_string_append_printf(g, _("\nSQM %.2f"), s->sqm);
            if (s->nelm > 0) g_string_append_printf(g, _("\nMagnitud límite a ojo %.1f"), s->nelm);
        }
        if (!g->len) g_string_append(g, _("Sin datos todavía"));
        gtk_label_set_text(GTK_LABEL(a->sky_label), g->str);
        g_string_free(g, TRUE);
    } else {
        gtk_label_set_text(GTK_LABEL(a->place_label), _("Todavía no hay lugares."));
        gtk_label_set_text(GTK_LABEL(a->sky_label), _("Sin datos todavía"));
    }
    int n[3] = { 0, 0, 0 };
    for (int i = 0; i < p->ngear; i++) n[!strcmp(p->gear[i].kind, "telescope") ? 0 : !strcmp(p->gear[i].kind, "eyepiece") ? 1 : 2]++;
    char *t = g_strdup_printf(_("%s\nTelescopios: %d · oculares: %d · otros: %d"), p->observer[0] ? p->observer : _("Observador sin nombre"), n[0], n[1], n[2]);
    gtk_label_set_text(GTK_LABEL(a->profile_label), t);
    g_free(t);
    /* se esconden en vez de quedar apagados: GTK dibuja en blanco el relieve del texto apagado, también de noche */
    gtk_widget_set_visible(a->btn_default, s && a->cur != p->current);
    gtk_widget_set_visible(a->btn_edit, s != NULL);
    gtk_widget_set_visible(a->btn_remove, s != NULL);
    gtk_widget_set_sensitive(a->btn_update, s != NULL && !update_running());
    set_sensitive(a, "EditPlace", s != NULL);
    set_sensitive(a, "Update", s != NULL && !update_running());
}

void app_select(App *a, int place)
{
    const SasProfile *p = &a->st.profile;
    if (place >= p->nsites) place = p->nsites - 1;
    a->cur = place;
    a->has_fc = place >= 0 && fc_load_last(app_user_dir(), &p->sites[place], &a->fc);
    a->nnights = a->has_fc ? fc_nights(&a->fc, a->night, MAX_NIGHTS) : 0;
    a->tonight_i = a->has_fc ? fc_tonight(&a->fc, a->night, a->nnights, sas_jd_now()) : -1;
    a->hover = NAN;
    a->filling++;
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(a->places_view));
    if (place >= 0) {
        GtkTreePath *path = gtk_tree_path_new_from_indices(place, -1);
        gtk_tree_selection_select_path(sel, path);
        gtk_tree_path_free(path);
    } else gtk_tree_selection_unselect_all(sel);
    a->filling--;
    views_fill(a);
    side_fill(a);
    mapview_redraw(a->map);
}

static void places_fill(App *a)
{
    const SasProfile *p = &a->st.profile;
    Forecast *f = g_new(Forecast, 1);
    a->filling++;
    gtk_list_store_clear(a->places);
    for (int i = 0; i < p->nsites; i++) {
        const SasSite *s = &p->sites[i];
        FcNight n[MAX_NIGHTS];
        int ok = fc_load_last(app_user_dir(), s, f), k = ok ? fc_tonight(f, n, fc_nights(f, n, MAX_NIGHTS), sas_jd_now()) : -1;
        char *line = k >= 0 ? night_brief(&n[k]) : g_strdup(_("sin pronóstico"));
        char *t = g_markup_printf_escaped("<b>%s</b>%s\n<small>%s</small>", s->name, i == p->current ? " ★" : "", line);
        g_free(line);
        GdkPixbuf *pb = place_thumb(s, ok ? f : NULL, a->st.night);
        GtkTreeIter it;
        gtk_list_store_append(a->places, &it);
        gtk_list_store_set(a->places, &it, P_THUMB, pb, P_TEXT, t, P_INDEX, i, -1);
        g_object_unref(pb);
        g_free(t);
    }
    a->filling--;
    g_free(f);
}

void app_profile_changed(App *a, int select)
{
    settings_profile_begin(&a->st);
    places_fill(a);
    skymap_places_changed(a);
    app_select(a, select < 0 ? a->st.profile.current : select);
}

/* ------------------------------------------------------------------ el pronóstico */
static void on_updated(UpdateResult r, int saved, gpointer d)
{
    App *a = d;
    if (r == UP_NO_TOOL) app_status(a, _("Hace falta curl o wget para pedir el pronóstico."));
    else if (r == UP_NO_NET) app_status(a, _("El servidor del pronóstico no respondió. Se ve lo último guardado."));
    else if (r == UP_NO_TILE) app_status(a, _("El servicio no tiene pronóstico para tus lugares."));
    else if (saved) app_status(a, ngettext("%d pronóstico nuevo guardado", "%d pronósticos nuevos guardados", (unsigned long)saved), saved);
    else app_status(a, _("El pronóstico ya está al día."));
    places_fill(a);
    skymap_places_changed(a);
    app_select(a, a->cur);
}

void app_update(App *a, int force)
{
    if (!a->st.profile.nsites) { app_status(a, _("Agregá primero un lugar.")); return; }
    if (!update_start(&a->st.profile, force, on_updated, a)) return;
    app_status(a, _("Pidiendo el pronóstico…"));
    side_fill(a);
}

static gboolean at_start(gpointer d)
{
    App *a = d;
    if (a->st.clock_at_start) clock_check(a);
    if (a->st.profile.nsites && a->st.at_start != AT_START_NEVER && (a->st.at_start == AT_START_AUTO || ask_forecast_at_start(a))) app_update(a, 0);
    return FALSE;
}

/* ------------------------------------------------------------------ acciones */
static void show_page(App *a, int page) { gtk_notebook_set_current_page(GTK_NOTEBOOK(a->center), page); }
static void act_home(GtkAction *x, App *a) { show_page(a, PAGE_HOME); }
static void act_plan(GtkAction *x, App *a) { show_page(a, PAGE_PLAN); }
static void act_plan_import(GtkAction *x, App *a) { show_page(a, PAGE_PLAN); plan_import_ask(a); }
static void act_forecast(GtkAction *x, App *a) { show_page(a, PAGE_FORECAST); }
static void act_map(GtkAction *x, App *a) { show_page(a, PAGE_MAP); skymap_focus(a); }
static void act_archive(GtkAction *x, App *a) { show_page(a, PAGE_ARCHIVE); }
static void act_log(GtkAction *x, App *a) { show_page(a, PAGE_LOG); gtk_notebook_set_current_page(GTK_NOTEBOOK(a->left), 1); }
static void act_lists(GtkAction *x, App *a) { show_page(a, PAGE_LISTS); }
static void act_log_new(GtkAction *x, App *a) { log_new(a); }
static void act_log_edit(GtkAction *x, App *a) { act_log(x, a); log_edit(a); }
static void act_log_seal(GtkAction *x, App *a) { act_log(x, a); { const LogSession *s = log_current(a); night_close(a, s ? s->id : NULL); } }
static void act_log_delete(GtkAction *x, App *a) { act_log(x, a); log_delete_ask(a); }
static void act_log_one(GtkAction *x, App *a) { log_export_ask(a, 0); }
static void act_log_all(GtkAction *x, App *a) { log_export_ask(a, 1); }
static void act_log_import(GtkAction *x, App *a) { log_import_ask(a); }

static void act_add_any(GtkAction *x, App *a) { log_add_ask(a); }

/* Lo que se agrega a la bitácora elegida; sin ninguna, se ofrece la de esta noche. */
static void act_add(GtkAction *x, App *a)
{
    static const struct { const char *n; void (*f)(App *, const LogEntry *); void (*g)(App *); } K[] = { { "AddObs", log_observation, NULL },
        { "AddCond", log_conditions, NULL }, { "AddStar", log_startest, NULL }, { "AddEquip", log_equipment, NULL }, { "AddNote", log_note, NULL },
        { "AddPhoto", NULL, log_photo }, { "AddFile", NULL, log_resource } };
    if (!log_current(a)) log_tonight(a);
    if (!log_current(a)) return;
    act_log(x, a);
    for (guint i = 0; i < G_N_ELEMENTS(K); i++)
        if (!strcmp(K[i].n, gtk_action_get_name(x))) { if (K[i].f) K[i].f(a, NULL); else K[i].g(a); }
}

static void act_new(GtkAction *x, App *a) { place_dialog(a, -1, NAN, NAN); }
static void act_edit(GtkAction *x, App *a) { if (a->cur >= 0) place_dialog(a, a->cur, NAN, NAN); }
static void act_update(GtkAction *x, App *a) { app_update(a, 1); }
static void act_clock(GtkAction *x, App *a) { clock_check(a); }
static void act_clock_help(GtkAction *x, App *a) { clock_help(a); }
static void act_gear(GtkAction *x, App *a) { gear_dialog(a); }
static void act_import(GtkAction *x, App *a) { profile_import(a); }
static void act_export(GtkAction *x, App *a) { profile_export(a); }
static void act_prefs(GtkAction *x, App *a) { prefs_dialog(a); app_select(a, a->cur); }
static void act_guide(GtkAction *x, App *a) { help_dialog(a); }
static void act_keys(GtkAction *x, App *a) { keys_dialog(a); }
static void act_about(GtkAction *x, App *a) { about_dialog(a); }
static void act_quit(GtkAction *x, App *a) { gtk_main_quit(); }

static void act_night(GtkToggleAction *x, App *a)
{
    a->st.night = gtk_toggle_action_get_active(x);
    settings_save(&a->st);
    app_apply_theme(a);
    launcher_fill(a);
    places_fill(a);
    app_select(a, a->cur);
    log_reload(a, NULL);
    tasks_fill(a);
}

static void act_full(GtkToggleAction *x, App *a)
{
    a->full = gtk_toggle_action_get_active(x);
    if (a->full) gtk_window_fullscreen(GTK_WINDOW(a->win)); else gtk_window_unfullscreen(GTK_WINDOW(a->win));
}

static void on_default(GtkButton *b, App *a)
{
    if (a->cur < 0) return;
    char id[48];
    snprintf(id, sizeof id, "%s", a->st.profile.sites[a->cur].id);
    settings_profile_begin(&a->st);
    for (int i = 0; i < a->st.profile.nsites; i++) if (!strcmp(a->st.profile.sites[i].id, id)) a->st.profile.current = i;
    if (!settings_profile_commit(&a->st)) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar el perfil compartido en %s."), sas_profile_path());
    app_profile_changed(a, -1);
}

static void on_edit(GtkButton *b, App *a) { act_edit(NULL, a); }
static void on_update(GtkButton *b, App *a) { app_update(a, 1); }
static void on_gear(GtkButton *b, App *a) { gear_dialog(a); }

static void on_remove(GtkButton *b, App *a)
{
    if (a->cur < 0) return;
    SasSite s = a->st.profile.sites[a->cur];
    if (!ob_confirm(a, GTK_STOCK_REMOVE, _("¿Quitar «%s» de tus lugares? Los comparten todas las apps de la suite. "
                    "Los pronósticos guardados de ese lugar no se borran."), s.name)) return;
    settings_profile_begin(&a->st);
    for (int i = 0; i < a->st.profile.nsites; i++)
        if (!strcmp(a->st.profile.sites[i].id, s.id)) { sas_profile_remove_site(&a->st.profile, i); break; }
    if (!settings_profile_commit(&a->st)) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar el perfil compartido en %s."), sas_profile_path());
    app_profile_changed(a, -1);
}

static void on_place(GtkTreeSelection *sel, App *a)
{
    GtkTreeIter it;
    int i;
    if (a->filling || !gtk_tree_selection_get_selected(sel, NULL, &it)) return;
    gtk_tree_model_get(GTK_TREE_MODEL(a->places), &it, P_INDEX, &i, -1);
    if (i == a->cur) return;
    app_select(a, i);
    if (gtk_notebook_get_current_page(GTK_NOTEBOOK(a->center)) == PAGE_MAP) skymap_focus(a);
}

static void on_tonight(GtkButton *b, App *a)
{
    show_page(a, PAGE_HOME);
    if (a->st.profile.current >= 0 && a->cur != a->st.profile.current) app_select(a, a->st.profile.current);
}

static gboolean on_focus(GtkWidget *w, GdkEventFocus *e, App *a) { launcher_fill(a); return FALSE; }

/* Las teclas de una letra no actúan mientras se escribe. */
static gboolean on_key(GtkWidget *w, GdkEventKey *e, App *a)
{
    if (e->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK) || GTK_IS_ENTRY(gtk_window_get_focus(GTK_WINDOW(w)))) return FALSE;
    static const struct { guint k; const char *act; } K[] = { { '1', "Home" }, { '2', "Forecast" }, { '3', "Map" }, { '4', "Archive" },
        { '5', "Log" }, { '6', "Lists" }, { 'p', "Plan" }, { 'b', "NewLog" }, { '+', "AddAny" }, { GDK_KP_Add, "AddAny" }, { 'o', "AddObs" }, { 'c', "AddCond" }, { 't', "AddStar" }, { 'a', "AddNote" },
        { 'r', "Update" }, { 'n', "NewPlace" }, { 'e', "EditPlace" }, { 'q', "Gear" }, { 'h', "Clock" }, { 'v', "Night" }, { GDK_F12, "Night" } };
    guint k = gdk_keyval_to_lower(e->keyval);
    for (guint i = 0; i < G_N_ELEMENTS(K); i++)
        if (K[i].k == k) { gtk_action_activate(gtk_action_group_get_action(a->actions, K[i].act)); return TRUE; }
    return FALSE;
}

/* ------------------------------------------------------------------ armar la ventana */
static const char UI[] =
    "<ui><menubar name='M'>"
    "<menu action='FileMenu'><menuitem action='ImportPlan'/><separator/><menuitem action='Import'/><menuitem action='Export'/><separator/><menuitem action='Clock'/><separator/><menuitem action='Quit'/></menu>"
    "<menu action='PlaceMenu'><menuitem action='NewPlace'/><menuitem action='EditPlace'/><separator/><menuitem action='Update'/></menu>"
    "<menu action='LogMenu'><menuitem action='NewLog'/><menuitem action='EditLog'/><separator/><menuitem action='AddAny'/><menuitem action='AddObs'/><menuitem action='AddCond'/>"
    "<menuitem action='AddStar'/><menuitem action='AddEquip'/><menuitem action='AddNote'/><menuitem action='AddPhoto'/><menuitem action='AddFile'/><separator/>"
    "<menuitem action='SealLog'/><menuitem action='DeleteLog'/><separator/><menuitem action='ExportLog'/><menuitem action='ExportLogs'/><menuitem action='ImportLogs'/></menu>"
    "<menu action='ViewMenu'><menuitem action='Home'/><menuitem action='Plan'/><menuitem action='Forecast'/><menuitem action='Map'/><menuitem action='Archive'/>"
    "<menuitem action='Log'/><menuitem action='Lists'/>"
    "<separator/><menuitem action='Night'/><menuitem action='Full'/></menu>"
    "<menu action='PrefMenu'><menuitem action='Gear'/><menuitem action='Prefs'/></menu>"
    "<menu action='HelpMenu'><menuitem action='Guide'/><menuitem action='Keys'/><menuitem action='ClockHelp'/><menuitem action='About'/></menu></menubar>"
    "<toolbar name='T'><toolitem action='Home'/><toolitem action='NewPlace'/><toolitem action='EditPlace'/><separator/>"
    "<toolitem action='Update'/><toolitem action='Map'/><toolitem action='Gear'/><separator/>"
    "<toolitem action='Log'/><toolitem action='NewLog'/><separator/><toolitem action='Night'/></toolbar></ui>";

static GtkWidget *wrapped(int width)
{
    GtkWidget *l = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_widget_set_size_request(l, width, -1);
    return l;
}

static GtkWidget *button(App *a, const char *label, GCallback cb)
{
    GtkWidget *b = gtk_button_new_with_mnemonic(label);
    g_signal_connect(b, "clicked", cb, a);
    return b;
}

static void frame(GtkWidget *box, const char *title, GtkWidget **w, int n)
{
    GtkWidget *f = gtk_frame_new(title), *v = gtk_vbox_new(FALSE, 4);
    gtk_container_set_border_width(GTK_CONTAINER(v), 6);
    for (int i = 0; i < n; i++) gtk_box_pack_start(GTK_BOX(v), w[i], FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(f), v);
    gtk_box_pack_start(GTK_BOX(box), f, FALSE, FALSE, 0);
}

static GtkWidget *build_left(App *a)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 4);
    a->tonight = gtk_button_new();
    a->tonight_label = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(a->tonight_label), 0, 0.5);
    gtk_container_add(GTK_CONTAINER(a->tonight), a->tonight_label);
    g_signal_connect(a->tonight, "clicked", G_CALLBACK(on_tonight), a);
    gtk_box_pack_start(GTK_BOX(v), a->tonight, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), tasks_build(a), FALSE, FALSE, 0);
    a->places = gtk_list_store_new(P_COLS, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_INT);
    a->places_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->places));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->places_view), FALSE);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(a->places_view), FALSE);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(a->places_view), -1, "", gtk_cell_renderer_pixbuf_new(), "pixbuf", P_THUMB, NULL);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(a->places_view), -1, "", gtk_cell_renderer_text_new(), "markup", P_TEXT, NULL);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->places_view)), "changed", G_CALLBACK(on_place), a);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL), *nb = gtk_notebook_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sw), a->places_view);
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), sw, gtk_label_new(_("Lugares")));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), log_build_side(a), gtk_label_new(_("Bitácoras")));
    a->left = nb;
    gtk_box_pack_start(GTK_BOX(v), nb, TRUE, TRUE, 0);
    a->apps_box = gtk_vbox_new(FALSE, 0);
    GtkWidget *f = gtk_frame_new(_("Las apps de la suite"));
    gtk_container_add(GTK_CONTAINER(f), a->apps_box);
    gtk_box_pack_start(GTK_BOX(v), f, FALSE, FALSE, 0);
    gtk_widget_set_size_request(v, 238, -1);
    return v;
}

static GtkWidget *build_right(App *a)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 6), *h = gtk_hbox_new(TRUE, 4);
    gtk_container_set_border_width(GTK_CONTAINER(v), 4);
    a->place_label = wrapped(216);
    a->sky_label = wrapped(216);
    a->profile_label = wrapped(216);
    a->btn_update = button(a, _("_Pedir el pronóstico"), G_CALLBACK(on_update));
    a->btn_default = button(a, _("Usar por _defecto"), G_CALLBACK(on_default));
    a->btn_edit = button(a, _("E_ditar…"), G_CALLBACK(on_edit));
    a->btn_remove = button(a, _("_Quitar…"), G_CALLBACK(on_remove));
    gtk_box_pack_start(GTK_BOX(h), a->btn_edit, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(h), a->btn_remove, TRUE, TRUE, 0);
    frame(v, _("El lugar"), (GtkWidget *[]){ a->place_label, a->btn_default, h }, 3);
    a->fc_side_note = wrapped(216);
    gtk_widget_set_no_show_all(a->fc_side_note, TRUE);
    frame(v, _("El pronóstico de esta noche"), (GtkWidget *[]){ forecast_side(a), a->fc_side_note, a->btn_update }, 3);
    frame(v, _("El cielo"), &a->sky_label, 1);
    frame(v, _("El observador"), (GtkWidget *[]){ a->profile_label, button(a, _("E_quipo…"), G_CALLBACK(on_gear)) }, 2);
    return v;
}

static void build(App *a)
{
    const GtkActionEntry E[] = {
        { "FileMenu", NULL, N_("_Archivo"), NULL, NULL, NULL }, { "PlaceMenu", NULL, N_("_Lugar"), NULL, NULL, NULL },
        { "ViewMenu", NULL, N_("_Ver"), NULL, NULL, NULL }, { "PrefMenu", NULL, N_("_Preferencias"), NULL, NULL, NULL },
        { "LogMenu", NULL, N_("_Bitácora"), NULL, NULL, NULL }, { "HelpMenu", NULL, N_("A_yuda"), NULL, NULL, NULL },
        { "Import", GTK_STOCK_OPEN, N_("_Importar un perfil…"), "", N_("El perfil de las apps Android"), G_CALLBACK(act_import) },
        { "Export", GTK_STOCK_SAVE_AS, N_("_Exportar el perfil…"), "", N_("En el formato de las apps Android"), G_CALLBACK(act_export) },
        { "Quit", GTK_STOCK_QUIT, N_("_Salir"), "<control>Q", NULL, G_CALLBACK(act_quit) },
        { "Home", GTK_STOCK_HOME, N_("Esta _noche"), NULL, N_("La noche que viene en tu lugar (1)"), G_CALLBACK(act_home) },
        { "Plan", GTK_STOCK_JUSTIFY_FILL, N_("El _plan de esta noche"), NULL, N_("Lo que Ephemerides calculó para esta noche (P)"), G_CALLBACK(act_plan) },
        { "ImportPlan", GTK_STOCK_OPEN, N_("Importar p_lanes de Ephemerides…"), "", N_("Uno o varios, de esta noche"), G_CALLBACK(act_plan_import) },
        { "Forecast", "ob-forecast", N_("P_ronóstico hora por hora"), NULL, N_("El pronóstico hora por hora (2)"), G_CALLBACK(act_forecast) },
        { "Map", "ob-map", N_("_Mapa"), NULL, N_("El mapa de lugares y el brillo de cielo (3)"), G_CALLBACK(act_map) },
        { "Archive", GTK_STOCK_FILE, N_("_Historial de pronósticos"), NULL, N_("Los pronósticos guardados (4)"), G_CALLBACK(act_archive) },
        { "Log", "ob-log", N_("_Bitácora de observación"), NULL, N_("Tus sesiones de observación (5)"), G_CALLBACK(act_log) },
        { "Lists", GTK_STOCK_INDEX, N_("_Listas de objetos"), NULL, N_("Messier, Caldwell, Lunar 100 y dobles: lo que ya viste (6)"), G_CALLBACK(act_lists) },
        { "NewLog", "ob-log-new", N_("Una bitácora _nueva…"), NULL, N_("Empezar una bitácora (B)"), G_CALLBACK(act_log_new) },
        { "EditLog", NULL, N_("Los _datos de la bitácora…"), NULL, NULL, G_CALLBACK(act_log_edit) },
        { "AddAny", GTK_STOCK_ADD, N_("Agre_gar a la noche…"), NULL, N_("Una observación, las condiciones, una nota, un recordatorio… (+)"), G_CALLBACK(act_add_any) },
        { "AddObs", NULL, N_("Agregar una _observación…"), NULL, NULL, G_CALLBACK(act_add) },
        { "AddCond", NULL, N_("Agregar las _condiciones…"), NULL, NULL, G_CALLBACK(act_add) },
        { "AddStar", NULL, N_("Agregar un star _test…"), NULL, NULL, G_CALLBACK(act_add) },
        { "AddEquip", NULL, N_("Agregar un cambio de _equipo…"), NULL, NULL, G_CALLBACK(act_add) },
        { "AddNote", NULL, N_("Agregar una no_ta…"), NULL, NULL, G_CALLBACK(act_add) },
        { "AddPhoto", NULL, N_("Agregar _fotos…"), NULL, NULL, G_CALLBACK(act_add) },
        { "AddFile", NULL, N_("Agregar un a_rchivo o resultado…"), NULL, NULL, G_CALLBACK(act_add) },
        { "SealLog", NULL, N_("_Cerrar la noche y sellar…"), NULL, NULL, G_CALLBACK(act_log_seal) },
        { "DeleteLog", NULL, N_("_Borrar la bitácora…"), NULL, NULL, G_CALLBACK(act_log_delete) },
        { "ExportLog", GTK_STOCK_SAVE_AS, N_("E_xportar esta bitácora…"), "", NULL, G_CALLBACK(act_log_one) },
        { "ExportLogs", GTK_STOCK_SAVE_AS, N_("Exportar to_das…"), "", N_("Un respaldo ZIP, el mismo de Observing Log para Android"), G_CALLBACK(act_log_all) },
        { "ImportLogs", GTK_STOCK_OPEN, N_("_Importar un respaldo…"), "", N_("De Observing Log para Android o de otra PC"), G_CALLBACK(act_log_import) },
        { "NewPlace", GTK_STOCK_ADD, N_("Un lugar _nuevo…"), NULL, N_("Agregar un lugar (N)"), G_CALLBACK(act_new) },
        { "EditPlace", "ob-place", N_("_Editar el lugar…"), NULL, N_("Editar el lugar elegido (E)"), G_CALLBACK(act_edit) },
        { "Update", "ob-forecast", N_("_Pedir el pronóstico"), NULL, N_("Pedir el pronóstico de todos los lugares (R)"), G_CALLBACK(act_update) },
        { "Gear", "ob-gear", N_("Observador y _equipo…"), NULL, N_("El observador y su equipo (Q)"), G_CALLBACK(act_gear) },
        { "Prefs", GTK_STOCK_PREFERENCES, N_("_Preferencias…"), "<control>P", NULL, G_CALLBACK(act_prefs) },
        { "Clock", NULL, N_("Comprobar el _reloj de la PC"), "", N_("El reloj de la PC contra UTC, por NTP (H)"), G_CALLBACK(act_clock) },
        { "ClockHelp", NULL, N_("Poner en _hora la PC…"), "", NULL, G_CALLBACK(act_clock_help) },
        { "Guide", GTK_STOCK_HELP, N_("_Guía de uso"), NULL, NULL, G_CALLBACK(act_guide) },
        { "Keys", NULL, N_("_Teclas"), "F1", NULL, G_CALLBACK(act_keys) },
        { "About", GTK_STOCK_ABOUT, N_("_Acerca de Observatorium"), NULL, NULL, G_CALLBACK(act_about) } };
    const GtkToggleActionEntry G[] = {
        { "Night", "ob-night", N_("Visión _nocturna"), NULL, N_("Visión nocturna (V)"), G_CALLBACK(act_night), a->st.night },
        { "Full", GTK_STOCK_FULLSCREEN, N_("Pantalla _completa"), "F11", NULL, G_CALLBACK(act_full), FALSE } };
    a->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(a->win), "Observatorium");
    gtk_window_set_default_size(GTK_WINDOW(a->win), 1160, 740);
    g_signal_connect(a->win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    a->actions = gtk_action_group_new("main");
    gtk_action_group_set_translation_domain(a->actions, GETTEXT_PACKAGE);
    gtk_action_group_add_actions(a->actions, E, G_N_ELEMENTS(E), a);
    gtk_action_group_add_toggle_actions(a->actions, G, G_N_ELEMENTS(G), a);
    a->ui = gtk_ui_manager_new();
    gtk_ui_manager_insert_action_group(a->ui, a->actions, 0);
    gtk_window_add_accel_group(GTK_WINDOW(a->win), gtk_ui_manager_get_accel_group(a->ui));
    GError *err = NULL;
    if (!gtk_ui_manager_add_ui_from_string(a->ui, UI, -1, &err)) g_error("%s", err->message);
    GtkWidget *v = gtk_vbox_new(FALSE, 0), *hp = gtk_hpaned_new(), *h2 = gtk_hbox_new(FALSE, 0);
    gtk_container_add(GTK_CONTAINER(a->win), v);
    GtkWidget *top = gtk_hbox_new(FALSE, 0);        /* el menú y, a la derecha, la hora: se ve en todas las páginas */
    gtk_box_pack_start(GTK_BOX(top), gtk_ui_manager_get_widget(a->ui, "/M"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(top), clock_build(a), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(v), top, FALSE, FALSE, 0);
    a->toolbar = gtk_ui_manager_get_widget(a->ui, "/T");
    gtk_box_pack_start(GTK_BOX(v), a->toolbar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), hp, TRUE, TRUE, 0);
    gtk_paned_pack1(GTK_PANED(hp), build_left(a), FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(hp), h2, TRUE, FALSE);
    a->center = gtk_notebook_new();
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), home_build(a), gtk_label_new(_("Esta noche")));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), plan_build(a), gtk_label_new(_("Plan")));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), forecast_build(a), gtk_label_new(_("Pronóstico")));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), skymap_build(a), gtk_label_new(_("Mapa")));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), archive_build(a), gtk_label_new(_("Historial")));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), log_build(a), gtk_label_new(_("Bitácora")));
    gtk_notebook_append_page(GTK_NOTEBOOK(a->center), lists_build(a), gtk_label_new(_("Listas")));
    gtk_box_pack_start(GTK_BOX(h2), a->center, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(h2), build_right(a), FALSE, FALSE, 0);
    GtkWidget *fr = gtk_frame_new(NULL);
    a->info = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->info), 0, 0.5);
    gtk_misc_set_padding(GTK_MISC(a->info), 4, 3);
    gtk_container_add(GTK_CONTAINER(fr), a->info);
    gtk_box_pack_start(GTK_BOX(v), fr, FALSE, FALSE, 0);
    a->statusbar = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(v), a->statusbar, FALSE, FALSE, 0);
    g_signal_connect(a->win, "key-press-event", G_CALLBACK(on_key), a);
    g_signal_connect(a->win, "focus-in-event", G_CALLBACK(on_focus), a);
    sculptor_toolbar_apply(a->toolbar, a->st.night);
}

int main(int argc, char **argv)
{
    sas_args_utf8(&argc, &argv);
    sas_crash_handler("observatorium");
    i18n_init(LOCALEDIR);
    if (cli_wanted(argc, argv)) {
        sas_attach_console();
        return cli_run(argc, argv);
    }
    if (!gtk_init_check(&argc, &argv)) {
        fprintf(stderr, "%s\n", _("No hay pantalla para abrir la ventana. Sin ventana: observatorium --help"));
        return 1;
    }
    App *a = g_new0(App, 1);
    a->cur = -1;
    a->hover = NAN;
    settings_load(&a->st);
    a->rc = g_string_new(NULL);
    for (char **f = gtk_rc_get_default_files(); f && *f; f++) g_string_append_printf(a->rc, "%s\n", *f);
    ds_set_dir(app_datadir());
    char *ls = g_build_filename(app_datadir(), "lists", NULL);
    if (!lists_load(ls)) fprintf(stderr, "observatorium: %s\n", ls);
    g_free(ls);
    app_icon_init();
    ob_icons_init();
    app_apply_theme(a);
    const SplashText t = { "Observatorium", "The observer's hub: places, seeing forecast and the night ahead", OB_VERSION };
    if (a->st.splash) splash_show(splash_png, sizeof splash_png, &t);
    splash_step(0.3, _("Armando la ventana…"));
    build(a);
    launcher_fill(a);
    splash_step(0.7, _("Leyendo tus lugares…"));
    gtk_widget_show_all(a->win);
    app_profile_changed(a, -1);
    splash_step(0.9, _("Leyendo la bitácora…"));
    log_reload(a, NULL);
    tasks_start(a);
    splash_step(1, "");
    splash_close();
    app_status(a, _("Observatorium %s — F1 muestra las teclas"), OB_VERSION);
    g_idle_add(at_start, a);
    gtk_main();
    return 0;
}
