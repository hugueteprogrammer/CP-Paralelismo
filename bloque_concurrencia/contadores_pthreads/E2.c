#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h> 
#define NUM_THREADS_A 5
#define NUM_THREADS_B 5
#define ITERACIONES 100
#define ESPERA 50000

//EJERCICIO 2

typedef struct args{
    volatile int* ptr_sumar;
    volatile int* ptr_restar;
} args;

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

    return NULL;
}

int main(){
    pthread_t th_a[NUM_THREADS_A];
    pthread_t th_b[NUM_THREADS_B];
    volatile int a = 0;
    volatile int b = 0;

    struct args stack;
    struct args *heap;

    heap = malloc(sizeof(struct args));
    heap->ptr_sumar = &a;
    heap->ptr_restar = &b;

    stack.ptr_sumar = &b;
    stack.ptr_restar = &a;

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

    free(heap);
    
    printf("a: %d b: %d\n",a,b);
    return 0;
}