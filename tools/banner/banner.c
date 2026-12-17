/*
 * banner.c — draws the start-up window of a Sculptor Astro Soft desktop app to a PNG, for the top of its README.
 *
 * It compiles the app's own splash.c (the same file in every app) with its own medallion (splash_img.h) and
 * fonts (data/fonts), so the banner is exactly what the app shows while it loads; only the window is replaced
 * by an image, drawn at twice the size so it stays sharp on screens with more density. If a medallion of
 * 336 px is given, it replaces the compiled-in one of 168 px.
 *
 *   banner OUT.png "Title" "Tagline" VERSION [medallion-336.png]
 *
 * Built and run by banner.sh, from the app's folder (so data/fonts is found).
 */
#include <gtk/gtk.h>
#include <pango/pangocairo.h>
#include <stdio.h>

#define BANNER_W 600            /* the size of the window in splash.c */
#define BANNER_H 256
#define BANNER_SCALE 2

static cairo_surface_t *banner_surface;
static GdkPixbuf *banner_hi;    /* the 336 px medallion, if given */

static cairo_t *banner_cr(void) {
    cairo_t *cr = cairo_create(banner_surface);
    cairo_scale(cr, BANNER_SCALE, BANNER_SCALE);
    return cr;
}

static void banner_alloc(GtkAllocation *al) { al->x = al->y = 0; al->width = BANNER_W; al->height = BANNER_H; }

static void banner_logo(cairo_t *cr, const GdkPixbuf *lo, double x, double y) {
    if (!banner_hi) { gdk_cairo_set_source_pixbuf(cr, lo, x, y); return; }
    double sx = (double)gdk_pixbuf_get_width(lo) / gdk_pixbuf_get_width(banner_hi);
    gdk_cairo_set_source_pixbuf(cr, banner_hi, 0, 0);
    cairo_matrix_t m;                    /* from the window to the medallion of 336: back to (x, y), then 1 / sx */
    cairo_matrix_init_scale(&m, 1 / sx, 1 / sx);
    cairo_matrix_translate(&m, -x, -y);
    cairo_pattern_set_matrix(cairo_get_source(cr), &m);
}

/* splash.c draws into a window; here, into the image. */
#define gdk_cairo_create(win) banner_cr()
#define gtk_widget_get_allocation(w, al) banner_alloc(al)
#define gdk_cairo_set_source_pixbuf(cr, pb, x, y) banner_logo(cr, pb, x, y)
#include "splash.c"
#undef gdk_cairo_set_source_pixbuf
#include "splash_img.h"

int main(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr, "uso: banner OUT.png TÍTULO DESCRIPCIÓN VERSIÓN [MEDALLÓN-336.png]\n");
        return 2;
    }
    load_fonts();
    GdkPixbufLoader *l = gdk_pixbuf_loader_new();
    if (gdk_pixbuf_loader_write(l, splash_png, sizeof splash_png, NULL) && gdk_pixbuf_loader_close(l, NULL)) {
        logo = gdk_pixbuf_loader_get_pixbuf(l);
        g_object_ref(logo);
        logo_rows();
    }
    g_object_unref(l);
    if (argc > 5 && argv[5][0]) {
        GError *err = NULL;
        banner_hi = gdk_pixbuf_new_from_file(argv[5], &err);
        if (!banner_hi) { fprintf(stderr, "banner: %s\n", err->message); return 1; }
    }
    tx.title = argv[2];
    tx.tagline = argv[3];
    tx.version = argv[4];
    frac = 1;
    snprintf(msg, sizeof msg, "%s", _("Listo."));
    banner_surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, BANNER_W * BANNER_SCALE, BANNER_H * BANNER_SCALE);
    expose(NULL, NULL, NULL);
    cairo_status_t s = cairo_surface_write_to_png(banner_surface, argv[1]);
    cairo_surface_destroy(banner_surface);
    if (s != CAIRO_STATUS_SUCCESS) { fprintf(stderr, "banner: %s: %s\n", argv[1], cairo_status_to_string(s)); return 1; }
    return 0;
}
