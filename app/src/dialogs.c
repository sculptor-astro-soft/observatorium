/* Observatorium — los diálogos: lugar, equipo, perfil, preferencias y ayuda.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "about.h"
#include "i18n.h"
#include "../core/obs.h"
#include "version.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

void ob_message(App *a, GtkMessageType t, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, t, GTK_BUTTONS_CLOSE, "%s", s);
    g_free(s);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

int ob_confirm(App *a, const char *ok, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s", s);
    g_free(s);
    gtk_dialog_add_buttons(GTK_DIALOG(d), GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, ok, GTK_RESPONSE_OK, NULL);
    int r = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK;
    gtk_widget_destroy(d);
    return r;
}

GtkWidget *ob_row(GtkWidget *t, int r, const char *label, GtkWidget *w)
{
    if (GTK_IS_ENTRY(w)) gtk_entry_set_activates_default(GTK_ENTRY(w), TRUE);
    GtkWidget *l = gtk_label_new(label);
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0.5);
    g_object_set_data(G_OBJECT(w), "label", l);
    gtk_table_attach(GTK_TABLE(t), l, 0, 1, r, r + 1, GTK_FILL, GTK_FILL, 4, 2);
    gtk_table_attach(GTK_TABLE(t), w, 1, 2, r, r + 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 2);
    return w;
}

/* Un número con punto o coma. vacío: NAN. 0 si no se entiende o se va del rango. */
int ob_read_num(GtkWidget *e, double lo, double hi, double *v)
{
    char *s = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(e)))), *end;
    for (char *c = s; *c; c++) if (*c == ',') *c = '.';
    int ok = 1;
    if (!*s) *v = NAN;
    else {
        double x = g_ascii_strtod(s, &end);
        ok = !*end && x >= lo && x <= hi;
        if (ok) *v = x;
    }
    g_free(s);
    return ok;
}

static void set_num(GtkWidget *e, const char *fmt, double v)
{
    char b[40] = "";
    if (!isnan(v)) snprintf(b, sizeof b, fmt, v);
    gtk_entry_set_text(GTK_ENTRY(e), b);
}

static int saved(App *a, int ok)
{
    if (!ok) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar el perfil compartido en %s."), sas_profile_path());
    return ok;
}

static int find_site(const SasProfile *p, const char *id)
{
    for (int i = 0; i < p->nsites; i++) if (!strcmp(p->sites[i].id, id)) return i;
    return -1;
}

/* ------------------------------------------------------------------ un lugar */

/* El huso del sistema, con nombre: $TZ, /etc/timezone o el enlace /etc/localtime. */
static void system_zone(char *out, size_t n)
{
    out[0] = 0;
    const char *tz = getenv("TZ");
    if (tz && strchr(tz, '/') && tz[0] != ':' && tz[0] != '/') { snprintf(out, n, "%s", tz); return; }
#ifndef _WIN32
    char *s = NULL, *l;
    if (g_file_get_contents("/etc/timezone", &s, NULL, NULL) && strchr(g_strstrip(s), '/')) snprintf(out, n, "%s", s);
    g_free(s);
    if (!out[0] && (l = g_file_read_link("/etc/localtime", NULL))) {
        const char *z = strstr(l, "zoneinfo/");
        if (z) snprintf(out, n, "%s", z + 9);
        g_free(l);
    }
#endif
}

/* "America/Montevideo", "-3", "GMT-03:00" o vacío (la hora del sistema). 0 si no se entiende. */
static int read_zone(const char *text, SasSite *s)
{
    char *t = g_strstrip(g_strdup(text)), *end;
    s->tz[0] = 0;
    s->tz_hours = NAN;
    const char *q = !strncmp(t, "GMT", 3) || !strncmp(t, "UTC", 3) ? t + 3 : t;
    int ok = 1;
    if (!*t) ok = 1;
    else if (strchr("+-0123456789", *q) || !*q) {
        double h = g_ascii_strtod(q, &end);
        if (*end == ':') { double m = g_ascii_strtod(end + 1, &end) / 60; h += *q == '-' ? -m : m; }
        ok = !*end && fabs(h) <= 14;
        s->tz_hours = h;
    } else if (strchr(t, '/') && !strchr(t, ' ') && strlen(t) < sizeof s->tz) {
#ifndef _WIN32
        char *z = g_build_filename("/usr/share/zoneinfo", t, NULL);
        ok = !g_file_test("/usr/share/zoneinfo", G_FILE_TEST_IS_DIR) || g_file_test(z, G_FILE_TEST_IS_REGULAR);
        g_free(z);
#endif
        snprintf(s->tz, sizeof s->tz, "%s", t);
    } else ok = 0;
    g_free(t);
    return ok;
}

