/* Observatorium — íconos de la barra, dibujados con Cairo en 24×24 según el criterio común de la familia
 * (sculptor_icons.h). El equipo y el alfiler son los de Ephemerides.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "ob_icons.h"
#include "sculptor_icons.h"

#include <math.h>

#define INK 0.1, 0.1, 0.15

static void disk(cairo_t *cr, double x, double y, double r)
{
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
}

/* El equipo: un refractor sobre su trípode. */
static void icon_gear(cairo_t *cr)
{
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    /* el tubo, inclinado */
    cairo_save(cr);
    cairo_translate(cr, 12, 10);
    cairo_rotate(cr, -0.5);
    cairo_rectangle(cr, -9, -2.2, 16, 4.4);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.9);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.1);
    cairo_stroke(cr);
    cairo_rectangle(cr, 7, -2.8, 2.5, 5.6);            /* el parasol */
    cairo_fill(cr);
    cairo_rectangle(cr, -11.5, -1, 2.5, 2);            /* el ocular */
    cairo_fill(cr);
    cairo_restore(cr);
    /* el trípode */
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.3);
    cairo_move_to(cr, 12, 11); cairo_line_to(cr, 6, 21.5);
    cairo_move_to(cr, 12, 11); cairo_line_to(cr, 18, 21.5);
    cairo_move_to(cr, 12, 11); cairo_line_to(cr, 12, 21.5);
    cairo_stroke(cr);
}

/* El sitio: un alfiler sobre el horizonte. */
static void icon_site(cairo_t *cr)
{
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.2);
    cairo_move_to(cr, 2, 20.5);
    cairo_line_to(cr, 22, 20.5);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, 12, 19.5);
    cairo_curve_to(cr, 9, 14, 6.5, 11.5, 6.5, 8.5);
    cairo_arc(cr, 12, 8.5, 5.5, M_PI, 2 * M_PI);
    cairo_curve_to(cr, 17.5, 11.5, 15, 14, 12, 19.5);
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, 0.95, 0.5, 0.1);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_stroke(cr);
    disk(cr, 12, 8.5, 2);
    cairo_set_source_rgb(cr, 0.97, 0.97, 0.95);
    cairo_fill(cr);
}

/* El pronóstico: la Luna detrás de una nube. */
static void icon_forecast(cairo_t *cr)
{
    disk(cr, 9, 8.5, 5.5);
    cairo_set_source_rgb(cr, 0.95, 0.8, 0.35);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.1);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, 7, 20.5);
    cairo_arc(cr, 8, 17, 3.5, M_PI / 2, 1.45 * M_PI);
    cairo_arc(cr, 13, 14, 4, 1.05 * M_PI, 1.85 * M_PI);
    cairo_arc(cr, 18, 17, 3.5, 1.4 * M_PI, M_PI / 2);
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, 0.86, 0.9, 0.97);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_stroke(cr);
}

/* Visión nocturna: una luna roja. */
static void icon_night(cairo_t *cr)
{
    cairo_new_path(cr);
    cairo_arc(cr, 12, 12, 8.5, 0.35 * M_PI, 1.65 * M_PI);
    cairo_arc_negative(cr, 16.5, 12, 7.6, 1.52 * M_PI, 0.48 * M_PI);
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, 0.75, 0.1, 0.1);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.1);
    cairo_stroke(cr);
}

/* El mapa: una hoja plegada con un punto. */
static void icon_map(cairo_t *cr)
{
    static const double X[4] = { 2.5, 9, 15.5, 21.5 }, DY[4] = { 0, -2.5, 0, -2.5 };
    cairo_new_path(cr);
    for (int i = 0; i < 4; i++) cairo_line_to(cr, X[i], 6 + DY[i]);
    for (int i = 3; i >= 0; i--) cairo_line_to(cr, X[i], 20 + DY[i]);
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, 0.93, 0.95, 0.88);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.1);
    cairo_stroke(cr);
    for (int i = 1; i < 3; i++) { cairo_move_to(cr, X[i], 6 + DY[i]); cairo_line_to(cr, X[i], 20 + DY[i]); }
    cairo_set_source_rgba(cr, 0.1, 0.1, 0.15, 0.4);
    cairo_stroke(cr);
    disk(cr, 12.4, 11.5, 2.2);
    cairo_set_source_rgb(cr, 0.95, 0.5, 0.1);
    cairo_fill(cr);
}

/* La bitácora: un cuaderno con una estrella en la tapa. */
static void icon_log(cairo_t *cr)
{
    cairo_rectangle(cr, 4.5, 2.5, 15, 19);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.9);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.1);
    cairo_stroke(cr);
    cairo_rectangle(cr, 4.5, 2.5, 3, 19);
    cairo_fill(cr);
    cairo_new_path(cr);
    for (int i = 0; i < 10; i++) {
        double t = i * M_PI / 5 - M_PI / 2, r = i % 2 ? 2 : 4.6;
        cairo_line_to(cr, 13.4 + r * cos(t), 11.8 + r * sin(t));
    }
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, 0.98, 0.82, 0.35);
    cairo_fill(cr);
}

static void icon_log_new(cairo_t *cr)
{
    icon_log(cr);
    disk(cr, 18, 18, 5.2);
    cairo_set_source_rgb(cr, 0.15, 0.6, 0.25);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_line_width(cr, 1.8);
    cairo_move_to(cr, 15, 18); cairo_line_to(cr, 21, 18);
    cairo_move_to(cr, 18, 15); cairo_line_to(cr, 18, 21);
    cairo_stroke(cr);
}

void ob_icons_init(void)
{
    static const SculptorIcon I[] = { { "ob-gear", icon_gear }, { "ob-place", icon_site }, { "ob-forecast", icon_forecast },
                                      { "ob-night", icon_night }, { "ob-map", icon_map },
                                      { "ob-log", icon_log }, { "ob-log-new", icon_log_new } };
    sculptor_icons_add(I, (int)(sizeof I / sizeof *I));
}
