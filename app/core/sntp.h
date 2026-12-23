/* Observatorium — el reloj de la PC contra UTC, por NTP (SNTP, RFC 4330).  Sin GTK.
 * El método es el de Ephem Calc para Android (Ntp.kt): cada intercambio da el desvío θ = ((t1 − t0) + (t2 − t3)) / 2 y
 * la ida y vuelta δ = (t3 − t0) − (t2 − t1); el desvío verdadero está dentro de ±δ/2.  Se hacen varios intercambios con
 * varios servidores y queda el de menor ida y vuelta.
 * El signo es el de Ephem Calc: hora verdadera = reloj de la PC + desvío (positivo: el reloj atrasa).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_SNTP_H
#define OB_SNTP_H

#define SNTP_ALERT 0.5                  /* s: desde acá se avisa */
#define SNTP_VALID (12 * 3600.0)        /* s: más vieja, una comprobación ya no sirve (el reloj deriva) */

typedef struct {
    double offset, error;               /* s; error = media ida y vuelta */
    double at;                          /* cuándo, por el reloj de la PC (s desde 1970, UTC) */
    double up;                          /* lo mismo en sntp_uptime(); 0 si viene del registro */
    char   server[64];
} SntpSample;

/* La cuenta, aparte de la red */
void   sntp_put(unsigned char *b, double unix_s);
double sntp_get(const unsigned char *b);
void   sntp_request(unsigned char pkt[48], double t0);
/* 1 si es una respuesta a ese pedido: modo servidor, estrato 1 a 15, sincronizado y con nuestra hora devuelta igual. */
int    sntp_valid(const unsigned char reply[48], const unsigned char req[48]);
void   sntp_solve(double t0, double t1, double t2, double t3, double *offset, double *delay);

/* Mide: bloquea unos segundos, así que con ventana va en otro hilo.  0 si no contestó ninguno.
 * $OBSERVATORIUM_NTP = "host[:puerto],…" cambia los servidores (para las pruebas). */
int    sntp_measure(SntpSample *best);

double sntp_now(void);                  /* el reloj de la PC, s desde 1970 */
double sntp_uptime(void);               /* un reloj que nadie ajusta y que sigue contando con la PC suspendida */
/* 1 si la comprobación todavía vale: menos de 12 horas y nadie cambió la hora desde entonces. */
int    sntp_current(const SntpSample *s, double now, double up);

/* El registro de comprobaciones, <dir>/reloj.csv: hora_utc,desvio_s,error_s,servidor.  Es lo que una medida o una
 * sesión consulta para guardar el desvío que tenía el reloj. */
int    sntp_log_add(const char *dir, const SntpSample *s);
/* La comprobación más cercana a esa hora, a no más de 12 horas.  0 si no hay. */
int    sntp_log_near(const char *dir, double at, SntpSample *out);

#endif
