/* Observatorium — el reloj de la PC contra UTC, por NTP (ver sntp.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <unistd.h>
#endif
#include "sntp.h"
#include "sastime.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sas_compat.h"

#define EPOCH 2208988800.0              /* s de 1900 (NTP) a 1970 (Unix) */
#define TWO32 4294967296.0
#define UNIX_JD 2440587.5

/* ------------------------------------------------------------------ los relojes */
#ifdef _WIN32

static double filetime(const FILETIME *f)
{
    ULARGE_INTEGER u;
    u.LowPart = f->dwLowDateTime;
    u.HighPart = f->dwHighDateTime;
    return (double)(u.QuadPart / 10000000ULL) - 11644473600.0 + (double)(u.QuadPart % 10000000ULL) / 1e7;
}

double sntp_now(void)
{
    typedef void (WINAPI *Precise)(LPFILETIME);
    static Precise precise;
    static int looked;
    FILETIME f, g;
    if (!looked) {      /* desde Windows 8 */
        union { FARPROC p; Precise f; } u;
        u.p = GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetSystemTimePreciseAsFileTime");
        precise = u.f;
        looked = 1;
    }
    if (precise) { precise(&f); return filetime(&f); }
    GetSystemTimeAsFileTime(&g);
    return filetime(&g);
}

/* El reloj de Windows 7 avanza a saltos de hasta 16 ms: se espera a que salte, y ahí vale lo que dice. */
static void on_the_tick(void)
{
    double a = sntp_now();
    DWORD t = GetTickCount();
    while (sntp_now() == a && GetTickCount() - t < 50) ;
}

static double mono(void)
{
    LARGE_INTEGER c, f;
    QueryPerformanceCounter(&c);
    QueryPerformanceFrequency(&f);
    return (double)c.QuadPart / (double)f.QuadPart;
}

double sntp_uptime(void) { return (double)GetTickCount64() / 1000; }

typedef SOCKET Sock;
#define BAD_SOCK INVALID_SOCKET
#define sock_close closesocket

#else

double sntp_now(void)
{
    struct timeval t;
    gettimeofday(&t, NULL);
    return (double)t.tv_sec + t.tv_usec / 1e6;
}

static void on_the_tick(void) { }

static double clock_s(clockid_t c)
{
    struct timespec t;
    return clock_gettime(c, &t) ? NAN : (double)t.tv_sec + t.tv_nsec / 1e9;
}

static double mono(void) { return clock_s(CLOCK_MONOTONIC); }

double sntp_uptime(void)
{
#ifdef CLOCK_BOOTTIME
    double b = clock_s(CLOCK_BOOTTIME);
    if (!isnan(b)) return b;
#endif
    return mono();
}

typedef int Sock;
#define BAD_SOCK (-1)
#define sock_close close

#endif

/* ------------------------------------------------------------------ la cuenta */
void sntp_put(unsigned char *b, double s)
{
    double w = floor(s), f = floor((s - w) * TWO32);
    unsigned long sec = (unsigned long)fmod(w + EPOCH, TWO32), frac = (unsigned long)f;
    for (int k = 0; k < 4; k++) {
        b[k] = (unsigned char)(sec >> (24 - 8 * k) & 255);
        b[4 + k] = (unsigned char)(frac >> (24 - 8 * k) & 255);
    }
}

double sntp_get(const unsigned char *b)
{
    double sec = 0, frac = 0;
    for (int k = 0; k < 4; k++) { sec = sec * 256 + b[k]; frac = frac * 256 + b[4 + k]; }
    if (sec < TWO32 / 2) sec += TWO32;          /* la cuenta de NTP vuelve a cero en 2036 */
    return sec - EPOCH + frac / TWO32;
}

void sntp_request(unsigned char p[48], double t0)
{
    memset(p, 0, 48);
    p[0] = 0x1B;                                /* versión 3, cliente */
    sntp_put(p + 40, t0);
}

int sntp_valid(const unsigned char r[48], const unsigned char req[48])
{
    static const unsigned char zero[8];
    int mode = r[0] & 7, leap = r[0] >> 6, stratum = r[1];
    return mode == 4 && leap != 3 && stratum >= 1 && stratum <= 15 && !memcmp(r + 24, req + 40, 8) &&
           memcmp(r + 32, zero, 8) && memcmp(r + 40, zero, 8);
}

void sntp_solve(double t0, double t1, double t2, double t3, double *off, double *delay)
{
    *off = ((t1 - t0) + (t2 - t3)) / 2;
    *delay = (t3 - t0) - (t2 - t1);
}

