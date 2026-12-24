/* Observatorium — lo que se agrega a una bitácora: observaciones, condiciones, star test, equipo, notas, fotos y
 * resultados de otras apps. Los datos van en las mismas claves que Observing Log (core/obs.h); lo que Android no conoce
 * (seeing en ″, Strehl) queda además escrito en el texto, para que también se lea allá.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/json.h"
#include "../core/obs.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

/* ------------------------------------------------------------------ un formulario sobre una entrada */
enum { F_ONE, F_MANY, F_NUM, F_LINE, F_NOTES, F_NAME, F_SCOPE, F_GEARS, F_DIR };
#define MAXF 48

typedef struct {
    const char *key, *label;
    int         kind, spec;             /* spec: depende del tipo de objeto, se rehace con él */
    ObsOpts     o;
    double      lo, hi;
    GtkWidget  *w[24], *row;            /* row: lo que ocupa el renglón, para mostrarlo u ocultarlo */
} Field;

typedef struct {
    App        *a;
    LogEntry    e;                      /* la copia que se edita */
    int         is_new, sealed, nf, in_spec;
    Field       f[MAXF];
    GtkWidget  *dlg, *table, *time, *spec_box, *spec, *cat, *obj, *mag, *tech, *no_camera, *shot, *chip;
    GtkSizeGroup *labels;                /* las dos tablas, con los rótulos del mismo ancho */
    int         with_eye;               /* se miró por el ocular: hay aumento, no escala de placa */
    int         gear_new;               /* se agregó algo al perfil */
    int         row, chosen, guessing;  /* chosen: el tipo de objeto lo eligió el usuario */
    SasSite     place;
    char        time_text[24];          /* como se mostró: si no se toca, la hora queda exacta */
    char        sig[120];
} Form;

static double now_ms(void) { return sntp_now() * 1000; }

static void time_text(const Form *f, long long ms, char *out, size_t n)
{
    double jd = log_jd(ms);
    sas_fmt_iso(jd + site_offset(&f->place, jd) / 24, out, (int)n, ' ');
}

/* La hora que se propone: ahora, si la sesión está en curso; si se la está pasando en limpio, la última anotada. */
static long long default_time(const LogSession *s)
{
    long long now = (long long)now_ms(), last = s->started;
    if (s->finished) return now;
    for (int i = 0; i < s->ne; i++) if (s->e[i].time > last) last = s->e[i].time;
    return now >= s->started && now - last < 14 * 3600000LL ? now : last;
}

static GtkWidget *add_row(Form *f, const char *label, GtkWidget *w)
{
    ob_row(f->in_spec ? f->spec : f->table, f->row++, label, w);
    gtk_size_group_add_widget(f->labels, g_object_get_data(G_OBJECT(w), "label"));
    return w;
}

static Field *add_field(Form *f, int kind, const char *label, const char *key)
{
    g_assert(f->nf < MAXF);
    Field *x = &f->f[f->nf++];
    memset(x, 0, sizeof *x);
    x->kind = kind;
    x->label = label;
    x->key = key;
    x->spec = f->in_spec;
    return x;
}

/* El rótulo de un renglón. */
static GtkWidget *row_label(GtkWidget *w) { return g_object_get_data(G_OBJECT(w), "label"); }

static void f_one(Form *f, const char *label, const char *key, ObsOpts o)
{
    Field *x = add_field(f, F_ONE, label, key);
    x->o = o;
    x->row = x->w[0] = add_row(f, label, gtk_combo_box_new_text());
    gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), "—");
    int k = 0;
    for (int i = 0; i < o.n; i++) {
        gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), _(o.o[i].label));
        if (!strcmp(o.o[i].code, log_get(&f->e, key))) k = i + 1;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(x->w[0]), k);
}

static void f_many(Form *f, const char *label, const char *key, ObsOpts o)
{
    Field *x = add_field(f, F_MANY, label, key);
    GtkWidget *h = gtk_hbox_new(FALSE, 8);
    x->o = o;
    for (int i = 0; i < o.n && i < 12; i++) {
        x->w[i] = gtk_check_button_new_with_label(_(o.o[i].label));
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(x->w[i]), log_has(&f->e, key, o.o[i].code));
        gtk_box_pack_start(GTK_BOX(h), x->w[i], FALSE, FALSE, 0);
    }
    x->row = add_row(f, label, h);
}

static GtkWidget *f_num(Form *f, const char *label, const char *key, double lo, double hi)
{
    Field *x = add_field(f, F_NUM, label, key);
    x->lo = lo;
    x->hi = hi;
    x->row = x->w[0] = add_row(f, label, gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(x->w[0]), log_get(&f->e, key));
    return x->w[0];
}

/* Un número corto, varios en el mismo renglón. */
static GtkWidget *f_small(Form *f, GtkWidget *box, const char *label, const char *key, double lo, double hi, int chars)
{
    Field *x = add_field(f, F_NUM, label, key);
    GtkWidget *l = gtk_label_new(label);
    x->lo = lo;
    x->hi = hi;
    x->row = x->w[0] = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(x->w[0]), chars);
    gtk_entry_set_activates_default(GTK_ENTRY(x->w[0]), TRUE);
    gtk_entry_set_text(GTK_ENTRY(x->w[0]), log_get(&f->e, key));
    g_object_set_data(G_OBJECT(x->w[0]), "label", l);
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), x->w[0], FALSE, FALSE, 0);
    return x->w[0];
}

static GtkWidget *f_line(Form *f, const char *label, const char *key)
{
    Field *x = add_field(f, F_LINE, label, key);
    x->row = x->w[0] = add_row(f, label, gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(x->w[0]), log_get(&f->e, key));
    return x->w[0];
}

/* El texto libre, sin el renglón que escribió la app (text_auto). */
static const char *own_text(const LogEntry *e)
{
    const char *t = log_get(e, "text"), *au = log_get(e, "text_auto");
    size_t n = strlen(au);
    if (n && !strncmp(t, au, n)) { t += n; while (*t == '\n') t++; }
    return t;
}

static void f_notes(Form *f, const char *label, int height)
{
    Field *x = add_field(f, F_NOTES, label, "text");
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    x->w[0] = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(x->w[0]), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(x->w[0]), FALSE);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(x->w[0])), own_text(&f->e), -1);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), x->w[0]);
    gtk_widget_set_size_request(sw, 380, height);
    GtkWidget *l = gtk_label_new(label);
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0);
    gtk_table_attach(GTK_TABLE(f->table), l, 0, 1, f->row, f->row + 1, GTK_FILL, GTK_FILL, 4, 4);
    gtk_table_attach(GTK_TABLE(f->table), sw, 1, 2, f->row, f->row + 1, GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 4, 2);
    f->row++;
}

/* ------------------------------------------------------------------ el equipo, del perfil */
static const SasGear *gear(const App *a, const char *kind, const char *name)
{
    const SasProfile *p = &a->st.profile;
    for (int i = 0; i < p->ngear; i++) if (!strcmp(p->gear[i].kind, kind) && !strcmp(p->gear[i].name, name)) return &p->gear[i];
    return NULL;
}

/* El aumento (0 si falta algo) y el campo real (0 si no se sabe el del ocular). */
static double optics(const App *a, const LogEntry *e, double *tfov)
{
    const SasGear *t = gear(a, "telescope", log_get(e, "telescope")), *o = gear(a, "eyepiece", log_get(e, "eyepiece")), *b = gear(a, "barlow", log_get(e, "barlow"));
    *tfov = 0;
    if (!t || !o || !(t->focal > 0) || !(o->focal > 0)) return 0;
    double m = t->focal * (b && b->factor > 0 ? b->factor : 1) / o->focal;
    if (o->afov > 0) *tfov = o->afov / m;
    return m;
}

/* La escala de placa (″/píxel) y la relación focal con la Barlow; 0 si falta el píxel o la focal. */
static double plate(const App *a, const LogEntry *e, double *ratio)
{
    const SasGear *t = gear(a, "telescope", log_get(e, "telescope")), *c = gear(a, "camera", log_get(e, "camera")), *b = gear(a, "barlow", log_get(e, "barlow"));
    double bin = atof(log_get(e, "binning")), fl = t ? t->focal * (b && b->factor > 0 ? b->factor : 1) : 0;
    *ratio = t && t->aperture > 0 && fl > 0 ? fl / t->aperture : 0;
    if (!c || !(c->pixel > 0) || !(fl > 0)) return 0;
    return 206.264806 * c->pixel * (bin >= 1 ? bin : 1) / fl;
}

static void combo_text(GtkWidget *w, char *out, size_t n)
{
    char *t = gtk_combo_box_get_active(GTK_COMBO_BOX(w)) > 0 ? gtk_combo_box_get_active_text(GTK_COMBO_BOX(w)) : NULL;
    snprintf(out, n, "%s", t ? t : "");
    g_free(t);
}

static void collect_name(const Field *x, LogEntry *e)
{
    char t[120];
    combo_text(x->w[0], t, sizeof t);
    if (x->kind == F_NAME) { log_set(e, x->key, t); return; }
    /* el instrumento: un telescopio, unos binoculares o a ojo; en los dos últimos no hay ocular */
    ObsOpts o = obs_opts(OS_INSTRUMENT);
    const char *code = "";
    int last = gtk_combo_box_get_active(GTK_COMBO_BOX(x->w[0])) - GPOINTER_TO_INT(g_object_get_data(G_OBJECT(x->w[0]), "plain"));
    if (last >= 0 && last < o.n) code = o.o[last].code;
    log_set(e, "instrument", code);
    log_set(e, "telescope", *code ? "" : t);
}

static void on_gear(GtkWidget *w, Form *f)
{
    LogEntry e;
    double tf;
    int scope = 1;
    log_entry_copy(&e, &f->e);
    for (int i = 0; i < f->nf; i++) {
        if (f->f[i].kind == F_NAME || f->f[i].kind == F_SCOPE) collect_name(&f->f[i], &e);
        if (!strcmp(f->f[i].key, "binning")) log_set(&e, "binning", gtk_entry_get_text(GTK_ENTRY(f->f[i].w[0])));
    }
    for (int i = 0; i < f->nf; i++) if (f->f[i].kind == F_SCOPE) scope = *log_get(&e, "telescope") != 0;
    for (int i = 0; i < f->nf; i++)
        if (f->f[i].kind == F_NAME && (!strcmp(f->f[i].key, "eyepiece") || !strcmp(f->f[i].key, "barlow"))) gtk_widget_set_sensitive(f->f[i].row, scope);
    if (f->mag) {
        double m = scope ? optics(f->a, &e, &tf) : 0, fr = 0, pl = 0;
        if (f->tech && !f->with_eye) { m = 0; pl = scope ? plate(f->a, &e, &fr) : 0; }
        const SasGear *t = gear(f->a, "telescope", log_get(&e, "telescope"));
        GString *g = g_string_new(NULL);
        if (m > 0) g_string_append_printf(g, "%.0f×", m);
        if (m > 0 && tf > 0) g_string_append_printf(g, _(" · campo %.2f°"), tf);
        if (m > 0 && t && t->aperture > 0 && m > 2 * t->aperture) g_string_append_printf(g, _(" · más que el aumento útil (%.0f×)"), 2 * t->aperture);
        if (fr > 0) g_string_append_printf(g, "f/%.1f", fr);
        if (pl > 0) g_string_append_printf(g, _(" · %.2f″ por píxel"), pl);
        gtk_label_set_text(GTK_LABEL(f->mag), g->str);
        g_string_free(g, TRUE);
    }
    log_entry_free(&e);
}

