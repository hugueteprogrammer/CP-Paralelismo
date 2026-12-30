CC     = gcc
CFLAGS = -Wall -Wextra -Wpedantic -pthread

TARGET = prueba
OBJS   = prio_main.o prio_mutex.o

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

prio_main.o: prio_main.c prio_mutex.h
	$(CC) $(CFLAGS) -c prio_main.c

prio_mutex.o: prio_mutex.c prio_mutex.h
	$(CC) $(CFLAGS) -c prio_mutex.c

clean:
	rm -f $(OBJS) $(TARGET)