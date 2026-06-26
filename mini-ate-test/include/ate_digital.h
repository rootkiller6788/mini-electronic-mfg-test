/**
 * ate_digital.h — Digital Pattern Testing and Timing
 *
 * Knowledge Coverage:
 *   L1 Definitions: digital pin, pattern depth, cycle time,
 *                   edge placement, strobe, compare window,
 *                   drive format (NRZ, RZ, RO, SBC)
 *   L2 Core Concepts: functional test vectors, timing sets,
 *                   cycle-based vs event-based, pin multiplexing
 *   L3 Math Structures: Boolean vector operations,
 *                   timing closure arithmetic
 *   L5 Algorithms: pattern compression, timing calibration,
 *                   schmoo plotting search
 *
 * References:
 *   - Bushnell & Agrawal, "Essentials of Electronic Testing", 2000
 *   - IEEE Std 1450 (STIL): Standard Test Interface Language
 *   - Teradyne IG-XL programming reference
 */

#ifndef ATE_DIGITAL_H
#define ATE_DIGITAL_H

#include "ate_core.h"

/* Drive formats */
typedef enum {
    ATE_FMT_NRZ = 0,   /* Non-Return to Zero: drive data at cycle start */
    ATE_FMT_RZ  = 1,   /* Return to Zero: drive then return to 0 */
    ATE_FMT_RO  = 2,   /* Return to One: drive then return to 1 */
    ATE_FMT_SBC = 3,   /* Surround By Complement: drive H→L→H */
    ATE_FMT_DNRZ= 4    /* Differential NRZ */
} AteDriveFormat;

/* Drive states for a pin */
typedef enum {
    ATE_DRV_H = 0x01,  /* Drive high */
    ATE_DRV_L = 0x02,  /* Drive low */
    ATE_DRV_Z = 0x04,  /* High impedance */
    ATE_DRV_C = 0x08   /* Compare (strobe) */
} AteDriveState;

/* Compare conditions */
typedef enum {
    ATE_CMP_H = 0,     /* Expect logic high */
    ATE_CMP_L = 1,     /* Expect logic low */
    ATE_CMP_X = 2,     /* Don't care (ignore) */
    ATE_CMP_M = 3      /* Mid-band (invalid, between VIL and VIH) */
} AteCompareState;

/**
 * Timing edge descriptor.
 * Within a test cycle, edges are placed relative to cycle start.
 * T0 = 0 (cycle start), T1 = data edge, T2 = return edge,
 * T3 = strobe edge.
 */
typedef struct {
    double t_cycle_ns;      /* Total cycle period */
    double t_drive_on_ns;   /* T1: data edge (drive active) */
    double t_drive_off_ns;  /* T2: return edge (for RZ formats) */
    double t_strobe_ns;     /* T3: measurement strobe */
    double t_hold_ns;       /* Hold time after strobe */
    AteDriveFormat format;
} AteTimingSet;

/**
 * Single vector entry in a pattern.
 * For each pin: drive or compare, with data value.
 */
typedef struct {
    uint8_t  drive_state;   /* bitmask of AteDriveState */
    uint8_t  data_value;    /* driven value (0/1 for drive, expected for compare) */
    uint8_t  pin_mask;      /* which pins are active */
} AteVector;

/**
 * Digital pattern — sequence of vectors with timing.
 */
typedef struct {
    AteVector    *vectors;         /* array of vector entries */
    size_t        num_vectors;     /* pattern depth */
    AteTimingSet  timing;          /* timing for all vectors */
    uint32_t      pin_count;       /* number of digital pins */
    char          pattern_name[64];
} AteDigitalPattern;

/**
 * Pin descriptor for a digital channel.
 */
typedef struct {
    uint32_t pin_number;
    char     pin_name[16];
    double   vih;            /* Input high threshold (V) */
    double   vil;            /* Input low threshold (V) */
    double   voh;            /* Output high level (V) */
    double   vol;            /* Output low level (V) */
    double   drive_impedance; /* Output driver impedance (Ohm) */
    double   slew_rate_v_ns;  /* Slew rate for edge placement (V/ns) */
    bool     is_bidirectional;
} AteDigitalPin;

/**
 * Result of executing a digital pattern.
 */
typedef struct {
    size_t   failing_vector_index;  /* First failing vector (0-indexed) */
    uint32_t failing_pin;           /* Pin that failed */
    uint8_t  expected_value;        /* What was expected */
    uint8_t  actual_value;          /* What was measured */
    uint32_t total_vectors_run;     /* How many vectors executed */
    uint32_t total_failures;        /* Total mismatch count */
    bool     pattern_passed;        /* Overall result */
} AteDigitalResult;

/**
 * Compute edge placement considering slew rate.
 * For a desired logic transition at time t,
 * the physical edge must start earlier by: t_lead = V_swing / slew_rate.
 *
 * @param v_swing    Voltage swing (VOH-VOL or VIH-VIL)
 * @param slew_rate  Slew rate in V/ns
 * @return           Lead time in ns
 */
double ate_digital_edge_lead_time(double v_swing, double slew_rate);

/**
 * Verify timing closure: check that setup and hold margins are met.
 * setup_margin = t_cycle - t_strobe - t_drive_on - t_prop_delay
 * hold_margin  = t_strobe - t_hold - t_prop_delay
 *
 * @param timing       Timing set to verify
 * @param t_prop_delay DUT propagation delay (ns)
 * @param setup_margin Output: setup time margin (ns), negative = violation
 * @param hold_margin  Output: hold time margin (ns)
 * @return             true if both margins >= 0
 */
bool ate_digital_timing_closure(const AteTimingSet *timing,
                                 double t_prop_delay,
                                 double *setup_margin,
                                 double *hold_margin);