static void show_row(GtkWidget *w, int on)
{
    GtkWidget *l = g_object_get_data(G_OBJECT(w), "label");
    gtk_widget_set_no_show_all(w, !on);         /* para que el show_all del diálogo no lo muestre igual */
    gtk_widget_set_no_show_all(l, !on);
    gtk_widget_set_visible(w, on);
    gtk_widget_set_visible(l, on);
}

/* Con qué se observó: "visual", "planetary", "ccd" o "photo". */
static const char *tech_code(const Form *f)
{
    int k = f->tech ? gtk_combo_box_get_active(GTK_COMBO_BOX(f->tech)) : 0;
    return obs_opts(OS_TECHNIQUE).o[MAX(k, 0)].code;
}

static void cameras_fill(Form *f);
static void gears_add(Field *x, const char *name, int on);

/* «+»: lo que falta se carga en el perfil sin salir de acá, y queda elegido. */
static void on_plus(GtkWidget *w, Form *f)
{
    const char *kind = g_object_get_data(G_OBJECT(w), "kind"), *key = g_object_get_data(G_OBJECT(w), "key");
    char name[120];
    Field *x = NULL;
    for (int i = 0; i < f->nf; i++) if (!strcmp(f->f[i].key, key)) x = &f->f[i];
    if (!x || !gear_new(f->a, f->dlg, kind, !strcmp(kind, "camera") && f->tech ? tech_code(f) : "", name, sizeof name)) return;
    f->gear_new = 1;
    const SasGear *g = gear(f->a, kind, name);
    if (!g) return;                             /* en el diálogo le puso otro tipo */
    if (x->kind == F_GEARS) {
        gears_add(x, name, 1);
        return;
    }
    if (!strcmp(kind, "camera")) { log_set(&f->e, "camera", name); cameras_fill(f); return; }
    int at = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(x->w[0]), "plain"));
    if (x->kind == F_SCOPE) {                   /* antes de «a ojo» y los binoculares */
        gtk_combo_box_insert_text(GTK_COMBO_BOX(x->w[0]), at, name);
        g_object_set_data(G_OBJECT(x->w[0]), "plain", GINT_TO_POINTER(at + 1));
    } else {
        at = gtk_tree_model_iter_n_children(gtk_combo_box_get_model(GTK_COMBO_BOX(x->w[0])), NULL);
        gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), name);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(x->w[0]), at);
}

static GtkWidget *plus_button(Form *f, const char *kind, const char *key)
{
    GtkWidget *b = gtk_button_new_with_label("+");
    gtk_widget_set_tooltip_text(b, _("Agregar uno a tu perfil"));
    gtk_button_set_focus_on_click(GTK_BUTTON(b), FALSE);
    g_object_set_data(G_OBJECT(b), "kind", (gpointer)kind);
    g_object_set_data(G_OBJECT(b), "key", (gpointer)key);
    g_signal_connect(b, "clicked", G_CALLBACK(on_plus), f);
    return b;
}

static void f_name(Form *f, int kind, const char *label, const char *key, const char *gk)
{
    const SasProfile *p = &f->a->st.profile;
    const char *v = log_get(&f->e, key);
    int n = 1, k = 0;
    Field *x = add_field(f, kind, label, key);
    GtkWidget *h = gtk_hbox_new(FALSE, 4);
    x->w[0] = gtk_combo_box_new_text();
    gtk_box_pack_start(GTK_BOX(h), x->w[0], TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(h), plus_button(f, gk, key), FALSE, FALSE, 0);
    x->row = add_row(f, label, h);
    gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), "—");
    for (int i = 0; i < p->ngear; i++) {
        if (strcmp(p->gear[i].kind, gk)) continue;
        gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), p->gear[i].name);
        if (!strcmp(p->gear[i].name, v)) k = n;
        n++;
    }
    if (*v && !k) { gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), v); k = n++; }     /* uno que ya no está en el perfil */
    if (kind == F_SCOPE) {
        ObsOpts o = obs_opts(OS_INSTRUMENT);
        g_object_set_data(G_OBJECT(x->w[0]), "plain", GINT_TO_POINTER(n));
        for (int i = 0; i < o.n; i++) {
            gtk_combo_box_append_text(GTK_COMBO_BOX(x->w[0]), _(o.o[i].label));
            if (!strcmp(o.o[i].code, log_get(&f->e, "instrument"))) k = n + i;
        }
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(x->w[0]), k);
    g_signal_connect(x->w[0], "changed", G_CALLBACK(on_gear), f);
}

/* 1 si es uno de los renglones de una lista separada por \n. */
static int in_lines(const char *l, const char *name)
{
    size_t n = strlen(name);
    while (*l) {
        size_t z = strcspn(l, "\n");
        if (z == n && !strncmp(l, name, n)) return 1;
        l += z + (l[z] == '\n');
    }
    return 0;
}

/* Varios a la vez, de a cuatro por renglón: los filtros de una serie LRGB. */
static void gears_add(Field *x, const char *name, int on)
{
    int n = 0;
    while (n < 24 && x->w[n]) n++;
    if (n == 24) return;
    GtkWidget *t = g_object_get_data(G_OBJECT(x->row), "table");
    x->w[n] = gtk_check_button_new_with_label(name);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(x->w[n]), on);
    gtk_table_attach(GTK_TABLE(t), x->w[n], n % 4, n % 4 + 1, n / 4, n / 4 + 1, GTK_FILL, GTK_FILL, 2, 0);
    gtk_widget_show(x->w[n]);
}

static void f_gears(Form *f, const char *label, const char *key, const char *gk)
{
    const SasProfile *p = &f->a->st.profile;
    Field *x = add_field(f, F_GEARS, label, key);
    GtkWidget *h = gtk_hbox_new(FALSE, 4), *t = gtk_table_new(1, 4, FALSE), *al = gtk_alignment_new(1, 0, 0, 0);
    gtk_box_pack_start(GTK_BOX(h), t, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(al), plus_button(f, gk, key));
    gtk_box_pack_end(GTK_BOX(h), al, FALSE, FALSE, 0);
    x->row = add_row(f, label, h);
    g_object_set_data(G_OBJECT(h), "table", t);
    for (int i = 0; i < p->ngear; i++) if (!strcmp(p->gear[i].kind, gk)) gears_add(x, p->gear[i].name, in_lines(log_get(&f->e, key), p->gear[i].name));
    char **v = g_strsplit(log_get(&f->e, key), "\n", -1);
    for (int i = 0; v[i]; i++) if (*v[i] && !gear(f->a, gk, v[i])) gears_add(x, v[i], 1);
    g_strfreev(v);
}

static void on_folder(GtkWidget *b, Form *f)
{
    GtkWidget *e = g_object_get_data(G_OBJECT(b), "entry");
    GtkWidget *d = gtk_file_chooser_dialog_new(_("La carpeta donde están las imágenes"), GTK_WINDOW(f->dlg), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    const char *now = gtk_entry_get_text(GTK_ENTRY(e));
    if (g_file_test(now, G_FILE_TEST_IS_DIR)) gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(d), now);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        char *p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d)), *u = p ? g_filename_to_utf8(p, -1, NULL, NULL, NULL) : NULL;
        if (u) gtk_entry_set_text(GTK_ENTRY(e), u);
        g_free(u);
        g_free(p);
    }
    gtk_widget_destroy(d);
}

static void f_folder(Form *f, const char *label, const char *key)
{
    Field *x = add_field(f, F_DIR, label, key);
    GtkWidget *h = gtk_hbox_new(FALSE, 4), *b = gtk_button_new_with_label(_("Buscar…"));
    x->w[0] = gtk_entry_new();
    gtk_entry_set_activates_default(GTK_ENTRY(x->w[0]), TRUE);
    gtk_entry_set_text(GTK_ENTRY(x->w[0]), log_get(&f->e, key));
    gtk_widget_set_tooltip_text(x->w[0], _("Solo se anota dónde están: las imágenes no se copian ni se tocan"));
    g_object_set_data(G_OBJECT(b), "entry", x->w[0]);
    g_signal_connect(b, "clicked", G_CALLBACK(on_folder), f);
    gtk_box_pack_start(GTK_BOX(h), x->w[0], TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(h), b, FALSE, FALSE, 0);
    x->row = add_row(f, label, h);
}

/* Las cámaras del perfil que son de la clase elegida, y las que no dicen de qué clase son. */
static void cameras_fill(Form *f)
{
    const SasProfile *p = &f->a->st.profile;
    const char *te = tech_code(f), *v = log_get(&f->e, "camera");
    Field *x = NULL;
    for (int i = 0; i < f->nf; i++) if (!strcmp(f->f[i].key, "camera")) x = &f->f[i];
    if (!x) return;
    GtkComboBox *c = GTK_COMBO_BOX(x->w[0]);
    int n = 1, k = 0, only = 0, own = 0;
    g_signal_handlers_block_by_func(c, on_gear, f);
    gtk_list_store_clear(GTK_LIST_STORE(gtk_combo_box_get_model(c)));
    gtk_combo_box_append_text(c, "—");
    for (int i = 0; i < p->ngear; i++) {
        const SasGear *g = &p->gear[i];
        if (strcmp(g->kind, "camera") || (g->camera[0] && strcmp(g->camera, te))) continue;
        gtk_combo_box_append_text(c, g->name);
        if (!strcmp(g->name, v)) k = n;
        if (g->camera[0]) { own++; only = n; }
        n++;
    }
    if (*v && !k && !gear(f->a, "camera", v)) { gtk_combo_box_append_text(c, v); k = n++; }
    gtk_combo_box_set_active(c, k ? k : own == 1 ? only : 0);       /* si hay una sola de esa clase, es esa */
    g_signal_handlers_unblock_by_func(c, on_gear, f);
    const char *l = !strcmp(te, "ccd") ? _("Cámara CCD:") : !strcmp(te, "planetary") ? _("Cámara planetaria:") : _("Cámara de fotos:");
    gtk_label_set_text(GTK_LABEL(row_label(x->row)), l);
    show_row(f->no_camera, n == 1 && strcmp(te, "visual"));
    gtk_label_set_text(GTK_LABEL(f->no_camera), !strcmp(te, "ccd") ? _("No hay ninguna cámara CCD en tu perfil: ingresala con el «+».") :
                       !strcmp(te, "planetary") ? _("No hay ninguna cámara planetaria en tu perfil: ingresala con el «+».") :
                       _("No hay ninguna cámara de fotos en tu perfil: ingresala con el «+»."));
    on_gear(NULL, f);
}

