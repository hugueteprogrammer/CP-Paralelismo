# Concurrencia y Paralelismo

Repositorio de prácticas de la asignatura **Concurrencia y Paralelismo** (Grado en Ingeniería Informática), dividido en dos bloques principales que cubren los paradigmas fundamentales de la programación concurrente y paralela: **memoria compartida (C / Pthreads)**, **paso de mensajes y actores (Erlang)** y **memoria distribuida (C / MPI)**.

## Estructura del proyecto

```text
Concurrencia-y-Paralelismo/
├── bloque1_concurrencia/
│   ├── p1_contadores_pthreads/        # E1.c .. E5.c (Hilos, mutex y monitorización)
│   ├── p2_sincronizacion_c/           # rec_mutex, mutex_prio, rw_mutex, sem, barber
│   └── p3_paso_mensajes_erlang/       # queue.erl, line.erl, ring.erl
├── bloque2_paralelismo/
│   ├── p1_cuenta_letras/              # cuentaLetras.c, cuentaLetras_MPI.c
│   ├── p2_colectivas_mpi/             # cuentaLetras_MPI_colectivas.c
│   └── p3_adn_similarity/             # similarity.c, similarity_MPI.c
├── scripts/
│   └── benchmark.sh                   # Automatización de pruebas de rendimiento (opcional)
├── Makefile                           # Compilación automatizada
├── .gitignore
└── README.md
```

---

## Bloque I: Concurrencia

### Práctica 1: Contadores concurrentes (`C` + `pthreads`)
Evolución paso a paso de un sistema multihilo que opera sobre dos contadores compartidos (`a` y `b`):
* **`E1.c` y `E2.c`:** Lanzamiento de hilos de tipo A (parámetros en *heap*) y tipo B (parámetros en *stack*) compartiendo una única función de entrada, evidenciando condiciones de carrera (*race conditions*).
* **`E3.c`:** Incorporación de un hilo monitor que supervisa periódicamente el estado de los contadores y el número de hilos activos.
* **`E4.c`:** Protección de la sección crítica mediante un **único mutex**, garantizando el invariante $a + b = 0$ en cada lectura del monitor.
* **`E5.c`:** Sincronización de grano fino utilizando **mutex independientes** para cada contador y para el contador de hilos activos, evitando *deadlocks* y analizando el compromiso entre concurrencia y atomicidad global.

### Práctica 2: Librerías de sincronización (`C` + `pthreads`)
Implementación de primitivas de sincronización propias sobre `pthread_mutex_t` y variables de condición (`pthread_cond_t`):
* **Mutex recursivos (`rec_mutex`):** Permiten múltiples bloqueos consecutivos por el mismo hilo (`pthread_self()`).
* **Mutex con prioridades (`mutex_prio`):** Gestión de acceso priorizado a la sección crítica.
* **Mutex Lectores/Escritores (`rw_mutex`):** Acceso concurrente para lectores y exclusivo para escritores.
* **Semáforos (`sem`) y Problema del Barbero (`barber.c`):** Implementación de semáforos y resolución del problema clásico de sincronización.

### Práctica 3: Paso de mensajes (`Erlang`)
Programación funcional y concurrente basada en el modelo de actores:
* **`queue.erl`:** Cola funcional con complejidad amortizada $O(1)$ implementada mediante dos listas.
* **`line.erl`:** Secuencia lineal de procesos con propagación de mensajes y rebote bidireccional (`bounce`).
* **`ring.erl`:** Topología en anillo de procesos con paso de mensajes en múltiples vueltas.

---

## Bloque II: Paralelismo

### Práctica 1: Cuenta de apariciones de una letra (`C` + `MPI`)
Paralelización de conteo de bases (`A`, `C`, `G`, `T`) siguiendo el modelo **SPMD**:
* Gestión de E/S centralizada en `rank 0`.
* Distribución de parámetros ($n$ y $L$) y recolección de resultados mediante comunicaciones punto a punto (`MPI_Send` / `MPI_Recv`).
* Reparto cíclico de carga con paso `i += numprocs`.