void place_dialog(App *a, int i, double lat, double lon)
{
    SasSite s;
    int is_new = i < 0;
    if (is_new) {
        memset(&s, 0, sizeof s);
        s.lat = lat;
        s.lon = lon;
        s.height = NAN;
        s.tz_hours = NAN;
        system_zone(s.tz, sizeof s.tz);
        const char *town = isnan(lat) ? NULL : mapview_nearest_town(lat, lon, 25, NULL);
        if (town) snprintf(s.name, sizeof s.name, "%s", town);
    } else s = a->st.profile.sites[i];
    GtkWidget *dlg = gtk_dialog_new_with_buttons(is_new ? _("Un lugar nuevo") : _("Editar el lugar"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    GtkWidget *h = gtk_hbox_new(FALSE, 8), *t = gtk_table_new(10, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(h), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(dlg)->vbox), h, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(h), t, FALSE, FALSE, 0);
    MapView *map = mapview_new();
    gtk_widget_set_size_request(mapview_widget(map), 400, 320);
    gtk_box_pack_start(GTK_BOX(h), mapview_widget(map), TRUE, TRUE, 0);
    int r = 0;
    GtkWidget *name = ob_row(t, r++, _("Nombre:"), gtk_entry_new());
    GtkWidget *elat = ob_row(t, r++, _("Latitud (°, sur negativa):"), gtk_entry_new());
    GtkWidget *elon = ob_row(t, r++, _("Longitud (°, oeste negativa):"), gtk_entry_new());
    GtkWidget *alt = ob_row(t, r++, _("Altura (m):"), gtk_entry_new());
    gtk_widget_set_tooltip_text(alt, _("Sirve para elegir el punto de grilla del pronóstico, sobre todo en zonas con relieve"));
    GtkWidget *tz = ob_row(t, r++, _("Huso horario:"), gtk_entry_new());
    gtk_widget_set_tooltip_text(tz, _("America/Montevideo, Europe/Madrid… o la diferencia con UTC (-3). Vacío: la hora del sistema"));
    GtkWidget *bor = ob_row(t, r++, _("Clase de Bortle:"), gtk_entry_new());
    GtkWidget *sqm = ob_row(t, r++, _("SQM (mag/arcsec²):"), gtk_entry_new());
    GtkWidget *nelm = ob_row(t, r++, _("Magnitud límite a ojo:"), gtk_entry_new());
    for (int k = 0; k < 3; k++)
        gtk_widget_set_tooltip_text((GtkWidget *[]){ bor, sqm, nelm }[k], _("Lo que mediste o estimaste vos. Puede quedar vacío"));
    GtkWidget *def = ob_row(t, r++, "", gtk_check_button_new_with_mnemonic(_("El lugar por _defecto")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(def), is_new ? a->st.profile.nsites == 0 : i == a->st.profile.current);
    if (!is_new && i == a->st.profile.current) gtk_widget_set_sensitive(def, FALSE);
    gtk_entry_set_text(GTK_ENTRY(name), s.name);
    set_num(elat, "%.8g", s.lat);
    set_num(elon, "%.8g", s.lon);
    set_num(alt, "%.0f", s.height);
    char z[64];
    if (s.tz[0]) snprintf(z, sizeof z, "%s", s.tz);
    else if (isfinite(s.tz_hours)) snprintf(z, sizeof z, "%g", s.tz_hours);
    else z[0] = 0;
    gtk_entry_set_text(GTK_ENTRY(tz), z);
    set_num(bor, "%g", s.bortle > 0 ? s.bortle : NAN);
    set_num(sqm, "%g", s.sqm > 0 ? s.sqm : NAN);
    set_num(nelm, "%g", s.nelm > 0 ? s.nelm : NAN);
    mapview_bind_entries(map, elat, elon, name);
    if (!isnan(s.lat)) { mapview_show(map, s.lat, s.lon, 6); mapview_set_pin(map, s.lat, s.lon); }
    else mapview_show(map, -20, -60, 120);
    gtk_widget_show_all(dlg);
    while (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        SasSite n = s;
        if (!ob_read_num(elat, -90, 90, &n.lat) || !ob_read_num(elon, -180, 360, &n.lon) || isnan(n.lat) || isnan(n.lon)) {
            ob_message(a, GTK_MESSAGE_WARNING, _("Elegí la ubicación: un clic en el mapa, o la latitud (−90 a 90) y la longitud (−180 a 180)."));
            continue;
        }
        if (n.lon > 180) n.lon -= 360;
        if (!ob_read_num(alt, -500, 9000, &n.height)) { ob_message(a, GTK_MESSAGE_WARNING, _("Revisá la altura, en metros.")); continue; }
        if (isnan(n.height)) n.height = 0;
        if (!read_zone(gtk_entry_get_text(GTK_ENTRY(tz)), &n)) {
            ob_message(a, GTK_MESSAGE_WARNING, _("No reconozco ese huso horario. Se escribe como America/Montevideo, o la diferencia con UTC: -3."));
            continue;
        }
        if (!ob_read_num(bor, 1, 9, &n.bortle) || !ob_read_num(sqm, 10, 23, &n.sqm) || !ob_read_num(nelm, 0.1, 9, &n.nelm)) {
            ob_message(a, GTK_MESSAGE_WARNING, _("Revisá el cielo: Bortle de 1 a 9, SQM de 10 a 23 y magnitud límite de 0,1 a 9."));
            continue;
        }
        if (isnan(n.bortle)) n.bortle = 0;
        if (isnan(n.sqm)) n.sqm = 0;
        if (isnan(n.nelm)) n.nelm = 0;
        char *nm = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(name))));
        if (!*nm) { g_free(nm); nm = g_strdup_printf("%.3f, %.3f", n.lat, n.lon); }
        snprintf(n.name, sizeof n.name, "%s", nm);
        g_free(nm);
        settings_profile_begin(&a->st);
        SasProfile *p = &a->st.profile;
        int k = is_new ? -1 : find_site(p, s.id), clash = 0, cur = p->current;
        for (int j = 0; j < p->nsites; j++) clash |= j != k && !strcmp(p->sites[j].name, n.name);
        if (clash) { ob_message(a, GTK_MESSAGE_WARNING, _("Ya hay un lugar que se llama «%s»."), n.name); continue; }
        if (k < 0) k = sas_profile_set_site(p, &n);
        else p->sites[k] = n;
        p->current = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(def)) || cur < 0 ? k : cur;
        saved(a, settings_profile_commit(&a->st));
        gtk_widget_destroy(dlg);
        app_profile_changed(a, k);
        return;
    }
    gtk_widget_destroy(dlg);
}

