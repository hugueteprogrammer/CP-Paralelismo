#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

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
  if (argc != 3) {
    fprintf(stderr,
            "Numero incorrecto de parametros\n"
            "La sintaxis debe ser: program n L\n"
            "  program es el nombre del ejecutable\n"
            "  n es el tamaño de la cadena a generar (1..%d)\n"
            "  L es la letra de la que se quiere contar apariciones (A, C, G o T)\n",
            INT_MAX);
    return 1;
  }

  int n = 0;
  char L = '\0';

  if (!parse_positive_int(argv[1], &n)) {
    fprintf(stderr, "Error: '%s' no es un tamaño valido (1..%d).\n", argv[1], INT_MAX);
    return 1;
  }
  if (!parse_base(argv[2], &L)) {
    fprintf(stderr, "Error: '%s' no es una base valida (A, C, G o T).\n", argv[2]);
    return 1;
  }

  size_t len = (size_t)n;
  char *cadena = malloc(len * sizeof(char));
  if (cadena == NULL) {
    fprintf(stderr, "Error reservando memoria para %d bytes.\n", n);
    return 1;
  }

  inicializaCadena(cadena, len);

  int count = 0;
  for (size_t i = 0; i < len; i++) {
    if (cadena[i] == L) {
      count++;
    }
  }

  printf("El numero de apariciones de la letra %c es %d\n", L, count);
  free(cadena);
  return 0;
}