/* En una sesión con varios instrumentos, de cuál es una nota. */
static void f_whose(Form *f)
{
    const char *sc[16];
    if (!*log_get(&f->e, "instrumentos") && (log_scopes(log_current(f->a), sc, 16) > 1 || *log_get(&f->e, "telescope"))) f_name(f, F_NAME, _("Instrumento:"), "telescope", "telescope");
}

static void f_setup(Form *f, int eye)
{
    f_name(f, eye ? F_SCOPE : F_NAME, _("Instrumento:"), "telescope", "telescope");
    f_name(f, F_NAME, _("Ocular:"), "eyepiece", "eyepiece");
    f_name(f, F_NAME, _("Barlow:"), "barlow", "barlow");
    f_name(f, F_NAME, _("Filtro:"), "filter", "filter");
    f->mag = add_row(f, "", gtk_label_new(""));
    gtk_misc_set_alignment(GTK_MISC(f->mag), 0, 0.5);
    on_gear(NULL, f);
}

static void save_optics(const App *a, LogEntry *e, int field)
{
    double tf, m;
    if (!*log_get(e, "telescope")) { log_set(e, "eyepiece", ""); log_set(e, "barlow", ""); }
    m = optics(a, e, &tf);
    log_set(e, "mag", "");
    log_set(e, "tfov", "");
    if (m > 0) log_setf(e, "mag", "%.0f", m);
    if (field && tf > 0) log_setf(e, "tfov", "%.2f", tf);
}

/* ------------------------------------------------------------------ juntar */
/* Lo que hay en los campos, a la entrada. strict 0: sin protestar por un número a medio escribir. */
static int collect(Form *f, int strict)
{
    for (int i = 0; i < f->nf; i++) {
        Field *x = &f->f[i];
        if (x->kind == F_ONE) {
            int k = gtk_combo_box_get_active(GTK_COMBO_BOX(x->w[0]));
            log_set(&f->e, x->key, k > 0 ? x->o.o[k - 1].code : "");
        } else if (x->kind == F_MANY) {
            GString *g = g_string_new(NULL);
            for (int k = 0; k < x->o.n && k < 12; k++)
                if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(x->w[k]))) g_string_append_printf(g, "%s%s", g->len ? " " : "", x->o.o[k].code);
            log_set(&f->e, x->key, g->str);
            g_string_free(g, TRUE);
        } else if (x->kind == F_NUM) {
            double v;
            if (!ob_read_num(x->w[0], x->lo, x->hi, &v)) {
                if (!strict) continue;
                char *l = g_strdup(x->label), *c = strrchr(l, ':');
                if (c) *c = 0;
                ob_message(f->a, GTK_MESSAGE_WARNING, _("Revisá «%s»: tiene que ser un número entre %g y %g."), l, x->lo, x->hi);
                g_free(l);
                gtk_widget_grab_focus(x->w[0]);
                return 0;
            }
            if (isnan(v)) log_set(&f->e, x->key, "");
            else log_setf(&f->e, x->key, "%.6g", v);
        } else if (x->kind == F_GEARS) {
            GString *g = g_string_new(NULL);
            for (int k = 0; k < 24 && x->w[k]; k++)
                if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(x->w[k]))) g_string_append_printf(g, "%s%s", g->len ? "\n" : "", gtk_button_get_label(GTK_BUTTON(x->w[k])));
            log_set(&f->e, x->key, g->str);
            g_string_free(g, TRUE);
        } else if (x->kind == F_LINE || x->kind == F_DIR) {
            char *t = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(x->w[0]))));
            log_set(&f->e, x->key, t);
            g_free(t);
        } else if (x->kind == F_NOTES) {
            GtkTextIter p, q;
            GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(x->w[0]));
            gtk_text_buffer_get_bounds(b, &p, &q);
            char *t = g_strstrip(gtk_text_buffer_get_text(b, &p, &q, FALSE));
            log_set(&f->e, "text_auto", "");
            log_set(&f->e, "text", t);
            g_free(t);
        } else collect_name(x, &f->e);
    }
    return 1;
}

/* Un renglón con lo que Android no sabe mostrar, delante de las notas. */
static void auto_text(LogEntry *e, const char *line)
{
    char *own = g_strdup(log_get(e, "text"));
    log_set(e, "text_auto", line);
    if (*line) {
        char *t = *own ? g_strdup_printf("%s\n%s", line, own) : g_strdup(line);
        log_set(e, "text", t);
        g_free(t);
    }
    g_free(own);
}

/* ------------------------------------------------------------------ abrir y cerrar */
static int form_open(Form *f, App *a, const LogEntry *e, const char *type, const char *title)
{
    LogSession *s = log_current(a);
    if (!s) return 0;
    memset(f, 0, sizeof *f);
    f->a = a;
    f->is_new = !e;
    f->sealed = s->finished != 0;
    log_place(a, s, &f->place);
    if (e) log_entry_copy(&f->e, e);
    else {
        log_entry_init(&f->e, type, default_time(s));
        /* en la pestaña de un instrumento, lo nuevo es suyo; las condiciones del cielo son de todos */
        if (strcmp(type, "cond")) log_scope_set(&f->e, a->scope);
    }
    f->dlg = gtk_dialog_new_with_buttons(title, GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                         f->is_new ? GTK_STOCK_ADD : GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(f->dlg), GTK_RESPONSE_OK);
    f->labels = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
    f->table = gtk_table_new(4, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(f->table), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(f->dlg)->vbox), f->table, TRUE, TRUE, 0);
    time_text(f, f->e.time, f->time_text, sizeof f->time_text);
    if (f->sealed) {
        GtkWidget *l = add_row(f, "", gtk_label_new(_("La bitácora está sellada: esto se agrega como adenda, con la fecha de hoy.")));
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
    } else {
        f->time = add_row(f, _("Hora local:"), gtk_entry_new());
        gtk_entry_set_text(GTK_ENTRY(f->time), f->time_text);
        gtk_widget_set_tooltip_text(f->time, _("AAAA-MM-DD HH:MM, en la hora del lugar de la sesión"));
    }
    return 1;
}

static int read_time(Form *f)
{
    if (!f->time) return 1;
    char *t = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(f->time))));
    double lj;
    int same = !strcmp(t, f->time_text), ok = same || sas_parse_iso(t, &lj);
    g_free(t);
    if (same) return 1;
    const LogSession *s = log_current(f->a);
    if (ok) {
        double jd = lj - site_offset(&f->place, lj) / 24;
        long long ms = log_ms(lj - site_offset(&f->place, jd) / 24);
        ok = ms >= s->started - 12 * 3600000LL && ms <= s->started + 48 * 3600000LL && ms <= (long long)now_ms() + 300000;
        if (ok) f->e.time = ms;
    }
    if (!ok) ob_message(f->a, GTK_MESSAGE_WARNING, _("Revisá la hora: se escribe 2026-12-24 21:35, tiene que ser de esta sesión y no puede ser futura."));
    return ok;
}

/* El desvío que tenía el reloj de la PC a esa hora, si se comprobó: se guarda, no se aplica. */
static void put_clock(App *a, LogEntry *e)
{
    SntpSample c;
    double t = (double)e->time / 1000;
    int ok = (fabs(sntp_now() - t) < 120 && clock_current(a, &c)) || sntp_log_near(app_user_dir(), t, &c);
    log_set(e, "desvio_reloj_s", "");
    log_set(e, "desvio_reloj_error_s", "");
    if (!ok) return;
    log_setf(e, "desvio_reloj_s", "%.3f", c.offset);
    log_setf(e, "desvio_reloj_error_s", "%.3f", c.error);
}

/* 1 si hay que guardar: la hora y los números se entienden. */
static int form_run(Form *f)
{
    gtk_widget_show_all(f->dlg);
    while (gtk_dialog_run(GTK_DIALOG(f->dlg)) == GTK_RESPONSE_OK) if (read_time(f) && collect(f, 1)) return 1;
    return 0;
}

static void form_close(Form *f, int keep)
{
    App *a = f->a;
    gtk_widget_destroy(f->dlg);
    g_object_unref(f->labels);
    if (keep) {
        LogSession *s = log_current(a);
        put_clock(a, &f->e);
        if (f->is_new) log_add(s, &f->e);
        else log_replace(s, &f->e);
        /* si quedó en otro instrumento, se va a su pestaña para que se vea */
        if (a->scope[0] && strcmp(f->e.type, "cond")) g_strlcpy(a->scope, log_scope(&f->e), sizeof a->scope);
        log_commit(a);
    }
    log_entry_free(&f->e);
    if (f->gear_new) app_profile_changed(a, a->cur);
}

/* ------------------------------------------------------------------ una observación */
static const char *cat_code(const Form *f)
{
    int k = gtk_combo_box_get_active(GTK_COMBO_BOX(f->cat));
    return obs_opts(OS_CATEGORY).o[MAX(k, 0)].code;
}

