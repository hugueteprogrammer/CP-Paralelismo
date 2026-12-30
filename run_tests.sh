#!/usr/bin/env bash
set -uo pipefail

export LC_NUMERIC=C

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# Permite ubicar el script tanto en la raiz como en scripts/
if [[ -f "${SCRIPT_DIR}/Makefile" ]]; then
  REPO_ROOT="${SCRIPT_DIR}"
elif [[ -f "${SCRIPT_DIR}/../Makefile" ]]; then
  REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
else
  echo "Error: no se encontro el Makefile del repositorio." >&2
  exit 1
fi

SKIP_BUILD=0
SKIP_TSAN=0
SKIP_ADN=0
USE_COLOR=1
MPI_FLAGS="${MPI_FLAGS:-}"
CMD_TIMEOUT="${CMD_TIMEOUT:-30}"

usage() {
  cat <<EOF
Uso: $(basename "$0") [OPCIONES]

Bateria de pruebas automatizada para sync-and-scale:
  - Bloque I:  E1..E5, prio_mutex, rec_mutex, rw_mutex, sem/barber y Erlang (queue, line, ring)
  - Bloque II: cuentaLetras, cuentaLetras_MPI, cuentaLetras_MPI_colectivas, similarity y similarity_MPI
  - Sanitizers: ThreadSanitizer (con setarch -R) en E4, E5, prio_mutex, rec_mutex, rw_mutex y barber

Opciones:
  --quick        Omite ThreadSanitizer y adn_similarity (validacion rapida)
  --skip-build   No ejecuta 'make clean && make' al inicio
  --skip-tsan    Omite las comprobaciones con ThreadSanitizer
  --skip-adn     Omite similarity y similarity_MPI (~1.6-3.2 GiB RAM)
  --no-color     Desactiva colores ANSI en la salida
  -h, --help     Muestra esta ayuda

Variables de entorno:
  MPI_FLAGS      Flags extra para mpirun (ej. MPI_FLAGS="--oversubscribe")
  CMD_TIMEOUT    Timeout por prueba en segundos (default: 30)
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --quick)      SKIP_TSAN=1; SKIP_ADN=1 ;;
    --skip-build) SKIP_BUILD=1 ;;
    --skip-tsan)  SKIP_TSAN=1 ;;
    --skip-adn)   SKIP_ADN=1 ;;
    --no-color)   USE_COLOR=0 ;;
    -h|--help)    usage; exit 0 ;;
    *)
      echo "Opcion desconocida: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
  shift
done

if [[ "${USE_COLOR}" == "1" && -t 1 ]]; then
  C_GREEN='\033[0;32m'
  C_RED='\033[0;31m'
  C_YELLOW='\033[0;33m'
  C_BLUE='\033[0;34m'
  C_BOLD='\033[1m'
  C_RESET='\033[0m'
else
  C_GREEN='' C_RED='' C_YELLOW='' C_BLUE='' C_BOLD='' C_RESET=''
fi

PASS=0
FAIL=0
SKIP=0
FAILED_TESTS=()

TMPDIR_TESTS="$(mktemp -d)"
cleanup() {
  rm -rf "${TMPDIR_TESTS}"
}
trap cleanup EXIT

section() {
  printf "\n${C_BOLD}${C_BLUE}=== %s ===${C_RESET}\n" "$1"
}

pass() {
  PASS=$((PASS + 1))
  printf "  ${C_GREEN}[PASS]${C_RESET} %s\n" "$1"
}

fail() {
  FAIL=$((FAIL + 1))
  FAILED_TESTS+=("$1")
  printf "  ${C_RED}[FAIL]${C_RESET} %s\n" "$1"
  if [[ -n "${2:-}" ]]; then
    printf "         %s\n" "$2"
  fi
}

skip() {
  SKIP=$((SKIP + 1))
  printf "  ${C_YELLOW}[SKIP]${C_RESET} %s\n" "$1"
}

HAS_TIMEOUT=0
if command -v timeout >/dev/null 2>&1; then
  HAS_TIMEOUT=1
fi

run_cmd() {
  if [[ "${HAS_TIMEOUT}" == "1" ]]; then
    timeout "${CMD_TIMEOUT}" "$@"
  else
    "$@"
  fi
}

HAS_OPENMPI=0
if command -v mpirun >/dev/null 2>&1; then
  if mpirun --version 2>&1 | grep -qi "Open MPI"; then
    HAS_OPENMPI=1
  fi
fi

NPROC=1
if command -v nproc >/dev/null 2>&1; then
  NPROC="$(nproc)"
fi

MPI_BASE_ARGS=()
if [[ -n "${MPI_FLAGS}" ]]; then
  read -r -a MPI_BASE_ARGS <<< "${MPI_FLAGS}"
fi

mpi_run() {
  local np="$1"
  shift
  local args=("${MPI_BASE_ARGS[@]}")
  if [[ "${HAS_OPENMPI}" == "1" && "${np}" -gt "${NPROC}" ]]; then
    local has_oversub=0
    local tok
    for tok in "${args[@]+"${args[@]}"}"; do
      if [[ "${tok}" == "--oversubscribe" ]]; then
        has_oversub=1
        break
      fi
    done
    if [[ "${has_oversub}" == "0" ]]; then
      args+=("--oversubscribe")
    fi
  fi
  run_cmd mpirun "${args[@]}" -np "${np}" "$@"
}

