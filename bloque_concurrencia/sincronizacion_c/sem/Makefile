CC     = gcc
CFLAGS = -Wall -Wextra -Wpedantic -pthread -g
LIBS   =
OBJS   = barber.o options.o sem.o
PROGS  = barber

.PHONY: all clean

all: $(PROGS)

barber.o: barber.c sem.h options.h
	$(CC) $(CFLAGS) -c barber.c

options.o: options.c options.h
	$(CC) $(CFLAGS) -c options.c

sem.o: sem.c sem.h
	$(CC) $(CFLAGS) -c sem.c

barber: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LIBS)

clean:
	rm -f $(PROGS) *.o *~