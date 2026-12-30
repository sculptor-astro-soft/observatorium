/* Observatorium — la noche que viene, el pronóstico hora por hora y el historial de un lugar.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/curve.h"
#include "../core/sastime.h"
#include "../core/skynight.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ textos */
static const char *WD[] = { NC_("día de la semana", "lun"), NC_("día de la semana", "mar"), NC_("día de la semana", "mié"),
    NC_("día de la semana", "jue"), NC_("día de la semana", "vie"), NC_("día de la semana", "sáb"), NC_("día de la semana", "dom") };

void fmt_local(const SasSite *s, double jd, const char *what, char *out, size_t n)
{
    if (isnan(jd)) { snprintf(out, n, "—"); return; }
    double lj = jd + site_offset(s, jd) / 24.0, sec;
    char hm[16];
    sas_fmt_hm(lj, hm, sizeof hm, 0);
    if (!strcmp(what, "hm")) { snprintf(out, n, "%s", hm); return; }
    int y, mo, d, h, mi;
    double r = lj + 0.5 / 1440;                     /* el mismo redondeo al minuto que la hora */
    sas_cal(r, &y, &mo, &d, &h, &mi, &sec);
    const char *wd = g_dpgettext2(NULL, "día de la semana", WD[(int)fmod(floor(r + 0.5), 7.0)]);
    if (!strcmp(what, "day")) snprintf(out, n, "%s %d/%d", wd, d, mo);
    else snprintf(out, n, "%s %d/%d %s", wd, d, mo, hm);
}

/* «0.56″», o «—» sin dato: dos decimales, porque los métodos difieren en centésimas. */
static void sec(char *out, size_t n, double v) { if (isnan(v)) snprintf(out, n, "—"); else snprintf(out, n, "%.2f″", v); }

/* La noche en dos renglones, para las fichas: los dos totales, cada uno con su nombre, y las nubes. De día el AXP no tiene
 * valor. Del servicio anterior, su seeing y la probabilidad de nublado, marcados. */
char *night_brief(const FcNight *n)
{
    char a[32], b[32];
    if (n->format < 2) {
        if (isnan(n->seeing)) return g_strdup(_("sin pronóstico"));
        return isnan(n->clear) ? g_strdup_printf(_("%.1f″ (servicio anterior)"), n->seeing)
                               : g_strdup_printf(_("%.1f″ · prob. nublado %.0f %% (servicio anterior)"), n->seeing, 100 * (1 - n->clear));
    }
    if (isnan(n->tmo) && isnan(n->taxp) && isnan(n->clouds)) return g_strdup(_("sin datos"));
    sec(a, sizeof a, n->tmo); sec(b, sizeof b, n->taxp);
    GString *g = g_string_new(NULL);
    if (isnan(n->taxp)) g_string_append_printf(g, _("seeing total† MO %s"), a);
    else g_string_append_printf(g, _("seeing total† MO %s · AXP %s"), a, b);
    if (!isnan(n->clouds)) g_string_append_printf(g, _("\nnubes %.0f %%"), n->clouds);
    return g_string_free(g, FALSE);
}

/* «†» si el campo es del GFS solo, según el mosaico. */
static const char *dag(const Forecast *f, const char *field) { return f && fc_gfs_only(f, field) ? "†" : ""; }

char *night_text(const Forecast *f, const FcNight *n, const SasSite *s, int markup)
{
    GString *g = g_string_new(NULL);
    const char *b = markup ? "<b>" : "", *e = markup ? "</b>" : "";
    if (n->format >= 2) {
        char v1[16], v2[16];
        /* primero los dos totales, cada uno con su nombre; después el desglose. Ninguno es «el» seeing */
        sec(v1, sizeof v1, n->tmo); sec(v2, sizeof v2, n->taxp);
        g_string_append_printf(g, _("Seeing total, con la capa de suelo%s: Monin-Obukhov %s%s%s · AXP %s%s%s\n"), dag(f, "seeing_total_mo"), b, v1, e, b, v2, e);
        if (isnan(n->taxp)) g_string_append(g, _("El AXP es un modelo nocturno: de día no tiene valor.\n"));
        sec(v1, sizeof v1, n->vt); sec(v2, sizeof v2, n->hm);
        g_string_append_printf(g, _("Seeing de la atmósfera libre: Vernin-Tatarski %s%s%s · HMNSP99 %s%s%s\n"), b, v1, e, b, v2, e);
        sec(v1, sizeof v1, n->gmo); sec(v2, sizeof v2, n->gaxp);
        g_string_append_printf(g, _("La capa de suelo sola%s: Monin-Obukhov %s · AXP %s\n"), dag(f, "seeing_suelo_mo"), v1, v2);
        if (!isnan(n->vt_sd) || !isnan(n->hm_sd))
            g_string_append_printf(g, _("Dispersión entre modelos: Vernin-Tatarski ± %.2f″ · HMNSP99 ± %.2f″ (no es una barra de error)\n"),
                                   n->vt_sd, n->hm_sd);
        if (!isnan(n->clouds)) {
            g_string_append_printf(g, _("Cielo cubierto por nubes, en promedio: %s%.0f %%%s"), b, n->clouds, e);
            if (!isnan(n->clouds_sd)) g_string_append_printf(g, _(" ± %.0f entre modelos"), n->clouds_sd);
            g_string_append_c(g, '\n');
        }
        /* con su nombre y su unidad: no es la transparencia, y el servicio no calcula extinción */
        if (!isnan(n->water)) g_string_append_printf(g, _("Agua precipitable: %.0f mm\n"), n->water);
        if (!isnan(n->li))
            g_string_append_printf(g, n->unstable == 2 ? _("Lifted index%s: %s%.1f K%s, aire inestable (−3 K o menos)\n") :
                                   n->unstable == 1 ? _("Lifted index%s: %s%.1f K%s, aire algo inestable (de 0 a −3 K)\n") :
                                   _("Lifted index%s: %s%.1f K%s, aire estable\n"), dag(f, "lftx"), b, n->li, e);
        g_string_append(g, _("Pronóstico numérico, no una medición. El seeing no está calibrado.\n"));
    } else {
        g_string_append(g, _("Pronóstico del servicio anterior\n"));
        if (!isnan(n->seeing)) {
            g_string_append_printf(g, _("Seeing: %s%.1f″%s"), b, n->seeing, e);
            if (!isnan(n->see_lo) && !isnan(n->see_hi))
                g_string_append_printf(g, n->bar_cal ? _(" (%.1f a %.1f″)") : _(" (%.1f a %.1f″, barra provisoria)"), n->see_lo, n->see_hi);
            g_string_append_c(g, '\n');
        }
        if (!isnan(n->clear)) g_string_append_printf(g, _("Probabilidad de nublado: %s%.0f %%%s\n"), b, 100 * (1 - n->clear), e);
        if (!isnan(n->clouds)) g_string_append_printf(g, _("Cielo cubierto por nubes: %s%.0f %%%s, en promedio\n"), b, n->clouds, e);
        if (n->transp_cat) {
            g_string_append_printf(g, _("Transparencia: %s%d/8%s, %s"), b, n->transp_cat, e, _(fc_transp_name(n->transp_cat)));
            if (!isnan(n->transp)) g_string_append_printf(g, _(" (%.2f mag por masa de aire)"), n->transp);
            g_string_append_c(g, '\n');
        }
        if (n->unstable) {
            g_string_append_printf(g, "%s%s%s", b, n->unstable == 2 ? _("Atmósfera muy inestable") : _("Atmósfera inestable"), e);
            if (!isnan(n->li)) g_string_append_printf(g, _(" · lifted index %.1f K"), n->li);
            if (!isnan(n->cape)) g_string_append_printf(g, _(" · CAPE %.0f J/kg"), n->cape);
            g_string_append(g, _(": pueden crecer nubes de tormenta\n"));
        }
        if (n->single) g_string_append(g, _("Hay horas con un solo modelo: no es más certeza, no hay con qué comparar\n"));
    }
    if (g->len && g->str[g->len - 1] == '\n') g_string_truncate(g, g->len - 1);
    (void)s;
    return g_string_free(g, FALSE);
}

char *sky_text(const FcSky *k)
{
    if (isnan(k->mag)) return g_strdup(_("El pronóstico no trae el brillo de cielo de este lugar"));
    int b = fc_bortle(k->mag);
    GString *g = g_string_new(NULL);
    g_string_append_printf(g, _("%.*f mag/arcsec² en el cenit · Bortle %s, %s"), fc_mag_digits(k->mag), k->mag, fc_bortle_class(b), _(fc_bortle_name(b)));
    if (!isnan(k->trend))
        g_string_append_printf(g, k->trend > 0.1 ? _("\nMejora: %+.2f mag/arcsec² por año") : k->trend < -0.1 ?
                               _("\nEmpeora: %+.2f mag/arcsec² por año") : _("\nEstable: %+.2f mag/arcsec² por año"), k->trend);
    if (k->year) g_string_append_printf(g, _("\nMapa del VIIRS de %d"), k->year);
    if (k->provisional) g_string_append(g, _(" (provisorio)"));
    return g_string_free(g, FALSE);
}

static char *age_text(const Forecast *f)
{
    double h = (sas_jd_now() - f->cycle_jd) * 24;
    char day[32];
    sas_fmt_iso(f->cycle_jd, day, sizeof day, ' ');
    return h < 48 ? g_strdup_printf(_("Pronóstico calculado con los datos de las %s UTC, de hace %.0f h"), day, h)
                  : g_strdup_printf(_("Pronóstico calculado con los datos de las %s UTC, de hace %.0f días"), day, h / 24);
}

/* ------------------------------------------------------------------ miniatura de un lugar */
GdkPixbuf *place_thumb(const SasSite *s, const Forecast *f, int night)
{
    const int W = 44, H = 34;
    double mag = f && !isnan(f->sky.mag) ? f->sky.mag : s->sqm > 0 ? s->sqm : NAN;
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
    cairo_t *cr = cairo_create(sf);
    /* el color del cielo: de azul noche a anaranjado de ciudad */
    double t = isnan(mag) ? 0 : fmin(1, fmax(0, (21.9 - mag) / 4.4));
    cairo_pattern_t *p = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(p, 0, 0.04 + 0.22 * t, 0.07 + 0.14 * t, 0.15 + 0.06 * t);
    cairo_pattern_add_color_stop_rgb(p, 1, 0.09 + 0.75 * t, 0.14 + 0.36 * t, 0.26 - 0.06 * t);
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);
    unsigned r = g_str_hash(s->id[0] ? s->id : s->name);
    int stars = (int)(26 * (1 - t)) + 3;
    for (int i = 0; i < stars; i++) {
        r = r * 1103515245u + 12345u; double x = (r >> 16) % (unsigned)W;
        r = r * 1103515245u + 12345u; double y = (r >> 16) % (unsigned)(H - 8);
        cairo_set_source_rgba(cr, 0.95, 0.9, 0.78, 0.4 + ((r >> 8) % 60) / 100.0);
        cairo_rectangle(cr, x, y, 1, 1);
        cairo_fill(cr);
    }
    cairo_set_source_rgb(cr, 0.02, 0.03, 0.05);
    cairo_rectangle(cr, 0, H - 7, W, 7);
    cairo_fill(cr);
    cairo_arc(cr, W - 11, H - 7, 5, M_PI, 2 * M_PI);         /* la cúpula */
    cairo_fill(cr);
    double bortle = s->bortle > 0 ? s->bortle : 0;
    if (!isnan(mag) || bortle > 0) {
        char b[24];
        if (!isnan(mag)) snprintf(b, sizeof b, "B %s", fc_bortle_class(fc_bortle(mag)));
        else snprintf(b, sizeof b, "B %g", bortle);
        cairo_select_font_face(cr, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 9);
        cairo_set_source_rgb(cr, 1, 0.9, 0.6);
        cairo_move_to(cr, 3, 11);
        cairo_show_text(cr, b);
    }
    if (night) {        /* todo por un vidrio rojo */
        cairo_set_operator(cr, CAIRO_OPERATOR_MULTIPLY);
        cairo_set_source_rgb(cr, 0.7, 0, 0);
        cairo_paint(cr);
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
    return pb;
}

/* ------------------------------------------------------------------ el gráfico del seeing */
typedef struct { double r, g, b; } Rgb;

static void put_text(cairo_t *cr, GtkWidget *w, double x, double y, double ax, const char *s, int small)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    char *m = g_markup_printf_escaped(small ? "<small>%s</small>" : "%s", s);
    pango_layout_set_markup(l, m, -1);
    g_free(m);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_move_to(cr, floor(x - ax * tw), floor(y - th / 2.0));
    pango_cairo_show_layout(cr, l);
    g_object_unref(l);
}

/* Como put_text, más chico: dos renglones en una celda. */
static void put_tiny(cairo_t *cr, GtkWidget *w, double x, double y, double ax, const char *s)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    char *m = g_markup_printf_escaped("<span size=\"x-small\">%s</span>", s);
    pango_layout_set_markup(l, m, -1);
    g_free(m);
    int tw, th;
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_move_to(cr, floor(x - ax * tw), floor(y - th / 2.0));
    pango_cairo_show_layout(cr, l);
    g_object_unref(l);
}

