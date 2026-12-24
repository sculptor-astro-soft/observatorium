/* Observatorium — la bitácora: la pestaña con las sesiones, la línea de tiempo de la elegida, las listas y el respaldo.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/obs.h"
#include "../core/sastime.h"
#include "../core/skynight.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

enum { S_THUMB, S_TEXT, S_ID, S_COLS };
enum { I_LABEL, I_WHEN, I_TYPE, I_SESSION, I_NUM, I_COLOR, I_COLS };

static const char *gold(const App *a) { return a->st.night ? "#ff3030" : "#a05800"; }
static const char *soft(const App *a) { return a->st.night ? "#a00000" : "#606070"; }

LogSession *log_current(App *a) { return a->log_cur >= 0 && a->log_cur < a->nlog ? &a->log[a->log_cur] : NULL; }

/* El lugar de una sesión: el del perfil que se llama igual o está a menos de unos 5 km; si no hay, sus coordenadas con
 * la hora del sistema. */
void log_place(const App *a, const LogSession *s, SasSite *out)
{
    const SasProfile *p = &a->st.profile;
    memset(out, 0, sizeof *out);
    out->tz_hours = NAN;
    for (int i = 0; i < p->nsites; i++) {
        int here = !isnan(s->lat) && fabs(p->sites[i].lat - s->lat) < 0.05 && fabs(p->sites[i].lon - s->lon) < 0.05;
        if (here || (isnan(s->lat) && !strcmp(p->sites[i].name, s->place))) { *out = p->sites[i]; break; }
    }
    if (!isnan(s->lat)) { out->lat = s->lat; out->lon = s->lon; }
}

/* ------------------------------------------------------------------ dibujos */
/* Todo por un vidrio rojo. */
static void redden(GdkPixbuf *p)
{
    int w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p), st = gdk_pixbuf_get_rowstride(p), ch = gdk_pixbuf_get_n_channels(p);
    guchar *d = gdk_pixbuf_get_pixels(p);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            guchar *c = d + y * st + x * ch;
            c[0] = (guchar)((c[0] * 30 + c[1] * 59 + c[2] * 11) * 7 / 1000);
            c[1] = c[2] = 0;
        }
}

/* La foto de portada o, sin ninguna, un dibujo de lo primero que se observó; con un candado si está sellada. */
static GdkPixbuf *session_thumb(const App *a, const LogSession *s)
{
    const int W = 44, H = 34;
    char path[1300];
    const char *cover = log_cover(s), *cat = "";
    GdkPixbuf *ph = NULL;
    if (cover && (ph = gdk_pixbuf_new_from_file_at_scale(log_media(app_user_dir(), s, cover, path, sizeof path), 88, 68, TRUE, NULL))) {
        GdkPixbuf *o = gdk_pixbuf_apply_embedded_orientation(ph);
        g_object_unref(ph);
        ph = o;
    }
    for (int i = 0; i < s->ne && !*cat; i++) if (!strcmp(s->e[i].type, "obs")) cat = log_get(&s->e[i], "category");
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    cairo_t *cr = cairo_create(sf);
    cairo_set_source_rgb(cr, 0.05, 0.08, 0.17);
    cairo_paint(cr);
    if (ph) {
        double w = gdk_pixbuf_get_width(ph), h = gdk_pixbuf_get_height(ph), z = fmax(W / w, H / h);
        cairo_save(cr);
        cairo_translate(cr, (W - w * z) / 2, (H - h * z) / 2);
        cairo_scale(cr, z, z);
        gdk_cairo_set_source_pixbuf(cr, ph, 0, 0);
        cairo_paint(cr);
        cairo_restore(cr);
        g_object_unref(ph);
    } else {
        unsigned r = g_str_hash(s->id);
        cairo_set_source_rgba(cr, 0.95, 0.92, 0.8, 0.7);
        for (int i = 0; i < 14; i++) {
            r = r * 1103515245u + 12345u; double x = (r >> 16) % (unsigned)W;
            r = r * 1103515245u + 12345u; double y = (r >> 16) % (unsigned)H;
            cairo_rectangle(cr, x, y, 1, 1);
        }
        cairo_fill(cr);
        cairo_translate(cr, 20, 17);
        cairo_set_source_rgb(cr, 0.96, 0.82, 0.45);
        if (!strcmp(cat, "planet")) {
            cairo_arc(cr, 0, 0, 7, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_scale(cr, 1, 0.3);
            cairo_arc(cr, 0, 0, 12, 0, 2 * M_PI);
            cairo_set_line_width(cr, 2);
            cairo_stroke(cr);
        } else if (!strcmp(cat, "moon")) {
            cairo_arc(cr, 0, 0, 9, -M_PI / 2, M_PI / 2);
            cairo_curve_to(cr, 4, 6, 4, -6, 0, -9);
            cairo_fill(cr);
        } else if (!strcmp(cat, "sun")) {
            cairo_arc(cr, 0, 0, 9, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 0.35, 0.2, 0.05);
            cairo_arc(cr, 3, -2, 1.5, 0, 2 * M_PI);
            cairo_fill(cr);
        } else if (!strcmp(cat, "double") || !strcmp(cat, "star")) {
            cairo_arc(cr, -3, 1, 4, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 0.6, 0.75, 1);
            cairo_arc(cr, 6, -4, 2.5, 0, 2 * M_PI);
            cairo_fill(cr);
        } else if (*cat) {                          /* cielo profundo y lo demás: una mancha inclinada */
            cairo_rotate(cr, -0.5);
            cairo_scale(cr, 1, 0.45);
            cairo_pattern_t *g = cairo_pattern_create_radial(0, 0, 0, 0, 0, 14);
            cairo_pattern_add_color_stop_rgba(g, 0, 1, 0.95, 0.8, 1);
            cairo_pattern_add_color_stop_rgba(g, 1, 0.5, 0.6, 1, 0);
            cairo_set_source(cr, g);
            cairo_arc(cr, 0, 0, 14, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_pattern_destroy(g);
        }
        cairo_identity_matrix(cr);
    }
    if (s->finished) {
        cairo_translate(cr, W - 13, H - 14);
        cairo_set_source_rgba(cr, 0, 0, 0, 0.65);
        cairo_rectangle(cr, 0, 0, 13, 14);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 1, 0.8, 0.3);
        cairo_rectangle(cr, 2.5, 6, 8, 6);
        cairo_fill(cr);
        cairo_set_line_width(cr, 1.4);
        cairo_arc(cr, 6.5, 5.5, 2.7, M_PI, 2 * M_PI);
        cairo_stroke(cr);
    }
    cairo_destroy(cr);
    cairo_surface_flush(sf);
    GdkPixbuf *pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, W, H);
    const unsigned char *src = cairo_image_surface_get_data(sf);
    int ss = cairo_image_surface_get_stride(sf), ds = gdk_pixbuf_get_rowstride(pb);
    guchar *dst = gdk_pixbuf_get_pixels(pb);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            guint32 v;
            memcpy(&v, src + y * ss + 4 * x, 4);
            dst[y * ds + 3 * x] = v >> 16 & 255;
            dst[y * ds + 3 * x + 1] = v >> 8 & 255;
            dst[y * ds + 3 * x + 2] = v & 255;
        }
    cairo_surface_destroy(sf);
    if (a->st.night) redden(pb);
    return pb;
}

