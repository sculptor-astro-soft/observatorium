/* Observatorium — la pestaña «Plan»: lo que Ephemerides calculó para esta noche, como guía de la bitácora. Se importan uno o
 * varios planes, siempre de esta noche; no se editan acá. Cada objeto es un bloque desde que está bien ubicado hasta que deja
 * de estarlo, con las horas hacia abajo, como en Ephemerides; el clic derecho lo envía a la bitácora y queda en gris.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "app.h"
#include "i18n.h"
#include "../core/json.h"
#include "../core/nightplan.h"
#include "../core/sastime.h"
#include "../core/skynight.h"

#include <glib/gstdio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

#define HOUR 3600000LL
#define PX_HOUR 66.0
#define LEFT 46                 /* las horas y la franja del cielo */
#define LANE 24                 /* lo menos que ocupa un carril */
#define HEAD 24

typedef struct { double x, y, w, h; int obj; } Hit;

static struct {
    App       *a;
    GtkWidget *title, *which, *remove, *head, *area, *sw, *detail, *bar, *empty, *board;
    char       date[12];        /* la noche que se muestra */
    long long  from, to;        /* esa noche, de mediodía a mediodía */
    NightPlan *p;
    int        n;
    NpObject  *o;
    int        no;
    char      *done;            /* 0 no; 1 está en la bitácora; 2 marcado a mano */
    long long  t0, t1;          /* lo que abarca el tablero */
    int        width[NP_COLS], nlane[NP_COLS], count[NP_COLS], *lane;
    Hit       *hit;
    int        nhit, hover, sel;
} P;

static const char *const COL[NP_COLS] = { N_("Luna, Sol y planetas"), N_("Cúmulos"), N_("Nebulosas y galaxias"), N_("Dobles y cometas"), N_("Fenómenos") };

/* ------------------------------------------------------------------ la noche */
static const SasSite *site(const App *a)
{
    static SasSite none;
    none.tz_hours = NAN;
    return a->cur >= 0 ? &a->st.profile.sites[a->cur] : &none;
}

/* La fecha de la tarde de esta noche. Después de salir el Sol ya es la que viene, salvo que la bitácora siga abierta. */
static void this_night(App *a, char *date, long long *from, long long *to)
{
    const SasSite *s = site(a);
    double now = sas_jd_now(), off = sas_utc_offset(now, NAN) / 24;
    if (a->cur >= 0) {
        SkyNight k;
        sn_night(now, s->lat, s->lon, &k);
        off = site_offset(s, now) / 24;
        if (!isnan(k.sunrise) && now > k.sunrise && log_open_now(a) < 0) now += 0.5;
    }
    double noon = floor(now + off);             /* un JD entero es un mediodía */
    sas_fmt_iso(noon, date, 11, ' ');
    date[10] = 0;
    *from = log_ms(noon - off);
    *to = *from + 24 * HOUR;
}

/* «jue 24/12» de una fecha escrita 2026-12-24. */
static void day_text(const char *date, char *out, size_t n)
{
    double jd;
    char iso[24];
    SasSite utc;
    memset(&utc, 0, sizeof utc);
    snprintf(iso, sizeof iso, "%.10s 12:00", date);
    if (sas_parse_iso(iso, &jd)) fmt_local(&utc, jd, "day", out, n);
    else snprintf(out, n, "%s", date);
}

static void hm(long long ms, char *out, size_t n) { fmt_local(site(P.a), log_jd(ms), "hm", out, n); }

/* ------------------------------------------------------------------ leer */
static unsigned chosen(void)
{
    int k = gtk_combo_box_get_active(GTK_COMBO_BOX(P.which));
    return P.n < 2 || k < 1 ? ~0u : 1u << (k - 1);
}

static void done_fill(void)
{
    App *a = P.a;
    for (int i = 0; i < P.no; i++)
        P.done[i] = np_seen(&P.o[i], a->log, a->nlog, P.from, P.to) ? 1 : np_marked(app_user_dir(), P.date, P.o[i].id) ? 2 : 0;
}

static double y_of(long long ms) { return 10 + (double)(ms - P.t0) / HOUR * PX_HOUR; }

/* Los carriles y el ancho de cada columna; lo que sobra se reparte. */
static void measure(void)
{
    int need = LEFT, avail = MAX(P.sw->allocation.width - 24, 300);
    for (int c = 0; c < NP_COLS; c++) {
        const NpObject **q = g_new(const NpObject *, P.no + 1);
        int *ln = g_new(int, P.no + 1), *at = g_new(int, P.no + 1), n = 0;
        for (int i = 0; i < P.no; i++) if ((int)np_col(&P.o[i]) == c) { at[n] = i; q[n++] = &P.o[i]; }
        P.nlane[c] = np_lanes(q, n, c == NP_EVENTS ? 18 * 60000 : 24 * 60000, ln);
        P.count[c] = n;
        for (int i = 0; i < n; i++) P.lane[at[i]] = ln[i];
        P.width[c] = !n ? 0 : c == NP_EVENTS ? P.nlane[c] * 170 + 8 : MAX(P.nlane[c] * LANE + 8, 110);
        need += P.width[c];
        g_free(q);
        g_free(ln);
        g_free(at);
    }
    int k = 0;
    for (int c = 0; c < NP_COLS; c++) k += P.count[c] > 0;
    for (int c = 0; k && c < NP_COLS && need < avail; c++) if (P.count[c]) P.width[c] += (avail - need) / k;
    int w = LEFT;
    for (int c = 0; c < NP_COLS; c++) w += P.width[c];
    gtk_widget_set_size_request(P.area, w, P.no ? (int)y_of(P.t1) + 12 : 50);
}