/* ------------------------------------------------------------------ el equipo */
static const struct { const char *key, *name; int f; } KIND[] = {   /* f: 1 abertura, 2 focal, 4 campo, 8 factor, 16 aumento, 32 píxel (y qué cámara es) */
    { "telescope", N_("Telescopio"), 3 }, { "eyepiece", N_("Ocular"), 6 }, { "barlow", N_("Barlow o reductor"), 8 },
    { "filter", N_("Filtro"), 0 }, { "camera", N_("Cámara"), 32 }, { "mount", N_("Montura"), 0 },
    { "binoculars", N_("Binoculares"), 21 }, { "other", N_("Otro"), 0 } };

static int kind_index(const char *k)
{
    for (guint i = 0; i < G_N_ELEMENTS(KIND); i++) if (!strcmp(KIND[i].key, k)) return (int)i;
    return G_N_ELEMENTS(KIND) - 1;
}

typedef struct { App *a; GtkListStore *m; GtkWidget *tv, *dlg; } GearDlg;
typedef struct { GtkWidget *kind, *camera, *w[6], *l[6]; } GearForm;

static void gear_desc(const SasGear *g, char *o, size_t n)
{
    int f = KIND[kind_index(g->kind)].f;
    size_t k = 0;
    o[0] = 0;
#define ADD(...) do { if (k < n) k += (size_t)snprintf(o + k, n - k, __VA_ARGS__); } while (0)
    if (f == 3 && !isnan(g->aperture)) ADD("%g mm", g->aperture);
    if (f == 3 && !isnan(g->focal)) ADD(g->aperture > 0 ? " · f = %g mm (f/%.1f)" : "f = %g mm", g->focal, g->focal / g->aperture);
    if (f == 6 && !isnan(g->focal)) ADD("%g mm", g->focal);
    if (f == 6 && !isnan(g->afov)) ADD(" · %g°", g->afov);
    if (f == 8 && !isnan(g->factor)) ADD("%g×", g->factor);
    if (f == 21 && !isnan(g->magnification)) ADD("%g×%g", g->magnification, g->aperture);
    if (f == 21 && !isnan(g->afov)) ADD(" · %g°", g->afov);
    if (f == 32 && g->camera[0]) ADD("%s", obs_label(OS_TECHNIQUE, g->camera));
    if (f == 32 && !isnan(g->pixel)) ADD("%s%g µm", k ? " · " : "", g->pixel);
#undef ADD
}

