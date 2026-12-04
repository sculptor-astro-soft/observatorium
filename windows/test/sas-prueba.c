/* sas-prueba — programa de prueba de la pila GTK2 de Sculptor Astro Soft para Windows 7 en adelante.
 *
 * Prueba lo que más puede fallar en Windows: la ventana GTK con el tema de Windows, Cairo y Pango con las fuentes
 * de la familia cargadas desde la carpeta del programa, textos y nombres de archivo con tildes y eñes, la carpeta de
 * configuración del usuario, abrir imágenes (PNG con libpng; JPEG, TIFF, GIF y BMP con GDI+) y un hilo de cálculo.
 * Escribe todo en sas-prueba-informe.txt, junto al programa (o en %APPDATA% si la carpeta no se puede escribir).
 *
 * Copyright (C) 2026 Santiago Roland, Sculptor Astro Soft. GPL v3 o posterior. */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <cairo.h>
#include <pango/pangocairo.h>
#include <math.h>
#include <string.h>

static GString *informe;
static GtkWidget *texto;
static char *carpeta;           /* la carpeta de instalación (la de bin\..) */
static int fuentes_cargadas;

static void anotar(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    g_string_append(informe, s);
    g_string_append_c(informe, '\n');
    if (texto) {
        GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(texto));
        GtkTextIter fin;
        gtk_text_buffer_get_end_iter(b, &fin);
        gtk_text_buffer_insert(b, &fin, s, -1);
        gtk_text_buffer_insert(b, &fin, "\n", -1);
    }
    g_free(s);
}