static void detail_fill(void)
{
    int i = P.sel >= 0 ? P.sel : P.hover;
    GString *g = g_string_new(NULL);
    if (i < 0 || i >= P.no) g_string_append(g, _("Clic derecho en un objeto: enviarlo a la bitácora, ponerle un recordatorio o marcarlo como hecho."));
    else {
        const NpObject *o = &P.o[i];
        char *m = g_markup_printf_escaped("<b>%s</b>  %s", o->name, o->detail), b[16];
        g_string_append(g, m);
        g_free(m);
        if (o->with[0]) {
            char **w = g_strsplit(o->with, "\n", -1), *j = g_strjoinv(" · ", w);
            m = g_markup_printf_escaped(_("\nSe ve con: %s"), j);
            g_string_append(g, m);
            g_free(m);
            g_free(j);
            g_strfreev(w);
        }
        if (o->to > o->from) { hm(o->best, b, sizeof b); g_string_append_printf(g, _(" · mejor hora: %s"), b); }
        const LogEntry *e = P.done[i] == 1 ? np_seen(o, P.a->log, P.a->nlog, P.from, P.to) : NULL;
        if (e) { hm(e->time, b, sizeof b); g_string_append_printf(g, _("\n<i>En la bitácora, a las %s</i>"), b); }
        else if (P.done[i]) g_string_append_printf(g, "\n<i>%s</i>", _("Marcado como hecho, sin anotar"));
    }
    if (strcmp(gtk_label_get_label(GTK_LABEL(P.detail)), g->str)) gtk_label_set_markup(GTK_LABEL(P.detail), g->str);
    g_string_free(g, TRUE);
}

static void title_fill(void)
{
    App *a = P.a;
    char d[48], h0[16], h1[16];
    day_text(P.date, d, sizeof d);
    GString *g = g_string_new(NULL);
    char *m;
    if (!P.n) {
        m = g_markup_printf_escaped("<big><b>%s</b></big>\n%s", _("El plan de esta noche"),
            _("Los planes se arman en Ephemerides, que calcula qué se ve, a qué hora y con qué instrumento. Acá se importan uno o varios, siempre que sean "
              "para esta noche, y desde ellos se va llenando la bitácora. No se editan acá."));
        g_string_append(g, m);
        g_free(m);
    } else {
        unsigned w = chosen();
        GString *nm = g_string_new(NULL), *pl = g_string_new(NULL), *far = g_string_new(NULL);
        for (int i = 0; i < P.n; i++) {
            const NightPlan *p = &P.p[i];
            if (!(w >> i & 1)) continue;
            g_string_append_printf(nm, "%s%s", nm->len ? " · " : "", p->name);
            if (p->place[0] && !strstr(pl->str, p->place)) g_string_append_printf(pl, "%s%s", pl->len ? ", " : "", p->place);
            /* las horas son las del lugar del plan: lejos, cambian */
            if (a->cur >= 0 && !far->len) {
                const SasSite *s = site(a);
                const double R = M_PI / 180;
                double c = sin(s->lat * R) * sin(p->lat * R) + cos(s->lat * R) * cos(p->lat * R) * cos((s->lon - p->lon) * R), km = 6371 * acos(fmax(-1, fmin(1, c)));
                if (km > 100) g_string_append_printf(far, _("«%s» está calculado para un lugar a %.0f km de %s: sus horas pueden cambiar algo."), p->name, km, s->name);
            }
        }
        int done = 0;
        for (int i = 0; i < P.no; i++) done += P.done[i] != 0;
        hm(P.t0, h0, sizeof h0);
        hm(P.t1, h1, sizeof h1);
        m = g_markup_printf_escaped("<big><b>%s</b></big>\n", nm->str);
        g_string_append(g, m);
        g_free(m);
        m = g_markup_printf_escaped(_("%s · %s a %s%s%s · hechos: %d de %d"), d, h0, h1, pl->len ? " · " : "", pl->str, done, P.no);
        g_string_append(g, m);
        g_free(m);
        if (far->len) { m = g_markup_printf_escaped("\n<i>%s</i>", far->str); g_string_append(g, m); g_free(m); }
        g_string_free(nm, TRUE);
        g_string_free(pl, TRUE);
        g_string_free(far, TRUE);
    }
    gtk_label_set_markup(GTK_LABEL(P.title), g->str);
    g_string_free(g, TRUE);
}

static void objects_fill(void)
{
    free(P.o);
    P.no = np_merge(P.p, P.n, chosen(), &P.o);
    P.done = g_renew(char, P.done, P.no + 1);
    P.lane = g_renew(int, P.lane, P.no + 1);
    P.hit = g_renew(Hit, P.hit, P.no + 1);
    P.nhit = 0;
    P.hover = P.sel = -1;
    P.t0 = G_MAXINT64;
    P.t1 = 0;
    for (int i = 0; i < P.n; i++) if (chosen() >> i & 1) { P.t0 = MIN(P.t0, P.p[i].from); P.t1 = MAX(P.t1, P.p[i].to); }
    for (int i = 0; i < P.no; i++) { P.t0 = MIN(P.t0, P.o[i].from); P.t1 = MAX(P.t1, P.o[i].to); }
    done_fill();
    gtk_widget_set_visible(P.board, P.n > 0);
    gtk_widget_set_visible(P.which, P.n > 1);
    gtk_widget_set_visible(P.remove, P.n > 0);
    measure();
    title_fill();
    detail_fill();
    gtk_widget_queue_draw(P.board);
}

