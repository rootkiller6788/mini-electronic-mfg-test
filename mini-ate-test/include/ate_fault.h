/**
 * ate_fault.h — Fault Models, Coverage, and DFT Foundations
 *
 * Knowledge Coverage:
 *   L1 Definitions: fault model, stuck-at fault, bridging fault,
 *                   delay fault, IDDQ fault, fault coverage,
 *                   testability (controllability/observability),
 *                   ATPG, scan chain, BIST, JTAG boundary scan
 *   L2 Core Concepts: single-stuck-at assumption,
 *                   fault equivalence/collapsing, fault simulation,
 *                   serial vs parallel fault simulation
 *   L3 Math Structures: fault dictionary, fault matrix,
 *                   Boolean difference for test generation
 *   L5 Algorithms: fault collapsing, deductive fault simulation,
 *                   SCOAP (Sandia Controllability/Observability
 *                   Analysis Program) metrics
 *   L6 Canonical Problems: stuck-at ATPG for ISCAS benchmarks,
 *                   boundary scan chain integrity test
 *
 * References:
 *   - Bushnell & Agrawal, "Essentials of Electronic Testing", 2000
 *   - Abramovici, Breuer & Friedman, "Digital Systems Testing", 1994
 *   - IEEE Std 1149.1 (JTAG), "Test Access Port and Boundary-Scan"
 *   - IEEE Std 1149.6, "Boundary-Scan for AC-Coupled Networks"
 */

#ifndef ATE_FAULT_H
#define ATE_FAULT_H

#include "ate_core.h"
#include <stdint.h>

/**
 * Fault model types.
 */
typedef enum {
    ATE_FAULT_SA0 = 0,    /* Stuck-at-0 */
    ATE_FAULT_SA1 = 1,    /* Stuck-at-1 */
    ATE_FAULT_BRIDGE_AND = 2, /* AND-type bridging */
    ATE_FAULT_BRIDGE_OR  = 3, /* OR-type bridging */
    ATE_FAULT_TRANS_SLOW = 4, /* Slow-to-rise transition */
    ATE_FAULT_TRANS_FAST = 5, /* Slow-to-fall transition */
    ATE_FAULT_PATH_DELAY = 6, /* Path delay fault */
    ATE_FAULT_IDDQ       = 7, /* Quiescent current fault */
    ATE_FAULT_OPEN       = 8  /* Open circuit */
} AteFaultType;

/**
 * Single stuck-at fault descriptor.
 * Fault at gate g, pin p, stuck-at value v.
 */
typedef struct {
    char     gate_name[32];    /* Gate instance name */
    uint32_t pin_number;       /* Gate pin number */
    AteFaultType type;         /* SA0 or SA1 */
    uint8_t  stuck_value;      /* 0 or 1 */
} AteFault;

/**
 * Fault list — collection of faults for a circuit.
 */
typedef struct {
    AteFault *faults;
    size_t    num_faults;
    size_t    capacity;
} AteFaultList;

/**
 * Fault coverage result.
 */
typedef struct {
    size_t  total_faults;       /* Full fault list size */
    size_t  detected_faults;    /* Detected by test vectors */
    size_t  undetected_faults;  /* Not detected */
    size_t  untestable_faults;  /* Redundant/untestable */
    double  coverage_pct;       /* detected / (total - untestable) * 100 */
    double  test_efficiency;    /* detected / total * 100 */
} AteFaultCoverage;

/**
 * SCOAP testability metrics for a node.
 */
typedef struct {
    uint32_t cc0;  /* Combinational 0-controllability */
    uint32_t cc1;  /* Combinational 1-controllability */
    uint32_t co;   /* Combinational observability */
} AteScoapMetrics;

/**
 * JTAG boundary scan cell.
 */
typedef struct {
    uint32_t cell_id;
    uint32_t pin_number;
    bool     capture_value;     /* Captured pin state */
    bool     shift_value;       /* Shift register value */
    bool     update_value;      /* Update latch value */
    bool     mode_control;      /* Mode: 0=system, 1=test */
} AteJtagCell;

