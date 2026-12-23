/* Fechas y escalas de tiempo (Meeus, cap. 7).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "sastime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

double sas_jd(int y, int mo, int d, int h, int mi, double s)
{
    if (mo <= 2) { y--; mo += 12; }
    int a = y / 100, b = 2 - a + a / 4;
    double day = d + (h + mi / 60.0 + s / 3600.0) / 24.0;
    return floor(365.25 * (y + 4716)) + floor(30.6001 * (mo + 1)) + day + b - 1524.5;
}

void sas_cal(double jd, int *y, int *mo, int *d, int *h, int *mi, double *s)
{
    /* Redondeo a la milésima de segundo para no mostrar 59.9999 s. */
    jd = floor(jd * 86400000.0 + 0.5) / 86400000.0;
    double z = floor(jd + 0.5), f = jd + 0.5 - z;
    double alpha = floor((z - 1867216.25) / 36524.25);
    double a = z + 1 + alpha - floor(alpha / 4);
    double b = a + 1524, c = floor((b - 122.1) / 365.25);
    double dd = floor(365.25 * c), e = floor((b - dd) / 30.6001);
    *d = (int)(b - dd - floor(30.6001 * e));
    *mo = (int)(e < 14 ? e - 1 : e - 13);
    *y = (int)(*mo > 2 ? c - 4716 : c - 4715);
    double secs = f * 86400.0;
    *h = (int)(secs / 3600);
    secs -= *h * 3600.0;
    *mi = (int)(secs / 60);
    *s = secs - *mi * 60.0;
}

int sas_parse_iso(const char *str, double *jd)
{
    int y, mo, d, h = 0, mi = 0;
    double s = 0;
    char sep;
    if (!str) return 0;
    int n = sscanf(str, "%d-%d-%d%c%d:%d:%lf", &y, &mo, &d, &sep, &h, &mi, &s);
    if (n < 3) return 0;
    if (n > 3 && sep != 'T' && sep != ' ' && sep != 't') return 0;
    if (n > 3 && n < 6) return 0;   /* hora incompleta */
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s >= 61)
        return 0;
    *jd = sas_jd(y, mo, d, h, mi, s);
    return 1;
}

void sas_fmt_iso(double jd, char *out, int len, char sep)
{
    int y, mo, d, h, mi;
    double s;
    sas_cal(jd + (sep == ' ' ? 30.0 / 86400.0 : 0.5 / 86400.0), &y, &mo, &d, &h, &mi, &s);
    if (sep == ' ')
        snprintf(out, (size_t)len, "%04d-%02d-%02d %02d:%02d", y, mo, d, h, mi);
    else
        snprintf(out, (size_t)len, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, mo, d, h, mi, (int)s);
}

void sas_fmt_hm(double jd, char *out, int len, int secs)
{
    int y, mo, d, h, mi;
    double s;
    sas_cal(jd + (secs ? 0.5 : 30.0) / 86400.0, &y, &mo, &d, &h, &mi, &s);
    if (secs) snprintf(out, (size_t)len, "%02d:%02d:%02d", h, mi, (int)s);
    else snprintf(out, (size_t)len, "%02d:%02d", h, mi);
}

double sas_jd_now(void)
{
    return 2440587.5 + (double)time(NULL) / 86400.0;
}

/* Desde cuándo rige cada valor de TAI − UTC (s), de 10 s en 1972 a 37 s desde 2017 (IERS, Bulletin C): la tabla de
 * siempre, si no se leyó otra. */
static const double LEAP0[][2] = {
    {2441317.5, 10}, {2441499.5, 11}, {2441683.5, 12}, {2442048.5, 13}, {2442413.5, 14}, {2442778.5, 15},
    {2443144.5, 16}, {2443509.5, 17}, {2443874.5, 18}, {2444239.5, 19}, {2444786.5, 20}, {2445151.5, 21},
    {2445516.5, 22}, {2446247.5, 23}, {2447161.5, 24}, {2447892.5, 25}, {2448257.5, 26}, {2448804.5, 27},
    {2449169.5, 28}, {2449534.5, 29}, {2450083.5, 30}, {2450630.5, 31}, {2451179.5, 32}, {2453736.5, 33},
    {2454832.5, 34}, {2456109.5, 35}, {2457204.5, 36}, {2457754.5, 37},
};

#define LEAP_MAX 64
static double leap_jd[LEAP_MAX], leap_val[LEAP_MAX], leap_expires = NAN;
static int nleap;

static void leap_default(void)
{
    nleap = (int)(sizeof LEAP0 / sizeof LEAP0[0]);
    for (int i = 0; i < nleap; i++) { leap_jd[i] = LEAP0[i][0]; leap_val[i] = LEAP0[i][1]; }
}

static const char *MONTHS_EN[] = { "January", "February", "March", "April", "May", "June", "July", "August",
                                   "September", "October", "November", "December" };