static void on_which(GtkComboBox *c, App *a) { if (!a->filling) objects_fill(); }

/* Vuelve a leer los de esta noche. */
static void plans_load(App *a, const char *file)
{
    np_list_free(P.p, P.n);
    P.n = np_list(app_user_dir(), P.date, &P.p);
    a->filling++;
    gtk_list_store_clear(GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(P.which))));
    char *t = g_strdup_printf(_("Todos los planes (%d)"), P.n);
    gtk_combo_box_append_text(GTK_COMBO_BOX(P.which), t);
    g_free(t);
    int k = 0;
    for (int i = 0; i < P.n; i++) {
        gtk_combo_box_append_text(GTK_COMBO_BOX(P.which), P.p[i].name);
        if (file && !strcmp(P.p[i].file, file)) k = i + 1;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(P.which), k);
    a->filling--;
    objects_fill();
}

/* Cuando cambia la bitácora, y cada minuto: qué está hecho, la hora y si ya es otra noche. */
void plan_refresh(App *a)
{
    char d[12];
    if (!P.a) return;
    this_night(a, d, &P.from, &P.to);
    if (strcmp(d, P.date)) { snprintf(P.date, sizeof P.date, "%s", d); plans_load(a, NULL); return; }
    done_fill();
    title_fill();
    detail_fill();
    gtk_widget_queue_draw(P.area);
}

/* ------------------------------------------------------------------ dibujar */
typedef struct { double fill[3], line[3], text[3]; } Ramp;
static const Ramp RAMP[NP_COLS] = {         /* los colores de Ephemerides, por familia */
    { { .933, .929, .996 }, { .498, .467, .867 }, { .235, .204, .537 } }, { { .882, .961, .933 }, { .114, .620, .459 }, { .031, .314, .255 } },
    { { .980, .925, .906 }, { .847, .353, .188 }, { .443, .169, .075 } }, { { .945, .937, .910 }, { .533, .529, .502 }, { .267, .267, .255 } },
    { { .980, .933, .855 }, { .729, .459, .090 }, { .388, .220, .024 } } };
static const Ramp GREY = { { .91, .91, .91 }, { .72, .72, .72 }, { .52, .52, .52 } };
static const Ramp RED = { { .16, 0, 0 }, { .62, 0, 0 }, { .95, .15, .15 } }, DIM = { { .07, 0, 0 }, { .28, 0, 0 }, { .42, 0, 0 } };

static void rgb(cairo_t *cr, const double *c) { cairo_set_source_rgb(cr, c[0], c[1], c[2]); }

static PangoLayout *layout(GtkWidget *w, const char *text, double scale, int bold, int width)
{
    PangoLayout *l = gtk_widget_create_pango_layout(w, text);
    PangoFontDescription *fd = pango_font_description_copy(w->style->font_desc);
    pango_font_description_set_size(fd, (int)(pango_font_description_get_size(fd) * scale));
    if (bold) pango_font_description_set_weight(fd, PANGO_WEIGHT_BOLD);
    pango_layout_set_font_description(l, fd);
    pango_font_description_free(fd);
    if (width > 0) { pango_layout_set_width(l, width * PANGO_SCALE); pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END); }
    return l;
}

static void text(cairo_t *cr, GtkWidget *w, double x, double y, const char *s, double scale, int bold, int width)
{
    PangoLayout *l = layout(w, s, scale, bold, width);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, l);
    cairo_new_path(cr);
    g_object_unref(l);
}

static void box(cairo_t *cr, double x, double y, double w, double h, double r)
{
    r = fmin(r, fmin(w, h) / 2);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 1.5 * M_PI);
    cairo_close_path(cr);
}

static void block(cairo_t *cr, GtkWidget *w, int i, double x, double y, double bw, double bh)
{
    const NpObject *o = &P.o[i];
    int nv = P.a->st.night, done = P.done[i], sel = i == P.sel, tall = np_col(o) != NP_EVENTS;
    const Ramp *r = nv ? (done ? &DIM : &RED) : done ? &GREY : &RAMP[np_col(o)];
    box(cr, x + 0.5, y + 0.5, bw - 1, bh - 1, 4);
    rgb(cr, r->fill);
    cairo_fill_preserve(cr);
    rgb(cr, r->line);
    cairo_set_line_width(cr, sel ? 2.4 : i == P.hover ? 1.6 : 0.8);
    cairo_stroke(cr);
    double mark = 0;
    if (done) {                                 /* una tilde: que no dependa solo del color */
        double tx = tall ? x + bw / 2 - 5 : x + 6, ty = tall ? y + 6 : y + bh / 2 - 4;
        if (nv) cairo_set_source_rgb(cr, .6, 0, 0);
        else cairo_set_source_rgb(cr, .23, .5, .2);
        cairo_set_line_width(cr, 2);
        cairo_move_to(cr, tx, ty + 4);
        cairo_line_to(cr, tx + 4, ty + 8);
        cairo_line_to(cr, tx + 10, ty);
        cairo_stroke(cr);
        mark = 16;
    } else if (o->difficulty >= 0 && o->difficulty < 3 && bh > 30) {
        static const double C[3][3] = { { .231, .427, .067 }, { .729, .459, .090 }, { .639, .176, .176 } };
        if (nv) cairo_set_source_rgb(cr, .3 + .25 * o->difficulty, 0, 0);
        else rgb(cr, C[o->difficulty]);
        cairo_arc(cr, x + bw / 2, y + 8, 3, 0, 2 * M_PI);
        cairo_fill(cr);
        mark = 10;
    }
    rgb(cr, r->text);
    if (!tall) { char b[16], t[240]; hm(o->from, b, sizeof b); snprintf(t, sizeof t, "%s %s", b, o->name); text(cr, w, x + 6 + mark, y + 2, t, 0.8, 0, (int)(bw - 10 - mark)); return; }
    int room = (int)(bh - 10 - mark), tw, th;
    if (room < 14) return;
    PangoLayout *l = layout(w, o->name, 0.82, 1, room);
    pango_layout_get_pixel_size(l, &tw, &th);
    cairo_save(cr);
    cairo_translate(cr, x + (bw - th) / 2, y + 6 + mark + tw);      /* se lee de abajo hacia arriba, como en Ephemerides */
    cairo_rotate(cr, -M_PI / 2);
    cairo_move_to(cr, 0, 0);
    pango_cairo_show_layout(cr, l);
    cairo_restore(cr);
    cairo_new_path(cr);
    g_object_unref(l);
}