static void spec_build(Form *f)
{
    const char *cat = cat_code(f), *obj = gtk_entry_get_text(GTK_ENTRY(f->obj)), *ty = lists_type(obj, cat);
    ObsOpts det = obs_details(cat, obj), sub = obs_subs(cat);
    char sig[120];
    snprintf(sig, sizeof sig, "%s %p %s", cat, (const void *)det.o, ty);
    if (!strcmp(sig, f->sig)) return;
    if (f->spec) {
        collect(f, 0);
        gtk_widget_destroy(f->spec);
        int k = 0;
        for (int i = 0; i < f->nf; i++) if (!f->f[i].spec) f->f[k++] = f->f[i];
        f->nf = k;
        if (strncmp(sig, f->sig, strcspn(f->sig, " ") + 1)) {        /* otro tipo de objeto: lo particular del anterior no sirve */
            static const char *const K[] = { "sub", "antoniadi", "method", "groups", "resolved", "colors", "est", "mode", "shower", "teff", "lm", "total", "from",
                "brightn", "fireballs", "zhr", "bright", "sat", "details" };
            for (guint i = 0; i < G_N_ELEMENTS(K); i++) log_set(&f->e, K[i], "");
        } else if (!*ty && f->sig[strlen(f->sig) - 1] != ' ') log_set(&f->e, "sub", "");      /* el tipo era el de otro objeto de las listas */
    }
    snprintf(f->sig, sizeof f->sig, "%s", sig);
    f->spec = gtk_table_new(1, 2, FALSE);
    int row = f->row, meteor = !strcmp(cat, "meteor");
    f->row = 0;
    f->in_spec = 1;
    if (*ty) {
        GString *g = g_string_new(NULL);
        char **t = g_strsplit(ty, " ", -1);
        for (int i = 0; t[i]; i++) g_string_append_printf(g, "%s%s", g->len ? " + " : "", obs_label(OS_SUB, t[i]));
        g_strfreev(t);
        GtkWidget *l = add_row(f, _("Tipo:"), gtk_label_new(g->str));
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
        g_string_free(g, TRUE);
        log_set(&f->e, "sub", ty);
    } else if (sub.n) f_one(f, _("Tipo:"), "sub", sub);
    if (!strcmp(cat, "planet")) f_one(f, _("Seeing (Antoniadi):"), "antoniadi", obs_opts(OS_ANTONIADI));
    if (!strcmp(cat, "sun")) { f_one(f, _("Método:"), "method", obs_opts(OS_METHOD)); f_num(f, _("Grupos de manchas:"), "groups", 0, 60); }
    if (!strcmp(cat, "double")) { f_one(f, _("Cómo se separó:"), "resolved", obs_opts(OS_SPLIT)); f_many(f, _("Colores:"), "colors", obs_opts(OS_COLORS)); }
    if (!strcmp(cat, "star")) f_one(f, _("Color:"), "colors", obs_opts(OS_COLORS));
    if (!strcmp(cat, "star") || !strcmp(cat, "comet")) f_num(f, _("Magnitud estimada:"), "est", -28, 25);
    if (!strcmp(cat, "cluster")) f_one(f, _("Resuelto en estrellas:"), "resolved", obs_opts(OS_YESNO));
    if (meteor) {
        static ObsOpt sh[16];
        const char *c[13];
        ObsOpts all = obs_opts(OS_SHOWER);
        int n = obs_showers(log_jd(f->e.time), c, 13), k = 0;
        for (int i = 0; i < n; i++) for (int j = 0; j < all.n; j++) if (!strcmp(all.o[j].code, c[i])) sh[k++] = all.o[j];
        for (int j = 0; j < all.n; j++) if (!strcmp(all.o[j].code, "spor") || (!strcmp(all.o[j].code, log_get(&f->e, "shower")) && !n)) sh[k++] = all.o[j];
        f_one(f, _("Qué anotás:"), "mode", obs_opts(OS_MODE));
        f_one(f, _("Lluvia:"), "shower", (ObsOpts){ sh, k });
        f_one(f, _("Un meteoro, su brillo:"), "bright", obs_opts(OS_BRIGHT));
        f_num(f, _("Un conteo, minutos mirando:"), "teff", 1, 720);
        f_num(f, _("Magnitud límite:"), "lm", 0, 8);
        f_num(f, _("Meteoros en total:"), "total", 0, 100000);
        f_num(f, _("De la lluvia:"), "from", 0, 100000);
        f_num(f, _("Brillantes:"), "brightn", 0, 100000);
        f_num(f, _("Bólidos:"), "fireballs", 0, 1000);
    }
    if (!strcmp(cat, "satellite")) { f_one(f, _("Satélite:"), "sat", obs_opts(OS_SATELLITE)); f_one(f, _("Brillo:"), "bright", obs_opts(OS_SATBRIGHT)); }
    if (det.n) f_many(f, _("Qué se vio:"), "details", det);
    f->in_spec = 0;
    f->row = row;
    gtk_box_pack_start(GTK_BOX(f->spec_box), f->spec, TRUE, TRUE, 0);
    gtk_widget_show_all(f->spec);
}

/* Qué renglones van: con cámara, los de la toma; a simple vista, los del ocular. Los meteoros y los satélites no llevan
 * ocular ni tiempo, y a ojo tampoco instrumento. */
static void rows_show(Form *f)
{
    static const struct { const char *key, *in; } R[] = { { "telescope", "ipcf" }, { "eyepiece", "if" }, { "barlow", "ipcf" }, { "filter", "i" }, { "quality", "iom" },
        { "minutes", "i" }, { "with", "iom" }, { "capture", "iom" }, { "camera", "pcf" }, { "filtros", "pcf" }, { "exposicion_ms", "p" }, { "exposicion_s", "cf" },
        { "tomas", "pcf" }, { "ganancia", "pc" }, { "iso", "f" }, { "binning", "pc" }, { "temp_sensor_c", "c" }, { "carpeta", "pcf" } };
    const char *cat = cat_code(f), *te = tech_code(f);
    int meteor = !strcmp(cat, "meteor"), sky = meteor || !strcmp(cat, "satellite");
    char m = !strcmp(te, "planetary") ? 'p' : !strcmp(te, "ccd") ? 'c' : !strcmp(te, "photo") ? 'f' : sky ? 'o' : 'i';
    f->with_eye = m == 'i';
    for (int i = 0; i < f->nf; i++) {
        const Field *x = &f->f[i];
        if (x->spec) continue;
        for (guint k = 0; k < G_N_ELEMENTS(R); k++) if (!strcmp(R[k].key, x->key)) show_row(x->row, strchr(R[k].in, m) != NULL && !(meteor && !strcmp(x->key, "quality")));
        if (!strcmp(x->key, "object")) show_row(x->row, !meteor);
    }
    show_row(f->mag, m != 'o');
    show_row(f->shot, m != 'o' && m != 'i');
    show_row(f->chip, m != 'o' && m != 'i');
    cameras_fill(f);
}

static void on_technique(GtkWidget *w, Form *f) { rows_show(f); }

static void on_category(GtkWidget *w, Form *f)
{
    rows_show(f);
    int sun = !strcmp(cat_code(f), "sun"), meteor = !strcmp(cat_code(f), "meteor");
    if (w && !f->guessing) f->chosen = 1;
    if (sun && !f->guessing) gtk_entry_set_text(GTK_ENTRY(f->obj), _("Sol"));
    else if (!f->guessing && !strcmp(gtk_entry_get_text(GTK_ENTRY(f->obj)), _("Sol"))) gtk_entry_set_text(GTK_ENTRY(f->obj), "");
    gtk_widget_set_sensitive(f->obj, (!sun || !f->chosen) && !meteor);
    spec_build(f);
}

/* Mientras no se haya elegido qué es, se deduce del nombre: «M 42» es una nebulosa y «Copérnico», la Luna. */
static void on_object(GtkWidget *w, Form *f)
{
    const char *g = f->chosen ? "" : obs_guess(gtk_entry_get_text(GTK_ENTRY(f->obj)));
    ObsOpts c = obs_opts(OS_CATEGORY);
    f->guessing = 1;
    for (int i = 0; *g && i < c.n; i++) if (!strcmp(c.o[i].code, g)) gtk_combo_box_set_active(GTK_COMBO_BOX(f->cat), i);
    f->guessing = 0;
    spec_build(f);
}

/* Lo que es de la toma con cámara, y lo que es de mirar por el ocular: se guarda solo lo que corresponde. */
static const char *const OF_CAMERA[] = { "camera", "filtros", "exposicion_ms", "exposicion_s", "tomas", "ganancia", "iso", "binning", "temp_sensor_c", "carpeta", "escala_arcsec_px" };

/* El renglón que se lee en cualquier lado: «Cámara planetaria · SV205 · 5 ms × 3000 · 0.25″ por píxel · Carpeta: …». */
static void camera_text(const App *a, LogEntry *e, const char *te)
{
    GString *g = g_string_new(obs_label(OS_TECHNIQUE, te));
    double ratio, pl = plate(a, e, &ratio);
#define P(key, ...) do { if (*log_get(e, key)) { g_string_append(g, " · "); g_string_append_printf(g, __VA_ARGS__); } } while (0)
    P("camera", "%s", log_get(e, "camera"));
    const char *ms = log_get(e, "exposicion_ms"), *sec = log_get(e, "exposicion_s"), *n = log_get(e, "tomas");
    if (*ms || *sec) g_string_append_printf(g, " · %s %s%s%s", *ms ? ms : sec, *ms ? "ms" : "s", *n ? " × " : "", n);
    else P("tomas", _("%s tomas"), n);
    P("ganancia", _("ganancia %s"), log_get(e, "ganancia"));
    P("iso", "ISO %s", log_get(e, "iso"));
    P("binning", "bin %s×%s", log_get(e, "binning"), log_get(e, "binning"));
    P("temp_sensor_c", _("sensor a %s °C"), log_get(e, "temp_sensor_c"));
    log_set(e, "escala_arcsec_px", "");
    if (pl > 0 && *log_get(e, "telescope")) {
        log_setf(e, "escala_arcsec_px", "%.3f", pl);
        g_string_append_printf(g, _(" · %.2f″ por píxel"), pl);
    }
    P("carpeta", _("Carpeta: %s"), log_get(e, "carpeta"));
#undef P
    auto_text(e, g->str);
    g_string_free(g, TRUE);
}

/* La última observación hecha así, en el instrumento de la pestaña. */
static const LogEntry *last_like(const App *a, const LogSession *s, const char *te)
{
    for (int i = s->ne - 1; i >= 0; i--) {
        const LogEntry *e = &s->e[i];
        const char *t = log_get(e, "tecnica");
        if (!strcmp(e->type, "obs") && !strcmp(*t ? t : "visual", te) && (!a->scope[0] || !strcmp(log_scope(e), a->scope))) return e;
    }
    return NULL;
}

