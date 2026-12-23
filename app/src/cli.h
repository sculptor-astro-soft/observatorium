/* Observatorium — la línea de comandos, sin ventana. Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_CLI_H
#define OB_CLI_H
/* ¿Hay una acción de línea de comandos? */
int cli_wanted(int argc, char **argv);
int cli_run(int argc, char **argv);
#endif
