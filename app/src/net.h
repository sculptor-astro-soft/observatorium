/* Observatorium — bajar el pronóstico con curl o wget (como el resto de la familia), una dirección por vez, y
 * archivarlo para cada lugar del perfil.
 *
 * Lo que sale de la máquina: latest.json y el mosaico de 1° de cada lugar, sin identificadores.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_NET_H
#define OB_NET_H

#include <glib.h>
#include "settings.h"

/* Pone una bajada en la cola. dest se reemplaza solo si terminó bien. done(ok) corre en el bucle de GLib. */
typedef void (*NetDone)(const char *dest, int ok, gpointer data);
void net_get(const char *url, const char *dest, NetDone done, gpointer data);

typedef enum { UP_OK, UP_CURRENT, UP_NO_NET, UP_NO_TOOL, UP_NO_TILE } UpdateResult;
/* El fin de una actualización: cuántos pronósticos nuevos se guardaron (los de hoy y los atrasados). */
typedef void (*UpdateDone)(UpdateResult r, int saved, gpointer data);

/* Pide el último ciclo, guarda el pronóstico de todos los lugares y completa los ciclos de la última semana que
 * falten, mientras el servidor los tenga. force: aunque el último ya esté guardado. 0 si ya hay una en marcha. */
int  update_start(const SasProfile *p, int force, UpdateDone done, gpointer data);
int  update_running(void);

/* El mosaico de un grado, para la capa de brillo: de la caché o del servidor. */
char *tile_cache_path(const char *cycle, double lat, double lon);
/* El ciclo de la última consulta que quedó en la caché. 1 si hay. */
int   cached_cycle(char out[12]);

#endif
