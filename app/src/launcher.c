/* Observatorium — las otras apps de la suite: abre las instaladas y dice cómo instalar las que faltan. No instala nada
 * por su cuenta.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../core/sas_compat.h"

static const struct { const char *id, *name, *what; } SUITE[] = {
    { "uranographia", "Uranographia", N_("Mapas estelares") },
    { "photometria", "Photometria", N_("Procesamiento y fotometría") },
    { "astrometria", "Astrometria", N_("Astrometría y órbitas") },
    { "heliographia", "Heliographia", N_("Manchas solares") },
    { "selenographia", "Selenographia", N_("La Luna") },
    { "planetographia", "Planetographia", N_("Apilado planetario") },
    { "telescopium", "Telescopium", N_("Óptica, star test y seeing") },
    { "mechanica", "Mechanica", N_("Integración de N cuerpos") },
    { "ephemerides", "Ephemerides", N_("Efemérides y planificación") },
};

/* Junto a este programa (el mismo PREFIX, o bin\ en Windows) y, si no, en el PATH. */
char *launcher_find(const char *id)
{
    char *p = NULL;
#ifdef _WIN32
    char top[700];
    if (sas_prog_dir(top, sizeof top)) p = g_strdup_printf("%s\\bin\\%s.exe", top, id);
#else
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) n = readlink("/proc/curproc/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        char *d = g_path_get_dirname(exe);
        p = g_build_filename(d, id, NULL);
        g_free(d);
    }
#endif
    if (p && g_file_test(p, G_FILE_TEST_IS_REGULAR) && g_file_test(p, G_FILE_TEST_IS_EXECUTABLE)) return p;
    g_free(p);
    return g_find_program_in_path(id);
}

void open_uri(GtkWidget *w, const char *uri)
{
    GError *e = NULL;
    if (!gtk_show_uri(gtk_widget_get_screen(w), uri, GDK_CURRENT_TIME, &e)) {
        g_clear_error(&e);
        char *argv[] = { (char *)"xdg-open", (char *)uri, NULL };
        g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
    }
}

static void how_to_install(App *a, int i)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_NONE,
                                          _("%s no está instalada"), SUITE[i].name);
#ifdef _WIN32
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),
        _("Está en el instalador de la suite Observatorium: volvé a abrirlo y marcala. Su página tiene la descarga."));
#else
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),
        _("Desde la carpeta del repositorio observatorium:\n\n./install.sh %s\n\nSu página tiene los detalles para cada sistema."), SUITE[i].id);
#endif
    gtk_dialog_add_buttons(GTK_DIALOG(d), _("Abrir su página"), 1, GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    if (gtk_dialog_run(GTK_DIALOG(d)) == 1) {
        char *u = g_strdup_printf("https://sculptor-astro.net/%sescritorio/%s.html", strcmp(i18n_lang(), "es") ? "en/" : "", SUITE[i].id);
        open_uri(a->win, u);
        g_free(u);
    }
    gtk_widget_destroy(d);
}

static void on_app(GtkButton *b, App *a)
{
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "app"));
    char *p = launcher_find(SUITE[i].id);
    if (!p) { launcher_fill(a); how_to_install(a, i); return; }
    char *argv[] = { p, NULL };
    GError *e = NULL;
    if (g_spawn_async(NULL, argv, NULL, 0, NULL, NULL, NULL, &e)) app_status(a, _("Abriendo %s…"), SUITE[i].name);
    else { ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo abrir %s: %s"), SUITE[i].name, e->message); g_error_free(e); }
    g_free(p);
}

void launcher_fill(App *a)
{
    /* solo si cambió algo: se llama cada vez que la ventana vuelve al frente */
    static int before = -1;
    int now = 0;
    for (guint i = 0; i < G_N_ELEMENTS(SUITE); i++) {
        char *p = launcher_find(SUITE[i].id);
        if (p) now |= 1 << i;
        g_free(p);
    }
    if (a->st.night) now |= 1 << 30;
    if (now == before) return;
    before = now;
    GList *l = gtk_container_get_children(GTK_CONTAINER(a->apps_box));
    for (GList *k = l; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(l);
    GtkIconTheme *th = gtk_icon_theme_get_default();
    for (guint i = 0; i < G_N_ELEMENTS(SUITE); i++) {
        int has = now >> i & 1;
        GtkWidget *b = gtk_button_new(), *h = gtk_hbox_new(FALSE, 6), *n = gtk_label_new(NULL);
        GtkWidget *im = has && gtk_icon_theme_has_icon(th, SUITE[i].id) ? gtk_image_new_from_icon_name(SUITE[i].id, GTK_ICON_SIZE_MENU)
                      : gtk_image_new_from_stock(has ? GTK_STOCK_EXECUTE : GTK_STOCK_SAVE, GTK_ICON_SIZE_MENU);
        char *m = has ? g_strdup(SUITE[i].name) : g_strdup_printf("<span foreground=\"%s\">%s · <i>%s</i></span>",
                                                                  a->st.night ? "#800000" : "#666666", SUITE[i].name, _("Instalar"));
        gtk_label_set_markup(GTK_LABEL(n), m);
        g_free(m);
        gtk_misc_set_alignment(GTK_MISC(n), 0, 0.5);
        if (!a->st.night) gtk_box_pack_start(GTK_BOX(h), im, FALSE, FALSE, 0);   /* de noche, nada de color */
        else { g_object_ref_sink(im); g_object_unref(im); }
        gtk_box_pack_start(GTK_BOX(h), n, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(b), h);
        gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
        gtk_widget_set_tooltip_text(b, _(SUITE[i].what));
        g_object_set_data(G_OBJECT(b), "app", GINT_TO_POINTER(i));
        g_signal_connect(b, "clicked", G_CALLBACK(on_app), a);
        gtk_box_pack_start(GTK_BOX(a->apps_box), b, FALSE, FALSE, 0);
    }
    gtk_widget_show_all(a->apps_box);
}
