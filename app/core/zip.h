/* Un lector y un escritor de ZIP con zlib, por partes: sirven para respaldos con fotos y audios de cualquier tamaño
 * (hasta los 4 GB del formato clásico). El lector usa el directorio central, porque Android (ZipOutputStream) escribe
 * los tamaños después de los datos. Sin GTK ni GLib.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_ZIP_H
#define OB_ZIP_H

#include <stddef.h>

/* Llama a where por cada archivo del ZIP: escribe en out la ruta donde dejarlo (o devuelve 0 para saltearlo). La
 * carpeta tiene que existir. Devuelve cuántos extrajo, o −1 si no es un ZIP o está roto. */
typedef int (*ZipWhere)(const char *name, char *out, size_t n, void *data);
int zip_extract(const char *path, ZipWhere where, void *data);

typedef struct ZipW ZipW;
ZipW *zipw_open(const char *path);              /* escribe en un temporal al lado */
int   zipw_mem(ZipW *z, const char *name, const void *p, size_t n);
int   zipw_file(ZipW *z, const char *name, const char *path);
int   zipw_close(ZipW *z);                      /* 1 si quedó entero; si no, no deja nada */

#endif
