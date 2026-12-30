CC     = gcc
CFLAGS = -Wall -Wextra -Wpedantic -g -pthread

TARGET  = prueba
SRCS    = rw_main.c rw_mutex.c
OBJS    = $(SRCS:.c=.o)
HEADERS = rw_mutex.h

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(CFLAGS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)