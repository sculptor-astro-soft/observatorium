/* Ephemerides — el mapa con zoom. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "mapview.h"
#include "i18n.h"
#include "../core/datasets.h"

#include <gdk/gdkkeysyms.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define D (M_PI / 180.0)
#define DETAIL_FROM 7.0        /* px por grado desde el que se dibuja 1:10m */
#define MAX_SCALE 420.0
#define BTN 22

/* ---------- los datos, compartidos por todos los mapas ---------- */
typedef struct {
    char kind;                 /* L tierra, B frontera (mundo); C costa, en polígonos cerrados (tools/land_rings.py), A límite, B frontera, K lago (detalle) */
    int n;
    float *xy;                 /* lon, lat */
    float lo0, lo1, la0, la1;  /* la caja */
} Line;

typedef struct { float lon, lat; int pop; char *name; } Town;

static int night_mode;
void mapview_set_night(int on) { night_mode = on; }

static Line *world, *detail;
static int nworld, ndetail, detail_tried, open_coast;      /* open_coast: un archivo viejo, con costas sin cerrar */
static Town *towns;
static int ntowns;

static void bbox(Line *l)
{
    l->lo0 = l->la0 = 1e9;
    l->lo1 = l->la1 = -1e9;
    for (int i = 0; i < l->n; i++) {
        float lo = l->xy[2 * i], la = l->xy[2 * i + 1];
        if (lo < l->lo0) l->lo0 = lo;
        if (lo > l->lo1) l->lo1 = lo;
        if (la < l->la0) l->la0 = la;
        if (la > l->la1) l->la1 = la;
    }
}

static void push(Line **arr, int *n, int *cap, Line l)
{
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 512;
        *arr = realloc(*arr, sizeof **arr * (size_t)*cap);
    }
    (*arr)[(*n)++] = l;
}

static void load_world(void)
{
    if (world) return;
    char path[1200];
    const Dataset *d = ds_find("world");
    FILE *f = d ? fopen(ds_path(d, path, sizeof path), "r") : NULL;
    if (!f) return;
    int cap = 0;
    char *line = NULL;
    size_t ln = 0;
    while (getline(&line, &ln, f) > 0) {
        if (line[0] != 'L' && line[0] != 'B') continue;
        Line l = { line[0], 0, NULL, 0, 0, 0, 0 };
        int lcap = 0;
        char *p = line + 1;
        float lo, la;
        int used;
        while (sscanf(p, " %f,%f%n", &lo, &la, &used) == 2) {
            if (l.n == lcap) { lcap = lcap ? lcap * 2 : 64; l.xy = realloc(l.xy, sizeof(float) * 2 * (size_t)lcap); }
            l.xy[2 * l.n] = lo;
            l.xy[2 * l.n + 1] = la;
            l.n++;
            p += used;
        }
        if (l.n < 2) { free(l.xy); continue; }
        bbox(&l);
        push(&world, &nworld, &cap, l);
    }
    free(line);
    fclose(f);
}

/* 1:10m: "C x y dx dy …" en milésimas de grado acumuladas; "P lon lat población nombre". */
static void load_detail(void)
{
    if (detail_tried) return;
    detail_tried = 1;
    char path[1200];
    const Dataset *d = ds_find("detail");
    FILE *f = d ? fopen(ds_path(d, path, sizeof path), "r") : NULL;
    if (!f) return;
    int cap = 0, tcap = 0;
    char *line = NULL;
    size_t ln = 0;
    while (getline(&line, &ln, f) > 0) {
        if (line[0] == 'P') {
            float lo, la;
            int pop, used;
            if (sscanf(line + 1, " %f %f %d %n", &lo, &la, &pop, &used) != 3) continue;
            char *name = line + 1 + used;
            name[strcspn(name, "\r\n")] = 0;
            if (ntowns == tcap) { tcap = tcap ? tcap * 2 : 1024; towns = realloc(towns, sizeof *towns * (size_t)tcap); }
            towns[ntowns++] = (Town){ lo, la, pop, strdup(name) };
            continue;
        }
        if (!strchr("CABK", line[0]) || line[1] != ' ') continue;
        Line l = { line[0], 0, NULL, 0, 0, 0, 0 };
        int lcap = 0;
        long x = 0, y = 0;
        char *p = line + 2, *e;
        for (;;) {
            long dx = strtol(p, &e, 10);
            if (e == p) break;
            p = e;
            long dy = strtol(p, &e, 10);
            if (e == p) break;
            p = e;
            x += dx;
            y += dy;
            if (l.n == lcap) { lcap = lcap ? lcap * 2 : 64; l.xy = realloc(l.xy, sizeof(float) * 2 * (size_t)lcap); }
            l.xy[2 * l.n] = x / 1000.0f;
            l.xy[2 * l.n + 1] = y / 1000.0f;
            l.n++;
        }
        if (l.n < 2) { free(l.xy); continue; }
        if (l.kind == 'C' && (l.xy[0] != l.xy[2 * l.n - 2] || l.xy[1] != l.xy[2 * l.n - 1])) open_coast = 1;
        bbox(&l);
        push(&detail, &ndetail, &cap, l);
    }
    free(line);
    fclose(f);
}

