/* Observatorium — los eventos de la noche, en <dir>/tareas.json. Hay dos clases:
 *   recordatorio  algo de la observación que hay que hacer a una hora («Tomar flats»): lleva cuenta regresiva y avisa;
 *   tarea         lo demás («Pedir pizza», «Recargar las pilas»): solo su hora.
 * Son de la PC: a la bitácora llegan recién cuando se hacen, como una nota, y solo si se pidió. Sin GTK ni GLib.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef OB_TASKS_H
#define OB_TASKS_H

typedef struct {
    char      id[12];
    long long time, done;       /* ms desde 1970; done 0: pendiente */
    int       timer;            /* 1: recordatorio; 0: tarea */
    int       keep;             /* al hacerse, queda también en la bitácora */
    char      text[160];
    char      scopes[400];      /* de qué instrumentos (ver log_scope), separados por \n; "" si es de todos */
    char      session[64], entry[40];   /* la nota que dejó en la bitácora al hacerse */
    int       told;             /* ya se avisó que era la hora */
} Task;

typedef struct { int n; Task *t; } TaskList;    /* por la hora */

void  tasks_load(TaskList *l, const char *dir);
int   tasks_save(const TaskList *l, const char *dir);   /* 1 si se pudo; olvida las de hace más de 60 días */
void  tasks_free(TaskList *l);
Task *tasks_add(TaskList *l, const char *text, int timer, long long time);   /* con un id nuevo */
Task *tasks_find(TaskList *l, const char *id);          /* NULL si no está */
void  tasks_remove(TaskList *l, const char *id);
/* 1 si es de ese instrumento, o de todos. */
int   tasks_is_of(const Task *t, const char *scope);
/* El próximo pendiente a partir de now; NULL si no queda ninguno. */
const Task *tasks_next(const TaskList *l, long long now);
void  tasks_move(TaskList *l, const char *id, long long time);      /* vuelve a avisar */

/* «faltan 2 h 05 min», «faltan 4:32», «¡ahora!», «hace 12 min»: qué decir según lo que falta (ms). */
char *tasks_countdown(long long left, char *out, int n);
/* «en 45 min», «en 2 h 05 min», «en menos de un minuto» */
char *tasks_in(long long left, char *out, int n);

#endif
