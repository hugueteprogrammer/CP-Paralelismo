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

// EJERCICIO 5

typedef struct args {
    volatile int *ptr_sumar;
    volatile int *ptr_restar;
    volatile int *ptr_contador;
    pthread_mutex_t *mutex_sumar;
    pthread_mutex_t *mutex_restar;
    pthread_mutex_t *mutex_activos;
} args;

void *COMUN(void *arg) {
    struct args *info = arg;
    struct timespec now, ts;

    clock_gettime(CLOCK_MONOTONIC, &now);
    unsigned int seed = (unsigned int)(now.tv_sec ^ now.tv_nsec ^ (uintptr_t)&now);
    ts.tv_sec = 0;

    // Se libera cada mutex antes de tomar el siguiente para evitar interbloqueos
    // y permitir mayor concurrencia; el monitor puede ver estados transitorios
    // donde a + b != 0, pero el resultado final siempre sera a == 0 y b == 0.
    for (int i = 0; i < ITERACIONES; i++) {
        pthread_mutex_lock(info->mutex_sumar);
        (*info->ptr_sumar)++;
        pthread_mutex_unlock(info->mutex_sumar);

        pthread_mutex_lock(info->mutex_restar);
        (*info->ptr_restar)--;
        pthread_mutex_unlock(info->mutex_restar);

        ts.tv_nsec = rand_r(&seed) % ESPERA;
        nanosleep(&ts, NULL);
    }

    pthread_mutex_lock(info->mutex_activos);
    (*info->ptr_contador)--;
    pthread_mutex_unlock(info->mutex_activos);

    return NULL;
}

void *monitor(void *arg) {
    struct args *info = arg;
    struct timespec ts = { .tv_sec = 0, .tv_nsec = ESPERA };
    int vivos = 1;

    while (vivos > 0) {
        pthread_mutex_lock(info->mutex_sumar);
        pthread_mutex_lock(info->mutex_restar);
        int actual_a = *(info->ptr_sumar);
        int actual_b = *(info->ptr_restar);
        pthread_mutex_unlock(info->mutex_restar);
        pthread_mutex_unlock(info->mutex_sumar);

        pthread_mutex_lock(info->mutex_activos);
        vivos = *(info->ptr_contador);
        pthread_mutex_unlock(info->mutex_activos);

        printf("[Monitor] Activos: %d | a: %d, b: %d | Suma: %d\n",
               vivos, actual_a, actual_b, actual_a + actual_b);
        if (vivos > 0) {
            nanosleep(&ts, NULL);
        }
    }

    return NULL;
}

int main(void) {
    pthread_t th_a[NUM_THREADS_A];
    pthread_t th_b[NUM_THREADS_B];
    pthread_t th_monitor;

    volatile int a = 0;
    volatile int b = 0;
    volatile int contador = NUM_THREADS_A + NUM_THREADS_B;
    int rc, err = 0, launched_a = 0, launched_b = 0;

    pthread_mutex_t mutex_a;
    pthread_mutex_t mutex_b;
    pthread_mutex_t mutex_activos;

    if ((rc = pthread_mutex_init(&mutex_a, NULL)) != 0) {
        fprintf(stderr, "Error en pthread_mutex_init(mutex_a): %s\n", strerror(rc));
        return 1;
    }
    if ((rc = pthread_mutex_init(&mutex_b, NULL)) != 0) {
        fprintf(stderr, "Error en pthread_mutex_init(mutex_b): %s\n", strerror(rc));
        pthread_mutex_destroy(&mutex_a);
        return 1;
    }
    if ((rc = pthread_mutex_init(&mutex_activos, NULL)) != 0) {
        fprintf(stderr, "Error en pthread_mutex_init(mutex_activos): %s\n", strerror(rc));
        pthread_mutex_destroy(&mutex_b);
        pthread_mutex_destroy(&mutex_a);
        return 1;
    }

    struct args stack;
    struct args *heap = malloc(sizeof(*heap));
    if (heap == NULL) {
        perror("malloc");
        pthread_mutex_destroy(&mutex_activos);
        pthread_mutex_destroy(&mutex_b);
        pthread_mutex_destroy(&mutex_a);
        return 1;
    }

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

    rc = pthread_create(&th_monitor, NULL, monitor, heap);
    if (rc != 0) {
        fprintf(stderr, "Error en pthread_create monitor: %s\n", strerror(rc));
        free(heap);
        pthread_mutex_destroy(&mutex_activos);
        pthread_mutex_destroy(&mutex_b);
        pthread_mutex_destroy(&mutex_a);
        return 1;
    }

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

    if (err) {
        int missing = (NUM_THREADS_A - launched_a) + (NUM_THREADS_B - launched_b);
        pthread_mutex_lock(&mutex_activos);
        contador -= missing;
        pthread_mutex_unlock(&mutex_activos);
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

    rc = pthread_join(th_monitor, NULL);
    if (rc != 0) {
        fprintf(stderr, "Error en pthread_join monitor: %s\n", strerror(rc));
        err = 1;
    }

    free(heap);
    pthread_mutex_destroy(&mutex_activos);
    pthread_mutex_destroy(&mutex_b);
    pthread_mutex_destroy(&mutex_a);

    if (!err) {
        printf("a: %d b: %d\n", a, b);
    }
    return err;
}