const char *mapview_nearest_town(double lat, double lon, double max_km, double *dist_km)
{
    load_detail();
    const Town *best = NULL;
    double bd = max_km;
    for (int i = 0; i < ntowns; i++) {
        double dla = (towns[i].lat - lat) * 111.2, dlo = remainder(towns[i].lon - lon, 360.0) * 111.2 * cos(lat * D);
        double dd = hypot(dla, dlo);
        if (dd < bd) { bd = dd; best = &towns[i]; }
    }
    if (best && dist_km) *dist_km = bd;
    return best ? best->name : NULL;
}

/* ---------- el mapa ---------- */
struct MapView {
    GtkWidget *area;
    double lat0, lon0, scale;           /* centro y px por grado de latitud */
    double pin_lat, pin_lon, home_lat, home_lon;
    MapOverlay overlay;
    gpointer overlay_data;
    MapPicked picked;
    gpointer picked_data;
    int pressing, dragged;
    double pending_span;                /* mapview_show antes de tener tamaño */
    GtkWidget *e_lat, *e_lon, *e_name;  /* campos enlazados */
    char auto_name[96];                 /* el nombre que puso el mapa (se puede reemplazar) */
    int syncing;
    double px, py, plat, plon;
};

static double kx(const MapView *m) { return m->scale * fmax(cos(m->lat0 * D), 0.2); }

void mapview_xy(const MapView *m, double lat, double lon, double *x, double *y)
{
    *x = m->area->allocation.width / 2.0 + remainder(lon - m->lon0, 360.0) * kx(m);
    *y = m->area->allocation.height / 2.0 - (lat - m->lat0) * m->scale;
}

void mapview_latlon(const MapView *m, double x, double y, double *lat, double *lon)
{
    *lat = m->lat0 - (y - m->area->allocation.height / 2.0) / m->scale;
    *lon = remainder(m->lon0 + (x - m->area->allocation.width / 2.0) / kx(m), 360.0);
}

void mapview_bounds(const MapView *m, double *la0, double *la1, double *lo0, double *lo1)
{
    double hw = m->area->allocation.width / 2.0 / kx(m), hh = m->area->allocation.height / 2.0 / m->scale;
    *la0 = fmax(-90, m->lat0 - hh);
    *la1 = fmin(90, m->lat0 + hh);
    *lo0 = m->lon0 - hw;
    *lo1 = m->lon0 + hw;
}

double mapview_scale(const MapView *m) { return m->scale; }
int mapview_width(const MapView *m) { return m->area->allocation.width; }
int mapview_height(const MapView *m) { return m->area->allocation.height; }

static double min_scale(const MapView *m)
{
    int w = m->area->allocation.width > 1 ? m->area->allocation.width : 600;
    int h = m->area->allocation.height > 1 ? m->area->allocation.height : 300;
    return fmin(w / 360.0, h / 180.0);
}