/* La versión real de Windows: GetVersionEx miente desde 8.1 sin manifiesto, RtlGetVersion no. */
static void version_de_windows(void)
{
    typedef LONG (WINAPI *RtlGetVersionFn)(OSVERSIONINFOEXW *);
    OSVERSIONINFOEXW v = { .dwOSVersionInfoSize = sizeof v };
    RtlGetVersionFn f = (RtlGetVersionFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (f && f(&v) == 0) {
        const char *nombre = "?";
        if (v.dwMajorVersion == 6 && v.dwMinorVersion == 1) nombre = "Windows 7";
        else if (v.dwMajorVersion == 6 && v.dwMinorVersion == 2) nombre = "Windows 8";
        else if (v.dwMajorVersion == 6 && v.dwMinorVersion == 3) nombre = "Windows 8.1";
        else if (v.dwMajorVersion == 10 && v.dwBuildNumber >= 22000) nombre = "Windows 11";
        else if (v.dwMajorVersion == 10) nombre = "Windows 10";
        else if (v.dwMajorVersion == 6 && v.dwMinorVersion == 0) nombre = "Windows Vista";
        else if (v.dwMajorVersion == 5) nombre = "Windows XP";
        BOOL wow = FALSE;
        IsWow64Process(GetCurrentProcess(), &wow);
        anotar("Sistema: %s (%lu.%lu, compilación %lu, SP %u), %s", nombre, v.dwMajorVersion, v.dwMinorVersion,
               v.dwBuildNumber, v.wServicePackMajor, wow ? "de 64 bits (el programa corre en 32)" : "de 32 bits");
    }
}

/* Las fuentes de la presentación, solo para este proceso (como fontconfig en Linux). */
static void cargar_fuentes(void)
{
    const char *nombres[] = { "MarcellusSC-Regular.ttf", "EBGaramond-Italic.ttf" };
    for (int i = 0; i < 2; i++) {
        char *ruta = g_build_filename(carpeta, "share", "fonts", nombres[i], NULL);
        wchar_t *w = g_utf8_to_utf16(ruta, -1, NULL, NULL, NULL);
        int n = w ? AddFontResourceExW(w, FR_PRIVATE, 0) : 0;
        anotar("Fuente %s: %s", nombres[i], n > 0 ? "cargada" : "NO se pudo cargar");
        fuentes_cargadas += n > 0;
        g_free(w);
        g_free(ruta);
    }
}

/* Un medallón como el de las apps: dorado sobre azul noche, con Pango y las dos fuentes. */
static gboolean dibujar(GtkWidget *w, GdkEventExpose *ev, gpointer data)
{
    (void)ev; (void)data;
    cairo_t *cr = gdk_cairo_create(w->window);
    int W = w->allocation.width, H = w->allocation.height;
    cairo_set_source_rgb(cr, 0x0b / 255.0, 0x12 / 255.0, 0x20 / 255.0);
    cairo_paint(cr);
    double r = MIN(W, H) * 0.36, cx = H * 0.5, cy = H * 0.5;
    cairo_set_source_rgb(cr, 0xd9 / 255.0, 0xb0 / 255.0, 0x54 / 255.0);
    cairo_set_line_width(cr, 2.5);
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1);
    cairo_arc(cr, cx, cy, r * 0.86, 0, 2 * M_PI);
    cairo_stroke(cr);
    for (int i = 0; i < 72; i++) {           /* las marcas del aro de astrolabio */
        double a = i * M_PI / 36, l = (i % 6 == 0) ? 0.12 : 0.06;
        cairo_move_to(cr, cx + r * 0.86 * cos(a), cy + r * 0.86 * sin(a));
        cairo_line_to(cr, cx + r * (0.86 + l) * cos(a), cy + r * (0.86 + l) * sin(a));
    }
    cairo_stroke(cr);
    /* la constelación de Sculptor, estrellas y líneas */
    static const double est[][2] = { {-0.45, 0.25}, {-0.15, 0.05}, {0.10, -0.20}, {0.35, -0.05}, {0.40, 0.30} };
    for (int i = 0; i < 5; i++) {
        double x = cx + r * 0.7 * est[i][0], y = cy + r * 0.7 * est[i][1];
        if (i) cairo_line_to(cr, x, y); else cairo_move_to(cr, x, y);
    }
    cairo_stroke(cr);
    for (int i = 0; i < 5; i++) {
        cairo_arc(cr, cx + r * 0.7 * est[i][0], cy + r * 0.7 * est[i][1], 3.5, 0, 2 * M_PI);
        cairo_fill(cr);
    }

    PangoLayout *ly = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string("Marcellus SC 30");
    pango_layout_set_font_description(ly, fd);
    pango_layout_set_text(ly, "Sculptor Observatorium", -1);
    cairo_move_to(cr, H + 10, H * 0.22);
    pango_cairo_show_layout(cr, ly);
    pango_font_description_free(fd);

    fd = pango_font_description_from_string("EB Garamond Italic 17");
    pango_layout_set_font_description(ly, fd);
    pango_layout_set_text(ly, "The Sculptor Astro Soft desktop suite, on Windows", -1);
    cairo_move_to(cr, H + 12, H * 0.50);
    pango_cairo_show_layout(cr, ly);
    pango_font_description_free(fd);

    fd = pango_font_description_from_string("Sans 11");
    pango_layout_set_font_description(ly, fd);
    pango_layout_set_text(ly, "Ñandú, Júpiter, ángulo de posición 12,5°, ½ λ, “comillas”, α Sculptoris", -1);
    cairo_set_source_rgb(cr, 0.85, 0.85, 0.85);
    cairo_move_to(cr, H + 12, H * 0.74);
    pango_cairo_show_layout(cr, ly);
    pango_font_description_free(fd);
    g_object_unref(ly);
    cairo_destroy(cr);
    return TRUE;
}

