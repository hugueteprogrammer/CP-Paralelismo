# Concurrencia y Paralelismo

Repositorio de prácticas de la asignatura **Concurrencia y Paralelismo** (Grado en Ingeniería Informática), dividido en dos bloques que cubren los tres paradigmas principales de programación concurrente y paralela: **memoria compartida (C / Pthreads)**, **paso de mensajes y actores (Erlang)** y **memoria distribuida (C / MPI)**.

## Estructura del proyecto

```text
Concurrencia-y-Paralelismo/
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

### Práctica 1: Contadores concurrentes (`C` + `pthreads`)
Evolución paso a paso de un sistema multihilo que opera sobre dos contadores compartidos (`a` y `b`), pasando las estructuras por *heap* y *stack* y evitando optimizaciones del compilador con `volatile` (aunque sin sustituir a la sincronización):
* **`E1.c` y `E2.c`:** Lanzamiento de hilos de tipo A (parámetros en *heap*) y tipo B (parámetros en *stack*) compartiendo una única función de entrada, evidenciando condiciones de carrera (*race conditions*).
* **`E3.c`:** Incorporación de un hilo monitor que supervisa periódicamente el estado de los contadores, su suma y el número de hilos activos.
* **`E4.c`:** Protección de la sección crítica mediante un **único mutex**, manteniendo el invariante $a + b = 0$ en cada lectura del monitor.
* **`E5.c`:** Sincronización de grano fino con **mutex independientes** para cada contador y para el contador de hilos activos, evitando interbloqueos (*deadlocks*) a costa de permitir lecturas intermedias donde $a + b \neq 0$ antes de cerrar en `a = 0, b = 0`.

### Práctica 2: Librerías de sincronización (`C` + `pthreads`)
Implementación de primitivas de sincronización propias sobre `pthread_mutex_t` y variables de condición (`pthread_cond_t`):
* **Mutex con prioridades (`prio_mutex`):** Acceso priorizado por niveles (`0` = prioridad más alta) evitando inanición inmediata de los hilos de mayor prioridad y con soporte para `trylock`.
* **Mutex recursivos (`rec_mutex`):** Permiten múltiples bloqueos consecutivos por el mismo hilo propietario (`pthread_self()` / `pthread_equal()`), protegidos internamente con mutex y variable de condición.
* **Mutex lectores/escritores (`rw_mutex`):** Acceso concurrente para lectores y exclusivo para escritores con preferencia a escritores.
* **Semáforos (`sem`) y problema del barbero (`barber.c`):** Implementación propia de semáforos y simulación del barbero durmiente con opciones por línea de comandos (`options.c`).

### Práctica 3: Paso de mensajes (`Erlang`)
Programación funcional y concurrente basada en el modelo de actores:
* **`queue.erl`:** Cola funcional con complejidad amortizada $O(1)$ implementada mediante dos listas.
* **`line.erl`:** Secuencia lineal de procesos con propagación unidireccional (`send`) y rebote bidireccional (`bounce`).
* **`ring.erl`:** Topología en anillo de procesos con paso de mensajes durante múltiples vueltas.

---

## Bloque II: Paralelismo

### Práctica 1: Cuenta de apariciones de una letra (`C` + `MPI`)
Versión secuencial (`cuentaLetras.c`) y paralelización (`cuentaLetras_MPI.c`) del conteo de bases (`A`, `C`, `G`, `T`) siguiendo el modelo **SPMD**:
* Gestión de E/S y validación de argumentos centralizadas en `rank 0`.
* Distribución de parámetros ($n$ y $L$), comprobación de errores de reserva de memoria y recolección de resultados mediante comunicaciones punto a punto (`MPI_Send` / `MPI_Recv`).
* Reparto cíclico de carga con paso `i += numprocs`.

### Práctica 2: Operaciones colectivas MPI desde cero (`C` + `MPI`)
Sustitución de las comunicaciones P2P por operaciones colectivas propias compatibles con las firmas estándar de `MPI_Bcast` y `MPI_Reduce` (con validación de parámetros y retorno de códigos de error MPI):
* **`MPI_Binomial_Colectiva`:** *Broadcast* en topología de **árbol binomial** con soporte para cualquier `root`, reduciendo los pasos de comunicación de $O(p)$ a $O(\log_2 p)$.
* **`MPI_FlattreeColectiva`:** Reducción (`MPI_SUM` sobre `MPI_INT`) en topología de árbol plano con soporte para `count >= 1`.

### Práctica 3: Vector de similaridad de conjuntos de ADN (`C` + `MPI`)
Versión secuencial (`similarity.c`) y paralela (`similarity_MPI.c`) para calcular la distancia entre dos conjuntos de $M = 10^6$ secuencias de ADN de longitud $N = 200$:
* **Descomposición de dominio por filas** con balanceo de carga para cualquier número de procesos $p$ (incluyendo $M \bmod p \neq 0$ y $p > M$).
* Distribución y recolección mediante `MPI_Scatterv` y `MPI_Gatherv`.
* **Perfilado de rendimiento:** medición sincronizada con `MPI_Barrier` y `MPI_Wtime()` de `Comp_Time`, `Comm_Time` y tiempo total (`MPI_Reduce` con `MPI_MAX`), imprimiendo los $2 \cdot p$ tiempos ordenados desde `rank 0`.

---

## Requisitos previos

Para compilar y ejecutar todas las prácticas en sistemas Linux (Ubuntu / Debian):

```bash
sudo apt update
sudo apt install build-essential openmpi-bin libopenmpi-dev erlang
```

## Compilación y ejecución

### Compilación automatizada (recomendada)

Desde la raíz del repositorio:

```bash
make               # Compila ambos bloques
make concurrencia  # Compila solo el Bloque I (Pthreads y Erlang)
make paralelismo   # Compila solo el Bloque II (C y MPI)
make clean         # Elimina ejecutables, .o y .beam generados
make help          # Muestra todos los objetivos disponibles
```

### Ejecución — Bloque I: Concurrencia

```bash
# Práctica 1: Contadores (E1..E5)
./bloque_concurrencia/contadores_pthreads/E4

