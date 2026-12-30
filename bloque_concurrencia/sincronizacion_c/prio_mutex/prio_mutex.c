#include "prio_mutex.h"

struct prio_mutex_t {
    //PROTEGE EL ACCESO A LAS VARIABLES INTERNAS.
    pthread_mutex_t internal_mutex; 
    //ESTADO
    bool is_locked;
    //NUMERO DE PRIORIDADES QUE TENDRA EL MUTEX.
    int number_of_locks;
    //ARRAY QUE GUARDA CUANTOS HILOS ESTAN ESPERANDO POR CADA PRIORIDAD.
    int *waiting_threads;
    //ARRAY DINAMECA DE CONDICIONES PARA CADA PRIORIDAD.
    pthread_cond_t *cond;
};

//EL MUTEX SE INICIALIZA DESBLOQUEADO, CON EL NUMERO DE PRIORIDADES QUE SE LE INDIQUE, 
//Y SE RESERVA MEMORIA PARA LOS ARRAYS DE ESPERA Y CONDICIONES.
int prio_mutex_init(prio_mutex_t *m, int num_prios) {
    m->is_locked = false;
    m->number_of_locks = num_prios;
   
    //INICIALIZAMOS EL MUTEX INTERNO
    pthread_mutex_init(&m->internal_mutex, NULL);

    //RESERVAMOS MEMORIA PARA LOS ARRAYS DE ESPERA Y CONDICIONES
    m->waiting_threads = (int *)malloc(num_prios * sizeof(int));
    m->cond = (pthread_cond_t *)malloc(num_prios * sizeof(pthread_cond_t));

    for (int i = 0; i < num_prios; i++) {
        m->waiting_threads[i] = 0;
        pthread_cond_init(&m->cond[i], NULL);
    }

    return 0;
}

//SIRVE PARA LIMPIAR LA MEMORIA CUANDO EL MUTEX YA NO SE NECESITA.
int prio_mutex_destroy(prio_mutex_t *m) {
    pthread_mutex_destroy(&m->internal_mutex);

    for (int i = 0; i < m->number_of_locks; i++) {
        pthread_cond_destroy(&m->cond[i]);
    }

    free(m->waiting_threads);
    free(m->cond);

    return 0;
}

//ESTA FUNCION VERIFICA SI HAY HILOS ESPERANDO CON PRIORIDAD MAYOR A LA QUE SE LE PASA COMO PARAMETRO.
bool prioridad_mayor(prio_mutex_t *m, int prio) {
    for (int i = 0; i < prio; i++) {
        if (m->waiting_threads[i] > 0) {
            return true;
        }
    }
    
    return false;
}

//ESTA FUNCION BLOQUEA EL MUTEX PARA EL HILO QUE LA LLAMA, SI EL MUTEX YA ESTA BLOQUEADO, 
//EL HILO SE PONE A ESPERAR EN LA CONDICION CORRESPONDIENTE A SU PRIORIDAD HASTA QUE PUEDA ADQUIRIR EL MUTEX.
int prio_mutex_lock(prio_mutex_t *m, int prio) {
    pthread_mutex_lock(&m->internal_mutex);

    m->waiting_threads[prio]++;
    //si el mutex está libre o si no hay ningún otro thread intentando hacer un bloqueo con mayor prioridad SE BLOQUEA
    while (m->is_locked || prioridad_mayor(m, prio)) {
        pthread_cond_wait(&m->cond[prio], &m->internal_mutex);
    }
    m->waiting_threads[prio]--;

    m->is_locked = true;

    pthread_mutex_unlock(&m->internal_mutex);

    return 0;
};

//CUANDO UN HILO TERMINA SU TRABAJO, SUELTA EL MUTEX Y DEPIERTA A LOS QUE ESPERAN, DÁNDOLE PREFERENCIA A LOS MÁS BAJOS.
int prio_mutex_unlock(prio_mutex_t *m) {
    pthread_mutex_lock(&m->internal_mutex);
    m->is_locked = false;

    //SE DESPIERTA AL PRIMER HILO QUE ESTÉ ESPERANDO, DÁNDOLE PREFERENCIA A LOS MÁS BAJOS.
    for (int i = 0; i < m->number_of_locks; i++) {
        if (m->waiting_threads[i] > 0) {
            pthread_cond_signal(&m->cond[i]); //DESPERTAR
            break; //SOLO A LA PRIORIDAD MAS ALTA
        }
    }
    pthread_mutex_unlock(&m->internal_mutex);

    return 0;
};

//ESTA FUNCION INTENTA BLOQUEAR EL MUTEX, PERO SI YA ESTA BLOQUEADO O HAY HILOS ESPERANDO CON PRIORIDAD MAYOR, DEVUELVE -1 INMEDIATAMENTE.
int prio_mutex_trylock(prio_mutex_t *m) {
    pthread_mutex_lock(&m->internal_mutex);
    if (m->is_locked || prioridad_mayor(m, m->number_of_locks - 1)) {
        pthread_mutex_unlock(&m->internal_mutex);
        return -1;
    }
    m->is_locked = true;
    pthread_mutex_unlock(&m->internal_mutex);

    return 0;
};