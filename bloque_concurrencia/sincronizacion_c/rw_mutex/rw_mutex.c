struct rw_mutex_t {
    pthread_mutex_t excl;
    pthread_mutex_t mutex_cnt_lectores;
    int cnt_lectores;
};

#include "rw_mutex.h"

int rw_mutex_init(rw_mutex_t *m){

    pthread_mutex_init(&m->excl,NULL);
    pthread_mutex_init(&m->mutex_cnt_lectores,NULL);
    m->cnt_lectores = 0;

    return 0;
}

//ToDo: No sé si estan bien manejados los unlocks
int rw_mutex_destroy(rw_mutex_t *m) {

    pthread_mutex_lock(&m->mutex_cnt_lectores);
    if(&m->cnt_lectores>0){
        pthread_mutex_unlock(&m->mutex_cnt_lectores);
        return -1;
    }

    pthread_mutex_unlock(&m->mutex_cnt_lectores);
    
    if (pthread_mutex_trylock(&m->excl) != 0) {
        return -1; 
    }
    pthread_mutex_unlock(&m->excl);

    pthread_mutex_destroy(&m->excl);
    pthread_mutex_destroy(&m->mutex_cnt_lectores);

    return 0;
}

int rw_mutex_readlock(rw_mutex_t *m) {

    pthread_mutex_lock(&m->mutex_cnt_lectores);
    m->cnt_lectores++;
    
    if(m->cnt_lectores == 1) 
        pthread_mutex_lock(&m->excl);
    
    pthread_mutex_unlock(&m->mutex_cnt_lectores);

    return 0;
}

int rw_mutex_writelock(rw_mutex_t *m) {

    pthread_mutex_lock(&m->excl);

    return 0;
}

int rw_mutex_readunlock(rw_mutex_t *m) {

    pthread_mutex_lock(&m->mutex_cnt_lectores);
    m->cnt_lectores--;

    if(m->cnt_lectores == 0)
        pthread_mutex_unlock(&m->excl);

    pthread_mutex_unlock(&m->mutex_cnt_lectores);

    return 0;
}

int rw_mutex_writeunlock(rw_mutex_t *m) {

    pthread_mutex_unlock(&m->excl);
    
    return 0;
}
