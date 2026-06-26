CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -Iinclude
LDFLAGS = -lm

SRC = $(wildcard src/*.c)
OBJ = $(SRC:.c=.o)
TEST_SRC = $(wildcard tests/*.c)
TEST_BIN = $(TEST_SRC:.c=.test)
EXAMPLE_SRC = $(wildcard examples/*.c)
EXAMPLE_BIN = $(EXAMPLE_SRC:.c=.example)
DEMO_SRC = $(wildcard demos/*.c)
DEMO_BIN = $(DEMO_SRC:.c=.demo)
BENCH_SRC = $(wildcard benches/*.c)
BENCH_BIN = $(BENCH_SRC:.c=.bench)

.PHONY: all test examples demos bench clean

all: test examples

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

tests/%.test: tests/%.c $(OBJ)
	$(CC) $(CFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

examples/%.example: examples/%.c $(OBJ)
	$(CC) $(CFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

demos/%.demo: demos/%.c $(OBJ)
	$(CC) $(CFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

benches/%.bench: benches/%.c $(OBJ)
	$(CC) $(CFLAGS) $< $(OBJ) $(LDFLAGS) -o $@

test: $(OBJ) $(TEST_BIN)
	@echo "=== Running Tests ==="
	@for t in $(TEST_BIN); do ./$$t || exit 1; done
	@echo "=== All Tests Passed ==="

examples: $(OBJ) $(EXAMPLE_BIN)
	@echo "=== Running Examples ==="
	@for e in $(EXAMPLE_BIN); do echo; ./$$e; done

demos: $(OBJ) $(DEMO_BIN)
	@for d in $(DEMO_BIN); do ./$$d; done

bench: $(OBJ) $(BENCH_BIN)
	@for b in $(BENCH_BIN); do ./$$b; done

linecount:
	@echo "include/ lines: $$(cat include/*.h | wc -l)"
	@echo "src/ lines:     $$(cat src/*.c | wc -l)"
	@echo "Total (include+src): $$(cat include/*.h src/*.c | wc -l)"

clean:
	rm -f $(OBJ) $(TEST_BIN) $(EXAMPLE_BIN) $(DEMO_BIN) $(BENCH_BIN)
