/* Observatorium — pruebas del núcleo, sin GTK ni red.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "../core/curve.h"
#include "../core/forecast.h"
#include "../core/lists.h"
#include "../core/logbook.h"
#include "../core/measures.h"
#include "../core/obs.h"
#include "../core/sastime.h"
#include "../core/skynight.h"
#include "../core/sntp.h"
#include "../core/tasks.h"
#include "../core/nightplan.h"
#include "../core/zip.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../core/sas_compat.h"

static int n, bad;
static void ok(const char *what, int c) { n++; if (!c) { bad++; printf("MAL  %s\n", what); } }
static void near(const char *what, double x, double y, double tol) { n++; if (!(fabs(x - y) <= tol)) { bad++; printf("MAL  %s: %.6f, se esperaba %.6f\n", what, x, y); } }

/* Un pronóstico del servicio anterior (formato 1, sintético, como los casos que tenía SkyForecastTest.kt): los guardados
 * de entonces se siguen leyendo. Sin «formato» en el mosaico. */
#define VALS "\"dia\":[1,1,0,0,0,0,1,1,0],\"seeing_barra_baja\":[null,null,0.9,1.1,1.2,0.8,null,null,1.0]," \
    "\"seeing_barra_alta\":[null,null,1.6,1.8,2.1,1.3,null,null,1.7],\"seeing_barra_calibrada\":[\"false\",\"false\",\"false\",\"false\",\"false\",\"false\",\"false\",\"false\",\"false\"]," \
    "\"despejado_prob\":[0.2,0.3,0.6,0.8,0.9,0.7,0.4,0.3,0.5],\"calibrada\":[\"true\",\"true\",\"true\",\"true\",\"true\",\"true\",\"true\",\"true\",\"true\"]," \
    "\"transp_cat\":[4,4,3,2,2,3,4,4,3],\"nubes_total\":[80,60,30,10,5,20,50,60,40],\"rocio_dif\":[8,6,3,1.5,1,2.5,7,8,4]," \
    "\"temp2m\":[294.15,294,293,292,291,290,295,296,293],\"viento10_dir\":[10,20,30,40,50,60,70,80,90]," \
    "\"acuerdo\":[\"alto\",\"alto\",\"medio\",\"alto\",\"alto\",\"solo\",\"alto\",\"alto\",\"alto\"]," \
    "\"lftx\":[1,0.5,0,-1,-1.5,0.5,2,3,4],\"lftx4\":[0,-0.5,-1,-2.5,-2,0,1,2,3],\"cape\":[50,100,300,900,600,100,0,0,0]"
#define SEE "\"seeing\":[2.0,1.9,1.2,1.4,1.6,1.0,2.2,2.1,1.3]"
#define NINE "\"seeing\":[9,9,9,9,9,9,9,9,9]"

static JVal *tile(void)
{
    return json_parse("{\"ciclo\":\"2026122212\",\"horas\":[0,3,6,9,12,15,18,21,24],"
        "\"eleccion_de_nodo\":{\"metros_por_km\":10.0,\"umbral_tierra\":0.5},\"creditos\":\"NOAA \\\"GFS\\\"\","
        "\"puntos\":{\"-34.75,-55.75\":{\"tierra\":0.9,\"orografia\":30," SEE "," VALS "},"
        "\"-34.75,-56\":{\"tierra\":0.1,\"orografia\":0," NINE "," VALS "},"
        "\"-35,-55.75\":{\"tierra\":0.8,\"orografia\":600," NINE "," VALS "}},"
        "\"brillo_de_cielo\":{\"provisional\":true},"
        "\"cielo\":{\"lat\":-35,\"lon\":-56,\"grados\":1,\"filas\":4,\"columnas\":2,\"brillo\":[219,218,205,190,0,176,150,210],"
        "\"filas_tendencia\":2,\"columnas_tendencia\":1,\"escala_tendencia\":100,\"tendencia\":[-18,3],\"anio\":2025}}");
}

static void test_urls(void)
{
    char u[400], c[12];
    int la, lo;
    unsetenv("OBSERVATORIUM_SEEING_MODEL");
    fc_tile_url("2026122212", -34.8, -55.9, u, sizeof u);
    ok("dirección de El Pinar", !strcmp(u, "https://sculptor-astro.net/seeing-model/v1/2026122212/s40/w060/t_-35_-56.json"));
    fc_tile_url("2026122212", 38.3, 14.9, u, sizeof u);
    ok("dirección al norte y al este", strstr(u, "/n30/e010/t_38_14.json") != NULL);
    fc_tile_url("2026122212", 0, 0, u, sizeof u);
    ok("dirección de 0, 0", strstr(u, "/n00/e000/t_0_0.json") != NULL);
    fc_cell(10.2, 180, &la, &lo);
    ok("el grado de la longitud 180", la == 10 && lo == -180);
    near("el ciclo en UTC", fc_cycle_jd("2026122212"), sas_jd(2026, 12, 22, 12, 0, 0), 1e-9);
    ok("lo que no es un ciclo", isnan(fc_cycle_jd("latest")) && isnan(fc_cycle_jd("2026133212")));
    ok("un ciclo antes, cambiando de año", fc_cycle_before("2027010100", 6, c) && !strcmp(c, "2026123118"));
}

