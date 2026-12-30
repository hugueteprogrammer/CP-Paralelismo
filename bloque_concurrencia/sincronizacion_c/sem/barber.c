#include "sem.h"
#include "options.h"

sem_t clientes;
sem_t barberos;
sem_t mutex_sillas; // Mutex para proteger el acceso a la variable sillas_libres
pthread_mutex_t mutex_estado; // Mutex para proteger el acceso a la variable barberia_abierta

int sillas_libres = 30; // Número de sillas libres en la sala de espera
bool barberia_abierta = true; // Variable para controlar el estado de la barbería

typedef struct {
    int id;
    int cut_time;
} barbero_arg_t;

void* barbero_threads(void *arg) {
    barbero_arg_t *barbero_args = (barbero_arg_t *)arg;
    int id_barbero = barbero_args->id;
    int cut_time = barbero_args->cut_time;

    while (1) {
        // Esperar a que haya un cliente
        sem_p(&clientes);
        pthread_mutex_lock(&mutex_estado);
        bool abierta = barberia_abierta;
        pthread_mutex_unlock(&mutex_estado);

        if (!abierta) {
            break; // Si nos han despertado para cerrar, salimos del bucle
        }

        sem_p(&mutex_sillas); // Proteger el acceso a sillas_libres
        sillas_libres++; // Liberar una silla en la sala de espera
        sem_v(&mutex_sillas); // Señalar que el cliente está siendo atendido
        sem_v(&barberos); // Señalar que el barbero está disponible

        // Atender al cliente
        printf("Barbero %d atendiendo a un cliente\n", id_barbero);
        usleep(cut_time * 1000); // Simular el tiempo que tarda en cortar el cabello
    }
    return NULL;
}

void* cliente_threads(void *arg) {
    int id_cliente = *((int *)arg);

    sem_p(&mutex_sillas); // Esperar a que el cliente esté listo para ser atendido

    // Intentar entrar a la barbería
    if (sillas_libres > 0) {
        // Entrar a la barbería
        sillas_libres--; // Ocupa una silla en la sala de espera
        printf("Cliente %d entrando a la barbería\n", id_cliente);
        
        sem_v(&clientes); // Señalar que hay un cliente esperando
        sem_v(&mutex_sillas); // Señalar que el cliente está listo para ser atendido
        
        sem_p(&barberos); // Esperar a que el barbero esté disponible
        
        printf("Cliente %d siendo atendido\n", id_cliente);
    } else {
        sem_v(&mutex_sillas); // Si no hay sillas libres, el cliente no espera y se va
        printf("Cliente %d se va, la barbería está llena\n", id_cliente);
    }
    return NULL;
}

int main (int argc, char **argv){
    struct options opt;

    // Default values for the options
    opt.barbers = 5;
    opt.customers = 1000;
    opt.cut_time  = 3000;

    read_options(argc, argv, &opt);

    sem_init(&clientes, 0);
    sem_init(&barberos, 0); 
    sem_init(&mutex_sillas, 1);
    pthread_mutex_init(&mutex_estado, NULL);

    pthread_t *barbero_threads_ids = malloc(opt.barbers * sizeof(pthread_t));
    pthread_t *cliente_threads_ids = malloc(opt.customers * sizeof(pthread_t));
    barbero_arg_t *barbero_args = malloc(opt.barbers * sizeof(barbero_arg_t));
    int *cliente_ids = malloc(opt.customers * sizeof(int));
    
    for (int i = 0; i < opt.barbers; i++) {
        barbero_args[i].id = i + 1;
        barbero_args[i].cut_time = opt.cut_time;
        pthread_create(&barbero_threads_ids[i], NULL, (void *)barbero_threads, &barbero_args[i]);
    }

    for (int i = 0; i < opt.customers; i++) {
        cliente_ids[i] = i + 1;
        pthread_create(&cliente_threads_ids[i], NULL, (void *)cliente_threads, &cliente_ids[i]);
    }

    for (int i = 0; i < opt.customers; i++) {
        pthread_join(cliente_threads_ids[i], NULL);
    }

    printf("--- Todos los clientes han sido procesados. Cerrando la barbería... ---\n");

    pthread_mutex_lock(&mutex_estado);
    barberia_abierta = false;
    pthread_mutex_unlock(&mutex_estado);

    //Despertar a los barberos para que terminen su trabajo y cierren la barbería
    for (int i = 0; i < opt.barbers; i++) {
        sem_v(&clientes);
    }

    //Esperamos a que los barberos recojan y terminen su hilo
    for (int i = 0; i < opt.barbers; i++) {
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

    return 0;
}