static int text_width(GtkWidget *w, const char *s)
{
    int tw;
    char *m = g_markup_printf_escaped("<small>%s</small>", s);
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    pango_layout_set_markup(l, m, -1);
    pango_layout_get_pixel_size(l, &tw, NULL);
    g_object_unref(l);
    g_free(m);
    return tw;
}

/* Una referencia: la muestra sobre un fondo de cielo y su nombre. kind: 0 la curva con su franja, 1 la de la Luna,
 * 2 las verticales, 3 una curva llena sin franja, 4 una curva a trazos sin franja. Devuelve dónde termina. */
static double put_key(cairo_t *cr, GtkWidget *w, double x, double y, int kind, Rgb fill, Rgb line, Rgb back, const char *name)
{
    static const double DASH[2] = { 5, 3 };
    x = floor(x);
    y = floor(y);
    cairo_set_source_rgb(cr, back.r, back.g, back.b);
    cairo_rectangle(cr, x, y - 6, 24, 12);
    cairo_fill(cr);
    if (kind == 0) {
        cairo_set_source_rgba(cr, fill.r, fill.g, fill.b, 0.5);
        cairo_rectangle(cr, x, y - 4, 24, 8);
        cairo_fill(cr);
    }
    cairo_set_source_rgb(cr, line.r, line.g, line.b);
    if (kind == 2) cairo_set_source_rgb(cr, fill.r, fill.g, fill.b);
    cairo_set_line_width(cr, kind == 0 || kind >= 3 ? 2.2 : kind == 1 ? 1.4 : 1);
    if (kind == 1 || kind == 4) cairo_set_dash(cr, DASH, 2, 0);
    if (kind != 2) { cairo_move_to(cr, x + 1, y); cairo_line_to(cr, x + 23, y); }
    else for (int i = 0; i < 3; i++) { cairo_move_to(cr, x + 6.5 + 5 * i, y - 6); cairo_line_to(cr, x + 6.5 + 5 * i, y + 6); }
    cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
    if (back.r == 0.05 && back.g == 0) cairo_set_source_rgb(cr, 0.7, 0, 0);     /* de noche */
    else cairo_set_source_rgb(cr, 0.1, 0.1, 0.15);
    put_text(cr, w, x + 29, y, 0, name, 1);
    return x + 29 + text_width(w, name);
}

/* El color del cielo según la altura del Sol, en cinco tonos: celeste hasta que se pone, uno por cada crepúsculo y casi
 * negro en la noche cerrada. Cada cambio cae justo en su raya. En la visión nocturna, lo mismo en rojo. */
static Rgb sky_color(double alt, int nv)
{
    static const Rgb STEP[5] = { { 0.62, 0.79, 0.93 }, { 0.40, 0.55, 0.76 }, { 0.22, 0.32, 0.54 }, { 0.11, 0.16, 0.32 }, { 0.03, 0.04, 0.10 } };
    Rgb c = STEP[sn_light(alt)];
    return nv ? (Rgb){ 0.02 + 0.22 * c.g, 0, 0 } : c;
}

/* Una capa de nubes: oscuro sin nubes y blanco cuando está todo tapado, en seis tonos (de 20 en 20 %) para que se note
 * cada cambio. */
static void set_cloud(cairo_t *cr, double pc, int nv)
{
    double f = floor(fmin(1, fmax(0, pc / 100)) * 5 + 0.5) / 5;
    if (nv) cairo_set_source_rgb(cr, 0.08 + 0.72 * f, 0, 0);
    else cairo_set_source_rgb(cr, 0.07 + 0.92 * f, 0.10 + 0.89 * f, 0.21 + 0.78 * f);
}

static int layer(const FcHour *h, int k) { return k == 0 ? h->high : k == 1 ? h->mid : h->low; }

/* Un texto chico que empieza en x, con un borde que lo separa del fondo. Con cr NULL, solo lo mide. */
static int put_note(cairo_t *cr, GtkWidget *w, double x, double y, const char *s, Rgb ink, Rgb halo)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    char *m = g_markup_printf_escaped("<span size=\"x-small\">%s</span>", s);
    int tw, th;
    pango_layout_set_markup(l, m, -1);
    g_free(m);
    pango_layout_get_pixel_size(l, &tw, &th);
    if (cr) {
        cairo_new_path(cr);
        cairo_move_to(cr, floor(x), floor(y - th / 2.0));
        pango_cairo_layout_path(cr, l);
        cairo_set_source_rgba(cr, halo.r, halo.g, halo.b, 0.75);
        cairo_set_line_width(cr, 3);
        cairo_stroke(cr);
        cairo_set_source_rgb(cr, ink.r, ink.g, ink.b);
        cairo_move_to(cr, floor(x), floor(y - th / 2.0));
        pango_cairo_show_layout(cr, l);
    }
    g_object_unref(l);
    return tw;
}

/* Los rótulos verticales, cada uno en su propia raya: se leen de abajo hacia arriba, con la hora primero. */
typedef struct { double x, top; } VNote;
typedef struct { VNote v[24]; int n; } VNotes;

/* Escribe s a lo largo de la vertical de x, desde el pie; la raya (si line) se corta donde está el texto. Si otro rótulo está
 * muy cerca, uno que no tiene raya se corre al costado; si no, va arriba del otro. */
static void put_vertical(cairo_t *cr, GtkWidget *w, VNotes *q, double x, const char *s, int line, double alpha, double L, double R, double T, double B, Rgb ink, Rgb halo)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, NULL);
    char *m = g_markup_printf_escaped("<span size=\"x-small\">%s</span>", s ? s : "");
    int tw, th;
    pango_layout_set_markup(l, m, -1);
    g_free(m);
    pango_layout_get_pixel_size(l, &tw, &th);
    x = floor(x) + 0.5;
    double at = x, y = B - 5;
    static const double TRY[3] = { 0, -13, 13 };
    int k = 0, hit = 1;
    for (; k < (line ? 1 : 3) && hit; k++) {
        hit = x + TRY[k] < L + 6 || x + TRY[k] > R - 6;
        for (int i = 0; i < q->n; i++) hit |= fabs(q->v[i].x - x - TRY[k]) < 12;
        if (!hit) at = x + TRY[k];
    }
    if (hit) for (int i = 0; i < q->n; i++) if (fabs(q->v[i].x - at) < 12) y = fmin(y, q->v[i].top - 8);
    int fits = s && y - tw > T + 18 && at > L + 5 && at < R - 5;
    if (line) {
        cairo_set_source_rgba(cr, ink.r, ink.g, ink.b, alpha);
        cairo_set_line_width(cr, 1);
        cairo_move_to(cr, x, T);
        cairo_line_to(cr, x, fits ? y - tw - 3 : B);
        if (fits) { cairo_move_to(cr, x, y + 2); cairo_line_to(cr, x, B); }
        cairo_stroke(cr);
    }
    if (fits) {
        cairo_save(cr);
        cairo_translate(cr, floor(at - th / 2.0), y);
        cairo_rotate(cr, -M_PI / 2);
        cairo_move_to(cr, 0, 0);
        pango_cairo_layout_path(cr, l);
        cairo_set_source_rgba(cr, halo.r, halo.g, halo.b, 0.7);
        cairo_set_line_width(cr, 3);
        cairo_stroke(cr);
        cairo_set_source_rgb(cr, ink.r, ink.g, ink.b);
        cairo_move_to(cr, 0, 0);
        pango_cairo_show_layout(cr, l);
        cairo_restore(cr);
        cairo_new_path(cr);
        if (q->n < 24) q->v[q->n++] = (VNote){ at, y - tw };
    }
    g_object_unref(l);
}

/* El Sol en el horizonte y los tres crepúsculos de cada noche, y las salidas y puestas de la Luna, cada uno con su hora. */
static void draw_verticals(cairo_t *cr, GtkWidget *w, const SasSite *s, double t0, double t1, double L, double R, double T, double B, int labels, int nv, Rgb moon, Rgb dark)
{
    static const char *const NAME[8] = { N_("puesta"), N_("civil"), N_("náutico"), N_("astronómico"), N_("astronómico"), N_("náutico"), N_("civil"), N_("salida") };
    VNotes q = { { { 0, 0 } }, 0 };
    char h[16], t[64];
    for (int pass = 0; pass < 2; pass++)            /* la Luna después: se acomoda entre las rayas */
        for (double d = floor(t0) - 1; d <= t1 + 1; d++) {
            SkyNight k;
            sn_night(d + 0.5 - s->lon / 360, s->lat, s->lon, &k);
            const double sun[8] = { k.sunset, k.civil[0], k.nautical[0], k.dusk, k.dawn, k.nautical[1], k.civil[1], k.sunrise }, mo[2] = { k.moonrise, k.moonset };
            for (int i = 0; i < (pass ? 2 : 8); i++) {
                double at = pass ? mo[i] : sun[i];
                if (isnan(at) || at < t0 || at > t1) continue;
                double x = L + (R - L) * (at - t0) / (t1 - t0);
                fmt_local(s, at, "hm", h, sizeof h);
                snprintf(t, sizeof t, "%s %s", h, pass ? (i ? _("se pone la Luna") : _("sale la Luna")) : _(NAME[i]));
                if (pass) { if (labels) put_vertical(cr, w, &q, x, t, 0, 0, L, R, T, B, moon, dark); }
                else put_vertical(cr, w, &q, x, labels ? t : NULL, 1, i == 0 || i == 7 ? 0.95 : 0.55, L, R, T, B, nv ? moon : (Rgb){ 1, 1, 1 }, dark);
            }
        }
}

/* Una nube, de unos 16 × 13 píxeles por s; la misma de Ephemerides. */
static void cloud_shape(cairo_t *cr, double x, double y, double s)
{
    cairo_new_path(cr);
    cairo_arc(cr, x + 5 * s, y + 9 * s, 3.2 * s, 0, 2 * M_PI);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + 9 * s, y + 7 * s, 4.2 * s, 0, 2 * M_PI);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + 13 * s, y + 9.5 * s, 3 * s, 0, 2 * M_PI);
    cairo_new_sub_path(cr);
    cairo_rectangle(cr, x + 5 * s, y + 9 * s, 8 * s, 3.5 * s);
    cairo_fill(cr);
}

/* Las tareas: una raya dorada a su hora, con el nombre en una banderita; las hechas, apagadas. */
static void draw_tasks(cairo_t *cr, GtkWidget *w, App *a, const SasSite *s, double t0, double t1, double L, double R, double T, double B)
{
    int nv = a->st.night;
    double busy[4] = { -1, -1, -1, -1 };
    for (int i = 0; i < a->tasks.n; i++) {
        const Task *t = &a->tasks.t[i];
        double jd = log_jd(t->time), x = floor(L + (R - L) * (jd - t0) / (t1 - t0)) + 0.5;
        if (!task_shown(t) || x < L || x > R) continue;
        char h[16], b[200];
        int k = 0;
        double al = t->done ? 0.5 : 1;
        Rgb gold = nv ? (Rgb){ 1, 0.25, 0.2 } : (Rgb){ 1, 0.80, 0.25 }, back = nv ? (Rgb){ 0.12, 0, 0 } : (Rgb){ 0.12, 0.10, 0.04 };
        fmt_local(s, jd, "hm", h, sizeof h);
        snprintf(b, sizeof b, "%s%s %s", t->done ? "✓ " : "", h, t->text);
        int tw = put_note(NULL, w, 0, 0, b, gold, back);
        int left = x + tw + 10 > R;                         /* cerca del borde derecho, hacia el otro lado */
        double x0 = left ? x - tw - 9 : x;
        while (k < 3 && busy[k] > x0) k++;
        busy[k] = x0 + tw + 14;
        double y = T + 26 + 15 * k;
        cairo_set_line_width(cr, 2);
        cairo_set_source_rgba(cr, gold.r, gold.g, gold.b, al);
        cairo_move_to(cr, x, y - 7);
        cairo_line_to(cr, x, B);
        cairo_stroke(cr);
        cairo_set_source_rgba(cr, back.r, back.g, back.b, 0.85 * al);
        cairo_rectangle(cr, x0, y - 7, tw + 9, 14);
        cairo_fill_preserve(cr);
        cairo_set_line_width(cr, 1);
        cairo_set_source_rgba(cr, gold.r, gold.g, gold.b, al);
        cairo_stroke(cr);
        put_note(cr, w, x0 + 5, y, b, t->done ? (Rgb){ gold.r * 0.75, gold.g * 0.75, gold.b * 0.75 } : gold, back);
    }
}

#define G_LEFT 72
#define G_RIGHT 38
#define G_TOP (all ? 62 : 44)                  /* tres renglones de referencias en Pronóstico, dos en Esta noche */
#define G_ROW (all ? 15 : 21)                   /* el alto de cada capa de nubes */
#define G_BELOW (3 * (G_ROW + 1) + 48)          /* las capas, las horas y la referencia */

/* Esta noche en el gráfico: desde dos horas y media antes de la puesta hasta dos después de la salida del Sol. */
static void night_span(const SasSite *s, double now, double *t0, double *t1)
{
    SkyNight k;
    sn_night(now, s->lat, s->lon, &k);
    double mid = floor(now + s->lon / 360) + 0.5 - s->lon / 360;
    if (isnan(k.sunset) || isnan(k.sunrise)) { *t0 = mid - 0.4; *t1 = mid + 0.4; return; }     /* cerca de los polos */
    *t0 = k.sunset - 2.5 / 24;
    *t1 = k.sunrise + 2.0 / 24;
}