static void clamp(MapView *m)
{
    double mn = min_scale(m);
    if (m->scale < mn) m->scale = mn;
    if (m->scale > MAX_SCALE) m->scale = MAX_SCALE;
    double hh = m->area->allocation.height / 2.0 / m->scale;
    if (hh >= 90) m->lat0 = 0;
    else m->lat0 = fmax(-90 + hh, fmin(90 - hh, m->lat0));
    m->lon0 = remainder(m->lon0, 360.0);
}

/* Los datos van de −180° a 180°; el mapa puede estar centrado en cualquier lado. Una figura se dibuja entera, corrida
 * 360° las veces que haga falta, y nunca punto por punto: así no se parte al cruzar el borde del mapa. */
static double shift_x(const MapView *m, double lon) { return m->area->allocation.width / 2.0 + (lon - m->lon0) * kx(m); }

/* ¿Se ve la figura corrida turn × 360°? Nunca a más de 180° del centro, para que el mundo no se repita. */
static int seen(const MapView *m, const Line *l, int turn)
{
    double hw = fmin(m->area->allocation.width / 2.0 / kx(m), 180), hh = m->area->allocation.height / 2.0 / m->scale;
    return l->la1 >= m->lat0 - hh && l->la0 <= m->lat0 + hh && l->lo1 + 360 * turn >= m->lon0 - hw && l->lo0 + 360 * turn <= m->lon0 + hw;
}

/* El borde de 180° y el del Polo Sur cierran los polígonos, pero no son costa. */
static int seam(const float *a, const float *b)
{
    return (fabsf(a[0]) > 179.999f && fabsf(b[0]) > 179.999f) || a[1] < -89.99f || b[1] < -89.99f;
}

static void path_line(cairo_t *cr, const MapView *m, const Line *l)
{
    double h2 = m->area->allocation.height / 2.0, k = kx(m);
    int W = m->area->allocation.width, H = m->area->allocation.height;
    for (int t = -1; t <= 1; t++) {
        if (!seen(m, l, t)) continue;
        double x0 = shift_x(m, 360.0 * t), px = 0, py = 0;
        const float *last = l->xy;
        int pen = 0;                                /* solo los tramos cerca de la ventana */
        for (int i = 0; i < l->n; i++) {
            const float *q = l->xy + 2 * i;
            double x = x0 + q[0] * k, y = h2 - (q[1] - m->lat0) * m->scale;
            if (i && i + 1 < l->n && fabs(x - px) + fabs(y - py) < 0.7 && fabsf(q[0]) < 179.999f) continue;   /* menos de un píxel */
            if (i) {
                int out = (x < -20 && px < -20) || (x > W + 20 && px > W + 20) || (y < -20 && py < -20) || (y > H + 20 && py > H + 20);
                if (out || seam(last, q)) pen = 0;
                else {
                    if (!pen) cairo_move_to(cr, px, py);
                    cairo_line_to(cr, x, y);
                    pen = 1;
                }
            }
            px = x;
            py = y;
            last = q;
        }
    }
}

/* Corta un polígono con un lado de la ventana (Sutherland y Hodgman). axis: 0 x, 1 y; keep: 1 lo mayor, -1 lo menor. */
static int cut(const double *in, int n, double *out, int axis, double at, int keep)
{
    int k = 0;
    for (int i = 0; i < n; i++) {
        const double *a = in + 2 * ((i + n - 1) % n), *b = in + 2 * i;
        double da = (a[axis] - at) * keep, db = (b[axis] - at) * keep;
        if ((da >= 0) != (db >= 0)) {
            double f = da / (da - db);
            out[2 * k] = a[0] + f * (b[0] - a[0]);
            out[2 * k + 1] = a[1] + f * (b[1] - a[1]);
            k++;
        }
        if (db >= 0) { out[2 * k] = b[0]; out[2 * k + 1] = b[1]; k++; }
    }
    return k;
}

