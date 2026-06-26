# Makefile for mini-smt-assembly
# Surface Mount Technology Assembly
# Part of mini-electronic-info · Module 19: mini-electronic-mfg-test
#
# References:
#   - IPC-A-610H, "Acceptability of Electronic Assemblies" (2020)
#   - IPC-7525B, "Stencil Design Guidelines" (2011)
#   - IPC-7530A, "Temperature Profiling Guidelines" (2018)
#   - Prasad, "Surface Mount Technology" (2nd ed, 1997)
#   - Hwang, "Solder Paste in Electronics Packaging" (1989)
#
# Targets:
#   make          - build library and tests
#   make test     - build and run tests
#   make examples - build all examples
#   make clean    - remove artifacts

CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra -Wpedantic -O2
INCLUDES = -I./include
LDFLAGS  = -lm

SRCDIR   = src
INCDIR   = include
TSTDIR   = tests
EXADIR   = examples

# Source files
CORE_SRC      = src/smt_core.c
REFLOW_SRC    = src/smt_reflow.c
PASTE_SRC     = src/smt_paste.c
PLACEMENT_SRC = src/smt_placement.c
QUALITY_SRC   = src/smt_quality.c
IMC_SRC       = src/smt_intermetallic.c

ALL_SRC = $(CORE_SRC) $(REFLOW_SRC) $(PASTE_SRC) \
          $(PLACEMENT_SRC) $(QUALITY_SRC) $(IMC_SRC)

# Test
TEST_SRC = tests/test_smt_assembly.c
TEST_BIN = test_smt_assembly

# Examples
EX1_SRC = examples/example_reflow_profile.c
EX2_SRC = examples/example_stencil_design.c
EX3_SRC = examples/example_defect_analysis.c
EX1_BIN = example_reflow_profile
EX2_BIN = example_stencil_design
EX3_BIN = example_defect_analysis

.PHONY: all test examples clean

all: $(TEST_BIN)

# Compile C source to object
%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Link test binary
$(TEST_BIN): $(ALL_SRC) $(TEST_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $(TEST_SRC) $(ALL_SRC) -o $(TEST_BIN) $(LDFLAGS)

# Build examples
examples: $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)

$(EX1_BIN): $(ALL_SRC) $(EX1_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $(EX1_SRC) $(CORE_SRC) $(REFLOW_SRC) \
	$(QUALITY_SRC) -o $(EX1_BIN) $(LDFLAGS)

$(EX2_BIN): $(ALL_SRC) $(EX2_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $(EX2_SRC) $(CORE_SRC) $(PASTE_SRC) \
	-o $(EX2_BIN) $(LDFLAGS)

$(EX3_BIN): $(ALL_SRC) $(EX3_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $(EX3_SRC) $(CORE_SRC) $(QUALITY_SRC) \
	-o $(EX3_BIN) $(LDFLAGS)

# Run tests
test: $(TEST_BIN)
	./$(TEST_BIN)

# Clean artifacts
clean:
	rm -f $(TEST_BIN) $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)
	rm -f src/*.o tests/*.o examples/*.o