static gboolean on_area(GtkWidget *w, GdkEventExpose *e, App *a)
{
    cairo_t *cr = gdk_cairo_create(w->window);
    int nv = a->st.night, W = w->allocation.width;
    gdk_cairo_region(cr, e->region);
    cairo_clip(cr);
    if (nv) cairo_set_source_rgb(cr, .04, 0, 0);
    else cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    if (!P.no) { cairo_destroy(cr); return TRUE; }
    double top = y_of(P.t0), bot = y_of(P.t1);
    /* el cielo, con los tonos del gráfico de la noche */
    static const double SKY[5][3] = { { .62, .80, .93 }, { .39, .53, .75 }, { .22, .32, .55 }, { .11, .16, .33 }, { .02, .04, .09 } };
    const NightPlan *p0 = P.p;
    for (int i = 0; i < P.n; i++) if (chosen() >> i & 1) { p0 = &P.p[i]; break; }
    for (double y = top; y < bot; y += 3) {
        int k = sn_light(sn_sun_alt(log_jd(P.t0 + (long long)((y - top) / PX_HOUR * HOUR)), p0->lat, p0->lon));
        if (nv) cairo_set_source_rgb(cr, .45 - .1 * k, 0, 0);
        else rgb(cr, SKY[k]);
        cairo_rectangle(cr, LEFT - 8, y, 6, fmin(3, bot - y));
        cairo_fill(cr);
    }
    double off = site_offset(site(a), log_jd(P.t0));
    long long shift = (long long)(off * HOUR), h = (P.t0 + shift + HOUR - 1) / HOUR * HOUR - shift;
    cairo_set_line_width(cr, 1);
    for (; h <= P.t1; h += HOUR) {
        char b[16];
        double y = floor(y_of(h)) + 0.5;
        if (nv) cairo_set_source_rgb(cr, .25, 0, 0);
        else cairo_set_source_rgb(cr, .86, .86, .86);
        cairo_move_to(cr, LEFT, y);
        cairo_line_to(cr, W, y);
        cairo_stroke(cr);
        hm(h, b, sizeof b);
        b[2] = 0;
        if (nv) cairo_set_source_rgb(cr, .7, 0, 0);
        else cairo_set_source_rgb(cr, .42, .42, .42);
        text(cr, w, 8, y - 8, b, 0.85, 0, 0);
    }
    double x = LEFT;
    P.nhit = 0;
    for (int c = 0; c < NP_COLS; c++) {
        if (!P.count[c]) continue;
        if (nv) cairo_set_source_rgb(cr, .25, 0, 0);
        else cairo_set_source_rgb(cr, .8, .8, .8);
        cairo_move_to(cr, x + .5, 0);
        cairo_line_to(cr, x + .5, w->allocation.height);
        cairo_stroke(cr);
        double lw = (P.width[c] - 8.0) / P.nlane[c];
        if (c != NP_EVENTS) lw = fmin(lw, 42);
        for (int i = 0; i < P.no; i++) {
            if ((int)np_col(&P.o[i]) != c) continue;
            double y0 = y_of(P.o[i].from), bh = fmax(y_of(P.o[i].to) - y0, c == NP_EVENTS ? 19 : 26), bx = x + 4 + P.lane[i] * lw;
            block(cr, w, i, bx, y0, lw - 3, bh);
            P.hit[P.nhit++] = (Hit){ bx, y0, lw - 3, bh, i };
        }
        x += P.width[c];
    }
    long long now = log_ms(sas_jd_now());
    if (now > P.t0 && now < P.t1) {
        char b[16];
        double y = floor(y_of(now)) + 0.5;
        cairo_set_source_rgb(cr, nv ? 1 : .85, .1, .1);
        cairo_set_line_width(cr, 1.5);
        cairo_move_to(cr, LEFT - 8, y);
        cairo_line_to(cr, W, y);
        cairo_stroke(cr);
        hm(now, b, sizeof b);
        cairo_rectangle(cr, 0, y - 8, LEFT - 8, 16);
        cairo_fill(cr);
        if (nv) cairo_set_source_rgb(cr, 0, 0, 0);
        else cairo_set_source_rgb(cr, 1, 1, 1);
        text(cr, w, 3, y - 7, b, 0.78, 1, 0);
    }
    cairo_destroy(cr);
    return TRUE;
}

static gboolean on_head(GtkWidget *w, GdkEventExpose *e, App *a)
{
    cairo_t *cr = gdk_cairo_create(w->window);
    double x = LEFT - gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(P.sw))->value;
    gdk_cairo_set_source_color(cr, &w->style->fg[GTK_STATE_NORMAL]);
    for (int c = 0; c < NP_COLS; c++) {
        if (!P.count[c]) continue;
        char *t = g_strdup_printf("%s (%d)", _(COL[c]), P.count[c]);
        text(cr, w, x + 6, 4, t, 0.92, 1, P.width[c] - 10);
        g_free(t);
        x += P.width[c];
    }
    cairo_destroy(cr);
    return TRUE;
}

