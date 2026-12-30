#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

#include "rec_mutex.h"

#define SIZE 20
#define N_THR 10
#define N_REP 100000

int array[SIZE];
rec_mutex_t candados[SIZE];

//Función común entre los threads
void *shuffle(){
    int p1;
    int p2;
    int tmp;

    for (int i = 0; i < N_REP; i++){
        p1 = rand() % SIZE;
        p2 = rand() % SIZE;

        //Bloquear y desbloquear en orden sirve para impedir interbloqueos
        if(p1>p2){
            rec_mutex_lock(&candados[p1]);
            rec_mutex_lock(&candados[p2]);
        }
        else{
            rec_mutex_lock(&candados[p2]);
            rec_mutex_lock(&candados[p1]);
        }

        tmp = array[p2];
        array[p2] = array[p1];
        array[p1] = tmp;

        if(p1>p2){
            rec_mutex_unlock(&candados[p2]);
            rec_mutex_unlock(&candados[p1]);
        }
        else{
            rec_mutex_unlock(&candados[p1]);
            rec_mutex_unlock(&candados[p2]);
        }
    }

    return NULL;
}

int main(){
    srand(time(NULL));
    pthread_t threads[N_THR];
    int suma = 0;

    for(int i = 0; i<SIZE; i++){
        array[i] = i;
    }

    printf("Estado inicial:\n");
    for (int i = 0; i<SIZE; i++){
        suma += array[i];
        printf("%d ", array[i]);
    }
    printf("\nSuma inicial = %d\n", suma);

    for(int i = 0; i<SIZE; i++){
        rec_mutex_init(&candados[i]);
    }

    for(int i = 0; i<N_THR; i++){
        pthread_create(&threads[i], NULL, shuffle, NULL);
    }

    for(int i = 0; i<N_THR; i++){
        pthread_join(threads[i],NULL);
    }

    for(int i = 0; i<SIZE; i++){
        rec_mutex_destroy(&candados[i]);
    }

    suma = 0;
    printf("Estado final:\n");
    for (int i = 0; i<SIZE; i++){
        suma += array[i];
        printf("%d ", array[i]);
    }
    printf("\nSuma final = %d\n", suma);

    return 0;
}