/* ¿Qué familia usó Pango de verdad? Si las fuentes no se cargaron, Windows pone otra parecida. */
static void comprobar_fuentes_en_pango(GtkWidget *w)
{
    PangoContext *ctx = gtk_widget_get_pango_context(w);
    PangoFontFamily **fam;
    int n;
    pango_context_list_families(ctx, &fam, &n);
    int marcellus = 0, garamond = 0;
    for (int i = 0; i < n; i++) {
        const char *s = pango_font_family_get_name(fam[i]);
        if (g_str_has_prefix(s, "Marcellus")) marcellus = 1;
        if (g_str_has_prefix(s, "EB Garamond")) garamond = 1;
    }
    g_free(fam);
    anotar("Pango ve %d familias de fuentes; Marcellus SC: %s; EB Garamond: %s", n,
           marcellus ? "sí" : "NO", garamond ? "sí" : "NO");
}

/* Escribir y leer un archivo con eñe en la carpeta de configuración del usuario. */
static void probar_archivos(void)
{
    const char *conf = g_get_user_config_dir();
    anotar("Carpeta de configuración: %s", conf);
    char *dir = g_build_filename(conf, "sculptor-astro-soft", "prueba-ñandú", NULL);
    int ok_dir = g_mkdir_with_parents(dir, 0755) == 0;
    char *f = g_build_filename(dir, "Júpiter con eñe.txt", NULL);
    GError *e = NULL;
    int ok_w = g_file_set_contents(f, "Ñandú — prueba de UTF-8 en nombres de archivo\n", -1, &e);
    char *leido = NULL;
    int ok_r = ok_w && g_file_get_contents(f, &leido, NULL, NULL) && strstr(leido, "Ñandú");
    anotar("Carpeta con eñe: %s; escribir: %s; leer: %s", ok_dir ? "bien" : "MAL", ok_w ? "bien" : "MAL",
           ok_r ? "bien" : "MAL");
    if (e) { anotar("  error: %s", e->message); g_error_free(e); }
    g_free(leido); g_free(f); g_free(dir);
}

/* Un hilo que calcula algo, como los integradores de Mechanica o el seeing de Telescopium. */
static gpointer calcular(gpointer data)
{
    (void)data;
    double s = 0;
    for (long i = 1; i <= 20000000; i++) s += 1.0 / ((double)i * i);
    return g_strdup_printf("%.9f", sqrt(6 * s));
}

static void probar_hilos(void)
{
    gint64 t0 = g_get_monotonic_time();
    GThread *t = g_thread_new("calculo", calcular, NULL);
    char *pi = g_thread_join(t);
    anotar("Hilo: π ≈ %s en %.2f s; núcleos: %u", pi, (g_get_monotonic_time() - t0) / 1e6, g_get_num_processors());
    g_free(pi);
}

static void abrir_imagen(GtkWidget *b, gpointer win)
{
    (void)b;
    GtkWidget *d = gtk_file_chooser_dialog_new("Abrir una imagen (PNG, JPG, TIFF, BMP, GIF)", GTK_WINDOW(win),
        GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
        char *f = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
        GError *e = NULL;
        GdkPixbuf *p = gdk_pixbuf_new_from_file(f, &e);
        if (p) {
            anotar("Imagen «%s»: %d × %d, %d canales", f, gdk_pixbuf_get_width(p), gdk_pixbuf_get_height(p),
                   gdk_pixbuf_get_n_channels(p));
            g_object_unref(p);
        } else {
            anotar("Imagen «%s»: NO se pudo abrir (%s)", f, e ? e->message : "?");
            if (e) g_error_free(e);
        }
        g_free(f);
    }
    gtk_widget_destroy(d);
}

static void guardar_informe(void)
{
    char *f = g_build_filename(carpeta, "sas-prueba-informe.txt", NULL);
    if (!g_file_set_contents(f, informe->str, -1, NULL)) {
        g_free(f);
        f = g_build_filename(g_get_user_config_dir(), "sculptor-astro-soft", "sas-prueba-informe.txt", NULL);
        g_file_set_contents(f, informe->str, -1, NULL);
    }
    anotar("Informe guardado en %s", f);
    g_free(f);
}

