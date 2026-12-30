#include "sem.h"

int sem_init(sem_t *s, int value) {
    pthread_mutex_init(&s->mutex, NULL);
    pthread_cond_init(&s->cond, NULL);
    s->value = value;
    return 0;
}

int sem_destroy(sem_t *s) {
    pthread_mutex_destroy(&s->mutex);
    pthread_cond_destroy(&s->cond);
    return 0;
}

int sem_p(sem_t *s) {
    pthread_mutex_lock(&s->mutex);
    
    //Si el valor es 0, el hilo se duerme
    while (s->value <= 0) {
        pthread_cond_wait(&s->cond, &s->mutex); 
    }
    
    //Cuando despierta (y el valor es > 0), resta 1
    s->value--;
    
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

int sem_v(sem_t *s) {
    pthread_mutex_lock(&s->mutex);
    s->value++;
    pthread_cond_signal(&s->cond); // Despertar a un hilo que esté esperando
    pthread_mutex_unlock(&s->mutex);
    return 0;
}

int sem_tryp(sem_t *s) { 
    pthread_mutex_lock(&s->mutex);
    if (s->value <= 0) {
        pthread_mutex_unlock(&s->mutex); //Si no hay recursos, no se duerme, fracasa y devuelve -1
        return -1;
    }
    s->value--;
    pthread_mutex_unlock(&s->mutex);
    return 0;
}