static int observation(App *a, const LogEntry *e, const char *te, const NpObject *pl, const char *plan)
{
    Form f;
    if (!form_open(&f, a, e, "obs", e ? _("Corregir la observación") : _("Una observación"))) return 0;
    const LogSession *s = log_current(a);
    if (!e) {
        /* como la anterior: el mismo equipo y los mismos datos de la toma */
        int k = log_last_setup(s, a->scope[0] ? a->scope : NULL), cam = strcmp(te, "visual") != 0;
        const LogEntry *l = last_like(a, s, te);
        if (!l && k >= 0) l = &s->e[k];
        static const char *const K[] = { "telescope", "eyepiece", "barlow", "filter", "instrument" };
        for (int i = 0; l && i < 5; i++) log_set(&f.e, K[i], log_get(l, K[i]));
        for (guint i = 0; l && cam && i < G_N_ELEMENTS(OF_CAMERA); i++) log_set(&f.e, OF_CAMERA[i], log_get(l, OF_CAMERA[i]));
        if (!l && s->nscope == 1 && !a->scope[0]) log_set(&f.e, "telescope", s->scope[0]);
        log_set(&f.e, "with", "visual");
        log_set(&f.e, "tecnica", te);
        log_set(&f.e, "category", cam && strcmp(te, "planetary") ? "nebula" : "planet");
    }
    if (pl) {
        log_set(&f.e, "category", np_log_category(pl));
        log_set(&f.e, "object", pl->object[0] ? pl->object : pl->name);
        if (np_col(pl) == NP_EVENTS) log_set(&f.e, "text", pl->name);       /* qué fenómeno era */
        if (!*log_get(&f.e, "telescope") && !*log_get(&f.e, "instrument")) log_set(&f.e, "telescope", pl->scope);
    }
    f.chosen = e || pl;
    ObsOpts t = obs_opts(OS_TECHNIQUE), c = obs_opts(OS_CATEGORY);
    f.tech = add_row(&f, _("Cómo observaste:"), gtk_combo_box_new_text());
    for (int i = 0; i < t.n; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(f.tech), _(t.o[i].label));
    gtk_combo_box_set_active(GTK_COMBO_BOX(f.tech), 0);
    for (int i = 0; i < t.n; i++) if (!strcmp(t.o[i].code, log_get(&f.e, "tecnica"))) gtk_combo_box_set_active(GTK_COMBO_BOX(f.tech), i);
    int k = c.n - 1;
    f.cat = add_row(&f, _("Qué es:"), gtk_combo_box_new_text());
    for (int i = 0; i < c.n; i++) {
        gtk_combo_box_append_text(GTK_COMBO_BOX(f.cat), _(c.o[i].label));
        if (!strcmp(c.o[i].code, log_get(&f.e, "category"))) k = i;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(f.cat), k);
    f.obj = f_line(&f, _("Objeto:"), "object");
    gtk_widget_set_tooltip_text(f.obj, _("El nombre o el número de catálogo: Júpiter, NGC 4755, M 42, Alfa Centauri, Copérnico…"));
    f.spec_box = gtk_vbox_new(FALSE, 0);
    gtk_table_attach(GTK_TABLE(f.table), f.spec_box, 0, 2, f.row, f.row + 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 0, 0);
    f.row++;
    f_name(&f, F_SCOPE, _("Instrumento:"), "telescope", "telescope");
    f_name(&f, F_NAME, _("Cámara:"), "camera", "camera");
    f.no_camera = add_row(&f, "", gtk_label_new(""));
    gtk_misc_set_alignment(GTK_MISC(f.no_camera), 0, 0.5);
    f_name(&f, F_NAME, _("Ocular:"), "eyepiece", "eyepiece");
    f_name(&f, F_NAME, _("Barlow:"), "barlow", "barlow");
    f_name(&f, F_NAME, _("Filtro:"), "filter", "filter");
    f_gears(&f, _("Filtros:"), "filtros", "filter");
    f.mag = add_row(&f, "", gtk_label_new(""));
    gtk_misc_set_alignment(GTK_MISC(f.mag), 0, 0.5);
    GtkWidget *shot = f.shot = add_row(&f, _("La toma:"), gtk_hbox_new(FALSE, 4)), *chip = f.chip = add_row(&f, _("El sensor:"), gtk_hbox_new(FALSE, 4));
    f_small(&f, shot, _("exposición (ms):"), "exposicion_ms", 0.001, 3600000, 8);
    f_small(&f, shot, _("exposición (s):"), "exposicion_s", 0.00001, 86400, 8);
    f_small(&f, shot, _("tomas:"), "tomas", 1, 10000000, 8);
    f_small(&f, chip, _("ganancia:"), "ganancia", 0, 100000, 6);
    f_small(&f, chip, "ISO:", "iso", 1, 10000000, 6);
    g_signal_connect(f_small(&f, chip, "binning:", "binning", 1, 16, 3), "changed", G_CALLBACK(on_gear), &f);
    f_small(&f, chip, _("temperatura (°C):"), "temp_sensor_c", -150, 80, 5);
    f_folder(&f, _("Carpeta de las imágenes:"), "carpeta");
    f_one(&f, _("Cómo lo viste:"), "quality", obs_opts(OS_QUALITY));
    f_one(&f, _("Tiempo en el ocular:"), "minutes", obs_opts(OS_MINUTES));
    f_many(&f, _("Cómo la registraste:"), "with", obs_opts(OS_WITH));
    gtk_widget_set_tooltip_text(f_line(&f, _("Archivo de la captura:"), "capture"), _("Si sacaste fotos o video: cómo se llama el archivo"));
    f_notes(&f, _("Notas:"), 70);
    on_category(NULL, &f);
    g_signal_connect(f.tech, "changed", G_CALLBACK(on_technique), &f);
    g_signal_connect(f.cat, "changed", G_CALLBACK(on_category), &f);
    g_signal_connect(f.obj, "changed", G_CALLBACK(on_object), &f);
    gtk_widget_grab_focus(f.obj);
    int ok;
    while ((ok = form_run(&f))) {
        const char *cat = cat_code(&f);
        if (*log_get(&f.e, "object") || *log_get(&f.e, "text") || !strcmp(cat, "meteor") || !strcmp(cat, "satellite") || !strcmp(cat, "moon")) break;
        ob_message(a, GTK_MESSAGE_WARNING, _("Falta el objeto que observaste."));
    }
    if (ok) {
        const char *cat = cat_code(&f);
        LogEntry *x = &f.e;
        te = tech_code(&f);
        int cam = strcmp(te, "visual") != 0;
        log_set(x, "category", cat);
        log_set(x, "tecnica", te);
        if (pl && !strcmp(log_get(x, "object"), pl->object[0] ? pl->object : pl->name)) {      /* si se cambió el objeto, ya no es el del plan */
            log_set(x, "plan_objeto", pl->id);
            log_set(x, "plan", plan);
        }
        if (!cam && (!strcmp(cat, "meteor") || !strcmp(cat, "satellite"))) {     /* a ojo no llevan instrumento */
            static const char *const K[] = { "telescope", "eyepiece", "barlow", "filter", "instrument" };
            for (int i = 0; i < 5; i++) log_set(x, K[i], "");
            log_set(x, "minutes", "");
        }
        if (!strcmp(cat, "meteor")) { log_set(x, "object", ""); log_set(x, "quality", ""); }
        if (cam) {
            log_set(x, "minutes", "");
            log_set(x, "quality", "");
            log_set(x, "with", "photo");
            log_set(x, !strcmp(te, "planetary") ? "exposicion_s" : "exposicion_ms", "");
            if (!strcmp(te, "photo")) { log_set(x, "ganancia", ""); log_set(x, "binning", ""); }
            else { log_set(x, "iso", ""); log_set(x, "eyepiece", ""); }
            if (strcmp(te, "ccd")) log_set(x, "temp_sensor_c", "");
            char **fl = g_strsplit(log_get(x, "filtros"), "\n", -1), *one = g_strjoinv(", ", fl);
            log_set(x, "filter", one);          /* así lo lee Observing Log */
            g_free(one);
            g_strfreev(fl);
        } else for (guint i = 0; i < G_N_ELEMENTS(OF_CAMERA); i++) log_set(x, OF_CAMERA[i], "");
        save_optics(a, x, 0);
        if (cam) camera_text(a, x, te);
        log_set(x, "zhr", "");
        if (!strcmp(log_get(x, "mode"), "count") && *log_get(x, "teff") && *log_get(x, "lm")) {
            const char *n = *log_get(x, "from") ? log_get(x, "from") : log_get(x, "total");
            double teff = g_ascii_strtod(log_get(x, "teff"), NULL), z = NAN;
            if (*n) z = obs_zhr(log_get(x, "shower"), atoi(n), teff, g_ascii_strtod(log_get(x, "lm"), NULL), log_jd(x->time) - teff / 2880, s->lat, s->lon);
            if (!isnan(z)) log_setf(x, "zhr", "%.0f", z);
        }
    }
    form_close(&f, ok);
    return ok;
}

void log_observation_with(App *a, const char *technique) { observation(a, NULL, technique, NULL, NULL); }

/* Una nueva sigue como la última: si se estaba con la cámara, con la cámara. */
static int as_before(App *a, const LogEntry *e, const NpObject *pl, const char *plan)
{
    const LogSession *s = log_current(a);
    char te[12] = "visual";
    for (int i = s && !e ? s->ne - 1 : -1; i >= 0; i--)
        if (!strcmp(s->e[i].type, "obs") && (!a->scope[0] || !strcmp(log_scope(&s->e[i]), a->scope))) {
            if (*log_get(&s->e[i], "tecnica")) snprintf(te, sizeof te, "%s", log_get(&s->e[i], "tecnica"));
            break;
        }
    return observation(a, e, te, pl, plan);
}

void log_observation(App *a, const LogEntry *e) { as_before(a, e, NULL, NULL); }
int  log_observation_plan(App *a, const NpObject *o, const char *plan) { return as_before(a, NULL, o, plan); }

/* ------------------------------------------------------------------ los estudios de Telescopium */
typedef struct { char id[40], name[128], date[24], scope[96]; double strehl, rms, pv, lambda, seeing, start; int pickering, antoniadi; } Study;

