# Makefile for mini-reliability-test
# Reliability Testing for Electronics Manufacturing
#
# References:
#   - O'Connor & Kleyner, "Practical Reliability Engineering" (2012)
#   - Nelson, "Accelerated Testing" (1990)
#   - MIL-HDBK-338B, "Electronic Reliability Design Handbook"
#   - Hobbs, "HALT and HASS" (2000)
#
# Targets:
#   make          - build library and tests
#   make test     - build and run tests
#   make examples - build all examples
#   make clean    - remove build artifacts

CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -O2 -I./include
LDFLAGS := -lm

# Source files
CORE_SRC     := src/reliability_core.c
WEIBULL_SRC  := src/weibull_analysis.c
ALT_SRC      := src/alt_models.c
RBD_SRC      := src/rbd_analysis.c
LIFE_SRC     := src/life_data_analysis.c
HALT_SRC     := src/halt_hass.c
BAYES_SRC    := src/bayes_reliability.c

ALL_SRC := $(CORE_SRC) $(WEIBULL_SRC) $(ALT_SRC) $(RBD_SRC) \
           $(LIFE_SRC) $(HALT_SRC) $(BAYES_SRC)

# Objects
ALL_OBJ := $(ALL_SRC:.c=.o)

# Test
TEST_SRC := tests/test_reliability.c
TEST_BIN := test_reliability

# Examples
EX1_SRC := examples/example_alt_analysis.c
EX2_SRC := examples/example_system_rbd.c
EX3_SRC := examples/example_burnin_optimization.c
EX1_BIN := example_alt_analysis
EX2_BIN := example_system_rbd
EX3_BIN := example_burnin_optimization

.PHONY: all test examples clean

all: $(ALL_OBJ) $(TEST_BIN)

# Compile C source to object
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Link test binary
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
	rm -f src/*.o