int sas_leap_parse(const char *path, double *jd, double *val, int max, double *expires)
{
    *expires = NAN;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256];
    int n = 0, ok = 1;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') {
            const char *e = strstr(line, "File expires on");
            int d, y;
            char mon[16];
            if (e && sscanf(e, "File expires on %d %15s %d", &d, mon, &y) == 3)
                for (int m = 0; m < 12; m++)
                    if (!strcmp(mon, MONTHS_EN[m])) *expires = sas_jd(y, m + 1, d, 0, 0, 0);
            continue;
        }
        double mjd, v;
        int d, mo, y;
        if (sscanf(line, "%lf %d %d %d %lf", &mjd, &d, &mo, &y, &v) != 5) {
            /* las líneas en blanco no cuentan; cualquier otra cosa invalida el archivo */
            for (const char *c = line; *c; c++)
                if (*c != ' ' && *c != '\t' && *c != '\n' && *c != '\r') { ok = 0; break; }
            continue;
        }
        if (n >= max || (n && (mjd <= jd[n - 1] - 2400000.5 || v <= val[n - 1]))) { ok = 0; break; }
        jd[n] = mjd + 2400000.5;
        val[n] = v;
        n++;
    }
    fclose(f);
    if (!ok || n < 28 || val[n - 1] < 37 || fabs(jd[0] - 2441317.5) > 0.01) return 0;
    return n;
}

int sas_leap_load(const char *path)
{
    double jd[LEAP_MAX], v[LEAP_MAX], exp;
    int n = sas_leap_parse(path, jd, v, LEAP_MAX, &exp);
    if (!n) return 0;
    memcpy(leap_jd, jd, sizeof(double) * (size_t)n);
    memcpy(leap_val, v, sizeof(double) * (size_t)n);
    nleap = n;
    leap_expires = exp;
    return n;
}

void sas_leap_info(double *tai_utc, double *since, double *expires)
{
    if (!nleap) leap_default();
    if (tai_utc) *tai_utc = leap_val[nleap - 1];
    if (since) *since = leap_jd[nleap - 1];
    if (expires) *expires = leap_expires;
}

double sas_tt_utc(double jd)
{
    if (!nleap) leap_default();
    if (jd < leap_jd[0]) {
        /* Antes de 1972 no hay segundos intercalares: ΔT aproximado (Espenak y Meeus, 1961–1986). */
        double t = (jd - 2446431.5) / 365.25;   /* años desde 1986.0 */
        return 45.45 + 1.067 * t - t * t / 260.0 - t * t * t / 718.0;
    }
    for (int i = nleap - 1; i >= 0; i--)
        if (jd >= leap_jd[i]) return leap_val[i] + 32.184;
    return 42.184;
}

double sas_centuries_tt(double jd)
{
    return (jd + sas_tt_utc(jd) / 86400.0 - SAS_J2000) / 36525.0;
}

double sas_utc_offset_zone(double jd, const char *zone)
{
#ifdef _WIN32
    /* Windows no conoce los nombres de la base de husos: «America/Montevideo» daría UTC. La hora del sistema. */
    if (strchr(zone, '/')) return sas_utc_offset(jd, NAN);
#endif
    /* TZ por un momento: localtime_r la lee con tzset */
    const char *old = getenv("TZ");
    char *saved = old ? strdup(old) : NULL;
    setenv("TZ", zone, 1);
    tzset();
    double off = sas_utc_offset(jd, NAN);
    if (saved) { setenv("TZ", saved, 1); free(saved); }
    else unsetenv("TZ");
    tzset();
    return off;
}

double sas_utc_offset(double jd, double tz_hours)
{
    if (isfinite(tz_hours)) return tz_hours;
    double secs = (jd - 2440587.5) * 86400.0;
    if (secs < -2e9 || secs > 4e9) secs = 0;   /* fuera de lo que time_t de 32 bits representa */
    time_t t = (time_t)floor(secs);
    struct tm lt, gt;
    if (!localtime_r(&t, &lt) || !gmtime_r(&t, &gt)) return 0;
    /* la diferencia entre la hora local y la UTC del mismo instante, sin timegm (no es POSIX) */
    long dl = ((lt.tm_year - gt.tm_year) * 366L + (lt.tm_yday - gt.tm_yday)) * 86400L
            + (lt.tm_hour - gt.tm_hour) * 3600L + (lt.tm_min - gt.tm_min) * 60L + (lt.tm_sec - gt.tm_sec);
    /* un cambio de año entre las dos fechas: el día del año salta, no 366 días */
    if (lt.tm_year != gt.tm_year) dl = (lt.tm_year > gt.tm_year ? 1 : -1) * 86400L
            + (lt.tm_hour - gt.tm_hour) * 3600L + (lt.tm_min - gt.tm_min) * 60L + (lt.tm_sec - gt.tm_sec);
    return dl / 3600.0;
}