/* Un polígono para rellenar, recortado a la ventana: de cerca, un continente tiene miles de puntos y lados larguísimos. */
static void path_area(cairo_t *cr, const MapView *m, const Line *l)
{
    static double *a, *b;
    static int cap;
    if (2 * l->n + 32 > cap) {
        cap = 2 * l->n + 32;
        a = g_renew(double, a, 4 * (size_t)cap);
        b = g_renew(double, b, 4 * (size_t)cap);
    }
    double h2 = m->area->allocation.height / 2.0, k = kx(m), W = m->area->allocation.width, H = m->area->allocation.height;
    double left = fmax(-5, W / 2 - 180 * k), right = fmin(W + 5, W / 2 + 180 * k);
    for (int t = -1; t <= 1; t++) {
        if (!seen(m, l, t)) continue;
        double x0 = shift_x(m, 360.0 * t);
        int n = 0;
        for (int i = 0; i < l->n; i++) {
            double x = x0 + l->xy[2 * i] * k, y = h2 - (l->xy[2 * i + 1] - m->lat0) * m->scale;
            if (n && i + 1 < l->n && fabs(x - a[2 * n - 2]) + fabs(y - a[2 * n - 1]) < 0.7 && fabsf(l->xy[2 * i]) < 179.999f) continue;
            a[2 * n] = x;
            a[2 * n++ + 1] = y;
        }
        n = cut(a, n, b, 0, left, 1);
        n = cut(b, n, a, 0, right, -1);
        n = cut(a, n, b, 1, -5, 1);
        n = cut(b, n, a, 1, H + 5, -1);
        for (int i = 0; i < n; i++)
            if (i) cairo_line_to(cr, a[2 * i], a[2 * i + 1]); else cairo_move_to(cr, a[0], a[1]);
        if (n) cairo_close_path(cr);
    }
}

static void draw_button(cairo_t *cr, double x, double y, int plus)
{
    cairo_rectangle(cr, x + 0.5, y + 0.5, BTN, BTN);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.9);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.45, 0.5, 0.6);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 2);
    cairo_move_to(cr, x + 6, y + BTN / 2.0 + 0.5);
    cairo_line_to(cr, x + BTN - 5, y + BTN / 2.0 + 0.5);
    if (plus) {
        cairo_move_to(cr, x + BTN / 2.0 + 0.5, y + 6);
        cairo_line_to(cr, x + BTN / 2.0 + 0.5, y + BTN - 5);
    }
    cairo_stroke(cr);
}

static void text(cairo_t *cr, GtkWidget *w, double x, double y, const char *s, double scale, int halo)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    PangoFontDescription *fd = pango_font_description_copy(w->style->font_desc);
    pango_font_description_set_size(fd, (int)(pango_font_description_get_size(fd) * scale));
    pango_layout_set_font_description(l, fd);
    pango_font_description_free(fd);
    pango_layout_set_text(l, s, -1);
    cairo_move_to(cr, x, y);
    if (halo) {
        cairo_save(cr);
        pango_cairo_layout_path(cr, l);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.85);
        cairo_set_line_width(cr, 3);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);   /* en inglete, la «M» saca puntas */
        cairo_stroke(cr);
        cairo_restore(cr);
        cairo_move_to(cr, x, y);
    }
    pango_cairo_show_layout(cr, l);
    cairo_new_path(cr);
    g_object_unref(l);
}

static void pin_mark(cairo_t *cr, double x, double y)
{
    cairo_new_path(cr);
    cairo_move_to(cr, x, y);
    cairo_curve_to(cr, x - 3, y - 7, x - 8, y - 11, x - 8, y - 17);
    cairo_arc(cr, x, y - 17, 8, M_PI, 2 * M_PI);
    cairo_curve_to(cr, x + 8, y - 11, x + 3, y - 7, x, y);
    cairo_set_source_rgb(cr, 0.85, 0.20, 0.18);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.45, 0.08, 0.08);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_arc(cr, x, y - 17, 3, 0, 2 * M_PI);
    cairo_fill(cr);
}