/* El seeing sobre el color del cielo, los crepúsculos y la altura de la Luna; abajo, las tres capas de nubes.
 * Formato 2: cuatro curvas, cada método con la suya (libres en el color de la curva, VT llena y HMNSP99 a trazos;
 * totales en el segundo color, MO llena y AXP a trazos, que de día no tiene valor y se corta), y la dispersión entre
 * modelos de VT como franja. Formato 1 (el servicio anterior): su seeing y su barra.
 * all: todo el pronóstico; si no, esta noche, con sus tareas. */
static gboolean draw_graph(GtkWidget *w, GdkEventExpose *ev, App *a)
{
    int all = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "all"));
    cairo_t *cr = gdk_cairo_create(w->window);
    gdk_cairo_rectangle(cr, &ev->area);
    cairo_clip(cr);
    int W = w->allocation.width, H = w->allocation.height, nv = a->st.night;
    Rgb bg = nv ? (Rgb){ 0.03, 0, 0 } : (Rgb){ 1, 1, 1 }, ink = nv ? (Rgb){ 0.7, 0, 0 } : (Rgb){ 0.1, 0.1, 0.15 },
        line = nv ? (Rgb){ 1, 0.15, 0.1 } : (Rgb){ 1, 0.55, 0.05 }, band = nv ? (Rgb){ 0.6, 0, 0 } : (Rgb){ 1, 0.80, 0.40 },
        moon = nv ? (Rgb){ 0.8, 0, 0 } : (Rgb){ 1, 0.98, 0.80 }, dark = nv ? (Rgb){ 0.05, 0, 0 } : (Rgb){ 0.05, 0.07, 0.15 },
        line2 = nv ? (Rgb){ 0.75, 0.05, 0.05 } : (Rgb){ 0.20, 0.45, 0.95 };
#define SET(c) cairo_set_source_rgb(cr, (c).r, (c).g, (c).b)
    SET(bg);
    cairo_paint(cr);
    const Forecast *f = &a->fc;
    int n = a->has_fc ? f->nhours : 0;
    if (a->cur < 0 || (all && !n)) { cairo_destroy(cr); return TRUE; }
    const SasSite *s = &a->st.profile.sites[a->cur];
    double now = sas_jd_now(), t0, t1;
    if (all) { t0 = f->h[0].jd; t1 = f->h[n - 1].jd; }
    else night_span(s, now, &t0, &t1);
    if (!(t1 > t0)) { cairo_destroy(cr); return TRUE; }
    double L = G_LEFT, R = W - G_RIGHT, T = G_TOP, B = H - G_BELOW, top = 1, top_day = 1;
    int nights = 0;
    int two = f->format >= 2;
    /* las curvas y la franja: formato 2, VT, HMNSP99, total MO y total AXP, con VT ± su dispersión; formato 1, su
     * seeing con la barra */
    double *jd = g_new(double, 13 * n + 1), *v[4], *m[4], *lo = jd + 9 * n, *hi = jd + 10 * n, *mlo = jd + 11 * n, *mhi = jd + 12 * n;
    for (int k = 0; k < 4; k++) { v[k] = jd + (1 + k) * n; m[k] = jd + (5 + k) * n; }
    for (int i = 0; i < n; i++) {
        const FcHour *h = &f->h[i];
        jd[i] = h->jd;
        if (two) {
            /* en «Esta noche», de un vistazo, solo los dos totales; en Pronóstico, también la atmósfera libre */
            v[0][i] = all ? h->vt : NAN; v[1][i] = all ? h->hm : NAN; v[2][i] = h->tmo; v[3][i] = h->taxp;
            lo[i] = !all || isnan(h->vt_sd) ? NAN : h->vt - h->vt_sd; hi[i] = !all || isnan(h->vt_sd) ? NAN : h->vt + h->vt_sd;
        } else {
            v[0][i] = h->seeing; v[1][i] = v[2][i] = v[3][i] = NAN; lo[i] = h->see_lo; hi[i] = h->see_hi;
        }
        if (h->jd >= t0 - 0.13 && h->jd <= t1 + 0.13)
            for (int k = 0; k < 4; k++) {
                double y = k == 0 && !isnan(hi[i]) ? hi[i] : v[k][i];
                if (y > top_day) top_day = y;
                if (h->night && !isnan(y)) { nights = 1; if (y > top) top = y; }
            }
    }
    /* la escala es la de la noche; lo que de día se sale va con una flecha y su valor */
    if (!nights) top = top_day;
    top = ceil(top * 2 + 0.3) / 2;
#define X(t) (L + (R - L) * ((t) - t0) / (t1 - t0))
#define TIME(x) (t0 + ((x) - L) / (R - L) * (t1 - t0))
#define Y(v) (B - (B - T) * (v) / top)
#define YA(deg) (B - (B - T) * (deg) / 90)
    /* el cielo, columna por columna; y el nombre de cada noche y cada día donde entre */
    int light0 = -1;
    double from = L;
    for (int x = (int)L; x <= (int)R; x++) {
        double alt = sn_sun_alt(TIME(x), s->lat, s->lon);
        Rgb c = sky_color(alt, nv);
        SET(c);
        cairo_rectangle(cr, x, T, 1, B - T);
        cairo_fill(cr);
        int day = sn_light(alt) == SN_DAY;
        if (day != light0 || x == (int)R) {
            if (light0 >= 0 && x - from > 46) {
                if (nv) cairo_set_source_rgb(cr, 0.75, 0, 0);
                else if (light0) cairo_set_source_rgb(cr, 0.10, 0.20, 0.36);
                else cairo_set_source_rgb(cr, 0.85, 0.88, 1);
                put_text(cr, w, (from + x) / 2, T + 9, 0.5, light0 ? _("día") : _("noche"), 1);
            }
            light0 = day;
            from = x;
        }
    }
    cairo_set_line_width(cr, 1);
    for (double v = 0; v <= top + 0.01; v += top > 2.5 ? 1 : 0.5) {
        cairo_set_source_rgba(cr, nv ? 0.6 : 0.6, nv ? 0 : 0.66, nv ? 0 : 0.78, 0.28);
        cairo_move_to(cr, L, floor(Y(v)) + 0.5);
        cairo_line_to(cr, R, floor(Y(v)) + 0.5);
        cairo_stroke(cr);
        char b[16];
        snprintf(b, sizeof b, "%.1f″", v);
        SET(ink);
        put_text(cr, w, L - 5, Y(v), 1, b, 1);
    }
    for (int d = 0; d <= 90; d += 30) {             /* la escala de la Luna, a la derecha */
        char b[16];
        snprintf(b, sizeof b, "%d°", d);
        SET(ink);
        cairo_move_to(cr, R, floor(YA(d)) + 0.5);
        cairo_line_to(cr, R + 4, floor(YA(d)) + 0.5);
        cairo_stroke(cr);
        put_text(cr, w, R + 7, YA(d), 0, b, 1);
    }
    /* las horas locales redondas, cada 6 en todo el pronóstico y cada 1 o 2 en la noche; a medianoche el día */
    double off = site_offset(s, t0) / 24, hy = B + 6 + 3 * (G_ROW + 1) + 9, pxh = (R - L) / (t1 - t0) / 24;
    int per = all ? 4 : pxh > 46 ? 24 : 12;
    double last_x = -100;
    for (double k = ceil((t0 + off - 0.5) * per - 1e-6); k / per + 0.5 - off <= t1; k++) {
        double t = k / per + 0.5 - off, x = X(t);
        char b[48];
        int midnight = fabs(remainder(k / per, 1)) < 0.01;
        fmt_local(s, t, midnight ? "day" : "hm", b, sizeof b);
        cairo_set_source_rgba(cr, nv ? 0.6 : 0.6, nv ? 0 : 0.66, nv ? 0 : 0.78, midnight ? 0.6 : 0.22);
        cairo_move_to(cr, floor(x) + 0.5, T);
        cairo_line_to(cr, floor(x) + 0.5, B);
        cairo_stroke(cr);
        if (x - last_x > (all ? 52 : 40) && x > L + 12 && x < R - 16) { SET(ink); put_text(cr, w, x, hy, 0.5, b, 1); last_x = x; }
    }
    cairo_save(cr);
    cairo_rectangle(cr, L, T, R - L, H);
    cairo_clip(cr);
    /* la franja, suave pero sin salirse de los datos (curve.h) */
    for (int k = 0; k < 4; k++) curve_slopes(jd, v[k], n, m[k]);
    curve_slopes(jd, lo, n, mlo);
    curve_slopes(jd, hi, n, mhi);
    cairo_set_source_rgba(cr, band.r, band.g, band.b, nv ? 0.45 : 0.42);
    for (int x = (int)L; x <= (int)R; x++) {
        double a0 = curve_at(jd, lo, mlo, n, TIME(x)), a1 = curve_at(jd, hi, mhi, n, TIME(x));
        if (!isnan(a0) && !isnan(a1)) cairo_rectangle(cr, x, Y(a1), 1, Y(a0) - Y(a1));
    }
    cairo_fill(cr);
    /* la Luna, mientras está sobre el horizonte */
    for (int pass = 0; pass < 2; pass++) {
        static const double DASH[2] = { 5, 3 };
        int pen = 0;
        cairo_new_path(cr);
        for (double x = L; x <= R; x += 3) {
            double alt = sn_moon_alt(TIME(x), s->lat, s->lon);
            if (alt < 0) { pen = 0; continue; }
            if (pen) cairo_line_to(cr, x, YA(alt)); else cairo_move_to(cr, x, YA(alt));
            pen = 1;
        }
        if (pass) cairo_set_source_rgba(cr, moon.r, moon.g, moon.b, 0.75); else cairo_set_source_rgba(cr, dark.r, dark.g, dark.b, 0.25);
        cairo_set_line_width(cr, pass ? 1.1 : 2.4);
        cairo_set_dash(cr, DASH, 2, 0);
        cairo_stroke(cr);
        cairo_set_dash(cr, NULL, 0, 0);
    }
    /* las curvas: primero los totales, encima las libres; un NAN las corta (no se rellena) */
    static const double DASH[2] = { 6, 3 };
    for (int k = 3; k >= 0; k--) {
        for (int pass = 0; pass < 2; pass++) {
            int pen = 0;
            cairo_new_path(cr);
            for (int x = (int)L; x <= (int)R; x++) {
                double y = curve_at(jd, v[k], m[k], n, TIME(x));
                if (isnan(y)) { pen = 0; continue; }
                if (pen) cairo_line_to(cr, x, Y(y)); else cairo_move_to(cr, x, Y(y));
                pen = 1;
            }
            Rgb c = k < 2 ? line : line2;
            if (pass) SET(c); else cairo_set_source_rgba(cr, dark.r, dark.g, dark.b, 0.5);
            cairo_set_line_width(cr, pass ? 2.2 : 4);
            if (k % 2) cairo_set_dash(cr, DASH, 2, 0);
            cairo_stroke(cr);
            cairo_set_dash(cr, NULL, 0, 0);
        }
        for (int i = 0; i < n && k % 2 == 0; i++) {     /* los datos de las curvas llenas, uno cada tres horas */
            if (isnan(v[k][i])) continue;
            cairo_new_path(cr);
            cairo_arc(cr, X(jd[i]), Y(v[k][i]), all ? 1.8 : 3, 0, 2 * M_PI);
            SET(k < 2 ? line : line2);
            cairo_fill(cr);
        }
    }
    double note_end = -1e9;                         /* dos valores pegados: el segundo, un renglón más abajo */
    int low = 0;
    for (int i = 0; i < n; i++) {
        double y = T + 19;
        for (int k = 0; k < 4; k++) {
            double x = X(jd[i]);
            if (isnan(v[k][i]) || v[k][i] <= top || x < L || x > R) continue;
            char b[24];
            snprintf(b, sizeof b, all ? "%.1f" : "%.1f″", v[k][i]);
            Rgb c = k < 2 ? line : line2;
            cairo_new_path(cr);
            cairo_move_to(cr, x, y); cairo_line_to(cr, x - 5, y + 8); cairo_line_to(cr, x + 5, y + 8);
            cairo_close_path(cr);
            SET(c);
            cairo_fill(cr);
            int tw = put_note(NULL, w, 0, 0, b, ink, bg);
            double nx = CLAMP(x - tw / 2.0, L + 2, R - tw - 2);
            low = nx < note_end + 3 && !low;
            note_end = nx + tw;
            put_note(cr, w, nx, y + 16 + 11 * low, b, nv ? (Rgb){ 1, 0.2, 0.15 } : ink, nv ? dark : bg);
            y += 28;
        }
    }
    g_free(jd);
    if (!all) draw_tasks(cr, w, a, s, t0, t1, L, R, T, B);         /* antes que los rótulos: si coinciden, se leen los dos */
    draw_verticals(cr, w, s, t0, t1, L, R, T, B, (R - L) / (t1 - t0) / 24 >= 22, nv, moon, dark);
    /* las nubes, capa por capa: altas arriba, bajas abajo */
    for (int k = 0; k < 3; k++) {
        double y = B + 6 + k * (G_ROW + 1);
        /* donde no hay dato, rayado: el blanco es «todo tapado» */
        cairo_save(cr);
        cairo_rectangle(cr, L, y, R - L, G_ROW);
        cairo_clip(cr);
        if (nv) cairo_set_source_rgb(cr, 0.30, 0, 0);
        else cairo_set_source_rgb(cr, 0.80, 0.80, 0.82);
        cairo_set_line_width(cr, 1);
        for (double q = L - G_ROW; q < R; q += 8) { cairo_move_to(cr, q, y + G_ROW); cairo_line_to(cr, q + G_ROW, y); }
        cairo_stroke(cr);
        cairo_restore(cr);
        for (int i = 0; i < n; i++) {               /* un bloque por dato, de mitad a mitad */
            int p = layer(&f->h[i], k);
            double x0 = floor(X(i ? (f->h[i - 1].jd + f->h[i].jd) / 2 : f->h[i].jd)), x1 = floor(X(i + 1 < n ? (f->h[i].jd + f->h[i + 1].jd) / 2 : f->h[i].jd));
            if (p < 0 || x1 < L || x0 > R) continue;
            set_cloud(cr, p, nv);
            cairo_rectangle(cr, x0, y, x1 - x0, G_ROW);
            cairo_fill(cr);
        }
    }
    if (!n) put_note(cr, w, (L + R) / 2 - 60, T + 40, _("sin pronóstico guardado"), nv ? moon : (Rgb){ 1, 1, 1 }, dark);
    cairo_set_line_width(cr, 1);
    double foot = B + 5 + 3 * (G_ROW + 1);
    if (now >= t0 && now <= t1) {
        cairo_set_source_rgb(cr, nv ? 1 : 0.9, 0.1, 0.1);
        cairo_move_to(cr, floor(X(now)) + 0.5, T);
        cairo_line_to(cr, floor(X(now)) + 0.5, foot);
        cairo_stroke(cr);
    }
    if (!isnan(a->hover) && a->hover >= t0 && a->hover <= t1) {
        cairo_set_source_rgba(cr, 0.8, nv ? 0 : 0.8, nv ? 0 : 0.8, 1);
        cairo_move_to(cr, floor(X(a->hover)) + 0.5, T);
        cairo_line_to(cr, floor(X(a->hover)) + 0.5, foot);
        cairo_stroke(cr);
    }
    cairo_restore(cr);
    static const char *const LAYER[3] = { N_("altas"), N_("medias"), N_("bajas") };
    SET(ink);
    for (int k = 0; k < 3; k++) {
        double y = B + 6 + k * (G_ROW + 1) + G_ROW / 2.0;
        SET(ink);
        put_text(cr, w, L - 5, y, 1, _(LAYER[k]), 1);
        if (nv) cairo_set_source_rgb(cr, 0.6, 0, 0);
        else cairo_set_source_rgb(cr, 0.55, 0.60, 0.68);
        cloud_shape(cr, 3, y - 7, 0.95);
    }
    SET(ink);
    cairo_rectangle(cr, L + 0.5, T + 0.5, R - L, B - T);
    cairo_stroke(cr);
    cairo_rectangle(cr, L + 0.5, B + 5.5, R - L, 3 * (G_ROW + 1));
    cairo_stroke(cr);
    /* las referencias: arriba las curvas, abajo las nubes */
    /* un renglón para la atmósfera libre, otro para los totales, otro para la Luna y el Sol */
    double x = L, y = 10;
    if (two) {
        x = put_key(cr, w, x, y, 3, band, line2, dark, fc_gfs_only(f, "seeing_total_mo") ? _("Monin-Obukhov† (total)") : _("Monin-Obukhov (total)")) + 14;
        put_key(cr, w, x, y, 4, band, line2, dark, fc_gfs_only(f, "seeing_total_axp") ? _("AXP† (total, de noche)") : _("AXP (total, de noche)"));
        if (all) {
            x = L; y = 28;
            x = put_key(cr, w, x, y, 0, band, line, dark, _("Vernin-Tatarski (libre), franja: dispersión entre modelos")) + 14;
            put_key(cr, w, x, y, 4, band, line, dark, _("HMNSP99 (libre)"));
        }
    } else put_key(cr, w, x, y, 0, band, line, dark, _("seeing y su barra ±1σ (servicio anterior)"));
    x = L; y = all ? 46 : 28;
    x = put_key(cr, w, x, y, 1, moon, moon, dark, _("altura de la Luna (derecha)")) + 18;
    put_key(cr, w, x, y, 2, moon, line, dark, _("el Sol y los crepúsculos"));
    y = H - 11;
    SET(ink);
    x = L + text_width(w, _("Nubes por capa:")) + 8;
    put_text(cr, w, L, y, 0, _("Nubes por capa:"), 1);
    put_text(cr, w, x, y, 0, "0 %", 1);
    x += text_width(w, "0 %") + 6;
    for (int i = 0; i < 110; i++) { set_cloud(cr, 20 * (i * 6 / 110), nv); cairo_rectangle(cr, floor(x) + i, y - 5, 1, 10); cairo_fill(cr); }
    SET(ink);
    cairo_rectangle(cr, floor(x) + 0.5, y - 5.5, 110, 11);
    cairo_stroke(cr);
    put_text(cr, w, floor(x) + 117, y, 0, "100 %", 1);
    double *r = g_new(double, 4);
    r[0] = t0; r[1] = t1; r[2] = L; r[3] = R;
    g_object_set_data_full(G_OBJECT(w), "range", r, g_free);
    cairo_destroy(cr);
    return TRUE;
}