static void gear_fill(GearDlg *d)
{
    const SasProfile *p = &d->a->st.profile;
    gtk_list_store_clear(d->m);
    for (guint k = 0; k < G_N_ELEMENTS(KIND); k++)
        for (int i = 0; i < p->ngear; i++) {
            if (kind_index(p->gear[i].kind) != (int)k) continue;
            char t[96];
            GtkTreeIter it;
            gear_desc(&p->gear[i], t, sizeof t);
            gtk_list_store_append(d->m, &it);
            gtk_list_store_set(d->m, &it, 0, _(KIND[k].name), 1, p->gear[i].name, 2, t, 3, i, -1);
        }
}

static void on_kind(GtkComboBox *c, GearForm *f)
{
    int m = KIND[gtk_combo_box_get_active(c)].f;
    for (int i = 0; i < 6; i++) {
        gtk_widget_set_sensitive(f->w[i], m >> i & 1);
        gtk_widget_set_sensitive(f->l[i], m >> i & 1);
    }
    gtk_widget_set_sensitive(f->camera, m == 32);
}

/* i < 0: uno nuevo, de ese tipo (y, si es una cámara, de esa clase). 1 si se guardó: su nombre queda en out. */
static int gear_one(App *a, GtkWidget *parent, int i, const char *kind, const char *camera, char *out, size_t n)
{
    SasGear g;
    int done = 0;
    memset(&g, 0, sizeof g);
    if (i >= 0) g = a->st.profile.gear[i];
    else {
        snprintf(g.kind, sizeof g.kind, "%s", kind);
        snprintf(g.camera, sizeof g.camera, "%s", camera);
        g.aperture = g.focal = g.afov = g.factor = g.magnification = g.pixel = NAN;
    }
    GtkWidget *dlg = gtk_dialog_new_with_buttons(i < 0 ? _("Agregar equipo") : _("Editar el equipo"), GTK_WINDOW(parent), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    GtkWidget *t = gtk_table_new(9, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(dlg)->vbox), t, TRUE, TRUE, 0);
    GearForm f;
    f.kind = ob_row(t, 0, _("Tipo:"), gtk_combo_box_new_text());
    for (guint k = 0; k < G_N_ELEMENTS(KIND); k++) gtk_combo_box_append_text(GTK_COMBO_BOX(f.kind), _(KIND[k].name));
    GtkWidget *name = ob_row(t, 1, _("Nombre:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(name), g.name);
    const char *lab[6] = { _("Abertura (mm):"), _("Distancia focal (mm):"), _("Campo (°):"), _("Factor (×):"), _("Aumento (×):"), _("Píxel (µm):") };
    double *v[6] = { &g.aperture, &g.focal, &g.afov, &g.factor, &g.magnification, &g.pixel };
    for (int k = 0; k < 6; k++) {
        f.l[k] = gtk_label_new(lab[k]);
        f.w[k] = gtk_entry_new();
        gtk_entry_set_activates_default(GTK_ENTRY(f.w[k]), TRUE);
        gtk_misc_set_alignment(GTK_MISC(f.l[k]), 1, 0.5);
        gtk_table_attach(GTK_TABLE(t), f.l[k], 0, 1, k + 2, k + 3, GTK_FILL, GTK_FILL, 4, 2);
        gtk_table_attach(GTK_TABLE(t), f.w[k], 1, 2, k + 2, k + 3, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 2);
        set_num(f.w[k], "%g", *v[k]);
    }
    gtk_widget_set_tooltip_text(f.w[2], _("De un ocular, el campo aparente; de unos binoculares, el real"));
    ObsOpts cams = obs_opts(OS_TECHNIQUE);          /* la primera es «Visual»: no es una cámara */
    f.camera = ob_row(t, 8, _("Qué cámara es:"), gtk_combo_box_new_text());
    gtk_combo_box_append_text(GTK_COMBO_BOX(f.camera), "—");
    for (int k = 1; k < cams.n; k++) gtk_combo_box_append_text(GTK_COMBO_BOX(f.camera), _(cams.o[k].label));
    gtk_combo_box_set_active(GTK_COMBO_BOX(f.camera), 0);
    for (int k = 1; k < cams.n; k++) if (!strcmp(cams.o[k].code, g.camera)) gtk_combo_box_set_active(GTK_COMBO_BOX(f.camera), k);
    g_signal_connect(f.kind, "changed", G_CALLBACK(on_kind), &f);
    gtk_combo_box_set_active(GTK_COMBO_BOX(f.kind), kind_index(g.kind));
    gtk_widget_show_all(dlg);
    gtk_widget_grab_focus(name);
    while (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        int k = gtk_combo_box_get_active(GTK_COMBO_BOX(f.kind)), ok = 1;
        static const double HI[6] = { 40000, 200000, 180, 20, 200, 100 };
        for (int j = 0; j < 6; j++) {
            if (KIND[k].f >> j & 1) ok &= ob_read_num(f.w[j], 0.01, HI[j], v[j]);
            else *v[j] = NAN;
        }
        char *nm = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(name))));
        if (!ok || !*nm) {
            g_free(nm);
            ob_message(a, GTK_MESSAGE_WARNING, _("Hace falta un nombre, y los números tienen que ser positivos."));
            continue;
        }
        snprintf(g.name, sizeof g.name, "%s", nm);
        g_free(nm);
        /* un tipo de otra app («other» acá) no se pisa si no se cambió */
        if (i < 0 || kind_index(g.kind) != k) snprintf(g.kind, sizeof g.kind, "%s", KIND[k].key);
        int c = KIND[k].f == 32 ? gtk_combo_box_get_active(GTK_COMBO_BOX(f.camera)) : 0;
        if (KIND[k].f != 32 || c > 0) snprintf(g.camera, sizeof g.camera, "%s", c > 0 ? cams.o[c].code : "");
        settings_profile_begin(&a->st);
        sas_profile_set_gear(&a->st.profile, &g);
        done = saved(a, settings_profile_commit(&a->st));
        if (out) snprintf(out, n, "%s", g.name);
        break;
    }
    gtk_widget_destroy(dlg);
    return done;
}

