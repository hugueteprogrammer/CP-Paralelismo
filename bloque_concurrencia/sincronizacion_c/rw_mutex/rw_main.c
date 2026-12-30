#define _POSIX_C_SOURCE 200809L

#include "rw_mutex.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#define N_READERS 6
#define N_WRITERS 4
#define N_ITER    25

static rw_mutex_t rwm;
static int valor = 0;

static pthread_mutex_t stats_mtx = PTHREAD_MUTEX_INITIALIZER;
static int activos_lectores = 0;
static int activo_escritor = 0;
static int max_lectores = 0;
static int error_prueba = 0;

static int test_api(void) {
    rw_mutex_t m;
    int ok = 1;

    if (rw_mutex_init(&m) != 0) {
        fprintf(stderr, "[ERROR] rw_mutex_init fallo.\n");
        return 0;
    }
    if (rw_mutex_readunlock(&m) != -1 || rw_mutex_writeunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] unlock en mutex libre no devolvio -1.\n");
        ok = 0;
    }

    if (rw_mutex_readlock(&m) != 0 || rw_mutex_readlock(&m) != 0) {
        fprintf(stderr, "[ERROR] readlock simultaneo en el mismo hilo fallo.\n");
        ok = 0;
    }
    if (rw_mutex_destroy(&m) != -1) {
        fprintf(stderr, "[ERROR] destroy permitido con lectores activos.\n");
        ok = 0;
    }
    if (rw_mutex_readunlock(&m) != 0 || rw_mutex_readunlock(&m) != 0) {
        fprintf(stderr, "[ERROR] readunlock fallo.\n");
        ok = 0;
    }
    if (rw_mutex_readunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] readunlock extra no devolvio -1.\n");
        ok = 0;
    }

    if (rw_mutex_writelock(&m) != 0) {
        fprintf(stderr, "[ERROR] writelock fallo.\n");
        ok = 0;
    }
    if (rw_mutex_readunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] readunlock permitido durante escritura.\n");
        ok = 0;
    }
    if (rw_mutex_destroy(&m) != -1) {
        fprintf(stderr, "[ERROR] destroy permitido con escritor activo.\n");
        ok = 0;
    }
    if (rw_mutex_writeunlock(&m) != 0 || rw_mutex_writeunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] writeunlock no respeto el estado.\n");
        ok = 0;
    }

    if (rw_mutex_destroy(&m) != 0) {
        fprintf(stderr, "[ERROR] rw_mutex_destroy fallo.\n");
        ok = 0;
    }
    return ok;
}

static void *lector(void *arg) {
    (void)arg;
    struct timespec inside = { .tv_sec = 0, .tv_nsec = 1000000L };
    struct timespec outside = { .tv_sec = 0, .tv_nsec = 500000L };

    for (int i = 0; i < N_ITER; i++) {
        rw_mutex_readlock(&rwm);

        pthread_mutex_lock(&stats_mtx);
        if (activo_escritor) {
            fprintf(stderr, "[ERROR] Lector entro con un escritor activo.\n");
            error_prueba = 1;
        }
        activos_lectores++;
        if (activos_lectores > max_lectores) {
            max_lectores = activos_lectores;
        }
        pthread_mutex_unlock(&stats_mtx);

        int local = valor;
        nanosleep(&inside, NULL);
        if (valor != local) {
            fprintf(stderr, "[ERROR] El valor cambio durante una lectura.\n");
            pthread_mutex_lock(&stats_mtx);
            error_prueba = 1;
            pthread_mutex_unlock(&stats_mtx);
        }

        pthread_mutex_lock(&stats_mtx);
        if (activo_escritor) {
            fprintf(stderr, "[ERROR] Escritor entro durante una lectura.\n");
            error_prueba = 1;
        }
        activos_lectores--;
        pthread_mutex_unlock(&stats_mtx);

        rw_mutex_readunlock(&rwm);
        nanosleep(&outside, NULL);
    }
    return NULL;
}

static void *escritor(void *arg) {
    (void)arg;
    struct timespec inside = { .tv_sec = 0, .tv_nsec = 1000000L };
    struct timespec outside = { .tv_sec = 0, .tv_nsec = 500000L };

    for (int i = 0; i < N_ITER; i++) {
        rw_mutex_writelock(&rwm);

        pthread_mutex_lock(&stats_mtx);
        if (activo_escritor || activos_lectores > 0) {
            fprintf(stderr, "[ERROR] Escritor sin acceso exclusivo.\n");
            error_prueba = 1;
        }
        activo_escritor = 1;
        pthread_mutex_unlock(&stats_mtx);

        int esperado = valor + 1;
        valor = esperado;
        nanosleep(&inside, NULL);
        if (valor != esperado) {
            fprintf(stderr, "[ERROR] El valor cambio durante una escritura.\n");
            pthread_mutex_lock(&stats_mtx);
            error_prueba = 1;
            pthread_mutex_unlock(&stats_mtx);
        }

        pthread_mutex_lock(&stats_mtx);
        if (activos_lectores > 0) {
            fprintf(stderr, "[ERROR] Lector activo durante escritura.\n");
            error_prueba = 1;
        }
        activo_escritor = 0;
        pthread_mutex_unlock(&stats_mtx);

        rw_mutex_writeunlock(&rwm);
        nanosleep(&outside, NULL);
    }
    return NULL;
}

int main(void) {
    if (!test_api()) {
        fprintf(stderr, "Fallaron las pruebas de API.\n");
        return 1;
    }
    printf("Pruebas de API superadas.\n");

    if (rw_mutex_init(&rwm) != 0) {
        fprintf(stderr, "Error en rw_mutex_init.\n");
        return 1;
    }

    pthread_t th_r[N_READERS];
    pthread_t th_w[N_WRITERS];
    int launched_r = 0, launched_w = 0, err = 0;

    for (int i = 0; i < N_READERS; i++) {
        int rc = pthread_create(&th_r[i], NULL, lector, NULL);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_create lector (%d): %s\n", i, strerror(rc));
            err = 1;
            break;
        }
        launched_r++;
    }
    if (!err) {
        for (int i = 0; i < N_WRITERS; i++) {
            int rc = pthread_create(&th_w[i], NULL, escritor, NULL);
            if (rc != 0) {
                fprintf(stderr, "Error en pthread_create escritor (%d): %s\n", i, strerror(rc));
                err = 1;
                break;
            }
            launched_w++;
        }
    }

    for (int i = 0; i < launched_r; i++) {
        pthread_join(th_r[i], NULL);
    }
    for (int i = 0; i < launched_w; i++) {
        pthread_join(th_w[i], NULL);
    }

    if (rw_mutex_destroy(&rwm) != 0) {
        fprintf(stderr, "[ERROR] rw_mutex_destroy fallo al final.\n");
        err = 1;
    }

    int esperado = N_WRITERS * N_ITER;
    if (err || error_prueba || valor != esperado) {
        fprintf(stderr, "[ERROR] Resultado inesperado: valor=%d (esperado=%d)\n",
                valor, esperado);
        return 1;
    }

    printf("Prueba completada: valor=%d, max_lectores_simultaneos=%d\n",
           valor, max_lectores);
    return 0;
}