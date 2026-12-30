#ifndef RW_MUTEX_H
#define RW_MUTEX_H

#include <pthread.h>

typedef struct rw_mutex_t {
    pthread_mutex_t mutex;
    pthread_cond_t cond_readers;
    pthread_cond_t cond_writers;
    int readers;         /* lectores activos */
    int writer;          /* 1 si hay un escritor activo, 0 en caso contrario */
    int waiting_writers; /* escritores esperando */
} rw_mutex_t;

/* Todas las funciones devuelven 0 en exito y -1 en error.
   Implementacion con preferencia a escritores y no recursiva. */
int rw_mutex_init(rw_mutex_t *m);
int rw_mutex_destroy(rw_mutex_t *m); /* precondicion: nadie usa ni espera en m */

int rw_mutex_readlock(rw_mutex_t *m);
int rw_mutex_writelock(rw_mutex_t *m);
int rw_mutex_readunlock(rw_mutex_t *m);
int rw_mutex_writeunlock(rw_mutex_t *m);

#endif