### Práctica 2: Operaciones colectivas MPI desde cero (`C` + `MPI`)
Sustitución de comunicaciones P2P por operaciones colectivas estándar y propias:
* **`MPI_BinomialColectiva`:** *Broadcast* en topología de **árbol binomial**, reduciendo los pasos de comunicación de $O(p)$ a $O(\log_2 p)$.
* **`MPI_FlattreeColectiva`:** Reducción (`MPI_SUM`) en topología de árbol plano con control de errores de MPI.

### Práctica 3: Vector de similaridad de conjuntos de ADN (`C` + `MPI`)
Cálculo paralelo de la distancia entre dos conjuntos de $M$ secuencias de ADN de longitud $N$:
* **Descomposición de dominio por filas** con balanceo de carga para cualquier número de procesos $p$ (incluyendo $M \bmod p \neq 0$).
* Comunicación colectiva mediante `MPI_Scatterv` y `MPI_Gatherv`.
* **Perfilado de rendimiento:** medición separada de `Comp_Time`, `Comm_Time` y tiempo total con `MPI_Wtime()` y `MPI_Reduce`.

---

## Requisitos previos

Para compilar y ejecutar todas las prácticas en sistemas Linux (Ubuntu / Debian):

```bash
sudo apt update
sudo apt install build-essential openmpi-bin libopenmpi-dev erlang
```

## Compilación y ejecución

### Bloque I: Concurrencia

```bash
# Práctica 1 (Pthreads) - Ejemplo con E4.c
gcc -O2 -Wall -pthread bloque_concurrencia/p1_contadores_pthreads/E4.c -o E4
./E4

# Práctica 3 (Erlang)
cd bloque1_concurrencia/paso_mensajes_erlang
erlc queue.erl line.erl ring.erl
erl
```

### Bloque II: Paralelismo

```bash
# Práctica 1 (MPI P2P)
mpicc -O2 -Wall bloque_paralelismo/cuenta_letras/cuentaLetras_MPI.c -o cuentaLetras_MPI
mpirun -np 4 ./cuentaLetras_MPI 10000000 A

# Práctica 2 (Colectivas propias)
mpicc -O2 -Wall bloque_paralelismo/colectivas_mpi/cuentaLetras_MPI_colectivas.c -o cuentaLetras_MPI_colectivas
mpirun -np 8 ./cuentaLetras_MPI_colectivas 10000000 A

# Práctica 3 (Similaridad de ADN)
mpicc -O2 -Wall bloque_paralelismo/adn_similarity/similarity_MPI.c -o similarity_MPI
mpirun -np 4 ./similarity_MPI
```

> **Nota:** Si ejecutas MPI con más procesos que núcleos físicos disponibles, añade el flag `--oversubscribe` a `mpirun`.

---

## Análisis de rendimiento (Bloque II - Práctica 3)

Escalabilidad para $M = 10^6$ secuencias y $N = 200$ bases, midiendo *Speedup* ($S_p = \frac{T_1}{T_p}$) y eficiencia ($E_p = \frac{S_p}{p}$):

| Procesos ($p$) | Tiempo Total ($T_p$) | Tiempo Cómputo (máx.) | Tiempo Comunicación (máx.) | Speedup ($S_p$) | Eficiencia ($E_p$) |
| :--- | :---: | :---: | :---: | :---: | :---: |
| 1 (Secuencial) | *-- s* | *-- s* | *0.000 s* | $1.00\times$ | $100\%$ |
| 2 | *-- s* | *-- s* | *-- s* | *--* | *--* |
| 4 | *-- s* | *-- s* | *-- s* | *--* | *--* |
| 8 | *-- s* | *-- s* | *-- s* | *--* | *--* |

## Autores

* **Hugo Fernández Hernández** — [hugueteprogrammer](https://github.com/hugueteprogrammer)
* **Víctor Devesa Fernández** — [DevesaV](https://github.com/DevesaV)