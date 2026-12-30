#define _POSIX_C_SOURCE 200809L

#include "options.h"
#include "sem.h"
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NUM_SILLAS 30

static sem_t clientes;
static sem_t barberos;
static sem_t mutex_sillas;
static pthread_mutex_t mutex_estado;

static int sillas_libres = NUM_SILLAS;
static bool barberia_abierta = true;

typedef struct {
    int id;
    int cut_time; /* en milisegundos */
} barbero_arg_t;

static void esperar_ms(int ms) {
    if (ms <= 0) {
        return;
    }
    struct timespec ts = {
        .tv_sec = ms / 1000,
        .tv_nsec = (long)(ms % 1000) * 1000000L
    };
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {
        /* Reintentar si fue interrumpido por una senal */
    }
}

static void *barbero_threads(void *arg) {
    barbero_arg_t *barbero_args = arg;
    int id_barbero = barbero_args->id;
    int cut_time = barbero_args->cut_time;

    while (1) {
        sem_p(&clientes);

        pthread_mutex_lock(&mutex_estado);
        bool abierta = barberia_abierta;
        pthread_mutex_unlock(&mutex_estado);

        if (!abierta) {
            break;
        }

        sem_p(&mutex_sillas);
        sillas_libres++;
        sem_v(&mutex_sillas);

        sem_v(&barberos);

        printf("Barbero %d atendiendo a un cliente\n", id_barbero);
        esperar_ms(cut_time);
    }
    return NULL;
}

static void *cliente_threads(void *arg) {
    int id_cliente = *(int *)arg;

    sem_p(&mutex_sillas);
    if (sillas_libres > 0) {
        sillas_libres--;
        printf("Cliente %d entrando a la barbería\n", id_cliente);

        sem_v(&clientes);
        sem_v(&mutex_sillas);

        sem_p(&barberos);
        printf("Cliente %d siendo atendido\n", id_cliente);
    } else {
        sem_v(&mutex_sillas);
        printf("Cliente %d se va, la barbería está llena\n", id_cliente);
    }
    return NULL;
}

int main(int argc, char **argv) {
    struct options opt = {
        .barbers = 5,
        .customers = 1000,
        .cut_time = 3000
    };

    read_options(argc, argv, &opt);

    if (sem_init(&clientes, 0) != 0) {
        fprintf(stderr, "Error inicializando semaforo clientes\n");
        return 1;
    }
    if (sem_init(&barberos, 0) != 0) {
        fprintf(stderr, "Error inicializando semaforo barberos\n");
        sem_destroy(&clientes);
        return 1;
    }
    if (sem_init(&mutex_sillas, 1) != 0) {
        fprintf(stderr, "Error inicializando semaforo mutex_sillas\n");
        sem_destroy(&barberos);
        sem_destroy(&clientes);
        return 1;
    }
    if (pthread_mutex_init(&mutex_estado, NULL) != 0) {
        fprintf(stderr, "Error inicializando mutex_estado\n");
        sem_destroy(&mutex_sillas);
        sem_destroy(&barberos);
        sem_destroy(&clientes);
        return 1;
    }

    pthread_t *barbero_threads_ids = malloc((size_t)opt.barbers * sizeof(pthread_t));
    pthread_t *cliente_threads_ids = malloc((size_t)opt.customers * sizeof(pthread_t));
    barbero_arg_t *barbero_args = malloc((size_t)opt.barbers * sizeof(barbero_arg_t));
    int *cliente_ids = malloc((size_t)opt.customers * sizeof(int));

    if (!barbero_threads_ids || !cliente_threads_ids || !barbero_args || !cliente_ids) {
        perror("malloc");
        free(barbero_threads_ids);
        free(cliente_threads_ids);
        free(barbero_args);
        free(cliente_ids);
        pthread_mutex_destroy(&mutex_estado);
        sem_destroy(&mutex_sillas);
        sem_destroy(&barberos);
        sem_destroy(&clientes);
        return 1;
    }

    int err = 0;
    int launched_barbers = 0;
    int launched_customers = 0;

    for (int i = 0; i < opt.barbers; i++) {
        barbero_args[i].id = i + 1;
        barbero_args[i].cut_time = opt.cut_time;
        int rc = pthread_create(&barbero_threads_ids[i], NULL, barbero_threads, &barbero_args[i]);
        if (rc != 0) {
            fprintf(stderr, "Error en pthread_create barbero (%d): %s\n", i + 1, strerror(rc));
            err = 1;
            break;
        }
        launched_barbers++;
    }

    /* Solo lanzar clientes si hay al menos un barbero activo para evitar bloqueo. */
    if (launched_barbers > 0) {
        for (int i = 0; i < opt.customers; i++) {
            cliente_ids[i] = i + 1;
            int rc = pthread_create(&cliente_threads_ids[i], NULL, cliente_threads, &cliente_ids[i]);
            if (rc != 0) {
                fprintf(stderr, "Error en pthread_create cliente (%d): %s\n", i + 1, strerror(rc));
                err = 1;
                break;
            }
            launched_customers++;
        }
    }

    for (int i = 0; i < launched_customers; i++) {
        pthread_join(cliente_threads_ids[i], NULL);
    }

    printf("--- Todos los clientes han sido procesados. Cerrando la barbería... ---\n");

    pthread_mutex_lock(&mutex_estado);
    barberia_abierta = false;
    pthread_mutex_unlock(&mutex_estado);

    for (int i = 0; i < launched_barbers; i++) {
        sem_v(&clientes);
    }
    for (int i = 0; i < launched_barbers; i++) {
        pthread_join(barbero_threads_ids[i], NULL);
    }

    free(barbero_threads_ids);
    free(cliente_threads_ids);
    free(barbero_args);
    free(cliente_ids);

    sem_destroy(&clientes);
    sem_destroy(&barberos);
    sem_destroy(&mutex_sillas);
    pthread_mutex_destroy(&mutex_estado);

    return err;
}