static const char *light_name(SnLight l)
{
    static const char *const N[] = { N_("día"), N_("crepúsculo civil"), N_("crepúsculo náutico"), N_("crepúsculo astronómico"), N_("noche cerrada") };
    return _(N[l]);
}

static SnLight light_at(const SasSite *s, double jd) { return sn_light(sn_sun_alt(jd, s->lat, s->lon)); }

static char *hour_line(const SasSite *s, const FcHour *h)
{
    GString *g = g_string_new(NULL);
    char t[48];
    fmt_local(s, h->jd, "dayhm", t, sizeof t);
    g_string_append(g, t);
    g_string_append_printf(g, " · %s", light_name(light_at(s, h->jd)));
    if (!isnan(h->vt) || !isnan(h->hm) || !isnan(h->tmo) || !isnan(h->taxp)) {
        char a[16], b[16], c[16], d[16];
        sec(a, sizeof a, h->vt); sec(b, sizeof b, h->hm); sec(c, sizeof c, h->tmo); sec(d, sizeof d, h->taxp);
        g_string_append_printf(g, _(" · seeing libre VT %s, HMNSP99 %s · con suelo MO %s, AXP %s"), a, b, c, d);
    }
    if (!isnan(h->seeing)) g_string_append_printf(g, _(" · seeing %.1f″"), h->seeing);
    if (!isnan(h->clear)) g_string_append_printf(g, _(" · prob. de nublado %.0f %%"), 100 * (1 - h->clear));
    if (h->total >= 0) g_string_append_printf(g, _(" · cubierto %d %% (bajas %d, medias %d, altas %d)"), h->total, MAX(h->low, 0), MAX(h->mid, 0), MAX(h->high, 0));
    if (!isnan(h->clouds_sd)) g_string_append_printf(g, _(" ± %.0f entre modelos"), h->clouds_sd);
    double moon = sn_moon_alt(h->jd, s->lat, s->lon);
    if (moon > 0) g_string_append_printf(g, _(" · Luna a %.0f°"), moon);
    if (!isnan(h->wind)) g_string_append_printf(g, _(" · viento %.0f km/h"), 3.6 * h->wind);
    if (!isnan(h->temp)) g_string_append_printf(g, " · %.0f °C", h->temp);
    if (!isnan(h->temp) && !isnan(h->dew_gap)) g_string_append_printf(g, _(" · rocío %.0f °C"), h->temp - h->dew_gap);
    if (h->dew_gap < 2) g_string_append(g, _(" · riesgo de rocío"));
    return g_string_free(g, FALSE);
}

/* La hora bajo el puntero, en los gráficos y en el recuadro de la derecha a la vez, y sus datos abajo. */
static void hover_show(App *a, double jd)
{
    if (jd == a->hover || (isnan(jd) && isnan(a->hover))) return;
    a->hover = jd;
    char *s = NULL;
    for (int i = 0; !isnan(jd) && a->cur >= 0 && i < a->fc.nhours; i++) if (a->fc.h[i].jd == jd) s = hour_line(&a->st.profile.sites[a->cur], &a->fc.h[i]);
    gtk_label_set_text(GTK_LABEL(a->info), s ? s : "");
    g_free(s);
    gtk_widget_queue_draw(a->home_graph);
    gtk_widget_queue_draw(a->fc_graph);
    gtk_widget_queue_draw(a->fc_more);
    gtk_widget_queue_draw(a->fc_side);
}

static gboolean on_graph_move(GtkWidget *w, GdkEventMotion *e, App *a)
{
    const double *r = g_object_get_data(G_OBJECT(w), "range");
    if (!r || !a->has_fc || a->cur < 0) return FALSE;
    double t = r[0] + (r[1] - r[0]) * (e->x - r[2]) / (r[3] - r[2]);
    int k = 0;
    for (int i = 1; i < a->fc.nhours; i++) if (fabs(a->fc.h[i].jd - t) < fabs(a->fc.h[k].jd - t)) k = i;
    hover_show(a, e->x < r[2] || e->x > r[3] ? NAN : a->fc.h[k].jd);
    return FALSE;
}

static gboolean on_graph_press(GtkWidget *w, GdkEventButton *e, App *a)
{
    const double *r = g_object_get_data(G_OBJECT(w), "range");
    if (e->button != 3 || e->type != GDK_BUTTON_PRESS || !r || a->cur < 0 || e->x < r[2] || e->x > r[3]) return FALSE;
    double t = r[0] + (r[1] - r[0]) * (e->x - r[2]) / (r[3] - r[2]), px = (r[3] - r[2]) / (r[1] - r[0]), best = 6;
    const char *id = NULL;
    for (int i = 0; i < a->tasks.n; i++) {
        double d = fabs(log_jd(a->tasks.t[i].time) - t) * px;
        if (task_shown(&a->tasks.t[i]) && d < best) { best = d; id = a->tasks.t[i].id; }
    }
    long long ms = log_ms(t);
    tasks_menu(a, id, (ms + 150000) / 300000 * 300000, e);          /* a los cinco minutos más cercanos */
    return TRUE;
}

static gboolean on_graph_leave(GtkWidget *w, GdkEventCrossing *e, App *a)
{
    hover_show(a, NAN);
    return FALSE;
}

