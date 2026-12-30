#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h> 
#define NUM_THREADS 5
#define ITERACIONES 100
#define ESPERA 50000

//EJERCICIO 1

typedef struct args{
    volatile int* ptr_a;
    volatile int* ptr_b;
} args;

void* thread1(void* arg){
    struct args* info = arg;

    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = rand() % ESPERA;
    
    for (int i = 0; i < ITERACIONES; i++) {
        (*info->ptr_a)++;
        (*info->ptr_b)--;
        nanosleep(&ts, NULL);
    }

    return NULL;
}

int main(){
    pthread_t threads[NUM_THREADS];
    volatile int a = 0;
    volatile int b = 0;

    struct args* args = malloc(sizeof(struct args));
    args->ptr_a = &a;
    args->ptr_b = &b;

    for(int i=0;i<NUM_THREADS;i++){
        pthread_create(&threads[i],NULL,thread1,(void*)args);
    }

    for(int i=0;i<NUM_THREADS;i++){
        pthread_join(threads[i],NULL);
    }

    printf("a: %d b: %d\n",a,b);

    free(args);

    return 0;
}