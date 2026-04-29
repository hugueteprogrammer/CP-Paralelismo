#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <mpi.h>

#define DEBUG 0

/* Translation of the DNA bases
   A -> 0
   C -> 1
   G -> 2
   T -> 3
   N -> 4*/

#define M  1000000 // Number of sequences
#define N  200  // Number of bases per sequence

unsigned int g_seed = 0;

int fast_rand(void) {
    g_seed = (214013*g_seed+2531011);
    return (g_seed>>16) % 5;
}

// The distance between two bases
int base_distance(int base1, int base2){

  if((base1 == 4) || (base2 == 4)){
    return 3;
  }
  if(base1 == base2) {
    return 0;
  }
  if((base1 == 0) && (base2 == 3)) {
    return 1;
  }
  if((base2 == 0) && (base1 == 3)) {
    return 1;
  }
  if((base1 == 1) && (base2 == 2)) {
    return 1;
  }
  if((base2 == 2) && (base1 == 1)) {
    return 1;
  }
  return 2;
}

int main(int argc, char *argv[] ) {
  int rank, numprocs;
  int i, j;
  int *data1, *data2;
  int *result;
  struct timeval  tv1, tv2;

  MPI_Init(&argc, &argv);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &numprocs);

  int tamano = M / numprocs;
  int restante = M % numprocs;

  int tamaño_local = (rank < restante) ? tamano + 1 : tamano;

  //Inicializar las matrices de secuencias de ADN
  //Proceso 0
  if (rank == 0) {
    data1 = (int *) malloc(M*N*sizeof(int));
    data2 = (int *) malloc(M*N*sizeof(int));
    result = (int *) malloc(M*sizeof(int));

    for(i=0;i<M;i++) {
      for(j=0;j<N;j++) {
        data1[i*N+j] = fast_rand();
        data2[i*N+j] = fast_rand();
      }
    }
  }

  //Resto de procesos
  int *data1_local = (int *) malloc(tamaño_local*N*sizeof(int));
  int *data2_local = (int *) malloc(tamaño_local*N*sizeof(int));
  int *result_local = (int *) malloc(tamaño_local*sizeof(int));

  gettimeofday(&tv1, NULL);

  //Scatter y Gather

  gettimeofday(&tv2, NULL); 
  int microseconds = (tv2.tv_usec - tv1.tv_usec)+ 1000000 * (tv2.tv_sec - tv1.tv_sec);

  //Imprimir resultados
  if (rank == 0) {
    if (DEBUG == 1) {
      int checksum = 0;
        for(i = 0; i < M; i++) {
          checksum += result[i];
        }
        printf("Checksum: %d\n", checksum);
    } else if (DEBUG == 2) {
        for(i = 0; i < M; i++) {
          printf(" %d \t ", result[i]);
        }
        printf("\n");
    } else {
      printf ("Time (seconds) = %lf\n", (double) microseconds/1E6);
      printf("Programa terminado exitosamente con %d procesos.\n", numprocs);
    }
  }

  free(data1_local);
  free(data2_local);
  free(result_local);
  if (rank == 0) {
      free(data1); 
      free(data2); 
      free(result);
  }
  
  MPI_FINALIZE();
  return 0;
}

/*
USO DE DOS COLECTIVAS NUEVAS PARA HACER LO MISMO QUE EN LAS OTRAS 2 PRÁCTICAS

  1. MPI_SCATTER (DISTRIBUIR): Si un proceso tiene una lista de valores, puede usar MPI_Scatter para enviar partes de esa lista a otros procesos. 
  Por ejemplo, si el proceso 0 tiene una matriz de secuencias de ADN, puede usar MPI_Scatter para enviar un subconjunto de esas secuencias a cada proceso.

  2. MPI_GATHER (RECOLECTAR): Los datos están distribuidos entre varios procesos y queremos juntarlos en un solo proceso. 
  Es parecido al reduce, solo que en lugar de guardar un solo dato en el proceso raíz, se guarda un bloque de datos.
  Por ejemplo, si quieres guardar en el proceso 0 una matriz de secuencias de ADN que está distribuida entre los procesos, puede usar MPI_Gather para recopilar un subconjunto de esas secuencias en el proceso raíz.

  El gather es lo opuesto al scatter y viceversa:
  El scatter distribuye datos desde un proceso raíz a todos los procesos, mientras que el gather recopila datos de todos los procesos y los envía a un proceso raíz.

  COMPLICACIÓN: El dato es bidimensional, es decir, una matriz de secuencias de ADN. Esto significa que cada proceso no solo necesita recibir un bloque de datos, sino que también debe asegurarse de que los datos estén organizados correctamente en la matriz.

  COMPLICACIÓN: Si M/P no es un número entero, el proceso raíz no puede dividir la matriz de secuencias de ADN en partes iguales para cada proceso.
  3 SOLUCIONES ENTRE LAS QUE HAY QUE ELEGIR UNA:
    1. Redondear a la baja: Cada proceso recibe M/P secuencias, y el proceso raíz se queda con las secuencias restantes. Esto puede llevar a una carga de trabajo desigual entre los procesos. (La facil)
    2. Redondea  //Computarr al alza: Cada proceso recibe M/P secuencias redondeado al alza, lo que puede resultar en que algunos procesos reciban más secuencias de las que pueden manejar, especialmente si M es mucho mayor que P. (La dificil)
    3. Utilizar MPI_Scatterv y MPI_Gatherv: Estas funciones permiten enviar y recibir cantidades variables de datos a cada proceso. El proceso raíz puede especificar exactamente cuántas secuencias enviar a cada proceso, lo que permite una distribución más flexible y eficiente de los datos, incluso cuando M no es divisible por P. (La solucion real)
*/