# Makefile for mini-quality-control
# Quality Control for Electronics Manufacturing
#
# References:
#   - Montgomery, "Introduction to Statistical Quality Control" (2020)
#   - AIAG, "Measurement Systems Analysis" (MSA 4th ed., 2010)
#   - ISO 2859-1:1999, "Sampling procedures for inspection by attributes"
#   - Juran & Godfrey, "Juran's Quality Handbook" (1999)
#
# Targets:
#   make          - build library and tests
#   make test     - build and run tests
#   make examples - build all examples
#   make clean    - remove build artifacts

CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -O2 -I./include
LDFLAGS := -lm

# Core source files
CORE_SRC      := src/quality_core.c
SPC_SRC       := src/spc_charts.c
SAMPLE_SRC    := src/sampling_plan.c
CAPABILITY_SRC  := src/process_capability.c
GRR_SRC       := src/gage_rr_analysis.c

ALL_SRC := $(CORE_SRC) $(SPC_SRC) $(SAMPLE_SRC) $(CAPABILITY_SRC) $(GRR_SRC)

# Objects
ALL_OBJ := $(ALL_SRC:.c=.o)

# Test
TEST_SRC := tests/test_quality_control.c
TEST_BIN := test_quality_control

# Examples
EX1_SRC := examples/example_spc_dashboard.c
EX2_SRC := examples/example_sampling_plan.c
EX3_SRC := examples/example_grr_study.c
EX1_BIN := example_spc_dashboard
EX2_BIN := example_sampling_plan
EX3_BIN := example_grr_study

.PHONY: all test examples clean

all: $(ALL_OBJ) $(TEST_BIN)

# Compile C source to object
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Link test binary (no link test to avoid duplicate main)
$(TEST_BIN): $(ALL_OBJ) $(TEST_SRC)
	$(CC) $(CFLAGS) $(TEST_SRC) $(ALL_OBJ) -o $(TEST_BIN) $(LDFLAGS)

# Build examples
examples: $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)

$(EX1_BIN): $(ALL_OBJ) $(EX1_SRC)
	$(CC) $(CFLAGS) $(EX1_SRC) $(ALL_OBJ) -o $(EX1_BIN) $(LDFLAGS)

$(EX2_BIN): $(ALL_OBJ) $(EX2_SRC)
	$(CC) $(CFLAGS) $(EX2_SRC) $(ALL_OBJ) -o $(EX2_BIN) $(LDFLAGS)

$(EX3_BIN): $(ALL_OBJ) $(EX3_SRC)
	$(CC) $(CFLAGS) $(EX3_SRC) $(ALL_OBJ) -o $(EX3_BIN) $(LDFLAGS)

# Run tests
test: $(TEST_BIN)
	./$(TEST_BIN)

# Clean
clean:
	rm -f $(ALL_OBJ) $(TEST_BIN) $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)
	rm -f src/*.o tests/*.o
