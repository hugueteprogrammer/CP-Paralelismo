#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rec_mutex.h"

#define SIZE 20
#define N_THR 10
#define N_REP 100000

static int array[SIZE];
static rec_mutex_t candados[SIZE];

typedef struct {
    rec_mutex_t *m;
    int ok;
} api_test_ctx;

static void *hilo_no_dueno(void *arg) {
    api_test_ctx *ctx = arg;

    if (rec_mutex_trylock(ctx->m) != -1) {
        fprintf(stderr, "[ERROR] trylock entro en mutex ocupado por otro hilo.\n");
        ctx->ok = 0;
        rec_mutex_unlock(ctx->m);
    }
    if (rec_mutex_unlock(ctx->m) != -1) {
        fprintf(stderr, "[ERROR] unlock permitido a un hilo no dueno.\n");
        ctx->ok = 0;
    }
    return NULL;
}

static int test_api(void) {
    rec_mutex_t m;
    int ok = 1;

    if (rec_mutex_init(&m) != 0) {
        fprintf(stderr, "[ERROR] rec_mutex_init fallo.\n");
        return 0;
    }

    if (rec_mutex_unlock(&m) != -1) {
        fprintf(stderr, "[ERROR] unlock en mutex libre no devolvio -1.\n");
        ok = 0;
    }

    for (int i = 0; i < 5; i++) {
        if (rec_mutex_lock(&m) != 0) {
            fprintf(stderr, "[ERROR] lock recursivo (%d) fallo.\n", i);
            ok = 0;
        }
    }
    if (rec_mutex_trylock(&m) != 0) {
        fprintf(stderr, "[ERROR] trylock recursivo por el dueno fallo.\n");
        ok = 0;
    }
    if (rec_mutex_destroy(&m) != -1) {
        fprintf(stderr, "[ERROR] destroy permitido con mutex bloqueado.\n");
        ok = 0;
    }

    api_test_ctx ctx = { .m = &m, .ok = 1 };
    pthread_t t;
    if (pthread_create(&t, NULL, hilo_no_dueno, &ctx) != 0) {
        fprintf(stderr, "[ERROR] pthread_create en test_api fallo.\n");
        ok = 0;
    } else {
        pthread_join(t, NULL);
        if (!ctx.ok) {
            ok = 0;
        }
    }

    for (int i = 0; i < 6; i++) {
        if (rec_mutex_unlock(&m) != 0) {
            fprintf(stderr, "[ERROR] unlock recursivo (%d) fallo.\n", i);
            ok = 0;
        }
    }
    if (rec_mutex_unlock(&m) != -1) {
        fprintf(stderr, "[ERROR] unlock extra no devolvio -1.\n");
        ok = 0;
    }

    if (rec_mutex_trylock(&m) != 0 || rec_mutex_unlock(&m) != 0) {
        fprintf(stderr, "[ERROR] ciclo trylock/unlock en mutex libre fallo.\n");
        ok = 0;
    }

    if (rec_mutex_destroy(&m) != 0) {
        fprintf(stderr, "[ERROR] rec_mutex_destroy fallo.\n");
        ok = 0;
    }

    return ok;
}

static void *shuffle(void *arg) {
    (void)arg;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    unsigned int seed = (unsigned int)(now.tv_sec ^ now.tv_nsec ^ (uintptr_t)&now);

    for (int i = 0; i < N_REP; i++) {
        int p1 = rand_r(&seed) % SIZE;
        int p2 = rand_r(&seed) % SIZE;

        /* Bloquear siempre en orden descendente evita interbloqueos;
           si p1 == p2 se ejercita el bloqueo recursivo. */
        if (p1 > p2) {
            rec_mutex_lock(&candados[p1]);
            rec_mutex_lock(&candados[p2]);
        } else {
            rec_mutex_lock(&candados[p2]);
            rec_mutex_lock(&candados[p1]);
        }

        int tmp = array[p2];
        array[p2] = array[p1];
        array[p1] = tmp;

        if (p1 > p2) {
            rec_mutex_unlock(&candados[p2]);
            rec_mutex_unlock(&candados[p1]);
        } else {
            rec_mutex_unlock(&candados[p1]);
            rec_mutex_unlock(&candados[p2]);
        }
    }

    return NULL;
}

int main(void) {
    if (!test_api()) {
        fprintf(stderr, "Fallaron las pruebas de API.\n");
        return 1;
    }
    printf("Pruebas de API superadas.\n");

    pthread_t threads[N_THR];
    int suma = 0;
    int err = 0;
    int init_count = 0;
    int launched = 0;

    printf("Estado inicial:\n");
    for (int i = 0; i < SIZE; i++) {
        array[i] = i;
        suma += array[i];
        printf("%d ", array[i]);
    }
    printf("\nSuma inicial = %d\n", suma);

    for (int i = 0; i < SIZE; i++) {
        if (rec_mutex_init(&candados[i]) != 0) {
            fprintf(stderr, "Error inicializando candados[%d]\n", i);
            err = 1;
            break;
        }
        init_count++;
    }

    if (!err) {
        for (int i = 0; i < N_THR; i++) {
            int rc = pthread_create(&threads[i], NULL, shuffle, NULL);
            if (rc != 0) {
                fprintf(stderr, "Error en pthread_create (%d): %s\n", i, strerror(rc));
                err = 1;
                break;
            }
            launched++;
        }
    }

    for (int i = 0; i < launched; i++) {
        pthread_join(threads[i], NULL);
    }

    for (int i = 0; i < init_count; i++) {
        if (rec_mutex_destroy(&candados[i]) != 0) {
            fprintf(stderr, "Error destruyendo candados[%d]\n", i);
            err = 1;
        }
    }

    if (err) {
        return 1;
    }

    int vistos[SIZE] = {0};
    int suma_final = 0;
    int permutacion_ok = 1;

    printf("Estado final:\n");
    for (int i = 0; i < SIZE; i++) {
        printf("%d ", array[i]);
        suma_final += array[i];
        if (array[i] < 0 || array[i] >= SIZE || vistos[array[i]]) {
            permutacion_ok = 0;
        } else {
            vistos[array[i]] = 1;
        }
    }
    printf("\nSuma final = %d\n", suma_final);

    if (suma_final != suma || !permutacion_ok) {
        fprintf(stderr, "[ERROR] El array final no conserva la permutacion original.\n");
        return 1;
    }

    printf("Permutacion y suma verificadas con exito.\n");
    return 0;
}