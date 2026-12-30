#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h> 
#define NUM_THREADS_A 5
#define NUM_THREADS_B 5
#define ITERACIONES 100
#define ESPERA 50000

//EJERCICIO 4

typedef struct args{
    volatile int* ptr_sumar;
    volatile int* ptr_restar;
    volatile int* ptr_contador;
    pthread_mutex_t* mutex;
} args;

void* COMUN(void* arg){
    struct args* info = arg;
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = rand() % ESPERA;
    
    for (int i = 0; i < ITERACIONES; i++) {
        pthread_mutex_lock(info->mutex);
        (*info->ptr_sumar)++;
        (*info->ptr_restar)--;
        pthread_mutex_unlock(info->mutex);
        nanosleep(&ts, NULL);
    }
    pthread_mutex_lock(info->mutex);
    (*info->ptr_contador)--;
    pthread_mutex_unlock(info->mutex);

    return NULL;
}

void* monitor(void* arg){
    struct args* info = (struct args*)arg;
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = ESPERA;
    int vivos = 1;

    while(vivos > 0){
        pthread_mutex_lock(info->mutex);
        int actual_a = *(info->ptr_sumar);
        int actual_b = *(info->ptr_restar);
        vivos = *(info->ptr_contador);
        pthread_mutex_unlock(info->mutex);
        printf("[Monitor] Activos: %d | a: %d, b: %d | Suma: %d\n", vivos, actual_a, actual_b, (actual_a + actual_b));
        nanosleep(&ts, NULL);
    }
    
    return NULL;
}

int main(){
    pthread_t th_a[NUM_THREADS_A];
    pthread_t th_b[NUM_THREADS_B];
    pthread_t th_monitor;

    volatile int a = 0;
    volatile int b = 0;
    volatile int contador = NUM_THREADS_A + NUM_THREADS_B;

    pthread_mutex_t candado;
    pthread_mutex_init(&candado, NULL);

    struct args stack;
    struct args *heap;
    struct args minfo;

    minfo.ptr_sumar = &a;
    minfo.ptr_restar = &b;
    minfo.ptr_contador = &contador;
    minfo.mutex = &candado;
    pthread_create(&th_monitor,NULL,monitor,(void*)&minfo);

    heap = malloc(sizeof(struct args));
    heap->ptr_sumar = &a;
    heap->ptr_restar = &b;
    heap->ptr_contador = &contador;
    heap->mutex = &candado;

    stack.ptr_sumar = &b;
    stack.ptr_restar = &a;
    stack.ptr_contador = &contador;
    stack.mutex = &candado;

    for(int i=0;i<NUM_THREADS_A;i++){
        pthread_create(&th_a[i],NULL,COMUN,(void*)heap);
    }

    for(int i=0;i<NUM_THREADS_B;i++){
        pthread_create(&th_b[i],NULL,COMUN,(void*)&stack);
    }

    for(int i=0;i<NUM_THREADS_A;i++){
        pthread_join(th_a[i],NULL);
    }
    for(int i=0;i<NUM_THREADS_B;i++){
        pthread_join(th_b[i],NULL);
    }
    pthread_join(th_monitor, NULL);

    free(heap);

    pthread_mutex_destroy(&candado);
    printf("a: %d b: %d\n",a,b);
    return 0;
}