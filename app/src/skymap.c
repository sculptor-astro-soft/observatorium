/* Observatorium — el mapa de los lugares, sobre Natural Earth (sin conexión), con la capa opcional del brillo de cielo.
 * La capa pide los mosaicos de los grados que se ven, 24 como mucho y solo mientras está prendida.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "net.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_CELLS 24

typedef struct { int la, lo, state, night; SkyGrid g; cairo_surface_t *img; } Cell;   /* 0 pedida, 1 lista, −1 no hay */
static GArray *cells;
static App *A;
static char cycle[12];
static guint idle;
static GtkWidget *scale;

static Cell *cell_at(int la, int lo)
{
    for (guint i = 0; i < cells->len; i++) {
        Cell *c = &g_array_index(cells, Cell, i);
        if (c->la == la && c->lo == lo) return c;
    }
    return NULL;
}

/* Un color por clase de Bortle, los del mapa de monitoreo-sqm-cure. De noche, del negro al rojo pleno: con esos
 * colores vistos por el vidrio rojo, las clases no quedarían en orden. */
#define NCLASS 8
static void class_color(int i, double *r, double *g, double *b)
{
    static const int C[NCLASS] = { 0x0d0d0d, 0x3c3c3c, 0x1d3fe0, 0x2fc83a, 0xf0e83a, 0xff9a1f, 0xe8262a, 0xffffff };
    if (A->st.night) { *r = *g = *b = 0.04 + 0.96 * i / (NCLASS - 1); return; }
    *r = (C[i] >> 16) / 255.0;
    *g = (C[i] >> 8 & 255) / 255.0;
    *b = (C[i] & 255) / 255.0;
}

static void make_image(Cell *c)
{
    if (c->img) cairo_surface_destroy(c->img);
    c->night = A->st.night;
    c->img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, c->g.cols, c->g.rows);
    unsigned char *d = cairo_image_surface_get_data(c->img);
    int st = cairo_image_surface_get_stride(c->img);
    for (int y = 0; y < c->g.rows; y++)
        for (int x = 0; x < c->g.cols; x++) {
            float m = c->g.mag[y * c->g.cols + x];
            guint32 v = 0;
            if (!isnan(m)) {
                double r, g, b;
                class_color(fc_bortle(m), &r, &g, &b);
                v = 0xff000000u | (guint32)(255 * r) << 16 | (guint32)(255 * g) << 8 | (guint32)(255 * b);
            }
            memcpy(d + y * st + 4 * x, &v, 4);
        }
    cairo_surface_mark_dirty(c->img);
}

static int load_cell(Cell *c)
{
    char *p = tile_cache_path(cycle, c->la + 0.5, c->lo + 0.5);
    JVal *t = json_load(p);
    g_free(p);
    if (!t) return 0;
    if (fc_sky_grid(t, &c->g)) { c->state = 1; make_image(c); } else c->state = -1;
    json_free(t);
    return 1;
}

static void on_cell(const char *dest, int ok, gpointer d)
{
    int key = GPOINTER_TO_INT(d);
    Cell *c = cell_at(key / 1000 - 90, key % 1000 - 180);
    if (c && (!ok || !load_cell(c))) c->state = -1;
    mapview_redraw(A->map);
}

static int layer_on(void) { return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(A->map_layer)); }

static void map_message(const char *s) { gtk_label_set_text(GTK_LABEL(A->map_text), s); }

/* Los grados a la vista que faltan. Corre fuera del dibujo. */
static gboolean want_cells(gpointer d)
{
    idle = 0;
    if (!layer_on()) return FALSE;
    double la0, la1, lo0, lo1;
    mapview_bounds(A->map, &la0, &la1, &lo0, &lo1);
    int a0 = (int)floor(la0), a1 = (int)floor(la1), o0 = (int)floor(lo0), o1 = (int)floor(lo1);
    if ((a1 - a0 + 1) * (o1 - o0 + 1) > MAX_CELLS) {
        map_message(_("Acercá el mapa para ver el brillo de cielo."));
        return FALSE;
    }
    if (!cycle[0] && !cached_cycle(cycle)) {
        map_message(_("Para la capa de brillo, pedí primero el pronóstico."));
        return FALSE;
    }
    map_message(_("Clase de Bortle según el brillo del cielo en el cenit. Provisorio: calibrado solo en Uruguay."));
    for (int la = a0; la <= a1; la++)
        for (int lo = o0; lo <= o1; lo++) {
            int l = lo < -180 ? lo + 360 : lo >= 180 ? lo - 360 : lo;
            if (la < -90 || la >= 90 || cell_at(la, l)) continue;
            Cell c;
            memset(&c, 0, sizeof c);
            c.la = la;
            c.lo = l;
            g_array_append_val(cells, c);
            Cell *k = cell_at(la, l);
            if (load_cell(k)) { mapview_redraw(A->map); continue; }
            char url[700], *dest = tile_cache_path(cycle, la + 0.5, l + 0.5);
            fc_tile_url(cycle, la + 0.5, l + 0.5, url, sizeof url);
            net_get(url, dest, on_cell, GINT_TO_POINTER((la + 90) * 1000 + l + 180));
            g_free(dest);
        }
    return FALSE;
}