int gear_new(App *a, GtkWidget *parent, const char *kind, const char *camera, char *name, size_t n) { return gear_one(a, parent, -1, kind, camera, name, n); }
static void gear_edit(GearDlg *d, int i) { gear_one(d->a, d->dlg, i, "telescope", "", NULL, 0); gear_fill(d); }

static int gear_selected(GearDlg *d)
{
    GtkTreeIter it;
    int i = -1;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(d->tv)), NULL, &it))
        gtk_tree_model_get(GTK_TREE_MODEL(d->m), &it, 3, &i, -1);
    return i;
}

static void on_gear_add(GtkButton *b, GearDlg *d) { gear_edit(d, -1); }
static void on_gear_edit(GtkButton *b, GearDlg *d) { int i = gear_selected(d); if (i >= 0) gear_edit(d, i); }
static void on_gear_row(GtkTreeView *v, GtkTreePath *p, GtkTreeViewColumn *c, GearDlg *d) { on_gear_edit(NULL, d); }

static void on_gear_remove(GtkButton *b, GearDlg *d)
{
    App *a = d->a;
    int i = gear_selected(d);
    if (i < 0) return;
    char id[48], *name = g_strdup(a->st.profile.gear[i].name);
    snprintf(id, sizeof id, "%s", a->st.profile.gear[i].id);
    if (ob_confirm(a, GTK_STOCK_REMOVE, _("¿Quitar «%s» del equipo? Lo comparten todas las apps de la suite."), name)) {
        settings_profile_begin(&a->st);
        SasProfile *p = &a->st.profile;
        for (int k = 0; k < p->ngear; k++)
            if (id[0] ? !strcmp(p->gear[k].id, id) : !strcmp(p->gear[k].name, name)) { sas_profile_remove_gear(p, k); break; }
        saved(a, settings_profile_commit(&a->st));
        gear_fill(d);
    }
    g_free(name);
}

