/* Observatorium — los mapas incluidos (ver datasets.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "datasets.h"

#include <stdio.h>
#include <string.h>

static char dir[1024] = "data";

void ds_set_dir(const char *d) { snprintf(dir, sizeof dir, "%s", d); }

const Dataset *ds_find(const char *id)
{
    static const Dataset D[] = { { "world", "map/world.txt" }, { "detail", "map/detail.txt" } };
    for (size_t i = 0; i < sizeof D / sizeof *D; i++) if (!strcmp(D[i].id, id)) return &D[i];
    return NULL;
}

const char *ds_path(const Dataset *d, char *out, size_t n)
{
    snprintf(out, n, "%s/%s", dir, d->rel);
    return out;
}