static void test_tile(void)
{
    JVal *t = tile();
    Forecast *f = malloc(sizeof *f);
    FcNight k[8];
    ok("el mosaico se lee", t && fc_from_tile(t, -34.80, -55.90, 20, f));
    near("no el nodo de mar aunque esté más cerca", f->node_lon, -55.75, 1e-9);
    near("el seeing de ese nodo", f->h[2].seeing, 1.2, 1e-9);
    near("la temperatura, de K a °C", f->h[0].temp, 21, 1e-9);
    ok("una barra sin calibrar y una probabilidad calibrada", !f->h[2].bar_cal && f->h[2].clear_cal);
    ok("lo que falta es NAN", isnan(f->h[0].see_lo) && isnan(f->h[0].gust) && isnan(f->h[0].pressure));
    ok("sin «formato»: el servicio anterior", f->format == 1);
    /* −34.90 está a 11 km del nodo de −35 (600 m de altura) y a 17 km del de −34.75 (30 m): la regla del contrato es
     * el más cercano de tierra, sin mirar la altura */
    fc_from_tile(t, -34.90, -55.80, 20, f);
    near("el más cercano de tierra, en un lugar bajo", f->node_lat, -35, 1e-9);
    fc_from_tile(t, -34.90, -55.80, 600, f);
    near("y en uno alto", f->node_lat, -35, 1e-9);
    fc_from_tile(t, -34.80, -55.90, 20, f);
    int nn = fc_nights(f, k, 8);
    ok("dos noches", nn == 2 && k[0].first == 2 && k[0].last == 5 && k[1].first == 8);
    near("mediana del seeing", k[0].seeing, 1.3, 1e-9);
    near("media de las nubes", k[0].clouds, 16.25, 1e-9);
    near("media de despejado", k[0].clear, 0.75, 1e-9);
    ok("inestable por el lifted index (regla del formato 1)", k[0].unstable == 1 && k[0].li == -2.5 && k[0].cape == 900);
    ok("un solo modelo en alguna hora", k[0].single && !k[1].single);
    double t0 = f->cycle_jd;
    ok("esta noche: la que no terminó", fc_tonight(f, k, nn, t0) == 0 && fc_tonight(f, k, nn, t0 + 15.9 / 24) == 0 &&
       fc_tonight(f, k, nn, t0 + 16.5 / 24) == 1 && fc_tonight(f, k, nn, t0 + 2) == -1);
    /* el brillo: fila 3 de norte a sur (−34.80), columna 0 */
    near("brillo de cielo", f->sky.mag, 15.0, 1e-9);
    near("tendencia", f->sky.trend, 0.03, 1e-9);
    fc_from_tile(t, -34.60, -55.99, 20, f);
    ok("una celda sin dato", isnan(f->sky.mag));
    SkyGrid g;
    ok("la grilla de brillo", fc_sky_grid(t, &g) && g.rows == 4 && g.cols == 2 && isnan(g.mag[4]) && fabs(g.mag[0] - 21.9) < 1e-5);
    fc_sky_grid_free(&g);

    /* el archivo */
    char tmpd[700], dir[760], **p;
    snprintf(dir, sizeof dir, "%s/ob-test-%d", sas_tmp_dir(tmpd, sizeof tmpd), (int)getpid());
    SasSite s;
    memset(&s, 0, sizeof s);
    snprintf(s.name, sizeof s.name, "El \"Pinar\"");
    snprintf(s.id, sizeof s.id, "../a b");
    s.lat = -34.80; s.lon = -55.90; s.height = 20;
    ok("nada archivado", !fc_archived(dir, &s, "2026122212") && !fc_load_last(dir, &s, f));
    ok("se archiva", fc_archive(dir, &s, t) && fc_archived(dir, &s, "2026122212"));
    int cnt = fc_archive_list(dir, &s, &p);
    ok("un id con barras no sale de su carpeta", cnt == 1 && strstr(p[0], "/pronosticos/___a_b/202612/2026122212.json"));
    for (int i = 0; i < cnt; i++) free(p[i]);
    free(p);
    Forecast *g2 = malloc(sizeof *g2);
    fc_from_tile(t, s.lat, s.lon, s.height, f);
    ok("lo archivado se lee", fc_load_last(dir, &s, g2));
    int same = g2->nhours == f->nhours && !strcmp(g2->cycle, f->cycle) && g2->node_lon == f->node_lon && g2->sky.mag == f->sky.mag;
    for (int i = 0; same && i < f->nhours; i++)
        same = g2->h[i].jd == f->h[i].jd && g2->h[i].seeing == f->h[i].seeing && g2->h[i].temp == f->h[i].temp &&
               g2->h[i].total == f->h[i].total && !strcmp(g2->h[i].agree, f->h[i].agree) && g2->h[i].night == f->h[i].night;
    ok("igual que el mosaico", same);
    sas_rmtree(dir);
    free(g2);
    json_free(t);
    /* mosaicos rotos */
    const char *BAD[] = { "{}", "[]", "{\"ciclo\":\"2026122212\"}", "{\"ciclo\":\"2026122212\",\"horas\":[0],\"puntos\":{}}",
                          "{\"ciclo\":\"2026122212\",\"horas\":[0],\"puntos\":{\"x\":3,\"-34.75,-55.75\":{\"seeing\":\"no\"}}}" };
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) {
        JVal *b = json_parse(BAD[i]);
        ok("un mosaico roto no se acepta", !b || !fc_from_tile(b, -34.8, -55.9, 0, f));
        if (b) json_free(b);
    }
    free(f);
}

/* Un mosaico real del servicio (formato 2), bajado de sculptor-astro.net/seeing-model el 29/12/2026: el ciclo
 * 2026122912, el grado de El Pinar. Los valores esperados se leen de ese archivo. */
static void test_tile2(void)
{
    JVal *t = json_load("tests/t_-35_-56_2026122912.json");
    Forecast *f = malloc(sizeof *f);
    FcNight k[8];
    ok("el mosaico real se lee", t && fc_from_tile(t, -34.80, -55.90, 20, f));
    ok("formato 2", f->format == 2 && !strcmp(f->cycle, "2026122912"));
    near("el nodo de tierra más cercano: −34,75", f->node_lat, -34.75, 1e-9);
    near("y −56 (los de −35 son de mar)", f->node_lon, -56, 1e-9);
    near("la altura del nodo", f->node_elev, 29, 1e-9);
    ok("24 pasos, de +3 a +72 h", f->nhours == 24 && fabs((f->h[23].jd - f->cycle_jd) * 24 - 72) < 1e-6);
    ok("los modelos de la media", !strcmp(f->models, "aifs,arpege,gem,gfs,icon,ifs"));
    ok("las corridas", strstr(f->runs, "ifs 2026122900") != NULL);
    ok("del GFS solo: la capa de suelo y los totales", fc_gfs_only(f, "seeing_suelo_mo") && fc_gfs_only(f, "seeing_total_axp") &&
       fc_gfs_only(f, "lftx") && !fc_gfs_only(f, "seeing_vt_libre") && !fc_gfs_only(f, "seeing"));
    ok("los créditos", !strncmp(f->credits, "Media de GFS", 12));
    /* el primer paso es de día: el AXP es nocturno y viene vacío; los demás, con valor */
    ok("de día", !f->h[0].night && isnan(f->h[0].gaxp) && isnan(f->h[0].taxp));
    near("VT libre", f->h[0].vt, 0.5, 1e-9);
    near("HMNSP99 libre", f->h[0].hm, 0.54, 1e-9);
    near("suelo MO", f->h[0].gmo, 4.14, 1e-9);
    near("total MO", f->h[0].tmo, 4.21, 1e-9);
    near("°C como viene", f->h[0].temp, 29.5, 1e-9);
    near("Td = temp2m − rocio_dif", f->h[0].temp - f->h[0].dew_gap, 17.6, 1e-9);
    near("agua precipitable", f->h[0].water, 25, 1e-9);
    near("dispersión de las nubes", f->h[0].clouds_sd, 13, 1e-9);
    ok("sin campos del servicio anterior", isnan(f->h[0].seeing) && f->h[0].transp_cat == 0 && isnan(f->h[0].clear) && isnan(f->h[0].gust));
    ok("el cuarto paso, de noche, con AXP", f->h[3].night && fabs(f->h[3].taxp - 0.9) < 1e-9);
    int nn = fc_nights(f, k, 8);
    ok("tres noches", nn == 3 && k[0].first == 3 && k[0].last == 5 && k[1].first == 11 && k[2].first == 19);
    near("mediana de VT", k[0].vt, 0.5, 1e-9);
    near("mediana de HMNSP99", k[0].hm, 0.56, 1e-9);
    near("mediana del suelo MO", k[0].gmo, 0.05, 1e-9);
    near("mediana del suelo AXP", k[0].gaxp, 0.68, 1e-9);
    near("mediana del total MO", k[0].tmo, 0.51, 1e-9);
    near("mediana del total AXP", k[0].taxp, 0.9, 1e-9);
    near("mediana de la dispersión de VT", k[0].vt_sd, 0.02, 1e-9);
    near("media de las nubes", k[0].clouds, 95, 1e-9);
    near("media de su dispersión", k[0].clouds_sd, 6, 1e-9);
    near("media del agua precipitable", k[0].water, 45, 1e-9);
    ok("lifted index de superficie: −5,4 K, inestable", k[0].li == -5.4 && k[0].unstable == 2);
    ok("la segunda noche, estable", k[1].unstable == 0 && fabs(k[1].taxp - 1.36) < 1e-9);
    ok("las clases del lifted index", fc_li_class(0) == 0 && fc_li_class(-2.9) == 1 && fc_li_class(-3) == 2 && fc_li_class(NAN) == 0);
    /* un lugar sobre el mar del grado: el nodo de tierra más cercano igual */
    fc_from_tile(t, -34.99, -55.01, 0, f);
    ok("desde el mar, el nodo de tierra más cercano", fabs(f->node_lat + 34.75) < 1e-9 && fabs(f->node_lon + 55.25) < 1e-9);

    /* se archiva y se vuelve a leer con su cabecera */
    char tmpd[700], dir[760];
    snprintf(dir, sizeof dir, "%s/ob-test2-%d", sas_tmp_dir(tmpd, sizeof tmpd), (int)getpid());
    SasSite s;
    memset(&s, 0, sizeof s);
    snprintf(s.name, sizeof s.name, "El Pinar");
    snprintf(s.id, sizeof s.id, "pinar");
    s.lat = -34.80; s.lon = -55.90; s.height = 20;
    Forecast *g2 = malloc(sizeof *g2);
    fc_from_tile(t, s.lat, s.lon, s.height, f);
    ok("se archiva el formato 2", fc_archive(dir, &s, t) && fc_load_last(dir, &s, g2));
    int same = g2->format == 2 && g2->nhours == f->nhours && !strcmp(g2->models, f->models) && !strcmp(g2->gfs, f->gfs);
    for (int i = 0; same && i < f->nhours; i++)
        same = g2->h[i].jd == f->h[i].jd && g2->h[i].vt == f->h[i].vt && g2->h[i].tmo == f->h[i].tmo &&
               (isnan(g2->h[i].taxp) ? isnan(f->h[i].taxp) : g2->h[i].taxp == f->h[i].taxp) && g2->h[i].night == f->h[i].night;
    ok("igual que el mosaico, con su cabecera", same);
    sas_rmtree(dir);
    free(g2);
    free(f);
    if (t) json_free(t);
}