static GtkWidget *graph_new(App *a, int all, int height)
{
    GtkWidget *g = gtk_drawing_area_new();
    gtk_widget_set_size_request(g, 420, height);
    g_object_set_data(G_OBJECT(g), "all", GINT_TO_POINTER(all));
    gtk_widget_add_events(g, GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(g, "expose-event", G_CALLBACK(draw_graph), a);
    g_signal_connect(g, "motion-notify-event", G_CALLBACK(on_graph_move), a);
    g_signal_connect(g, "leave-notify-event", G_CALLBACK(on_graph_leave), a);
    if (!all) {
        gtk_widget_add_events(g, GDK_BUTTON_PRESS_MASK);
        g_signal_connect(g, "button-press-event", G_CALLBACK(on_graph_press), a);
    }
    return g;
}

/* ------------------------------------------------------------------ nubes, temperatura y viento */
#define M_N 4
#define M_PANEL 112                             /* el alto de cada panel, con su renglón de referencias */
#define M_HEAD 22
#define M_FOOT 18

/* Los paneles de Pronóstico, con el mismo eje de tiempo que el gráfico del seeing. Un dato que falta corta la
 * curva; la franja es la dispersión entre modelos. */
static gboolean draw_more(GtkWidget *w, GdkEventExpose *ev, App *a)
{
    cairo_t *cr = gdk_cairo_create(w->window);
    gdk_cairo_rectangle(cr, &ev->area);
    cairo_clip(cr);
    int W = w->allocation.width, nv = a->st.night, n = a->has_fc ? a->fc.nhours : 0;
    Rgb bg = nv ? (Rgb){ 0.03, 0, 0 } : (Rgb){ 1, 1, 1 }, ink = nv ? (Rgb){ 0.7, 0, 0 } : (Rgb){ 0.1, 0.1, 0.15 },
        line = nv ? (Rgb){ 1, 0.15, 0.1 } : (Rgb){ 1, 0.55, 0.05 }, band = nv ? (Rgb){ 0.6, 0, 0 } : (Rgb){ 1, 0.80, 0.40 },
        dark = nv ? (Rgb){ 0.05, 0, 0 } : (Rgb){ 0.05, 0.07, 0.15 },
        line2 = nv ? (Rgb){ 0.75, 0.05, 0.05 } : (Rgb){ 0.20, 0.45, 0.95 }, band2 = nv ? (Rgb){ 0.4, 0, 0 } : (Rgb){ 0.45, 0.65, 1 };
    SET(bg);
    cairo_paint(cr);
    if (a->cur < 0 || n < 2) { cairo_destroy(cr); return TRUE; }
    const Forecast *f = &a->fc;
    const SasSite *s = &a->st.profile.sites[a->cur];
    double t0 = f->h[0].jd, t1 = f->h[n - 1].jd, L = G_LEFT, R = W - G_RIGHT, now = sas_jd_now(), off = site_offset(s, t0) / 24;
    /* por panel: la primera curva y su dispersión, la segunda y la suya */
    double *d = g_new(double, 8 * n), *jd = d, *y[2] = { d + n, d + 2 * n }, *sd[2] = { d + 3 * n, d + 4 * n }, *m[2] = { d + 5 * n, d + 6 * n }, *me = d + 7 * n;
    for (int p = 0; p < M_N; p++) {
        double T = p * M_PANEL + M_HEAD, B = (p + 1) * M_PANEL - 6, lo = INFINITY, hi = -INFINITY, step;
        for (int i = 0; i < n; i++) {
            const FcHour *h = &f->h[i];
            jd[i] = h->jd;
            y[0][i] = p == 0 ? (h->total >= 0 ? h->total : NAN) : p == 1 ? h->temp : p == 2 ? 3.6 * h->wind : h->jet;
            sd[0][i] = p == 0 ? h->clouds_sd : p == 1 ? h->temp_sd : p == 2 ? 3.6 * h->wind_sd : h->jet_sd;
            y[1][i] = p == 1 ? h->temp - h->dew_gap : NAN;
            sd[1][i] = NAN;
            for (int k = 0; k < 2; k++) {
                double q = isnan(sd[k][i]) ? 0 : sd[k][i];
                if (!isnan(y[k][i])) { lo = fmin(lo, y[k][i] - q); hi = fmax(hi, y[k][i] + q); }
            }
        }
        if (p == 0) { lo = 0; hi = 100; step = 50; }
        else {
            if (!(hi >= lo)) { lo = 0; hi = 10; }
            if (p >= 2) lo = 0;
            step = hi - lo > 45 ? 20 : hi - lo > 18 ? 10 : 5;
            lo = floor(lo / step) * step;
            hi = fmax(ceil(hi / step) * step, lo + step);
        }
#define PY(v) (B - (B - T) * ((v) - lo) / (hi - lo))
        for (int x = (int)L; x <= (int)R; x++) {
            Rgb c = sky_color(sn_sun_alt(TIME(x), s->lat, s->lon), nv);
            SET(c);
            cairo_rectangle(cr, x, T, 1, B - T);
            cairo_fill(cr);
        }
        cairo_set_line_width(cr, 1);
        for (double v = lo; v <= hi + 1e-6; v += step) {
            char b[24];
            cairo_set_source_rgba(cr, 0.6, nv ? 0 : 0.66, nv ? 0 : 0.78, 0.28);
            cairo_move_to(cr, L, floor(PY(v)) + 0.5);
            cairo_line_to(cr, R, floor(PY(v)) + 0.5);
            cairo_stroke(cr);
            snprintf(b, sizeof b, p == 0 ? "%.0f %%" : p == 1 ? "%.0f °C" : p == 2 ? "%.0f km/h" : "%.0f m/s", v);
            SET(ink);
            put_text(cr, w, L - 5, PY(v), 1, b, 1);
        }
        double last_x = -100;
        for (double k = ceil((t0 + off - 0.5) * 4 - 1e-6); k / 4 + 0.5 - off <= t1; k++) {
            double t = k / 4 + 0.5 - off, x = X(t);
            int midnight = fabs(remainder(k / 4, 1)) < 0.01;
            cairo_set_source_rgba(cr, 0.6, nv ? 0 : 0.66, nv ? 0 : 0.78, midnight ? 0.6 : 0.22);
            cairo_move_to(cr, floor(x) + 0.5, T);
            cairo_line_to(cr, floor(x) + 0.5, B);
            cairo_stroke(cr);
            if (p == M_N - 1 && x - last_x > 52 && x > L + 12 && x < R - 16) {
                char b[48];
                fmt_local(s, t, midnight ? "day" : "hm", b, sizeof b);
                SET(ink);
                put_text(cr, w, x, B + 12, 0.5, b, 1);
                last_x = x;
            }
        }
        cairo_save(cr);
        cairo_rectangle(cr, L, T, R - L, B - T);
        cairo_clip(cr);
        for (int k = 1; k >= 0; k--) {
            Rgb c = k ? line2 : line, q = k ? band2 : band;
            curve_slopes(jd, y[k], n, m[k]);
            curve_slopes(jd, sd[k], n, me);
            cairo_set_source_rgba(cr, q.r, q.g, q.b, 0.42);
            for (int x = (int)L; x <= (int)R; x++) {
                double v = curve_at(jd, y[k], m[k], n, TIME(x)), u = curve_at(jd, sd[k], me, n, TIME(x));
                if (!isnan(v) && !isnan(u)) cairo_rectangle(cr, x, PY(v + u), 1, PY(v - u) - PY(v + u));
            }
            cairo_fill(cr);
            for (int pass = 0; pass < 2; pass++) {
                int pen = 0;
                cairo_new_path(cr);
                for (int x = (int)L; x <= (int)R; x++) {
                    double v = curve_at(jd, y[k], m[k], n, TIME(x));
                    if (isnan(v)) { pen = 0; continue; }
                    if (pen) cairo_line_to(cr, x, PY(v)); else cairo_move_to(cr, x, PY(v));
                    pen = 1;
                }
                if (pass) SET(c); else cairo_set_source_rgba(cr, dark.r, dark.g, dark.b, 0.5);
                cairo_set_line_width(cr, pass ? 2.2 : 4);
                cairo_stroke(cr);
            }
            SET(c);
            for (int i = 0; i < n; i++)
                if (!isnan(y[k][i])) { cairo_arc(cr, X(jd[i]), PY(y[k][i]), 1.8, 0, 2 * M_PI); cairo_fill(cr); }
        }
        cairo_set_line_width(cr, 1);
        if (now >= t0 && now <= t1) {
            cairo_set_source_rgb(cr, nv ? 1 : 0.9, 0.1, 0.1);
            cairo_move_to(cr, floor(X(now)) + 0.5, T);
            cairo_line_to(cr, floor(X(now)) + 0.5, B);
            cairo_stroke(cr);
        }
        if (!isnan(a->hover) && a->hover >= t0 && a->hover <= t1) {
            cairo_set_source_rgb(cr, 0.8, nv ? 0 : 0.8, nv ? 0 : 0.8);
            cairo_move_to(cr, floor(X(a->hover)) + 0.5, T);
            cairo_line_to(cr, floor(X(a->hover)) + 0.5, B);
            cairo_stroke(cr);
        }
        cairo_restore(cr);
        SET(ink);
        cairo_rectangle(cr, L + 0.5, T + 0.5, R - L, B - T);
        cairo_stroke(cr);
        double ky = T - 11, x = L;
        int two = f->format >= 2;               /* el servicio anterior no daba dispersión */
        static const char *const NAME[M_N][2] = { { N_("nubes (total)"), NULL }, { N_("temperatura"), N_("punto de rocío") }, { N_("viento a 10 m"), NULL }, { N_("jet stream"), NULL } };
        x = put_key(cr, w, x, ky, two ? 0 : 3, band, line, dark, _(NAME[p][0])) + 14;
        if (NAME[p][1]) x = put_key(cr, w, x, ky, 3, band2, line2, dark, _(NAME[p][1])) + 14;
        SET(ink);
        if (two) put_text(cr, w, x, ky, 0, _("franja: dispersión entre modelos"), 1);
    }
    g_free(d);
    double *r = g_new(double, 4);
    r[0] = t0; r[1] = t1; r[2] = L; r[3] = R;
    g_object_set_data_full(G_OBJECT(w), "range", r, g_free);
    cairo_destroy(cr);
    return TRUE;
}

static GtkWidget *more_new(App *a)
{
    GtkWidget *g = gtk_drawing_area_new();
    gtk_widget_set_size_request(g, 420, M_N * M_PANEL + M_FOOT);
    gtk_widget_add_events(g, GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(g, "expose-event", G_CALLBACK(draw_more), a);
    g_signal_connect(g, "motion-notify-event", G_CALLBACK(on_graph_move), a);
    g_signal_connect(g, "leave-notify-event", G_CALLBACK(on_graph_leave), a);
    return g;
}

GtkWidget *label_new(int wrap)
{
    GtkWidget *l = gtk_label_new(NULL);
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(l), wrap);
    if (wrap) {
        gtk_widget_set_size_request(l, MAX(120, 480 - wrap), -1);
        g_object_set_data(G_OBJECT(l), "wrap", GINT_TO_POINTER(wrap));
    }
    gtk_label_set_selectable(GTK_LABEL(l), FALSE);
    return l;
}

/* Una página que se puede desplazar, con los textos tan anchos como ella: GTK 2 corta los renglones según el ancho
 * pedido, no según el que hay. Dentro de la zona desplazable, pedir más ancho no le impide achicarse a la ventana. */
static void fit_label(GtkWidget *w, gpointer d)
{
    int width, now, less = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "wrap"));
    if (GTK_IS_CONTAINER(w)) gtk_container_foreach(GTK_CONTAINER(w), fit_label, d);
    if (!less) return;
    width = MAX(120, GPOINTER_TO_INT(d) - less);
    gtk_widget_get_size_request(w, &now, NULL);
    if (now != width) gtk_widget_set_size_request(w, width, -1);
}

/* El ancho es el de la zona entera, con lugar para la barra de desplazamiento esté o no: si dependiera de la barra, el
 * texto y la barra se cambiarían uno al otro sin parar. */
static void on_page_size(GtkWidget *sw, GtkAllocation *a, GtkWidget *page)
{
    gtk_container_foreach(GTK_CONTAINER(page), fit_label, GINT_TO_POINTER(MAX(200, a->width - 48)));
}

GtkWidget *page_new(GtkWidget *page)
{
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sw), page);
    gtk_viewport_set_shadow_type(GTK_VIEWPORT(gtk_bin_get_child(GTK_BIN(sw))), GTK_SHADOW_NONE);
    gtk_widget_set_size_request(sw, 520, 300);
    g_signal_connect(sw, "size-allocate", G_CALLBACK(on_page_size), page);
    return sw;
}

/* ------------------------------------------------------------------ el recuadro de la derecha */
/* El pronóstico de esta noche en una tabla, como en Ephemerides, pero del servicio propio: un renglón por dato. */
#define S_ROW 21
#define S_HEAD 17

static int side_rows(const App *a, const FcHour **rows, int max)
{
    double t0, t1;
    int n = 0;
    if (!a->has_fc || a->cur < 0) return 0;
    night_span(&a->st.profile.sites[a->cur], sas_jd_now(), &t0, &t1);
    for (int i = 0; i < a->fc.nhours && n < max; i++) if (a->fc.h[i].jd >= t0 && a->fc.h[i].jd <= t1) rows[n++] = &a->fc.h[i];
    return n;
}