static void invert(cairo_t *cr)
{
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_DIFFERENCE);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    cairo_restore(cr);
}

static void overlay(MapView *m, cairo_t *cr, gpointer d)
{
    if (layer_on()) {
        if (!idle) {
            double la0, la1, lo0, lo1;
            int missing = 0;
            mapview_bounds(m, &la0, &la1, &lo0, &lo1);
            double cnt = (floor(la1) - floor(la0) + 1) * (floor(lo1) - floor(lo0) + 1);
            if (cnt <= MAX_CELLS)
                for (int la = (int)floor(la0); la <= la1; la++)
                    for (int lo = (int)floor(lo0); lo <= lo1; lo++) missing |= !cell_at(la, lo < -180 ? lo + 360 : lo >= 180 ? lo - 360 : lo);
            static int was_far = -1;
            if (missing || was_far != (cnt > MAX_CELLS)) idle = g_idle_add(want_cells, NULL);
            was_far = cnt > MAX_CELLS;
        }
        for (guint i = 0; i < cells->len; i++) {
            Cell *c = &g_array_index(cells, Cell, i);
            if (c->state != 1) continue;
            if (c->night != A->st.night) make_image(c);
            double x0, y0, x1, y1;
            mapview_xy(m, c->g.lat + c->g.deg, c->g.lon, &x0, &y0);
            mapview_xy(m, c->g.lat, c->g.lon + c->g.deg, &x1, &y1);
            x0 = floor(x0 + 0.5); x1 = floor(x1 + 0.5);      /* a píxel entero: sin costuras entre mosaicos */
            y0 = floor(y0 + 0.5); y1 = floor(y1 + 0.5);
            if (x1 <= x0 || y1 <= y0 || x1 < 0 || y1 < 0 || x0 > mapview_width(m) || y0 > mapview_height(m)) continue;
            cairo_save(cr);
            cairo_rectangle(cr, x0, y0, x1 - x0, y1 - y0);
            cairo_clip(cr);
            if (A->st.night) invert(cr);     /* el mapa se invierte entero al final: así la ciudad sigue siendo lo claro */
            cairo_save(cr);
            cairo_translate(cr, x0, y0);
            cairo_scale(cr, (x1 - x0) / c->g.cols, (y1 - y0) / c->g.rows);
            cairo_set_source_surface(cr, c->img, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
            cairo_paint_with_alpha(cr, 0.7);
            cairo_restore(cr);
            if (A->st.night) invert(cr);
            cairo_restore(cr);
        }
    }
    const SasProfile *p = &A->st.profile;
    for (int i = 0; i < p->nsites; i++) {
        double x, y;
        mapview_xy(m, p->sites[i].lat, p->sites[i].lon, &x, &y);
        cairo_new_path(cr);
        cairo_arc(cr, x, y, i == A->cur ? 7 : 5, 0, 2 * M_PI);
        if (i == p->current) cairo_set_source_rgb(cr, 0.85, 0.69, 0.33); else cairo_set_source_rgb(cr, 0.2, 0.4, 0.9);
        cairo_fill_preserve(cr);
        cairo_set_line_width(cr, i == A->cur ? 2 : 1);
        cairo_set_source_rgb(cr, 0.1, 0.1, 0.15);
        cairo_stroke(cr);
        PangoLayout *l = gtk_widget_create_pango_layout(mapview_widget(m), p->sites[i].name);
        int tw, th;                 /* arriba del punto: al costado va el nombre de la ciudad */
        pango_layout_get_pixel_size(l, &tw, &th);
        cairo_move_to(cr, x - tw / 2.0, y - 12 - th);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.85);
        pango_cairo_layout_path(cr, l);
        cairo_set_line_width(cr, 3);
        cairo_stroke(cr);
        cairo_move_to(cr, x - tw / 2.0, y - 12 - th);
        cairo_set_source_rgb(cr, 0.1, 0.1, 0.15);
        pango_cairo_show_layout(cr, l);
        g_object_unref(l);
    }
}

