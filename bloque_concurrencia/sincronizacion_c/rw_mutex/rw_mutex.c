#include "rw_mutex.h"
#include <limits.h>
#include <stddef.h>

int rw_mutex_init(rw_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_init(&m->mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&m->cond_readers, NULL) != 0) {
        pthread_mutex_destroy(&m->mutex);
        return -1;
    }
    if (pthread_cond_init(&m->cond_writers, NULL) != 0) {
        pthread_cond_destroy(&m->cond_readers);
        pthread_mutex_destroy(&m->mutex);
        return -1;
    }

    m->readers = 0;
    m->writer = 0;
    m->waiting_writers = 0;
    return 0;
}

int rw_mutex_destroy(rw_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&m->mutex) != 0) {
        return -1;
    }
    if (m->readers > 0 || m->writer || m->waiting_writers > 0) {
        pthread_mutex_unlock(&m->mutex);
        return -1;
    }
    pthread_mutex_unlock(&m->mutex);

    int rc = 0;
    if (pthread_cond_destroy(&m->cond_writers) != 0) {
        rc = -1;
    }
    if (pthread_cond_destroy(&m->cond_readers) != 0) {
        rc = -1;
    }
    if (pthread_mutex_destroy(&m->mutex) != 0) {
        rc = -1;
    }
    return rc;
}

int rw_mutex_readlock(rw_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&m->mutex) != 0) {
        return -1;
    }
    while (m->writer || m->waiting_writers > 0) {
        pthread_cond_wait(&m->cond_readers, &m->mutex);
    }
    if (m->readers == INT_MAX) {
        pthread_mutex_unlock(&m->mutex);
        return -1;
    }
    m->readers++;
    pthread_mutex_unlock(&m->mutex);
    return 0;
}

int rw_mutex_writelock(rw_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&m->mutex) != 0) {
        return -1;
    }
    m->waiting_writers++;
    while (m->writer || m->readers > 0) {
        pthread_cond_wait(&m->cond_writers, &m->mutex);
    }
    m->waiting_writers--;
    m->writer = 1;
    pthread_mutex_unlock(&m->mutex);
    return 0;
}

int rw_mutex_readunlock(rw_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&m->mutex) != 0) {
        return -1;
    }
    if (m->readers <= 0) {
        pthread_mutex_unlock(&m->mutex);
        return -1;
    }
    m->readers--;
    if (m->readers == 0 && m->waiting_writers > 0) {
        pthread_cond_signal(&m->cond_writers);
    }
    pthread_mutex_unlock(&m->mutex);
    return 0;
}

int rw_mutex_writeunlock(rw_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&m->mutex) != 0) {
        return -1;
    }
    if (!m->writer) {
        pthread_mutex_unlock(&m->mutex);
        return -1;
    }
    m->writer = 0;
    if (m->waiting_writers > 0) {
        pthread_cond_signal(&m->cond_writers);
    } else {
        pthread_cond_broadcast(&m->cond_readers);
    }
    pthread_mutex_unlock(&m->mutex);
    return 0;
}