# Ejecuta un binario compilado con -fsanitize=thread usando setarch -R si existe
run_tsan() {
  local name="$1"
  local bin="$2"
  shift 2

  local out rc
  if command -v setarch >/dev/null 2>&1; then
    out="$(run_cmd setarch "$(uname -m)" -R "${bin}" "$@" 2>&1)"
    rc=$?
  else
    out="$(run_cmd "${bin}" "$@" 2>&1)"
    rc=$?
  fi

  if printf '%s\n' "${out}" | grep -q "FATAL: ThreadSanitizer: unexpected memory mapping"; then
    skip "${name} (TSan incompatible con ASLR actual; prueba: sudo sysctl vm.mmap_rnd_bits=28)"
    return 0
  fi

  if [[ "${rc}" -ne 0 ]]; then
    fail "${name}" "exit=${rc}; salida: $(printf '%s' "${out}" | tail -n 5 | tr '\n' ' ')"
    return 1
  fi
  if printf '%s\n' "${out}" | grep -qE "WARNING: ThreadSanitizer:|SUMMARY: ThreadSanitizer:"; then
    fail "${name}" "TSan detecto incidencias: $(printf '%s' "${out}" | grep -m1 -E 'WARNING:|SUMMARY:')"
    return 1
  fi
  pass "${name}"
  return 0
}

# Comprobar soporte de ThreadSanitizer una sola vez
TSAN_AVAILABLE=0
if [[ "${SKIP_TSAN}" == "0" ]]; then
  cat > "${TMPDIR_TESTS}/tsan_probe.c" <<'EOF'
int main(void) { return 0; }
EOF
  if gcc -O1 -g -fsanitize=thread -pthread "${TMPDIR_TESTS}/tsan_probe.c" -o "${TMPDIR_TESTS}/tsan_probe" 2>/dev/null; then
    TSAN_AVAILABLE=1
  else
    skip "ThreadSanitizer no disponible en gcc (libtsan no instalado); se omiten pruebas TSan"
  fi
fi

# Directorios
CONT_DIR="${REPO_ROOT}/bloque_concurrencia/contadores_pthreads"
SINC_DIR="${REPO_ROOT}/bloque_concurrencia/sincronizacion_c"
ERL_DIR="${REPO_ROOT}/bloque_concurrencia/paso_mensajes_erlang"
CUENTA_DIR="${REPO_ROOT}/bloque_paralelismo/cuenta_letras"
COL_DIR="${REPO_ROOT}/bloque_paralelismo/colectivas"
ADN_DIR="${REPO_ROOT}/bloque_paralelismo/adn_similarity"

# ============================================================================
# 0. Compilacion limpia
# ============================================================================
if [[ "${SKIP_BUILD}" == "0" ]]; then
  section "0. Compilacion (make clean && make)"
  build_out="$(make -C "${REPO_ROOT}" clean all 2>&1)"
  build_rc=$?
  if [[ "${build_rc}" -ne 0 ]]; then
    fail "make clean && make" "exit=${build_rc}"
    printf '%s\n' "${build_out}"
    exit 1
  fi
  if printf '%s\n' "${build_out}" | grep -qi "warning:"; then
    fail "make sin warnings" "se detectaron warnings en la compilacion"
    printf '%s\n' "${build_out}" | grep -i "warning:"
  else
    pass "make clean && make sin errores ni warnings"
  fi
fi

# ============================================================================
# 1. Bloque I - Contadores Pthreads (E1..E5)
# ============================================================================
section "1. Bloque I - contadores_pthreads (E1..E5)"

for e in E1 E2 E3; do
  if [[ -x "${CONT_DIR}/${e}" ]]; then
    out="$(run_cmd "${CONT_DIR}/${e}" 2>&1)"
    rc=$?
    if [[ "${rc}" -eq 0 ]]; then
      pass "${e}: ejecucion completa (exit 0; carreras esperadas, sin TSan)"
    else
      fail "${e}: ejecucion completa" "exit=${rc}"
    fi
  else
    fail "${e}: ejecutable no encontrado" "${CONT_DIR}/${e}"
  fi
done

if [[ -x "${CONT_DIR}/E4" ]]; then
  out="$(run_cmd "${CONT_DIR}/E4" 2>&1)"
  rc=$?
  bad_sums="$(printf '%s\n' "${out}" | grep '^\[Monitor\]' | grep -v 'Suma: 0$' || true)"
  last_mon="$(printf '%s\n' "${out}" | grep '^\[Monitor\]' | tail -n 1 || true)"
  if [[ "${rc}" -ne 0 ]]; then
    fail "E4: invariante global Suma == 0" "exit=${rc}"
  elif [[ -n "${bad_sums}" ]]; then
    fail "E4: invariante global Suma == 0" "linea invalida: $(printf '%s' "${bad_sums}" | head -n 1)"
  elif ! printf '%s\n' "${out}" | grep -q '^a: 0 b: 0$'; then
    fail "E4: estado final a: 0 b: 0" "ultima linea: $(printf '%s' "${out}" | tail -n 1)"
  elif [[ -n "${last_mon}" ]] && ! printf '%s\n' "${last_mon}" | grep -q 'Activos: 0'; then
    fail "E4: ultimo monitor con Activos: 0" "${last_mon}"
  else
    pass "E4: invariante Suma: 0 en todo momento y cierre a: 0 b: 0"
  fi
else
  fail "E4: ejecutable no encontrado" "${CONT_DIR}/E4"
fi

if [[ -x "${CONT_DIR}/E5" ]]; then
  out="$(run_cmd "${CONT_DIR}/E5" 2>&1)"
  rc=$?
  last_mon="$(printf '%s\n' "${out}" | grep '^\[Monitor\]' | tail -n 1 || true)"
  if [[ "${rc}" -ne 0 ]]; then
    fail "E5: cierre exacto" "exit=${rc}"
  elif ! printf '%s\n' "${out}" | grep -q '^a: 0 b: 0$'; then
    fail "E5: cierre exacto" "ultima linea: $(printf '%s' "${out}" | tail -n 1)"
  elif [[ -n "${last_mon}" ]] && ! printf '%s\n' "${last_mon}" | grep -q 'Activos: 0.*Suma: 0$'; then
    fail "E5: ultimo monitor con Activos: 0 y Suma: 0" "${last_mon}"
  else
    pass "E5: cierre exacto (Activos: 0, Suma: 0, a: 0 b: 0)"
  fi
else
  fail "E5: ejecutable no encontrado" "${CONT_DIR}/E5"
