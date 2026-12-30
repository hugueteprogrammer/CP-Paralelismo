<img width="1280" height="720" alt="Foto Promocional" src="https://github.com/user-attachments/assets/9b91a10f-fa37-4a0c-9a28-92e6dca1a588" />

# sync-and-scale

Colección de implementaciones de programación concurrente y paralela que recorre tres paradigmas: **memoria compartida (C / Pthreads)**, **paso de mensajes y actores (Erlang)** y **memoria distribuida (C / MPI)**. Incluye primitivas de sincronización construidas desde cero, operaciones colectivas MPI propias y análisis de escalabilidad sobre un caso de distancia de secuencias de ADN.

## Estructura del proyecto

```text
sync-and-scale/
├── bloque_concurrencia/
│   ├── contadores_pthreads/     # E1.c .. E5.c (Hilos, mutex y monitorización)
│   ├── sincronizacion_c/        # prio_mutex, rec_mutex, rw_mutex, sem (barber)
│   └── paso_mensajes_erlang/    # queue.erl, line.erl, ring.erl
├── bloque_paralelismo/
│   ├── cuenta_letras/           # cuentaLetras.c, cuentaLetras_MPI.c
│   ├── colectivas/              # cuentaLetras_MPI_colectivas.c
│   └── adn_similarity/          # similarity.c, similarity_MPI.c
├── Makefile                     # Compilación automatizada de ambos bloques
├── .gitignore
└── README.md
```

---

## Bloque I: Concurrencia

### Contadores concurrentes (`C` + `pthreads`)
Evolución progresiva de un sistema multihilo sobre dos contadores compartidos (`a` y `b`), pasando argumentos por *heap* y *stack* y analizando el uso de `volatile` frente a sincronización real:
* **`E1.c` y `E2.c`:** Hilos tipo A (parámetros en *heap*) y tipo B (parámetros en *stack*) compartiendo función de entrada, reproduciendo condiciones de carrera (*race conditions*).
* **`E3.c`:** Incorporación de un hilo monitor que inspecciona periódicamente los contadores, su suma y el número de hilos activos.
* **`E4.c`:** Exclusión mutua con un **único mutex**, preservando el invariante $a + b = 0$ en cada lectura del monitor.
* **`E5.c`:** Sincronización de grano fino con **mutex independientes** para cada contador y para el conteo de hilos activos, evitando interbloqueos (*deadlocks*) a cambio de permitir capturas intermedias con $a + b \neq 0$ antes de cerrar en `a = 0, b = 0`.

### Primitivas de sincronización (`C` + `pthreads`)
Librerías propias implementadas sobre `pthread_mutex_t` y variables de condición (`pthread_cond_t`):
* **Mutex con prioridades (`prio_mutex`):** Acceso priorizado por niveles (`0` = prioridad más alta) y soporte para `trylock`.
* **Mutex recursivos (`rec_mutex`):** Múltiples bloqueos anidados por el mismo hilo propietario (`pthread_self()` / `pthread_equal()`), protegidos internamente con mutex y variable de condición.
* **Mutex lectores/escritores (`rw_mutex`):** Lecturas concurrentes y escrituras exclusivas con preferencia a escritores.
* **Semáforos (`sem`) y problema del barbero (`barber.c`):** Implementación propia de semáforos y simulación del barbero durmiente configurable por línea de comandos (`options.c`).

### Paso de mensajes y actores (`Erlang`)
Estructuras funcionales y topologías de procesos concurrentes:
* **`queue.erl`:** Cola funcional con coste amortizado $O(1)$ mediante doble lista.
* **`line.erl`:** Cadena lineal de procesos con propagación unidireccional (`send`) y rebote bidireccional (`bounce`).
* **`ring.erl`:** Anillo de procesos con reenvío de mensajes durante múltiples vueltas.

---

## Bloque II: Paralelismo

### Conteo de bases distribuido (`C` + `MPI` P2P)
Implementación secuencial (`cuentaLetras.c`) y paralela (`cuentaLetras_MPI.c`) del conteo de bases (`A`, `C`, `G`, `T`) bajo el modelo **SPMD**:
* Validación de parámetros y E/S centralizadas en `rank 0`.
* Distribución de parámetros ($n$ y $L$), control coordinado de errores de memoria y agregación final con comunicaciones punto a punto (`MPI_Send` / `MPI_Recv`).
* Reparto cíclico de carga con paso `i += numprocs`.

### Colectivas MPI desde cero (`C` + `MPI`)
Reemplazo de las comunicaciones P2P por operaciones colectivas propias compatibles con las firmas de `MPI_Bcast` y `MPI_Reduce` (incluyendo validación de argumentos y retorno de códigos de error MPI):
* **`MPI_Binomial_Colectiva`:** Difusión en **árbol binomial** con soporte para cualquier `root`, pasando de $O(p)$ a $O(\log_2 p)$ pasos de comunicación.
* **`MPI_FlattreeColectiva`:** Reducción (`MPI_SUM` sobre `MPI_INT`) en árbol plano con soporte para `count >= 1`.