/* Los de un tipo ("startest", "seeing") ya resueltos, del más nuevo al más viejo. Solo se leen. */
static Study *studies(const char *kind, int *n)
{
    char base[700];
    char *dir = g_build_filename(sas_user_data_dir(base, sizeof base), "telescopium", "estudios", NULL);
    GDir *d = g_dir_open(dir, 0, NULL);
    GList *l = NULL;
    const char *nm;
    while (d && (nm = g_dir_read_name(d))) if (g_str_has_suffix(nm, ".json")) l = g_list_insert_sorted(l, g_strdup(nm), (GCompareFunc)strcmp);
    if (d) g_dir_close(d);
    GArray *r = g_array_new(FALSE, TRUE, sizeof(Study));
    for (GList *k = g_list_last(l); k; k = k->prev) {                 /* el nombre empieza con la fecha */
        char *p = g_build_filename(dir, k->data, NULL);
        JVal *o = json_load(p), *res = json_get(json_get(o, kind), "result"), *st = json_get(res, "without_coma");
        if (res && !strcmp(json_str(json_get(o, "kind"), ""), kind)) {
            Study s;
            memset(&s, 0, sizeof s);
            snprintf(s.id, sizeof s.id, "%s", json_str(json_get(o, "id"), ""));
            snprintf(s.name, sizeof s.name, "%s", json_str(json_get(o, "name"), ""));
            snprintf(s.date, sizeof s.date, "%s", json_str(json_get(res, "date"), json_str(json_get(o, "created"), "")));
            snprintf(s.scope, sizeof s.scope, "%s", json_str(json_get(json_get(o, "instrument"), "name"), ""));
            s.strehl = json_num(json_get(st, "strehl"), NAN);
            s.rms = json_num(json_get(st, "rms_waves"), NAN);
            s.pv = json_num(json_get(st, "pv_waves"), NAN);
            s.lambda = json_num(json_get(o, "lambda_nm"), NAN);
            s.seeing = json_num(json_get(res, "seeing_500_zenith_arcsec"), NAN);
            s.start = json_num(json_get(res, "start_jd"), 0);
            s.pickering = (int)json_num(json_get(res, "pickering"), 0);
            s.antoniadi = (int)json_num(json_get(res, "antoniadi"), 0);
            if (!strcmp(kind, "seeing") ? s.seeing > 0 : s.strehl > 0) g_array_append_val(r, s);
        }
        json_free(o);
        g_free(p);
    }
    for (GList *k = l; k; k = k->next) g_free(k->data);
    g_list_free(l);
    g_free(dir);
    *n = (int)r->len;
    return (Study *)g_array_free(r, FALSE);
}

typedef struct { Form *f; Study *s; int n; GtkWidget *combo; int seeing; } Pick;

static void put_field(Form *f, const char *key, const char *fmt, double v)
{
    char b[40] = "";
    if (!isnan(v)) g_snprintf(b, sizeof b, fmt, v);
    for (int i = 0; i < f->nf; i++) {
        Field *x = &f->f[i];
        if (strcmp(x->key, key)) continue;
        if (x->kind == F_NUM) gtk_entry_set_text(GTK_ENTRY(x->w[0]), b);
        else if (x->kind == F_ONE) gtk_combo_box_set_active(GTK_COMBO_BOX(x->w[0]), v >= 1 && v <= x->o.n ? (int)v : 0);
    }
}

static void on_study(GtkComboBox *c, Pick *p)
{
    int k = gtk_combo_box_get_active(c) - 1;
    Form *f = p->f;
    if (k < 0) return;
    const Study *s = &p->s[k];
    if (p->seeing) {
        put_field(f, "seeing_arcsec", "%.2f", s->seeing);
        put_field(f, "seeing", "%.0f", s->pickering);
        put_field(f, "antoniadi", "%.0f", s->antoniadi);
        /* la hora del video, si es de esta sesión */
        const LogSession *q = log_current(f->a);
        long long ms = s->start > 2400000 ? log_ms(s->start) : 0;
        if (f->time && ms >= q->started - 3600000LL && ms <= q->started + 24 * 3600000LL) {
            char t[24];
            time_text(f, ms, t, sizeof t);
            gtk_entry_set_text(GTK_ENTRY(f->time), t);
        }
        return;
    }
    put_field(f, "strehl", "%.3f", s->strehl);
    put_field(f, "rms_waves", "%.3f", s->rms);
    put_field(f, "pv_waves", "%.3f", s->pv);
    put_field(f, "lambda_nm", "%.0f", s->lambda);
    /* el instrumento, si está en el perfil con ese nombre */
    const SasProfile *pr = &f->a->st.profile;
    for (int i = 0; i < f->nf; i++) {
        if (f->f[i].kind != F_NAME) continue;
        for (int j = 0, n = 1; j < pr->ngear; j++) {
            if (strcmp(pr->gear[j].kind, "telescope")) continue;
            if (!strcmp(pr->gear[j].name, s->scope)) gtk_combo_box_set_active(GTK_COMBO_BOX(f->f[i].w[0]), n);
            n++;
        }
    }
}

/* El renglón para traer uno; si no hay ninguno, no aparece. */
static void f_study(Form *f, Pick *p, const char *kind)
{
    p->f = f;
    p->seeing = !strcmp(kind, "seeing");
    p->s = studies(kind, &p->n);
    if (!p->n) return;
    p->combo = add_row(f, _("Traer de Telescopium:"), gtk_combo_box_new_text());
    gtk_combo_box_append_text(GTK_COMBO_BOX(p->combo), _("— (cargarlo a mano)"));
    for (int i = 0; i < p->n && i < 100; i++) {
        const Study *s = &p->s[i];
        char *t = p->seeing ? g_strdup_printf("%s · %s · %.2f″", s->date, s->name, s->seeing) : g_strdup_printf("%s · %s · Strehl %.2f", s->date, s->name, s->strehl);
        gtk_combo_box_append_text(GTK_COMBO_BOX(p->combo), t);
        g_free(t);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(p->combo), 0);
    g_signal_connect(p->combo, "changed", G_CALLBACK(on_study), p);
}

/* El estudio elegido, si después no se cambió el número que trajo; si no, NULL. */
static const Study *study_kept(const Pick *p, const char *key, double v)
{
    int k = p->combo ? gtk_combo_box_get_active(GTK_COMBO_BOX(p->combo)) - 1 : -1;
    return k >= 0 && *log_get(&p->f->e, key) && fabs(g_ascii_strtod(log_get(&p->f->e, key), NULL) - (v < 0 ? p->s[k].strehl : p->s[k].seeing)) < 0.006 ? &p->s[k] : NULL;
}

/* ------------------------------------------------------------------ las condiciones */
void log_conditions(App *a, const LogEntry *e)
{
    static const ObsOpt TEN[] = { { "1", "1" }, { "2", "2" }, { "3", "3" }, { "4", "4" }, { "5", "5" }, { "6", "6" }, { "7", "7" }, { "8", "8" }, { "9", "9" }, { "10", "10" } };
    Form f;
    Pick p = { NULL, NULL, 0, NULL, 0 };
    if (!form_open(&f, a, e, "cond", e ? _("Corregir las condiciones") : _("Las condiciones del cielo"))) return;
    f_study(&f, &p, "seeing");
    gtk_widget_set_tooltip_text(f_num(&f, _("Seeing medido (″):"), "seeing_arcsec", 0.1, 30), _("Medido con imágenes o video: Telescopium, Photometria, Seeing Analyzer…"));
    f_one(&f, _("Seeing (Pickering, 1 a 10):"), "seeing", (ObsOpts){ TEN, 10 });
    gtk_widget_set_tooltip_text(f.f[f.nf - 1].w[0], _("1–2: la estrella hierve, sin anillos\n3–4: disco y anillos apenas visibles\n5–6: disco visible, anillos cortados\n"
                                                     "7–8: disco nítido, anillos casi completos, en movimiento\n9–10: la figura de difracción, inmóvil"));
    f_one(&f, _("Seeing (Antoniadi):"), "antoniadi", obs_opts(OS_ANTONIADI));
    f_one(&f, _("Transparencia:"), "transparency", obs_opts(OS_TRANSPARENCY));
    f_num(&f, _("Magnitud límite a ojo:"), "nelm", 0.1, 9);
    f_num(&f, _("Magnitud límite en imágenes:"), "mag_limite_ccd", 1, 30);
    f_num(&f, _("SQM (mag/arcsec²):"), "sqm", 10, 23);
    f_num(&f, _("Temperatura (°C):"), "temp", -60, 60);
    f_num(&f, _("Humedad (%):"), "humidity", 0, 100);
    ObsOpts yn = obs_opts(OS_YESNO);
    static ObsOpt two[2];
    two[0] = yn.o[0];
    two[1] = yn.o[2];
    f_one(&f, _("¿Rocío en la óptica?"), "dew", (ObsOpts){ two, 2 });
    f_notes(&f, _("Notas:"), 70);
    int ok;
    while ((ok = form_run(&f))) {
        int any = 0;
        for (int i = 0; i < f.nf; i++) any |= *log_get(&f.e, f.f[i].key) != 0;
        if (any) break;
        ob_message(a, GTK_MESSAGE_WARNING, _("Anotá al menos una de las condiciones."));
    }
    if (ok) {
        LogEntry *x = &f.e;
        const Study *s = study_kept(&p, "seeing_arcsec", 1);
        GString *g = g_string_new(NULL);
        if (s) { log_set(x, "seeing_convencion", "cenit_500"); log_set(x, "seeing_metodo", "video"); log_set(x, "study", s->id); }
        else if (!e || !*log_get(x, "seeing_arcsec")) { log_set(x, "seeing_convencion", ""); log_set(x, "seeing_metodo", ""); log_set(x, "study", ""); }
        if (*log_get(x, "seeing_arcsec"))
            g_string_append_printf(g, !strcmp(log_get(x, "seeing_convencion"), "cenit_500") ? _("Seeing medido: %s″ (en el cenit, a 500 nm)") : _("Seeing medido: %s″"),
                                   log_get(x, "seeing_arcsec"));
        if (*log_get(x, "mag_limite_ccd")) g_string_append_printf(g, _("%sMagnitud límite en imágenes: %s"), g->len ? " · " : "", log_get(x, "mag_limite_ccd"));
        auto_text(x, g->str);
        g_string_free(g, TRUE);
    }
    g_free(p.s);
    form_close(&f, ok);
}

/* ------------------------------------------------------------------ un star test */
static const char *mime_of(const char *name)
{
    static const char *const M[][2] = { { ".jpg", "image/jpeg" }, { ".jpeg", "image/jpeg" }, { ".png", "image/png" }, { ".gif", "image/gif" }, { ".bmp", "image/bmp" },
        { ".webp", "image/webp" }, { ".tif", "image/tiff" }, { ".tiff", "image/tiff" }, { ".fits", "image/fits" }, { ".fit", "image/fits" }, { ".pdf", "application/pdf" },
        { ".txt", "text/plain" }, { ".csv", "text/csv" }, { ".json", "application/json" }, { ".m4a", "audio/mp4" }, { ".mp3", "audio/mpeg" }, { ".ogg", "audio/ogg" },
        { ".wav", "audio/x-wav" }, { ".mp4", "video/mp4" }, { ".avi", "video/x-msvideo" } };
    char *l = g_ascii_strdown(name, -1);
    const char *m = "application/octet-stream";
    for (guint i = 0; i < G_N_ELEMENTS(M); i++) if (g_str_has_suffix(l, M[i][0])) m = M[i][1];
    g_free(l);
    return m;
}

/* Copia el archivo a la sesión y lo anota en la entrada. */
static int attach(App *a, LogEntry *e, const char *path)
{
    char name[80];
    if (!log_attach(app_user_dir(), log_current(a), path, e->time, name, sizeof name)) {
        ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo copiar «%s» a la bitácora."), path);
        return 0;
    }
    free(e->file);
    e->file = strdup(name);
    if (strcmp(e->type, "photo")) {
        char *b = g_path_get_basename(path);
        log_set(e, "mime", mime_of(path));
        log_set(e, "name", b);
        g_free(b);
    }
    return 1;
}

