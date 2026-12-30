#include "sem.h"

int sem_init(sem_t *s, int value) {
    if (s == NULL || value < 0) {
        return -1;
    }

    if (pthread_mutex_init(&s->mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&s->cond, NULL) != 0) {
        pthread_mutex_destroy(&s->mutex);
        return -1;
    }

    s->value = value;
    return 0;
}

int sem_destroy(sem_t *s) {
    if (s == NULL) {
        return -1;
    }

    int rc = 0;
    if (pthread_cond_destroy(&s->cond) != 0) {
        rc = -1;
    }
    if (pthread_mutex_destroy(&s->mutex) != 0) {
        rc = -1;
    }
    return rc;
}

int sem_p(sem_t *s) {
    if (s == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&s->mutex) != 0) {
        return -1;
    }
    while (s->value <= 0) {
        if (pthread_cond_wait(&s->cond, &s->mutex) != 0) {
            pthread_mutex_unlock(&s->mutex);
            return -1;
        }
    }
    s->value--;
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

int sem_v(sem_t *s) {
    if (s == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&s->mutex) != 0) {
        return -1;
    }
    if (s->value == INT_MAX) {
        pthread_mutex_unlock(&s->mutex);
        return -1;
    }
    s->value++;
    pthread_cond_signal(&s->cond);
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

int sem_tryp(sem_t *s) {
    if (s == NULL) {
        return -1;
    }

    if (pthread_mutex_lock(&s->mutex) != 0) {
        return -1;
    }
    if (s->value <= 0) {
        pthread_mutex_unlock(&s->mutex);
        return -1;
    }
    s->value--;
    pthread_mutex_unlock(&s->mutex);
    return 0;
}