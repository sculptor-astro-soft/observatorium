/* Observatorium — los datos de una observación (ver obs.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "obs.h"
#include "gettext.h"
#include "lists.h"
#include "sastime.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define OPTS(a) { a, sizeof a / sizeof *a }

static const ObsOpt CATEGORY[] = { { "planet", N_("Planeta") }, { "moon", N_("Luna") }, { "sun", N_("Sol") }, { "double", N_("Estrella doble") },
    { "star", N_("Estrella") }, { "cluster", N_("Cúmulo") }, { "nebula", N_("Nebulosa") }, { "galaxy", N_("Galaxia") }, { "comet", N_("Cometa") },
    { "meteor", N_("Meteoros") }, { "satellite", N_("Satélite") }, { "other", N_("Otro") } };
static const ObsOpt INSTRUMENT[] = { { "eye", N_("A ojo") }, { "binocular", N_("Binoculares") } };
static const ObsOpt QUALITY[] = { { "1", N_("Apenas") }, { "2", N_("Difícil") }, { "3", N_("Bien") }, { "4", N_("Muy bien") }, { "5", N_("Perfecto") } };
static const ObsOpt MINUTES[] = { { "1", N_("< 5 min") }, { "5", N_("5–15 min") }, { "15", N_("15–30 min") }, { "30", N_("+30 min") } };
static const ObsOpt WITH[] = { { "visual", N_("Visual") }, { "sketch", N_("Dibujo") }, { "photo", N_("Foto o video") }, { "averted", N_("Visión indirecta") } };
static const ObsOpt SPLIT[] = { { "yes", N_("Separada limpia") }, { "partly", N_("Tocándose") }, { "no", N_("No se separó") } };
static const ObsOpt YESNO[] = { { "yes", N_("Sí") }, { "partly", N_("En parte") }, { "no", N_("No") } };
static const ObsOpt COLORS[] = { { "white", N_("blanca") }, { "yellow", N_("amarilla") }, { "orange", N_("naranja") }, { "red", N_("roja") },
    { "blue", N_("azulada") }, { "green", N_("verde") } };
static const ObsOpt METHOD[] = { { "front", N_("Filtro frontal") }, { "projection", N_("Proyección") }, { "wedge", N_("Cuña de Herschel") }, { "halpha", N_("H-alfa") } };
static const ObsOpt BRIGHT[] = { { "star", N_("Como una estrella común") }, { "bright", N_("Como las más brillantes") }, { "venus", N_("Como Venus") },
    { "fireball", N_("Más que Venus (bólido)") } };
static const ObsOpt MODE[] = { { "single", N_("Un meteoro") }, { "count", N_("Un conteo") } };
static const ObsOpt SATELLITE[] = { { "iss", N_("EEI (Estación Espacial)") }, { "tiangong", "Tiangong" }, { "hubble", "Hubble" }, { "starlink", N_("Tren de Starlink") },
    { "other", N_("Otro") } };
static const ObsOpt ANTONIADI[] = { { "I", N_("I · perfecto") }, { "II", N_("II · leves ondulaciones") }, { "III", N_("III · moderado") }, { "IV", N_("IV · pobre") },
    { "V", N_("V · muy malo") } };
static const ObsOpt TRANSPARENCY[] = { { "1", N_("1 · muy brumoso") }, { "2", "2" }, { "3", N_("3 · normal") }, { "4", "4" }, { "5", N_("5 · excepcional") } };
static const ObsOpt PHOTO[] = { { "sky", N_("Cielo u objeto") }, { "group", N_("Amigos") }, { "gear", N_("Equipo") }, { "sketch", N_("Dibujo") }, { "site", N_("Lugar") },
    { "other", N_("Otra") } };
/* Las claves son las de Observing Log; las apps de escritorio comparten la de su versión para Android. */
static const ObsOpt SOURCE[] = { { "atlas", "Uranographia / Celestial Maps" }, { "startest", "Telescopium / Star Test Analyzer" },
    { "planetary", "Planetographia / Planetary Stacker" }, { "seeing", "Telescopium / Seeing Analyzer" }, { "wolf", "Heliographia / Wolf Counter" },
    { "ephemcalc", "Ephemerides / Ephem Calc" }, { "nbody", "Mechanica / Orbit Lab" }, { "doublestar", "Double Stars" }, { "other", N_("Otra app") } };