static void on_scrolled(GtkAdjustment *j, App *a) { gtk_widget_queue_draw(P.head); }

/* El ancho disponible cambió: se reparte de nuevo, en un rato libre. */
static gboolean remeasure(gpointer d) { measure(); gtk_widget_queue_draw(P.board); return FALSE; }

static void on_size(GtkWidget *w, GtkAllocation *al, App *a)
{
    static int before;
    if (al->width == before) return;
    before = al->width;
    g_idle_add(remeasure, NULL);
}

static int at(double x, double y)
{
    for (int i = 0; i < P.nhit; i++) if (x >= P.hit[i].x && x < P.hit[i].x + P.hit[i].w && y >= P.hit[i].y && y < P.hit[i].y + P.hit[i].h) return P.hit[i].obj;
    return -1;
}

static gboolean on_move(GtkWidget *w, GdkEventMotion *e, App *a)
{
    int i = at(e->x, e->y);
    if (i == P.hover) return FALSE;
    P.hover = i;
    if (P.sel < 0) detail_fill();
    gtk_widget_queue_draw(w);
    return FALSE;
}

static gboolean on_leave(GtkWidget *w, GdkEventCrossing *e, App *a)
{
    if (P.hover < 0) return FALSE;
    P.hover = -1;
    detail_fill();
    gtk_widget_queue_draw(w);
    return FALSE;
}

/* ------------------------------------------------------------------ enviar y marcar */
/* Los planes donde está, para decirlo en la bitácora. */
static char *names_of(const NpObject *o)
{
    GString *g = g_string_new(NULL);
    unsigned w = chosen();
    for (int i = 0, k = 0; i < P.n; i++) {
        if (!(w >> i & 1)) continue;
        if (o->plans >> i & 1) g_string_append_printf(g, "%s%s", k++ ? ", " : "", P.p[i].name);
    }
    return g_string_free(g, FALSE);
}

static void send(App *a, int i)
{
    if (i < 0 || i >= P.no) return;
    NpObject o = P.o[i];                        /* copia: al guardar se rehace la lista */
    char *plan = names_of(&o), id[64];
    int k = log_open_now(a);
    if (k < 0) log_new(a);                      /* ofrece empezar la de esta noche */
    k = log_open_now(a);
    if (k >= 0) {
        if (a->log_cur != k) { snprintf(id, sizeof id, "%s", a->log[k].id); log_reload(a, id); }
        if (log_observation_plan(a, &o, plan)) app_status(a, _("%s quedó en la bitácora"), o.object[0] ? o.object : o.name);
    }
    gtk_notebook_set_current_page(GTK_NOTEBOOK(a->center), PAGE_PLAN);
    g_free(plan);
}

static int index_of(const char *id)
{
    for (int i = 0; i < P.no; i++) if (!strcmp(P.o[i].id, id)) return i;
    return -1;
}

#define OID(w) ((const char *)g_object_get_data(G_OBJECT(w), "id"))
static void on_send(GtkWidget *w, App *a) { send(a, index_of(OID(w))); }

static void on_mark(GtkWidget *w, App *a)
{
    int i = index_of(OID(w));
    if (i < 0) return;
    if (!np_mark(app_user_dir(), P.date, P.o[i].id, P.done[i] != 2)) ob_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar en %s."), app_user_dir());
    plan_refresh(a);
}

static void on_remind(GtkWidget *w, App *a)
{
    int i = index_of(OID(w));
    if (i < 0) return;
    long long now = log_ms(sas_jd_now()), t = P.o[i].best > now ? P.o[i].best : now + 30 * 60000;
    task_dialog_text(a, P.o[i].name, t - t % 60000);
}

static void on_see(GtkWidget *w, App *a)
{
    int i = index_of(OID(w));
    const LogEntry *e = i < 0 ? NULL : np_seen(&P.o[i], a->log, a->nlog, P.from, P.to);
    for (int k = 0; e && k < a->nlog; k++)
        if (e >= a->log[k].e && e < a->log[k].e + a->log[k].ne) { char id[64]; snprintf(id, sizeof id, "%s", a->log[k].id); log_show(a, id); return; }
}

static void item(GtkWidget *m, const char *t, GCallback cb, App *a, const char *id)
{
    GtkWidget *i = t ? gtk_menu_item_new_with_label(t) : gtk_separator_menu_item_new();
    if (cb) { g_object_set_data_full(G_OBJECT(i), "id", g_strdup(id), g_free); g_signal_connect(i, "activate", cb, a); }
    else gtk_widget_set_sensitive(i, FALSE);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), i);
}