fi

if [[ "${TSAN_AVAILABLE}" == "1" ]]; then
  for e in E4 E5; do
    if gcc -Wall -Wextra -O1 -g -fsanitize=thread -pthread "${CONT_DIR}/${e}.c" -o "${TMPDIR_TESTS}/${e}_tsan" 2>"${TMPDIR_TESTS}/${e}_tsan.err"; then
      run_tsan "${e} (ThreadSanitizer)" "${TMPDIR_TESTS}/${e}_tsan"
    else
      fail "${e} (compilacion TSan)" "$(tr '\n' ' ' < "${TMPDIR_TESTS}/${e}_tsan.err")"
    fi
  done
elif [[ "${SKIP_TSAN}" == "1" ]]; then
  skip "E4/E5 ThreadSanitizer (--skip-tsan / --quick)"
fi

# ============================================================================
# 2. Bloque I - Primitivas de sincronizacion en C
# ============================================================================
section "2. Bloque I - sincronizacion_c"

# --- prio_mutex ---
PRIO_BIN="${SINC_DIR}/prio_mutex/prueba"
if [[ -x "${PRIO_BIN}" ]]; then
  out="$(run_cmd "${PRIO_BIN}" 2>&1)"
  rc=$?
  if [[ "${rc}" -eq 0 ]] && printf '%s\n' "${out}" | grep -q 'orden: 0 -> 1 -> 2'; then
    pass "prio_mutex: API, exclusion mutua y orden 0 -> 1 -> 2"
  else
    fail "prio_mutex: ejecucion" "exit=${rc}; ultima linea: $(printf '%s' "${out}" | tail -n 1)"
  fi
else
  fail "prio_mutex: ejecutable no encontrado" "${PRIO_BIN}"
fi

if [[ "${TSAN_AVAILABLE}" == "1" ]]; then
  if gcc -Wall -Wextra -Wpedantic -O1 -g -fsanitize=thread -pthread \
      "${SINC_DIR}/prio_mutex/prio_main.c" "${SINC_DIR}/prio_mutex/prio_mutex.c" \
      -o "${TMPDIR_TESTS}/prio_tsan" 2>"${TMPDIR_TESTS}/prio_tsan.err"; then
    run_tsan "prio_mutex (ThreadSanitizer)" "${TMPDIR_TESTS}/prio_tsan"
  else
    fail "prio_mutex (compilacion TSan)" "$(tr '\n' ' ' < "${TMPDIR_TESTS}/prio_tsan.err")"
  fi
fi

# --- rec_mutex ---
REC_BIN="${SINC_DIR}/rec_mutex/prueba"
if [[ ! -x "${REC_BIN}" && -x "${SINC_DIR}/rec_mutex/rec_main" ]]; then
  REC_BIN="${SINC_DIR}/rec_mutex/rec_main"
fi
if [[ -x "${REC_BIN}" ]]; then
  out="$(run_cmd "${REC_BIN}" 2>&1)"
  rc=$?
  if [[ "${rc}" -eq 0 ]] \
     && printf '%s\n' "${out}" | grep -q 'Pruebas de API superadas' \
     && printf '%s\n' "${out}" | grep -q 'Permutacion y suma verificadas con exito'; then
    pass "rec_mutex: API, anidacion y permutacion concurrente"
  else
    fail "rec_mutex: ejecucion" "exit=${rc}; ultima linea: $(printf '%s' "${out}" | tail -n 1)"
  fi
else
  fail "rec_mutex: ejecutable no encontrado" "${SINC_DIR}/rec_mutex/prueba"
fi

if [[ "${TSAN_AVAILABLE}" == "1" ]]; then
  if gcc -Wall -Wextra -Wpedantic -O1 -g -fsanitize=thread -pthread \
      "${SINC_DIR}/rec_mutex/rec_main.c" "${SINC_DIR}/rec_mutex/rec_mutex.c" \
      -o "${TMPDIR_TESTS}/rec_tsan" 2>"${TMPDIR_TESTS}/rec_tsan.err"; then
    run_tsan "rec_mutex (ThreadSanitizer)" "${TMPDIR_TESTS}/rec_tsan"
  else
    fail "rec_mutex (compilacion TSan)" "$(tr '\n' ' ' < "${TMPDIR_TESTS}/rec_tsan.err")"
  fi
fi

# --- rw_mutex (harness temporal sobre rw_mutex.c) ---
cat > "${TMPDIR_TESTS}/rw_test.c" <<'EOF'
#define _POSIX_C_SOURCE 200809L

#include "rw_mutex.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#define N_READERS 6
#define N_WRITERS 4
#define N_ITER    25

static rw_mutex_t rwm;
static int valor = 0;

static pthread_mutex_t stats_mtx = PTHREAD_MUTEX_INITIALIZER;
static int activos_lectores = 0;
static int activo_escritor = 0;
static int max_lectores = 0;
static int error_prueba = 0;