/**
 * JTAG boundary scan chain.
 */
typedef struct {
    AteJtagCell *cells;
    size_t       num_cells;
    uint32_t     ir_length;     /* Instruction register length */
    uint32_t     idcode;        /* Device ID code */
    bool         tms;           /* Test Mode Select state */
    bool         tdi;           /* Test Data In */
    bool         tdo;           /* Test Data Out (last shift out) */
} AteJtagChain;

/**
 * Collapse equivalent faults using structural equivalence.
 * For a 2-input AND gate with fault-free output:
 *   SA0 at output ≡ SA0 at any input
 * For a 2-input OR gate with fault-free output:
 *   SA1 at output ≡ SA1 at any input
 * NOT gate: SA0 at input ≡ SA1 at output, SA1 at input ≡ SA0 at output
 *
 * @param faults       Input fault list
 * @param collapsed    Output: fault-dropped list (caller must free)
 * @param num_gates    Number of gates for equivalence analysis
 * @return             Number of faults after collapsing
 */
size_t ate_fault_collapse(const AteFaultList *faults,
                           AteFaultList *collapsed,
                           size_t num_gates);

/**
 * Compute fault coverage from fault simulation results.
 * Coverage = detected / (total - untestable) * 100%
 * Efficiency = detected / total * 100%
 *
 * @param detected      Number of detected faults
 * @param untestable    Number of untestable/redundant faults
 * @param total         Total faults in list
 * @param coverage      Output: coverage and efficiency stats
 */
void ate_fault_compute_coverage(size_t detected,
                                 size_t untestable,
                                 size_t total,
                                 AteFaultCoverage *coverage);

/**
 * Serial fault simulation for combinational circuits.
 * Injects each fault, simulates against the test pattern,
 * and compares output with fault-free output.
 *
 * @param circuit_outputs   Fault-free output values
 * @param n_outputs         Number of outputs
 * @param faulty_outputs    2D: [num_faults][n_outputs]
 * @param num_faults        Number of faults to simulate
 * @param detected_mask     Output: bitmask of detected faults
 */
void ate_fault_serial_sim(const uint8_t *circuit_outputs,
                           size_t n_outputs,
                           const uint8_t *faulty_outputs,
                           size_t num_faults,
                           uint8_t *detected_mask);

/**
 * Detect bridging faults between two nets.
 * Bridging fault occurs when two nets are shorted.
 * For AND-type: result = A AND B (dominant 0)
 * For OR-type:  result = A OR B (dominant 1)
 *
 * @param value_a         Signal on net A (0 or 1)
 * @param value_b         Signal on net B (0 or 1)
 * @param bridge_type     AND or OR bridging
 * @param expected_a      Expected value of net A (fault-free)
 * @param expected_b      Expected value of net B (fault-free)
 * @return                true if bridging is detected
 */
bool ate_fault_detect_bridge(int value_a, int value_b,
                              AteFaultType bridge_type,
                              int expected_a, int expected_b);

/**
 * Compute SCOAP combinational controllability.
 * For primitive gates:
 *   NOT:  CC0(Z) = CC1(A) + 1, CC1(Z) = CC0(A) + 1
 *   AND2: CC0(Z) = min(CC0(A), CC0(B)) + 1,
 *         CC1(Z) = CC1(A) + CC1(B) + 1
 *   OR2:  CC0(Z) = CC0(A) + CC0(B) + 1,
 *         CC1(Z) = min(CC1(A), CC1(B)) + 1
 *   NAND2: CC0(Z) = CC1(A) + CC1(B) + 1,
 *          CC1(Z) = min(CC0(A), CC0(B)) + 1
 *
 * @param gate_type    'N'=NOT, 'A'=AND, 'O'=OR, 'n'=NAND, 'o'=NOR, 'X'=XOR
 * @param num_inputs   Number of inputs (≤ 8)
 * @param input_cc0    Array of input CC0 values
 * @param input_cc1    Array of input CC1 values
 * @param output_cc0   Output: output CC0
 * @param output_cc1   Output: output CC1
 * @param output_co    Output: output CO (max_input_co + 1)
 * @param input_co     Array of input CO values (for max)
 */
