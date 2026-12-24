/* Observatorium — el Sol y la Luna de una noche (ver skynight.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "skynight.h"
#include "sastime.h"

#include <math.h>
#include <stddef.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define D (M_PI / 180.0)

/* Meeus, cap. 25: longitud aparente del Sol (0.01°). */
static double sun_lon(double T)
{
    double L = 280.46646 + 36000.76983 * T, M = (357.52911 + 35999.05029 * T) * D;
    double C = (1.914602 - 0.004817 * T) * sin(M) + 0.019993 * sin(2 * M) + 0.000289 * sin(3 * M);
    return L + C - 0.00569 - 0.00478 * sin((125.04 - 1934.136 * T) * D);
}

/* Meeus, cap. 47, los términos mayores: unas centésimas de grado. dist en km. */
static void moon_ecl(double T, double *lon, double *lat, double *dist)
{
    static const struct { signed char d, m, mp, f; double l, r; } LR[] = {
        { 0, 0, 1, 0, 6.288774, -20905.355 }, { 2, 0, -1, 0, 1.274027, -3699.111 }, { 2, 0, 0, 0, 0.658314, -2955.968 },
        { 0, 0, 2, 0, 0.213618, -569.925 }, { 0, 1, 0, 0, -0.185116, 48.888 }, { 0, 0, 0, 2, -0.114332, -3.149 },
        { 2, 0, -2, 0, 0.058793, 246.158 }, { 2, -1, -1, 0, 0.057066, -152.138 }, { 2, 0, 1, 0, 0.053322, -170.733 },
        { 2, -1, 0, 0, 0.045758, -204.586 }, { 0, 1, -1, 0, -0.040923, -129.620 }, { 1, 0, 0, 0, -0.034720, 108.743 },
        { 0, 1, 1, 0, -0.030383, 104.755 }, { 2, 0, 0, -2, 0.015327, 10.321 }, { 0, 0, 1, 2, -0.012528, 0 },
        { 0, 0, 1, -2, 0.010980, 79.661 }, { 4, 0, -1, 0, 0.010675, -34.782 }, { 0, 0, 3, 0, 0.010034, -23.210 },
        { 4, 0, -2, 0, 0.008548, -21.636 }, { 2, 1, -1, 0, -0.007888, 24.208 }, { 2, 1, 0, 0, -0.006766, 30.824 } };
    static const struct { signed char d, m, mp, f; double b; } B[] = {
        { 0, 0, 0, 1, 5.128122 }, { 0, 0, 1, 1, 0.280602 }, { 0, 0, 1, -1, 0.277693 }, { 2, 0, 0, -1, 0.173237 },
        { 2, 0, -1, 1, 0.055413 }, { 2, 0, -1, -1, 0.046271 }, { 2, 0, 0, 1, 0.032573 }, { 0, 0, 2, 1, 0.017198 },
        { 2, 0, 1, -1, 0.009266 }, { 0, 0, 2, -1, 0.008822 }, { 2, -1, 0, -1, 0.008216 }, { 2, 0, -2, -1, 0.004324 } };
    double L = 218.3164477 + 481267.88123421 * T, d = (297.8501921 + 445267.1114034 * T) * D,
           m = (357.5291092 + 35999.0502909 * T) * D, mp = (134.9633964 + 477198.8675055 * T) * D,
           f = (93.2720950 + 483202.0175233 * T) * D, sl = 0, sr = 0, sb = 0;
    for (size_t i = 0; i < sizeof LR / sizeof *LR; i++) {
        double a = LR[i].d * d + LR[i].m * m + LR[i].mp * mp + LR[i].f * f;
        sl += LR[i].l * sin(a);
        sr += LR[i].r * cos(a);
    }
    for (size_t i = 0; i < sizeof B / sizeof *B; i++) sb += B[i].b * sin(B[i].d * d + B[i].m * m + B[i].mp * mp + B[i].f * f);
    *lon = L + sl;
    *lat = sb;
    *dist = 385000.56 + sr;
}