/* Los ciclos de latest.json, lo guardado sin procedencia y el brillo en centésimas. Del mosaico real, sin inventar
 * pronósticos: solo se le quitan campos; la grilla de brillo es de dos por dos, para probar la lectura. */
static void write_text(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }

static void test_service(void)
{
    char tmpd[700], dir[760], p[900], c[FC_MAX_CYCLES][12];
    snprintf(dir, sizeof dir, "%s/ob-test3-%d", sas_tmp_dir(tmpd, sizeof tmpd), (int)getpid());
    mkdir(dir, 0755);
    snprintf(p, sizeof p, "%s/latest.json", dir);
    write_text(p, "{\"ciclo\":\"2026122912\",\"ciclos\":[\"2026122900\",\"2026122906\",\"2026122912\",\"x\",\"2026122900\"]}");
    int n = fc_latest_cycles(p, c, FC_MAX_CYCLES);
    ok("los ciclos, del más nuevo al más viejo y sin repetir", n == 3 && !strcmp(c[0], "2026122912") && !strcmp(c[1], "2026122906") && !strcmp(c[2], "2026122900"));
    ok("con un tope", fc_latest_cycles(p, c, 2) == 2);
    write_text(p, "{\"ciclo\":\"2026122912\"}");
    ok("sin «ciclos», el último", fc_latest_cycles(p, c, FC_MAX_CYCLES) == 1);
    write_text(p, "{\"ciclos\":[\"2026122912\"]}");
    ok("sin «ciclo», nada", fc_latest_cycles(p, c, FC_MAX_CYCLES) == 0);

    JVal *t = json_load("tests/t_-35_-56_2026122912.json");
    SasSite s;
    memset(&s, 0, sizeof s);
    snprintf(s.id, sizeof s.id, "pinar");
    s.lat = -34.80; s.lon = -55.90;
    ok("guardado con su procedencia", t && fc_archive(dir, &s, t) && fc_archived(dir, &s, "2026122912"));
    char **l;
    ok("está en el archivo", fc_archive_list(dir, &s, &l) == 1);
    /* como lo dejaba la versión anterior: sin «formato» en la cabecera */
    FILE *f = fopen(l[0], "r");
    char *b = calloc(1, 200000);
    size_t len = f && b ? fread(b, 1, 199999, f) : 0;
    if (f) fclose(f);
    char *q = len ? strstr(b, "\"formato\":") : NULL;
    if (q) memcpy(q, "\"f_antes\":", 10);
    write_text(l[0], b);
    Forecast *fc = malloc(sizeof *fc);
    ok("sin procedencia se reconoce como formato 2", q && fc_load(l[0], fc) && fc->format == 2 && fc->nhours == 24);
    ok("y se vuelve a pedir", !fc_archived(dir, &s, "2026122912"));
    free(b); free(l[0]); free(l); free(fc);
    if (t) json_free(t);
    sas_rmtree(dir);

    SkyGrid g;
    t = json_parse("{\"cielo\":{\"lat\":-35,\"lon\":-56,\"grados\":1,\"filas\":2,\"columnas\":2,\"brillo\":[219,0,215,180],"
                   "\"brillo_centesimas\":[2186,0,2150,1799]}}");
    ok("el brillo, en centésimas", fc_sky_grid(t, &g) && fabs(g.mag[0] - 21.86) < 1e-4 && isnan(g.mag[1]));
    ok("21,86 es clase 2 aunque en décimas sea 21,9", !strcmp(fc_bortle_class(fc_bortle(g.mag[0])), "2"));
    ok("21,50 justo, clase 2; 17,99, clase 8–9", !strcmp(fc_bortle_class(fc_bortle(g.mag[2])), "2") && !strcmp(fc_bortle_class(fc_bortle(g.mag[3])), "8–9"));
    ok("los decimales con que vino", fc_mag_digits(g.mag[0]) == 2 && fc_mag_digits(g.mag[2]) == 1);
    fc_sky_grid_free(&g);
    json_free(t);
}

/* Medidas sintéticas: lo pronosticado son números cualquiera y lo medido sale de una regla conocida. */
static void add(MeasureList *l, int night, double seeing, double fc)
{
    l->m = realloc(l->m, sizeof *l->m * (size_t)(l->n + 1));
    Measure *m = &l->m[l->n];
    memset(m, 0, sizeof *m);
    snprintf(m->id, sizeof m->id, "m%d", l->n++);
    snprintf(m->night, sizeof m->night, "2026-11-%02d", night % 100);
    snprintf(m->place_id, sizeof m->place_id, "p");
    snprintf(m->gear, sizeof m->gear, "A");
    m->jd = 2461345.5 + night;
    m->seeing = seeing;
    m->raw = m->alt = m->elev = m->lambda = NAN;
    for (int k = 0; k < MS_NVAL; k++) m->v[k] = NAN;
    m->v[MS_TOTAL_MO] = fc;
    m->paired = 1;
}

