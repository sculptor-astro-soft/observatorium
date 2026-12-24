/* Observatorium — la curva suave de los gráficos (ver curve.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "curve.h"

#include <math.h>

static double secant(const double *x, const double *y, int i) { return (y[i + 1] - y[i]) / (x[i + 1] - x[i]); }

void curve_slopes(const double *x, const double *y, int n, double *m)
{
    for (int i = 0; i < n; i++) {
        double a = i > 0 ? secant(x, y, i - 1) : NAN, b = i + 1 < n ? secant(x, y, i) : NAN;
        if (isnan(a) || isnan(b)) { m[i] = isnan(a) ? (isnan(b) ? 0 : b) : a; continue; }   /* una punta */
        if (a * b <= 0) { m[i] = 0; continue; }                                             /* un máximo o un mínimo */
        double h0 = x[i] - x[i - 1], h1 = x[i + 1] - x[i], w0 = 2 * h1 + h0, w1 = h1 + 2 * h0;
        m[i] = (w0 + w1) / (w0 / a + w1 / b);           /* la media armónica: Fritsch y Butland (1984) */
    }
}

double curve_at(const double *x, const double *y, const double *m, int n, double t)
{
    if (n < 1 || !(t >= x[0] && t <= x[n - 1])) return NAN;
    int i = 0;
    while (i < n - 2 && t > x[i + 1]) i++;
    if (n == 1) return y[0];
    double h = x[i + 1] - x[i], s = (t - x[i]) / h, s2 = s * s, s3 = s2 * s;
    if (isnan(y[i]) || isnan(y[i + 1])) return s == 0 ? y[i] : s == 1 ? y[i + 1] : NAN;
    return (2 * s3 - 3 * s2 + 1) * y[i] + (s3 - 2 * s2 + s) * h * m[i] + (3 * s2 - 2 * s3) * y[i + 1] + (s3 - s2) * h * m[i + 1];
}