static double altitude(double jd, double lon_ecl, double lat_ecl, double lat, double lon)
{
    double T = sas_centuries_tt(jd), e = (23.439291 - 0.0130042 * T) * D, l = lon_ecl * D, b = lat_ecl * D;
    double ra = atan2(sin(l) * cos(e) - tan(b) * sin(e), cos(l));
    double sd = sin(b) * cos(e) + cos(b) * sin(e) * sin(l), cd = sqrt(1 - sd * sd);
    double gmst = 280.46061837 + 360.98564736629 * (jd - SAS_J2000);
    double H = (fmod(gmst, 360.0) + lon) * D - ra;
    return asin(sin(lat * D) * sd + cos(lat * D) * cd * cos(H)) / D;
}

double sn_sun_alt(double jd, double lat, double lon)
{
    return altitude(jd, sun_lon(sas_centuries_tt(jd)), 0, lat, lon);
}

double sn_moon_alt(double jd, double lat, double lon)
{
    double l, b, r;
    moon_ecl(sas_centuries_tt(jd), &l, &b, &r);
    double h = altitude(jd, l, b, lat, lon);
    return h - asin(6378.14 / r) / D * cos(h * D);
}

double sn_moon_phase(double jd, int *waxing)
{
    double l, b, r, T = sas_centuries_tt(jd), s = sun_lon(T);
    moon_ecl(T, &l, &b, &r);
    double el = acos(cos(b * D) * cos((l - s) * D));
    if (waxing) *waxing = sin((l - s) * D) > 0;
    double i = atan2(149597870.7 * sin(el), r - 149597870.7 * cos(el));
    return (1 + cos(i)) / 2;
}

typedef double (*AltFn)(double, double, double);

/* El primer cruce de h en [a, b], subiendo (dir 1) o bajando (−1); NAN si no hay. */
static double crossing(AltFn f, double a, double b, double lat, double lon, double h, int dir)
{
    const double step = 10 / 1440.0;
    double y0 = f(a, lat, lon) - h;
    for (double t = a; t < b; t += step) {
        double y1 = f(t + step, lat, lon) - h;
        if ((dir > 0 && y0 < 0 && y1 >= 0) || (dir < 0 && y0 >= 0 && y1 < 0)) {
            double lo = t, hi = t + step;
            for (int k = 0; k < 24; k++) {
                double mid = (lo + hi) / 2, ym = f(mid, lat, lon) - h;
                if ((ym < 0) == (y0 < 0)) lo = mid; else hi = mid;
            }
            return (lo + hi) / 2;
        }
        y0 = y1;
    }
    return NAN;
}

SnLight sn_light(double h)
{
    return h >= -0.833 ? SN_DAY : h >= -6 ? SN_CIVIL : h >= -12 ? SN_NAUTICAL : h >= -18 ? SN_ASTRO : SN_NIGHT;
}

void sn_night(double jd, double lat, double lon, SkyNight *n)
{
    /* el mediodía solar medio anterior a jd; si el Sol ya salió hace rato, la noche que viene es la de este mediodía */
    double noon = floor(jd + lon / 360.0) - lon / 360.0;
    if (noon > jd) noon -= 1;
    if (jd - noon > 0.5) {
        double rise = crossing(sn_sun_alt, noon + 0.5, noon + 1, lat, lon, -0.833, 1);
        if (!isnan(rise) && jd > rise) noon += 1;
    }
    double mid = noon + 0.5, end = noon + 1;
    n->sunset = crossing(sn_sun_alt, noon, mid, lat, lon, -0.833, -1);
    n->dusk = crossing(sn_sun_alt, noon, mid, lat, lon, -18, -1);
    n->dawn = crossing(sn_sun_alt, mid, end, lat, lon, -18, 1);
    for (int k = 0; k < 2; k++) {
        n->civil[k] = crossing(sn_sun_alt, k ? mid : noon, k ? end : mid, lat, lon, -6, k ? 1 : -1);
        n->nautical[k] = crossing(sn_sun_alt, k ? mid : noon, k ? end : mid, lat, lon, -12, k ? 1 : -1);
    }
    n->sunrise = crossing(sn_sun_alt, mid, end, lat, lon, -0.833, 1);
    /* el limbo superior con la refracción: 34′ + 15.5′ (la paralaje ya está en la altura) */
    n->moonrise = crossing(sn_moon_alt, noon, end, lat, lon, -0.825, 1);
    n->moonset = crossing(sn_moon_alt, noon, end, lat, lon, -0.825, -1);
    n->illum = sn_moon_phase(mid, &n->waxing);
}
