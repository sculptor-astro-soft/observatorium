/* Una curva suave que pasa por los datos y no inventa nada entre ellos: el interpolador cúbico monótono de Fritsch y
 * Carlson (1980). Entre dos datos nunca se sale de sus valores, como sí hace un spline común.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_CURVE_H
#define OB_CURVE_H

/* Las pendientes en cada dato. x creciente; un y NAN corta la curva ahí. m: n lugares. */
void   curve_slopes(const double *x, const double *y, int n, double *m);
/* El valor en t; NAN fuera de los datos o en un corte. */
double curve_at(const double *x, const double *y, const double *m, int n, double t);

#endif
