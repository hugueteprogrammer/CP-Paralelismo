#include "prio_mutex.h"

struct prio_mutex_t {
    //PROTEGE EL ACCESO A LAS VARIABLES INTERNAS
    pthread_mutex_t internal_mutex; 
    //ESTADO
    bool is_locked;
    //NUMERO DE PRIORIDADES QUE TENDRA EL MUTEX
    int number_of_locks;
    //ARRAY QUE GUARDA CUANTOS HILOS ESTAN ESPERANDO POR CADA PRIORIDAD
    int *waiting_threads;
    //ARRAY DINAMECA DE CONDICIONES PARA CADA PRIORIDAD
    pthread_cond_t *cond;
};

//VARIABLE GLOBAL PARA QUE TODOS LOS HILOS LA VEAN FACILMENTE EN LA PRUEBA
prio_mutex_t mi_mutex;

//FUNCION QUE EJECUTARAN LOS HILOS TRABAJADORES
void* hilo_trabajador(void* arg) {
    int mi_prioridad = *(int*)arg;
    
    printf("[-] Hilo con prioridad %d: Intentando bloquear...\n", mi_prioridad);
    
    prio_mutex_lock(&mi_mutex, mi_prioridad);
    
    printf("[+] Hilo con prioridad %d: ENTRÓ en la sección crítica.\n", mi_prioridad);
    sleep(1); //SIMULA TRABAJO
    printf("[<] Hilo con prioridad %d: SALIENDO y liberando mutex.\n", mi_prioridad);
    
    prio_mutex_unlock(&mi_mutex);
    
    return NULL;
}

//HILO ESPECIAL QUE BLOQUEA EL MUTEX AL PRINCIPIO Y SE QUEDA DURMIENDO, SIMULANDO UN PROBLEMA O UNA TAREA LARGA
void* hilo_bloqueador(void *arg) {
    printf("[!] Bloqueador: Tomando el mutex y durmiendo 3 segundos...\n");
    prio_mutex_lock(&mi_mutex, 0); 
    
    sleep(3); //MIENTRAS DUERME, LOS DEMÁS HILOS SE QUEDAN ESPERANDO
    
    printf("[!] Bloqueador: Despierto. Liberando el mutex de golpe.\n");
    prio_mutex_unlock(&mi_mutex);
    
    return NULL;
}

int main() {
    //INICIALIZACION CON 3 NIVELES DE PRIORIODAD (0, 1 y 2 siendo 0 la más alta.)
    prio_mutex_init(&mi_mutex, 3);
    
    pthread_t bloqueador, t_prio2, t_prio1, t_prio0;
    
    //LANZAMOS EL BLOQUEADOR
    pthread_create(&bloqueador, NULL, hilo_bloqueador, NULL);
    sleep(1); //ASEGURAMOS QUE LLEGUE EL BLOQUEADOR ANTES DE LOS DEMÁS CON UN SEGUNDO DE ESPERA
    
    //VARIABLES CON LAS PRIORIDADES
    int p2 = 2, p1 = 1, p0 = 0;
    
    //Lanzar los hilos en el PEOR orden posible (el de menor prioridad primero)
    //para demostrar que, aunque llegue antes, el de prioridad 0 le "robará" el turno.
    pthread_create(&t_prio2, NULL, hilo_trabajador, &p2);
    sleep(1); //Llega el de prioridad baja y se queda esperando
    
    pthread_create(&t_prio1, NULL, hilo_trabajador, &p1);
    sleep(1); //Llega el de prioridad media y se pone delante de él
    
    pthread_create(&t_prio0, NULL, hilo_trabajador, &p0);
    //Llega el de prioridad alta y se pone primero en la cola
    
    //ESPERAR A QUE TODOS TERMINEN
    pthread_join(bloqueador, NULL);
    pthread_join(t_prio2, NULL);
    pthread_join(t_prio1, NULL);
    pthread_join(t_prio0, NULL);
    
    // Limpiamos la memoria
    prio_mutex_destroy(&mi_mutex);
    
    printf("Programa de prueba terminado con éxito.\n");
    return 0;
}