void ate_fault_scoap_compute(char gate_type, size_t num_inputs,
                              const uint32_t *input_cc0,
                              const uint32_t *input_cc1,
                              const uint32_t *input_co,
                              uint32_t *output_cc0,
                              uint32_t *output_cc1,
                              uint32_t *output_co);

/**
 * IDDQ (quiescent supply current) test threshold.
 * Computes the pass/fail threshold from sample of good devices.
 * IDDQ_limit = mean(IDDQ_good) + k * sigma(IDDQ_good)
 * where k is typically 6 (6-sigma) for production testing.
 *
 * @param iddq_samples   Array of IDDQ measurements from good units
 * @param n              Number of samples
 * @param k_sigma        Sigma multiplier for limit
 * @param iddq_limit_ua  Output: computed IDDQ limit (μA)
 * @param iddq_mean_ua   Output: mean IDDQ (μA)
 * @param iddq_sigma_ua  Output: IDDQ standard deviation (μA)
 */
void ate_fault_iddq_limits(const double *iddq_samples, size_t n,
                            double k_sigma,
                            double *iddq_limit_ua,
                            double *iddq_mean_ua,
                            double *iddq_sigma_ua);

/**
 * JTAG chain integrity test.
 * Shifts a known pattern (e.g., 0xA5A5) through the boundary scan
 * chain and verifies the output matches. Detects broken chains,
 * stuck-at faults in the TDI-TDO path.
 *
 * @param chain           Boundary scan chain
 * @param pattern_length  Length of test pattern in bits
 * @param shift_pattern   Pattern to shift through chain
 * @return                true if output matches input pattern
 */
bool ate_jtag_chain_test(AteJtagChain *chain,
                          size_t pattern_length,
                          const uint8_t *shift_pattern);

/**
 * JTAG BYPASS register operation.
 * Connects TDI to TDO through a single flip-flop.
 * Used to skip testing of intermediate devices in a chain.
 *
 * @param chain   JTAG chain (IR loaded with BYPASS)
 * @param tdi_bit Bit to shift through BYPASS register
 * @return        TDO after one TCK cycle
 */
bool ate_jtag_bypass(AteJtagChain *chain, bool tdi_bit);

/**
 * JTAG SAMPLE/PRELOAD operation.
 * Captures pin state into boundary scan cells,
 * then shifts out the captured values.
 *
 * @param chain         Boundary scan chain
 * @param captured_data Output: captured pin states
 * @param num_pins      Number of pins to capture
 */
void ate_jtag_sample(AteJtagChain *chain,
                      bool *captured_data, size_t num_pins);

/**
 * Compute minimum fault coverage for a given DPM level.
 * Based on Williams-Brown model:
 *   DL = 1 - Y^{(1-FC)} where DL = defect level, FC = fault coverage
 * Then: FC_min = 1 - ln(1 - DL_target) / ln(Y)
 *
 * @param yield           Manufacturing yield (0-1)
 * @param defect_level_target Target defect level (e.g., 500 DPM = 0.0005)
 * @return                Minimum required fault coverage (0-1)
 */
double ate_fault_min_coverage_for_dpm(double yield,
                                       double defect_level_target);

/**
 * Generate scan chain flush test pattern (00110011...).
 *
 * @param chain_length  Number of flip-flops in chain
 * @param pattern       Output pattern buffer
 * @param pattern_bytes Size of pattern buffer in bytes
 */
void ate_scan_flush_pattern(size_t chain_length, uint8_t *pattern,
                             size_t pattern_bytes);

#endif /* ATE_FAULT_H */
