/* Observatorium — las tareas de la noche: lo que hay que hacer a una hora («Tomar flats»), en <dir>/tareas.json. Son de la
 * PC: a la bitácora llegan recién cuando se hacen, como una nota con su hora. Sin GTK ni GLib.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_TASKS_H
#define OB_TASKS_H

typedef struct {
    char      id[12];
    long long time, done;       /* ms desde 1970; done 0: pendiente */
    char      text[160], scope[96];     /* scope: con qué instrumento; "" si es de todos */
    char      session[64], entry[40];   /* la nota que dejó en la bitácora al hacerse */
    int       told;             /* ya se avisó que era la hora */
} Task;

typedef struct { int n; Task *t; } TaskList;    /* por la hora */

void  tasks_load(TaskList *l, const char *dir);
int   tasks_save(const TaskList *l, const char *dir);   /* 1 si se pudo; olvida las de hace más de 60 días */
void  tasks_free(TaskList *l);
Task *tasks_add(TaskList *l, const char *text, const char *scope, long long time);   /* con un id nuevo */
Task *tasks_find(TaskList *l, const char *id);          /* NULL si no está */
void  tasks_remove(TaskList *l, const char *id);
void  tasks_move(TaskList *l, const char *id, long long time);      /* vuelve a avisar */

/* «faltan 2 h 05 min», «faltan 4:32», «¡ahora!», «hace 12 min»: qué decir según lo que falta (ms). */
char *tasks_countdown(long long left, char *out, int n);

#endif