void gear_dialog(App *a)
{
    GearDlg d = { a, NULL, NULL, NULL };
    settings_profile_begin(&a->st);
    d.dlg = gtk_dialog_new_with_buttons(_("Observador y equipo"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    GtkWidget *v = gtk_vbox_new(FALSE, 6), *t = gtk_table_new(1, 2, FALSE), *h = gtk_hbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(v), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d.dlg)->vbox), v, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(v), t, FALSE, FALSE, 0);
    GtkWidget *obs = ob_row(t, 0, _("Observador:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(obs), a->st.profile.observer);
    d.m = gtk_list_store_new(4, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    d.tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(d.m));
    const char *H[] = { _("Tipo"), _("Nombre"), _("Datos") };
    for (int i = 0; i < 3; i++) gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(d.tv), -1, H[i], gtk_cell_renderer_text_new(), "text", i, NULL);
    g_signal_connect(d.tv, "row-activated", G_CALLBACK(on_gear_row), &d);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_widget_set_size_request(sw, 520, 280);
    gtk_container_add(GTK_CONTAINER(sw), d.tv);
    gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    GtkWidget *b[3] = { gtk_button_new_from_stock(GTK_STOCK_ADD), gtk_button_new_from_stock(GTK_STOCK_EDIT), gtk_button_new_from_stock(GTK_STOCK_REMOVE) };
    GCallback cb[3] = { G_CALLBACK(on_gear_add), G_CALLBACK(on_gear_edit), G_CALLBACK(on_gear_remove) };
    for (int i = 0; i < 3; i++) { g_signal_connect(b[i], "clicked", cb[i], &d); gtk_box_pack_start(GTK_BOX(h), b[i], FALSE, FALSE, 0); }
    gtk_box_pack_start(GTK_BOX(v), h, FALSE, FALSE, 0);
    gear_fill(&d);
    gtk_widget_show_all(d.dlg);
    gtk_dialog_run(GTK_DIALOG(d.dlg));
    char *o = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(obs))));
    if (strcmp(o, a->st.profile.observer)) {
        settings_profile_begin(&a->st);
        snprintf(a->st.profile.observer, sizeof a->st.profile.observer, "%s", o);
        saved(a, settings_profile_commit(&a->st));
    }
    g_free(o);
    gtk_widget_destroy(d.dlg);
    app_profile_changed(a, a->cur);
}

/* ------------------------------------------------------------------ importar y exportar el perfil */
char *ob_choose_file(App *a, const char *title, int save, const char *name)
{
    GtkWidget *d = gtk_file_chooser_dialog_new(title, GTK_WINDOW(a->win), save ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
        GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, save ? GTK_STOCK_SAVE : GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    if (save) {
        gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), name);
    }
    char *p = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d)) : NULL;
    gtk_widget_destroy(d);
    return p;
}

