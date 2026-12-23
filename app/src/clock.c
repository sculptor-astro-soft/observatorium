/* Observatorium — la hora local y la UTC, siempre a la vista, y el desvío del reloj de la PC por NTP.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/sastime.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../core/sas_compat.h"

/* «UTC−03:00», con el signo menos de verdad */
static void zone_text(double h, char *out, size_t n)
{
    int m = (int)floor(fabs(h) * 60 + 0.5);
    snprintf(out, n, "UTC%s%02d:%02d", h < 0 ? "−" : "+", m / 60 % 100, m % 60);
}

void clock_times(double unix_s, char *local, size_t nl, char *utc, size_t nu)
{
    /* el segundo que corre, sin redondear al que viene */
    double s = floor(unix_s), jd = s / 86400 + 2440587.5, off = sas_utc_offset(jd, NAN);
    char z[24];
    int l = (int)fmod(s + floor(off * 3600 + 0.5) + 86400, 86400), u = (int)fmod(s, 86400);
    zone_text(off, z, sizeof z);
    snprintf(local, nl, "%02d:%02d:%02d (%s)", l / 3600, l / 60 % 60, l % 60, z);
    snprintf(utc, nu, "%02d:%02d:%02d UTC", u / 3600, u / 60 % 60, u % 60);
}

char *clock_offset_text(const SntpSample *s, int brief)
{
    if (fabs(s->offset) < 0.005) return g_strdup_printf(_("está en hora (±%.2f s)"), s->error);
    if (brief) return g_strdup_printf(s->offset > 0 ? _("atrasa %.2f s") : _("adelanta %.2f s"), fabs(s->offset));
    return g_strdup_printf(s->offset > 0 ? _("atrasa %.2f s (±%.2f s)") : _("adelanta %.2f s (±%.2f s)"), fabs(s->offset), s->error);
}

int clock_current(App *a, SntpSample *out)
{
    if (!sntp_current(&a->clock, sntp_now(), sntp_uptime())) return 0;
    *out = a->clock;
    return 1;
}

/* ------------------------------------------------------------------ la tira junto al menú */
static void show(App *a)
{
    char loc[48], utc[24], *off = NULL, *tip = NULL;
    double now = sntp_now();
    SntpSample s;
    int ok = clock_current(a, &s), bad = ok && fabs(s.offset) > SNTP_ALERT;
    clock_times(now, loc, sizeof loc, utc, sizeof utc);
    char *m = g_markup_printf_escaped("<b>%s</b>  ·  <b>%s</b>", loc, utc);
    gtk_label_set_markup(GTK_LABEL(a->clock_time), m);
    g_free(m);
    if (a->clock_busy) {
        off = g_strdup(_("Reloj: consultando…"));
        tip = g_strdup(_("Se consultan servidores de hora públicos (NTP)."));
    } else if (ok) {
        char *t = clock_offset_text(&s, bad);        /* en alerta, corto: que entre en 1024 px */
        off = g_strdup_printf(_("Reloj: %s"), t);
        g_free(t);
        tip = g_strdup_printf(_("El reloj de esta PC contra UTC, por NTP (%s, hace %.0f min).\nUTC = reloj %+.3f s, con ±%.3f s de error.\n"
                                "La hora que se ve es la de la PC, sin corregir."), s.server, floor((now - s.at) / 60), s.offset, s.error);
    } else if (a->clock_failed) {
        off = g_strdup(_("Reloj: sin respuesta"));
        tip = g_strdup(_("No contestó ningún servidor de hora: no hay conexión, o la red bloquea NTP (UDP 123)."));
    } else {
        int had = a->clock.at > 0;
        off = g_strdup(had ? _("Reloj: comprobar de nuevo") : _("Reloj sin comprobar"));
        tip = g_strdup(had ? _("Cambió la hora de la PC o pasaron 12 horas desde la última comprobación.")
                           : _("«Comprobar» compara el reloj de esta PC con UTC. Consulta servidores de hora públicos (NTP)."));
    }
    /* la alerta no depende solo del color: de noche ya es todo rojo */
    m = bad ? g_markup_printf_escaped("<span foreground='%s'><b>⚠ %s</b></span>", a->st.night ? "#ff3030" : "#c00000", off)
            : g_markup_escape_text(off, -1);
    gtk_label_set_markup(GTK_LABEL(a->clock_text), m);
    gtk_widget_set_tooltip_text(a->clock_bar, tip);
    gtk_widget_set_visible(a->clock_help, bad);
    gtk_widget_set_visible(a->clock_check, !a->clock_busy);
    g_free(m);
    g_free(off);
    g_free(tip);
}

static gboolean tick(gpointer d)
{
    App *a = d;
    show(a);
    double now = sntp_now();
    g_timeout_add((guint)((1 - (now - floor(now))) * 1000) + 5, tick, a);    /* justo al cambiar el segundo */
    return FALSE;
}

typedef struct { App *a; SntpSample s; int ok; } Job;