void log_startest(App *a, const LogEntry *e)
{
    Form f;
    Pick p = { NULL, NULL, 0, NULL, 0 };
    if (!form_open(&f, a, e, "res", e ? _("Corregir el star test") : _("Un star test"))) return;
    const LogSession *s = log_current(a);
    if (!e && s->nscope == 1 && !a->scope[0]) log_set(&f.e, "telescope", s->scope[0]);
    if (a->scope[0] == '@') log_scope_set(&f.e, *log_get(&f.e, "telescope") ? log_get(&f.e, "telescope") : "");
    f_study(&f, &p, "startest");
    f_name(&f, F_NAME, _("Telescopio:"), "telescope", "telescope");
    f_num(&f, _("Strehl (0 a 1):"), "strehl", 0, 1);
    f_num(&f, _("Error RMS (ondas):"), "rms_waves", 0, 10);
    f_num(&f, _("Error P-V (ondas):"), "pv_waves", 0, 50);
    f_num(&f, _("Longitud de onda (nm):"), "lambda_nm", 200, 2000);
    GtkWidget *file = add_row(&f, _("Informe o imagen:"), gtk_file_chooser_button_new(_("El informe o la imagen del star test"), GTK_FILE_CHOOSER_ACTION_OPEN));
    gtk_widget_set_tooltip_text(file, _("Puede quedar vacío. Se guarda una copia en la bitácora"));
    f_notes(&f, _("Notas:"), 90);
    int ok;
    char *path = NULL;
    while ((ok = form_run(&f))) {
        path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(file));
        if (path || *log_get(&f.e, "strehl") || *log_get(&f.e, "rms_waves") || *log_get(&f.e, "pv_waves") || *log_get(&f.e, "text") || f.e.file) break;
        ob_message(a, GTK_MESSAGE_WARNING, _("Anotá el resultado: el Strehl, el error, una nota o el archivo del informe."));
    }
    if (ok && path) ok = attach(a, &f.e, path);
    g_free(path);
    if (ok) {
        LogEntry *x = &f.e;
        const Study *k = study_kept(&p, "strehl", -1);
        GString *g = g_string_new(NULL);
        if (k) log_set(x, "study", k->id);
        else if (!e) log_set(x, "study", "");
        log_set(x, "source", "startest");
        log_set(x, "caption", _("Star test"));
        if (*log_get(x, "strehl")) g_string_append_printf(g, "Strehl %s", log_get(x, "strehl"));
        if (*log_get(x, "rms_waves")) g_string_append_printf(g, "%sRMS %s λ", g->len ? " · " : "", log_get(x, "rms_waves"));
        if (*log_get(x, "pv_waves")) g_string_append_printf(g, "%sP-V %s λ", g->len ? " · " : "", log_get(x, "pv_waves"));
        if (g->len && *log_get(x, "lambda_nm")) g_string_append_printf(g, " · λ = %s nm", log_get(x, "lambda_nm"));
        if (g->len && *log_get(x, "telescope")) g_string_append_printf(g, " · %s", log_get(x, "telescope"));
        auto_text(x, g->str);
        g_string_free(g, TRUE);
    }
    g_free(p.s);
    form_close(&f, ok);
}

/* ------------------------------------------------------------------ equipo y nota */
void log_equipment(App *a, const LogEntry *e)
{
    Form f;
    if (!form_open(&f, a, e, "equip", e ? _("Corregir el cambio de equipo") : _("Un cambio de equipo"))) return;
    const LogSession *s = log_current(a);
    int k = e ? -1 : log_last_setup(s, a->scope[0] ? a->scope : NULL);
    static const char *const K[] = { "telescope", "eyepiece", "barlow", "filter" };
    for (int i = 0; k >= 0 && i < 4; i++) log_set(&f.e, K[i], log_get(&s->e[k], K[i]));
    f_setup(&f, 0);
    f_notes(&f, _("Notas:"), 60);
    int ok;
    while ((ok = form_run(&f))) {
        if (*log_get(&f.e, "telescope") || *log_get(&f.e, "filter") || *log_get(&f.e, "text")) break;
        ob_message(a, GTK_MESSAGE_WARNING, _("Elegí el equipo o escribí una nota. El equipo se carga en Preferencias → Observador y equipo."));
    }
    if (ok) save_optics(a, &f.e, 1);
    form_close(&f, ok);
}

void log_note(App *a, const LogEntry *e)
{
    Form f;
    if (!form_open(&f, a, e, "note", e ? _("Corregir la nota") : _("Una nota o una descripción"))) return;
    f_whose(&f);
    f_notes(&f, _("Nota:"), 140);
    gtk_widget_grab_focus(f.f[f.nf - 1].w[0]);
    int ok;
    while ((ok = form_run(&f)) && !*log_get(&f.e, "text")) ob_message(a, GTK_MESSAGE_WARNING, _("La nota está vacía."));
    form_close(&f, ok);
}

/* El pie de una foto, una nota de voz o un archivo. */
static void caption(App *a, const LogEntry *e)
{
    Form f;
    if (!form_open(&f, a, e, e->type, _("Corregir la descripción"))) return;
    if (!strcmp(e->type, "photo")) f_one(&f, _("Qué muestra:"), "kind", obs_opts(OS_PHOTO));
    f_whose(&f);
    f_line(&f, _("Descripción:"), "caption");
    form_close(&f, form_run(&f));
}

int log_editable(const LogEntry *e) { return strcmp(e->type, "weather") != 0; }

void log_edit_entry(App *a, const LogEntry *e)
{
    if (!strcmp(e->type, "obs")) log_observation(a, e);
    else if (!strcmp(e->type, "cond")) log_conditions(a, e);
    else if (!strcmp(e->type, "equip")) log_equipment(a, e);
    else if (!strcmp(e->type, "note")) log_note(a, e);
    else if (!strcmp(e->type, "res") && !strcmp(log_get(e, "source"), "startest") && (*log_get(e, "strehl") || *log_get(e, "rms_waves"))) log_startest(a, e);
    else if (log_editable(e)) caption(a, e);
}

/* ------------------------------------------------------------------ fotos y archivos */
static void on_preview(GtkFileChooser *c, GtkWidget *im)
{
    char *p = gtk_file_chooser_get_preview_filename(c);
    GdkPixbuf *b = p && g_file_test(p, G_FILE_TEST_IS_REGULAR) ? gdk_pixbuf_new_from_file_at_size(p, 200, 200, NULL) : NULL;
    gtk_image_set_from_pixbuf(GTK_IMAGE(im), b);
    if (b) g_object_unref(b);
    gtk_file_chooser_set_preview_widget_active(c, b != NULL);
    g_free(p);
}

/* photo: varias fotos a la vez; si no, un archivo de cualquier tipo, con la app de donde viene. */
static void add_files(App *a, int photo)
{
    if (!log_current(a)) return;
    GtkWidget *d = gtk_file_chooser_dialog_new(photo ? _("Agregar fotos a la bitácora") : _("Agregar un resultado de otra app o un archivo"), GTK_WINDOW(a->win),
        GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_ADD, GTK_RESPONSE_ACCEPT, NULL);
    GtkFileChooser *c = GTK_FILE_CHOOSER(d);
    ObsOpts o = obs_opts(photo ? OS_PHOTO : OS_SOURCE);
    GtkWidget *im = gtk_image_new(), *t = gtk_table_new(2, 2, FALSE), *kind = ob_row(t, 0, photo ? _("Qué muestra:") : _("De qué app:"), gtk_combo_box_new_text());
    GtkWidget *cap = ob_row(t, 1, _("Descripción:"), gtk_entry_new());
    for (int i = 0; i < o.n; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(kind), _(o.o[i].label));
    gtk_combo_box_set_active(GTK_COMBO_BOX(kind), photo ? 0 : o.n - 1);
    gtk_widget_show_all(t);
    gtk_file_chooser_set_extra_widget(c, t);
    gtk_file_chooser_set_preview_widget(c, im);
    g_signal_connect(c, "update-preview", G_CALLBACK(on_preview), im);
    gtk_file_chooser_set_select_multiple(c, photo);
    if (photo) {
        GtkFileFilter *f = gtk_file_filter_new();           /* los formatos que también muestra Android */
        gtk_file_filter_set_name(f, _("Fotos (JPEG, PNG, GIF, WebP, BMP)"));
        static const char *const P[] = { "jpg", "JPG", "jpeg", "JPEG", "png", "PNG", "gif", "GIF", "webp", "WEBP", "bmp", "BMP" };
        for (guint i = 0; i < G_N_ELEMENTS(P); i++) { char *g = g_strdup_printf("*.%s", P[i]); gtk_file_filter_add_pattern(f, g); g_free(g); }
        gtk_file_chooser_add_filter(c, f);
    }
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        GSList *l = gtk_file_chooser_get_filenames(c);
        LogSession *s = log_current(a);
        char *text = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(cap))));
        const char *code = o.o[MAX(0, gtk_combo_box_get_active(GTK_COMBO_BOX(kind)))].code;
        int n = 0;
        for (GSList *k = l; k; k = k->next) {
            LogEntry e;
            log_entry_init(&e, photo ? "photo" : "res", default_time(s) + n);
            log_set(&e, photo ? "kind" : "source", code);
            log_set(&e, "caption", text);
            log_scope_set(&e, a->scope);
            if (attach(a, &e, k->data)) { log_add(s, &e); n++; }
            log_entry_free(&e);
            g_free(k->data);
        }
        g_slist_free(l);
        g_free(text);
        gtk_widget_destroy(d);
        if (n) log_commit(a);
        return;
    }
    gtk_widget_destroy(d);
}

void log_photo(App *a) { add_files(a, 1); }
void log_resource(App *a) { add_files(a, 0); }

/* ------------------------------------------------------------------ la sesión */
typedef struct { App *a; GtkWidget *d, *box, **ck; int *n; } ScopeList;

static void on_new_scope(GtkWidget *w, ScopeList *l)
{
    char name[120];
    if (*l->n >= 64 || !gear_new(l->a, l->d, "telescope", "", name, sizeof name) || !gear(l->a, "telescope", name)) return;
    for (int i = 0; i < *l->n; i++) if (!strcmp(gtk_button_get_label(GTK_BUTTON(l->ck[i])), name)) return;
    GtkWidget *c = l->ck[(*l->n)++] = gtk_check_button_new_with_label(name);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(c), TRUE);
    gtk_box_pack_start(GTK_BOX(l->box), c, FALSE, FALSE, 0);
    gtk_widget_show(c);
}

