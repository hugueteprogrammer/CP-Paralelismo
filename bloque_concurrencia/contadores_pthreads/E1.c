#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NUM_THREADS 5
#define ITERACIONES 100
#define ESPERA 50000

// EJERCICIO 1

typedef struct args {
    volatile int *ptr_a;
    volatile int *ptr_b;
} args;

void *thread1(void *arg) {
    struct args *info = arg;
    struct timespec now, ts;

    clock_gettime(CLOCK_MONOTONIC, &now);
    unsigned int seed = (unsigned int)(now.tv_sec ^ now.tv_nsec ^ (uintptr_t)&now);
    ts.tv_sec = 0;

    for (int i = 0; i < ITERACIONES; i++) {
        (*info->ptr_a)++;
        (*info->ptr_b)--;
        ts.tv_nsec = rand_r(&seed) % ESPERA;
        nanosleep(&ts, NULL);
    }

    return NULL;
}

int main(void) {
    pthread_t threads[NUM_THREADS];
    volatile int a = 0;
    volatile int b = 0;
    int rc, err = 0, launched = 0;

    struct args *heap = malloc(sizeof(*heap));
    if (heap == NULL) {
        perror("malloc");
        return 1;
    }
    heap->ptr_a = &a;
    heap->ptr_b = &b;

    for (int i = 0; i < NUM_THREADS; i++) {
        rc = pthread_create(&threads[i], NULL, thread1, heap);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_create (%d): %s\n", i, strerror(rc));
            err = 1;
            break;
        }
        launched++;
    }

    for (int i = 0; i < launched; i++) {
        rc = pthread_join(threads[i], NULL);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_join (%d): %s\n", i, strerror(rc));
            err = 1;
        }
    }

    free(heap);

    if (!err) {
        printf("a: %d b: %d\n", a, b);
    }
    return err;
}