static gboolean on_expose(GtkWidget *w, GdkEventExpose *e, MapView *m)
{
    (void)e;
    int W = w->allocation.width, H = w->allocation.height;
    if (m->pending_span > 0) {
        m->scale = W / (m->pending_span * fmax(cos(m->lat0 * D), 0.2));
        m->pending_span = 0;
    }
    clamp(m);
    cairo_t *cr = gdk_cairo_create(w->window);
    int det = m->scale >= DETAIL_FROM;
    /* el mar y la tierra. De cerca, la tierra se rellena con la misma costa de 1:10m que se dibuja */
    cairo_set_source_rgb(cr, 0.80, 0.87, 0.94);
    cairo_paint(cr);
    load_world();
    if (det) load_detail();
    int near = det && ndetail, fine = near && !open_coast;
    const Line *land = fine ? detail : world;
    int nland = fine ? ndetail : nworld;
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    for (int k = 0; k < nland; k++)
        if (land[k].kind == (fine ? 'C' : 'L')) path_area(cr, m, &land[k]);
    cairo_set_source_rgb(cr, 0.96, 0.95, 0.91);
    cairo_fill(cr);
    if (!near) {
        for (int k = 0; k < nworld; k++) if (world[k].kind == 'L') path_line(cr, m, &world[k]);
        cairo_set_source_rgb(cr, 0.45, 0.55, 0.68);
        cairo_set_line_width(cr, 0.8);
        cairo_stroke(cr);
    }
    /* la grilla: cada 30°, 10°, 5°, 1° según el zoom */
    double step = m->scale < 2 ? 30 : m->scale < 8 ? 10 : m->scale < 30 ? 5 : m->scale < 120 ? 1 : 0.5;
    double la0, la1, lo0, lo1;
    mapview_bounds(m, &la0, &la1, &lo0, &lo1);
    cairo_set_source_rgba(cr, 0.35, 0.45, 0.6, 0.18);
    cairo_set_line_width(cr, 1);
    for (double la = ceil(la0 / step) * step; la <= la1; la += step) {
        double x, y;
        mapview_xy(m, la, m->lon0, &x, &y);
        cairo_move_to(cr, 0, floor(y) + 0.5);
        cairo_line_to(cr, W, floor(y) + 0.5);
    }
    for (double lo = ceil(lo0 / step) * step; lo <= lo1; lo += step) {
        double x, y;
        mapview_xy(m, m->lat0, lo, &x, &y);
        cairo_move_to(cr, floor(x) + 0.5, 0);
        cairo_line_to(cr, floor(x) + 0.5, H);
    }
    cairo_stroke(cr);
    if (!near) {
        for (int k = 0; k < nworld; k++) {
            if (world[k].kind == 'B') path_line(cr, m, &world[k]);
        }
        cairo_set_source_rgba(cr, 0.45, 0.45, 0.50, 0.55);
        cairo_set_line_width(cr, 0.7);
        cairo_stroke(cr);
    } else {
        static const struct { char k; double r, g, b, a, lw; } STY[] = {
            { 'A', 0.55, 0.55, 0.60, 0.55, 0.6 }, { 'B', 0.40, 0.40, 0.45, 0.85, 1.1 },
            { 'K', 0.35, 0.55, 0.80, 0.90, 0.9 }, { 'C', 0.30, 0.45, 0.65, 1.00, 1.1 },
        };
        for (size_t s = 0; s < G_N_ELEMENTS(STY); s++) {
            if (STY[s].k == 'K') {   /* los lagos, rellenos */
                for (int k = 0; k < ndetail; k++) if (detail[k].kind == 'K') path_area(cr, m, &detail[k]);
                cairo_set_source_rgb(cr, 0.80, 0.87, 0.94);
                cairo_fill(cr);
            }
            for (int k = 0; k < ndetail; k++) if (detail[k].kind == STY[s].k) path_line(cr, m, &detail[k]);
            cairo_set_source_rgba(cr, STY[s].r, STY[s].g, STY[s].b, STY[s].a);
            cairo_set_line_width(cr, STY[s].lw);
            cairo_stroke(cr);
        }
    }
    if (m->overlay) {
        cairo_save(cr);
        m->overlay(m, cr, m->overlay_data);
        cairo_restore(cr);
    }
    /* los pueblos: más chicos cuanto más cerca; sin pisar los nombres */
    if (det && ntowns) {
        int min_pop = m->scale < 14 ? 1000000 : m->scale < 30 ? 300000 : m->scale < 60 ? 80000 : m->scale < 120 ? 20000 : 0;
        enum { CW = 70, CH = 16 };
        int gw = W / CW + 1, gh = H / CH + 1;
        char *used = calloc((size_t)gw * gh, 1);
        /* de más a menos población: Natural Earth no viene ordenado; dos pasadas bastan para que ganen los grandes */
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < ntowns; i++) {
                const Town *t = &towns[i];
                if (t->pop < min_pop || (pass == 0 && t->pop < min_pop * 5 + 50000)) continue;
                double x, y;
                mapview_xy(m, t->lat, t->lon, &x, &y);
                if (x < -10 || x > W + 10 || y < -10 || y > H + 10) continue;
                int gx = (int)(x / CW), gy = (int)(y / CH);
                if (gx < 0 || gy < 0 || gx >= gw || gy >= gh || used[gy * gw + gx]) continue;
                used[gy * gw + gx] = 1;
                if (gx + 1 < gw) used[gy * gw + gx + 1] = 1;
                cairo_set_source_rgb(cr, 0.25, 0.25, 0.3);
                cairo_arc(cr, x, y, t->pop > 1000000 ? 3 : 2, 0, 2 * M_PI);
                cairo_fill(cr);
                text(cr, w, x + 4, y - 7, t->name, 0.75, 1);
            }
        free(used);
    }
    /* el sitio de siempre y el pin */
    double x, y;
    if (!isnan(m->home_lat)) {
        mapview_xy(m, m->home_lat, m->home_lon, &x, &y);
        cairo_set_source_rgb(cr, 0.15, 0.35, 0.75);
        cairo_set_line_width(cr, 2);
        cairo_arc(cr, x, y, 5, 0, 2 * M_PI);
        cairo_stroke(cr);
    }
    if (!isnan(m->pin_lat)) {
        mapview_xy(m, m->pin_lat, m->pin_lon, &x, &y);
        pin_mark(cr, x, y);
    }
    /* la escala, abajo a la izquierda */
    double km_px = 111.2 / m->scale, want = 100 * km_px;
    double nice = pow(10, floor(log10(want)));
    if (want / nice >= 5) nice *= 5;
    else if (want / nice >= 2) nice *= 2;
    double len = nice / km_px;
    cairo_set_source_rgb(cr, 0.2, 0.2, 0.25);
    cairo_set_line_width(cr, 2);
    cairo_move_to(cr, 10, H - 10);
    cairo_line_to(cr, 10 + len, H - 10);
    cairo_stroke(cr);
    char b[32];
    snprintf(b, sizeof b, nice >= 1 ? "%.0f km" : "%.1f km", nice);
    text(cr, w, 12, H - 27, b, 0.8, 1);
    draw_button(cr, W - BTN - 8, 8, 1);
    draw_button(cr, W - BTN - 8, 8 + BTN + 4, 0);
    if (night_mode) {
        cairo_set_operator(cr, CAIRO_OPERATOR_DIFFERENCE);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_paint(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_MULTIPLY);
        cairo_set_source_rgb(cr, 0.75, 0, 0);
        cairo_paint(cr);
    }
    cairo_destroy(cr);
    return TRUE;
}

