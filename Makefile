CC      = gcc
CFLAGS  = -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -g -pthread -MMD -MP
LDFLAGS = -pthread

SRC = $(wildcard src/*.c)
OBJ = $(SRC:src/%.c=build/%.o)
BIN = simulator

.PHONY: all clean test

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

test: | build
	$(CC) $(CFLAGS) -MF build/test_buffer.d tests/test_buffer.c src/buffer.c src/logger.c -o build/test_buffer $(LDFLAGS)
	./build/test_buffer

build:
	mkdir -p build

clean:
	rm -rf build $(BIN)

-include $(OBJ:.o=.d)