/* Qué se ve arriba: el Sol, la Luna o las estrellas, tapados según lo cubierto que esté. */
static void sky_icon(cairo_t *cr, double x, double y, int cloud, double sun, double moon, int nv)
{
#define INK(r, g, b, n) do { if (nv) cairo_set_source_rgb(cr, n, 0, 0); else cairo_set_source_rgb(cr, r, g, b); } while (0)
    cairo_new_path(cr);
    if (cloud < 85) {
        if (sun > -0.8) { INK(0.96, 0.72, 0.20, 0.9); cairo_arc(cr, x + 7, y + 6, 4, 0, 2 * M_PI); cairo_fill(cr); }
        else if (moon > 0) {
            INK(0.88, 0.74, 0.30, 0.8);
            cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
            cairo_arc(cr, x + 7, y + 6, 4.5, 0, 2 * M_PI);
            cairo_new_sub_path(cr);
            cairo_arc(cr, x + 9.3, y + 4.6, 3.8, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_set_fill_rule(cr, CAIRO_FILL_RULE_WINDING);
        } else {
            static const double P[3][2] = { { 3, 3 }, { 9, 5 }, { 5, 9 } };
            INK(0.40, 0.48, 0.78, 0.7);
            for (int k = 0; k < 3; k++) { cairo_arc(cr, x + P[k][0], y + P[k][1], 1.2, 0, 2 * M_PI); cairo_fill(cr); }
        }
    }
    if (cloud >= 20) {
        double s = cloud >= 85 ? 1.05 : cloud >= 55 ? 0.9 : 0.7, g = cloud >= 85 ? 0.50 : 0.64;
        INK(g, g + 0.02, g + 0.06, cloud >= 85 ? 0.62 : 0.45);
        cloud_shape(cr, x + (cloud >= 85 ? 0 : 3), y + (cloud >= 85 ? 0 : 3), s);
    }
#undef INK
}

/* De verde (bueno) a rojo (malo), v de 0 a 1; en la visión nocturna, de oscuro a claro. */
static void quality(cairo_t *cr, double v, int nv)
{
    v = fmin(1, fmax(0, v));
    if (nv) cairo_set_source_rgb(cr, 0.18 + 0.55 * v, 0, 0);
    else cairo_set_source_rgb(cr, v < 0.5 ? 0.45 + v : 0.95, v < 0.5 ? 0.78 : 0.78 - (v - 0.5) * 1.1, 0.35);
}

static gboolean draw_side(GtkWidget *w, GdkEventExpose *e, App *a)
{
    const FcHour *h[FC_MAX_HOURS];
    int n = side_rows(a, h, FC_MAX_HOURS), nv = a->st.night, W = w->allocation.width;
    if (!n) return TRUE;
    cairo_t *cr = gdk_cairo_create(w->window);
    const SasSite *s = &a->st.profile.sites[a->cur];
    const Rgb ink = nv ? (Rgb){ 0.85, 0, 0 } : (Rgb){ 0.08, 0.08, 0.1 }, soft = nv ? (Rgb){ 0.5, 0, 0 } : (Rgb){ 0.4, 0.4, 0.42 }, cell = nv ? (Rgb){ 1, 0.55, 0.5 } : (Rgb){ 0.1, 0.1, 0.1 };
    const double XH = 34, XI = 38, XC = 58, XL = 91, XT = 132, XW = 162, XS = 167, XD = 212;
    double now = sas_jd_now();
    int cur = 0;
    for (int i = 1; i < n; i++) if (fabs(h[i]->jd - now) < fabs(h[cur]->jd - now)) cur = i;
    SET(soft);
    put_text(cr, w, XC + 23, S_HEAD / 2.0, 1, _("cub. %"), 1);
    put_text(cr, w, XL + 8, S_HEAD / 2.0, 0.5, _("b m a"), 1);
    put_text(cr, w, XT, S_HEAD / 2.0, 1, "°C", 1);
    put_text(cr, w, XW + 2, S_HEAD / 2.0, 1, "km/h", 1);
    if (a->fc.format >= 2) {            /* el encabezado en dos renglones chicos, como las celdas */
        put_tiny(cr, w, XS + 40, S_HEAD * 0.27, 1, _("total″"));
        put_tiny(cr, w, XS + 40, S_HEAD * 0.75, 1, _("libre″"));
    } else put_text(cr, w, XS + 14, S_HEAD / 2.0, 0.5, "″", 1);
    for (int i = 0; i < n; i++) {
        double y = S_HEAD + i * S_ROW, m = y + S_ROW / 2.0;
        char b[24];
        if (h[i]->jd == a->hover || i % 2) {
            if (nv) cairo_set_source_rgb(cr, h[i]->jd == a->hover ? 0.28 : 0.11, 0, 0);
            else if (h[i]->jd == a->hover) cairo_set_source_rgb(cr, 0.70, 0.80, 0.93);
            else cairo_set_source_rgba(cr, 0, 0, 0, 0.07);
            cairo_rectangle(cr, 0, y, W, S_ROW);
            cairo_fill(cr);
        }
        if (i == cur && fabs(h[i]->jd - now) < 0.0626) {        /* la de ahora, con la raya roja del gráfico */
            cairo_set_source_rgb(cr, nv ? 1 : 0.9, 0.1, 0.1);
            cairo_rectangle(cr, 0, y + 1, 2.5, S_ROW - 2);
            cairo_fill(cr);
        }
        fmt_local(s, h[i]->jd, "hm", b, sizeof b);
        SET(ink);
        put_text(cr, w, XH, m, 1, b, 1);
        sky_icon(cr, XI, y + 4, MAX(0, h[i]->total), sn_sun_alt(h[i]->jd, s->lat, s->lon), sn_moon_alt(h[i]->jd, s->lat, s->lon), nv);
        if (h[i]->total >= 0) {
            quality(cr, h[i]->total / 100.0, nv);
            cairo_rectangle(cr, XC, y + 3, 28, S_ROW - 6);
            cairo_fill(cr);
            snprintf(b, sizeof b, "%d", h[i]->total);
            SET(cell);
            put_text(cr, w, XC + 25, m, 1, b, 1);
        }
        const int ly[3] = { h[i]->low, h[i]->mid, h[i]->high };
        for (int k = 0; k < 3; k++) {
            if (ly[k] < 0) continue;
            double bh = (S_ROW - 7) * ly[k] / 100.0;
            SET(soft);
            cairo_rectangle(cr, XL + k * 6, y + S_ROW - 3.5 - bh, 4, bh);
            cairo_fill(cr);
            cairo_rectangle(cr, XL + k * 6 + 0.5, y + 3.5, 3, S_ROW - 7);
            cairo_set_line_width(cr, 0.5);
            cairo_stroke(cr);
        }
        SET(ink);
        if (!isnan(h[i]->temp)) { snprintf(b, sizeof b, "%.0f", h[i]->temp); put_text(cr, w, XT, m, 1, b, 1); }
        if (!isnan(h[i]->wind)) {
            double v = 3.6 * h[i]->wind;
            snprintf(b, sizeof b, "%.0f", v);
            if (v > 25 && !nv) cairo_set_source_rgb(cr, 0.78, 0.18, 0.14);
            put_text(cr, w, XW - 2, m, 1, b, 1);
        }
        if (a->fc.format >= 2) {
            /* los cuatro, sin colorear ninguno como «bueno» o «malo»: arriba los totales (MO AXP; el AXP, de día, vacío),
             * abajo la atmósfera libre (VT HMNSP99) */
            char up[32], dn[32], x1[8], x2[8];
            #define D2(o, v) do { if (isnan(v)) snprintf(o, sizeof o, "—"); else snprintf(o, sizeof o, "%.2f", v); } while (0)
            D2(x1, h[i]->tmo); D2(x2, h[i]->taxp); snprintf(up, sizeof up, "%s %s", x1, x2);
            D2(x1, h[i]->vt); D2(x2, h[i]->hm); snprintf(dn, sizeof dn, "%s %s", x1, x2);
            #undef D2
            SET(ink);
            put_tiny(cr, w, XS + 40, y + S_ROW * 0.28, 1, up);
            put_tiny(cr, w, XS + 40, y + S_ROW * 0.74, 1, dn);
        } else if (!isnan(h[i]->seeing)) {
            snprintf(b, sizeof b, "%.1f", h[i]->seeing);
            SET(ink);
            put_text(cr, w, XS + 25, m, 1, b, 1);
        }
        if (!isnan(h[i]->dew_gap) && h[i]->dew_gap < 2) {       /* una gota: se puede empañar la óptica */
            double x = XD;
            if (nv) cairo_set_source_rgb(cr, 0.8, 0, 0);
            else cairo_set_source_rgb(cr, 0.20, 0.52, 0.86);
            cairo_move_to(cr, x + 3, y + 4);
            cairo_curve_to(cr, x + 7, y + 10, x + 6.5, y + 15, x + 3, y + 15);
            cairo_curve_to(cr, x - 0.5, y + 15, x - 1, y + 10, x + 3, y + 4);
            cairo_fill(cr);
        }
    }
    cairo_destroy(cr);
    return TRUE;
}

static gboolean on_side_move(GtkWidget *w, GdkEventMotion *e, App *a)
{
    const FcHour *h[FC_MAX_HOURS];
    int n = side_rows(a, h, FC_MAX_HOURS), i = (int)floor((e->y - S_HEAD) / S_ROW);
    hover_show(a, i >= 0 && i < n ? h[i]->jd : NAN);
    return FALSE;
}

GtkWidget *forecast_side(App *a)
{
    GtkWidget *w = a->fc_side = gtk_drawing_area_new();
    gtk_widget_set_no_show_all(w, TRUE);
    gtk_widget_add_events(w, GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK);
    gtk_widget_set_tooltip_text(w, _("Esta noche, un renglón por cada dato del pronóstico: el cielo; cuánto estaría cubierto (%, de verde a rojo); las nubes bajas, medias y altas; "
                                     "la temperatura; el viento; el seeing en ″, arriba el total con la capa de suelo (Monin-Obukhov y AXP, del GFS solo; el AXP, solo de "
                                     "noche) y abajo la atmósfera libre (Vernin-Tatarski y HMNSP99); y una gota si puede haber rocío. Ningún método es «el» seeing."));
    g_signal_connect(w, "expose-event", G_CALLBACK(draw_side), a);
    g_signal_connect(w, "motion-notify-event", G_CALLBACK(on_side_move), a);
    g_signal_connect(w, "leave-notify-event", G_CALLBACK(on_graph_leave), a);
    return w;
}

/* El alto según los renglones, y la nota de arriba. */
void forecast_side_fill(App *a)
{
    const FcHour *h[FC_MAX_HOURS];
    int n = side_rows(a, h, FC_MAX_HOURS);
    gtk_widget_set_size_request(a->fc_side, 220, S_HEAD + n * S_ROW + 1);
    gtk_widget_set_visible(a->fc_side, n > 0);
    gtk_widget_set_visible(a->fc_side_note, !n);
    gtk_label_set_text(GTK_LABEL(a->fc_side_note), a->cur < 0 ? _("Agregá un lugar para ver su pronóstico.") : !a->has_fc ? _("Todavía no hay ninguno guardado de este lugar.") :
                       _("El último guardado no llega a esta noche: pedí uno nuevo."));
    gtk_widget_queue_draw(a->fc_side);
}

/* ------------------------------------------------------------------ esta noche */
static void on_first_place(GtkButton *b, App *a) { place_dialog(a, -1, NAN, NAN); }
static void on_request(GtkButton *b, App *a) { app_update(a, 1); }
static void on_log(GtkButton *b, App *a) { log_tonight(a); }
static void on_close(GtkButton *b, App *a) { night_close(a, NULL); }

GtkWidget *home_build(App *a)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    GtkWidget *top = gtk_hbox_new(FALSE, 6);        /* el título y, a la derecha, la bitácora */
    gtk_box_pack_start(GTK_BOX(top), a->home_title = label_new(0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), top, FALSE, FALSE, 0);
    a->home_empty = gtk_hbox_new(FALSE, 6);
    GtkWidget *b1 = gtk_button_new_with_mnemonic(_("Agregar un _lugar…")), *b2 = gtk_button_new_with_mnemonic(_("_Pedir el pronóstico"));
    g_signal_connect(b1, "clicked", G_CALLBACK(on_first_place), a);
    g_signal_connect(b2, "clicked", G_CALLBACK(on_request), a);
    gtk_box_pack_start(GTK_BOX(a->home_empty), b1, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->home_empty), b2, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(a->home_empty), "place", b1);
    g_object_set_data(G_OBJECT(a->home_empty), "request", b2);
    gtk_box_pack_start(GTK_BOX(v), a->home_empty, FALSE, FALSE, 0);
    a->home_full = gtk_vbox_new(FALSE, 8);
    gtk_box_pack_start(GTK_BOX(a->home_full), a->home_text = label_new(1), FALSE, FALSE, 0);
    GtkWidget *lb = a->home_log = gtk_button_new_with_mnemonic(_("La _bitácora de esta noche"));
    gtk_widget_set_tooltip_text(lb, _("Abre la que está en curso o empieza una nueva"));
    gtk_widget_set_no_show_all(lb, TRUE);
    g_signal_connect(lb, "clicked", G_CALLBACK(on_log), a);
    a->home_close = gtk_button_new_with_mnemonic(_("_Cerrar la noche…"));
    gtk_widget_set_no_show_all(a->home_close, TRUE);
    g_signal_connect(a->home_close, "clicked", G_CALLBACK(on_close), a);
    gtk_box_pack_end(GTK_BOX(top), a->home_close, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(top), lb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->home_full), a->home_event = label_new(1), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->home_full), a->home_graph = graph_new(a, 0, 340), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(a->home_full), a->home_foot = label_new(1), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), a->home_full, TRUE, TRUE, 0);
    gtk_widget_set_no_show_all(a->home_empty, TRUE);
    return page_new(v);
}

/* ------------------------------------------------------------------ hora por hora */
enum { C_TIME, C_TOTAL, C_FREE, C_CLOUDS, C_WATER, C_WIND, C_JET, C_TEMP, C_RH, C_DEW, C_RAIN, C_BG, C_N };

GtkWidget *forecast_build(App *a)
{
    static const char *const H[] = { N_("Hora"), N_("Seeing total†\nMO · AXP"), N_("Atmósfera libre\nVT · HMNSP99"), N_("Cielo cubierto"),
                                     N_("Agua precip."), N_("Viento"), N_("Jet stream"), N_("Temp."), N_("Humedad"), N_("T − rocío"), N_("Lluvia") };
    GtkWidget *v = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    gtk_box_pack_start(GTK_BOX(v), a->fc_title = label_new(1), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), a->fc_next = label_new(1), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), a->fc_graph = graph_new(a, 1, 345), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), a->fc_more = more_new(a), FALSE, FALSE, 0);
    GType t[C_N];
    for (int i = 0; i < C_N; i++) t[i] = G_TYPE_STRING;
    a->fc_rows = gtk_tree_store_newv(C_N, t);
    a->fc_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->fc_rows));
    for (int i = 0; i < C_BG; i++) {
        GtkCellRenderer *r = gtk_cell_renderer_text_new();
        if (i) g_object_set(r, "xalign", 0.5, NULL);
        GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(_(H[i]), r, "markup", i, "cell-background", C_BG, NULL);
        gtk_tree_view_column_set_alignment(c, i ? 0.5 : 0);
        gtk_tree_view_append_column(GTK_TREE_VIEW(a->fc_view), c);
    }
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->fc_view)), GTK_SELECTION_NONE);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), a->fc_view);
    gtk_widget_set_size_request(sw, -1, 260);       /* si la ventana es baja, se desplaza la página y no se aplasta la tabla */
    gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(v), a->fc_notes = label_new(1), FALSE, FALSE, 0);
    return page_new(v);
}

