#include "prio_mutex.h"
#include <stdlib.h>

static bool prioridad_mayor(const prio_mutex_t *m, int prio) {
    for (int i = 0; i < prio; i++) {
        if (m->waiting_threads[i] > 0) {
            return true;
        }
    }
    return false;
}

int prio_mutex_init(prio_mutex_t *m, int num_prios) {
    if (m == NULL || num_prios <= 0) {
        return -1;
    }

    m->is_locked = false;
    m->number_of_locks = num_prios;
    m->waiting_threads = calloc((size_t)num_prios, sizeof(int));
    if (m->waiting_threads == NULL) {
        return -1;
    }

    m->cond = malloc((size_t)num_prios * sizeof(pthread_cond_t));
    if (m->cond == NULL) {
        free(m->waiting_threads);
        m->waiting_threads = NULL;
        return -1;
    }

    if (pthread_mutex_init(&m->internal_mutex, NULL) != 0) {
        free(m->waiting_threads);
        free(m->cond);
        m->waiting_threads = NULL;
        m->cond = NULL;
        return -1;
    }

    for (int i = 0; i < num_prios; i++) {
        if (pthread_cond_init(&m->cond[i], NULL) != 0) {
            for (int j = 0; j < i; j++) {
                pthread_cond_destroy(&m->cond[j]);
            }
            pthread_mutex_destroy(&m->internal_mutex);
            free(m->waiting_threads);
            free(m->cond);
            m->waiting_threads = NULL;
            m->cond = NULL;
            return -1;
        }
    }

    return 0;
}

/* Precondicion: ningun hilo debe poseer el mutex ni estar esperando en el. */
int prio_mutex_destroy(prio_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    int rc = 0;
    if (m->cond != NULL) {
        for (int i = 0; i < m->number_of_locks; i++) {
            if (pthread_cond_destroy(&m->cond[i]) != 0) {
                rc = -1;
            }
        }
        free(m->cond);
        m->cond = NULL;
    }

    free(m->waiting_threads);
    m->waiting_threads = NULL;

    if (pthread_mutex_destroy(&m->internal_mutex) != 0) {
        rc = -1;
    }

    m->number_of_locks = 0;
    m->is_locked = false;
    return rc;
}

int prio_mutex_lock(prio_mutex_t *m, int prio) {
    if (m == NULL || prio < 0 || prio >= m->number_of_locks) {
        return -1;
    }

    pthread_mutex_lock(&m->internal_mutex);

    m->waiting_threads[prio]++;
    /* Espera mientras este ocupado o haya hilos de mayor prioridad (indice menor) esperando. */
    while (m->is_locked || prioridad_mayor(m, prio)) {
        pthread_cond_wait(&m->cond[prio], &m->internal_mutex);
    }
    m->waiting_threads[prio]--;
    m->is_locked = true;

    pthread_mutex_unlock(&m->internal_mutex);
    return 0;
}

int prio_mutex_unlock(prio_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    pthread_mutex_lock(&m->internal_mutex);
    if (!m->is_locked) {
        pthread_mutex_unlock(&m->internal_mutex);
        return -1;
    }
    m->is_locked = false;

    /* Despierta a un hilo en la prioridad mas alta (indice mas bajo) con espera. */
    for (int i = 0; i < m->number_of_locks; i++) {
        if (m->waiting_threads[i] > 0) {
            pthread_cond_signal(&m->cond[i]);
            break;
        }
    }

    pthread_mutex_unlock(&m->internal_mutex);
    return 0;
}

int prio_mutex_trylock(prio_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    pthread_mutex_lock(&m->internal_mutex);
    /* Falla si esta ocupado o si hay cualquier hilo esperando (en cualquier prioridad).
       Para competir como prioridad mas baja, cambiar por: m->number_of_locks - 1. */
    if (m->is_locked || prioridad_mayor(m, m->number_of_locks)) {
        pthread_mutex_unlock(&m->internal_mutex);
        return -1;
    }
    m->is_locked = true;

    pthread_mutex_unlock(&m->internal_mutex);
    return 0;
}