static void zoom_at(MapView *m, double x, double y, double f)
{
    double la, lo;
    mapview_latlon(m, x, y, &la, &lo);
    m->scale *= f;
    clamp(m);
    /* que (la, lo) siga bajo el puntero */
    m->lat0 = la + (y - m->area->allocation.height / 2.0) / m->scale;
    m->lon0 = lo - (x - m->area->allocation.width / 2.0) / kx(m);
    clamp(m);
    gtk_widget_queue_draw(m->area);
}

static int in_button(MapView *m, double x, double y)
{
    int W = m->area->allocation.width;
    if (x < W - BTN - 8 || x > W - 8) return 0;
    if (y >= 8 && y <= 8 + BTN) return 1;
    if (y >= 12 + BTN && y <= 12 + 2 * BTN) return -1;
    return 0;
}

static gboolean on_press(GtkWidget *w, GdkEventButton *e, MapView *m)
{
    gtk_widget_grab_focus(w);
    if (e->button != 1) return FALSE;
    int b = in_button(m, e->x, e->y);
    if (b) {
        zoom_at(m, m->area->allocation.width / 2.0, m->area->allocation.height / 2.0, b > 0 ? 2.0 : 0.5);
        return TRUE;
    }
    m->pressing = 1;
    m->dragged = 0;
    m->px = e->x;
    m->py = e->y;
    m->plat = m->lat0;
    m->plon = m->lon0;
    return TRUE;
}