static gboolean measured(gpointer d)
{
    Job *j = d;
    App *a = j->a;
    a->clock_busy = 0;
    a->clock_failed = !j->ok;
    if (j->ok) {
        a->clock = j->s;
        clock_log(&j->s);
        if (fabs(j->s.offset) > SNTP_ALERT)
            app_status(a, _("El reloj de la PC está a más de medio segundo de UTC: conviene ponerlo en hora antes de medir."));
        else app_status(a, _("Reloj comprobado."));
    } else app_status(a, _("No contestó ningún servidor de hora: no hay conexión, o la red bloquea NTP (UDP 123)."));
    show(a);
    g_free(j);
    return FALSE;
}

static gpointer worker(gpointer d)
{
    Job *j = d;
    j->ok = sntp_measure(&j->s);
    g_idle_add(measured, j);
    return NULL;
}

void clock_check(App *a)
{
    if (a->clock_busy) return;
    a->clock_busy = 1;
    Job *j = g_new0(Job, 1);
    j->a = a;
    g_thread_unref(g_thread_new("ntp", worker, j));
    show(a);
}

void clock_log(const SntpSample *s)
{
    g_mkdir_with_parents(app_user_dir(), 0755);
    sntp_log_add(app_user_dir(), s);
}

static void on_check(GtkButton *b, App *a) { clock_check(a); }
static void on_help(GtkButton *b, App *a) { clock_help(a); }

static GtkWidget *small_button(const char *text, GCallback cb, App *a)
{
    GtkWidget *b = gtk_button_new_with_label(text);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_HALF);
    gtk_widget_set_can_focus(b, FALSE);
    g_signal_connect(b, "clicked", cb, a);
    return b;
}

GtkWidget *clock_build(App *a)
{
    GtkWidget *h = gtk_hbox_new(FALSE, 8), *e = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(e), FALSE);
    a->clock_time = gtk_label_new("");
    a->clock_text = gtk_label_new("");
    a->clock_check = small_button(_("Comprobar"), G_CALLBACK(on_check), a);
    a->clock_help = small_button(_("Ponerlo en hora…"), G_CALLBACK(on_help), a);
    gtk_widget_set_no_show_all(a->clock_help, TRUE);
    gtk_box_pack_start(GTK_BOX(h), a->clock_time, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(h), a->clock_text, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(h), a->clock_help, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(h), a->clock_check, FALSE, FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(h), 1);
    gtk_container_add(GTK_CONTAINER(e), h);
    a->clock_bar = e;
    tick(a);
    return e;
}

/* ------------------------------------------------------------------ cómo poner la PC en hora */
static char *how_to(void)
{
    GString *g = g_string_new(NULL);
#if defined(_WIN32)
    g_string_append(g, _("En una consola abierta como administrador:"));
    g_string_append(g, "\n\n    net start w32time\n    w32tm /resync\n\n");
    g_string_append(g, _("O sin consola. En Windows 10 y 11: Configuración → Hora e idioma → Fecha y hora → Sincronizar ahora. En Windows 7 y 8: "
                         "Panel de control → Fecha y hora → Hora de Internet → Cambiar la configuración → Actualizar ahora."));
#elif defined(__linux__)
    if (g_file_test("/run/systemd/system", G_FILE_TEST_IS_DIR)) {
        g_string_append(g, _("Que el sistema se ponga en hora solo, y ver si ya lo hace:"));
        g_string_append(g, "\n\n    sudo timedatectl set-ntp true\n    timedatectl status\n\n");
    } else if (g_file_test("/etc/slackware-version", G_FILE_TEST_EXISTS)) {
        g_string_append(g, _("En Slackware, como root: quitar el # de las líneas «server» de /etc/ntp.conf y arrancar el servicio, que queda también para los próximos inicios:"));
        g_string_append(g, "\n\n    chmod +x /etc/rc.d/rc.ntpd\n    /etc/rc.d/rc.ntpd start\n\n");
    }
    g_string_append(g, _("Si el sistema usa chrony, corregir ahora y ver cómo quedó:"));
    g_string_append(g, "\n\n    sudo chronyc makestep\n    chronyc tracking");
#else
    g_string_append(g, _("Con el servicio ntpd, como root. En FreeBSD:"));
    g_string_append(g, "\n\n    sysrc ntpd_enable=YES ntpd_sync_on_start=YES\n    service ntpd restart\n\n");
    g_string_append(g, _("En NetBSD, ntpd=YES y ntpdate=YES en /etc/rc.conf, y después:"));
    g_string_append(g, "\n\n    service ntpdate start\n    service ntpd start");
#endif
    return g_string_free(g, FALSE);
}

void clock_help(App *a)
{
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Poner en hora la PC"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    char *h = how_to(), *t = g_strdup_printf("%s\n\n%s", h, _("Después, «Comprobar» otra vez."));
    GtkWidget *l = gtk_label_new(t);
    gtk_label_set_selectable(GTK_LABEL(l), TRUE);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_widget_set_size_request(l, 480, -1);
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0);
    gtk_misc_set_padding(GTK_MISC(l), 12, 12);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), l, TRUE, TRUE, 0);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_CLOSE);
    gtk_widget_show_all(d);
    gtk_widget_grab_focus(gtk_dialog_get_widget_for_response(GTK_DIALOG(d), GTK_RESPONSE_CLOSE));
    gtk_label_select_region(GTK_LABEL(l), 0, 0);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_free(h);
    g_free(t);
}
