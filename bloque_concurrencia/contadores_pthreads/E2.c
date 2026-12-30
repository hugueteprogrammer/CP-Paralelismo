#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NUM_THREADS_A 5
#define NUM_THREADS_B 5
#define ITERACIONES 100
#define ESPERA 50000

// EJERCICIO 2

typedef struct args {
    volatile int *ptr_sumar;
    volatile int *ptr_restar;
} args;

void *COMUN(void *arg) {
    struct args *info = arg;
    struct timespec now, ts;

    clock_gettime(CLOCK_MONOTONIC, &now);
    unsigned int seed = (unsigned int)(now.tv_sec ^ now.tv_nsec ^ (uintptr_t)&now);
    ts.tv_sec = 0;

    for (int i = 0; i < ITERACIONES; i++) {
        (*info->ptr_sumar)++;
        (*info->ptr_restar)--;
        ts.tv_nsec = rand_r(&seed) % ESPERA;
        nanosleep(&ts, NULL);
    }

    return NULL;
}

int main(void) {
    pthread_t th_a[NUM_THREADS_A];
    pthread_t th_b[NUM_THREADS_B];
    volatile int a = 0;
    volatile int b = 0;
    int rc, err = 0, launched_a = 0, launched_b = 0;

    struct args stack;
    struct args *heap = malloc(sizeof(*heap));
    if (heap == NULL) {
        perror("malloc");
        return 1;
    }

    heap->ptr_sumar = &a;
    heap->ptr_restar = &b;

    stack.ptr_sumar = &b;
    stack.ptr_restar = &a;

    for (int i = 0; i < NUM_THREADS_A; i++) {
        rc = pthread_create(&th_a[i], NULL, COMUN, heap);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_create A (%d): %s\n", i, strerror(rc));
            err = 1;
            break;
        }
        launched_a++;
    }

    if (!err) {
        for (int i = 0; i < NUM_THREADS_B; i++) {
            rc = pthread_create(&th_b[i], NULL, COMUN, &stack);
            if (rc != 0) {
                fprintf(stderr, "Error en pthread_create B (%d): %s\n", i, strerror(rc));
                err = 1;
                break;
            }
            launched_b++;
        }
    }

    for (int i = 0; i < launched_a; i++) {
        rc = pthread_join(th_a[i], NULL);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_join A (%d): %s\n", i, strerror(rc));
            err = 1;
        }
    }
    for (int i = 0; i < launched_b; i++) {
        rc = pthread_join(th_b[i], NULL);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_join B (%d): %s\n", i, strerror(rc));
            err = 1;
        }
    }

    free(heap);

    if (!err) {
        printf("a: %d b: %d\n", a, b);
    }
    return err;
}