static void al_cerrar(GtkWidget *w, gpointer d) { (void)w; (void)d; guardar_informe(); gtk_main_quit(); }
static void boton_guardar(GtkWidget *w, gpointer d) { (void)w; (void)d; guardar_informe(); }

int main(int argc, char **argv)
{
    informe = g_string_new("Sculptor Astro Soft — prueba de la pila GTK2 para Windows\n\n");
    carpeta = g_win32_get_package_installation_directory_of_module(NULL);
    cargar_fuentes();
    gtk_init(&argc, &argv);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Sculptor Astro Soft — prueba de Windows");
    gtk_window_set_default_size(GTK_WINDOW(win), 820, 560);
    char *icono = g_build_filename(carpeta, "share", "icons", "sculptor-astro-soft.png", NULL);
    gtk_window_set_icon_from_file(GTK_WINDOW(win), icono, NULL);
    g_free(icono);
    g_signal_connect(win, "destroy", G_CALLBACK(al_cerrar), NULL);

    GtkWidget *caja = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(caja), 8);
    gtk_container_add(GTK_CONTAINER(win), caja);

    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, 780, 200);
    g_signal_connect(area, "expose-event", G_CALLBACK(dibujar), NULL);
    gtk_box_pack_start(GTK_BOX(caja), area, FALSE, FALSE, 0);

    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    texto = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(texto), FALSE);
    gtk_container_add(GTK_CONTAINER(sc), texto);
    gtk_box_pack_start(GTK_BOX(caja), sc, TRUE, TRUE, 0);

    GtkWidget *botones = gtk_hbutton_box_new();
    gtk_button_box_set_layout(GTK_BUTTON_BOX(botones), GTK_BUTTONBOX_END);
    gtk_box_set_spacing(GTK_BOX(botones), 6);
    GtkWidget *b1 = gtk_button_new_with_mnemonic("_Abrir una imagen…");
    g_signal_connect(b1, "clicked", G_CALLBACK(abrir_imagen), win);
    GtkWidget *b2 = gtk_button_new_from_stock(GTK_STOCK_SAVE);
    g_signal_connect(b2, "clicked", G_CALLBACK(boton_guardar), NULL);
    GtkWidget *b3 = gtk_button_new_from_stock(GTK_STOCK_QUIT);
    g_signal_connect_swapped(b3, "clicked", G_CALLBACK(gtk_widget_destroy), win);
    gtk_container_add(GTK_CONTAINER(botones), b1);
    gtk_container_add(GTK_CONTAINER(botones), b2);
    gtk_container_add(GTK_CONTAINER(botones), b3);
    gtk_box_pack_start(GTK_BOX(caja), botones, FALSE, FALSE, 0);

    /* lo anotado antes de que existiera la vista de texto */
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(texto)), informe->str, -1);
    version_de_windows();
    anotar("Carpeta del programa: %s", carpeta);
    anotar("GTK %d.%d.%d, GLib %d.%d.%d, Cairo %s, Pango %s", gtk_major_version, gtk_minor_version,
           gtk_micro_version, glib_major_version, glib_minor_version, glib_micro_version, cairo_version_string(),
           pango_version_string());
    GtkSettings *st = gtk_settings_get_default();
    char *tema = NULL;
    g_object_get(st, "gtk-theme-name", &tema, NULL);
    anotar("Tema de GTK: %s", tema ? tema : "?");
    g_free(tema);
    comprobar_fuentes_en_pango(win);
    probar_archivos();
    probar_hilos();
    anotar("\nSi el medallón de arriba se ve con letras romanas (Marcellus SC) y en itálica (EB Garamond), y las");
    anotar("líneas de arriba dicen «bien» y «sí», la pila anda. Probá también «Abrir una imagen…» con un PNG y un JPG.");
    anotar("Al cerrar se guarda este informe en sas-prueba-informe.txt, junto a la carpeta bin.");

    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