void profile_export(App *a)
{
    char *p = ob_choose_file(a, _("Exportar el perfil"), 1, "sculptor_profile.json");
    if (!p) return;
    settings_profile_begin(&a->st);
    if (sas_profile_save(&a->st.profile, p, "observatorium")) app_status(a, _("Perfil exportado: %s"), p);
    else ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo escribir «%s»."), p);
    settings_profile_begin(&a->st);
    g_free(p);
}

void profile_import(App *a)
{
    char *p = ob_choose_file(a, _("Importar un perfil"), 0, NULL);
    if (!p) return;
    SasProfile in;
    if (!sas_profile_load(&in, p)) ob_message(a, GTK_MESSAGE_ERROR, _("«%s» no es un perfil de Sculptor Astro Soft."), p);
    else if (ob_confirm(a, _("Reemplazar"), _("Ese perfil tiene %d lugares y %d equipos (observador: %s).\n\n¿Reemplazar el tuyo, que tiene %d lugares y "
             "%d equipos? Lo comparten todas las apps de la suite. El actual queda guardado al lado, como profile.json.anterior."),
             in.nsites, in.ngear, in.observer[0] ? in.observer : "—", a->st.profile.nsites, a->st.profile.ngear)) {
        char *bak = g_strdup_printf("%s.anterior", sas_profile_path()), *old = NULL;
        gsize len;
        int ok = 1;
        if (g_file_get_contents(sas_profile_path(), &old, &len, NULL)) ok = g_file_set_contents(bak, old, (gssize)len, NULL);
        ok = ok && sas_profile_save(&in, sas_profile_path(), "observatorium");
        g_free(old);
        g_free(bak);
        saved(a, ok);
        app_profile_changed(a, -1);
        if (ok) app_status(a, _("Perfil importado: %d lugares y %d equipos"), a->st.profile.nsites, a->st.profile.ngear);
    }
    sas_profile_free(&in);
    g_free(p);
}

/* ------------------------------------------------------------------ preferencias */
#define PRIVACY _("Se piden a sculptor-astro.net el último ciclo y, por cada lugar, el mosaico de 1° (unos 100 km) donde está. " \
                  "No van ni las coordenadas exactas ni ningún identificador.")

int ask_forecast_at_start(App *a)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                          _("¿Pedir el pronóstico de tus lugares?"));
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "%s\n\n%s", PRIVACY,
        _("Cada pronóstico queda guardado en esta computadora, para compararlo después con lo que midas."));
    GtkWidget *c = gtk_check_button_new_with_mnemonic(_("_Recordar la respuesta"));
    gtk_box_pack_end(GTK_BOX(GTK_DIALOG(d)->vbox), c, FALSE, FALSE, 0);
    gtk_widget_show(c);
    gtk_dialog_add_buttons(GTK_DIALOG(d), _("Ahora no"), GTK_RESPONSE_NO, _("Pedirlo"), GTK_RESPONSE_YES, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_YES);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    if ((r == GTK_RESPONSE_YES || r == GTK_RESPONSE_NO) && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(c))) {
        a->st.at_start = r == GTK_RESPONSE_YES ? AT_START_AUTO : AT_START_NEVER;
        settings_save(&a->st);
    }
    gtk_widget_destroy(d);
    return r == GTK_RESPONSE_YES;
}