/* ------------------------------------------------------------------ la pestaña de las sesiones */
static int count_type(const LogSession *s, const char *type)
{
    int n = 0;
    for (int i = 0; i < s->ne; i++) n += !strcmp(s->e[i].type, type);
    return n;
}

static void side_fill(App *a)
{
    a->filling++;
    gtk_list_store_clear(a->log_rows);
    for (int i = 0; i < a->nlog; i++) {
        const LogSession *s = &a->log[i];
        SasSite pl;
        char d[32];
        log_place(a, s, &pl);
        fmt_local(&pl, log_jd(s->started), "day", d, sizeof d);
        int n = count_type(s, "obs"), y, mo, da, h, mi;
        double sec;
        sas_cal(log_jd(s->started) + site_offset(&pl, log_jd(s->started)) / 24, &y, &mo, &da, &h, &mi, &sec);
        char *obs = g_strdup_printf(ngettext("%d observación", "%d observaciones", (unsigned long)n), n);
        char *t = g_markup_printf_escaped("<b>%s</b>\n<small>%s/%d%s%s · %s</small>", s->name, d, y, *s->place ? " · " : "", s->place, obs);
        GdkPixbuf *pb = session_thumb(a, s);
        GtkTreeIter it;
        gtk_list_store_append(a->log_rows, &it);
        gtk_list_store_set(a->log_rows, &it, S_THUMB, pb, S_TEXT, t, S_ID, s->id, -1);
        if (i == a->log_cur) gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->log_view)), &it);
        g_object_unref(pb);
        g_free(t);
        g_free(obs);
    }
    a->filling--;
}

/* ------------------------------------------------------------------ los instrumentos */
char *scope_label(const char *sc) { return g_strdup(sc[0] == '@' ? obs_label(OS_INSTRUMENT, sc + 1) : sc); }

static void on_scope(GtkNotebook *nb, gpointer page, guint n, App *a);
static void timeline_fill(App *a);

static void scope_tab(App *a, const char *scope, const char *text)
{
    GtkWidget *p = gtk_hbox_new(FALSE, 0);      /* la página está vacía: la línea de tiempo es la misma, filtrada */
    g_object_set_data_full(G_OBJECT(p), "scope", g_strdup(scope), g_free);
    gtk_widget_show(p);
    int n = gtk_notebook_append_page(GTK_NOTEBOOK(a->scope_nb), p, gtk_label_new(text));
    if (!strcmp(scope, a->scope)) gtk_notebook_set_current_page(GTK_NOTEBOOK(a->scope_nb), n);
}

/* Una pestaña con todo, otra para cada instrumento y, mientras la bitácora está abierta, «+» para sumar uno. */
static void scopes_fill(App *a, const LogSession *s)
{
    const char *sc[16];
    int n = s ? log_scopes(s, sc, 16) : 0, have = 0;
    for (int i = 0; i < n; i++) have |= !strcmp(sc[i], a->scope);
    if (!have) a->scope[0] = 0;
    a->filling++;
    while (gtk_notebook_get_n_pages(GTK_NOTEBOOK(a->scope_nb))) gtk_notebook_remove_page(GTK_NOTEBOOK(a->scope_nb), 0);
    int on = s && (n || !s->finished);
    gtk_widget_set_visible(a->scope_nb, on);
    if (on) {
        scope_tab(a, "", _("Toda la noche"));
        for (int i = 0; i < n; i++) {
            int k = 0;
            for (int j = 0; j < s->ne; j++) k += log_is_of(&s->e[j], sc[i]) && strcmp(s->e[j].type, "cond") && strcmp(s->e[j].type, "weather");
            char *l = scope_label(sc[i]), *t = g_strdup_printf("%s (%d)", l, k);
            scope_tab(a, sc[i], t);
            g_free(l);
            g_free(t);
        }
        if (!s->finished) scope_tab(a, "+", "+");
        GtkWidget *last = gtk_notebook_get_nth_page(GTK_NOTEBOOK(a->scope_nb), -1);
        if (!s->finished) gtk_widget_set_tooltip_text(gtk_notebook_get_tab_label(GTK_NOTEBOOK(a->scope_nb), last), _("Sumar otro instrumento a esta noche"));
    }
    a->filling--;
}

static gboolean refill(gpointer d) { timeline_fill(d); return FALSE; }
void log_refresh(App *a) { g_idle_add(refill, a); }

static gboolean more_scopes(gpointer d)
{
    timeline_fill(d);                           /* la pestaña «+» no se queda elegida */
    log_edit(d);
    return FALSE;
}

static void on_scope(GtkNotebook *nb, gpointer page, guint n, App *a)
{
    if (a->filling) return;
    const char *sc = g_object_get_data(G_OBJECT(gtk_notebook_get_nth_page(nb, (int)n)), "scope");
    if (!strcmp(sc, "+")) { g_idle_add(more_scopes, a); return; }
    g_strlcpy(a->scope, sc, sizeof a->scope);
    g_idle_add(refill, a);                      /* después: rehace las pestañas, y esta todavía está cambiando */
}

/* La noche en unas líneas: de cuándo a cuándo, y qué se hizo con cada instrumento. */
char *log_summary(App *a, const LogSession *s)
{
    SasSite pl;
    char t0[32], t1[32];
    long long end = s->started;
    const char *sc[16];
    GString *g = g_string_new(NULL);
    log_place(a, s, &pl);
    for (int i = 0; i < s->ne; i++) if (!s->e[i].addendum && s->e[i].time > end) end = s->e[i].time;
    fmt_local(&pl, log_jd(s->started), "dayhm", t0, sizeof t0);
    fmt_local(&pl, log_jd(end), "hm", t1, sizeof t1);
    char *m = g_markup_printf_escaped(_("<b>%s</b>\n%s a %s · entradas: %d"), s->name, t0, t1, s->ne);
    g_string_append(g, m);
    g_free(m);
    int n = log_scopes(s, sc, 16);
    for (int i = 0; i < n; i++) {
        int obs = 0, other = 0;
        for (int j = 0; j < s->ne; j++) if (!strcmp(log_scope(&s->e[j]), sc[i])) { if (!strcmp(s->e[j].type, "obs")) obs++; else other++; }
        char *l = scope_label(sc[i]);
        m = obs + other ? g_markup_printf_escaped(_("\n%s: observaciones, %d; otras entradas, %d"), l, obs, other) : g_markup_printf_escaped(_("\n%s: nada anotado"), l);
        g_string_append(g, m);
        g_free(m);
        g_free(l);
    }
    return g_string_free(g, FALSE);
}

/* ------------------------------------------------------------------ la línea de tiempo */
static GString *entry_text(App *a, const LogSession *s, const LogEntry *e)
{
    GString *g = g_string_new(NULL);
    char b[900], *m;
    const char *cap = log_get(e, "caption"), *text = log_get(e, "text");
#define HEAD(what, title) do { m = g_markup_printf_escaped("<span foreground=\"%s\"><b>%s</b></span>%s%s", gold(a), what, *(title) ? "  " : "", title); \
                               g_string_append(g, m); g_free(m); } while (0)
