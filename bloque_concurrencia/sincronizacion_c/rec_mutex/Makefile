CC     = gcc
CFLAGS = -Wall -Wextra -Wpedantic -g -pthread

TARGET  = rec_main
SRCS    = rec_main.c rec_mutex.c
OBJS    = $(SRCS:.c=.o)
HEADERS = rec_mutex.h

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(CFLAGS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)