static int test_api(void) {
    rw_mutex_t m;
    int ok = 1;

    if (rw_mutex_init(NULL) != -1 || rw_mutex_destroy(NULL) != -1
        || rw_mutex_readlock(NULL) != -1 || rw_mutex_writelock(NULL) != -1
        || rw_mutex_readunlock(NULL) != -1 || rw_mutex_writeunlock(NULL) != -1) {
        fprintf(stderr, "[ERROR] Fallo validacion de puntero NULL.\n");
        ok = 0;
    }
    if (rw_mutex_init(&m) != 0) {
        fprintf(stderr, "[ERROR] rw_mutex_init fallo.\n");
        return 0;
    }
    if (rw_mutex_readunlock(&m) != -1 || rw_mutex_writeunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] unlock en mutex libre no devolvio -1.\n");
        ok = 0;
    }
    if (rw_mutex_readlock(&m) != 0 || rw_mutex_readlock(&m) != 0) {
        fprintf(stderr, "[ERROR] readlock simultaneo fallo.\n");
        ok = 0;
    }
    if (rw_mutex_destroy(&m) != -1) {
        fprintf(stderr, "[ERROR] destroy permitido con lectores activos.\n");
        ok = 0;
    }
    if (rw_mutex_readunlock(&m) != 0 || rw_mutex_readunlock(&m) != 0
        || rw_mutex_readunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] secuencia readunlock invalida.\n");
        ok = 0;
    }
    if (rw_mutex_writelock(&m) != 0) {
        fprintf(stderr, "[ERROR] writelock fallo.\n");
        ok = 0;
    }
    if (rw_mutex_readunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] readunlock permitido durante escritura.\n");
        ok = 0;
    }
    if (rw_mutex_destroy(&m) != -1) {
        fprintf(stderr, "[ERROR] destroy permitido con escritor activo.\n");
        ok = 0;
    }
    if (rw_mutex_writeunlock(&m) != 0 || rw_mutex_writeunlock(&m) != -1) {
        fprintf(stderr, "[ERROR] secuencia writeunlock invalida.\n");
        ok = 0;
    }
    if (rw_mutex_destroy(&m) != 0) {
        fprintf(stderr, "[ERROR] rw_mutex_destroy fallo.\n");
        ok = 0;
    }
    return ok;
}

static void *lector(void *arg) {
    (void)arg;
    struct timespec inside = { .tv_sec = 0, .tv_nsec = 1000000L };
    struct timespec outside = { .tv_sec = 0, .tv_nsec = 500000L };

    for (int i = 0; i < N_ITER; i++) {
        rw_mutex_readlock(&rwm);

        pthread_mutex_lock(&stats_mtx);
        if (activo_escritor) error_prueba = 1;
        activos_lectores++;
        if (activos_lectores > max_lectores) max_lectores = activos_lectores;
        pthread_mutex_unlock(&stats_mtx);

        int local = valor;
        nanosleep(&inside, NULL);
        if (valor != local) {
            pthread_mutex_lock(&stats_mtx);
            error_prueba = 1;
            pthread_mutex_unlock(&stats_mtx);
        }

        pthread_mutex_lock(&stats_mtx);
        if (activo_escritor) error_prueba = 1;
        activos_lectores--;
        pthread_mutex_unlock(&stats_mtx);

        rw_mutex_readunlock(&rwm);
        nanosleep(&outside, NULL);
    }
    return NULL;
}

static void *escritor(void *arg) {
    (void)arg;
    struct timespec inside = { .tv_sec = 0, .tv_nsec = 1000000L };
    struct timespec outside = { .tv_sec = 0, .tv_nsec = 500000L };

    for (int i = 0; i < N_ITER; i++) {
        rw_mutex_writelock(&rwm);

        pthread_mutex_lock(&stats_mtx);
        if (activo_escritor || activos_lectores > 0) error_prueba = 1;
        activo_escritor = 1;
        pthread_mutex_unlock(&stats_mtx);

        int esperado = valor + 1;
        valor = esperado;
        nanosleep(&inside, NULL);
        if (valor != esperado) {
            pthread_mutex_lock(&stats_mtx);
            error_prueba = 1;
            pthread_mutex_unlock(&stats_mtx);
        }

        pthread_mutex_lock(&stats_mtx);
        if (activos_lectores > 0) error_prueba = 1;
        activo_escritor = 0;
        pthread_mutex_unlock(&stats_mtx);

        rw_mutex_writeunlock(&rwm);
        nanosleep(&outside, NULL);
    }
    return NULL;
}

int main(void) {
    if (!test_api()) return 1;
    if (rw_mutex_init(&rwm) != 0) return 1;

    pthread_t th_r[N_READERS], th_w[N_WRITERS];
    for (int i = 0; i < N_READERS; i++) {
        if (pthread_create(&th_r[i], NULL, lector, NULL) != 0) return 1;
    }
    for (int i = 0; i < N_WRITERS; i++) {
        if (pthread_create(&th_w[i], NULL, escritor, NULL) != 0) return 1;
    }
    for (int i = 0; i < N_READERS; i++) pthread_join(th_r[i], NULL);
    for (int i = 0; i < N_WRITERS; i++) pthread_join(th_w[i], NULL);

    if (rw_mutex_destroy(&rwm) != 0) return 1;
    if (error_prueba || valor != N_WRITERS * N_ITER || max_lectores < 1) {
        fprintf(stderr, "error=%d valor=%d max_lectores=%d\n",
                error_prueba, valor, max_lectores);
        return 1;
    }
    printf("OK valor=%d max_lectores=%d\n", valor, max_lectores);
    return 0;
}
EOF

if gcc -Wall -Wextra -Wpedantic -O2 -pthread -I"${SINC_DIR}/rw_mutex" \
    "${TMPDIR_TESTS}/rw_test.c" "${SINC_DIR}/rw_mutex/rw_mutex.c" \
    -o "${TMPDIR_TESTS}/rw_test" 2>"${TMPDIR_TESTS}/rw_test.err"; then
  out="$(run_cmd "${TMPDIR_TESTS}/rw_test" 2>&1)"
  rc=$?
  if [[ "${rc}" -eq 0 ]]; then
    pass "rw_mutex: API (incl. NULL), lectores concurrentes y escrituras exclusivas (${out})"
  else
    fail "rw_mutex: ejecucion" "exit=${rc}; salida: ${out}"
  fi
else
  fail "rw_mutex: compilacion harness" "$(tr '\n' ' ' < "${TMPDIR_TESTS}/rw_test.err")"
fi

if [[ "${TSAN_AVAILABLE}" == "1" ]]; then
  if gcc -Wall -Wextra -Wpedantic -O1 -g -fsanitize=thread -pthread -I"${SINC_DIR}/rw_mutex" \
      "${TMPDIR_TESTS}/rw_test.c" "${SINC_DIR}/rw_mutex/rw_mutex.c" \
      -o "${TMPDIR_TESTS}/rw_tsan" 2>"${TMPDIR_TESTS}/rw_tsan.err"; then
    run_tsan "rw_mutex (ThreadSanitizer)" "${TMPDIR_TESTS}/rw_tsan"
  else
    fail "rw_mutex (compilacion TSan)" "$(tr '\n' ' ' < "${TMPDIR_TESTS}/rw_tsan.err")"
  fi