#define LINE(...) do { m = g_markup_printf_escaped(__VA_ARGS__); g_string_append_printf(g, "%s%s", g->len ? "\n" : "", m); g_free(m); } while (0)
    if (!strcmp(e->type, "obs")) {
        const char *cat = log_get(e, "category");
        HEAD(*log_get(e, "object") ? log_get(e, "object") : obs_label(OS_CATEGORY, cat), *log_get(e, "object") ? obs_label(OS_CATEGORY, cat) : "");
        for (int i = 0; i < a->prog.n; i++) {
            const ListMark *k = &a->prog.m[i];
            if (strcmp(k->entry, e->id) || strcmp(k->session, s->id)) continue;
            char l[160];
            LINE("<small>✓ %s · %s %d/%d</small>", lists_label(k->list, k->num, strcmp(i18n_lang(), "es") == 0, l, sizeof l), _(LS_NAMES[k->list]), k->count, lists_get(k->list)->n);
        }
        if (*obs_setup(e, b, sizeof b)) LINE("<span foreground=\"%s\"><small>%s</small></span>", soft(a), b);
        /* con cámara, «Foto o video» solo no agrega nada: ya lo dice el renglón de la toma */
        if (*obs_summary(e, b, sizeof b) && !(*log_get(e, "text_auto") && !strcmp(b, obs_label(OS_WITH, "photo")))) LINE("%s", b);
        if (*text) LINE("%s", text);
    } else if (!strcmp(e->type, "cond")) {
        HEAD(_("Condiciones"), "");
        GString *c = g_string_new(NULL);
#define C(key, fmt) if (*log_get(e, key)) g_string_append_printf(c, "%s", c->len ? " · " : ""), g_string_append_printf(c, fmt, log_get(e, key))
        C("seeing", "Pickering %s/10");
        C("antoniadi", "Antoniadi %s");
        C("transparency", _("transparencia %s/5"));
        C("nelm", _("magnitud límite a ojo %s"));
        if (*log_get(e, "nelm_areas")) g_string_append_printf(c, " (%s)", log_get(e, "nelm_areas"));
        C("sqm", "SQM %s");
        C("temp", "%s °C");
        C("humidity", _("humedad %s %%"));
        if (!strcmp(log_get(e, "dew"), "yes")) g_string_append_printf(c, "%s%s", c->len ? " · " : "", _("rocío en la óptica"));
        if (c->len) LINE("%s", c->str);
        g_string_free(c, TRUE);
        if (*text) LINE("%s", text);
    } else if (!strcmp(e->type, "equip")) {
        HEAD(_("Equipo"), "");
        if (*obs_setup(e, b, sizeof b)) LINE("%s", b);
        if (*text) LINE("%s", text);
    } else if (!strcmp(e->type, "photo")) {
        HEAD(_("Foto"), obs_label(OS_PHOTO, log_get(e, "kind")));
        if (*cap) LINE("%s", cap);
    } else if (!strcmp(e->type, "voice")) {
        long ms = atol(log_get(e, "duration"));
        snprintf(b, sizeof b, "%ld:%02ld", ms / 60000, ms / 1000 % 60);
        HEAD(_("Nota de voz"), b);
        if (*cap) LINE("%s", cap);
    } else if (!strcmp(e->type, "weather")) {
        HEAD(_("El tiempo"), log_get(e, "source"));
        GString *c = g_string_new(NULL);
        C("temp", "%s °C");
        C("humidity", _("humedad %s %%"));
        C("dewpoint", _("punto de rocío %s °C"));
        C("cloud", _("cielo cubierto %s %%"));
        C("wind", _("viento %s km/h"));
        C("pressure", "%s hPa");
#undef C
        LINE("%s", c->str);
        g_string_free(c, TRUE);
    } else if (!strcmp(e->type, "res")) {
        const char *src = log_get(e, "source");
        if (!strcmp(src, "startest") && *log_get(e, "text_auto")) HEAD(_("Star test"), "");
        else {
            HEAD(obs_label(OS_SOURCE, *src ? src : "other"), "");
            if (*log_get(e, "name")) LINE("<span foreground=\"%s\"><small>%s</small></span>", soft(a), log_get(e, "name"));
            if (*cap) LINE("%s", cap);
        }
        if (*text) LINE("%s", text);
    } else {
        const char *ta = log_get(e, "tarea");
        HEAD(!strcmp(ta, "hecha") ? (!strcmp(log_get(e, "tarea_tipo"), "tarea") ? _("Tarea hecha") : _("Recordatorio cumplido")) : !strcmp(ta, "pendiente") ? _("Quedó pendiente") : !strcmp(e->type, "note") ? _("Nota") : e->type, "");
        if (*text) LINE("%s", text);
    }
    if (strcmp(e->type, "obs") && strcmp(e->type, "equip") && *log_scope(e) && !a->scope[0]) {
        char *l = scope_label(log_scope(e));
        LINE("<span foreground=\"%s\"><small>%s</small></span>", soft(a), l);
        g_free(l);
    }
    if (*log_get(e, "instrumentos") && !a->scope[0]) {
        char **p = g_strsplit(log_get(e, "instrumentos"), "\n", -1);
        GString *c = g_string_new(NULL);
        for (int i = 0; p[i]; i++) { char *l = scope_label(p[i]); g_string_append_printf(c, "%s%s", i ? ", " : "", l); g_free(l); }
        LINE("<span foreground=\"%s\"><small>%s</small></span>", soft(a), c->str);
        g_string_free(c, TRUE);
        g_strfreev(p);
    }
#undef HEAD
#undef LINE
    return g;
}

static const LogEntry *entry_of(App *a, GtkWidget *w)
{
    LogSession *s = log_current(a);
    int i = s ? log_find(s, g_object_get_data(G_OBJECT(w), "entry")) : -1;
    return i < 0 ? NULL : &s->e[i];
}

static void on_edit(GtkWidget *w, App *a) { const LogEntry *e = entry_of(a, w); if (e) log_edit_entry(a, e); }

static void on_remove(GtkWidget *w, App *a)
{
    const LogEntry *e = entry_of(a, w);
    LogSession *s = log_current(a);
    if (!e || !ob_confirm(a, GTK_STOCK_REMOVE, _("¿Quitar esta entrada de la bitácora?%s"), e->file ? _(" Su archivo también se borra.") : "")) return;
    char path[1300] = "", id[40];
    if (e->file) log_media(app_user_dir(), s, e->file, path, sizeof path);
    snprintf(id, sizeof id, "%s", e->id);
    if (log_remove(s, id) && log_commit(a) && *path) remove(path);
}

static void on_open(GtkWidget *w, App *a)
{
    const LogEntry *e = entry_of(a, w);
    char path[1300];
    if (!e || !e->file) return;
    char *abs = log_media(app_user_dir(), log_current(a), e->file, path, sizeof path), *u = g_filename_to_uri(abs, NULL, NULL);
    if (u) open_uri(a->win, u);
    g_free(u);
}

static void on_folder(GtkWidget *w, App *a)
{
    const LogEntry *e = entry_of(a, w);
    if (!e) return;
    const char *d = log_get(e, "carpeta");
    if (!g_file_test(d, G_FILE_TEST_IS_DIR)) { ob_message(a, GTK_MESSAGE_WARNING, _("La carpeta «%s» no está: puede haberse movido, o ser de otro disco o de otra PC."), d); return; }
    char *u = g_filename_to_uri(d, NULL, NULL);
    if (u) open_uri(a->win, u);
    g_free(u);
}

