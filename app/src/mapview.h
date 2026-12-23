/* Ephemerides — un mapa con zoom para elegir un lugar o seguir un eclipse: el mundo de Natural Earth 1:110m de lejos y
 * las costas, límites, lagos y pueblos de 1:10m de cerca. Rueda o botones + y − para el zoom (alrededor del puntero),
 * arrastrar para moverlo, un clic para poner el pin. Proyección equirrectangular con la escala del paralelo central.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef EP_MAPVIEW_H
#define EP_MAPVIEW_H

#include <gtk/gtk.h>

typedef struct MapView MapView;

/* Dibujar encima de la tierra y debajo del pin (la sombra de un eclipse…). */
typedef void (*MapOverlay)(MapView *m, cairo_t *cr, gpointer data);
/* El usuario puso el pin. */
typedef void (*MapPicked)(MapView *m, double lat, double lon, gpointer data);

MapView   *mapview_new(void);
GtkWidget *mapview_widget(MapView *m);   /* se libera con el widget */

void mapview_set_overlay(MapView *m, MapOverlay f, gpointer data);
void mapview_set_picked(MapView *m, MapPicked f, gpointer data);
/* Centrar en (lat, lon) con un ancho visible de span grados de longitud. */
void mapview_show(MapView *m, double lat, double lon, double span);
void mapview_set_pin(MapView *m, double lat, double lon);   /* NAN, NAN: sin pin */
int  mapview_pin(const MapView *m, double *lat, double *lon);
/* Un punto fijo de referencia (el sitio de siempre), dibujado como un círculo. */
void mapview_set_home(MapView *m, double lat, double lon);
void mapview_redraw(MapView *m);
/* Visión nocturna, para todos los mapas: los colores invertidos y en rojo. */
void mapview_set_night(int on);

/* Para la capa de encima: de lat/lon a píxeles y al revés, y lo que se ve. */
void mapview_xy(const MapView *m, double lat, double lon, double *x, double *y);
void mapview_latlon(const MapView *m, double x, double y, double *lat, double *lon);
void mapview_bounds(const MapView *m, double *lat0, double *lat1, double *lon0, double *lon1);
double mapview_scale(const MapView *m);   /* píxeles por grado de latitud */
int  mapview_width(const MapView *m);
int  mapview_height(const MapView *m);

/* Enlazar el mapa con los campos de un formulario: un clic llena la latitud y la longitud (y el nombre, si está vacío
 * o lo había puesto el mapa: el pueblo más cercano); escribir las coordenadas mueve el pin. name puede ser NULL. */
void mapview_bind_entries(MapView *m, GtkWidget *lat, GtkWidget *lon, GtkWidget *name);
/* Leer los campos y poner el pin (por ejemplo, después de llenarlos desde una lista). */
void mapview_sync_from_entries(MapView *m);

/* El pueblo más cercano a (lat, lon) entre los de Natural Earth, a menos de max_km; NULL si no hay. */
const char *mapview_nearest_town(double lat, double lon, double max_km, double *dist_km);

#endif
