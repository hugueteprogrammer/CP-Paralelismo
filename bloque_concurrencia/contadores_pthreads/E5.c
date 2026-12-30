#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h> 
#define NUM_THREADS_A 5
#define NUM_THREADS_B 5
#define ITERACIONES 100
#define ESPERA 50000

//EJERCICIO 5

typedef struct args {
    volatile int* ptr_sumar;
    volatile int* ptr_restar;
    volatile int* ptr_contador;
    pthread_mutex_t* mutex_sumar;
    pthread_mutex_t* mutex_restar;
    pthread_mutex_t* mutex_activos;
} args;

void* COMUN(void* arg){
    struct args* info = arg;

    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = rand() % ESPERA;
    
    for (int i = 0; i < ITERACIONES; i++) {
        pthread_mutex_lock(info->mutex_sumar);
        (*info->ptr_sumar)++;
        pthread_mutex_unlock(info->mutex_sumar);

        pthread_mutex_lock(info->mutex_restar);
        (*info->ptr_restar)--;
        pthread_mutex_unlock(info->mutex_restar);

        nanosleep(&ts, NULL);
    }
    pthread_mutex_lock(info->mutex_activos);
    (*info->ptr_contador)--;
    pthread_mutex_unlock(info->mutex_activos);

    return NULL;
}

void* monitor(void* arg){
    struct args* info = (struct args*)arg;
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = ESPERA;
    int vivos = 1;

    while(vivos > 0){
        pthread_mutex_lock(info->mutex_sumar);
        pthread_mutex_lock(info->mutex_restar);
        int actual_a = *(info->ptr_sumar);
        int actual_b = *(info->ptr_restar);
        pthread_mutex_unlock(info->mutex_restar);
        pthread_mutex_unlock(info->mutex_sumar);    
        
        pthread_mutex_lock(info->mutex_activos);
        vivos = *(info->ptr_contador);
        pthread_mutex_unlock(info->mutex_activos);        
        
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

    pthread_mutex_t mutex_a;
    pthread_mutex_t mutex_b;
    pthread_mutex_t mutex_activos;

    pthread_mutex_init(&mutex_a, NULL);
    pthread_mutex_init(&mutex_b, NULL);
    pthread_mutex_init(&mutex_activos, NULL);

    struct args stack;
    struct args *heap;

    heap = malloc(sizeof(struct args));
    heap->ptr_sumar = &a;
    heap->ptr_restar = &b;
    heap->ptr_contador = &contador;
    heap->mutex_sumar = &mutex_a;
    heap->mutex_restar = &mutex_b;
    heap->mutex_activos = &mutex_activos;

    stack.ptr_sumar = &b;
    stack.ptr_restar = &a;
    stack.ptr_contador = &contador;
    stack.mutex_sumar = &mutex_b;
    stack.mutex_restar = &mutex_a;   
    stack.mutex_activos = &mutex_activos;   

    pthread_create(&th_monitor,NULL,monitor,(void*)heap);

    for(int i=0;i<NUM_THREADS_A;i++){
        pthread_create(&th_a[i],NULL,COMUN,heap);
    }
    for(int i=0;i<NUM_THREADS_B;i++){
        pthread_create(&th_b[i],NULL,COMUN,&stack);
    }

    for(int i=0;i<NUM_THREADS_A;i++){
        pthread_join(th_a[i],NULL);
    }
    for(int i=0;i<NUM_THREADS_B;i++){
        pthread_join(th_b[i],NULL);
    }
    pthread_join(th_monitor, NULL);

    free(heap);
    
    pthread_mutex_destroy(&mutex_a);
    pthread_mutex_destroy(&mutex_b);
    pthread_mutex_destroy(&mutex_activos);
    
    printf("a: %d b: %d\n",a,b);
    return 0;
}