static void test_measures(void)
{
    static const double P[] = { 0.6, 0.9, 1.3, 0.7, 1.8, 1.1 };
    MeasureList l = { 0, NULL };
    /* una capa local de 0,8″ exacta */
    for (int i = 0; i < 6; i++) add(&l, i + 1, pow(pow(P[i], 5 / 3.0) + pow(0.8, 5 / 3.0), 0.6), P[i]);
    MsFit f = ms_fit(&l, "p", "A", MS_TOTAL_MO);
    ok("capa local: la elige", f.nights == 6 && f.chosen == MS_LOCAL && !f.alike && f.state[MS_LOCAL] == MS_OK);
    near("capa local: J", f.j, pow(0.8, 5 / 3.0), 1e-9);
    near("entra de a poco: 6/16", f.weight, 0.375, 1e-12);
    near("seeing local con el peso", ms_local(&f), pow(0.375 * pow(0.8, 5 / 3.0), 0.6), 1e-9);
    near("corregido", ms_correct(&f, MS_LOCAL, 1), pow(1 + 0.375 * pow(0.8, 5 / 3.0), 0.6), 1e-9);
    ok("otro lugar, otro equipo u otro total: nada", !ms_fit(&l, "q", "A", MS_TOTAL_MO).nights && !ms_fit(&l, "p", "B", MS_TOTAL_MO).nights &&
                                                     !ms_fit(&l, "p", "A", MS_TOTAL_AXP).nights && isnan(ms_correct(&f, MS_LOCAL, NAN)));
    ms_free(&l);
    /* un factor exacto, hacia abajo: la capa local no vale */
    for (int i = 0; i < 6; i++) add(&l, i + 1, P[i] * 0.7, P[i]);
    f = ms_fit(&l, "p", NULL, MS_TOTAL_MO);
    ok("factor: la capa local no vale", !f.local_valid && f.chosen == MS_FACTOR && f.state[MS_FACTOR] == MS_OK && f.state[MS_LOCAL] == MS_SCATTERED);
    near("factor: c", f.c, log(0.7), 1e-12);
    near("factor: corregido", ms_correct(&f, MS_FACTOR, 1), exp(0.375 * log(0.7)), 1e-12);
    ok("y la otra forma no da nada", isnan(ms_correct(&f, MS_LOCAL, 1)) && isnan(ms_local(&f)));
    /* cuatro medidas más de la misma noche no son noches */
    for (int i = 0; i < 4; i++) add(&l, 1, P[0] * 0.7, P[0]);
    f = ms_fit(&l, "p", NULL, MS_TOTAL_MO);
    ok("cada noche cuenta una vez", f.nights == 6 && f.measures == 10);
    ms_free(&l);
    for (int i = 0; i < 4; i++) add(&l, i + 1, P[i] * 1.4, P[i]);
    ok("con cuatro noches no se ofrece", ms_fit(&l, "p", NULL, MS_TOTAL_MO).state[MS_FACTOR] == MS_FEW);
    ms_free(&l);
    for (int i = 0; i < 6; i++) add(&l, i + 1, P[i] * (i % 2 ? 2 : 0.6), P[i]);
    f = ms_fit(&l, "p", NULL, MS_TOTAL_MO);
    ok("muy dispersas: tampoco", f.state[MS_FACTOR] == MS_SCATTERED && f.state[MS_LOCAL] == MS_SCATTERED);
    ms_free(&l);
    /* todas las noches iguales: no se distinguen, y queda la capa local */
    for (int i = 0; i < 6; i++) add(&l, i + 1, i % 2 ? 1.42 : 1.38, 1);
    f = ms_fit(&l, "p", NULL, MS_TOTAL_MO);
    ok("casi iguales: no se distinguen", f.alike == (fabs(f.sd_factor - f.sd_local) <= CASI_IGUALES * fmax(f.sd_factor, f.sd_local)) && f.chosen == MS_LOCAL);
    ms_free(&l);

    /* emparejar con el mosaico real, y el archivo de ida y vuelta */
    char tmpd[700], dir[760], p[900];
    snprintf(dir, sizeof dir, "%s/ob-medidas-%d", sas_tmp_dir(tmpd, sizeof tmpd), (int)getpid());
    mkdir(dir, 0755);
    JVal *t = json_load("tests/t_-35_-56_2026122912.json");
    SasSite s;
    memset(&s, 0, sizeof s);
    snprintf(s.id, sizeof s.id, "p");
    s.lat = -34.80; s.lon = -55.90; s.tz_hours = -3;
    ok("mosaico", t && fc_archive(dir, &s, t));
    json_free(t);
    add(&l, 1, 1.5, 1);
    Measure *m = &l.m[0];
    m->paired = 0;
    sas_parse_iso("2026-12-30T04:20:00Z", &m->jd);
    ms_night(m->jd, &s, m->night);
    ok("la noche lleva la fecha del atardecer", !strcmp(m->night, "2026-12-29"));
    ok("se empareja", ms_pair(m, dir, &s) && !strcmp(m->cycle, "2026122912") && m->format == 2);
    double jd;
    sas_parse_iso("2026-12-30T03:00:00Z", &jd);
    near("con el paso más cercano", m->step_jd, jd, 1e-6);
    ok("y sus seis valores", m->v[MS_VT] > 0 && m->v[MS_HMNSP99] > 0 && m->v[MS_SUELO_MO] > 0 && m->v[MS_SUELO_AXP] > 0 &&
                             m->v[MS_TOTAL_MO] > 0 && m->v[MS_TOTAL_AXP] > 0);
    m->note = strdup("dijo «1,5″»\n\"y\" \\ algo");
    add(&l, 2, 2, 1);
    l.m[1].paired = 0;
    sas_parse_iso("2026-12-29T13:00:00Z", &l.m[1].jd);
    ok("a dos horas del primer paso no hay pareja", !ms_pair(&l.m[1], dir, &s));
    sas_parse_iso("2026-12-29T11:00:00Z", &l.m[1].jd);
    ok("ni antes del ciclo", !ms_pair(&l.m[1], dir, &s));
    snprintf(p, sizeof p, "%s/m.json", dir);
    ok("exportar", ms_write(&l, p, "observatorium"));
    MeasureList b = { 0, NULL };
    int sk = -1;
    ok("importar", ms_read(&b, p, &sk) == 2 && !sk && b.n == 2);
    ok("dos veces no duplica", ms_read(&b, p, &sk) == 0 && b.n == 2);
    ok("ida y vuelta", b.n == 2 && b.m[0].paired && !b.m[1].paired && !strcmp(b.m[0].note, l.m[0].note) && fabs(b.m[0].jd - l.m[0].jd) < 1e-6 &&
                       !memcmp(b.m[0].v, l.m[0].v, sizeof l.m[0].v) && isnan(b.m[0].raw) && !b.m[1].note);
    write_text(p, "{\"format\":\"sculptor-medidas-seeing\",\"version\":2,\"medidas\":[]}");
    ok("una versión más nueva se rechaza", ms_read(&b, p, NULL) == -2);
    write_text(p, "{\"format\":\"otro\",\"medidas\":[]}");
    ok("otro formato también", ms_read(&b, p, NULL) == -1);
    write_text(p, "{\"format\":\"sculptor-medidas-seeing\",\"version\":1,\"medidas\":[{\"id\":\"x\"},3]}");
    ok("lo que no se entiende se cuenta", ms_read(&b, p, &sk) == 0 && sk == 2);
    ms_free(&b);
    ms_free(&l);
    sas_rmtree(dir);
}

static void test_bortle(void)
{
    static const struct { double m; const char *c; } T[] = { { 22.1, "1" }, { 21.9, "1" }, { 21.89, "2" }, { 21.3, "3" }, { 20.8, "4" },
        { 20.79, "4.5" }, { 20.1, "4.5" }, { 19.1, "5" }, { 18.0, "6–7" }, { 17.9, "8–9" } };
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) ok("clase de Bortle", !strcmp(fc_bortle_class(fc_bortle(T[i].m)), T[i].c));
    for (int i = 0; i < 7; i++) ok("el límite, leído de la grilla", fc_bortle((float)fc_bortle_from(i)) == i);
    ok("la última clase no tiene límite", isnan(fc_bortle_from(7)));
}

static void test_night(void)
{
    double lat = -34.8, lon = -55.9;
    /* Meeus, ejemplo 48.a: 1992-04-12 0h TD, fracción iluminada 0.6786 */
    int wax;
    near("fase de la Luna (Meeus 48.a)", sn_moon_phase(sas_jd(1992, 4, 12, 0, 0, 0) - 59 / 86400.0, &wax), 0.6786, 0.001);
    ok("creciente", wax);
    SkyNight k, d;
    sn_night(sas_jd(2026, 12, 24, 2, 0, 0), lat, lon, &k);
    near("el Sol en el horizonte al ponerse", sn_sun_alt(k.sunset, lat, lon), -0.833, 1e-3);
    near("a −18° al cerrar la noche", sn_sun_alt(k.dusk, lat, lon), -18, 1e-3);
    ok("en orden", k.sunset < k.civil[0] && k.civil[0] < k.nautical[0] && k.nautical[0] < k.dusk && k.dusk < k.dawn &&
       k.dawn < k.nautical[1] && k.nautical[1] < k.civil[1] && k.civil[1] < k.sunrise);
    near("el crepúsculo náutico", sn_sun_alt(k.nautical[1], lat, lon), -12, 1e-3);
    ok("la luz", sn_light(1) == SN_DAY && sn_light(-0.5) == SN_DAY && sn_light(-3) == SN_CIVIL && sn_light(-11.9) == SN_NAUTICAL &&
       sn_light(-15) == SN_ASTRO && sn_light(-18.1) == SN_NIGHT);
    /* las 21 h del 24 de diciembre en Montevideo: ya es de noche en la tabla, crepúsculo náutico */
    ok("las 21 h de verano", sn_light(sn_sun_alt(sas_jd(2026, 12, 25, 0, 0, 0), -34.9, -56.16)) == SN_NAUTICAL);
    sn_night(sas_jd(2026, 12, 23, 18, 0, 0), lat, lon, &d);
    near("de tarde, la misma noche", d.sunset, k.sunset, 1e-6);
    sn_night(sas_jd(2026, 12, 24, 13, 0, 0), lat, lon, &d);
    near("a la mañana siguiente, la próxima", d.sunset, k.sunset + 1, 0.002);
    sn_night(sas_jd(2026, 6, 21, 0, 0, 0), 65, 0, &d);
    ok("en el verano polar no hay noche cerrada", isnan(d.dusk) && isnan(d.dawn));
}

