/* Fechas y escalas de tiempo de las apps de escritorio de Sculptor Astro Soft.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Día juliano y calendario gregoriano (Meeus, cap. 7), fechas ISO, TT − UTC y la hora local. Las funciones
 * de fecha vienen de Heliographia (core/ephem.c, hg_jd…); acá llevan el prefijo de la familia para que las
 * apps que se sumen al núcleo común usen el mismo archivo.
 *
 * Todo el programa lleva el tiempo como día juliano UTC (double: la décima de milisegundo).
 */
#ifndef SAS_TIME_H
#define SAS_TIME_H

#define SAS_J2000 2451545.0

/* Día juliano de una fecha y hora del calendario gregoriano. */
double sas_jd(int y, int mo, int d, int h, int mi, double s);
void   sas_cal(double jd, int *y, int *mo, int *d, int *h, int *mi, double *s);

/* "2026-12-01T13:45:00", "2026-12-01 13:45", "2026-12-01 13:45:10.5" o "2026-12-01". 1 si se pudo. */
int    sas_parse_iso(const char *s, double *jd);
/* "2026-12-01T13:45:00Z" (sep = 'T') o "2026-12-01 13:45" (sep = ' ', sin segundos ni Z). */
void   sas_fmt_iso(double jd, char *out, int len, char sep);
/* "13:45" o "13:45:07" (secs = 1); redondeado al minuto o al segundo. */
void   sas_fmt_hm(double jd, char *out, int len, int secs);
double sas_jd_now(void);

/* TT − UTC (s): los segundos intercalares desde 1972 + 32.184 s. Usa la tabla leída con sas_leap_load, o la que trae
 * el programa (hasta los 37 s de 2017) si no se leyó ninguna. */
double sas_tt_utc(double jd_utc);
/* Lee una tabla de segundos intercalares en el formato del Leap_Second.dat del IERS ("MJD día mes año TAI−UTC" por
 * línea, comentarios con #). expires: el JD de la línea «File expires on 28 June 2027», o NAN si no la tiene.
 * Devuelve cuántos valores leyó (0 si el archivo no sirve: menos de 28 valores, fuera de orden o sin los 37 s). */
int    sas_leap_parse(const char *path, double *jd, double *tai_utc, int max, double *expires);
/* La deja en uso. Devuelve cuántos valores tiene, o 0 (y sigue la anterior). */
int    sas_leap_load(const char *path);
/* El último valor de TAI − UTC en uso, desde cuándo rige (JD) y cuándo vence la tabla (NAN: no se sabe). */
void   sas_leap_info(double *tai_utc, double *since, double *expires);

/* Siglos julianos de TT desde J2000.0. */
double sas_centuries_tt(double jd_utc);

/* Diferencia de la hora local con UTC (horas) en ese instante. tz_hours fijo si es finito; si es NAN, la del
 * sistema (TZ y la base de husos horarios, con el horario de verano donde lo haya). */
double sas_utc_offset(double jd_utc, double tz_hours);

/* Lo mismo para un huso con nombre de la base de husos horarios ("America/Montevideo"), con su horario de verano. */
double sas_utc_offset_zone(double jd_utc, const char *zone);

#endif