static const ObsOpt SUB[] = { { "open", N_("cúmulo abierto") }, { "globular", N_("cúmulo globular") }, { "emission", N_("nebulosa de emisión") },
    { "reflection", N_("nebulosa de reflexión") }, { "planetary", N_("nebulosa planetaria") }, { "dark", N_("nebulosa oscura") }, { "snr", N_("resto de supernova") },
    { "spiral", N_("galaxia espiral") }, { "elliptical", N_("galaxia elíptica") }, { "lenticular", N_("galaxia lenticular") }, { "irregular", N_("galaxia irregular") },
    { "starcloud", N_("nube estelar") }, { "asterism", N_("asterismo") }, { "double", N_("estrella doble") } };
/* Cómo se observó. Las tres últimas son con cámara: "planetary", "ccd" y "photo" son también los tipos de cámara del perfil. */
static const ObsOpt TECHNIQUE[] = { { "visual", N_("Visual") }, { "planetary", N_("Cámara planetaria") }, { "ccd", N_("Cámara CCD") }, { "photo", N_("Fotográfica") } };
static const ObsOpt TRAIN[] = { { "train", N_("Estela persistente") } }, FLARE[] = { { "flare", N_("Destello") } };

static const ObsOpt D_JUPITER[] = { { "bands", N_("Bandas") }, { "grs", N_("Gran Mancha Roja") }, { "moons", N_("Lunas") }, { "shadow", N_("Sombra de una luna") } };
static const ObsOpt D_SATURN[] = { { "rings", N_("Anillos") }, { "cassini", N_("División de Cassini") }, { "titan", N_("Titán") }, { "bands", N_("Bandas") } };
static const ObsOpt D_MARS[] = { { "cap", N_("Casquete polar") }, { "dark", N_("Manchas oscuras") }, { "phase", N_("Fase") } };
static const ObsOpt D_VENUS[] = { { "phase", N_("Fase") } };
static const ObsOpt D_URANUS[] = { { "disk", N_("Disco") }, { "moons", N_("Lunas") } };
static const ObsOpt D_PLANET[] = { { "disk", N_("Disco") }, { "phase", N_("Fase") }, { "bands", N_("Bandas") }, { "moons", N_("Lunas") } };
static const ObsOpt D_MOON[] = { { "terminator", N_("Sobre el terminador") }, { "earthshine", N_("Luz cenicienta") } };
static const ObsOpt D_GALAXY[] = { { "core", N_("Núcleo") }, { "halo", N_("Halo") }, { "arms", N_("Brazos") }, { "dust", N_("Banda de polvo") } };
static const ObsOpt D_COMET[] = { { "coma", N_("Coma") }, { "tail", N_("Cola") } };

/* Las lluvias de la lista de trabajo de la IMO: el máximo, cuántos días antes y después, el radiante (°) y r. */
static const struct { int month, day, before, after; double ra, dec, r; } SHOWER[] = {
    { 1, 3, 6, 9, 230, 49, 2.1 }, { 2, 8, 8, 12, 210, -59, 2.0 }, { 4, 22, 8, 8, 271, 34, 2.1 }, { 5, 6, 17, 22, 338, -1, 2.4 }, { 7, 30, 18, 24, 340, -16, 3.2 },
    { 7, 30, 27, 16, 306, -8, 2.5 }, { 8, 12, 26, 12, 48, 58, 2.2 }, { 10, 8, 2, 2, 262, 54, 2.6 }, { 10, 21, 19, 17, 95, 16, 2.5 }, { 11, 5, 56, 35, 50, 15, 2.3 },
    { 11, 17, 11, 13, 152, 22, 2.5 }, { 12, 14, 10, 6, 112, 33, 2.6 }, { 12, 22, 5, 4, 217, 76, 3.0 } };