static gboolean on_press(GtkWidget *w, GdkEventButton *e, App *a)
{
    int i = at(e->x, e->y);
    if (e->type == GDK_2BUTTON_PRESS && e->button == 1 && i >= 0) { send(a, i); return TRUE; }
    if (e->type != GDK_BUTTON_PRESS || (e->button != 1 && e->button != 3)) return FALSE;
    P.sel = i;
    detail_fill();
    gtk_widget_queue_draw(w);
    if (e->button != 3 || i < 0) return TRUE;
    const NpObject *o = &P.o[i];
    GtkWidget *m = gtk_menu_new();
    char *t = g_strdup_printf("%s · %s", o->name, o->detail);
    item(m, t, NULL, a, NULL);
    g_free(t);
    item(m, NULL, NULL, a, NULL);
    item(m, P.done[i] == 1 ? _("Enviar otra vez a la bitácora…") : _("Enviar a la bitácora…"), G_CALLBACK(on_send), a, o->id);
    if (P.done[i] == 1) item(m, _("Verlo en la bitácora"), G_CALLBACK(on_see), a, o->id);
    else {
        if (!P.done[i]) item(m, _("Agregar un recordatorio…"), G_CALLBACK(on_remind), a, o->id);
        item(m, P.done[i] ? _("Todavía no está hecho") : _("Marcar como hecho, sin anotarlo"), G_CALLBACK(on_mark), a, o->id);
    }
    gtk_widget_show_all(m);
    g_signal_connect(m, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    gtk_menu_popup(GTK_MENU(m), NULL, NULL, NULL, NULL, e->button, e->time);
    return TRUE;
}

/* ------------------------------------------------------------------ importar */
/* Un nombre de archivo que no se pisa con el de otro plan. */
static char *file_of(const NightPlan *p, const char *path)
{
    char *b = p->id[0] ? g_strdup(p->id) : g_path_get_basename(path);
    if (g_str_has_suffix(b, ".json")) b[strlen(b) - 5] = 0;
    g_strcanon(b, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_", '_');
    b[MIN(strlen(b), 60)] = 0;
    char *f = g_strconcat(b, ".json", NULL);
    g_free(b);
    return f;
}

/* Uno: si es un plan sin calcular, se lo pide a Ephemerides. 1 si entró; si no, el porqué va a err. */
static int import_one(App *a, const char *path, const char *eph, char **file, GString *err)
{
    NightPlan p;
    char base[900], *tmp = g_build_filename(np_dir(app_user_dir(), P.date, 1, base, sizeof base), ".calculando", NULL), *name = g_path_get_basename(path);
    int ok = np_load(&p, path);                 /* ya calculado: sirve aunque Ephemerides no esté */
    if (ok) {
        char *t;
        gsize n;
        ok = g_file_get_contents(path, &t, &n, NULL);
        if (ok) { ok = g_file_set_contents(tmp, t, (gssize)n, NULL); g_free(t); }
        if (!ok) { np_free(&p); g_string_append_printf(err, _("%s: no se pudo leer.\n"), name); }
    } else if (!g_file_test(path, G_FILE_TEST_IS_REGULAR)) g_string_append_printf(err, _("%s: no se pudo leer.\n"), path);
    else if (!eph) g_string_append_printf(err, _("%s: hace falta Ephemerides para calcularlo, y no está instalada.\n"), name);
    else {
        char *argv[] = { (char *)eph, (char *)"--plan", (char *)path, (char *)"--json", tmp, NULL };
        int st = 0;
        app_status(a, _("Ephemerides está calculando «%s»…"), name);
        while (gtk_events_pending()) gtk_main_iteration();
        g_unlink(tmp);
        int ran = g_spawn_sync(NULL, argv, NULL, G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL, &st, NULL);
        ok = ran && g_file_test(tmp, G_FILE_TEST_EXISTS) && np_load(&p, tmp);
        /* una versión anterior no conoce --json: termina bien y no deja nada */
        if (!ok) g_string_append_printf(err, ran && st == 0 ? _("%s: tu Ephemerides es anterior a esta función. Actualizala y probá de nuevo.\n") : _("%s: no es un plan que Ephemerides pueda leer.\n"), name);
    }
    if (ok && strncmp(p.date, P.date, 10)) {
        char d0[48], d1[48];
        day_text(p.date, d0, sizeof d0);
        day_text(P.date, d1, sizeof d1);
        g_string_append_printf(err, _("«%s» es para la noche del %s (%s), y esta es la del %s.\n"), p.name[0] ? p.name : name, d0, p.date, d1);
        ok = 0;
        np_free(&p);
    }
    if (ok) {
        char *f = file_of(&p, path), *to = g_build_filename(base, f, NULL);
        ok = rename(tmp, to) == 0;
        if (ok) { g_free(*file); *file = f; }
        else { g_string_append_printf(err, _("%s: no se pudo guardar en %s.\n"), name, base); g_free(f); }
        g_free(to);
        np_free(&p);
    }
    g_unlink(tmp);
    g_free(tmp);
    g_free(name);
    return ok;
}

static void import_all(App *a, GSList *paths)
{
    char *eph = launcher_find("ephemerides"), *file = NULL;
    GString *err = g_string_new(NULL);
    int n = 0, all = (int)g_slist_length(paths);
    for (GSList *l = paths; l; l = l->next) n += import_one(a, l->data, eph, &file, err);
    if (n) {
        plans_load(a, n == 1 && !P.n ? file : NULL);
        gtk_notebook_set_current_page(GTK_NOTEBOOK(a->center), PAGE_PLAN);
    }
    app_status(a, _("Planes importados: %d de %d"), n, all);
    if (err->len) {
        g_strchomp(err->str);
        ob_message(a, GTK_MESSAGE_WARNING, all - n == 1 ? _("No se pudo importar un plan:\n\n%s") : _("No se pudieron importar estos planes:\n\n%s"), err->str);
    }
    g_string_free(err, TRUE);
    g_free(file);
    g_free(eph);
}

static GSList *choose_files(App *a, GtkWidget *parent)
{
    GtkWidget *d = gtk_file_chooser_dialog_new(_("Importar planes de Ephemerides"), GTK_WINDOW(parent), GTK_FILE_CHOOSER_ACTION_OPEN,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(d), TRUE);
    gtk_file_filter_set_name(f, _("Planes (.starplan, .json)"));
    gtk_file_filter_add_pattern(f, "*.starplan");
    gtk_file_filter_add_pattern(f, "*.json");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f);
    static char *last;                          /* la carpeta de la vez anterior; si no, la del usuario */
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(d), last ? last : g_get_home_dir());
    GSList *l = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(d)) : NULL;
    if (l) { g_free(last); last = g_path_get_dirname(l->data); }
    gtk_widget_destroy(d);
    return l;
}