/* ------------------------------------------------------------------ la red */
static int query(const struct addrinfo *ai, SntpSample *s)
{
    unsigned char req[48], r[64];
    int ok = 0;
    Sock k = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (k == BAD_SOCK) return 0;
#ifdef _WIN32
    DWORD to = 1500;
#else
    struct timeval to = { 1, 500000 };
#endif
    setsockopt(k, SOL_SOCKET, SO_RCVTIMEO, (const void *)&to, sizeof to);
    /* conectado, solo llega lo que manda ese servidor */
    if (connect(k, ai->ai_addr, (int)ai->ai_addrlen) == 0) {
        on_the_tick();
        double t0 = sntp_now(), m0 = mono();
        sntp_request(req, t0);
        if (send(k, (const void *)req, 48, 0) == 48 && recv(k, (void *)r, sizeof r, 0) >= 48) {
            /* t3 por el reloj monótono: si alguien ajusta la hora en el medio, no estropea la cuenta */
            double t3 = t0 + (mono() - m0), d;
            if (sntp_valid(r, req)) {
                sntp_solve(t0, sntp_get(r + 32), sntp_get(r + 40), t3, &s->offset, &d);
                s->error = d / 2 > 0.001 ? d / 2 : 0.001;
                s->at = t3;
                s->up = sntp_uptime();
                ok = d > -0.001;
            }
        }
    }
    sock_close(k);
    return ok;
}

int sntp_measure(SntpSample *best)
{
    const char *env = getenv("OBSERVATORIUM_NTP");
    char list[400];
    int got = 0;
    snprintf(list, sizeof list, "%s", env && env[0] ? env : "time.google.com,time.cloudflare.com,pool.ntp.org,time.windows.com");
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w)) return 0;
#endif
    memset(best, 0, sizeof *best);
    for (char *h = list, *end; h && *h; h = end) {
        if ((end = strchr(h, ','))) *end++ = 0;
        char *port = strchr(h, ':');
        if (port) *port++ = 0;
        struct addrinfo hint, *res = NULL, *ai;
        memset(&hint, 0, sizeof hint);
        hint.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(h, port ? port : "123", &hint, &res) || !res) continue;
        /* tres intercambios con la primera dirección que conteste; las que no, no se insisten */
        int tries = 0, n = 0;
        for (ai = res; ai && tries < 2 && !n; ai = ai->ai_next, tries++)
            for (int k = 0; k < 3; k++) {
                SntpSample s;
                memset(&s, 0, sizeof s);
                if (!query(ai, &s)) break;
                snprintf(s.server, sizeof s.server, "%.63s", h);
                n++;
                if (!got++ || s.error < best->error) *best = s;
            }
        freeaddrinfo(res);
        if (got >= 6 && best->error < 0.030) break;     /* dos servidores y buena precisión: alcanza */
    }
#ifdef _WIN32
    WSACleanup();
#endif
    return got > 0;
}

int sntp_current(const SntpSample *s, double now, double up)
{
    if (s->at <= 0 || s->up <= 0) return 0;
    double dt = up - s->up;
    return dt >= 0 && dt <= SNTP_VALID && fabs((now - s->at) - dt) < 0.25;
}

/* ------------------------------------------------------------------ el registro */
static void log_path(const char *dir, char *out, size_t n) { snprintf(out, n, "%s/reloj.csv", dir); }

int sntp_log_add(const char *dir, const SntpSample *s)
{
    char p[1200], t[40];
    log_path(dir, p, sizeof p);
    sas_fmt_iso(s->at / 86400 + UNIX_JD, t, sizeof t, 'T');
    /* en milisegundos enteros, para que el punto decimal no dependa del idioma */
    long o = lround(fabs(s->offset) * 1000), e = lround(s->error * 1000);
    FILE *f = fopen(p, "a");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    if (ftell(f) == 0) fprintf(f, "hora_utc,desvio_s,error_s,servidor\n");
    fprintf(f, "%s,%s%ld.%03ld,%ld.%03ld,%s\n", t, s->offset < 0 && o ? "-" : "", o / 1000, o % 1000, e / 1000, e % 1000, s->server);
    return fclose(f) == 0;
}

/* "-12.345" sin mirar el idioma */
static int dec(const char *s, double *v)
{
    int neg = *s == '-';
    long a, b;
    if (sscanf(s + neg, "%ld.%3ld", &a, &b) != 2) return 0;
    *v = (neg ? -1 : 1) * (a + b / 1000.0);
    return 1;
}

int sntp_log_near(const char *dir, double at, SntpSample *out)
{
    char p[1200], l[300], t[40], o[24], e[24], srv[64];
    double best = SNTP_VALID, jd;
    int got = 0;
    log_path(dir, p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        SntpSample s;
        memset(&s, 0, sizeof s);
        if (sscanf(l, "%39[^,],%23[^,],%23[^,],%63[^,\r\n]", t, o, e, srv) != 4 || !sas_parse_iso(t, &jd) ||
            !dec(o, &s.offset) || !dec(e, &s.error)) continue;
        s.at = (jd - UNIX_JD) * 86400;
        snprintf(s.server, sizeof s.server, "%s", srv);
        if (fabs(s.at - at) <= best) { best = fabs(s.at - at); *out = s; got = 1; }
    }
    fclose(f);
    return got;
}