int log_session_dialog(App *a, LogSession *s, int is_new)
{
    const SasProfile *p = &a->st.profile;
    SasSite place;
    char t0[24], b[200];
    log_place(a, s, &place);
    GtkWidget *d = gtk_dialog_new_with_buttons(is_new ? _("Una bitácora nueva") : _("Los datos de la bitácora"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK);
    GtkWidget *t = gtk_table_new(6, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), t, TRUE, TRUE, 0);
    GtkWidget *name = ob_row(t, 0, _("Nombre:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(name), s->name);
    gtk_widget_set_size_request(name, 360, -1);
    GtkWidget *pl = ob_row(t, 1, _("Lugar:"), gtk_combo_box_entry_new_text()), *pe = gtk_bin_get_child(GTK_BIN(pl));
    for (int i = 0; i < p->nsites; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(pl), p->sites[i].name);
    gtk_entry_set_text(GTK_ENTRY(pe), s->place);
    gtk_widget_set_tooltip_text(pl, _("Uno de tus lugares, o el nombre de otro (sin coordenadas)"));
    GtkWidget *when = ob_row(t, 2, _("Empezó (hora local):"), gtk_entry_new());
    double jd = log_jd(s->started);
    sas_fmt_iso(jd + site_offset(&place, jd) / 24, t0, sizeof t0, ' ');
    gtk_entry_set_text(GTK_ENTRY(when), t0);
    gtk_widget_set_tooltip_text(when, _("AAAA-MM-DD HH:MM. Se puede pasar en limpio una noche anterior"));
    const char *used[16];                       /* también los que aparecieron en alguna entrada */
    int nused = log_scopes(s, used, 16);
    GtkWidget *tv = gtk_vbox_new(FALSE, 0), *ck[64];
    int nck = 0;
    for (int i = 0; i < p->ngear && nck < 64; i++) {
        if (strcmp(p->gear[i].kind, "telescope")) continue;
        ck[nck] = gtk_check_button_new_with_label(p->gear[i].name);
        for (int k = 0; k < nused; k++) if (!strcmp(used[k], p->gear[i].name)) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ck[nck]), TRUE);
        gtk_box_pack_start(GTK_BOX(tv), ck[nck++], FALSE, FALSE, 0);
    }
    ScopeList sl = { a, d, tv, ck, &nck };
    GtkWidget *tb = gtk_vbox_new(FALSE, 0), *al = gtk_alignment_new(0, 0, 0, 0), *nb = gtk_button_new_with_label(_("Agregar otro a tu perfil…"));
    g_signal_connect(nb, "clicked", G_CALLBACK(on_new_scope), &sl);
    gtk_container_add(GTK_CONTAINER(al), nb);
    gtk_box_pack_start(GTK_BOX(tb), tv, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tb), al, FALSE, FALSE, 0);
    ob_row(t, 3, _("Instrumentos:"), tb);
    GtkWidget *tags = ob_row(t, 4, _("Palabras clave:"), gtk_entry_new());
    GString *joined = g_string_new(NULL);
    for (int i = 0; i < s->ntag; i++) g_string_append_printf(joined, "%s%s", i ? ", " : "", s->tag[i]);
    gtk_entry_set_text(GTK_ENTRY(tags), joined->str);
    g_string_free(joined, TRUE);
    gtk_widget_set_tooltip_text(tags, _("Separadas por comas"));
    gtk_widget_show_all(d);
    int ok = 0;
    while (!ok && gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        double lj;
        char *w = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(when)))), *pn = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(pe))));
        SasSite np = place;
        double lat = NAN, lon = NAN;
        if (!strcmp(pn, s->place)) { lat = s->lat; lon = s->lon; }
        for (int i = 0; i < p->nsites; i++) if (!strcmp(p->sites[i].name, pn)) { np = p->sites[i]; lat = np.lat; lon = np.lon; }
        long long ms = s->started;
        ok = 1;
        if (strcmp(w, t0) || strcmp(pn, s->place)) {
            ok = sas_parse_iso(w, &lj);
            if (ok) ms = log_ms(lj - site_offset(&np, lj - site_offset(&np, lj) / 24) / 24);
            if (ok && !strcmp(w, t0) && llabs(ms - s->started) < 60000) ms = s->started;
            for (int i = 0; ok && i < s->ne; i++) ok = s->e[i].time >= ms - 12 * 3600000LL && s->e[i].time <= ms + 48 * 3600000LL;
            ok = ok && ms <= (long long)now_ms() + 300000;
            if (!ok) ob_message(a, GTK_MESSAGE_WARNING, _("Revisá la hora de comienzo: se escribe 2026-12-24 21:00, no puede ser futura y lo anotado tiene que caber en esa noche."));
        }
        if (ok) {
            const char *nm = gtk_entry_get_text(GTK_ENTRY(name));
            char *sc[64];
            int n = 0;
            snprintf(b, sizeof b, "%s", *nm ? nm : _("Sesión de observación"));
            free(s->name);
            s->name = strdup(b);
            free(s->place);
            s->place = strdup(pn);
            s->started = ms;
            s->lat = lat;
            s->lon = lon;
            /* los que no están en el perfil (una sesión que vino de otro equipo) se conservan */
            for (int k = 0; k < s->nscope && n < 32; k++) {
                int mine = 0;
                for (int i = 0; i < nck; i++) mine |= !strcmp(gtk_button_get_label(GTK_BUTTON(ck[i])), s->scope[k]);
                if (!mine) sc[n++] = s->scope[k];
            }
            for (int i = 0; i < nck && n < 64; i++) if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ck[i]))) sc[n++] = (char *)gtk_button_get_label(GTK_BUTTON(ck[i]));
            log_strings_set(&s->scope, &s->nscope, sc, n);
            char **tg = g_strsplit(gtk_entry_get_text(GTK_ENTRY(tags)), ",", -1);
            for (int i = 0; tg[i]; i++) g_strstrip(tg[i]);
            log_strings_set(&s->tag, &s->ntag, tg, (int)g_strv_length(tg));
            g_strfreev(tg);
        }
        g_free(w);
        g_free(pn);
    }
    gtk_widget_destroy(d);
    return ok;
}

/* ------------------------------------------------------------------ agregar a la noche */
/* La ventana del «+»: primero cómo se observó; abajo, lo demás. Lo que se elige abre su formulario en la bitácora de esta
 * noche (si no hay, ofrece empezarla); los recordatorios y las tareas no la necesitan. */
void log_add_ask(App *a)
{
    static const struct { const char *t, *tip; int row, col; } B[] = {
        { N_("Visual"), N_("Por el ocular, con binoculares o a simple vista"), 1, 0 },
        { N_("Cámara planetaria"), N_("Videos cortos para apilar: planetas, la Luna, el Sol"), 1, 1 },
        { N_("Cámara CCD"), N_("Tomas largas con una cámara astronómica"), 2, 0 },
        { N_("Fotográfica"), N_("Una réflex, una sin espejo o el celular"), 2, 1 },
        { N_("Condiciones del cielo"), N_("Seeing, transparencia, magnitud límite, SQM…"), 4, 0 },
        { N_("Nota o descripción general"), N_("Un texto libre: cómo va la noche"), 4, 1 },
        { N_("Star test"), N_("Strehl y error del frente de onda"), 5, 0 },
        { N_("Cambio de equipo"), N_("Otro ocular, otra Barlow, otro filtro"), 5, 1 },
        { N_("Fotos o dibujos"), N_("Se copian a la bitácora"), 6, 0 },
        { N_("Archivo o resultado"), N_("De otra app, o cualquier archivo"), 6, 1 },
        { N_("Recordatorio"), N_("Algo que hay que hacer a una hora, con cuenta regresiva"), 8, 0 },
        { N_("Tarea"), N_("Algo aparte de la observación: pedir pizza, recargar pilas"), 8, 1 } };
    static const char *const T[] = { N_("Una observación"), N_("En la bitácora"), N_("Para más tarde") };
    static const int AT[] = { 0, 3, 7 };
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Agregar a la noche"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, NULL);
    GtkWidget *t = gtk_table_new(9, 2, TRUE);
    gtk_table_set_homogeneous(GTK_TABLE(t), FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    for (int i = 0; i < 3; i++) {
        GtkWidget *l = gtk_label_new(NULL);
        char *m = g_markup_printf_escaped("<b>%s</b>", _(T[i]));
        gtk_label_set_markup(GTK_LABEL(l), m);
        g_free(m);
        gtk_misc_set_alignment(GTK_MISC(l), 0, 1);
        gtk_table_attach(GTK_TABLE(t), l, 0, 2, AT[i], AT[i] + 1, GTK_FILL, GTK_FILL, 4, 6);
    }
    for (guint i = 0; i < G_N_ELEMENTS(B); i++) {
        GtkWidget *b = gtk_dialog_add_button(GTK_DIALOG(d), "x", (int)i + 1), *l = gtk_label_new(NULL);
        /* el botón es del diálogo (así responde solo), pero va en la tabla */
        g_object_ref(b);
        gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(b)), b);
        gtk_container_remove(GTK_CONTAINER(b), gtk_bin_get_child(GTK_BIN(b)));
        char *m = g_markup_printf_escaped("%s\n<small>%s</small>", _(B[i].t), _(B[i].tip));
        gtk_label_set_markup(GTK_LABEL(l), m);
        g_free(m);
        gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
        gtk_container_add(GTK_CONTAINER(b), l);
        gtk_table_attach(GTK_TABLE(t), b, (guint)B[i].col, (guint)B[i].col + 1, (guint)B[i].row, (guint)B[i].row + 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 2);
        g_object_unref(b);
    }
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), t, TRUE, TRUE, 0);
    gtk_widget_show_all(d);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r < 1) return;
    if (r >= 11) { task_new(a, r == 11); return; }
    /* pasando en limpio otra noche, va a la que se está viendo; si no, a la de esta noche */
    const LogSession *s = log_current(a);
    if (!s || s->finished || gtk_notebook_get_current_page(GTK_NOTEBOOK(a->center)) != PAGE_LOG) {
        log_tonight(a);
        s = log_current(a);
        if (!s || s->finished || log_open_now(a) < 0) return;
    }
    if (r <= 4) log_observation_with(a, obs_opts(OS_TECHNIQUE).o[r - 1].code);
    else if (r == 5) log_conditions(a, NULL);
    else if (r == 6) log_note(a, NULL);
    else if (r == 7) log_startest(a, NULL);
    else if (r == 8) log_equipment(a, NULL);
    else if (r == 9) log_photo(a);
    else log_resource(a);
}