#define NSHOWER ((int)(sizeof SHOWER / sizeof *SHOWER))
static const ObsOpt SHOWERS[] = { { "QUA", N_("Cuadrántidas") }, { "ACE", N_("Alfa Centáuridas") }, { "LYR", N_("Líridas") }, { "ETA", N_("Eta Acuáridas") },
    { "SDA", N_("Delta Acuáridas del Sur") }, { "CAP", N_("Alfa Capricórnidas") }, { "PER", N_("Perseidas") }, { "DRA", N_("Dracónidas") }, { "ORI", N_("Oriónidas") },
    { "TAU", N_("Táuridas") }, { "LEO", N_("Leónidas") }, { "GEM", N_("Gemínidas") }, { "URS", N_("Úrsidas") }, { "spor", N_("Esporádico") } };

ObsOpts obs_opts(ObsSet s)
{
    static const ObsOpts O[] = { OPTS(CATEGORY), OPTS(INSTRUMENT), OPTS(QUALITY), OPTS(MINUTES), OPTS(WITH), OPTS(SPLIT), OPTS(YESNO), OPTS(COLORS), OPTS(METHOD),
        OPTS(BRIGHT), { BRIGHT, 3 }, OPTS(MODE), OPTS(SATELLITE), OPTS(ANTONIADI), OPTS(TRANSPARENCY), OPTS(PHOTO), OPTS(SOURCE), OPTS(SHOWERS), OPTS(SUB),
        OPTS(TRAIN), OPTS(FLARE), OPTS(TECHNIQUE) };
    return O[s];
}

ObsOpts obs_subs(const char *cat)
{
    if (!strcmp(cat, "cluster")) return (ObsOpts){ SUB, 2 };
    if (!strcmp(cat, "nebula")) return (ObsOpts){ SUB + 2, 5 };
    if (!strcmp(cat, "galaxy")) return (ObsOpts){ SUB + 7, 4 };
    return (ObsOpts){ NULL, 0 };
}

ObsOpts obs_details(const char *cat, const char *object)
{
    if (!strcmp(cat, "planet")) {
        char t[300], w[24];
        static const struct { const char *name; ObsOpts o; } P[] = { { "jupiter", OPTS(D_JUPITER) }, { "saturno", OPTS(D_SATURN) }, { "saturn", OPTS(D_SATURN) },
            { "marte", OPTS(D_MARS) }, { "mars", OPTS(D_MARS) }, { "venus", OPTS(D_VENUS) }, { "mercurio", OPTS(D_VENUS) }, { "mercury", OPTS(D_VENUS) },
            { "mercure", OPTS(D_VENUS) }, { "urano", OPTS(D_URANUS) }, { "uranus", OPTS(D_URANUS) }, { "neptuno", OPTS(D_URANUS) }, { "neptune", OPTS(D_URANUS) },
            { "netuno", OPTS(D_URANUS) }, { "saturne", OPTS(D_SATURN) } };
        lists_norm(object, t + 1, sizeof t - 2);
        t[0] = ' ';
        strcat(t, " ");
        for (size_t i = 0; i < sizeof P / sizeof *P; i++) {
            snprintf(w, sizeof w, " %s ", P[i].name);
            if (strstr(t, w)) return P[i].o;
        }
        return (ObsOpts)OPTS(D_PLANET);
    }
    if (!strcmp(cat, "moon")) return (ObsOpts)OPTS(D_MOON);
    if (!strcmp(cat, "galaxy")) return (ObsOpts)OPTS(D_GALAXY);
    if (!strcmp(cat, "comet")) return (ObsOpts)OPTS(D_COMET);
    if (!strcmp(cat, "meteor")) return (ObsOpts)OPTS(TRAIN);
    if (!strcmp(cat, "satellite")) return (ObsOpts)OPTS(FLARE);
    return (ObsOpts){ NULL, 0 };
}

const char *obs_guess(const char *object)
{
    static const struct { const char *name, *cat; } W[] = { { "luna", "moon" }, { "moon", "moon" }, { "lune", "moon" }, { "lua", "moon" }, { "sol", "sun" },
        { "sun", "sun" }, { "soleil", "sun" } };
    char t[300];
    ListHit h[16];
    lists_norm(object, t, sizeof t);
    if (!*t) return "";
    for (size_t i = 0; i < sizeof W / sizeof *W; i++) if (!strcmp(t, W[i].name)) return W[i].cat;
    if (obs_details("planet", object).o != D_PLANET) return "planet";
    const char *ty = lists_type(object, "other");
    if (!strncmp(ty, "open", 4) || !strncmp(ty, "glob", 4) || !strncmp(ty, "starc", 5)) return "cluster";
    if (!strncmp(ty, "double", 6)) return "double";
    if (strstr("spiral elliptical lenticular irregular", ty) && *ty) return "galaxy";
    if (*ty && strncmp(ty, "aster", 5)) return "nebula";
    int n = lists_match(object, "double", h, 16);
    if (n) return "double";
    return lists_match(object, "moon", h, 16) > 1 ? "moon" : "";
}