static void test_clock(void)
{
    unsigned char a[48], r[48];
    double t0 = 1798075323.25, o, d;
    sntp_request(a, t0);
    near("la hora de NTP, ida y vuelta", sntp_get(a + 40), t0, 1e-6);
    static const unsigned char e1970[8] = { 0x83, 0xAA, 0x7E, 0x80, 0, 0, 0, 0 };      /* 2208988800 */
    near("1970 en NTP", sntp_get(e1970), 0, 1e-9);
    sntp_put(r, 2085978496.0 + 10);
    near("después de la vuelta de 2036", sntp_get(r), 2085978506.0, 1e-6);
    /* el reloj atrasa 2,3 s; 40 ms de ida, 20 de vuelta, 5 en el servidor */
    sntp_solve(100, 100 + 2.3 + 0.040, 100 + 2.3 + 0.045, 100.065, &o, &d);
    near("el desvío", o, 2.31, 1e-9);
    near("la ida y vuelta", d, 0.060, 1e-9);
    ok("dentro de media ida y vuelta", fabs(o - 2.3) <= d / 2);
    memset(r, 0, sizeof r);
    r[0] = 0x1C; r[1] = 2;
    memcpy(r + 24, a + 40, 8);
    sntp_put(r + 32, t0 + 1); sntp_put(r + 40, t0 + 1);
    ok("una respuesta buena", sntp_valid(r, a));
    r[1] = 0; ok("el servidor pide que no se insista", !sntp_valid(r, a)); r[1] = 2;
    r[0] = 0xDC; ok("un servidor sin sincronizar", !sntp_valid(r, a)); r[0] = 0x1B;
    ok("no es de un servidor", !sntp_valid(r, a)); r[0] = 0x1C;
    r[31] ^= 1; ok("la respuesta a otro pedido", !sntp_valid(r, a));

    SntpSample s = { 0.12, 0.01, 1000000, 500, "x" }, q;
    ok("vale", sntp_current(&s, 1003600, 4100));
    ok("no vale si cambiaron la hora", !sntp_current(&s, 1003602.3, 4100));
    ok("no vale a las 13 horas", !sntp_current(&s, 1000000 + 46800, 500 + 46800));

    char tmpd[700], dir[760];
    snprintf(dir, sizeof dir, "%s/ob-reloj-%d", sas_tmp_dir(tmpd, sizeof tmpd), (int)getpid());
    mkdir(dir, 0755);
    ok("sin registro", !sntp_log_near(dir, t0, &q));
    SntpSample u = { -2.3456, 0.0123, 1798075323, 0, "time.google.com" }, v = { 0.004, 0.02, 1798075323 + 7200, 0, "pool.ntp.org" };
    ok("se anota", sntp_log_add(dir, &u) && sntp_log_add(dir, &v));
    ok("la más cercana", sntp_log_near(dir, u.at + 600, &q) && !strcmp(q.server, "time.google.com"));
    near("con su desvío", q.offset, -2.346, 1e-9);
    near("y su hora", q.at, u.at, 0.01);
    ok("la otra", sntp_log_near(dir, u.at + 7000, &q) && !strcmp(q.server, "pool.ntp.org") && fabs(q.offset - 0.004) < 1e-9);
    ok("ninguna a menos de 12 horas", !sntp_log_near(dir, u.at - 50000, &q));
    sas_rmtree(dir);
}


/* ------------------------------------------------------------------ la bitácora */
static LogEntry obs(const char *cat, const char *object, long long t)
{
    LogEntry e;
    log_entry_init(&e, "obs", t);
    log_set(&e, "category", cat);
    log_set(&e, "object", object);
    return e;
}

static void spit(const char *p, const void *b, size_t n) { FILE *f = fopen(p, "wb"); fwrite(b, 1, n, f); fclose(f); }

