/* Observatorium — pruebas del núcleo, sin GTK ni red.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "../core/forecast.h"
#include "../core/sastime.h"
#include "../core/skynight.h"
#include "../core/sntp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../core/sas_compat.h"

static int n, bad;
static void ok(const char *what, int c) { n++; if (!c) { bad++; printf("MAL  %s\n", what); } }
static void near(const char *what, double x, double y, double tol) { n++; if (!(fabs(x - y) <= tol)) { bad++; printf("MAL  %s: %.6f, se esperaba %.6f\n", what, x, y); } }

/* Los casos de SkyForecastTest.kt (Observatory), más el nodo con la altura. */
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
    /* −34.90 está a 11 km del nodo de −35 (600 m de altura) y a 17 km del de −34.75 (30 m) */
    fc_from_tile(t, -34.90, -55.80, 20, f);
    near("en un lugar bajo, el nodo de su altura", f->node_lat, -34.75, 1e-9);
    fc_from_tile(t, -34.90, -55.80, 600, f);
    near("en uno alto, el otro", f->node_lat, -35, 1e-9);
    fc_from_tile(t, -34.80, -55.90, 20, f);
    int nn = fc_nights(f, k, 8);
    ok("dos noches", nn == 2 && k[0].first == 2 && k[0].last == 5 && k[1].first == 8);
    near("mediana del seeing", k[0].seeing, 1.3, 1e-9);
    near("media de las nubes", k[0].clouds, 16.25, 1e-9);
    near("media de despejado", k[0].clear, 0.75, 1e-9);
    ok("inestable por el lifted index", k[0].unstable == 1 && k[0].li == -2.5 && k[0].cape == 900);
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

static void test_bortle(void)
{
    static const struct { double m; const char *c; } T[] = { { 22.1, "1" }, { 21.9, "1" }, { 21.89, "2" }, { 21.3, "3" }, { 20.8, "4" },
        { 20.79, "4.5" }, { 20.1, "4.5" }, { 19.1, "5" }, { 18.0, "6–7" }, { 17.9, "8–9" } };
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) ok("clase de Bortle", !strcmp(fc_bortle_class(fc_bortle(T[i].m)), T[i].c));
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

int main(void)
{
    test_urls();
    test_tile();
    test_bortle();
    test_night();
    test_clock();
    printf("%d comprobaciones, %d fallas\n", n, bad);
    return bad != 0;
}
