#include <errno.h>
#include <limits.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAG_BCAST  100
#define TAG_REDUCE 101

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

/* Broadcast propio en arbol binomial (misma firma que MPI_Bcast). */
int MPI_Binomial_Colectiva(void *data, int count, MPI_Datatype datatype,
                           int root, MPI_Comm comm) {
  int numprocs, rank;
  int error = MPI_Comm_size(comm, &numprocs);
  if (error != MPI_SUCCESS) {
    return error;
  }
  error = MPI_Comm_rank(comm, &rank);
  if (error != MPI_SUCCESS) {
    return error;
  }
  if (root < 0 || root >= numprocs) {
    return MPI_ERR_ROOT;
  }
  if (count < 0) {
    return MPI_ERR_COUNT;
  }
  if (count == 0 || numprocs == 1) {
    return MPI_SUCCESS;
  }
  if (data == NULL) {
    return MPI_ERR_BUFFER;
  }

  /* Rango virtual para admitir cualquier root (si root == 0, vrank == rank) */
  int vrank = (rank - root + numprocs) % numprocs;

  for (int i = 1; i < numprocs; i *= 2) {
    if (vrank < i) {
      int vdest = vrank + i;
      if (vdest < numprocs) {
        int dest = (vdest + root) % numprocs;
        error = MPI_Send(data, count, datatype, dest, TAG_BCAST, comm);
        if (error != MPI_SUCCESS) {
          return error;
        }
      }
    } else if (vrank < i * 2) {
      int vsrc = vrank - i;
      int src = (vsrc + root) % numprocs;
      error = MPI_Recv(data, count, datatype, src, TAG_BCAST, comm, MPI_STATUS_IGNORE);
      if (error != MPI_SUCCESS) {
        return error;
      }
    }
  }

  return MPI_SUCCESS;
}

/* Reduce propio en arbol plano (misma firma que MPI_Reduce; asume MPI_INT y MPI_SUM). */
int MPI_FlattreeColectiva(const void *sendbuf, void *recvbuf, int count,
                          MPI_Datatype datatype, MPI_Op op, int root, MPI_Comm comm) {
  int numprocs, rank;
  int error = MPI_Comm_size(comm, &numprocs);
  if (error != MPI_SUCCESS) {
    return error;
  }
  error = MPI_Comm_rank(comm, &rank);
  if (error != MPI_SUCCESS) {
    return error;
  }
  if (root < 0 || root >= numprocs) {
    return MPI_ERR_ROOT;
  }
  if (count < 0) {
    return MPI_ERR_COUNT;
  }
  if (datatype != MPI_INT) {
    return MPI_ERR_TYPE;
  }
  if (op != MPI_SUM) {
    return MPI_ERR_OP;
  }
  if (count == 0) {
    return MPI_SUCCESS;
  }
  if (sendbuf == NULL || (rank == root && recvbuf == NULL)) {
    return MPI_ERR_BUFFER;
  }

  if (rank == root) {
    const int *src = sendbuf;
    int *dst = recvbuf;
    memmove(dst, src, (size_t)count * sizeof(int));

    if (numprocs > 1) {
      int single_tmp = 0;
      int *tmp = (count == 1) ? &single_tmp : malloc((size_t)count * sizeof(int));
      if (tmp == NULL) {
        return MPI_ERR_NO_MEM;
      }

      for (int i = 1; i < numprocs; i++) {
        error = MPI_Recv(tmp, count, MPI_INT, MPI_ANY_SOURCE, TAG_REDUCE,
                         comm, MPI_STATUS_IGNORE);
        if (error != MPI_SUCCESS) {
          if (count > 1) {
            free(tmp);
          }
          return error;
        }
        for (int j = 0; j < count; j++) {
          dst[j] += tmp[j];
        }
      }

      if (count > 1) {
        free(tmp);
      }
    }
  } else {
    error = MPI_Send(sendbuf, count, MPI_INT, root, TAG_REDUCE, comm);
    if (error != MPI_SUCCESS) {
      return error;
    }
  }

  return MPI_SUCCESS;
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
  }

  MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
  if (!ok) {
    MPI_Finalize();
    return 1;
  }

  int rc = MPI_Binomial_Colectiva(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
  if (rc != MPI_SUCCESS) {
    fprintf(stderr, "Rank %d: error en MPI_Binomial_Colectiva(n) (%d).\n", rank, rc);
    MPI_Abort(MPI_COMM_WORLD, rc);
  }
  rc = MPI_Binomial_Colectiva(&L, 1, MPI_CHAR, 0, MPI_COMM_WORLD);
  if (rc != MPI_SUCCESS) {
    fprintf(stderr, "Rank %d: error en MPI_Binomial_Colectiva(L) (%d).\n", rank, rc);
    MPI_Abort(MPI_COMM_WORLD, rc);
  }

  size_t len = (size_t)n;
  char *cadena = malloc(len * sizeof(char));
  int local_err = (cadena == NULL) ? 1 : 0;
  int global_err = 0;

  MPI_Allreduce(&local_err, &global_err, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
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

  rc = MPI_FlattreeColectiva(&count, &count_total, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
  if (rc != MPI_SUCCESS) {
    fprintf(stderr, "Rank %d: error en MPI_FlattreeColectiva (%d).\n", rank, rc);
    free(cadena);
    MPI_Abort(MPI_COMM_WORLD, rc);
  }

  if (rank == 0) {
    printf("El numero de apariciones de la letra %c es %d\n", L, count_total);
  }

  free(cadena);
  MPI_Finalize();
  return 0;
}