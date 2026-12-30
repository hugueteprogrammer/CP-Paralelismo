#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

#ifndef DEBUG
#define DEBUG 0 /* 0: solo tiempo, 1: checksum, 2: imprimir resultados */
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

int main(void) {
  size_t total_bases = (size_t)M * (size_t)N;
  int *data1 = malloc(total_bases * sizeof(int));
  int *data2 = malloc(total_bases * sizeof(int));
  int *result = malloc((size_t)M * sizeof(int));

  if (data1 == NULL || data2 == NULL || result == NULL) {
    fprintf(stderr, "Error reservando memoria (se requieren ~%.2f MiB).\n",
            (double)(2 * total_bases + (size_t)M) * sizeof(int) / (1024.0 * 1024.0));
    free(data1);
    free(data2);
    free(result);
    return 1;
  }

  /* Initialize Matrices */
  for (int i = 0; i < M; i++) {
    size_t row = (size_t)i * (size_t)N;
    for (int j = 0; j < N; j++) {
      /* random with 20% gap proportion */
      data1[row + (size_t)j] = fast_rand();
      data2[row + (size_t)j] = fast_rand();
    }
  }

  struct timeval tv1, tv2;
  gettimeofday(&tv1, NULL);

  for (int i = 0; i < M; i++) {
    size_t row = (size_t)i * (size_t)N;
    int sum = 0;
    for (int j = 0; j < N; j++) {
      sum += base_distance(data1[row + (size_t)j], data2[row + (size_t)j]);
    }
    result[i] = sum;
  }

  gettimeofday(&tv2, NULL);

  double elapsed = (double)(tv2.tv_sec - tv1.tv_sec)
                 + (double)(tv2.tv_usec - tv1.tv_usec) / 1e6;

  /* Display result */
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
    printf("Time (seconds) = %lf\n", elapsed);
  }

  free(data1);
  free(data2);
  free(result);

  return 0;
}