/* id: el de la entrada, o el del evento. */
static GtkWidget *id_button(App *a, const char *text, GCallback cb, const char *id)
{
    GtkWidget *b = gtk_button_new(), *l = gtk_label_new(NULL);
    char *m = g_markup_printf_escaped("<small>%s</small>", text);
    gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    gtk_container_add(GTK_CONTAINER(b), l);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    g_object_set_data_full(G_OBJECT(b), "entry", g_strdup(id), g_free);
    g_signal_connect(b, "clicked", cb, a);
    return b;
}

static GtkWidget *small_button(App *a, const char *text, GCallback cb, const LogEntry *e) { return id_button(a, text, cb, e->id); }

/* Las fotos ya achicadas: rehacer la página con cada entrada no las vuelve a leer del disco. */
static GdkPixbuf *photo(App *a, const char *path)
{
    static GHashTable *seen;
    if (!seen) seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)g_object_unref);
    GdkPixbuf *p = g_hash_table_lookup(seen, path);
    if (!p) {
        GdkPixbuf *q = gdk_pixbuf_new_from_file_at_scale(path, 300, 220, TRUE, NULL);
        if (!q) return NULL;
        p = gdk_pixbuf_apply_embedded_orientation(q);
        g_object_unref(q);
        if (g_hash_table_size(seen) > 200) g_hash_table_remove_all(seen);
        g_hash_table_insert(seen, g_strdup(path), p);
    }
    p = gdk_pixbuf_copy(p);
    if (p && a->st.night) redden(p);
    return p;
}

#define SIDE 175        /* lo que ocupan la hora y los botones al lado del texto */

static GtkWidget *entry_row(App *a, const LogSession *s, const LogEntry *e, const SasSite *pl)
{
    GtkWidget *h = gtk_hbox_new(FALSE, 8), *v = gtk_vbox_new(FALSE, 3), *t = gtk_label_new(NULL), *bv = gtk_vbox_new(FALSE, 0);
    char hm[40], *m;
    fmt_local(pl, log_jd(e->time), e->addendum ? "dayhm" : "hm", hm, sizeof hm);
    char *sp = e->addendum ? strrchr(hm, ' ') : NULL;
    if (sp) *sp = '\n';
    gtk_label_set_markup(GTK_LABEL(t), m = g_markup_printf_escaped("<b>%s</b>", hm));
    g_free(m);
    gtk_misc_set_alignment(GTK_MISC(t), 1, 0);
    gtk_widget_set_size_request(t, 64, -1);
    if (*log_get(e, "desvio_reloj_s")) {
        m = g_strdup_printf(_("El reloj de la PC estaba a %s s de UTC (±%s s)"), log_get(e, "desvio_reloj_s"), log_get(e, "desvio_reloj_error_s"));
        gtk_widget_set_tooltip_text(t, m);
        g_free(m);
    }
    gtk_box_pack_start(GTK_BOX(h), t, FALSE, FALSE, 0);
    GString *g = entry_text(a, s, e);
    GtkWidget *l = label_new(SIDE);
    gtk_label_set_markup(GTK_LABEL(l), g->str);
    gtk_label_set_selectable(GTK_LABEL(l), TRUE);
    gtk_widget_set_can_focus(l, FALSE);
    g_string_free(g, TRUE);
    gtk_box_pack_start(GTK_BOX(v), l, FALSE, FALSE, 0);
    if (e->file) {
        char path[1300];
        log_media(app_user_dir(), s, e->file, path, sizeof path);
        int img = !strcmp(e->type, "photo") || !strncmp(log_get(e, "mime"), "image/", 6);
        GdkPixbuf *p = img ? photo(a, path) : NULL;
        GtkWidget *al = gtk_alignment_new(0, 0, 0, 0), *b;
        if (p) {
            b = gtk_button_new();
            gtk_container_add(GTK_CONTAINER(b), gtk_image_new_from_pixbuf(p));
            gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
            gtk_widget_set_tooltip_text(b, _("Abrirla"));
            g_object_set_data_full(G_OBJECT(b), "entry", g_strdup(e->id), g_free);
            g_signal_connect(b, "clicked", G_CALLBACK(on_open), a);
            g_object_unref(p);
        } else b = small_button(a, !strcmp(e->type, "voice") ? _("Escuchar") : _("Abrir el archivo"), G_CALLBACK(on_open), e);
        gtk_container_add(GTK_CONTAINER(al), b);
        gtk_box_pack_start(GTK_BOX(v), al, FALSE, FALSE, 0);
    }
    if (*log_get(e, "carpeta")) {
        GtkWidget *al = gtk_alignment_new(0, 0, 0, 0);
        gtk_container_add(GTK_CONTAINER(al), small_button(a, _("Abrir la carpeta"), G_CALLBACK(on_folder), e));
        gtk_box_pack_start(GTK_BOX(v), al, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(h), v, TRUE, TRUE, 0);
    if (!s->finished && log_editable(e)) gtk_box_pack_start(GTK_BOX(bv), small_button(a, _("Corregir"), G_CALLBACK(on_edit), e), FALSE, FALSE, 0);
    if (log_can_change(s, e)) gtk_box_pack_start(GTK_BOX(bv), small_button(a, _("Quitar"), G_CALLBACK(on_remove), e), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(h), bv, FALSE, FALSE, 0);
    return h;
}

/* ------------------------------------------------------------------ los eventos de la noche, entre lo anotado */
#define EVENT(w) ((const char *)g_object_get_data(G_OBJECT(w), "entry"))
static void on_event_done(GtkWidget *w, App *a) { const Task *t = tasks_find(&a->tasks, EVENT(w)); if (t) task_done(a, EVENT(w), !t->done); }
static void on_event_edit(GtkWidget *w, App *a) { task_dialog(a, EVENT(w), 0, 0); }
static void on_event_drop(GtkWidget *w, App *a) { task_drop(a, EVENT(w)); }

/* Los que todavía no son una entrada: los pendientes, y los hechos que no se guardan. Solo en la bitácora en curso. */
static int event_here(const App *a, const LogSession *s, const Task *t)
{
    return !t->entry[0] && !s->finished && a->log_cur == log_open_now(a) && t->time > s->started - 8 * 3600000LL && t->time < s->started + 20 * 3600000LL &&
           tasks_is_of(t, a->scope);
}

static void event_text(App *a, GtkWidget *l, const Task *t)
{
    char *w = task_when(a, t), *rest = strstr(w, " · ");
    char *m = g_markup_printf_escaped(t->done ? "<span foreground=\"%s\"><i><s>%s</s></i>\n<small>%s</small></span>" : "<span foreground=\"%s\"><i>%s</i>\n<small>%s</small></span>",
                                      soft(a), t->text, rest ? rest + strlen(" · ") : "");
    if (strcmp(gtk_label_get_label(GTK_LABEL(l)), m)) gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    g_free(w);
}

static GtkWidget *event_row(App *a, const Task *t, const SasSite *pl)
{
    GtkWidget *f = gtk_frame_new(NULL), *h = gtk_hbox_new(FALSE, 8), *l = label_new(SIDE + 90), *w = gtk_label_new(NULL), *b = gtk_hbox_new(FALSE, 0), *al = gtk_alignment_new(0, 0, 0, 0);
    char hm[24], *m;
    gtk_frame_set_shadow_type(GTK_FRAME(f), GTK_SHADOW_ETCHED_IN);
    fmt_local(pl, log_jd(t->done ? t->done : t->time), "hm", hm, sizeof hm);
    gtk_label_set_markup(GTK_LABEL(w), m = g_markup_printf_escaped("<i>%s</i>", hm));
    g_free(m);
    gtk_misc_set_alignment(GTK_MISC(w), 1, 0);
    gtk_widget_set_size_request(w, 62, -1);
    gtk_box_pack_start(GTK_BOX(h), w, FALSE, FALSE, 0);
    event_text(a, l, t);
    gtk_box_pack_start(GTK_BOX(h), l, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(b), id_button(a, t->done ? _("Desmarcar") : _("Hecho"), G_CALLBACK(on_event_done), t->id), FALSE, FALSE, 0);
    if (!t->done) gtk_box_pack_start(GTK_BOX(b), id_button(a, _("Corregir"), G_CALLBACK(on_event_edit), t->id), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(b), id_button(a, _("Quitar"), G_CALLBACK(on_event_drop), t->id), FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(al), b);
    gtk_box_pack_start(GTK_BOX(h), al, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(f), h);
    gtk_widget_set_tooltip_text(f, t->keep ? _("Pendiente: al hacerlo queda anotado en la bitácora") : _("Es solo de esta noche: no se guarda en la bitácora"));
    g_object_set_data(G_OBJECT(f), "label", l);
    g_object_set_data_full(G_OBJECT(f), "event", g_strdup(t->id), g_free);
    return f;
}

void log_events_tick(App *a)
{
    GList *l = gtk_container_get_children(GTK_CONTAINER(a->log_box));
    for (GList *k = l; k; k = k->next) {
        const char *id = g_object_get_data(G_OBJECT(k->data), "event");
        const Task *t = id ? tasks_find(&a->tasks, id) : NULL;
        if (t) event_text(a, g_object_get_data(G_OBJECT(k->data), "label"), t);
    }
    g_list_free(l);
}

/* Los que van antes de esa hora y todavía no se mostraron. Los hechos cuentan a la hora en que se hicieron. */
static int events_until(App *a, const LogSession *s, const SasSite *pl, long long ms, char *shown)
{
    int n = 0;
    for (;;) {
        int best = -1;
#define AT(t) ((t)->done ? (t)->done : (t)->time)
        for (int i = 0; i < a->tasks.n; i++) {
            const Task *t = &a->tasks.t[i];
            if (!shown[i] && AT(t) < ms && event_here(a, s, t) && (best < 0 || AT(t) < AT(&a->tasks.t[best]))) best = i;
        }
#undef AT
        if (best < 0) return n;
        shown[best] = 1;
        n++;
        gtk_box_pack_start(GTK_BOX(a->log_box), event_row(a, &a->tasks.t[best], pl), FALSE, FALSE, 0);
    }
}

static void title_fill(App *a, const LogSession *s, const SasSite *pl)
{
    GString *g = g_string_new(NULL);
    char d[48], *m;
    fmt_local(pl, log_jd(s->started), "dayhm", d, sizeof d);
    m = g_markup_printf_escaped("<big><b>%s</b></big>\n%s%s%s", s->name, d, *s->place ? " · " : "", s->place);
    g_string_append(g, m);
    g_free(m);
    for (int i = 0; i < s->nscope; i++) { m = g_markup_printf_escaped(" · %s", s->scope[i]); g_string_append(g, m); g_free(m); }
    if (!isnan(s->lat)) {
        SkyNight k;
        char u[24], w[24];
        sn_night(log_jd(s->started), s->lat, s->lon, &k);
        fmt_local(pl, k.dusk, "hm", u, sizeof u);
        fmt_local(pl, k.dawn, "hm", w, sizeof w);
        m = g_strdup_printf(_("\nNoche cerrada de %s a %s · Luna %s, %.0f %% iluminada"), u, w, k.waxing ? _("creciente") : _("menguante"), 100 * k.illum);
        g_string_append(g, m);
        g_free(m);
    }
    if (s->ntag) {
        g_string_append_printf(g, "\n<span foreground=\"%s\">", soft(a));
        for (int i = 0; i < s->ntag; i++) { m = g_markup_printf_escaped("%s#%s", i ? "  " : "", s->tag[i]); g_string_append(g, m); g_free(m); }
        g_string_append(g, "</span>");
    }
    if (s->finished) {
        fmt_local(pl, log_jd(s->finished), "dayhm", d, sizeof d);
        g_string_append_printf(g, "\n<span foreground=\"%s\"><b>", gold(a));
        g_string_append_printf(g, _("Sellada el %s: lo escrito ya no cambia. Lo que agregues va como adenda."), d);
        g_string_append(g, "</b></span>");
    }
    gtk_label_set_markup(GTK_LABEL(a->log_title), g->str);
    g_string_free(g, TRUE);
}

static gboolean scroll_end(gpointer d)
{
    App *a = d;
    GtkAdjustment *v = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(a->log_sw));
    double *to = g_object_get_data(G_OBJECT(a->log_sw), "to");
    gtk_adjustment_set_value(v, fmin(to ? *to : 0, fmax(0, v->upper - v->page_size)));
    return FALSE;
}