fi

# --- sem / barber ---
BARBER_BIN="${SINC_DIR}/sem/barber"
if [[ -x "${BARBER_BIN}" ]]; then
  check_barber_arg() {
    local label="$1"
    local expected_rc="$2"
    shift 2
    run_cmd "${BARBER_BIN}" "$@" >/dev/null 2>&1
    local rc=$?
    if [[ "${rc}" -eq "${expected_rc}" ]]; then
      pass "barber args: ${label} (exit ${rc})"
    else
      fail "barber args: ${label}" "esperado exit=${expected_rc}, obtenido=${rc}"
    fi
  }

  check_barber_arg "-h" 0 -h
  check_barber_arg "-b abc" 3 -b abc
  check_barber_arg "-b 0" 3 -b 0
  check_barber_arg "-c -1" 3 -c -1
  check_barber_arg "-t -5" 3 -t -5
  check_barber_arg "-t 12abc" 3 -t 12abc
  check_barber_arg "argumento posicional extra" 2 extra
  check_barber_arg "opcion desconocida -z" 1 -z

  check_barber_run() {
    local label="$1"
    local b="$2" c="$3" t="$4"
    local out rc entrando atendidos cortados se_van
    out="$(run_cmd "${BARBER_BIN}" -b "${b}" -c "${c}" -t "${t}" 2>&1)"
    rc=$?
    entrando="$(printf '%s\n' "${out}" | grep -c 'entrando a la barbería' || true)"
    atendidos="$(printf '%s\n' "${out}" | grep -c 'siendo atendido' || true)"
    cortados="$(printf '%s\n' "${out}" | grep -c 'atendiendo a un cliente' || true)"
    se_van="$(printf '%s\n' "${out}" | grep -c 'se va, la barbería está llena' || true)"
    if [[ "${rc}" -eq 0 ]] \
       && [[ $((atendidos + se_van)) -eq "${c}" ]] \
       && [[ "${entrando}" -eq "${atendidos}" ]] \
       && [[ "${cortados}" -eq "${atendidos}" ]] \
       && printf '%s\n' "${out}" | grep -q 'Cerrando la barbería'; then
      pass "barber (${label}): ${atendidos} atendidos, ${se_van} se fueron (total=${c})"
    else
      fail "barber (${label})" "exit=${rc} entrando=${entrando} atendidos=${atendidos} cortados=${cortados} se_van=${se_van}"
    fi
  }

  check_barber_run "b=3 c=60 t=10" 3 60 10
  check_barber_run "b=1 c=5 t=0" 1 5 0
else
  fail "barber: ejecutable no encontrado" "${BARBER_BIN}"
fi

if [[ "${TSAN_AVAILABLE}" == "1" ]]; then
  if gcc -Wall -Wextra -Wpedantic -O1 -g -fsanitize=thread -pthread \
      "${SINC_DIR}/sem/barber.c" "${SINC_DIR}/sem/options.c" "${SINC_DIR}/sem/sem.c" \
      -o "${TMPDIR_TESTS}/barber_tsan" 2>"${TMPDIR_TESTS}/barber_tsan.err"; then
    run_tsan "barber (ThreadSanitizer)" "${TMPDIR_TESTS}/barber_tsan" -b 3 -c 60 -t 10
  else
    fail "barber (compilacion TSan)" "$(tr '\n' ' ' < "${TMPDIR_TESTS}/barber_tsan.err")"
  fi
fi

# ============================================================================
# 3. Bloque I - Paso de mensajes en Erlang
# ============================================================================
section "3. Bloque I - paso_mensajes_erlang"

