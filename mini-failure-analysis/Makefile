# Makefile for mini-failure-analysis
# Electronic Component Failure Analysis Library
#
# References: IEC 61709, JEDEC JEP122, MIL-STD-1629A, MIL-STD-882
#
# Targets:
#   make          - build library and tests
#   make test     - build and run tests
#   make examples - build all examples
#   make clean    - remove build artifacts

CC      := gcc
CFLAGS  := -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -std=c11 -O2 -I./include
LDFLAGS := -lm

# Source files
CORE_SRC       := src/failure_core.c
WEIBULL_SRC    := src/failure_weibull.c
FMEA_SRC       := src/failure_fmea.c
FTA_SRC        := src/failure_fta.c
LIFE_DATA_SRC  := src/failure_life_data.c
PHYSICS_SRC    := src/failure_physics.c
DIAG_SRC       := src/failure_diagnostics.c

ALL_SRC := $(CORE_SRC) $(WEIBULL_SRC) $(FMEA_SRC) $(FTA_SRC) \
           $(LIFE_DATA_SRC) $(PHYSICS_SRC) $(DIAG_SRC)

ALL_OBJ := $(ALL_SRC:.c=.o)

# Test
TEST_SRC := tests/test_failure_analysis.c
TEST_BIN := test_failure_analysis

# Examples
EX1_SRC := examples/example_weibull_fit.c
EX2_SRC := examples/example_fmea_power_supply.c
EX3_SRC := examples/example_fta_battery.c
EX1_BIN := example_weibull_fit
EX2_BIN := example_fmea_power_supply
EX3_BIN := example_fta_battery

.PHONY: all test examples clean

all: $(ALL_OBJ) $(TEST_BIN)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_BIN): $(ALL_OBJ) $(TEST_SRC)
	$(CC) $(CFLAGS) $(TEST_SRC) $(ALL_OBJ) -o $(TEST_BIN) $(LDFLAGS)

examples: $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)

$(EX1_BIN): $(ALL_OBJ) $(EX1_SRC)
	$(CC) $(CFLAGS) $(EX1_SRC) $(ALL_OBJ) -o $(EX1_BIN) $(LDFLAGS)

$(EX2_BIN): $(ALL_OBJ) $(EX2_SRC)
	$(CC) $(CFLAGS) $(EX2_SRC) $(ALL_OBJ) -o $(EX2_BIN) $(LDFLAGS)

$(EX3_BIN): $(ALL_OBJ) $(EX3_SRC)
	$(CC) $(CFLAGS) $(EX3_SRC) $(ALL_OBJ) -o $(EX3_BIN) $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(ALL_OBJ) $(TEST_BIN) $(EX1_BIN) $(EX2_BIN) $(EX3_BIN) src/*.o
