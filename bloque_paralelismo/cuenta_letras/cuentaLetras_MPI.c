#include <errno.h>
#include <limits.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

#define TAG_COUNT      0
#define TAG_N          1
#define TAG_L          2
#define TAG_OK         3
#define TAG_ERR        4
#define TAG_ERR_RESULT 5

static void inicializaCadena(char *cadena, size_t n) {
  size_t l1 = n / 2;
  size_t l2 = (size_t)((3ULL * (unsigned long long)n) / 4ULL);
  size_t l3 = (size_t)((9ULL * (unsigned long long)n) / 10ULL);

  for (size_t i = 0; i < l1; i++) {
    cadena[i] = 'A';
  }
  for (size_t i = l1; i < l2; i++) {
    cadena[i] = 'C';
  }
  for (size_t i = l2; i < l3; i++) {
    cadena[i] = 'G';
  }
  for (size_t i = l3; i < n; i++) {
    cadena[i] = 'T';
  }
}

static int parse_positive_int(const char *arg, int *out) {
  char *end = NULL;
  errno = 0;
  long long val = strtoll(arg, &end, 10);

  if (arg[0] == '\0' || errno == ERANGE || end == arg || *end != '\0'
      || val <= 0 || val > INT_MAX) {
    return 0;
  }
  *out = (int)val;
  return 1;
}

static int parse_base(const char *arg, char *out) {
  if (arg[0] == '\0' || arg[1] != '\0') {
    return 0;
  }
  char c = arg[0];
  if (c != 'A' && c != 'C' && c != 'G' && c != 'T') {
    return 0;
  }
  *out = c;
  return 1;
}

int main(int argc, char *argv[]) {
  int numprocs, rank;
  int n = 0;
  int count = 0;
  int count_total = 0;
  char L = '\0';

  MPI_Init(&argc, &argv);
  MPI_Comm_size(MPI_COMM_WORLD, &numprocs);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);

  int ok = 1;
  if (rank == 0) {
    if (argc != 3) {
      fprintf(stderr,
              "Numero incorrecto de parametros\n"
              "La sintaxis debe ser: program n L\n"
              "  program es el nombre del ejecutable\n"
              "  n es el tamaño de la cadena a generar (1..%d)\n"
              "  L es la letra de la que se quiere contar apariciones (A, C, G o T)\n",
              INT_MAX);
      ok = 0;
    } else if (!parse_positive_int(argv[1], &n)) {
      fprintf(stderr, "Error: '%s' no es un tamaño valido (1..%d).\n", argv[1], INT_MAX);
      ok = 0;
    } else if (!parse_base(argv[2], &L)) {
      fprintf(stderr, "Error: '%s' no es una base valida (A, C, G o T).\n", argv[2]);
      ok = 0;
    }

    for (int dest = 1; dest < numprocs; dest++) {
      MPI_Send(&ok, 1, MPI_INT, dest, TAG_OK, MPI_COMM_WORLD);
    }
  } else {
    MPI_Recv(&ok, 1, MPI_INT, 0, TAG_OK, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
  }

  if (!ok) {
    MPI_Finalize();
    return 1;
  }

  if (rank == 0) {
    for (int dest = 1; dest < numprocs; dest++) {
      MPI_Send(&n, 1, MPI_INT, dest, TAG_N, MPI_COMM_WORLD);
      MPI_Send(&L, 1, MPI_CHAR, dest, TAG_L, MPI_COMM_WORLD);
    }
  } else {
    MPI_Recv(&n, 1, MPI_INT, 0, TAG_N, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    MPI_Recv(&L, 1, MPI_CHAR, 0, TAG_L, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
  }

  size_t len = (size_t)n;
  char *cadena = malloc(len * sizeof(char));
  int local_err = (cadena == NULL) ? 1 : 0;
  int global_err = local_err;

  /* Coordinacion punto a punto del resultado de malloc */
  if (rank == 0) {
    for (int src = 1; src < numprocs; src++) {
      int peer_err = 0;
      MPI_Recv(&peer_err, 1, MPI_INT, MPI_ANY_SOURCE, TAG_ERR,
               MPI_COMM_WORLD, MPI_STATUS_IGNORE);
      if (peer_err) {
        global_err = 1;
      }
    }
    for (int dest = 1; dest < numprocs; dest++) {
      MPI_Send(&global_err, 1, MPI_INT, dest, TAG_ERR_RESULT, MPI_COMM_WORLD);
    }
  } else {
    MPI_Send(&local_err, 1, MPI_INT, 0, TAG_ERR, MPI_COMM_WORLD);
    MPI_Recv(&global_err, 1, MPI_INT, 0, TAG_ERR_RESULT,
             MPI_COMM_WORLD, MPI_STATUS_IGNORE);
  }

  if (global_err != 0) {
    if (local_err) {
      fprintf(stderr, "Rank %d: error reservando memoria para %d bytes.\n", rank, n);
    }
    free(cadena);
    MPI_Finalize();
    return 1;
  }

  inicializaCadena(cadena, len);

  for (size_t i = (size_t)rank; i < len; i += (size_t)numprocs) {
    if (cadena[i] == L) {
      count++;
    }
  }

  if (rank == 0) {
    count_total = count;
    for (int src = 1; src < numprocs; src++) {
      int count_destino = 0;
      MPI_Recv(&count_destino, 1, MPI_INT, MPI_ANY_SOURCE, TAG_COUNT,
               MPI_COMM_WORLD, MPI_STATUS_IGNORE);
      count_total += count_destino;
    }
    printf("El numero de apariciones de la letra %c es %d\n", L, count_total);
  } else {
    MPI_Send(&count, 1, MPI_INT, 0, TAG_COUNT, MPI_COMM_WORLD);
  }

  free(cadena);
  MPI_Finalize();
  return 0;
}