static void test_logbook(const char *root)
{
    char a[600], b[600], zip[600], p[1400], name[80], buf[8192];
    snprintf(a, sizeof a, "%s/pc", root);
    snprintf(b, sizeof b, "%s/tel", root);
    snprintf(zip, sizeof zip, "%s/respaldo.zip", root);
    const long long T0 = 1798074000000LL;           /* 2026-12-24 01:00 UTC */
    LogSession s, r;
    log_session_init(&s, "Noche de «prueba» \\ \"ñandú\"", T0);
    s.lat = -34.8;
    s.lon = -55.9;
    log_strings_set(&s.scope, &s.nscope, (char *[]){ (char *)"Refractor 80/1200", (char *)"" }, 2);
    LogEntry e = obs("nebula", "M 42", T0 + 3600000), late = obs("planet", "Júpiter", T0 + 1800000);
    log_set(&e, "text", "línea 1\nlínea 2\ttab");
    log_set(&e, "vacía", "");
    log_add(&s, &e);
    log_add(&s, &late);
    ok("abierta: cada entrada en su lugar por la hora", s.ne == 2 && !strcmp(log_get(&s.e[0], "object"), "Júpiter") && !s.e[0].addendum);
    log_set(&late, "object", "Saturno");
    late.time = T0 + 7200000;
    ok("abierta: una entrada se corrige", log_replace(&s, &late) && s.ne == 2 && !strcmp(log_get(&s.e[1], "object"), "Saturno"));
    ok("se guarda", log_save(&s, a));
    snprintf(p, sizeof p, "%s", log_dir(a, s.id, buf, sizeof buf));
    strcat(p, "/session.json");
    ok("y se lee igual", log_load(&r, p) && !strcmp(r.name, s.name) && r.started == T0 && r.ne == 2 && r.nscope == 1 && !r.finished &&
       !strcmp(log_get(&r.e[0], "text"), "línea 1\nlínea 2\ttab") && r.e[0].nf == 3 && r.lat == -34.8);
    log_session_free(&r);

    log_seal(&s, T0 + 9000000);
    log_seal(&s, T0 + 9999999);
    ok("se sella una sola vez", s.finished == T0 + 9000000);
    ok("sellada: no se corrige ni se quita", !log_replace(&s, &late) && !log_remove(&s, late.id) && s.ne == 2);
    LogEntry n;
    log_entry_init(&n, "note", T0);                 /* aunque su hora sea vieja, va al final y como adenda */
    log_set(&n, "text", "adenda");
    log_add(&s, &n);
    ok("sellada: lo nuevo es una adenda", s.ne == 3 && s.e[2].addendum && log_can_change(&s, &s.e[2]) && !log_can_change(&s, &s.e[0]));
    ok("y se puede quitar", log_remove(&s, n.id) && s.ne == 2);

    /* una foto, el respaldo y volver a leerlo en otra parte */
    static unsigned char big[200000];
    for (size_t i = 0; i < sizeof big; i++) big[i] = (unsigned char)(i * i >> 3 ^ i);
    snprintf(p, sizeof p, "%s/Foto.JPG", root);
    spit(p, big, sizeof big);
    ok("copia una foto", log_attach(a, &s, p, T0, name, sizeof name) && !strcmp(name + strlen(name) - 4, ".jpg"));
    ok("y otra de la misma hora", log_attach(a, &s, p, T0, buf, sizeof buf) && strcmp(buf, name));
    LogEntry ph;
    log_entry_init(&ph, "photo", T0 + 100);
    log_set(&ph, "kind", "sky");
    ph.file = strdup(name);
    log_add(&s, &ph);
    log_save(&s, a);
    lists_mark(a, LS_MESSIER, 7, T0);
    LogGear g = { "telescope", "Refractor 80/1200", 80, 1200, NAN, NAN };
    ok("exporta", log_export(a, zip, NULL, 0, &g, 1));
    LogImport im;
    ok("lo reconoce", log_import_open(&im, b, zip) && im.n == 1 && im.it[0].kind == LI_NEW && im.ngear == 1 && im.gear[0].focal == 1200 &&
       isnan(im.gear[0].afov) && im.marks);
    ok("importa", log_import_apply(&im, b, 0, 0) == 1);
    log_import_close(&im);
    LogSession *l;
    int k = log_list(b, &l);
    ok("quedó la sesión con su foto", k == 1 && l[0].ne == 3 && l[0].finished == s.finished && log_cover(&l[0]) && !strcmp(log_cover(&l[0]), name));
    static unsigned char back[200001];
    log_media(b, &l[0], name, p, sizeof p);
    FILE *f = fopen(p, "rb");
    ok("la foto, idéntica", f && fread(back, 1, sizeof back, f) == sizeof big && !memcmp(big, back, sizeof big));
    if (f) fclose(f);
    log_list_free(l, k);

    ok("importar dos veces no cambia nada", log_import_open(&im, b, zip) && im.it[0].kind == LI_SAME && log_import_apply(&im, b, 0, 1) == 0);
    log_import_close(&im);
    log_add(&s, &n);
    log_save(&s, a);
    log_export(a, zip, (char *[]){ s.id }, 1, NULL, 0);
    ok("una sellada recibe las adendas nuevas", log_import_open(&im, b, zip) && im.it[0].kind == LI_ADDENDA && im.it[0].fresh == 1 && log_import_apply(&im, b, 0, 0) == 1);
    log_import_close(&im);
    k = log_list(b, &l);
    ok("y nada más", k == 1 && l[0].ne == 4 && !strcmp(log_get(&l[0].e[3], "text"), "adenda"));
    /* abierta acá, distinta en el ZIP: decide el usuario; sellada acá y abierta en el ZIP: no se toca */
    l[0].finished = 0;
    LogEntry extra = obs("moon", "Copérnico", T0 + 50);
    log_add(&l[0], &extra);
    log_save(&l[0], b);
    log_import_open(&im, b, zip);
    ok("la abierta pregunta", im.it[0].kind == LI_ASK && im.it[0].fresh == 1 && log_import_apply(&im, b, 0, 0) == 0);
    log_export(b, zip, NULL, 0, NULL, 0);
    ok("y se reemplaza entera", log_import_apply(&im, b, 0, 1) == 1);
    log_import_close(&im);
    ok("a la sellada no la pisa una abierta", log_import_open(&im, b, zip) && im.it[0].kind == LI_KEEP && log_import_apply(&im, b, 0, 1) == 0);
    log_import_close(&im);
    log_list_free(l, k);
    /* lo que no es un respaldo */
    spit(zip, big, sizeof big);
    ok("un archivo cualquiera no", !log_import_open(&im, b, zip));
    ZipW *z = zipw_open(zip);
    zipw_mem(z, "bitacora.json", "{}", 2);
    zipw_mem(z, "sessions/../../fuera.txt", "x", 1);
    zipw_mem(z, "sessions/../session.json", "x", 1);
    zipw_mem(z, "/tmp/fuera.txt", "x", 1);
    zipw_close(z);
    snprintf(p, sizeof p, "%s/fuera.txt", root);
    ok("nada sale de su carpeta", log_import_open(&im, b, zip) && im.n == 0 && access(p, F_OK));
    log_import_close(&im);
    ok("se borra", log_delete(a, s.id) && log_list(a, &l) == 0);
    LogEntry *all[] = { &e, &late, &n, &ph, &extra };
    for (int i = 0; i < 5; i++) log_entry_free(all[i]);
    log_session_free(&s);
}

static int hits(const char *o, const char *cat, int list, int num)
{
    ListHit h[16];
    int k = lists_match(o, cat, h, 16);
    for (int i = 0; i < k; i++) if (h[i].list == list && h[i].num == num) return k;
    return 0;
}

/* Los casos de ListsTest.kt */
static void test_lists(const char *root)
{
    char b[200];
    int in = lists_load("data/lists");
#ifdef _WIN32
    char top[400], dl[500];                         /* en el zip de Windows los datos están en share\\ */
    if (!in && sas_prog_dir(top, sizeof top)) { snprintf(dl, sizeof dl, "%s/share/observatorium/lists", top); in = lists_load(dl); }
#endif
    ok("las cinco listas", in);
    ok("sus tamaños", lists_get(LS_MESSIER)->n == 110 && lists_get(LS_CALDWELL)->n == 109 && lists_get(LS_LUNAR)->n == 100 &&
       lists_get(LS_SOUTH)->n == 44 && lists_get(LS_NORTH)->n == 32);
    ok("normaliza", !strcmp(lists_norm("  α Cen — Nebulosa de ORIÓN, ñ Ü", b, sizeof b), "alpha cen nebulosa de orion n u") &&
       !strcmp(lists_norm("Alfa Centauri", b, sizeof b), "alpha centauri") && !strcmp(lists_norm("ΒCru", b, sizeof b), "beta cru"));
    ok("M 42 de cuatro maneras", hits("M42", "nebula", LS_MESSIER, 42) && hits("Messier 42", "nebula", LS_MESSIER, 42) &&
       hits("ngc1976", "nebula", LS_MESSIER, 42) && hits("Gran Nebulosa de Orión", "nebula", LS_MESSIER, 42));
    ok("M 4 no es M 42", !hits("M 42", "cluster", LS_MESSIER, 4) && !hits("M 4", "cluster", LS_MESSIER, 42) && hits("M 4", "cluster", LS_MESSIER, 4));
    ok("Kappa Crucis", hits("Kappa Crucis (NGC 4755)", "cluster", LS_CALDWELL, 94) && !strcmp(lists_type("NGC 4755", "cluster"), "open"));
    ok("dobles", hits("α Cen", "double", LS_SOUTH, 1) && hits("Alfa Centauri", "double", LS_SOUTH, 1) && hits("Albireo", "double", LS_NORTH, 0) == 0);
    ok("la Luna: el cráter y la Luna misma", hits("Copérnico", "moon", LS_LUNAR, 5) == 2 && hits("", "moon", LS_LUNAR, 1) == 1 && hits("L 5", "moon", LS_LUNAR, 5));
    ok("un planeta no es de ninguna", !hits("M 42", "planet", LS_MESSIER, 42) && lists_match("Saturno", "planet", (ListHit[4]){ { 0, 0 } }, 4) == 0);
    ok("rótulos", !strcmp(lists_label(LS_CALDWELL, 1, 0, b, sizeof b), "C 1 · NGC 188") && !strcmp(lists_label(LS_MESSIER, 1, 1, b, sizeof b), "M 1 · Nebulosa del Cangrejo"));

    LogSession s[2];
    log_session_init(&s[0], "b", 2000000);
    log_session_init(&s[1], "a", 1000000);
    LogEntry x = obs("nebula", "M 42", 2000001), y = obs("nebula", "NGC 1976", 1000001), w = obs("cluster", "M 45", 1000002);
    log_add(&s[0], &x);
    log_add(&s[1], &y);
    log_add(&s[1], &w);
    ListProgress p;
    lists_mark(root, LS_MESSIER, 45, 500);
    lists_mark(root, LS_CALDWELL, 80, 600);
    lists_mark(root, LS_CALDWELL, 80, 700);
    lists_progress(s, 2, root, &p);
    const ListMark *m = lists_seen(&p, LS_MESSIER, 42);
    ok("el avance: la primera vez", p.count[LS_MESSIER] == 2 && m && m->time == 1000001 && !strcmp(m->entry, y.id) && m->count == 2);
    m = lists_seen(&p, LS_MESSIER, 45);
    ok("la marca a mano, si es anterior", m && m->time == 500 && !m->entry[0] && lists_seen(&p, LS_CALDWELL, 80)->time == 600);
    lists_progress_free(&p);
    ok("y se quita", lists_mark(root, LS_MESSIER, 45, 0));
    lists_progress(s, 2, root, &p);
    ok("vuelve a ser la observada", lists_seen(&p, LS_MESSIER, 45)->time == 1000002 && p.count[LS_CALDWELL] == 1);
    lists_progress_free(&p);
    log_entry_free(&x); log_entry_free(&y); log_entry_free(&w);
    log_session_free(&s[0]); log_session_free(&s[1]);
}