static void timeline_fill(App *a)
{
    static char shown[64], tab[96];
    static int rows;
    const LogSession *s = log_current(a);
    scopes_fill(a, s);
    GtkAdjustment *adj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(a->log_sw));
    double *to = g_new(double, 1);
    /* la misma sesión sigue donde estaba; si se le agregó algo, se ve el final */
    *to = !s || strcmp(shown, s->id) || strcmp(tab, a->scope) ? 0 : s->ne > rows ? 1e9 : adj->value;
    snprintf(shown, sizeof shown, "%s", s ? s->id : "");
    snprintf(tab, sizeof tab, "%s", a->scope);
    rows = s ? s->ne : 0;
    g_object_set_data_full(G_OBJECT(a->log_sw), "to", to, g_free);
    GList *l = gtk_container_get_children(GTK_CONTAINER(a->log_box));
    for (GList *k = l; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(l);
    gtk_widget_set_visible(a->log_empty, !s);
    gtk_widget_set_visible(a->log_bar, s != NULL);
    if (!s) {
        char *m = g_strdup_printf("<big><b>%s</b></big>\n%s", _("Tu bitácora de observación"),
            _("Cada noche es una sesión: observaciones, condiciones del cielo, star tests, notas, fotos y resultados de otras apps, con su hora. "
              "Al terminar se sella, y desde ahí solo se le suman adendas. Es el mismo formato que Observing Log de Android: el respaldo ZIP va y vuelve entre los dos."));
        gtk_label_set_markup(GTK_LABEL(a->log_title), m);
        g_free(m);
        return;
    }
    SasSite pl;
    log_place(a, s, &pl);
    title_fill(a, s, &pl);
    gtk_widget_set_visible(g_object_get_data(G_OBJECT(a->log_bar), "seal"), !s->finished);
    int add = 0, seen = 0;
    char *ev = g_new0(char, a->tasks.n + 1);
    for (int i = 0; i < s->ne; i++) {
        if (!log_is_of(&s->e[i], a->scope)) continue;
        seen++;
        events_until(a, s, &pl, s->e[i].addendum ? G_MAXINT64 : s->e[i].time, ev);
        if (s->e[i].addendum && !add++) {
            GtkWidget *t = label_new(0);
            char *m = g_strdup_printf("<span foreground=\"%s\"><b>%s</b></span>", gold(a), _("Adendas"));
            gtk_label_set_markup(GTK_LABEL(t), m);
            g_free(m);
            gtk_box_pack_start(GTK_BOX(a->log_box), t, FALSE, FALSE, 4);
        }
        gtk_box_pack_start(GTK_BOX(a->log_box), entry_row(a, s, &s->e[i], &pl), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(a->log_box), gtk_hseparator_new(), FALSE, FALSE, 0);
    }
    seen += events_until(a, s, &pl, G_MAXINT64, ev);
    g_free(ev);
    if (!seen) {
        GtkWidget *t = label_new(1);
        gtk_label_set_text(GTK_LABEL(t), _("Todavía no hay nada anotado: empezá con una observación (O) o con las condiciones del cielo (C), o elegí entre todo con «+»."));
        gtk_box_pack_start(GTK_BOX(a->log_box), t, FALSE, FALSE, 0);
    }
    gtk_widget_show_all(a->log_box);
    gtk_widget_queue_resize(a->log_sw);
    g_idle_add_full(G_PRIORITY_LOW, scroll_end, a, NULL);
}