/* ------------------------------------------------------------------ la escala */
#define SCALE_H 58
#define SCALE_TOP 22.2          /* los extremos que se dibujan: la clase 1 y la 8–9 no tienen límite de ese lado */
#define SCALE_END 17.6

/* La escala doble: arriba la clase de Bortle y abajo el brillo de cada límite. Todas las clases ocupan lo mismo (las
 * oscuras son angostas en magnitudes); adentro de cada una es lineal. El triángulo es el lugar elegido. */
static double scale_x(double mag, double x0, double step)
{
    mag = CLAMP(mag, SCALE_END, SCALE_TOP);
    int i = fc_bortle(mag);
    double hi = i ? fc_bortle_from(i - 1) : SCALE_TOP, lo = i < NCLASS - 1 ? fc_bortle_from(i) : SCALE_END;
    return x0 + step * (i + CLAMP((hi - mag) / (hi - lo), 0, 1));
}

static void put(cairo_t *cr, GtkWidget *w, const char *s, double x, double y, double align)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    char *m = g_markup_printf_escaped("<small>%s</small>", s);
    int tw, th;
    pango_layout_set_markup(l, m, -1);
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_move_to(cr, floor(x - align * tw), floor(y - th / 2.0));
    pango_cairo_show_layout(cr, l);
    g_object_unref(l);
    g_free(m);
}

static int text_width(GtkWidget *w, const char *s)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    char *m = g_markup_printf_escaped("<small>%s</small>", s);
    int tw;
    pango_layout_set_markup(l, m, -1);
    pango_layout_get_pixel_size(l, &tw, NULL);
    g_object_unref(l);
    g_free(m);
    return tw;
}

static gboolean draw_scale(GtkWidget *w, GdkEventExpose *e, gpointer d)
{
    static const char *UNIT = "mag/arcsec²";
    cairo_t *cr = gdk_cairo_create(w->window);
    int W = w->allocation.width, nv = A->st.night;
    double left = MAX(text_width(w, UNIT), text_width(w, "Bortle")) + 14, step = floor((W - left - 8) / NCLASS), top = 18, bot = 36;
    if (step > 8) {
        GdkColor *fg = &w->style->fg[GTK_STATE_NORMAL];
        double fr = nv ? 0.85 : fg->red / 65535.0, fgr = nv ? 0 : fg->green / 65535.0, fb = nv ? 0 : fg->blue / 65535.0;
        cairo_set_line_width(cr, 1);
        for (int i = 0; i < NCLASS; i++) {
            double r, g, b, x = left + i * step;
            class_color(i, &r, &g, &b);
            cairo_rectangle(cr, x + 0.5, top + 0.5, step, bot - top);
            cairo_set_source_rgb(cr, nv ? 0.75 * r : r, nv ? 0 : g, nv ? 0 : b);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, nv ? 0.5 : 0.35, nv ? 0 : 0.35, nv ? 0 : 0.35);
            cairo_stroke(cr);
            cairo_set_source_rgb(cr, fr, fgr, fb);
            put(cr, w, fc_bortle_class(i), x + step / 2, top - 9, 0.5);
            if (i < NCLASS - 1) {
                char t[16];
                snprintf(t, sizeof t, "%.2f", fc_bortle_from(i));
                put(cr, w, t, x + step, bot + 11, 0.5);
            }
        }
        put(cr, w, "Bortle", left - 8, top - 9, 1);
        put(cr, w, UNIT, left - 8, bot + 11, 1);
        double mag = A->cur >= 0 && A->has_fc ? A->fc.sky.mag : NAN;
        if (!isnan(mag)) {
            double x = floor(scale_x(mag, left, step)) + 0.5;
            cairo_move_to(cr, x, bot - 9);
            cairo_line_to(cr, x - 6, bot + 1);
            cairo_line_to(cr, x + 6, bot + 1);
            cairo_close_path(cr);
            cairo_set_source_rgb(cr, nv ? 1 : 0.85, nv ? 0.1 : 0.69, nv ? 0.1 : 0.33);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, nv ? 0.1 : 0.1, nv ? 0 : 0.1, nv ? 0 : 0.15);
            cairo_stroke(cr);
        }
    }
    cairo_destroy(cr);
    return TRUE;
}

