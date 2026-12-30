#include "rec_mutex.h"

int rec_mutex_init(rec_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_init(&m->real, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&m->cond, NULL) != 0) {
        pthread_mutex_destroy(&m->real);
        return -1;
    }

    m->num_locks = 0;
    return 0;
}

int rec_mutex_destroy(rec_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&m->real) != 0) {
        return -1;
    }
    if (m->num_locks != 0) {
        pthread_mutex_unlock(&m->real);
        return -1;
    }
    pthread_mutex_unlock(&m->real);

    int rc = 0;
    if (pthread_cond_destroy(&m->cond) != 0) {
        rc = -1;
    }
    if (pthread_mutex_destroy(&m->real) != 0) {
        rc = -1;
    }
    return rc;
}

int rec_mutex_lock(rec_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    pthread_t self = pthread_self();

    if (pthread_mutex_lock(&m->real) != 0) {
        return -1;
    }

    while (m->num_locks > 0 && !pthread_equal(m->owner, self)) {
        pthread_cond_wait(&m->cond, &m->real);
    }

    if (m->num_locks == INT_MAX) {
        pthread_mutex_unlock(&m->real);
        return -1;
    }

    if (m->num_locks == 0) {
        m->owner = self;
    }
    m->num_locks++;

    pthread_mutex_unlock(&m->real);
    return 0;
}

int rec_mutex_unlock(rec_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    pthread_t self = pthread_self();

    if (pthread_mutex_lock(&m->real) != 0) {
        return -1;
    }

    if (m->num_locks == 0 || !pthread_equal(m->owner, self)) {
        pthread_mutex_unlock(&m->real);
        return -1;
    }

    m->num_locks--;
    if (m->num_locks == 0) {
        pthread_cond_signal(&m->cond);
    }

    pthread_mutex_unlock(&m->real);
    return 0;
}

int rec_mutex_trylock(rec_mutex_t *m) {
    if (m == NULL) {
        return -1;
    }

    pthread_t self = pthread_self();

    if (pthread_mutex_lock(&m->real) != 0) {
        return -1;
    }

    if (m->num_locks > 0 && !pthread_equal(m->owner, self)) {
        pthread_mutex_unlock(&m->real);
        return -1;
    }

    if (m->num_locks == INT_MAX) {
        pthread_mutex_unlock(&m->real);
        return -1;
    }

    if (m->num_locks == 0) {
        m->owner = self;
    }
    m->num_locks++;

    pthread_mutex_unlock(&m->real);
    return 0;
}