static void test_obs(void)
{
    char b[400];
    const char *sh[13];
    LogEntry e = obs("planet", "Júpiter", 0);
    log_set(&e, "quality", "3");
    log_set(&e, "minutes", "15");
    log_set(&e, "details", "bands moons");
    log_set(&e, "with", "visual sketch");
    ok("el resumen de una observación", !strcmp(obs_summary(&e, b, sizeof b), "Bien · 15–30 min · Bandas, Lunas · Dibujo"));
    log_set(&e, "telescope", "Refractor 80/1200");
    log_set(&e, "eyepiece", "10 mm");
    log_set(&e, "mag", "120");
    ok("el equipo", !strcmp(obs_setup(&e, b, sizeof b), "Refractor 80/1200 · 10 mm · 120×"));
    ok("códigos separados por espacios", log_has(&e, "details", "moons") && !log_has(&e, "details", "moon") && !log_has(&e, "nada", "x"));
    ok("un texto largo se corta sin pasarse", strlen(obs_summary(&e, b, 12)) < 12);
    log_entry_free(&e);
    static const char *const G[][2] = { { "Júpiter", "planet" }, { "M 42", "nebula" }, { "NGC 4755", "cluster" }, { "M 31", "galaxy" }, { "Alfa Centauri", "double" },
        { "Copérnico", "moon" }, { "la nada", "" }, { "Luna", "moon" }, { "", "" } };
    for (int i = 0; i < 9; i++) ok(G[i][0], !strcmp(obs_guess(G[i][0]), G[i][1]));
    int k = obs_showers(sas_jd(2026, 12, 14, 3, 0, 0), sh, 13);
    ok("las Gemínidas en su máximo", k >= 1 && !strcmp(sh[0], "GEM"));
    ok("las Cuadrántidas, cambiando de año", obs_showers(sas_jd(2026, 12, 30, 0, 0, 0), sh, 13) == 1 && !strcmp(sh[0], "QUA"));
    /* el radiante de las Gemínidas en el meridiano de Montevideo: h = 90 − (33 + 34,9) = 22,1° */
    double jd = sas_jd(2026, 12, 14, 0, 0, 0), best = 1e9;
    for (int i = 0; i < 1440; i++) best = fmin(best, obs_zhr("GEM", 20, 60, 6.5, jd + i / 1440.0, -34.9, -56.2));
    near("la THZ en la culminación", best, 20 / sin(22.1 * M_PI / 180), 0.05);
    ok("con el radiante bajo, nada", isnan(obs_zhr("PER", 20, 60, 6.5, jd, -34.9, -56.2)));
}

static void test_tasks(const char *dir)
{
    TaskList l, r;
    char b[60];
    const long long T = (long long)time(NULL) * 1000;
    tasks_load(&l, dir);
    ok("sin tareas", l.n == 0);
    char id[12];
    snprintf(id, sizeof id, "%s", tasks_add(&l, "Tomar \"flats\"\\", 1, T + 5000)->id);
    snprintf(tasks_find(&l, id)->scopes, 400, "ETX-90\nR80");
    tasks_add(&l, "Pedir pizza", 0, T + 1000);
    tasks_add(&l, "Vieja", 0, T - 61LL * 86400000);
    ok("por la hora", l.n == 3 && !strcmp(l.t[1].text, "Pedir pizza") && !strcmp(l.t[2].id, id));
    l.t[1].done = T;
    l.t[1].told = 1;
    ok("se guardan, sin las viejas", tasks_save(&l, dir));
    tasks_load(&r, dir);
    ok("y se leen igual", r.n == 2 && r.t[0].done == T && r.t[0].told && !strcmp(r.t[1].text, "Tomar \"flats\"\\") && !strcmp(r.t[1].scopes, "ETX-90\nR80") && r.t[1].time == T + 5000);
    ok("un recordatorio va a la bitácora y una tarea no", r.t[1].timer && r.t[1].keep && !r.t[0].timer && !r.t[0].keep);
    ok("de qué instrumentos", tasks_is_of(&r.t[1], "R80") && !tasks_is_of(&r.t[1], "R8") && tasks_is_of(&r.t[0], "R80") && tasks_is_of(&r.t[1], ""));
    ok("el próximo es el que falta", tasks_next(&r, T) == &r.t[1] && !tasks_next(&r, T + 5000));
    tasks_move(&r, id, T);
    ok("se posponen", !strcmp(r.t[0].id, id) && !r.t[0].told);
    tasks_remove(&r, id);
    ok("se quitan", r.n == 1 && !tasks_find(&r, id));
    tasks_free(&l);
    tasks_free(&r);
    ok("la cuenta regresiva", !strcmp(tasks_countdown(7500000, b, sizeof b), "faltan 2 h 05 min") && !strcmp(tasks_countdown(272000, b, sizeof b), "faltan 4:32") &&
       !strcmp(tasks_countdown(-3000, b, sizeof b), "¡ahora!") && !strcmp(tasks_countdown(-720000, b, sizeof b), "hace 12 min"));
}

static void test_scopes(void)
{
    LogSession s;
    const char *sc[8];
    log_session_init(&s, "dos", 1000000);
    log_strings_set(&s.scope, &s.nscope, (char *[]){ (char *)"R80" }, 1);
    LogEntry a = obs("planet", "Marte", 1), b = obs("planet", "Marte", 2), c = obs("cluster", "M 45", 3), d;
    log_scope_set(&a, "R80");
    log_set(&a, "eyepiece", "10 mm");
    log_scope_set(&b, "ETX");
    log_set(&b, "eyepiece", "25 mm");
    log_scope_set(&c, "@binocular");
    log_entry_init(&d, "note", 4);
    LogEntry *all[] = { &a, &b, &c, &d };
    for (int i = 0; i < 4; i++) log_add(&s, all[i]);
    ok("los instrumentos de la sesión", log_scopes(&s, sc, 8) == 3 && !strcmp(sc[0], "R80") && !strcmp(sc[1], "ETX") && !strcmp(sc[2], "@binocular"));
    ok("el equipo de cada uno", !strcmp(log_get(&s.e[log_last_setup(&s, "R80")], "eyepiece"), "10 mm") && log_last_setup(&s, NULL) == 2 && log_last_setup(&s, "otro") < 0);
    ok("cada una en su pestaña", log_is_of(&a, "R80") && !log_is_of(&a, "ETX") && log_is_of(&a, "") && !log_is_of(&d, "ETX"));
    log_set(&d, "tarea", "hecha");
    ok("un evento sin instrumento es de todos", log_is_of(&d, "ETX") && log_is_of(&d, "R80"));
    log_set(&d, "instrumentos", "R80\n@binocular");
    ok("o de los que se eligieron", log_is_of(&d, "R80") && log_is_of(&d, "@binocular") && !log_is_of(&d, "ETX"));
    for (int i = 0; i < 4; i++) log_entry_free(all[i]);
    log_session_free(&s);
}