/* ------------------------------------------------------------------ las listas */
static int cur_list(App *a) { return MAX(0, gtk_combo_box_get_active(GTK_COMBO_BOX(a->list_combo))); }

static void list_rows_fill(App *a)
{
    int k = cur_list(a), es = !strcmp(i18n_lang(), "es");
    const ObsList *l = lists_get(k);
    char b[160], t[24];
    gtk_list_store_clear(a->list_rows);
    for (int i = 0; i < l->n; i++) {
        const ListMark *m = lists_seen(&a->prog, k, l->it[i].num);
        GtkTreeIter it;
        char when[48] = "", *ses = NULL;
        GString *ty = g_string_new(NULL);
        char **p = g_strsplit(l->it[i].type, " ", -1);
        for (int j = 0; p[j] && *p[j]; j++) g_string_append_printf(ty, "%s%s", ty->len ? " + " : "", obs_label(OS_SUB, p[j]));
        g_strfreev(p);
        if (m) {
            sas_fmt_iso(log_jd(m->time) + sas_utc_offset(log_jd(m->time), NAN) / 24, t, sizeof t, ' ');
            snprintf(when, sizeof when, "✓ %.10s", t);
            if (!m->entry[0]) ses = g_strdup(_("marcado a mano"));
            for (int j = 0; j < a->nlog && !ses; j++) if (!strcmp(a->log[j].id, m->session)) ses = g_strdup(a->log[j].name);
        }
        gtk_list_store_append(a->list_rows, &it);
        gtk_list_store_set(a->list_rows, &it, I_LABEL, lists_label(k, l->it[i].num, es, b, sizeof b), I_TYPE, ty->str, I_WHEN, when, I_SESSION, ses ? ses : "",
                           I_NUM, l->it[i].num, I_COLOR, m ? gold(a) : NULL, -1);
        g_string_free(ty, TRUE);
        g_free(ses);
    }
    snprintf(b, sizeof b, _("%d de %d"), a->prog.count[k], l->n);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(a->list_bar), b);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(a->list_bar), l->n ? fmin(1, (double)a->prog.count[k] / l->n) : 0);
    gtk_widget_set_sensitive(a->list_mark, FALSE);
}

static void on_list(GtkComboBox *c, App *a) { if (!a->filling) list_rows_fill(a); }

static int list_selected(App *a)
{
    GtkTreeIter it;
    int n = -1;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->list_view)), NULL, &it))
        gtk_tree_model_get(GTK_TREE_MODEL(a->list_rows), &it, I_NUM, &n, -1);
    return n;
}

static void on_item(GtkTreeSelection *s, App *a)
{
    int n = list_selected(a);
    const ListMark *m = n > 0 ? lists_seen(&a->prog, cur_list(a), n) : NULL;
    gtk_widget_set_sensitive(a->list_mark, n > 0 && (!m || !m->entry[0]));
    gtk_button_set_label(GTK_BUTTON(a->list_mark), m && !m->entry[0] ? _("Quitar la marca") : _("Marcar como visto"));
}

static void on_mark(GtkButton *b, App *a)
{
    int n = list_selected(a), k = cur_list(a);
    if (n < 0) return;
    const ListMark *m = lists_seen(&a->prog, k, n);
    g_mkdir_with_parents(app_user_dir(), 0755);
    if (!lists_mark(app_user_dir(), k, n, m ? 0 : log_ms(sas_jd_now()))) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar en %s."), app_user_dir());
    GtkAdjustment *v = gtk_tree_view_get_vadjustment(GTK_TREE_VIEW(a->list_view));
    double at = v->value;
    log_reload(a, NULL);
    while (gtk_events_pending()) gtk_main_iteration();
    gtk_adjustment_set_value(v, at);
}

void log_show(App *a, const char *id)
{
    log_reload(a, id);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(a->center), PAGE_LOG);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(a->left), 1);
}

static void on_item_open(GtkTreeView *v, GtkTreePath *p, GtkTreeViewColumn *c, App *a)
{
    int n = list_selected(a);
    const ListMark *m = n > 0 ? lists_seen(&a->prog, cur_list(a), n) : NULL;
    char id[64];
    if (!m || !m->entry[0]) return;
    snprintf(id, sizeof id, "%s", m->session);
    log_show(a, id);
}

GtkWidget *lists_build(App *a)
{
    static const char *const H[] = { N_("Objeto"), N_("Visto"), N_("Tipo"), N_("Bitácora") };
    GtkWidget *v = gtk_vbox_new(FALSE, 6), *h = gtk_hbox_new(FALSE, 8), *t = label_new(1);
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    a->list_combo = gtk_combo_box_new_text();
    for (int i = 0; i < LS_N; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(a->list_combo), _(LS_NAMES[i]));
    gtk_combo_box_set_active(GTK_COMBO_BOX(a->list_combo), 0);
    g_signal_connect(a->list_combo, "changed", G_CALLBACK(on_list), a);
    a->list_bar = gtk_progress_bar_new();
    a->list_mark = gtk_button_new_with_label(_("Marcar como visto"));
    g_signal_connect(a->list_mark, "clicked", G_CALLBACK(on_mark), a);
    gtk_box_pack_start(GTK_BOX(h), a->list_combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(h), a->list_bar, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(h), a->list_mark, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), h, FALSE, FALSE, 0);
    a->list_rows = gtk_list_store_new(I_COLS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING);
    a->list_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->list_rows));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(a->list_view), TRUE);
    for (int i = 0; i <= I_SESSION; i++) {
        gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(a->list_view), -1, _(H[i]), gtk_cell_renderer_text_new(), "text", i, "foreground", I_COLOR, NULL);
        gtk_tree_view_column_set_resizable(gtk_tree_view_get_column(GTK_TREE_VIEW(a->list_view), i), TRUE);
    }
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->list_view)), "changed", G_CALLBACK(on_item), a);
    g_signal_connect(a->list_view, "row-activated", G_CALLBACK(on_item_open), a);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), a->list_view);
    gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    char *m = g_markup_printf_escaped("<small>%s</small>", _("Se marcan solas: cada observación se reconoce por su objeto («M 42», «NGC 1976», «Alfa Centauri», «Copérnico»). "
                                      "Lo que no se reconoce o viste antes de tener la bitácora se marca a mano. Doble clic: la sesión donde lo viste."));
    gtk_label_set_markup(GTK_LABEL(t), m);
    g_free(m);
    gtk_box_pack_start(GTK_BOX(v), t, FALSE, FALSE, 0);
    return page_new(v);
}

