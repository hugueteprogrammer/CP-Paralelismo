#include <limits.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef DEBUG
#define DEBUG 0 /* 0: solo tiempos, 1: checksum, 2: imprimir resultados */
#endif

/* Translation of the DNA bases
   A -> 0
   C -> 1
   G -> 2
   T -> 3
   N -> 4 */

#define M 1000000 /* Number of sequences */
#define N 200     /* Number of bases per sequence */

static unsigned int g_seed = 0;

static int fast_rand(void) {
  g_seed = (214013U * g_seed + 2531011U);
  return (int)((g_seed >> 16) % 5U);
}

/* The distance between two bases */
static int base_distance(int base1, int base2) {
  if ((base1 == 4) || (base2 == 4)) {
    return 3;
  }
  if (base1 == base2) {
    return 0;
  }
  if ((base1 == 0 && base2 == 3) || (base1 == 3 && base2 == 0)) {
    return 1;
  }
  if ((base1 == 1 && base2 == 2) || (base1 == 2 && base2 == 1)) {
    return 1;
  }
  return 2;
}

int main(int argc, char *argv[]) {
  int rank, numprocs;
  int *data1 = NULL, *data2 = NULL, *result = NULL;
  int *sendcounts = NULL, *displs = NULL, *recvcounts = NULL, *displs_res = NULL;
  int *data1_local = NULL, *data2_local = NULL, *result_local = NULL;
  double *all_t_comm = NULL, *all_t_comp = NULL;

  MPI_Init(&argc, &argv);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &numprocs);

  int tamano = M / numprocs;
  int restante = M % numprocs;
  int tamano_local = (rank < restante) ? tamano + 1 : tamano;

  int local_err = 0, global_err = 0;

  if (rank == 0) {
    if ((long long)M * (long long)N > INT_MAX) {
      fprintf(stderr, "Error: M * N supera INT_MAX para los counts/displs de MPI_Scatterv.\n");
      local_err = 1;
    } else {
      size_t total_bases = (size_t)M * (size_t)N;
      data1 = malloc(total_bases * sizeof(int));
      data2 = malloc(total_bases * sizeof(int));
      result = malloc((size_t)M * sizeof(int));

      sendcounts = malloc((size_t)numprocs * sizeof(int));
      displs = malloc((size_t)numprocs * sizeof(int));
      recvcounts = malloc((size_t)numprocs * sizeof(int));
      displs_res = malloc((size_t)numprocs * sizeof(int));

      all_t_comm = malloc((size_t)numprocs * sizeof(double));
      all_t_comp = malloc((size_t)numprocs * sizeof(double));

      if (!data1 || !data2 || !result || !sendcounts || !displs ||
          !recvcounts || !displs_res || !all_t_comm || !all_t_comp) {
        fprintf(stderr, "Rank 0: error reservando memoria global.\n");
        local_err = 1;
      }
    }
  }

  /* Evitar malloc(0) cuando numprocs > M */
  if (tamano_local > 0) {
    size_t local_bases = (size_t)tamano_local * (size_t)N;
    data1_local = malloc(local_bases * sizeof(int));
    data2_local = malloc(local_bases * sizeof(int));
    result_local = malloc((size_t)tamano_local * sizeof(int));

    if (!data1_local || !data2_local || !result_local) {
      fprintf(stderr, "Rank %d: error reservando memoria local.\n", rank);
      local_err = 1;
    }
  }

  /* Abortar limpiamente en todos los procesos si alguno fallo al reservar memoria */
  MPI_Allreduce(&local_err, &global_err, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
  if (global_err != 0) {
    free(data1_local);
    free(data2_local);
    free(result_local);
    if (rank == 0) {
      free(all_t_comm);
      free(all_t_comp);
      free(sendcounts);
      free(displs);
      free(recvcounts);
      free(displs_res);
      free(data1);
      free(data2);
      free(result);
    }
    MPI_Finalize();
    return 1;
  }

  if (rank == 0) {
    int displs_actual = 0;
    int displs_res_actual = 0;

    for (int r = 0; r < numprocs; r++) {
      int r_tam = (r < restante) ? tamano + 1 : tamano;

      sendcounts[r] = r_tam * N;
      displs[r] = displs_actual;
      displs_actual += sendcounts[r];

      recvcounts[r] = r_tam;
      displs_res[r] = displs_res_actual;
      displs_res_actual += recvcounts[r];
    }

    for (int i = 0; i < M; i++) {
      size_t row = (size_t)i * (size_t)N;
      for (int j = 0; j < N; j++) {
        /* random with 20% gap proportion */
        data1[row + (size_t)j] = fast_rand();
        data2[row + (size_t)j] = fast_rand();
      }
    }
  }

  /* Todos los procesos sincronizan y toman t_local_start antes de comunicar */
  MPI_Barrier(MPI_COMM_WORLD);
  double t_local_start = MPI_Wtime();

  double t_start = MPI_Wtime();
  MPI_Scatterv(data1, sendcounts, displs, MPI_INT,
               data1_local, tamano_local * N, MPI_INT, 0, MPI_COMM_WORLD);
  MPI_Scatterv(data2, sendcounts, displs, MPI_INT,
               data2_local, tamano_local * N, MPI_INT, 0, MPI_COMM_WORLD);
  double t_comm = MPI_Wtime() - t_start;

  t_start = MPI_Wtime();
  for (int i = 0; i < tamano_local; i++) {
    size_t row = (size_t)i * (size_t)N;
    int sum = 0;
    for (int j = 0; j < N; j++) {
      sum += base_distance(data1_local[row + (size_t)j], data2_local[row + (size_t)j]);
    }
    result_local[i] = sum;
  }
  double t_comp = MPI_Wtime() - t_start;

  t_start = MPI_Wtime();
  MPI_Gatherv(result_local, tamano_local, MPI_INT,
              result, recvcounts, displs_res, MPI_INT, 0, MPI_COMM_WORLD);
  t_comm += MPI_Wtime() - t_start;

  double t_local_total = MPI_Wtime() - t_local_start;
  double t_total = 0.0;

  MPI_Reduce(&t_local_total, &t_total, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
  MPI_Gather(&t_comm, 1, MPI_DOUBLE, all_t_comm, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);
  MPI_Gather(&t_comp, 1, MPI_DOUBLE, all_t_comp, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);

  /* Solo el proceso 0 realiza la E/S */
  if (rank == 0) {
    if (DEBUG == 1) {
      long long checksum = 0;
      for (int i = 0; i < M; i++) {
        checksum += result[i];
      }
      printf("Checksum: %lld\n", checksum);
    } else if (DEBUG == 2) {
      for (int i = 0; i < M; i++) {
        printf(" %d \t", result[i]);
      }
      printf("\n");
    } else {
      for (int r = 0; r < numprocs; r++) {
        printf("Rank %d: Comm_Time = %lf s, Comp_Time = %lf s\n",
               r, all_t_comm[r], all_t_comp[r]);
      }
      printf("Time (seconds) = %lf\n", t_total);
      printf("Programa terminado exitosamente con %d procesos.\n", numprocs);
    }
  }

  free(data1_local);
  free(data2_local);
  free(result_local);
  if (rank == 0) {
    free(all_t_comm);
    free(all_t_comp);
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