if command -v erl >/dev/null 2>&1; then
  # queue.erl (desfijar stdlib dentro de la VM efimera para cargar queue.beam propio)
  if [[ -f "${ERL_DIR}/queue.beam" ]]; then
    erl_out="$(cd "${ERL_DIR}" && run_cmd erl -noshell -eval '
      code:unstick_dir(code:lib_dir(stdlib, ebin)),
      {module, queue} = code:load_abs(filename:absname("queue")),
      Q0 = queue:empty(),
      empty = queue:remove(Q0),
      Q1 = queue:insert(queue:insert(queue:insert(Q0, 1), 2), 3),
      {ok, 1, Q2} = queue:remove(Q1),
      {ok, 2, Q3} = queue:remove(Q2),
      {ok, 3, Q4} = queue:remove(Q3),
      empty = queue:remove(Q4),
      Qa = queue:insert(queue:insert(Q0, a), b),
      {ok, a, Qb} = queue:remove(Qa),
      Qc = queue:insert(queue:insert(Qb, c), d),
      {ok, b, Qd} = queue:remove(Qc),
      {ok, c, Qe} = queue:remove(Qd),
      {ok, d, Qf} = queue:remove(Qe),
      empty = queue:remove(Qf),
      io:format("QUEUE_OK~n"),
      halt(0).
    ' 2>&1)"
    rc=$?
    if [[ "${rc}" -eq 0 ]] && printf '%s\n' "${erl_out}" | grep -q '^QUEUE_OK$'; then
      pass "queue.erl: empty/insert/remove y casos intercalados FIFO"
    else
      fail "queue.erl" "exit=${rc}; salida: $(printf '%s' "${erl_out}" | tail -n 5 | tr '\n' ' ')"
    fi
  else
    fail "queue.beam no encontrado" "${ERL_DIR}/queue.beam"
  fi

  # Aislar line.beam y ring.beam para evitar que queue.beam sombree al queue de OTP stdlib
  ERL_ISOLATED="${TMPDIR_TESTS}/erl_mods"
  mkdir -p "${ERL_ISOLATED}"
  cp -f "${ERL_DIR}/line.beam" "${ERL_DIR}/ring.beam" "${ERL_ISOLATED}/" 2>/dev/null || true

  # line.erl
  if [[ -f "${ERL_DIR}/line.beam" ]]; then
    line_out="$(run_cmd erl -noshell -pa "${ERL_ISOLATED}" -eval '
      P1 = line:start(3),
      Ref1 = monitor(process, P1),
      line:send(P1, hello),
      timer:sleep(100),
      line:stop(P1),
      receive {_, Ref1, process, P1, _} -> ok after 1000 -> halt(2) end,
      timer:sleep(100),

      P2 = line:start(3),
      Ref2 = monitor(process, P2),
      line:bounce(P2, hi, 6),
      timer:sleep(120),
      line:stop(P2),
      receive {_, Ref2, process, P2, _} -> ok after 1000 -> halt(3) end,
      timer:sleep(100),

      P3 = line:start(1),
      Ref3 = monitor(process, P3),
      line:bounce(P3, solo, 3),
      timer:sleep(100),
      line:stop(P3),
      receive {_, Ref3, process, P3, _} -> ok after 1000 -> halt(4) end,
      timer:sleep(100),

      P4 = line:start(3),
      Ref4 = monitor(process, P4),
      line:bounce(P4, nope, 0),
      timer:sleep(100),
      line:stop(P4),
      receive {_, Ref4, process, P4, _} -> ok after 1000 -> halt(5) end,
      timer:sleep(100),

      GuardOk = try line:start(0), false catch error:function_clause -> true end,
      if GuardOk -> io:format("LINE_GUARD_OK~n"); true -> halt(6) end,
      halt(0).
    ' 2>&1)"
    rc=$?

    send_seq="$(printf '%s\n' "${line_out}" | grep 'received message hello$' | awk '{print $1}' | paste -sd',' -)"
    bounce_seq="$(printf '%s\n' "${line_out}" | grep 'received message hi$' | awk '{print $1}' | paste -sd',' -)"
    solo_cnt="$(printf '%s\n' "${line_out}" | grep -c '^0 received message solo$' || true)"
    nope_cnt="$(printf '%s\n' "${line_out}" | grep -c 'received message nope$' || true)"
    stop_cnt="$(printf '%s\n' "${line_out}" | grep -c 'stopping$' || true)"

    if [[ "${rc}" -eq 0 ]] \
       && [[ "${send_seq}" == "0,1,2" ]] \
       && [[ "${bounce_seq}" == "0,1,2,1,0,1" ]] \
       && [[ "${solo_cnt}" -eq 3 ]] \
       && [[ "${nope_cnt}" -eq 0 ]] \
       && [[ "${stop_cnt}" -ge 10 ]] \
       && printf '%s\n' "${line_out}" | grep -q '^LINE_GUARD_OK$'; then
      pass "line.erl: send, bounce (N=3 y N=1), Times=0, stop y guarda start(0)"
    else
      fail "line.erl" "exit=${rc} send=${send_seq} bounce=${bounce_seq} solo=${solo_cnt} nope=${nope_cnt} stop=${stop_cnt}"
    fi
  else
    fail "line.beam no encontrado" "${ERL_DIR}/line.beam"
  fi

  # ring.erl
  if [[ -f "${ERL_DIR}/ring.beam" ]]; then
    ring_out="$(run_cmd erl -noshell -pa "${ERL_ISOLATED}" -eval '
      Exports = ring:module_info(exports),
      NoLeak = (not lists:member({first_node, 1}, Exports))
           andalso (not lists:member({init_ring, 3}, Exports))
           andalso lists:member({start, 1}, Exports)
           andalso lists:member({send, 3}, Exports)
           andalso lists:member({stop, 1}, Exports),
      if NoLeak -> io:format("RING_API_OK~n"); true -> halt(10) end,

      R1 = ring:start(3),
      Ref1 = monitor(process, R1),
      ring:send(R1, 5, hola),
      timer:sleep(120),
      ring:stop(R1),
      receive {_, Ref1, process, R1, _} -> ok after 1000 -> halt(2) end,
      timer:sleep(100),

      R2 = ring:start(1),
      Ref2 = monitor(process, R2),
      ring:send(R2, 3, uno),
      timer:sleep(100),
      ring:stop(R2),
      receive {_, Ref2, process, R2, _} -> ok after 1000 -> halt(3) end,
      timer:sleep(100),

      R3 = ring:start(3),
      Ref3 = monitor(process, R3),
      ring:send(R3, -1, neg),
      timer:sleep(100),
      ring:stop(R3),
      receive {_, Ref3, process, R3, _} -> ok after 1000 -> halt(4) end,
      timer:sleep(100),

      GuardOk = try ring:start(0), false catch error:function_clause -> true end,
      if GuardOk -> io:format("RING_GUARD_OK~n"); true -> halt(5) end,
      halt(0).
    ' 2>&1)"
    rc=$?

    expected_hola=$'0 receiving message hola with 4 left\n1 receiving message hola with 3 left\n2 receiving message hola with 2 left\n0 receiving message hola with 1 left\n1 receiving message hola with 0 left'
    actual_hola="$(printf '%s\n' "${ring_out}" | grep 'receiving message hola' || true)"
    expected_uno=$'0 receiving message uno with 2 left\n0 receiving message uno with 1 left\n0 receiving message uno with 0 left'
    actual_uno="$(printf '%s\n' "${ring_out}" | grep 'receiving message uno' || true)"
    neg_cnt="$(printf '%s\n' "${ring_out}" | grep -c 'receiving message neg' || true)"

    if [[ "${rc}" -eq 0 ]] \
       && printf '%s\n' "${ring_out}" | grep -q '^RING_API_OK$' \
       && printf '%s\n' "${ring_out}" | grep -q '^RING_GUARD_OK$' \
       && [[ "${actual_hola}" == "${expected_hola}" ]] \
       && [[ "${actual_uno}" == "${expected_uno}" ]] \
       && [[ "${neg_cnt}" -eq 0 ]]; then
      pass "ring.erl: API exportada, N=3, N=1, N=-1 y guarda start(0)"
    else
      fail "ring.erl" "exit=${rc} neg=${neg_cnt} salida: $(printf '%s' "${ring_out}" | tail -n 6 | tr '\n' ' ')"
    fi
  else
    fail "ring.beam no encontrado" "${ERL_DIR}/ring.beam"
  fi