static const char *label(ObsOpts o, const char *code)
{
    for (int i = 0; i < o.n; i++) if (!strcmp(o.o[i].code, code)) return _(o.o[i].label);
    return NULL;
}

const char *obs_label(ObsSet s, const char *code) { const char *l = label(obs_opts(s), code); return l ? l : code; }

int obs_faint(const char *c)
{
    return !strcmp(c, "cluster") || !strcmp(c, "nebula") || !strcmp(c, "galaxy") || !strcmp(c, "comet") || !strcmp(c, "double") || !strcmp(c, "star");
}

/* ------------------------------------------------------------------ el resumen */
typedef struct { char *s; size_t n, k; } Out;

static void part(Out *o, const char *sep, const char *t)
{
    if (!t || !*t || o->k >= o->n) return;
    o->k += (size_t)snprintf(o->s + o->k, o->n - o->k, "%s%s", o->k ? sep : "", t);
}

/* Las etiquetas de una lista de códigos, juntas; skip: un código que no se nombra. */
static void codes(Out *o, const LogEntry *e, const char *key, ObsOpts opts, const char *before, const char *sep, const char *skip)
{
    char b[300], w[40];
    Out q = { b, sizeof b, 0 };
    b[0] = 0;
    for (const char *p = log_get(e, key); *p;) {
        size_t n = strcspn(p, " ");
        if (n >= sizeof w) n = sizeof w - 1;
        memcpy(w, p, n);
        w[n] = 0;
        if (n && (!skip || strcmp(w, skip))) part(&q, sep, label(opts, w));
        p += n + strspn(p + n, " ");
    }
    if (!b[0]) return;
    char t[360];
    snprintf(t, sizeof t, "%s%s", before, b);
    part(o, " · ", t);
}

char *obs_summary(const LogEntry *e, char *out, size_t n)
{
    Out o = { out, n, 0 };
    const char *cat = log_get(e, "category"), *dot = " · ";
    char b[200];
    out[0] = 0;
    codes(&o, e, "sub", obs_opts(OS_SUB), "", " + ", NULL);
    codes(&o, e, "quality", obs_opts(OS_QUALITY), "", ", ", NULL);
    codes(&o, e, "minutes", obs_opts(OS_MINUTES), "", ", ", NULL);
    codes(&o, e, "method", obs_opts(OS_METHOD), "", ", ", NULL);
    if (*log_get(e, "antoniadi")) { snprintf(b, sizeof b, "Antoniadi %s", log_get(e, "antoniadi")); part(&o, dot, b); }
    if (*log_get(e, "groups")) { snprintf(b, sizeof b, _("Grupos de manchas: %s"), log_get(e, "groups")); part(&o, dot, b); }
    if (!strcmp(cat, "cluster")) { snprintf(b, sizeof b, "%s: ", _("Resuelto en estrellas")); codes(&o, e, "resolved", obs_opts(OS_YESNO), b, ", ", NULL); }
    if (!strcmp(cat, "double")) codes(&o, e, "resolved", obs_opts(OS_SPLIT), "", ", ", NULL);
    codes(&o, e, "colors", obs_opts(OS_COLORS), "", "/", NULL);
    if (*log_get(e, "est")) { snprintf(b, sizeof b, "m ≈ %s", log_get(e, "est")); part(&o, dot, b); }
    codes(&o, e, "details", obs_details(cat, log_get(e, "object")), "", ", ", NULL);
    codes(&o, e, "sat", obs_opts(OS_SATELLITE), "", ", ", NULL);
    codes(&o, e, "bright", obs_opts(OS_BRIGHT), "", ", ", NULL);
    codes(&o, e, "shower", obs_opts(OS_SHOWER), "", ", ", NULL);
    if (!strcmp(log_get(e, "mode"), "count")) {
        if (*log_get(e, "total")) {
            snprintf(b, sizeof b, _("%s meteoros en %s min, magnitud límite %s"), log_get(e, "total"), *log_get(e, "teff") ? log_get(e, "teff") : "?",
                     *log_get(e, "lm") ? log_get(e, "lm") : "?");
            part(&o, dot, b);
        }
        if (*log_get(e, "from")) { snprintf(b, sizeof b, _("de la lluvia: %s"), log_get(e, "from")); part(&o, dot, b); }
        if (*log_get(e, "brightn")) { snprintf(b, sizeof b, _("brillantes: %s"), log_get(e, "brightn")); part(&o, dot, b); }
        if (*log_get(e, "fireballs")) { snprintf(b, sizeof b, _("bólidos: %s"), log_get(e, "fireballs")); part(&o, dot, b); }
        if (*log_get(e, "zhr")) { snprintf(b, sizeof b, _("THZ ≈ %s"), log_get(e, "zhr")); part(&o, dot, b); }
    }
    codes(&o, e, "with", obs_opts(OS_WITH), "", ", ", "visual");
    if (*log_get(e, "capture")) { snprintf(b, sizeof b, _("captura: %s"), log_get(e, "capture")); part(&o, dot, b); }
    return out;
}

