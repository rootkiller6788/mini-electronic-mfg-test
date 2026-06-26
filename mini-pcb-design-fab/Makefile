# Makefile for mini-pcb-design-fab
# PCB Design & Fabrication Library
#
# Targets:
#   make          - Build static library libpcbdesign.a
#   make test     - Build and run tests
#   make examples - Build all examples
#   make clean    - Remove build artifacts

CC       = gcc
CFLAGS   = -std=c11 -Wall -Wextra -O2 -Iinclude
AR       = ar
ARFLAGS  = rcs
LDFLAGS  = -lm

# Source files
SRC_DIR  = src
INC_DIR  = include
TST_DIR  = tests
EXM_DIR  = examples

SRCS     = $(wildcard $(SRC_DIR)/*.c)
OBJS     = $(SRCS:.c=.o)
LIB      = libpcbdesign.a

TESTS    = $(wildcard $(TST_DIR)/*.c)
TEST_BINS = $(TESTS:.c=.exe)

EXAMPLES = $(wildcard $(EXM_DIR)/*.c)
EXAMPLE_BINS = $(EXAMPLES:.c=.exe)

.PHONY: all test examples clean

all: $(LIB)

$(LIB): $(OBJS)
	$(AR) $(ARFLAGS) $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Test target: build each test .c with the library, run them
test: $(LIB) $(TEST_BINS)
	@echo "=== Running Tests ==="
	@passed=0; failed=0; \
	for t in $(TEST_BINS); do \
		echo "--- $$(basename $$t) ---"; \
		if ./$$t; then \
			echo "PASS: $$(basename $$t)"; \
			passed=$$((passed+1)); \
		else \
			echo "FAIL: $$(basename $$t)"; \
			failed=$$((failed+1)); \
		fi; \
	done; \
	echo "========================="; \
	echo "Passed: $$passed  Failed: $$failed"; \
	test $$failed -eq 0

$(TST_DIR)/%.exe: $(TST_DIR)/%.c $(LIB)
	$(CC) $(CFLAGS) $< -L. -lpcbdesign $(LDFLAGS) -o $@

# Examples target
examples: $(EXAMPLE_BINS)

$(EXM_DIR)/%.exe: $(EXM_DIR)/%.c $(LIB)
	$(CC) $(CFLAGS) $< -L. -lpcbdesign $(LDFLAGS) -o $@

clean:
	rm -f $(SRC_DIR)/*.o
	rm -f $(TST_DIR)/*.exe
	rm -f $(EXM_DIR)/*.exe
	rm -f $(LIB)
	rm -f *.exe