/* Un clic en un lugar lo elige; en otra parte pone el alfiler para agregar uno ahí. */
static void on_pick(MapView *m, double lat, double lon, gpointer d)
{
    const SasProfile *p = &A->st.profile;
    double x, y, sx, sy, best = 12;
    int k = -1;
    mapview_xy(m, lat, lon, &x, &y);
    for (int i = 0; i < p->nsites; i++) {
        mapview_xy(m, p->sites[i].lat, p->sites[i].lon, &sx, &sy);
        double r = hypot(sx - x, sy - y);
        if (r < best) { best = r; k = i; }
    }
    if (k >= 0) { mapview_set_pin(m, NAN, NAN); app_select(A, k); return; }
    for (guint i = 0; layer_on() && i < cells->len; i++) {
        const Cell *c = &g_array_index(cells, Cell, i);
        if (c->state != 1 || lat < c->g.lat || lat >= c->g.lat + c->g.deg || lon < c->g.lon || lon >= c->g.lon + c->g.deg) continue;
        int r = (int)((c->g.lat + c->g.deg - lat) / c->g.deg * c->g.rows), q = (int)((lon - c->g.lon) / c->g.deg * c->g.cols);
        float mag = c->g.mag[CLAMP(r, 0, c->g.rows - 1) * c->g.cols + CLAMP(q, 0, c->g.cols - 1)];
        if (!isnan(mag)) app_status(A, _("%.3f°, %.3f° · %.*f mag/arcsec² · Bortle %s"), lat, lon, fc_mag_digits(mag), mag, fc_bortle_class(fc_bortle(mag)));
        return;
    }
    app_status(A, _("%.3f°, %.3f° · «Agregar acá» lo suma a tus lugares"), lat, lon);
}

static void on_add_here(GtkButton *b, App *a)
{
    double la, lo;
    if (mapview_pin(a->map, &la, &lo)) place_dialog(a, -1, la, lo);
    else app_status(a, _("Primero marcá un punto en el mapa con un clic."));
}

static void on_layer(GtkToggleButton *b, App *a)
{
    g_object_set(scale, "visible", layer_on(), NULL);
    if (!layer_on()) map_message("");
    else if (!idle) idle = g_idle_add(want_cells, NULL);
    mapview_redraw(a->map);
}

GtkWidget *skymap_build(App *a)
{
    A = a;
    cells = g_array_new(FALSE, FALSE, sizeof(Cell));
    GtkWidget *v = gtk_vbox_new(FALSE, 4), *h = gtk_hbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(v), 6);
    a->map_layer = gtk_check_button_new_with_mnemonic(_("_Brillo de cielo"));
    gtk_widget_set_tooltip_text(a->map_layer, _("Pide al servidor los mosaicos de 1° que se ven en el mapa"));
    GtkWidget *add = gtk_button_new_with_mnemonic(_("_Agregar acá…"));
    gtk_box_pack_start(GTK_BOX(h), a->map_layer, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(h), add, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), h, FALSE, FALSE, 0);
    a->map = mapview_new();
    gtk_box_pack_start(GTK_BOX(v), mapview_widget(a->map), TRUE, TRUE, 0);
    a->map_text = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->map_text), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(a->map_text), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(v), a->map_text, FALSE, FALSE, 0);
    scale = gtk_drawing_area_new();
    gtk_widget_set_size_request(scale, -1, SCALE_H);
    gtk_widget_set_no_show_all(scale, TRUE);
    gtk_widget_set_tooltip_text(scale, _("Clases de Bortle y brillo del cenit desde el que vale cada una (Martínez-Ledesma et al. 2019). El triángulo es el lugar elegido."));
    g_signal_connect(scale, "expose-event", G_CALLBACK(draw_scale), NULL);
    gtk_box_pack_start(GTK_BOX(v), scale, FALSE, FALSE, 0);
    mapview_set_overlay(a->map, overlay, NULL);
    mapview_set_picked(a->map, on_pick, NULL);
    g_signal_connect(a->map_layer, "toggled", G_CALLBACK(on_layer), a);
    g_signal_connect(add, "clicked", G_CALLBACK(on_add_here), a);
    mapview_show(a->map, -20, -60, 120);
    return v;
}

void skymap_focus(App *a)
{
    gtk_widget_queue_draw(scale);
    if (a->cur < 0) return;
    const SasSite *s = &a->st.profile.sites[a->cur];
    mapview_show(a->map, s->lat, s->lon, 3.4);
}

void skymap_places_changed(App *a)
{
    /* un ciclo nuevo: la caché vieja se borró; lo ya dibujado sirve (el mapa del brillo cambia una vez por año) */
    if (!cached_cycle(cycle)) cycle[0] = 0;
    for (guint i = cells->len; i-- > 0;)
        if (g_array_index(cells, Cell, i).state < 0) g_array_remove_index(cells, i);
    mapview_set_pin(a->map, NAN, NAN);
    mapview_redraw(a->map);
    gtk_widget_queue_draw(scale);
}