static const char *compass(double deg)
{
    static const char *const ES[] = { "N", "NE", "E", "SE", "S", "SO", "O", "NO" }, *const EN[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    int k = (int)floor(deg / 45 + 0.5) & 7;
    return strcmp(i18n_lang(), "en") ? ES[k] : EN[k];
}

static void hour_row(App *a, GtkTreeIter *parent, const SasSite *s, const FcHour *h)
{
    char c[C_BG][96];
    const char *gold = a->st.night ? "#ff3030" : "#b06000";
    for (int i = 0; i < C_BG; i++) snprintf(c[i], sizeof c[i], "—");
    /* el fondo, más azul cuanto más oscuro el cielo; y el crepúsculo, dicho */
    static const char *const BG[] = { NULL, "#f7ecdd", "#e6e6f1", "#d9deee", "#cdd5ea" };
    static const char *const TW[] = { "", N_("civil"), N_("náutico"), N_("astronómico"), "" };
    SnLight l = light_at(s, h->jd);
    size_t tk;
    fmt_local(s, h->jd, "hm", c[C_TIME], sizeof c[0]);
    tk = strlen(c[C_TIME]);
    if (l > SN_DAY && l < SN_NIGHT) snprintf(c[C_TIME] + tk, sizeof c[0] - tk, " <small>%s</small>", _(TW[l]));
    if (a->fc.format >= 2) {
        char x1[16], x2[16];
        /* los dos de cada fila, con el mismo peso: ninguno es «el» seeing */
        sec(x1, sizeof x1, h->vt); sec(x2, sizeof x2, h->hm);
        snprintf(c[C_FREE], sizeof c[0], "%s · %s", x1, x2);
        sec(x1, sizeof x1, h->tmo); sec(x2, sizeof x2, h->taxp);
        snprintf(c[C_TOTAL], sizeof c[0], "%s · %s", x1, x2);
        if (!isnan(h->water)) snprintf(c[C_WATER], sizeof c[0], "%.0f mm", h->water);
    } else if (!isnan(h->seeing) && !isnan(h->see_lo) && !isnan(h->see_hi))
        snprintf(c[C_FREE], sizeof c[0], "<b>%.1f″</b> <small>%.1f–%.1f</small>", h->seeing, h->see_lo, h->see_hi);
    else if (!isnan(h->seeing)) snprintf(c[C_FREE], sizeof c[0], "<b>%.1f″</b>", h->seeing);
    if (h->total >= 0) {
        int k = snprintf(c[C_CLOUDS], sizeof c[0], "%d %%", h->total);
        if (!isnan(h->clouds_sd)) snprintf(c[C_CLOUDS] + k, sizeof c[0] - (size_t)k, " ± %.0f", h->clouds_sd);
    }
    if (h->total > 0 && (h->low >= 0 || h->mid >= 0 || h->high >= 0)) {
        size_t k = strlen(c[C_CLOUDS]);
        /* TRANSLATORS: nubes bajas, medias y altas */
        snprintf(c[C_CLOUDS] + k, sizeof c[0] - k, _(" <small>B %d M %d A %d</small>"), MAX(h->low, 0), MAX(h->mid, 0), MAX(h->high, 0));
    }
    if (!isnan(h->wind)) {
        int k = snprintf(c[C_WIND], sizeof c[0], "%.0f km/h", 3.6 * h->wind);
        if (!isnan(h->wind_dir)) k += snprintf(c[C_WIND] + k, sizeof c[0] - (size_t)k, " %s", compass(h->wind_dir));
        if (!isnan(h->gust)) snprintf(c[C_WIND] + k, sizeof c[0] - (size_t)k, " <small>(%.0f)</small>", 3.6 * h->gust);
    }
    if (!isnan(h->jet)) snprintf(c[C_JET], sizeof c[0], "%.0f m/s", h->jet);
    if (!isnan(h->temp)) snprintf(c[C_TEMP], sizeof c[0], "%.0f °C", h->temp);
    if (!isnan(h->rh)) snprintf(c[C_RH], sizeof c[0], "%.0f %%", h->rh);
    if (h->dew_gap < 2) snprintf(c[C_DEW], sizeof c[0], "<span foreground=\"%s\"><b>%.1f °C</b></span>", gold, h->dew_gap);
    else if (!isnan(h->dew_gap)) snprintf(c[C_DEW], sizeof c[0], "%.1f °C", h->dew_gap);
    if (!isnan(h->rain)) snprintf(c[C_RAIN], sizeof c[0], h->rain > 0.05 ? "%.1f mm/h" : "0", h->rain);
    if (!isnan(h->rain_prob)) {
        size_t k = strlen(c[C_RAIN]);
        snprintf(c[C_RAIN] + k, sizeof c[0] - k, " <small>%.0f %%</small>", 100 * h->rain_prob);
    }
    GtkTreeIter it;
    gtk_tree_store_append(a->fc_rows, &it, parent);
    for (int i = 0; i < C_BG; i++) gtk_tree_store_set(a->fc_rows, &it, i, c[i], -1);
    gtk_tree_store_set(a->fc_rows, &it, C_BG, a->st.night ? NULL : BG[l], -1);
}

static void fill_table(App *a, const SasSite *s)
{
    gtk_tree_store_clear(a->fc_rows);
    const Forecast *f = &a->fc;
    for (int i = 0; i < f->nhours;) {
        /* la noche, de la puesta a la salida del Sol: los crepúsculos sirven para los flats */
        int night = light_at(s, f->h[i].jd) != SN_DAY, j = i;
        while (j < f->nhours && (light_at(s, f->h[j].jd) != SN_DAY) == night) j++;
        char d[32], t[200];
        fmt_local(s, f->h[i].jd - (night ? 0.5 : 0), "day", d, sizeof d);   /* la noche lleva la fecha del atardecer */
        snprintf(t, sizeof t, night ? _("<b>Noche del %s</b>") : _("<i>Día, %s</i>"), d);
        GtkTreeIter p;
        gtk_tree_store_append(a->fc_rows, &p, NULL);
        gtk_tree_store_set(a->fc_rows, &p, C_TIME, t, -1);
        for (int k = i; k < j; k++) hour_row(a, &p, s, &f->h[k]);
        if (night) {
            GtkTreePath *path = gtk_tree_model_get_path(GTK_TREE_MODEL(a->fc_rows), &p);
            gtk_tree_view_expand_row(GTK_TREE_VIEW(a->fc_view), path, TRUE);
            gtk_tree_path_free(path);
        }
        i = j;
    }
}

/* ------------------------------------------------------------------ el archivo */
enum { A_CYCLE, A_NIGHT, A_SEE, A_CLOUDS, A_SERVICE, A_N };

GtkWidget *archive_build(App *a)
{
    static const char *const H[] = { N_("Fecha y hora (UTC)"), N_("Noche"), N_("Seeing total: MO · AXP · libre: VT · HMNSP99"), N_("Cielo cubierto"),
                                     N_("Servicio") };
    GtkWidget *v = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    gtk_box_pack_start(GTK_BOX(v), a->arch_text = label_new(1), FALSE, FALSE, 0);
    a->arch_rows = gtk_list_store_new(A_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    GtkWidget *tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->arch_rows));
    gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(tv), TRUE);
    for (int i = 0; i < A_N; i++)
        gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tv), -1, _(H[i]), gtk_cell_renderer_text_new(), "text", i, NULL);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    return page_new(v);
}

#define ARCHIVE_SHOWN 120

static void fill_archive(App *a, const SasSite *s)
{
    char **p;
    int n = fc_archive_list(app_user_dir(), s, &p);
    gtk_list_store_clear(a->arch_rows);
    Forecast *f = g_new(Forecast, 1);
    for (int i = n - 1; i >= 0; i--) {
        if (i >= n - ARCHIVE_SHOWN && fc_load(p[i], f)) {
            FcNight k[MAX_NIGHTS];
            char c[A_N][96] = { "", "—", "—", "—", "—" };
            sas_fmt_iso(f->cycle_jd, c[A_CYCLE], sizeof c[0], ' ');
            if (fc_nights(f, k, MAX_NIGHTS) > 0) {
                fmt_local(s, f->h[k[0].first].jd - 0.5, "day", c[A_NIGHT], sizeof c[0]);
                if (f->format >= 2) {
                    char x[4][16];
                    sec(x[0], sizeof x[0], k[0].tmo); sec(x[1], sizeof x[1], k[0].taxp); sec(x[2], sizeof x[2], k[0].vt); sec(x[3], sizeof x[3], k[0].hm);
                    snprintf(c[A_SEE], sizeof c[0], "%s · %s · %s · %s", x[0], x[1], x[2], x[3]);
                } else if (!isnan(k[0].seeing)) snprintf(c[A_SEE], sizeof c[0], "%.1f″ (%.1f–%.1f)", k[0].seeing, k[0].see_lo, k[0].see_hi);
                if (!isnan(k[0].clouds)) snprintf(c[A_CLOUDS], sizeof c[0], "%.0f %%", k[0].clouds);
            }
            /* los del servicio anterior quedan, marcados: borrarlos sería perder datos */
            if (f->format >= 2) snprintf(c[A_SERVICE], sizeof c[0], "%s", _("actual"));
            else if (f->nhours && fc_nights(f, k, MAX_NIGHTS) > 0 && !isnan(k[0].clear))
                snprintf(c[A_SERVICE], sizeof c[0], _("anterior · prob. nublado %.0f %%"), 100 * (1 - k[0].clear));
            else snprintf(c[A_SERVICE], sizeof c[0], "%s", _("anterior"));
            {
            }
            GtkTreeIter it;
            gtk_list_store_append(a->arch_rows, &it);
            for (int j = 0; j < A_N; j++) gtk_list_store_set(a->arch_rows, &it, j, c[j], -1);
        }
        free(p[i]);
    }
    free(p);
    g_free(f);
    char *m = n > ARCHIVE_SHOWN ?
        g_strdup_printf(_("%s: %d pronósticos guardados (se ven los últimos %d). Cada fila, la primera noche de ese pronóstico."), s->name, n, ARCHIVE_SHOWN) :
        g_strdup_printf(ngettext("%s: %d pronóstico guardado. Cada fila, la primera noche de ese pronóstico.",
                                 "%s: %d pronósticos guardados. Cada fila, la primera noche de ese pronóstico.", n), s->name, n);
    gtk_label_set_text(GTK_LABEL(a->arch_text), m);
    g_free(m);
}

/* ------------------------------------------------------------------ llenar todo */
static char *sky_events(const SasSite *s, double jd)
{
    SkyNight k;
    sn_night(jd, s->lat, s->lon, &k);
    char t[10][24];
    const double v[10] = { k.sunset, k.civil[0], k.nautical[0], k.dusk, k.dawn, k.nautical[1], k.civil[1], k.sunrise, k.moonrise, k.moonset };
    for (int i = 0; i < 10; i++) fmt_local(s, v[i], "hm", t[i], sizeof t[0]);
    return g_strdup_printf(_("El Sol se pone %s · fin del crepúsculo civil %s, náutico %s · noche cerrada de %s a %s\n"
                             "Empieza el crepúsculo náutico %s, civil %s · sale el Sol %s\nLa Luna %s, %.0f %% iluminada: sale %s, se pone %s"),
                           t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[7], k.waxing ? _("creciente") : _("menguante"), 100 * k.illum, t[8], t[9]);
}

static void set_markup(GtkWidget *l, char *m) { gtk_label_set_markup(GTK_LABEL(l), m); g_free(m); }

/* La noche en un renglón: lo que no está escrito en el gráfico. */
static char *sky_line(const SasSite *s, double jd)
{
    SkyNight k;
    char a[24], b[24];
    sn_night(jd, s->lat, s->lon, &k);
    GString *g = g_string_new(NULL);
    if (isnan(k.dusk) || isnan(k.dawn)) g_string_append(g, _("Sin noche cerrada"));
    else {
        int m = (int)floor((k.dawn - k.dusk) * 1440 + 0.5);
        fmt_local(s, k.dusk, "hm", a, sizeof a);
        fmt_local(s, k.dawn, "hm", b, sizeof b);
        g_string_append_printf(g, _("Noche cerrada de <b>%s</b> a <b>%s</b> (%d h %02d min)"), a, b, m / 60, m % 60);
    }
    g_string_append_printf(g, _(" · Luna %s, %.0f %%"), k.waxing ? _("creciente") : _("menguante"), 100 * k.illum);
    return g_string_free(g, FALSE);
}