else
  skip "erl no disponible; se omiten pruebas de Erlang"
fi

# ============================================================================
# 4. Bloque II - cuentaLetras (secuencial)
# ============================================================================
section "4. Bloque II - cuentaLetras (secuencial)"

CL_SEQ="${CUENTA_DIR}/cuentaLetras"
if [[ -x "${CL_SEQ}" ]]; then
  check_cl_err() {
    local label="$1"
    shift
    run_cmd "${CL_SEQ}" "$@" >/dev/null 2>&1
    local rc=$?
    if [[ "${rc}" -ne 0 ]]; then
      pass "cuentaLetras error (${label})"
    else
      fail "cuentaLetras error (${label})" "esperado exit!=0, obtenido 0"
    fi
  }

  check_cl_err "sin args"
  check_cl_err "1 arg" 100
  check_cl_err "4 args" 100 A extra
  check_cl_err "n negativo" -5 A
  check_cl_err "n cero" 0 A
  check_cl_err "n no numerico" abc A
  check_cl_err "n > INT_MAX" 2147483648 A
  check_cl_err "base invalida X" 100 X
  check_cl_err "base multi-char AA" 100 AA
  check_cl_err "base vacia" 100 ""

  check_cl_ok() {
    local n="$1" base="$2" expected="$3"
    local out rc
    out="$(run_cmd "${CL_SEQ}" "${n}" "${base}" 2>&1)"
    rc=$?
    if [[ "${rc}" -eq 0 && "${out}" == "El numero de apariciones de la letra ${base} es ${expected}" ]]; then
      pass "cuentaLetras (${n}, ${base}) == ${expected}"
    else
      fail "cuentaLetras (${n}, ${base})" "exit=${rc}; salida='${out}'"
    fi
  }

  check_cl_ok 1000000 A 500000
  check_cl_ok 1000000 C 250000
  check_cl_ok 1000000 G 150000
  check_cl_ok 1000000 T 100000
  check_cl_ok 10 A 5
  check_cl_ok 10 C 2
  check_cl_ok 10 G 2
  check_cl_ok 10 T 1
  check_cl_ok 1 A 0
  check_cl_ok 1 T 1
else
  fail "cuentaLetras: ejecutable no encontrado" "${CL_SEQ}"
fi

# ============================================================================
# 5. Bloque II - cuentaLetras_MPI (P2P) y cuentaLetras_MPI_colectivas
# ============================================================================
check_mpi_cl_suite() {
  local name="$1"
  local bin="$2"
  shift 2
  local np_values=("$@")

  if [[ ! -x "${bin}" ]]; then
    fail "${name}: ejecutable no encontrado" "${bin}"
    return
  fi

  # Casos de error: salida distinta de 0 y mensaje impreso una sola vez
  local err_case label
  for err_case in "sin args|" "n negativo|-5 A" "base invalida|100 X" "n no numerico|abc A" "base multi-char|100 AA"; do
    label="${err_case%%|*}"
    local argstr="${err_case#*|}"
    local err_args=()
    if [[ -n "${argstr}" ]]; then
      read -r -a err_args <<< "${argstr}"
    fi
    local out rc msg_cnt
    out="$(mpi_run 4 "${bin}" "${err_args[@]+"${err_args[@]}"}" 2>&1)"
    rc=$?
    msg_cnt="$(printf '%s\n' "${out}" | grep -Ec '^(Numero incorrecto de parametros|Error:)' || true)"
    if [[ "${rc}" -ne 0 && "${msg_cnt}" -eq 1 ]]; then
      pass "${name} error (${label}, np=4): exit!=0 y mensaje unico"
    else
      fail "${name} error (${label}, np=4)" "exit=${rc} mensajes=${msg_cnt}"
    fi
  done

  # Casos validos (potencias de 2, impares, np=1, n=1 y n primo frente a secuencial)
  local np base expected out rc
  for np in "${np_values[@]}"; do
    for pair in "A:500000" "C:250000" "G:150000" "T:100000"; do
      base="${pair%%:*}"
      expected="${pair#*:}"
      out="$(mpi_run "${np}" "${bin}" 1000000 "${base}" 2>&1)"
      rc=$?
      if [[ "${rc}" -eq 0 ]] && printf '%s\n' "${out}" | grep -qx "El numero de apariciones de la letra ${base} es ${expected}"; then
        pass "${name} (np=${np}, 1000000, ${base}) == ${expected}"
      else
        fail "${name} (np=${np}, 1000000, ${base})" "exit=${rc}; salida='$(printf '%s' "${out}" | tail -n 2 | tr '\n' ' ')'"
      fi
    done
  done

  # n=1000003 (no divisible) comparado con secuencial
  if [[ -x "${CL_SEQ}" ]]; then
    for base in A C G T; do
      local seq_line
      seq_line="$(run_cmd "${CL_SEQ}" 1000003 "${base}")"
      out="$(mpi_run 5 "${bin}" 1000003 "${base}" 2>&1)"
      rc=$?
      if [[ "${rc}" -eq 0 ]] && printf '%s\n' "${out}" | grep -qxF "${seq_line}"; then
        pass "${name} (np=5, 1000003, ${base}) coincide con secuencial"
      else
        fail "${name} (np=5, 1000003, ${base})" "esperado='${seq_line}' exit=${rc}"
      fi
    done
  fi

  # Edge case: mas procesos que caracteres (np=4, n=1)
  out="$(mpi_run 4 "${bin}" 1 T 2>&1)"
  rc=$?
  if [[ "${rc}" -eq 0 ]] && printf '%s\n' "${out}" | grep -qx "El numero de apariciones de la letra T es 1"; then
    pass "${name} (np=4, n=1, T) == 1"
  else
    fail "${name} (np=4, n=1, T)" "exit=${rc}"
  fi
}

