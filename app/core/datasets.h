/* Observatorium — los archivos del programa que lee src/mapview (el mismo de Ephemerides, donde los conjuntos de datos
 * además se bajan): acá solo los dos mapas de Natural Earth, incluidos.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_DATASETS_H
#define OB_DATASETS_H

#include <stddef.h>

typedef struct { const char *id, *rel; } Dataset;

const Dataset *ds_find(const char *id);         /* "world", "detail" */
void           ds_set_dir(const char *dir);     /* la carpeta de los datos incluidos */
const char    *ds_path(const Dataset *d, char *out, size_t n);

#endif
