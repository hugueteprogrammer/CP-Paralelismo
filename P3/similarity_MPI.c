#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>

#define DEBUG 0 //0: solo tiempos, 1: checksum, 2: imprimir resultados

/* 
Translation of the DNA bases
   A -> 0
   C -> 1
   G -> 2
   T -> 3
   N -> 4
*/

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
  //Necesito inicializar estos punteros para evitar warnings en Scatterv y Gatherv, aunque solo el proceso 0 los usará
  int *data1 = NULL, *data2 = NULL, *result = NULL;
  int *sendcounts = NULL, *displs = NULL, *recvcounts = NULL, *displs_res = NULL;

  MPI_Init(&argc, &argv);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &numprocs);

  int tamano = M / numprocs;
  int restante = M % numprocs;
  int tamano_local = (rank < restante) ? tamano + 1 : tamano;
  double start_time = 0.0, t_comm = 0.0, t_comp = 0.0, t_local_total = 0.0, t_local_start = 0.0, t_total = 0.0;

  //Proceso 0 inicializa los datos y preparar los arrays para Scatterv y Gatherv
  if (rank == 0) {
    data1 = (int *) malloc(M * N * sizeof(int));
    data2 = (int *) malloc(M * N * sizeof(int));
    result = (int *) malloc(M * sizeof(int));
        
    // Solo el rank 0 necesita estos arrays para Scatterv/Gatherv
    sendcounts = (int *) malloc(numprocs * sizeof(int));
    displs = (int *) malloc(numprocs * sizeof(int));
    recvcounts = (int *) malloc(numprocs * sizeof(int));
    displs_res = (int *) malloc(numprocs * sizeof(int));

    int displs_actual = 0;
    int displs_res_actual = 0;

    for(int r = 0; r < numprocs; r++){
      int r_tam = (r < restante) ? tamano + 1 : tamano;
            
      sendcounts[r] = r_tam * N;
      displs[r] = displs_actual;
      displs_actual += sendcounts[r];

      recvcounts[r] = r_tam;
      displs_res[r] = displs_res_actual;
      displs_res_actual += recvcounts[r];
    }

    //Inicializar matrices
    for(int i=0;i<M;i++) {
      for(int j=0;j<N;j++) {
        /* random with 20% gap proportion */
        data1[i*N+j] = fast_rand();
        data2[i*N+j] = fast_rand();
      }
    }
  }
  
  //Resto de procesos
  int *data1_local = (int *) malloc(tamano_local*N*sizeof(int));
  int *data2_local = (int *) malloc(tamano_local*N*sizeof(int));
  int *result_local = (int *) malloc(tamano_local*sizeof(int));

  if (rank == 0) {
    t_local_start = MPI_Wtime();
  }

  start_time = MPI_Wtime();
  //Scatter y Gather
  MPI_Scatterv(data1, sendcounts, displs, MPI_INT, data1_local, tamano_local*N, MPI_INT, 0, MPI_COMM_WORLD);
  MPI_Scatterv(data2, sendcounts, displs, MPI_INT, data2_local, tamano_local*N, MPI_INT, 0, MPI_COMM_WORLD);
  t_comm += MPI_Wtime() - start_time;

  start_time = MPI_Wtime();
  for(int i = 0; i < tamano_local; i++){
    result_local[i] = 0;
    for(int j = 0; j < N; j++){
      result_local[i] += base_distance(data1_local[i*N+j], data2_local[i*N+j]);
    }
  }
  t_comp += MPI_Wtime() - start_time;

  start_time = MPI_Wtime();
  MPI_Gatherv(result_local, tamano_local, MPI_INT, result, recvcounts, displs_res, MPI_INT, 0, MPI_COMM_WORLD); 
  t_comm += MPI_Wtime() - start_time;
  
  //Los procesos calculan su tiempo total y el proceso 0 obtiene el máximo para reportar el tiempo total
  t_local_total = MPI_Wtime() - t_local_start;
  MPI_Reduce(&t_local_total, &t_total, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

  //Cada proceso imprime su tiempo de comunicación y computación
  printf ("Rank %d: Comm_Time = %lf s, Comp_Time = %lf s\n", rank, t_comm, t_comp);

  //Imprimir resultados
  if (rank == 0) {
    if (DEBUG == 1) {
      int checksum = 0;
        for(int i = 0; i < M; i++) {
          checksum += result[i];
        }
        printf("Checksum: %d\n", checksum);
    } else if (DEBUG == 2) {
        for(int i = 0; i < M; i++) {
          printf(" %d \t ", result[i]);
        }
        printf("\n");
    } else {
      printf("Time (seconds) = %lf\n", t_total);
      printf("Programa terminado exitosamente con %d procesos.\n", numprocs);
    }
  }

  free(data1_local);
  free(data2_local);
  free(result_local);
  if (rank == 0) {
    free(sendcounts);
    free(displs);
    free(recvcounts);
    free(displs_res);
    free(data1); 
    free(data2); 
    free(result);
  }
  
  MPI_Finalize(); 
  return 0;
}