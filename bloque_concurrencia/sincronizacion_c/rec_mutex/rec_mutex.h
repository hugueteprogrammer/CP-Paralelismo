#ifndef REC_MUTEX_H
#define REC_MUTEX_H

#include <pthread.h>
#include <limits.h>

typedef struct {
    pthread_mutex_t real;
    pthread_cond_t cond;
    pthread_t owner; /* valido solo cuando num_locks > 0 */
    int num_locks;
} rec_mutex_t;

/* Todas las funciones devuelven 0 en exito y -1 en error. */
int rec_mutex_init(rec_mutex_t *m);
int rec_mutex_destroy(rec_mutex_t *m); /* precondicion: nadie posee ni espera en m */

int rec_mutex_lock(rec_mutex_t *m);
int rec_mutex_unlock(rec_mutex_t *m);
int rec_mutex_trylock(rec_mutex_t *m); /* 0 si adquiere el mutex, -1 si esta ocupado */

#endif