typedef struct { char *path, *name, *place, date[12]; } Saved;

/* Los de esta noche primero; después, del más nuevo al más viejo. */
static int saved_order(gconstpointer x, gconstpointer y)
{
    const Saved *p = x, *q = y;
    int a = strcmp(p->date, P.date) != 0, b = strcmp(q->date, P.date) != 0;
    if (a != b) return a - b;
    int c = strcmp(q->date, p->date);
    return c ? c : strcmp(p->name, q->name);
}

/* Los planes guardados en Ephemerides. Solo se leen. */
static GList *saved_plans(void)
{
    char base[700];
    char *dir = g_build_filename(sas_user_data_dir(base, sizeof base), "ephemerides", "plans", NULL);
    GDir *d = g_dir_open(dir, 0, NULL);
    const char *nm;
    GList *l = NULL;
    while (d && (nm = g_dir_read_name(d))) {
        if (!g_str_has_suffix(nm, ".json")) continue;
        char *p = g_build_filename(dir, nm, NULL);
        JVal *o = json_load(p);
        const char *date = json_str(json_get(o, "date"), "");
        if (strlen(date) == 10) {
            Saved *s = g_new0(Saved, 1);
            s->path = g_strdup(p);
            s->name = g_strdup(json_str(json_get(o, "name"), nm));
            s->place = g_strdup(json_str(json_get(o, "place"), ""));
            snprintf(s->date, sizeof s->date, "%s", date);
            l = g_list_insert_sorted(l, s, saved_order);
        }
        json_free(o);
        g_free(p);
    }
    if (d) g_dir_close(d);
    g_free(dir);
    return l;
}

/* Lo que hay en Ephemerides, con casillas: los de otra noche se ven, pero no se pueden elegir. */
void plan_import_ask(App *a)
{
    plan_refresh(a);
    GList *l = saved_plans();
    GSList *pick = NULL;
    char day[48];
    day_text(P.date, day, sizeof day);
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Importar planes"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, _("De un _archivo…"), 1,
                                               GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, _("_Importar"), GTK_RESPONSE_OK, NULL);
    GtkWidget *v = gtk_vbox_new(FALSE, 4), *lb = gtk_label_new(NULL), *cb = gtk_vbox_new(FALSE, 0);
    char *t = g_strdup_printf(_("Los planes guardados en Ephemerides. Se pueden importar varios, siempre que sean para esta noche, la del %s."), day);
    gtk_label_set_text(GTK_LABEL(lb), t);
    g_free(t);
    gtk_label_set_line_wrap(GTK_LABEL(lb), TRUE);
    gtk_misc_set_alignment(GTK_MISC(lb), 0, 0);
    gtk_widget_set_size_request(lb, 440, -1);
    gtk_container_set_border_width(GTK_CONTAINER(v), 8);
    gtk_box_pack_start(GTK_BOX(v), lb, FALSE, FALSE, 4);
    int good = 0, n = 0;
    for (GList *k = l; k; k = k->next, n++) {
        Saved *s = k->data;
        int ok = !strcmp(s->date, P.date);
        char dd[48];
        day_text(s->date, dd, sizeof dd);
        char *m = ok ? g_markup_printf_escaped("<b>%s</b>%s%s", s->name, s->place[0] ? " · " : "", s->place)
                     : g_markup_printf_escaped(_("%s · es para otra noche: %s (%s)"), s->name, dd, s->date);
        GtkWidget *c = gtk_check_button_new(), *x = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(x), m);
        g_free(m);
        gtk_container_add(GTK_CONTAINER(c), x);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(c), ok);
        gtk_widget_set_sensitive(c, ok);
        g_object_set_data(G_OBJECT(c), "path", s->path);
        gtk_box_pack_start(GTK_BOX(cb), c, FALSE, FALSE, 0);
        good += ok;
    }
    if (!n || !good) {
        GtkWidget *x = gtk_label_new(NULL);
        t = g_strdup_printf("<i>%s</i>", !n ? _("No hay ninguno guardado en esta PC.") : _("Ninguno es para esta noche. Armá uno en Ephemerides con esa fecha, o importá un archivo."));
        gtk_label_set_markup(GTK_LABEL(x), t);
        g_free(t);
        gtk_label_set_line_wrap(GTK_LABEL(x), TRUE);
        gtk_misc_set_alignment(GTK_MISC(x), 0, 0);
        gtk_widget_set_size_request(x, 440, -1);
        gtk_box_pack_start(GTK_BOX(v), x, FALSE, FALSE, 4);
    }
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(sw), cb);
    gtk_viewport_set_shadow_type(GTK_VIEWPORT(gtk_bin_get_child(GTK_BIN(sw))), GTK_SHADOW_NONE);
    gtk_widget_set_size_request(sw, 460, CLAMP(n * 26, 30, 240));
    if (n) gtk_box_pack_start(GTK_BOX(v), sw, TRUE, TRUE, 0);
    else { g_object_ref_sink(sw); g_object_unref(sw); }
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), v, TRUE, TRUE, 0);
    gtk_dialog_set_response_sensitive(GTK_DIALOG(d), GTK_RESPONSE_OK, good > 0);
    gtk_dialog_set_default_response(GTK_DIALOG(d), good ? GTK_RESPONSE_OK : 1);
    gtk_widget_show_all(d);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    if (r == GTK_RESPONSE_OK) {
        GList *c = gtk_container_get_children(GTK_CONTAINER(cb));
        for (GList *k = c; k; k = k->next)
            if (gtk_widget_is_sensitive(k->data) && gtk_toggle_button_get_active(k->data)) pick = g_slist_append(pick, g_strdup(g_object_get_data(G_OBJECT(k->data), "path")));
        g_list_free(c);
    } else if (r == 1) pick = choose_files(a, d);
    gtk_widget_destroy(d);
    for (GList *k = l; k; k = k->next) { Saved *s = k->data; g_free(s->path); g_free(s->name); g_free(s->place); g_free(s); }
    g_list_free(l);
    if (pick) import_all(a, pick);
    for (GSList *k = pick; k; k = k->next) g_free(k->data);
    g_slist_free(pick);
}

