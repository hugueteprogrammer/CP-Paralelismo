CC      = gcc
MPICC   = mpicc
ERLC    = erlc
CFLAGS  = -Wall -Wextra -O2

# --- Bloque I: Concurrencia ---
CONTADORES_DIR = bloque_concurrencia/contadores_pthreads
SINC_DIR       = bloque_concurrencia/sincronizacion_c
ERL_DIR        = bloque_concurrencia/paso_mensajes_erlang

CONTADORES_BINS = $(addprefix $(CONTADORES_DIR)/, E1 E2 E3 E4 E5)
SINC_SUBDIRS    = $(addprefix $(SINC_DIR)/, prio_mutex rec_mutex sem)
RW_OBJ          = $(SINC_DIR)/rw_mutex/rw_mutex.o
ERL_BEAMS       = $(addprefix $(ERL_DIR)/, queue.beam line.beam ring.beam)

# --- Bloque II: Paralelismo ---
CUENTA_DIR     = bloque_paralelismo/cuenta_letras
COLECTIVAS_DIR = bloque_paralelismo/colectivas
ADN_DIR        = bloque_paralelismo/adn_similarity

PARALELISMO_BINS = \
	$(CUENTA_DIR)/cuentaLetras \
	$(CUENTA_DIR)/cuentaLetras_MPI \
	$(COLECTIVAS_DIR)/cuentaLetras_MPI_colectivas \
	$(ADN_DIR)/similarity \
	$(ADN_DIR)/similarity_MPI

.PHONY: all concurrencia paralelismo contadores sincronizacion erlang \
	cuenta_letras colectivas adn_similarity clean help $(SINC_SUBDIRS)

all: concurrencia paralelismo

# =====================
# Bloque I: Concurrencia
# =====================
concurrencia: contadores sincronizacion erlang

contadores: $(CONTADORES_BINS)

$(CONTADORES_DIR)/%: $(CONTADORES_DIR)/%.c
	$(CC) $(CFLAGS) -pthread $< -o $@

sincronizacion: $(SINC_SUBDIRS) $(RW_OBJ)

$(SINC_SUBDIRS):
	$(MAKE) -C $@

$(RW_OBJ): $(SINC_DIR)/rw_mutex/rw_mutex.c $(SINC_DIR)/rw_mutex/rw_mutex.h
	$(CC) $(CFLAGS) -pthread -c $< -o $@

erlang: $(ERL_BEAMS)

$(ERL_DIR)/%.beam: $(ERL_DIR)/%.erl
	$(ERLC) -o $(ERL_DIR) $<

# =====================
# Bloque II: Paralelismo
# =====================
paralelismo: cuenta_letras colectivas adn_similarity

cuenta_letras: $(CUENTA_DIR)/cuentaLetras $(CUENTA_DIR)/cuentaLetras_MPI

$(CUENTA_DIR)/cuentaLetras: $(CUENTA_DIR)/cuentaLetras.c
	$(CC) $(CFLAGS) $< -o $@

$(CUENTA_DIR)/cuentaLetras_MPI: $(CUENTA_DIR)/cuentaLetras_MPI.c
	$(MPICC) $(CFLAGS) $< -o $@

colectivas: $(COLECTIVAS_DIR)/cuentaLetras_MPI_colectivas

$(COLECTIVAS_DIR)/cuentaLetras_MPI_colectivas: $(COLECTIVAS_DIR)/cuentaLetras_MPI_colectivas.c
	$(MPICC) $(CFLAGS) $< -o $@

adn_similarity: $(ADN_DIR)/similarity $(ADN_DIR)/similarity_MPI

$(ADN_DIR)/similarity: $(ADN_DIR)/similarity.c
	$(CC) $(CFLAGS) $< -o $@

$(ADN_DIR)/similarity_MPI: $(ADN_DIR)/similarity_MPI.c
	$(MPICC) $(CFLAGS) $< -o $@

# =====================
# Limpieza y ayuda
# =====================
clean:
	rm -f $(CONTADORES_BINS) $(PARALELISMO_BINS) $(RW_OBJ) $(ERL_BEAMS)
	rm -f $(CONTADORES_DIR)/a.out $(CUENTA_DIR)/a.out
	$(MAKE) -C $(SINC_DIR)/prio_mutex clean
	$(MAKE) -C $(SINC_DIR)/rec_mutex clean
	$(MAKE) -C $(SINC_DIR)/sem clean

help:
	@echo "Objetivos disponibles:"
	@echo "  make                 - Compila ambos bloques"
	@echo "  make concurrencia    - Compila contadores, sincronizacion y erlang"
	@echo "  make paralelismo     - Compila cuenta_letras, colectivas y adn_similarity"
	@echo "  make contadores      - Compila E1..E5 (Pthreads)"
	@echo "  make sincronizacion  - Delega en prio_mutex, rec_mutex, sem y compila rw_mutex.o"
	@echo "  make erlang          - Compila queue.erl, line.erl y ring.erl"
	@echo "  make cuenta_letras   - Compila cuentaLetras y cuentaLetras_MPI"
	@echo "  make colectivas      - Compila cuentaLetras_MPI_colectivas"
	@echo "  make adn_similarity  - Compila similarity y similarity_MPI"
	@echo "  make clean           - Elimina ejecutables, .o y .beam generados"