void prefs_dialog(App *a)
{
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Preferencias"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    GtkWidget *t = gtk_table_new(7, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), t, TRUE, TRUE, 0);
    GtkWidget *up = ob_row(t, 0, _("El pronóstico, al abrir:"), gtk_combo_box_new_text());
    gtk_combo_box_append_text(GTK_COMBO_BOX(up), _("No pedirlo (solo con el botón)"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(up), _("Preguntar"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(up), _("Pedirlo sin preguntar"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(up), a->st.at_start);
    GtkWidget *pr = gtk_label_new(PRIVACY);
    gtk_label_set_line_wrap(GTK_LABEL(pr), TRUE);
    gtk_misc_set_alignment(GTK_MISC(pr), 0, 0);
    ob_row(t, 1, "", pr);
    GtkWidget *ck = ob_row(t, 2, "", gtk_check_button_new_with_label(_("Comprobar el reloj de la PC al abrir")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ck), a->st.clock_at_start);
    GtkWidget *cp = gtk_label_new(_("Se le pregunta la hora a servidores NTP públicos (Google, Cloudflare, pool.ntp.org, Microsoft), que ven la dirección de Internet de la PC, como con cualquier consulta."));
    gtk_label_set_line_wrap(GTK_LABEL(cp), TRUE);
    gtk_misc_set_alignment(GTK_MISC(cp), 0, 0);
    ob_row(t, 3, "", cp);
    GtkWidget *lang = ob_row(t, 4, _("Idioma:"), i18n_combo_new());
    GtkWidget *th = ob_row(t, 5, "", gtk_check_button_new_with_label(_("Tema «Clásico Unix» (Motif / NeXT)")));
    GtkWidget *sp = ob_row(t, 6, "", gtk_check_button_new_with_label(_("Mostrar la presentación al iniciar")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(th), a->st.classic_theme);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(sp), a->st.splash);
    gtk_widget_show_all(d);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        a->st.at_start = gtk_combo_box_get_active(GTK_COMBO_BOX(up));
        a->st.clock_at_start = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ck));
        a->st.classic_theme = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(th));
        a->st.splash = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(sp));
        settings_save(&a->st);
        app_apply_theme(a);
        if (i18n_combo_apply(lang)) i18n_restart_notice(GTK_WINDOW(d));
    }
    gtk_widget_destroy(d);
}

void keys_dialog(App *a)
{
    static const char *const K[][2] = {
        { "1  2  3  4", N_("Esta noche, pronóstico, mapa e historial") }, { "5  6", N_("Bitácora y listas") }, { "B", N_("Una bitácora nueva") },
        { "O  C  T  A", N_("En la bitácora: observación, condiciones, star test, nota") }, { "P", N_("El plan de esta noche") }, { "+", N_("Agregar a la noche: todas las opciones") }, { "R", N_("Pedir el pronóstico") }, { "N", N_("Un lugar nuevo") },
        { "E", N_("Editar el lugar") }, { "Q", N_("Observador y equipo") }, { "H", N_("Comprobar el reloj de la PC") }, { "V, F12", N_("Visión nocturna") },
        { "F11", N_("Pantalla completa") }, { "Ctrl+P", N_("Preferencias") }, { "Ctrl+Q", N_("Salir") }, { "F1", N_("Esta lista") } };
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Teclas"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    GtkWidget *t = gtk_table_new(G_N_ELEMENTS(K), 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 10);
    for (guint i = 0; i < G_N_ELEMENTS(K); i++) {
        GtkWidget *l = gtk_label_new(_(K[i][1]));
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
        ob_row(t, (int)i, K[i][0], l);
    }
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), t, TRUE, TRUE, 0);
    gtk_widget_show_all(d);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/* La guía de uso: docs/ayuda/<idioma>.txt, metida en el programa por tools/make_help.sh. */
#include "help_text.h"
void help_dialog(App *a) { help_show(GTK_WINDOW(a->win), HELP_DOCS); }

void about_dialog(App *a)
{
    const AboutText t = { "observatorium", "Observatorium", OB_VERSION, "The observer's hub: places, seeing forecast and the night ahead",
        _("Lugares de observación, pronóstico del seeing y del tiempo, brillo de cielo, bitácora y las apps de la suite, en un solo lugar.\n\n"
          "Pronóstico: seeing-model, la media de NOAA GFS (dominio público), ECMWF IFS y AIFS (CC BY 4.0), Météo-France ARPEGE "
          "(Licence Ouverte 2.0), Environment and Climate Change Canada (GDPS) y DWD ICON (CC BY 4.0), modificados; los métodos "
          "del seeing, en docs/METODOS.md de seeing-model. Brillo de cielo: NASA VIIRS Black Marble. Bortle: Martínez-Ledesma et al. 2019. "
          "El Sol y la Luna: Meeus, Astronomical Algorithms. Mapa: Natural Earth.") };
    about_show(GTK_WINDOW(a->win), &t, NULL, NULL, NULL);
}