static gboolean on_motion(GtkWidget *w, GdkEventMotion *e, MapView *m)
{
    (void)w;
    if (!m->pressing) return FALSE;
    if (!m->dragged && hypot(e->x - m->px, e->y - m->py) < 4) return TRUE;
    m->dragged = 1;
    m->lat0 = m->plat + (e->y - m->py) / m->scale;
    m->lon0 = m->plon - (e->x - m->px) / kx(m);
    clamp(m);
    gtk_widget_queue_draw(m->area);
    return TRUE;
}

static gboolean on_release(GtkWidget *w, GdkEventButton *e, MapView *m)
{
    (void)w;
    if (e->button != 1 || !m->pressing) return FALSE;
    m->pressing = 0;
    if (!m->dragged) {
        double la, lo;
        mapview_latlon(m, e->x, e->y, &la, &lo);
        if (la < -90 || la > 90) return TRUE;
        m->pin_lat = la;
        m->pin_lon = lo;
        gtk_widget_queue_draw(m->area);
        if (m->picked) m->picked(m, la, lo, m->picked_data);
    }
    return TRUE;
}

static gboolean on_scroll(GtkWidget *w, GdkEventScroll *e, MapView *m)
{
    (void)w;
    if (e->direction == GDK_SCROLL_UP) zoom_at(m, e->x, e->y, 1.5);
    else if (e->direction == GDK_SCROLL_DOWN) zoom_at(m, e->x, e->y, 1 / 1.5);
    return TRUE;
}

static gboolean on_key(GtkWidget *w, GdkEventKey *e, MapView *m)
{
    (void)w;
    double cx = m->area->allocation.width / 2.0, cy = m->area->allocation.height / 2.0;
    switch (e->keyval) {
    case GDK_plus: case GDK_KP_Add: case GDK_equal: zoom_at(m, cx, cy, 1.5); return TRUE;
    case GDK_minus: case GDK_KP_Subtract: zoom_at(m, cx, cy, 1 / 1.5); return TRUE;
    default: return FALSE;
    }
}

static void on_destroy(GtkWidget *w, MapView *m)
{
    (void)w;
    g_free(m);
}

MapView *mapview_new(void)
{
    MapView *m = g_new0(MapView, 1);
    m->pin_lat = m->pin_lon = m->home_lat = m->home_lon = NAN;
    m->scale = 2;
    m->area = gtk_drawing_area_new();
    gtk_widget_set_can_focus(m->area, TRUE);
    gtk_widget_set_size_request(m->area, 320, 200);
    gtk_widget_add_events(m->area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
                                   GDK_SCROLL_MASK | GDK_KEY_PRESS_MASK);
    g_signal_connect(m->area, "expose-event", G_CALLBACK(on_expose), m);
    g_signal_connect(m->area, "button-press-event", G_CALLBACK(on_press), m);
    g_signal_connect(m->area, "button-release-event", G_CALLBACK(on_release), m);
    g_signal_connect(m->area, "motion-notify-event", G_CALLBACK(on_motion), m);
    g_signal_connect(m->area, "scroll-event", G_CALLBACK(on_scroll), m);
    g_signal_connect(m->area, "key-press-event", G_CALLBACK(on_key), m);
    g_signal_connect(m->area, "destroy", G_CALLBACK(on_destroy), m);
    gtk_widget_set_tooltip_text(m->area, _("Rueda o + y −: zoom · arrastrar: mover · clic: poner el pin"));
    return m;
}

GtkWidget *mapview_widget(MapView *m) { return m->area; }

void mapview_set_overlay(MapView *m, MapOverlay f, gpointer data) { m->overlay = f; m->overlay_data = data; }
void mapview_set_picked(MapView *m, MapPicked f, gpointer data) { m->picked = f; m->picked_data = data; }

