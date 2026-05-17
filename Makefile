CC := gcc
CFLAGS := -Wall -Wextra -std=c11 -Iinclude
TARGET := uart-act-monitor
SRCS := src/main.c src/uart.c

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SRCS) include/uart.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

clean:
	rm -f $(TARGET)

run: all
	./$(TARGET) $(ARGS)