### Similaridad de secuencias de ADN (`C` + `MPI`)
Cálculo secuencial (`similarity.c`) y paralelo (`similarity_MPI.c`) de la distancia entre dos conjuntos de $M = 10^6$ secuencias de ADN de longitud $N = 200$:
* **Descomposición de dominio por filas** con balanceo de carga para cualquier número de procesos $p$ (incluyendo $M \bmod p \neq 0$ y $p > M$).
* Distribución y recolección mediante `MPI_Scatterv` y `MPI_Gatherv`.
* **Perfilado de tiempos:** medición sincronizada con `MPI_Barrier` y `MPI_Wtime()` de `Comp_Time`, `Comm_Time` y tiempo total (`MPI_Reduce` con `MPI_MAX`), con salida ordenada desde `rank 0`.

---

## Requisitos previos

En Linux (Ubuntu / Debian):

```bash
sudo apt update
sudo apt install build-essential openmpi-bin libopenmpi-dev erlang
```

## Compilación y ejecución

### Compilación con `Makefile`

Desde la raíz del repositorio:

```bash
make               # Compila ambos bloques
make concurrencia  # Compila solo el Bloque I (Pthreads y Erlang)
make paralelismo   # Compila solo el Bloque II (C y MPI)
make clean         # Elimina ejecutables, .o y .beam generados
make help          # Lista todos los objetivos disponibles
```

### Ejecución — Bloque I

```bash
# Contadores (E1..E5)
./bloque_concurrencia/contadores_pthreads/E4

# Primitivas de sincronización (rw_mutex genera el objeto rw_mutex.o)
./bloque_concurrencia/sincronizacion_c/prio_mutex/prueba
./bloque_concurrencia/sincronizacion_c/rec_mutex/prueba
./bloque_concurrencia/sincronizacion_c/sem/barber -b 3 -c 60 -t 10

# Erlang
cd bloque_concurrencia/paso_mensajes_erlang
erlc queue.erl line.erl ring.erl
erl
```

> **Nota sobre Erlang:** `queue.erl` comparte nombre con el módulo estándar `queue` de Erlang/OTP; si vas a probarlo en `erl`, ten en cuenta esa posible colisión de nombres según la ruta de carga activa.
>
> **Nota sobre ThreadSanitizer:** en kernels Linux recientes con ASLR alto, si un binario compilado con `-fsanitize=thread` muestra `FATAL: ThreadSanitizer: unexpected memory mapping`, ejecútalo con `setarch $(uname -m) -R <binario>`.

### Ejecución — Bloque II

```bash
# Conteo de letras (secuencial y MPI P2P)
./bloque_paralelismo/cuenta_letras/cuentaLetras 10000000 A
mpirun -np 4 ./bloque_paralelismo/cuenta_letras/cuentaLetras_MPI 10000000 A

# Colectivas propias
mpirun -np 8 ./bloque_paralelismo/colectivas/cuentaLetras_MPI_colectivas 10000000 A

# Similaridad de ADN (secuencial y MPI)
./bloque_paralelismo/adn_similarity/similarity
mpirun -np 4 ./bloque_paralelismo/adn_similarity/similarity_MPI
```

> **Nota:** Si ejecutas MPI con más procesos que núcleos físicos disponibles, añade `--oversubscribe` a `mpirun`.

---

## Rendimiento de `similarity_MPI`

Medición para $M = 10^6$ secuencias y $N = 200$ bases (1 ejecución por configuración en máquina local). Como `MPI_Gatherv` sincroniza al final, los procesos que terminan antes acumulan tiempo de espera en su `Comm_Time`; por ello `Comm_Time mín.` (del proceso más lento en cómputo) refleja mejor el coste real de comunicación.

| Configuración | `T_total` (s) | `Comm_Time` mín. (s) | `Comp_Time` máx. (s) | *Speedup* vs. sec. | *Speedup* vs. `np=1` | Eficiencia vs. `np=1` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| Secuencial | 1,622172 | — | 1,622172 | 1,00× | — | — |
| MPI `np=1` | 2,049133 | 0,522682 | 1,526450 | 0,79× | 1,00× | 100,0 % |
| MPI `np=3` | 1,353286 | 0,561916 | 0,790787 | 1,20× | 1,51× | 50,5 % |
| MPI `np=4` | 1,348049 | 0,734764 | 0,612026 | 1,20× | 1,52× | 38,0 % |

Aunque el cálculo puro escala al repartir filas entre procesos, las dos llamadas a `MPI_Scatterv` transfieren ~1,6 GB (~1,49 GiB) dentro de la misma máquina, por lo que el coste de comunicación y memoria acaba limitando el *speedup* total a partir de `np=3`.

## Autores

* **Hugo Fernández Hernández** — [hugueteprogrammer](https://github.com/hugueteprogrammer)
* **Víctor Devesa Fernández** — [DevesaV](https://github.com/DevesaV)