/* Quita los que se están viendo. En Ephemerides y en la bitácora no cambia nada. */
static void on_remove(GtkButton *b, App *a)
{
    unsigned w = chosen();
    GString *g = g_string_new(NULL);
    for (int i = 0; i < P.n; i++) if (w >> i & 1) g_string_append_printf(g, "\n· %s", P.p[i].name);
    if (ob_confirm(a, GTK_STOCK_REMOVE, _("¿Quitar de acá?%s\n\nEn Ephemerides siguen guardados, y lo que ya enviaste a la bitácora queda."), g->str))
        for (int i = 0; i < P.n; i++) {
            char base[900];
            if (!(w >> i & 1)) continue;
            char *p = g_build_filename(np_dir(app_user_dir(), P.date, 0, base, sizeof base), P.p[i].file, NULL);
            g_unlink(p);
            g_free(p);
        }
    g_string_free(g, TRUE);
    plans_load(a, NULL);
}

static void on_import(GtkButton *b, App *a) { plan_import_ask(a); }

/* ------------------------------------------------------------------ la página */
GtkWidget *plan_build(App *a)
{
    GtkWidget *v = gtk_vbox_new(FALSE, 6), *h = gtk_hbox_new(FALSE, 6), *b = gtk_button_new_with_mnemonic(_("_Importar planes…"));
    P.a = a;
    P.hover = P.sel = -1;
    gtk_container_set_border_width(GTK_CONTAINER(v), 10);
    P.title = gtk_label_new(NULL);
    gtk_label_set_line_wrap(GTK_LABEL(P.title), TRUE);
    gtk_misc_set_alignment(GTK_MISC(P.title), 0, 0);
    gtk_widget_set_size_request(P.title, 560, -1);
    gtk_box_pack_start(GTK_BOX(v), P.title, FALSE, FALSE, 0);
    g_signal_connect(b, "clicked", G_CALLBACK(on_import), a);
    gtk_box_pack_start(GTK_BOX(h), b, FALSE, FALSE, 0);
    P.which = gtk_combo_box_new_text();
    g_signal_connect(P.which, "changed", G_CALLBACK(on_which), a);
    gtk_box_pack_start(GTK_BOX(h), P.which, FALSE, FALSE, 0);
    P.remove = gtk_button_new_with_mnemonic(_("_Quitar…"));
    g_signal_connect(P.remove, "clicked", G_CALLBACK(on_remove), a);
    gtk_box_pack_end(GTK_BOX(h), P.remove, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), h, FALSE, FALSE, 0);
    P.board = gtk_vbox_new(FALSE, 0);
    P.head = gtk_drawing_area_new();
    gtk_widget_set_size_request(P.head, -1, HEAD);
    g_signal_connect(P.head, "expose-event", G_CALLBACK(on_head), a);
    gtk_box_pack_start(GTK_BOX(P.board), P.head, FALSE, FALSE, 0);
    P.area = gtk_drawing_area_new();
    gtk_widget_add_events(P.area, GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_BUTTON_PRESS_MASK);
    g_signal_connect(P.area, "expose-event", G_CALLBACK(on_area), a);
    g_signal_connect(P.area, "motion-notify-event", G_CALLBACK(on_move), a);
    g_signal_connect(P.area, "leave-notify-event", G_CALLBACK(on_leave), a);
    g_signal_connect(P.area, "button-press-event", G_CALLBACK(on_press), a);
    P.sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(P.sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(P.sw), P.area);
    g_signal_connect(P.sw, "size-allocate", G_CALLBACK(on_size), a);
    g_signal_connect(gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(P.sw)), "value-changed", G_CALLBACK(on_scrolled), a);
    gtk_box_pack_start(GTK_BOX(P.board), P.sw, TRUE, TRUE, 0);
    P.detail = gtk_label_new(NULL);
    gtk_label_set_line_wrap(GTK_LABEL(P.detail), TRUE);
    gtk_misc_set_alignment(GTK_MISC(P.detail), 0, 0);
    gtk_widget_set_size_request(P.detail, 560, 54);
    gtk_box_pack_start(GTK_BOX(P.board), P.detail, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(v), P.board, TRUE, TRUE, 0);
    gtk_widget_show_all(P.board);
    gtk_widget_show_all(P.which);
    gtk_widget_show_all(P.remove);
    gtk_widget_set_no_show_all(P.board, TRUE);
    gtk_widget_set_no_show_all(P.which, TRUE);
    gtk_widget_set_no_show_all(P.remove, TRUE);
    return v;
}