void mapview_show(MapView *m, double lat, double lon, double span)
{
    m->lat0 = lat;
    m->lon0 = lon;
    if (m->area->allocation.width > 1 && gtk_widget_is_drawable(m->area)) {
        m->pending_span = 0;
        m->scale = m->area->allocation.width / (span * fmax(cos(lat * D), 0.2));
        clamp(m);
    } else m->pending_span = span;
    gtk_widget_queue_draw(m->area);
}

void mapview_set_pin(MapView *m, double lat, double lon)
{
    m->pin_lat = lat;
    m->pin_lon = lon;
    gtk_widget_queue_draw(m->area);
}

int mapview_pin(const MapView *m, double *lat, double *lon)
{
    if (isnan(m->pin_lat)) return 0;
    *lat = m->pin_lat;
    *lon = m->pin_lon;
    return 1;
}

void mapview_set_home(MapView *m, double lat, double lon)
{
    m->home_lat = lat;
    m->home_lon = lon;
    gtk_widget_queue_draw(m->area);
}

void mapview_redraw(MapView *m) { gtk_widget_queue_draw(m->area); }

/* ---------- enlazado con un formulario ---------- */
static int entry_num(GtkWidget *e, double *v)
{
    char *end;
    const char *t = gtk_entry_get_text(GTK_ENTRY(e));
    char *c = g_strdup(t);
    for (char *p = c; *p; p++) if (*p == ',') *p = '.';
    *v = strtod(c, &end);
    int ok = end != c && isfinite(*v);
    g_free(c);
    return ok;
}

static void on_bound_pick(MapView *m, double lat, double lon, gpointer data)
{
    (void)data;
    char b[32];
    m->syncing = 1;
    snprintf(b, sizeof b, "%.4f", lat);
    gtk_entry_set_text(GTK_ENTRY(m->e_lat), b);
    snprintf(b, sizeof b, "%.4f", lon);
    gtk_entry_set_text(GTK_ENTRY(m->e_lon), b);
    if (m->e_name) {
        const char *cur = gtk_entry_get_text(GTK_ENTRY(m->e_name));
        if (!cur[0] || !strcmp(cur, m->auto_name)) {
            double km;
            const char *t = mapview_nearest_town(lat, lon, 25, &km);
            if (t) {
                if (km < 3) snprintf(m->auto_name, sizeof m->auto_name, "%s", t);
                else snprintf(m->auto_name, sizeof m->auto_name, _("cerca de %s"), t);
            } else snprintf(m->auto_name, sizeof m->auto_name, "%.3f, %.3f", lat, lon);
            gtk_entry_set_text(GTK_ENTRY(m->e_name), m->auto_name);
        }
    }
    m->syncing = 0;
}

void mapview_sync_from_entries(MapView *m)
{
    double la, lo;
    if (!m->e_lat || !entry_num(m->e_lat, &la) || !entry_num(m->e_lon, &lo) || la < -90 || la > 90) return;
    if (lo > 180) lo -= 360;
    m->pin_lat = la;
    m->pin_lon = lo;
    /* si el pin quedó fuera de lo que se ve, llevarlo al centro */
    if (m->area->allocation.width > 1) {
        double x, y;
        mapview_xy(m, la, lo, &x, &y);
        if (x < 0 || y < 0 || x > m->area->allocation.width || y > m->area->allocation.height) {
            m->lat0 = la;
            m->lon0 = lo;
        }
    } else {
        m->lat0 = la;
        m->lon0 = lo;
    }
    gtk_widget_queue_draw(m->area);
}

static void on_bound_changed(GtkEditable *e, MapView *m)
{
    (void)e;
    if (!m->syncing) mapview_sync_from_entries(m);
}

void mapview_bind_entries(MapView *m, GtkWidget *lat, GtkWidget *lon, GtkWidget *name)
{
    m->e_lat = lat;
    m->e_lon = lon;
    m->e_name = name;
    m->picked = on_bound_pick;
    g_signal_connect(lat, "changed", G_CALLBACK(on_bound_changed), m);
    g_signal_connect(lon, "changed", G_CALLBACK(on_bound_changed), m);
}
