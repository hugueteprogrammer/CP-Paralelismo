#include "prio_mutex.h"
#include <stdio.h>
#include <unistd.h>

static prio_mutex_t mi_mutex;
static int en_cs = 0;
static int orden[3] = {-1, -1, -1};
static int idx_orden = 0;
static int error_prueba = 0;

void *hilo_trabajador(void *arg) {
    int mi_prioridad = *(int *)arg;

    printf("[-] Hilo con prioridad %d: Intentando bloquear...\n", mi_prioridad);
    if (prio_mutex_lock(&mi_mutex, mi_prioridad) != 0) {
        fprintf(stderr, "[ERROR] lock fallo para prioridad %d\n", mi_prioridad);
        return NULL;
    }

    if (en_cs != 0) {
        fprintf(stderr, "[ERROR] Exclusion mutua violada por prioridad %d\n", mi_prioridad);
        error_prueba = 1;
    }
    en_cs = 1;
    orden[idx_orden++] = mi_prioridad;

    printf("[+] Hilo con prioridad %d: ENTRÓ en la sección crítica.\n", mi_prioridad);
    sleep(1);
    printf("[<] Hilo con prioridad %d: SALIENDO y liberando mutex.\n", mi_prioridad);

    en_cs = 0;
    prio_mutex_unlock(&mi_mutex);
    return NULL;
}

void *hilo_bloqueador(void *arg) {
    (void)arg;
    printf("[!] Bloqueador: Tomando el mutex y durmiendo 4 segundos...\n");
    prio_mutex_lock(&mi_mutex, 0);

    en_cs = 1;
    sleep(4);
    en_cs = 0;

    printf("[!] Bloqueador: Despierto. Liberando el mutex.\n");
    prio_mutex_unlock(&mi_mutex);
    return NULL;
}

int main(void) {
    if (prio_mutex_init(&mi_mutex, 3) != 0) {
        fprintf(stderr, "[ERROR] No se pudo inicializar prio_mutex.\n");
        return 1;
    }

    /* Comprobacion de entradas invalidas, trylock y doble unlock */
    if (prio_mutex_lock(&mi_mutex, -1) != -1 || prio_mutex_lock(&mi_mutex, 3) != -1) {
        fprintf(stderr, "[ERROR] No rechazo prioridades fuera de rango.\n");
        error_prueba = 1;
    }
    if (prio_mutex_trylock(&mi_mutex) != 0) {
        fprintf(stderr, "[ERROR] trylock fallo con el mutex libre.\n");
        error_prueba = 1;
    } else if (prio_mutex_trylock(&mi_mutex) != -1) {
        fprintf(stderr, "[ERROR] trylock entro con el mutex ocupado.\n");
        error_prueba = 1;
    }
    if (prio_mutex_unlock(&mi_mutex) != 0) {
        fprintf(stderr, "[ERROR] unlock fallo tras trylock.\n");
        error_prueba = 1;
    }
    if (prio_mutex_unlock(&mi_mutex) != -1) {
        fprintf(stderr, "[ERROR] unlock no rechazo doble desbloqueo.\n");
        error_prueba = 1;
    }

    /* Prueba de orden por prioridad: llegan en orden 2 -> 1 -> 0 y deben entrar 0 -> 1 -> 2 */
    pthread_t bloqueador, t_prio2, t_prio1, t_prio0;
    int p2 = 2, p1 = 1, p0 = 0;

    pthread_create(&bloqueador, NULL, hilo_bloqueador, NULL);
    sleep(1);

    pthread_create(&t_prio2, NULL, hilo_trabajador, &p2);
    sleep(1);

    pthread_create(&t_prio1, NULL, hilo_trabajador, &p1);
    sleep(1);

    pthread_create(&t_prio0, NULL, hilo_trabajador, &p0);

    pthread_join(bloqueador, NULL);
    pthread_join(t_prio2, NULL);
    pthread_join(t_prio1, NULL);
    pthread_join(t_prio0, NULL);

    if (orden[0] != 0 || orden[1] != 1 || orden[2] != 2) {
        fprintf(stderr, "[ERROR] Orden inesperado: %d, %d, %d\n",
                orden[0], orden[1], orden[2]);
        error_prueba = 1;
    }

    prio_mutex_destroy(&mi_mutex);

    if (error_prueba) {
        printf("Programa de prueba terminado con ERRORES.\n");
        return 1;
    }
    printf("Programa de prueba terminado con éxito (orden: %d -> %d -> %d).\n",
           orden[0], orden[1], orden[2]);
    return 0;
}