# Práctica 2: Sincronización en C (rw_mutex solo compila el objeto rw_mutex.o)
./bloque_concurrencia/sincronizacion_c/prio_mutex/prueba
./bloque_concurrencia/sincronizacion_c/rec_mutex/prueba
./bloque_concurrencia/sincronizacion_c/sem/barber -b 3 -c 60 -t 10

# Práctica 3: Erlang
cd bloque_concurrencia/paso_mensajes_erlang
erlc queue.erl line.erl ring.erl
erl
```

> **Nota sobre Erlang:** `queue.erl` comparte nombre con el módulo estándar `queue` de Erlang/OTP, lo que puede provocar conflicto al cargarlo en la consola `erl` según la ruta activa.

### Ejecución — Bloque II: Paralelismo

```bash
# Práctica 1: Cuenta letras (secuencial y MPI P2P)
./bloque_paralelismo/cuenta_letras/cuentaLetras 10000000 A
mpirun -np 4 ./bloque_paralelismo/cuenta_letras/cuentaLetras_MPI 10000000 A

# Práctica 2: Colectivas propias
mpirun -np 8 ./bloque_paralelismo/colectivas/cuentaLetras_MPI_colectivas 10000000 A

# Práctica 3: Similaridad de ADN (secuencial y MPI)
./bloque_paralelismo/adn_similarity/similarity
mpirun -np 4 ./bloque_paralelismo/adn_similarity/similarity_MPI
```

> **Nota:** Si ejecutas MPI con más procesos que núcleos físicos disponibles, añade el flag `--oversubscribe` a `mpirun`.

---

## Análisis de rendimiento (Bloque II - Práctica 3)

Medición para $M = 10^6$ secuencias y $N = 200$ bases (1 ejecución por configuración en entorno local). Como `MPI_Gatherv` sincroniza al final, los procesos que terminan antes acumulan espera en su `Comm_Time`; por ello la columna `Comm_Time mín.` (del proceso más lento en cómputo) refleja mejor el coste real de comunicación.

| Configuración | `T_total` (s) | `Comm_Time` mín. (s) | `Comp_Time` máx. (s) | *Speedup* vs. sec. | *Speedup* vs. `np=1` | Eficiencia vs. `np=1` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| Secuencial | 1,622172 | — | 1,622172 | 1,00× | — | — |
| MPI `np=1` | 2,049133 | 0,522682 | 1,526450 | 0,79× | 1,00× | 100,0 % |
| MPI `np=3` | 1,353286 | 0,561916 | 0,790787 | 1,20× | 1,51× | 50,5 % |
| MPI `np=4` | 1,348049 | 0,734764 | 0,612026 | 1,20× | 1,52× | 38,0 % |

Aunque el tiempo de cómputo se reduce al aumentar `np`, las dos llamadas a `MPI_Scatterv` mueven 1,6 GB (~1,49 GiB) entre procesos en la misma máquina, por lo que el coste de comunicación y memoria acaba limitando el *speedup* total a partir de `np=3`.

## Autores

* **Hugo Fernández Hernández** — [hugueteprogrammer](https://github.com/hugueteprogrammer)
* **Víctor Devesa Fernández** — [DevesaV](https://github.com/DevesaV)