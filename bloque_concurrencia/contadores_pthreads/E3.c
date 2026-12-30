#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h> 
#define NUM_THREADS_A 5
#define NUM_THREADS_B 5
#define ITERACIONES 100
#define ESPERA 50000

//EJERCICIO 3

typedef struct args{
    volatile int* ptr_sumar;
    volatile int* ptr_restar;
    volatile int* ptr_contador;
} args;

typedef struct {
    volatile int* ptr_a;
    volatile int* ptr_b;
    volatile int* ptr_contador;
} monitor_info;

void* COMUN(void* arg){
    struct args* info = arg;

    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = rand() % ESPERA;
    
    for (int i = 0; i < ITERACIONES; i++) {
        (*info->ptr_sumar)++;
        (*info->ptr_restar)--;
        nanosleep(&ts, NULL);
    }

    (*info->ptr_contador)--;

    return NULL;
}

void* monitor(void* arg){
    monitor_info* info = (monitor_info*)arg;
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = ESPERA;


    while((*info->ptr_contador) > 0){
        printf("[Monitor] Activos: %d | a: %d, b: %d\n", *(info->ptr_contador), *(info->ptr_a), *(info->ptr_b));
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

    struct args stack;
    struct args *heap;
    monitor_info minfo;

    minfo.ptr_a = &a;
    minfo.ptr_b = &b;
    minfo.ptr_contador = &contador;
    pthread_create(&th_monitor,NULL,monitor,(void*)&minfo);

    heap = malloc(NUM_THREADS_A * sizeof(struct args));
    heap->ptr_sumar = &a;
    heap->ptr_restar = &b;
    heap->ptr_contador = &contador;

    stack.ptr_sumar = &b;
    stack.ptr_restar = &a;
    stack.ptr_contador = &contador;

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

    printf("a: %d b: %d\n",a,b);
    return 0;
}