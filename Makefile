CC      = gcc
CFLAGS  = -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -g -pthread -MMD -MP
LDFLAGS = -pthread

SRC = $(wildcard src/*.c src/common/*.c)
OBJ = $(SRC:src/%.c=build/%.o)
LIB = $(filter-out build/main.o,$(OBJ))
BIN = simulator

.PHONY: all clean test

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

build/%.o: src/%.c | build
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Testler: src altındaki main dışındaki tüm nesnelerle bağlanır
build/test_%: tests/test_%.c $(LIB) | build
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) $< $(LIB) -o $@ $(LDFLAGS)

test: build/test_buffer build/test_deadlock build/test_metrics
	./build/test_buffer
	./build/test_deadlock
	./build/test_metrics

build:
	mkdir -p build

clean:
	rm -rf build $(BIN)


.PHONY: experiments
experiments: all
	bash run_experiments.sh

-include $(OBJ:.o=.d)