/* ------------------------------------------------------------------ leer y guardar */
void log_reload(App *a, const char *id)
{
    char keep[64] = "";
    const LogSession *c = log_current(a);
    if (id || c) snprintf(keep, sizeof keep, "%s", id ? id : c->id);
    log_list_free(a->log, a->nlog);
    a->nlog = log_list(app_user_dir(), &a->log);
    a->log_cur = -1;
    for (int i = 0; i < a->nlog; i++) if (!strcmp(a->log[i].id, keep)) a->log_cur = i;
    if (a->log_cur < 0) a->log_cur = log_open_now(a);      /* la de esta noche, si está en curso */
    lists_progress_free(&a->prog);
    lists_progress(a->log, a->nlog, app_user_dir(), &a->prog);
    side_fill(a);
    timeline_fill(a);
    list_rows_fill(a);
    tasks_fill(a);
    plan_refresh(a);
}

int log_commit(App *a)
{
    const LogSession *s = log_current(a);
    int ok = s && log_save(s, app_user_dir());
    if (!ok) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar la bitácora en %s."), app_user_dir());
    log_reload(a, NULL);
    return ok;
}

/* ------------------------------------------------------------------ acciones */
void log_new(App *a)
{
    const SasProfile *p = &a->st.profile;
    const SasSite *site = a->cur >= 0 ? &p->sites[a->cur] : NULL;
    double now = sas_jd_now();
    char d[32] = "", *name;
    LogSession s;
    SasSite sys;
    memset(&sys, 0, sizeof sys);
    sys.tz_hours = NAN;
    fmt_local(site ? site : &sys, now - 0.5, "day", d, sizeof d);           /* la noche lleva la fecha del atardecer */
    name = g_strdup_printf(_("Noche del %s"), d);
    log_session_init(&s, name, log_ms(now));
    g_free(name);
    if (site) {
        free(s.place);
        s.place = strdup(site->name);
        s.lat = site->lat;
        s.lon = site->lon;
    }
    int scopes = 0;
    const char *one = NULL;
    for (int i = 0; i < p->ngear; i++) if (!strcmp(p->gear[i].kind, "telescope")) { scopes++; one = p->gear[i].name; }
    if (scopes == 1) log_strings_set(&s.scope, &s.nscope, (char *[]){ (char *)one }, 1);
    if (log_session_dialog(a, &s, 1)) {
        tasks_into_log(a, &s);
        if (log_ms(now) - s.started > 10 * 3600000LL) night_dont_ask(s.id);
        if (log_save(&s, app_user_dir())) { log_show(a, s.id); tasks_fill(a); }
        else ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar la bitácora en %s."), app_user_dir());
    }
    log_session_free(&s);
}

void log_tonight(App *a)
{
    int i = log_open_now(a);
    char id[64];
    if (i < 0) { log_new(a); return; }
    snprintf(id, sizeof id, "%s", a->log[i].id);
    log_show(a, id);
}

void log_edit(App *a)
{
    LogSession *s = log_current(a);
    if (!s) return;
    if (s->finished) { app_status(a, _("La bitácora está sellada: sus datos ya no cambian.")); return; }
    if (log_session_dialog(a, s, 0)) log_commit(a);
}

void log_delete_ask(App *a)
{
    const LogSession *s = log_current(a);
    if (!s || !ob_confirm(a, GTK_STOCK_DELETE, _("¿Borrar «%s» entera, con sus %d entradas y sus fotos?\n\nNo se puede deshacer. Si querés guardar una copia, exportala antes."),
                          s->name, s->ne)) return;
    if (!log_delete(app_user_dir(), s->id)) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo borrar la bitácora."));
    log_reload(a, NULL);
}

/* El equipo del perfil que Observing Log sabe leer: los binoculares no están entre sus tipos. */
static int gear_out(const SasProfile *p, LogGear **out)
{
    int n = 0;
    *out = g_new0(LogGear, p->ngear + 1);
    for (int i = 0; i < p->ngear; i++) {
        const SasGear *g = &p->gear[i];
        if (!strcmp(g->kind, "binoculars")) continue;
        LogGear *o = &(*out)[n++];
        snprintf(o->kind, sizeof o->kind, "%s", g->kind);
        snprintf(o->name, sizeof o->name, "%s", g->name);
        o->aperture = g->aperture;
        o->focal = g->focal;
        o->afov = g->afov;
        o->factor = g->factor;
    }
    return n;
}

void log_export_ask(App *a, int all)
{
    const LogSession *s = log_current(a);
    if (all ? !a->nlog : !s) { app_status(a, _("No hay ninguna bitácora para exportar.")); return; }
    char day[16], id[64], *name, *p;
    sas_fmt_iso(sas_jd_now(), day, sizeof day, ' ');
    if (!all) snprintf(id, sizeof id, "%s", s->id);
    name = all ? g_strdup_printf("bitacora-%.10s.zip", day) : g_strdup_printf("bitacora-%s.zip", id);
    p = ob_choose_file(a, all ? _("Exportar todas las bitácoras") : _("Exportar la bitácora"), 1, name);
    g_free(name);
    if (!p) return;
    LogGear *g;
    char *one[1] = { id };
    int n = gear_out(&a->st.profile, &g);
    if (log_export(app_user_dir(), p, all ? NULL : one, all ? 0 : 1, g, n)) app_status(a, _("Exportado: %s. Se abre con Observing Log de Android o en otra PC."), p);
    else ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo escribir «%s»."), p);
    g_free(g);
    g_free(p);
}

/* Lo del inventario que falta en el perfil, por tipo y nombre. Devuelve cuántos se sumaron. */
static int gear_in(App *a, const LogImport *im)
{
    int add = 0;
    settings_profile_begin(&a->st);
    SasProfile *p = &a->st.profile;
    for (int i = 0; i < im->ngear; i++) {
        const LogGear *g = &im->gear[i];
        int have = 0;
        for (int k = 0; k < p->ngear; k++) have |= !strcmp(p->gear[k].kind, g->kind) && !g_ascii_strcasecmp(p->gear[k].name, g->name);
        if (have) continue;
        SasGear n;
        memset(&n, 0, sizeof n);
        snprintf(n.kind, sizeof n.kind, "%s", g->kind);
        snprintf(n.name, sizeof n.name, "%s", g->name);
        n.aperture = g->aperture;
        n.focal = g->focal;
        n.afov = g->afov;
        n.factor = g->factor;
        n.magnification = NAN;
        sas_profile_set_gear(p, &n);
        add++;
    }
    if (add && !settings_profile_commit(&a->st)) add = 0;
    return add;
}

