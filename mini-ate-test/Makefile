# Makefile for mini-ate-test (Automatic Test Equipment)
# Part of mini-electronic-info · Module 19: mini-electronic-mfg-test

CC       = gcc
CFLAGS  += -std=c99 -Wall -Wextra -Wpedantic -O2
INCLUDES = -Iinclude
LDFLAGS += -lm

SRCDIR   = src
INCDIR   = include
TSTDIR   = tests
EXADIR   = examples

SOURCES  = $(wildcard $(SRCDIR)/*.c)
HEADERS  = $(wildcard $(INCDIR)/*.h)
TESTS    = $(wildcard $(TSTDIR)/*.c)
EXAMPLES = $(wildcard $(EXADIR)/*.c)

.PHONY: all clean test examples run-tests run-examples build

all: test

# Build object files (for dependency checking)
build:
	@for s in $(SOURCES); do \
		echo "CC $$s"; \
		$(CC) $(CFLAGS) $(INCLUDES) -c $$s -o $${s%.c}.o; \
	done

# Run all tests (compile each from source for reliability)
run-tests:
	@echo "=== Running ATE Test Suite ==="
	@passed=0; failed=0; \
	for t in $(TESTS); do \
		tname=$$(basename $$t .c); \
		echo "--- $$tname ---"; \
		if $(CC) $(CFLAGS) $(INCLUDES) $$t $(SOURCES) -o $(TSTDIR)/$$tname.exe $(LDFLAGS) 2>/dev/null; then \
			if $(TSTDIR)/$$tname.exe > /dev/null 2>&1; then \
				echo "  PASS"; \
				passed=$$((passed+1)); \
			else \
				echo "  FAIL (execution)"; \
				failed=$$((failed+1)); \
			fi; \
		else \
			echo "  FAIL (compilation)"; \
			failed=$$((failed+1)); \
		fi; \
	done; \
	echo "=== $$passed passed, $$failed failed ==="; \
	[ $$failed -eq 0 ] || exit 1

test: run-tests

# Run all examples
run-examples:
	@echo "=== Running ATE Examples ==="
	@for e in $(EXAMPLES); do \
		ename=$$(basename $$e .c); \
		echo "--- $$ename ---"; \
		$(CC) $(CFLAGS) $(INCLUDES) $$e $(SOURCES) -o $(EXADIR)/$$ename.exe $(LDFLAGS) && \
		$(EXADIR)/$$ename.exe || exit 1; \
	done

examples: run-examples

clean:
	rm -f $(SRCDIR)/*.o $(TSTDIR)/*.exe $(EXADIR)/*.exe $(TSTDIR)/*.o $(EXADIR)/*.o
