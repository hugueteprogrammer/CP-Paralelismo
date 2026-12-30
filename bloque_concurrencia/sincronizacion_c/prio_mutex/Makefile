CC = gcc
CFLAGS = -Wall -Wextra -pthread

TARGET = prueba #PARA EJECUTARLO SE PONE ./prueba EN LA TERMINAL DESDE LA CARPETA prio_mutex HABIENDO COMPILADO ANTES CON make

OBJS = prio_main.o prio_mutex.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

main.o: prio_main.c prio_mutex.h
	$(CC) $(CFLAGS) -c prio_main.c

prio_mutex.o: prio_mutex.c prio_mutex.h
	$(CC) $(CFLAGS) -c prio_mutex.c

clean:
	rm -f $(OBJS) $(TARGET)