section "5. Bloque II - cuentaLetras_MPI (P2P)"
if command -v mpirun >/dev/null 2>&1; then
  check_mpi_cl_suite "cuentaLetras_MPI" "${CUENTA_DIR}/cuentaLetras_MPI" 1 2 4 5
else
  skip "mpirun no disponible; se omite cuentaLetras_MPI"
fi

section "6. Bloque II - cuentaLetras_MPI_colectivas"
if command -v mpirun >/dev/null 2>&1; then
  check_mpi_cl_suite "cuentaLetras_MPI_colectivas" "${COL_DIR}/cuentaLetras_MPI_colectivas" 1 3 4 5 8
else
  skip "mpirun no disponible; se omite cuentaLetras_MPI_colectivas"
fi

# ============================================================================
# 7. Bloque II - adn_similarity (similarity y similarity_MPI)
# ============================================================================
section "7. Bloque II - adn_similarity"

if [[ "${SKIP_ADN}" == "1" ]]; then
  skip "adn_similarity omitido (--skip-adn / --quick)"
elif ! command -v mpirun >/dev/null 2>&1; then
  skip "mpirun no disponible; se omite similarity_MPI"
else
  if gcc -Wall -Wextra -Wpedantic -O2 -DDEBUG=1 "${ADN_DIR}/similarity.c" -o "${TMPDIR_TESTS}/sim_chk" 2>"${TMPDIR_TESTS}/sim_chk.err" \
     && mpicc -Wall -Wextra -Wpedantic -O2 -DDEBUG=1 "${ADN_DIR}/similarity_MPI.c" -o "${TMPDIR_TESTS}/sim_mpi_chk" 2>"${TMPDIR_TESTS}/sim_mpi_chk.err"; then

    seq_chk_out="$(run_cmd "${TMPDIR_TESTS}/sim_chk" 2>&1)"
    rc=$?
    seq_chk="$(printf '%s\n' "${seq_chk_out}" | awk '/^Checksum:/ { print $2; exit }')"
    if [[ "${rc}" -eq 0 && "${seq_chk}" == "375996785" ]]; then
      pass "similarity (DEBUG=1): Checksum == ${seq_chk}"
    else
      fail "similarity (DEBUG=1)" "exit=${rc} checksum='${seq_chk}' (esperado 375996785)"
    fi

    for np in 1 2 3 4; do
      mpi_chk_out="$(mpi_run "${np}" "${TMPDIR_TESTS}/sim_mpi_chk" 2>&1)"
      rc=$?
      mpi_chk="$(printf '%s\n' "${mpi_chk_out}" | awk '/^Checksum:/ { print $2; exit }')"
      if [[ "${rc}" -eq 0 && "${mpi_chk}" == "${seq_chk}" ]]; then
        pass "similarity_MPI (DEBUG=1, np=${np}): Checksum == ${mpi_chk}"
      else
        fail "similarity_MPI (DEBUG=1, np=${np})" "exit=${rc} checksum='${mpi_chk}' (esperado '${seq_chk}')"
      fi
    done
  else
    fail "adn_similarity (compilacion DEBUG=1)" "$(cat "${TMPDIR_TESTS}/sim_chk.err" "${TMPDIR_TESTS}/sim_mpi_chk.err" | tr '\n' ' ')"
  fi

  # Verificar formato de salida DEBUG=0
  if [[ -x "${ADN_DIR}/similarity" ]]; then
    out="$(run_cmd "${ADN_DIR}/similarity" 2>&1)"
    rc=$?
    if [[ "${rc}" -eq 0 ]] && printf '%s\n' "${out}" | grep -qE '^Time \(seconds\) = [0-9]+\.[0-9]+$'; then
      pass "similarity (DEBUG=0): formato de tiempo correcto"
    else
      fail "similarity (DEBUG=0)" "exit=${rc}; salida='${out}'"
    fi
  else
    fail "similarity: ejecutable no encontrado" "${ADN_DIR}/similarity"
  fi

  if [[ -x "${ADN_DIR}/similarity_MPI" ]]; then
    out="$(mpi_run 3 "${ADN_DIR}/similarity_MPI" 2>&1)"
    rc=$?
    rank_seq="$(printf '%s\n' "${out}" | grep '^Rank ' | awk '{print $2}' | tr -d ':' | paste -sd',' -)"
    if [[ "${rc}" -eq 0 ]] \
       && [[ "${rank_seq}" == "0,1,2" ]] \
       && printf '%s\n' "${out}" | grep -qE '^Time \(seconds\) = [0-9]+\.[0-9]+$'; then
      pass "similarity_MPI (DEBUG=0, np=3): ranks ordenados (0,1,2) y tiempo valido"
    else
      fail "similarity_MPI (DEBUG=0, np=3)" "exit=${rc} ranks='${rank_seq}'"
    fi
  else
    fail "similarity_MPI: ejecutable no encontrado" "${ADN_DIR}/similarity_MPI"
  fi
fi

# ============================================================================
# Resumen final
# ============================================================================
TOTAL=$((PASS + FAIL + SKIP))
printf "\n${C_BOLD}=== Resumen: %d OK | %d FAIL | %d SKIP (total %d) ===${C_RESET}\n" \
  "${PASS}" "${FAIL}" "${SKIP}" "${TOTAL}"

if [[ "${FAIL}" -gt 0 ]]; then
  printf "${C_RED}Pruebas fallidas:${C_RESET}\n"
  for t in "${FAILED_TESTS[@]}"; do
    printf "  - %s\n" "${t}"
  done
  exit 1
fi
exit 0