char *obs_setup(const LogEntry *e, char *out, size_t n)
{
    static const char *const K[] = { "telescope", "eyepiece", "barlow", "filter" };
    Out o = { out, n, 0 };
    char b[40];
    out[0] = 0;
    codes(&o, e, "instrument", obs_opts(OS_INSTRUMENT), "", ", ", NULL);
    for (int i = 0; i < 4; i++) part(&o, " · ", log_get(e, K[i]));
    if (*log_get(e, "mag")) { snprintf(b, sizeof b, "%s×", log_get(e, "mag")); part(&o, " · ", b); }
    if (*log_get(e, "tfov")) { snprintf(b, sizeof b, _("campo %s°"), log_get(e, "tfov")); part(&o, " · ", b); }
    return out;
}

/* ------------------------------------------------------------------ meteoros */
static double from_peak(int i, double jd)
{
    int y, mo, d, h, mi;
    double s, best = 1e9;
    sas_cal(jd, &y, &mo, &d, &h, &mi, &s);
    for (int k = y - 1; k <= y + 1; k++) {
        double x = jd - sas_jd(k, SHOWER[i].month, SHOWER[i].day, 0, 0, 0);
        if (fabs(x) < fabs(best)) best = x;
    }
    return best;
}

int obs_showers(double jd, const char **out, int max)
{
    double d[NSHOWER];
    int id[NSHOWER], n = 0;
    for (int i = 0; i < NSHOWER; i++) {
        double x = from_peak(i, jd);
        if (x < -SHOWER[i].before || x > SHOWER[i].after) continue;
        int k = n++;
        for (; k > 0 && d[k - 1] > fabs(x); k--) { d[k] = d[k - 1]; id[k] = id[k - 1]; }
        d[k] = fabs(x);
        id[k] = i;
    }
    if (n > max) n = max;
    for (int i = 0; i < n; i++) out[i] = SHOWERS[id[i]].code;
    return n;
}

double obs_zhr(const char *shower, int n, double teff, double lm, double jd, double lat, double lon)
{
    const double R = M_PI / 180;
    int i = 0;
    while (i < NSHOWER && strcmp(SHOWERS[i].code, shower)) i++;
    if (i == NSHOWER || n < 0 || !(teff > 0) || isnan(lm) || isnan(lat) || isnan(lon)) return NAN;
    double st = 280.46061837 + 360.98564736629 * (jd - 2451545.0) + lon, H = (st - SHOWER[i].ra) * R;    /* Meeus, 12.4 */
    double sh = sin(lat * R) * sin(SHOWER[i].dec * R) + cos(lat * R) * cos(SHOWER[i].dec * R) * cos(H);
    if (sh < sin(10 * R)) return NAN;
    return n * pow(SHOWER[i].r, 6.5 - lm) / (teff / 60 * sh);
}
