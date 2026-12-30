#include "rec_mutex.h"

int rec_mutex_init(rec_mutex_t *m) {
    int res = pthread_mutex_init(&m->real,NULL);
    
    if (res != 0)
        return res;
    m-> num_locks = 0;
    
    return 0;
}

int rec_mutex_destroy(rec_mutex_t *m) {
    if(m->num_locks != 0)
        return -1;
    return pthread_mutex_destroy(&m->real);
}

int rec_mutex_lock(rec_mutex_t *m) {
    pthread_t self = pthread_self();

    if(m->num_locks > 0 && pthread_equal(m->owner, self)){
        m->num_locks++;
        return 0;
    }

    //Si llegamos hasta aquí el mutex está libre o no somos su dueño
    int res = pthread_mutex_lock(&m->real);
    if(res != 0) 
        return res; 
    
    m -> owner = self; 
    m -> num_locks = 1; 

    return 0;
}

int rec_mutex_unlock(rec_mutex_t *m) {
    pthread_t self = pthread_self();

    if(m->num_locks > 0 && pthread_equal(m->owner,self)){
        m->num_locks--;

        if(m->num_locks == 0)
            return pthread_mutex_unlock(&m->real); 

        return 0;
    }

    //No somos dueños o ya estaba desbloqueado
    return -1;
}

int rec_mutex_trylock(rec_mutex_t *m) {
    pthread_t self = pthread_self();

    if(m->num_locks > 0 && pthread_equal(m->owner, self)){
        m->num_locks++;
        return 0;
    }

    int res = pthread_mutex_trylock(&m->real);

    if(res == 0){
        m->owner = self;
        m->num_locks = 1;
        return 0;
    }

    //Si llegamos hasta aquí es que otro hilo lo tiene (res != 0)
    return res;
}
