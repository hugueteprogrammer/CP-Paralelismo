#ifndef PRIO_MUTEX_H
#define PRIO_MUTEX_H

#include <pthread.h>
#include <stdbool.h>

typedef struct prio_mutex_t {
    pthread_mutex_t internal_mutex;
    bool is_locked;
    int number_of_locks;
    int *waiting_threads;
    pthread_cond_t *cond;
} prio_mutex_t;

/* Niveles validos: 0 (prioridad mas alta) .. num_prios - 1 (mas baja). */
int prio_mutex_init(prio_mutex_t *m, int num_prios);
int prio_mutex_destroy(prio_mutex_t *m);

int prio_mutex_lock(prio_mutex_t *m, int prio);
int prio_mutex_unlock(prio_mutex_t *m);
int prio_mutex_trylock(prio_mutex_t *m); /* 0 si adquiere el mutex, -1 en otro caso */

#endif