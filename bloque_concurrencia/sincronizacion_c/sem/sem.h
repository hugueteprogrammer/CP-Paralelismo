#ifndef SEM_H
#define SEM_H

#include <pthread.h>
#include <limits.h>
#include <stddef.h>

typedef struct sem_t {
    pthread_cond_t cond;
    pthread_mutex_t mutex;
    int value;
} sem_t;

/* Todas las funciones devuelven 0 en exito y -1 en error. */
int sem_init(sem_t *s, int value);
int sem_destroy(sem_t *s); /* precondicion: ningun hilo usa ni espera en s */

int sem_p(sem_t *s);
int sem_v(sem_t *s);
int sem_tryp(sem_t *s); /* 0 en exito, -1 si el semaforo esta a 0 o en error */

#endif