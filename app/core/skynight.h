/* Observatorium — el Sol y la Luna de una noche, con las series cortas de Meeus (cap. 25 y 47): alcanzan para los
 * crepúsculos (menos de un minuto) y las salidas de la Luna (un par de minutos). Las efemérides precisas son de
 * Ephemerides.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_SKYNIGHT_H
#define OB_SKYNIGHT_H

/* Alturas (°) del centro del Sol y de la Luna (con paralaje, sin refracción). lon: Este positiva. */
double sn_sun_alt(double jd_utc, double lat, double lon);
double sn_moon_alt(double jd_utc, double lat, double lon);
/* Fracción iluminada (0–1) y si crece (1) o mengua (0). */
double sn_moon_phase(double jd_utc, int *waxing);

/* Cuánta luz queda según la altura del Sol: los crepúsculos terminan a −6°, −12° y −18°. */
typedef enum { SN_DAY, SN_CIVIL, SN_NAUTICAL, SN_ASTRO, SN_NIGHT } SnLight;
SnLight sn_light(double sun_alt);

typedef struct {
    double civil[2], nautical[2];         /* el fin del crepúsculo de la tarde y el comienzo del de la mañana */
    double sunset, dusk, dawn, sunrise;   /* JD UTC; dusk y dawn: el Sol a −18°. NAN si no pasa esa noche */
    double moonrise, moonset;             /* entre un mediodía y el siguiente; NAN si no */
    double illum;                         /* a la medianoche solar */
    int    waxing;
} SkyNight;

/* La noche en curso en jd, o la que viene si es de día: del mediodía solar anterior al siguiente. */
void sn_night(double jd, double lat, double lon, SkyNight *n);

#endif