/* El pronóstico de la noche en otro, y los avisos, si hay, en uno más. */
static char *night_line(const Forecast *f, const FcNight *n)
{
    GString *g = g_string_new(NULL);
#define SEP() do { if (g->len) g_string_append(g, " · "); } while (0)
    if (n->format >= 2) {
        char x1[16], x2[16];
        /* de un vistazo, los dos totales, cada uno con su nombre (decidido el 29-dic-2026); el desglose, en el globo de
         * ayuda y en la página Pronóstico */
        sec(x1, sizeof x1, n->tmo); sec(x2, sizeof x2, n->taxp);
        if (isnan(n->taxp))
            g_string_append_printf(g, _("Seeing total%s: Monin-Obukhov <b>%s</b> (el AXP es nocturno: de día no tiene valor)\n"), dag(f, "seeing_total_mo"), x1);
        else g_string_append_printf(g, _("Seeing total%s: Monin-Obukhov <b>%s</b> · AXP <b>%s</b>\n"), dag(f, "seeing_total_mo"), x1, x2);
        size_t start = g->len;
        if (!isnan(n->clouds)) {
            g_string_append_printf(g, _("cubierto <b>%.0f %%</b>"), n->clouds);
            if (!isnan(n->clouds_sd)) g_string_append_printf(g, _(" ± %.0f"), n->clouds_sd);
        }
        if (!isnan(n->water)) { if (g->len > start) g_string_append(g, " · "); g_string_append_printf(g, _("agua precipitable %.0f mm"), n->water); }
        if (n->unstable) g_string_append_printf(g, "\n<b>%s</b>", n->unstable == 2 ? _("Lifted index de −3 K o menos: aire inestable") :
                                                                  _("Lifted index entre 0 y −3 K: aire algo inestable"));
        if (g->len && g->str[g->len - 1] == '\n') g_string_truncate(g, g->len - 1);
#undef SEP
        return g_string_free(g, FALSE);
    }
    g_string_append(g, _("<i>Servicio anterior:</i> "));
    size_t start = g->len;
#undef SEP
#define SEP() do { if (g->len > start) g_string_append(g, " · "); } while (0)
    if (!isnan(n->seeing)) {
        g_string_append_printf(g, _("Seeing <b>%.1f″</b>"), n->seeing);
        if (!isnan(n->see_lo) && !isnan(n->see_hi)) g_string_append_printf(g, n->bar_cal ? _(" (%.1f a %.1f″)") : _(" (%.1f a %.1f″, barra provisoria)"), n->see_lo, n->see_hi);
    }
    if (!isnan(n->clear)) { SEP(); g_string_append_printf(g, _("prob. de nublado <b>%.0f %%</b>"), 100 * (1 - n->clear)); }
    if (!isnan(n->clouds)) { SEP(); g_string_append_printf(g, _("cubierto <b>%.0f %%</b>"), n->clouds); }
    if (n->transp_cat) { SEP(); g_string_append_printf(g, _("transparencia <b>%d/8</b>, %s"), n->transp_cat, _(fc_transp_name(n->transp_cat))); }
#undef SEP
    if (n->unstable) g_string_append_printf(g, "\n<b>%s</b>%s", n->unstable == 2 ? _("Atmósfera muy inestable") : _("Atmósfera inestable"), _(": pueden crecer nubes de tormenta\n"));
    if (g->len && g->str[g->len - 1] == '\n') g_string_truncate(g, g->len - 1);
    if (n->single) g_string_append_printf(g, "\n%s", _("Hay horas con un solo modelo: no es más certeza, no hay con qué comparar\n"));
    if (g->len && g->str[g->len - 1] == '\n') g_string_truncate(g, g->len - 1);
    return g_string_free(g, FALSE);
}

void views_fill(App *a)
{
    forecast_side_fill(a);
    const SasProfile *p = &a->st.profile;
    const SasSite *s = a->cur >= 0 ? &p->sites[a->cur] : NULL;
    GtkWidget *bp = g_object_get_data(G_OBJECT(a->home_empty), "place"), *br = g_object_get_data(G_OBJECT(a->home_empty), "request");
    gtk_widget_set_visible(a->home_empty, !s || !a->has_fc);
    gtk_widget_set_visible(bp, !s);
    gtk_widget_set_visible(br, s && !a->has_fc);
    gtk_widget_set_visible(a->home_full, s != NULL);
    gtk_widget_set_visible(a->home_log, s != NULL);
    gtk_widget_set_visible(a->home_graph, s != NULL);
    gtk_label_set_text(GTK_LABEL(a->fc_next), "");
    gtk_label_set_text(GTK_LABEL(a->home_foot), "");
    gtk_tree_store_clear(a->fc_rows);
    gtk_label_set_text(GTK_LABEL(a->fc_notes), "");
    gtk_widget_set_visible(a->fc_graph, a->has_fc);
    gtk_widget_set_visible(a->fc_more, a->has_fc);
    if (!s) {
        set_markup(a->home_title, g_strdup_printf("<big><b>%s</b></big>\n%s", _("Tu observatorio"),
                   _("Agregá un lugar de observación para ver la noche: el Sol, la Luna, el seeing y las nubes.")));
        gtk_label_set_text(GTK_LABEL(a->fc_title), _("Agregá un lugar para ver su pronóstico."));
        gtk_label_set_text(GTK_LABEL(a->arch_text), _("Agregá un lugar para empezar a guardar sus pronósticos."));
        gtk_list_store_clear(a->arch_rows);
        gtk_label_set_markup(GTK_LABEL(a->tonight_label), _("<b>Esta noche</b>\n<small>Sin lugares todavía</small>"));
        return;
    }
    double now = sas_jd_now();
    char *ev = sky_events(s, now), *line = sky_line(s, now), *name = g_markup_escape_text(s->name, -1);
    set_markup(a->home_title, g_strdup_printf("<big><b>%s · %s</b></big>", _("Esta noche"), name));
    if (!a->has_fc) {
        gtk_label_set_markup(GTK_LABEL(a->home_text), line);
        gtk_widget_set_tooltip_text(a->home_text, ev);
        gtk_label_set_text(GTK_LABEL(a->fc_title), _("Todavía no hay ningún pronóstico guardado de este lugar."));
    } else {
        const Forecast *f = &a->fc;
        const FcNight *n = a->tonight_i >= 0 ? &a->night[a->tonight_i] : NULL;
        /* el detalle completo queda en el globo de ayuda */
        char *nt = n ? night_line(f, n) : g_strdup(_("El pronóstico guardado ya terminó: pedí uno nuevo.")), *all = n ? night_text(f, n, s, 0) : g_strdup("");
        set_markup(a->home_text, g_strdup_printf("%s\n%s", line, nt));
        char *tip = g_strdup_printf("%s\n\n%s", ev, all);
        gtk_widget_set_tooltip_text(a->home_text, g_strchomp(tip));
        g_free(tip);
        g_free(all);
        g_free(nt);
        GString *g = g_string_new(NULL);
        for (int i = a->tonight_i; n && i < a->nnights; i++) {
            char d[32];
            const FcNight *q = &a->night[i];
            fmt_local(s, f->h[q->first].jd - 0.5, "day", d, sizeof d);
            if (g->len) g_string_append(g, "\n");
            char *two = night_brief(q), **bits = g_strsplit(two, "\n", 2), *brief = g_strjoinv(" · ", bits);
            g_strfreev(bits);
            g_free(two);
            char *e = g_markup_escape_text(brief, -1);
            g_string_append_printf(g, "<b>%s</b> %s", d, e);
            g_free(e);
            g_free(brief);
        }
        gtk_label_set_markup(GTK_LABEL(a->fc_next), g->str);
        g_string_free(g, TRUE);
        char *age = age_text(f);
        char *cr = f->format >= 2 && f->credits[0] ? g_strdup_printf(_("seeing-model, Sculptor Astro Soft · %s"), f->credits)
                                                    : g_strdup(_("Datos: NOAA GFS, ECMWF, DWD ICON (modificados) y NASA VIIRS · seeing-model, Sculptor Astro Soft"));
        set_markup(a->home_foot, g_markup_printf_escaped("<small>%s\n%s\n%s</small>", age,
                   _("Pronóstico numérico, no una medición. El seeing no está calibrado."), cr));
        g_free(cr);
        set_markup(a->fc_title, g_markup_printf_escaped("<b>%s</b> · %s", s->name, age));
        g_free(age);
        fill_table(a, s);
        char *nm;
        if (f->format >= 2) {
            /* lo que el mosaico nombra en «del_gfs», en palabras */
            GString *gf = g_string_new(NULL);
            if (fc_gfs_only(f, "seeing_suelo_mo") || fc_gfs_only(f, "seeing_total_mo")) g_string_append(gf, _("la capa de suelo y los totales"));
            if (fc_gfs_only(f, "viento10_dir")) g_string_append_printf(gf, "%s%s", gf->len ? ", " : "", _("el rumbo del viento"));
            if (fc_gfs_only(f, "lluvia")) g_string_append_printf(gf, "%s%s", gf->len ? ", " : "", _("la lluvia"));
            if (fc_gfs_only(f, "lftx")) g_string_append_printf(gf, "%s%s", gf->len ? ", " : "", _("el lifted index"));
            char models[200];
            snprintf(models, sizeof models, "%s", f->models);
            for (char *c = models; *c; c++) *c = *c == ',' ? ' ' : (char)g_ascii_toupper(*c);
            nm = g_strdup_printf(_("Punto de grilla a %.0f km%s. Pronóstico numérico, no una medición; el seeing no está calibrado.\n"
                                   "Seeing en el cenit a 500 nm. Ningún método es «el» seeing. Atmósfera libre: la turbulencia por encima de los primeros cientos de "
                                   "metros, por Vernin-Tatarski (VT) y por HMNSP99, cada uno la media de los modelos. Capa de suelo: esos primeros cientos de metros, "
                                   "del GFS, por Monin-Obukhov (MO) y por AXP (solo de noche). Los totales juntan la libre VT con cada capa de suelo, no como suma: "
                                   "(libre^5/3 + suelo^5/3)^3/5.\n"
                                   "± y la franja del gráfico: la dispersión entre modelos, no una barra de error. El agua precipitable no es la transparencia: el "
                                   "servicio no calcula extinción. El punto de rocío es la temperatura menos su diferencia con el rocío, las dos del mosaico.\n"
                                   "Media de los modelos %s, con los datos de %s.%s%s\n"
                                   "Cielo cubierto: qué parte del cielo taparían las nubes según los modelos, y cuánto las bajas (B), medias (M) y altas (A). Se superponen: no se suman.\n"
                                   "«Civil», «náutico» y «astronómico» son los crepúsculos."),
                                 f->node_km, f->sea ? _(", en el mar: la capa de suelo no representa este lugar") : "", models, f->runs,
                                 gf->len ? _(" † del GFS solo, no de la media: ") : "", gf->str);
            g_string_free(gf, TRUE);
        } else {
            int raw = 0;
            for (int i = 0; i < f->nhours; i++) raw |= !isnan(f->h[i].clear) && !f->h[i].clear_cal;
            nm = g_strdup_printf(_("Pronóstico del servicio anterior. Punto de grilla a %.0f km%s. Seeing en el cenit a 500 nm con su barra ±1σ. Transparencia de 1 (la mejor) a 8.\n"
                                   "Prob. nublado: la probabilidad de que las nubes tapen más del 30 %% del cielo, calibrada con observaciones meteorológicas.\n"
                                   "Cielo cubierto: qué parte del cielo taparían las nubes según los modelos, y cuánto las bajas (B), medias (M) y altas (A). Se superponen: no se suman.\n"
                                   "«Civil», «náutico» y «astronómico» son los crepúsculos. Los promedios de la noche son con el Sol a menos de −12°.%s"),
                                 f->node_km, f->sea ? _(", en el mar: el seeing del suelo no representa este lugar") : "",
                                 raw ? _(" * Probabilidad sin calibrar.") : "");
        }
        set_markup(a->fc_notes, g_markup_printf_escaped("<small>%s</small>", nm));
        g_free(nm);
    }
    fill_archive(a, s);

    /* la ficha «Esta noche» es siempre la del lugar por defecto */
    const SasSite *d = &p->sites[p->current >= 0 ? p->current : 0];
    Forecast *f = g_new(Forecast, 1);
    FcNight nn[MAX_NIGHTS];
    int wax, k = -1, ok = fc_load_last(app_user_dir(), d, f), cnt = ok ? fc_nights(f, nn, MAX_NIGHTS) : 0;
    double il = sn_moon_phase(now, &wax);
    if (ok) k = fc_tonight(f, nn, cnt, now);
    char *brief = k >= 0 ? night_brief(&nn[k]) : g_strdup(_("sin pronóstico"));
    char *dn = g_markup_escape_text(d->name, -1), *l2 = g_strdup_printf(_("%s · Luna %.0f %%"), brief, 100 * il), *l2e = g_markup_escape_text(l2, -1);
    set_markup(a->tonight_label, g_strdup_printf("<b>%s · %s</b>\n<small>%s</small>", _("Esta noche"), dn, l2e));
    g_free(brief); g_free(l2e); g_free(l2); g_free(dn); g_free(f); g_free(ev); g_free(line); g_free(name);
    gtk_widget_queue_draw(a->home_graph);
    gtk_widget_queue_draw(a->fc_graph);
    gtk_widget_queue_draw(a->fc_more);
}