static void test_cameras(const char *dir)
{
    char p[600];
    SasProfile a, b;
    SasGear g;
    snprintf(p, sizeof p, "%s/perfil.json", dir);
    sas_profile_load(&a, "/no/existe");
    memset(&g, 0, sizeof g);
    g.aperture = g.focal = g.afov = g.factor = g.magnification = NAN;
    g.pixel = 1.45;
    strcpy(g.kind, "camera");
    strcpy(g.name, "SV205");
    strcpy(g.camera, "planetary");
    sas_profile_set_gear(&a, &g);
    ok("una cámara en el perfil", sas_profile_save(&a, p, "prueba") && sas_profile_load(&b, p) && b.ngear == 1 && b.gear[0].pixel == 1.45 &&
       !strcmp(b.gear[0].camera, "planetary") && isnan(b.gear[0].focal));
    sas_profile_free(&a);
    ok("y otra vez, sin duplicar claves", sas_profile_save(&b, p, "prueba") && sas_profile_load(&a, p) && a.ngear == 1 && !strcmp(a.gear[0].camera, "planetary"));
    sas_profile_free(&a);
    sas_profile_free(&b);
}

static void put_plan(const char *dir, const char *date, const char *id, const char *name, const char *objects)
{
    char d[700], p[900];
    np_dir(dir, date, 1, d, sizeof d);
    snprintf(p, sizeof p, "%s/%s.json", d, id);
    FILE *f = fopen(p, "wb");
    fprintf(f, "{\"format\": \"sculptor-night-plan\", \"version\": 1, \"id\": \"%s\", \"name\": \"%s\", \"date\": \"2026-12-24\", \"place\": \"El Pinar\", \"lat\": -34.8, \"lon\": -55.9,"
               "\"from\": 1000, \"to\": 9000, \"instruments\": [{\"kind\": \"eye\", \"name\": \"\", \"label\": \"A simple vista\"}, {\"kind\": \"telescope\", \"name\": \"R80\", \"label\": \"R80 80 mm\"}],"
               "\"objects\": [%s]}", id, name, objects);
    fclose(f);
}

static void test_plans(const char *dir)
{
    const char *D = "2026-12-24";
#define OB(id, cat, obj, a, b, w) "{\"id\": \"" id "\", \"category\": \"" cat "\", \"object\": \"" obj "\", \"name\": \"" obj "\", \"from\": " a ", \"to\": " b ", \"best\": " a ", \"difficulty\": 1, \"instruments\": [" w "]}"
    put_plan(dir, D, "p1", "B", OB("M 42", "nebula", "M 42", "2000", "5000", "1") "," OB("jupiter", "planet", "Júpiter", "4000", "8000", "0, 1"));
    put_plan(dir, D, "p2", "A", OB("M 42", "nebula", "M 42", "3000", "7000", "0") "," OB("event:jupiter:1:0:5", "event", "Júpiter", "4500", "4500", "1") "," OB("", "open", "sin id", "1", "2", "1"));
    NightPlan *p;
    NpObject *o;
    int n = np_list(dir, D, &p);
    ok("los planes de la noche, por nombre", n == 2 && !strcmp(p[0].name, "A") && p[0].n == 2 && p[1].n == 2 && !strcmp(p[1].file, "p1.json"));
    ok("de otra noche no hay", np_list(dir, "2026-12-02", &(NightPlan *){ NULL }) == 0);
    int k = np_merge(p, n, 3, &o);
    ok("uno que está en dos planes sale una vez, con toda su ventana", k == 3 && !strcmp(o[0].id, "M 42") && o[0].from == 2000 && o[0].to == 7000 && o[0].plans == 3);
    ok("y con todo lo que lo muestra", !strcmp(o[0].with, "A simple vista\nR80 80 mm") && !strcmp(o[0].scope, "R80"));
    const NpObject *q[3] = { &o[0], &o[1], &o[2] };
    int lane[3];
    ok("los que se superponen van en carriles distintos", np_lanes(q, 3, 100, lane) == 3 && lane[0] == 0 && lane[1] == 1 && lane[2] == 2);
    LogSession s;
    LogEntry e;
    log_session_init(&s, "x", 1500);
    log_entry_init(&e, "obs", 4600);
    log_set(&e, "object", "jupiter");
    log_add(&s, &e);
    ok("lo anotado a mano también cuenta, sin tildes", np_seen(&o[1], &s, 1, 1000, 9000) != NULL && !np_seen(&o[0], &s, 1, 1000, 9000));
    ok("pero mirar Júpiter no es ver el tránsito", !strcmp(o[2].category, "event") && !np_seen(&o[2], &s, 1, 1000, 9000));
    ok("ni cuenta lo de otra noche", !np_seen(&o[1], &s, 1, 5000, 9000));
    log_set(&s.e[0], "plan_objeto", "event:jupiter:1:0:5");
    ok("salvo que se haya enviado desde el plan", np_seen(&o[2], &s, 1, 1000, 9000) != NULL);
    ok("los nombres", np_same_name("M42", "m 42") && np_same_name("Júpiter", "JUPITER") && !np_same_name("M 4", "M 42") && !np_same_name("", ""));
    ok("marcar sin anotar", np_mark(dir, D, "M 42", 1) && np_mark(dir, D, "M 4", 1) && np_marked(dir, D, "M 42") && !np_marked(dir, D, "M"));
    ok("y desmarcar", np_mark(dir, D, "M 42", 0) && !np_marked(dir, D, "M 42") && np_marked(dir, D, "M 4"));
    ok("la categoría de la bitácora", !strcmp(np_log_category(&o[0]), "nebula") && !strcmp(np_log_category(&o[2]), "planet"));
    log_entry_free(&e);
    log_session_free(&s);
    free(o);
    np_list_free(p, n);
}

static void test_curve(void)
{
    const double x[7] = { 0, 3, 6, 9, 12, 15, 18 }, y[7] = { 1.2, 1.1, 1.5, 1.5, 0.8, NAN, 2 };
    double m[7];
    int in = 1;
    curve_slopes(x, y, 7, m);
    for (int i = 0; i < 4; i++)
        for (double t = x[i]; t <= x[i + 1]; t += 0.05) {
            double v = curve_at(x, y, m, 7, t);
            in &= v >= fmin(y[i], y[i + 1]) - 1e-12 && v <= fmax(y[i], y[i + 1]) + 1e-12;
        }
    ok("la curva no se sale de los datos", in);
    near("y pasa por ellos", curve_at(x, y, m, 7, 6), 1.5, 1e-12);
    ok("se corta donde falta uno", isnan(curve_at(x, y, m, 7, 13)) && isnan(curve_at(x, y, m, 7, 16)) && isnan(curve_at(x, y, m, 7, 19)) && curve_at(x, y, m, 7, 12) == 0.8);
}

static void test_json(void)
{
    JVal *v = json_parse("{\"a\":\"\\u00f1 \\ud83d\\ude00 \\ud83d x\",\"b\":\"\\u12\",\"c\":1}");
    ok("un emoji en dos mitades", !strcmp(json_str(json_get(v, "a"), ""), "ñ 😀 \xEF\xBF\xBD x") && json_num(json_get(v, "c"), 0) == 1);
    json_free(v);
    char *deep = malloc(100001);
    memset(deep, '[', 100000);
    deep[100000] = 0;
    v = json_parse(deep);
    ok("un archivo absurdo no tumba el programa", v != NULL);
    json_free(v);
    v = json_parse("\"\\");
    json_free(v);
    free(deep);
}

int main(void)
{
    test_urls();
    test_tile();
    test_tile2();
    test_service();
    test_measures();
    test_bortle();
    test_night();
    test_clock();
    char tmpd[400], dir[500];
    snprintf(dir, sizeof dir, "%s/ob-bitacora-%d", sas_tmp_dir(tmpd, sizeof tmpd), (int)getpid());
    mkdir(dir, 0755);
    test_curve();
    test_json();
    test_logbook(dir);
    test_lists(dir);
    test_obs();
    test_tasks(dir);
    test_plans(dir);
    test_scopes();
    test_cameras(dir);
    sas_rmtree(dir);
    printf("%d comprobaciones, %d fallas\n", n, bad);
    return bad != 0;
}