/**
 * Generate a simple binary count pattern for address bus testing.
 * Produces 2^N unique patterns for N-bit wide bus.
 *
 * @param pattern   Output pattern to fill
 * @param num_bits  Width of the count pattern
 * @param num_cycles Number of cycles to generate (≤ 2^num_bits)
 * @return          true on success
 */
bool ate_digital_generate_count_pattern(AteDigitalPattern *pattern,
                                         uint32_t num_bits,
                                         size_t num_cycles);

/**
 * Generate a walking-ones pattern.
 * Tests for stuck-at faults: each bit toggles exactly once
 * while others stay at 0. Requires 2*N vectors for N pins.
 *
 * @param pattern   Output pattern
 * @param num_pins  Number of pins to test
 * @return          true on success
 */
bool ate_digital_generate_walking_ones(AteDigitalPattern *pattern,
                                        uint32_t num_pins);

/**
 * Generate a walking-zeros pattern.
 * Complement of walking-ones: each bit toggles to 0 while others stay at 1.
 *
 * @param pattern   Output pattern
 * @param num_pins  Number of pins to test
 * @return          true on success
 */
bool ate_digital_generate_walking_zeros(AteDigitalPattern *pattern,
                                         uint32_t num_pins);

/**
 * Execute a digital pattern against a DUT model.
 * Compares expected values against the DUT's response.
 *
 * @param pattern    Pattern to execute
 * @param result     Output: test result summary
 * @return           true if pattern fully executed
 */
bool ate_digital_execute(const AteDigitalPattern *pattern,
                          AteDigitalResult *result);

/**
 * Compute pattern cycle time from data rate.
 *
 * @param data_rate_mbps  Data rate in megabits per second
 * @return                Cycle time in nanoseconds
 */
double ate_digital_cycle_time_from_rate(double data_rate_mbps);

/**
 * Schmoo plot search — 2D binary search for pass/fail boundary.
 * Varies two parameters (e.g., VDD and cycle time) to find
 * the pass/fail region boundary.
 *
 * @param vdd_values     Array of VDD values to try
 * @param cycle_values   Array of cycle times to try
 * @param n_vdd          Number of VDD points
 * @param n_cycle        Number of cycle points
 * @param result_grid    Output: 2D grid [n_vdd][n_cycle] of results
 * @return               Number of passing combinations
 */
int ate_digital_schmoo_search(const double *vdd_values,
                               const double *cycle_values,
                               size_t n_vdd, size_t n_cycle,
                               AteResult *result_grid);

/**
 * Calculate the minimum detectable pulse width for a given
 * digital channel bandwidth.
 * t_min = 0.35 / BW (for 10%-90% rise time, Gaussian approximation)
 *
 * @param bandwidth_hz  Channel bandwidth in Hz
 * @return              Minimum pulse width in ns
 */
double ate_digital_min_pulse_width(double bandwidth_hz);

/**
 * Eye diagram margin calculation.
 * For a given UI (Unit Interval) and timing uncertainty sigma_tj,
 * compute the eye opening (horizontal margin).
 *
 * @param ui_ns      Unit interval in ns
 * @param sigma_tj   RMS timing jitter in ns
 * @param ber_target Target BER (e.g., 1e-12)
 * @return           Eye opening in ns (UI - Q_ber * sigma_tj)
 */
double ate_digital_eye_opening(double ui_ns, double sigma_tj,
                                double ber_target);

/**
 * Q-factor for BER estimation.
 * Q = sqrt(2) * erfinv(1 - 2*BER)
 * Approximated using the complementary error function.
 *
 * @param ber  Target bit error rate
 * @return     Q-factor
 */
double ate_digital_q_factor(double ber);

/**
 * Pin timing deskew — compensate for trace length differences.
 * Desired edge position = nominal + (trace_length_diff * tpd_per_mm)
 *
 * @param nominal_edge_ps    Nominal edge position in ps
 * @param trace_length_diff_mm Difference in trace length (mm)
 * @param tpd_per_mm         Propagation delay per mm (typ ~5.7ps/mm for FR4)
 * @return                   Deskewed edge position in ps
 */
double ate_digital_deskew_edge(double nominal_edge_ps,
                                double trace_length_diff_mm,
                                double tpd_per_mm);

/**
 * Period jitter measurement from consecutive cycle times.
 * Jitter_i = T_i - T_mean (difference from ideal period).
 *
 * @param periods_ns   Array of consecutive period measurements
 * @param n            Number of periods
 * @param rms_jitter   Output: RMS period jitter (ns)
 * @param pkpk_jitter  Output: Peak-to-peak jitter (ns)
 */
void ate_digital_period_jitter(const double *periods_ns, size_t n,
                                double *rms_jitter, double *pkpk_jitter);

/**
 * Test Point Selection — select best nodes for scan/observe points
 * based on SCOAP controllability/observability scores.
 *
 * @param cc0, cc1, co    SCOAP metrics arrays
 * @param num_nodes       Number of candidate nodes
 * @param num_select      Number of test points to place
 * @param selected_indices Output: indices of selected nodes
 */
void ate_test_point_select(const uint32_t *cc0, const uint32_t *cc1,
                            const uint32_t *co,
                            size_t num_nodes, size_t num_select,
                            size_t *selected_indices);

/**
 * LFSR next state for pseudo-random pattern generation.
 * Polynomial: x^16 + x^5 + x^3 + x^2 + 1
 */
uint16_t ate_lfsr_next(uint16_t state);

/**
 * Generate pseudo-random patterns using LFSR.
 */
void ate_lfsr_generate_patterns(uint16_t seed, size_t num_patterns,
                                 uint16_t *patterns);

#endif /* ATE_DIGITAL_H */