void log_import_ask(App *a)
{
    char *p = ob_choose_file(a, _("Importar un respaldo de Observing Log o de otra PC"), 0, NULL);
    if (!p) return;
    LogImport im;
    if (!log_import_open(&im, app_user_dir(), p)) {
        ob_message(a, GTK_MESSAGE_ERROR, _("«%s» no es un respaldo de bitácoras, o está dañado."), p);
        g_free(p);
        return;
    }
    int fresh = 0, add = 0, same = 0, bad = 0;
    char last[64] = "", path[1000];
    for (int i = 0; i < im.n; i++) {
        const LogImportItem *it = &im.it[i];
        int rep = it->kind == LI_ASK && ob_confirm(a, _("Reemplazar"), _("«%s» está abierta en esta PC y la del respaldo es distinta (%s, con %d entradas).\n\n"
            "¿Reemplazar la de esta PC? %d de sus entradas no están en el respaldo y se perderían. Con Cancelar queda la de acá."),
            it->s.name, it->s.finished ? _("sellada") : _("abierta"), it->s.ne, it->fresh);
        int r = log_import_apply(&im, app_user_dir(), i, rep);
        if (r < 0) bad++;
        else if (!r) same++;
        else if (it->kind == LI_ADDENDA) add += it->fresh;
        else fresh++;
        if (r > 0) snprintf(last, sizeof last, "%s", it->s.id);
    }
    int ng = gear_in(a, &im);
    snprintf(path, sizeof path, "%s/lists_manual.json", im.tmp);
    if (im.marks) lists_marks_merge(app_user_dir(), path);
    log_import_close(&im);
    if (ng) app_profile_changed(a, a->cur);
    if (*last) log_show(a, last);
    else log_reload(a, NULL);
    if (bad) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudieron guardar %d de las bitácoras: revisá el espacio libre en %s."), bad, app_user_dir());
    app_status(a, _("Importado: %d bitácoras, %d adendas y %d equipos. Sin cambios: %d."), fresh, add, ng, same);
    g_free(p);
}

/* ------------------------------------------------------------------ armar */
static void on_session(GtkTreeSelection *sel, App *a)
{
    GtkTreeIter it;
    char *id;
    if (a->filling || !gtk_tree_selection_get_selected(sel, NULL, &it)) return;
    gtk_tree_model_get(GTK_TREE_MODEL(a->log_rows), &it, S_ID, &id, -1);
    for (int i = 0; i < a->nlog; i++) if (!strcmp(a->log[i].id, id)) a->log_cur = i;
    g_free(id);
    timeline_fill(a);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(a->center), PAGE_LOG);
}

static void on_new(GtkButton *b, App *a) { log_new(a); }
static void on_import(GtkButton *b, App *a) { log_import_ask(a); }
static void on_obs(GtkButton *b, App *a) { log_observation(a, NULL); }
static void on_cond(GtkButton *b, App *a) { log_conditions(a, NULL); }
static void on_star(GtkButton *b, App *a) { log_startest(a, NULL); }
static void on_note(GtkButton *b, App *a) { log_note(a, NULL); }
static void on_seal(GtkButton *b, App *a) { const LogSession *s = log_current(a); if (s) night_close(a, s->id); }

GtkWidget *log_build_side(App *a)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 4), *b = gtk_button_new_with_mnemonic(_("Una _bitácora nueva…"));
    a->log_cur = -1;
    a->log_rows = gtk_list_store_new(S_COLS, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_STRING);
    a->log_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->log_rows));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->log_view), FALSE);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(a->log_view), FALSE);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(a->log_view), -1, "", gtk_cell_renderer_pixbuf_new(), "pixbuf", S_THUMB, NULL);
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(a->log_view), -1, "", r, "markup", S_TEXT, NULL);
    gtk_tree_view_set_tooltip_column(GTK_TREE_VIEW(a->log_view), S_TEXT);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->log_view)), "changed", G_CALLBACK(on_session), a);
    g_signal_connect(b, "clicked", G_CALLBACK(on_new), a);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sw), a->log_view);
    gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(v), b, FALSE, FALSE, 0);
    return v;
}

GtkWidget *log_build(App *a)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 8), *h = gtk_hbox_new(FALSE, 4), *b;
    static const struct { const char *t, *tip; GCallback cb; } B[] = {
        { N_("_Observación…"), N_("Un objeto y cómo lo viste (O)"), G_CALLBACK(on_obs) },
        { N_("_Condiciones…"), N_("Seeing, transparencia, magnitud límite, SQM… (C)"), G_CALLBACK(on_cond) },
        { N_("Star _test…"), N_("Strehl y error del frente de onda; también los de Telescopium (T)"), G_CALLBACK(on_star) },
        { N_("_Nota…"), N_("Un texto libre (A)"), G_CALLBACK(on_note) },
        { N_("_Fotos…"), N_("Una o varias fotos o dibujos"), NULL },
        { N_("A_rchivo…"), N_("El resultado de otra app o cualquier archivo"), NULL } };
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    gtk_box_pack_start(GTK_BOX(v), a->log_title = label_new(1), FALSE, FALSE, 0);
    a->log_empty = gtk_hbox_new(FALSE, 6);
    b = gtk_button_new_with_mnemonic(_("Una _bitácora nueva…"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_new), a);
    gtk_box_pack_start(GTK_BOX(a->log_empty), b, FALSE, FALSE, 0);
    b = gtk_button_new_with_mnemonic(_("_Importar un respaldo…"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_import), a);
    gtk_box_pack_start(GTK_BOX(a->log_empty), b, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), a->log_empty, FALSE, FALSE, 0);
    a->log_bar = h;
    for (guint i = 0; i < G_N_ELEMENTS(B); i++) {
        b = gtk_button_new_with_mnemonic(_(B[i].t));
        gtk_widget_set_tooltip_text(b, _(B[i].tip));
        if (B[i].cb) g_signal_connect(b, "clicked", B[i].cb, a);
        else g_signal_connect_swapped(b, "clicked", i == 4 ? G_CALLBACK(log_photo) : G_CALLBACK(log_resource), a);
        gtk_box_pack_start(GTK_BOX(h), b, FALSE, FALSE, 0);
    }
    b = gtk_button_new_with_mnemonic(_("Cerrar la noche…"));
    gtk_widget_set_tooltip_text(b, _("Repasar lo pendiente, escribir una nota final y sellar"));
    g_signal_connect(b, "clicked", G_CALLBACK(on_seal), a);
    g_object_set_data(G_OBJECT(h), "seal", b);
    gtk_box_pack_end(GTK_BOX(h), b, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), h, FALSE, FALSE, 0);
    a->scope_nb = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(a->scope_nb), TRUE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(a->scope_nb), FALSE);
    gtk_widget_set_can_focus(a->scope_nb, FALSE);
    gtk_widget_set_no_show_all(a->scope_nb, TRUE);
    g_signal_connect_after(a->scope_nb, "switch-page", G_CALLBACK(on_scope), a);
    gtk_box_pack_start(GTK_BOX(v), a->scope_nb, FALSE, FALSE, 0);
    a->log_box = gtk_vbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(v), a->log_box, FALSE, FALSE, 0);
    gtk_widget_show_all(a->log_bar);
    gtk_widget_show_all(a->log_empty);
    gtk_widget_set_no_show_all(a->log_bar, TRUE);
    gtk_widget_set_no_show_all(a->log_empty, TRUE);
    a->log_sw = page_new(v);
    g_signal_connect_swapped(a->log_sw, "map", G_CALLBACK(log_refresh), a);      /* recién ahí se sabe el ancho de los textos */
    return a->log_sw;
}
