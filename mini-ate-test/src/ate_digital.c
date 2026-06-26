/**
 * ate_digital.c — Digital Pattern Testing Implementation
 *
 * Implements digital test functions: pattern generation
 * (count, walking ones/zeros), timing closure, schmoo plot,
 * eye diagram analysis, jitter measurement.
 *
 * Knowledge Coverage:
 *   L1: drive formats, timing edges, vector structure
 *   L2: functional test patterns, timing closure verification
 *   L3: Boolean vector math, timing arithmetic
 *   L4: Nyquist → min pulse width (0.35/BW rule)
 *   L5: Pattern generation algorithms (count, walking)
 *   L6: Schmoo plot 2D search, eye diagram analysis
 */

#include "ate_digital.h"
#define _USE_MATH_DEFINES
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI    3.14159265358979323846
#endif
#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

/* --- L1: Edge Lead Time --- */

/**
 * For a digital signal transitioning from 0→1 or 1→0,
 * the edge takes finite time determined by slew rate.
 *
 * t_rise (10%-90%) = 0.8 * V_swing / slew_rate
 * For conservative edge placement: use full V_swing / slew_rate
 *
 * Example: V_swing = 3.3V, slew_rate = 1 V/ns → t_lead = 3.3ns
 *
 * Reference: Johnson & Graham, "High-Speed Digital Design",
 *   Chapter 1 (Fundamentals)
 *
 * Complexity: O(1)
 */
double ate_digital_edge_lead_time(double v_swing, double slew_rate)
{
    if (slew_rate <= 0.0) return INFINITY;
    return v_swing / slew_rate;
}

/* --- L2: Timing Closure --- */

/**
 * Setup and hold timing verification for digital pattern testing.
 *
 * Data must be stable:
 *   Setup time: data valid ≥ t_setup before strobe
 *   Hold time:  data valid ≥ t_hold after strobe
 *
 * For the ATE timing:
 *   Data driven at t_drive_on
 *   DUT propagates with delay t_prop
 *   Data arrives at DUT output at: t_drive_on + t_prop_delay
 *   Strobe samples at: t_strobe
 *
 *   setup_margin = t_cycle - t_strobe - (t_drive_on + t_prop) - t_setup_dut
 *   hold_margin  = t_strobe - (t_drive_on + t_prop) - t_hold_dut
 *
 * Here we use a simplified model:
 *   setup_margin = t_cycle - t_strobe - t_prop_delay - t_drive_on
 *   hold_margin  = t_strobe - t_hold_ns - t_prop_delay
 *
 * Negative margin → timing violation.
 *
 * Reference: Weste & Harris, "CMOS VLSI Design", Chapter 10
 *
 * Complexity: O(1)
 */
bool ate_digital_timing_closure(const AteTimingSet *timing,
                                 double t_prop_delay,
                                 double *setup_margin,
                                 double *hold_margin)
{
    if (!timing) {
        if (setup_margin) *setup_margin = -1.0;
        if (hold_margin)  *hold_margin  = -1.0;
        return false;
    }

    double sm = timing->t_cycle_ns - timing->t_strobe_ns
                - t_prop_delay - timing->t_drive_on_ns;
    double hm = timing->t_strobe_ns - timing->t_hold_ns
                - t_prop_delay;

    if (setup_margin) *setup_margin = sm;
    if (hold_margin)  *hold_margin  = hm;

    return (sm >= 0.0 && hm >= 0.0);
}

/* --- L5: Binary Count Pattern Generation --- */

/**
 * Generates a binary counting pattern for functional testing
 * of address buses, data buses, or state machines.
 *
 * For an N-bit wide pattern, generates 2^N unique vectors
 * (or num_cycles if fewer). Each cycle, the count increments.
 *
 * This exercises all possible combinations, detecting:
 *   - Stuck-at faults (a bit never toggles)
 *   - Bridging faults (two bits always same/opposite)
 *   - Address decoder faults
 *
 * Reference: Bushnell & Agrawal, Chapter 3 (Fault Simulation)
 *
 * Complexity: O(num_cycles * pin_count) time, O(num_cycles) space
 */
bool ate_digital_generate_count_pattern(AteDigitalPattern *pattern,
                                         uint32_t num_bits,
                                         size_t num_cycles)
{
    if (!pattern || num_bits == 0 || num_bits > 64) return false;

    if (num_cycles > ((size_t)1 << num_bits))
        num_cycles = (size_t)1 << num_bits;

    pattern->num_vectors = num_cycles;
    pattern->pin_count   = num_bits;
    pattern->vectors = (AteVector *)calloc(num_cycles, sizeof(AteVector));
    if (!pattern->vectors) return false;
    strncpy(pattern->pattern_name, "binary_count", 63);

    /* Default timing: 100ns cycle, 5ns drive, 50ns strobe (safe margins) */
    pattern->timing.t_cycle_ns   = 100.0;
    pattern->timing.t_drive_on_ns = 5.0;
    pattern->timing.t_drive_off_ns= 80.0;
    pattern->timing.t_strobe_ns  = 50.0;
    pattern->timing.t_hold_ns    = 5.0;
    pattern->timing.format       = ATE_FMT_NRZ;

    for (size_t cycle = 0; cycle < num_cycles; cycle++) {
        pattern->vectors[cycle].drive_state = ATE_DRV_H | ATE_DRV_L;
        pattern->vectors[cycle].data_value  = (uint8_t)(cycle & 0xFF);
        pattern->vectors[cycle].pin_mask    = (uint8_t)((1 << num_bits) - 1);
    }

    return true;
}

/* --- L5: Walking Ones Pattern --- */

/**
 * Walking ones: each pin toggles 1 while others are 0.
 * Requires: num_vectors = 2 * num_pins
 *   Cycles 0..N-1: walking 1 (sequential 1s)
 *   Cycles N..2N-1: reset to verify no stuck-1
 *
 * Detects:
 *   - Stuck-at-0: pin never goes high → fails when that pin should be 1
 *   - Stuck-at-1: pin stays high → fails when that pin should be 0
 *   - Bridging: toggling one pin disturbs neighbors
 *
 * Reference: Abramovici et al., "Digital Systems Testing",
 *   Chapter 4 (Fault Modeling)
 *
 * Complexity: O(num_pins) space and time
 */
bool ate_digital_generate_walking_ones(AteDigitalPattern *pattern,
                                        uint32_t num_pins)
{
    if (!pattern || num_pins == 0 || num_pins > 8) return false;

    size_t total = (size_t)num_pins * 2;
    pattern->num_vectors = total;
    pattern->pin_count   = num_pins;
    pattern->vectors = (AteVector *)calloc(total, sizeof(AteVector));
    if (!pattern->vectors) return false;
    strncpy(pattern->pattern_name, "walking_ones", 63);

    pattern->timing.t_cycle_ns   = 100.0;
    pattern->timing.t_drive_on_ns = 5.0;
    pattern->timing.t_strobe_ns  = 50.0;
    pattern->timing.t_hold_ns    = 5.0;
    pattern->timing.format       = ATE_FMT_NRZ;

    uint8_t mask = (uint8_t)((1 << num_pins) - 1);

    /* Walking ones phase */
    for (uint32_t i = 0; i < num_pins; i++) {
        pattern->vectors[i].drive_state = ATE_DRV_H | ATE_DRV_L;
        pattern->vectors[i].data_value  = (uint8_t)(1 << i);
        pattern->vectors[i].pin_mask    = mask;
    }

    /* All zeros phase (to catch stuck-at-1) */
    for (uint32_t i = 0; i < num_pins; i++) {
        pattern->vectors[num_pins + i].drive_state = ATE_DRV_H | ATE_DRV_L;
        pattern->vectors[num_pins + i].data_value  = 0;
        pattern->vectors[num_pins + i].pin_mask    = mask;
    }

    return true;
}

/* --- L5: Walking Zeros Pattern --- */

/**
 * Walking zeros: each pin toggles 0 while others are 1.
 * Complement of walking ones — detects stuck-at-0 on the
 * "all 1s" background and stuck-at-1 on the walking 0 pin.
 *
 * Complexity: O(num_pins)
 */
bool ate_digital_generate_walking_zeros(AteDigitalPattern *pattern,
                                         uint32_t num_pins)
{
    if (!pattern || num_pins == 0 || num_pins > 8) return false;

    size_t total = (size_t)num_pins * 2;
    pattern->num_vectors = total;
    pattern->pin_count   = num_pins;
    pattern->vectors = (AteVector *)calloc(total, sizeof(AteVector));
    if (!pattern->vectors) return false;
    strncpy(pattern->pattern_name, "walking_zeros", 63);

    pattern->timing.t_cycle_ns   = 100.0;
    pattern->timing.t_drive_on_ns = 5.0;
    pattern->timing.t_strobe_ns  = 50.0;
    pattern->timing.t_hold_ns    = 5.0;
    pattern->timing.format       = ATE_FMT_NRZ;

    uint8_t mask = (uint8_t)((1 << num_pins) - 1);
    uint8_t all_ones = mask;

    /* Walking zeros phase */
    for (uint32_t i = 0; i < num_pins; i++) {
        pattern->vectors[i].drive_state = ATE_DRV_H | ATE_DRV_L;
        pattern->vectors[i].data_value  = (uint8_t)(all_ones & ~(1 << i));
        pattern->vectors[i].pin_mask    = mask;
    }

    /* All ones phase (to catch stuck-at-0) */
    for (uint32_t i = 0; i < num_pins; i++) {
        pattern->vectors[num_pins + i].drive_state = ATE_DRV_H | ATE_DRV_L;
        pattern->vectors[num_pins + i].data_value  = all_ones;
        pattern->vectors[num_pins + i].pin_mask    = mask;
    }

    return true;
}

/* --- L6: Digital Pattern Execution --- */

/**
 * Execute a digital pattern: drive each vector, compare against
 * expected values at strobe time.
 *
 * Models the DUT as: output = input (ideal pass-through).
 * For real DUT, the output would depend on the device function.
 *
 * In production ATE, the pin electronics card generates
 * the drive signals and latches the compare result at the
 * strobe edge.
 *
 * Complexity: O(num_vectors * pin_count)
 */
bool ate_digital_execute(const AteDigitalPattern *pattern,
                          AteDigitalResult *result)
{
    if (!pattern || !result) return false;

    memset(result, 0, sizeof(AteDigitalResult));
    result->pattern_passed = true;
    result->failing_vector_index = (size_t)-1;

    /* First verify timing closure for t_prop = 5ns */
    double setup_m, hold_m;
    if (!ate_digital_timing_closure(&pattern->timing, 5.0,
                                     &setup_m, &hold_m)) {
        /* Timing violation — cannot execute reliably */
        result->pattern_passed = false;
        return false;
    }

    for (size_t i = 0; i < pattern->num_vectors; i++) {
        AteVector *vec = &pattern->vectors[i];
        uint8_t driven  = vec->data_value;
        uint8_t expected = driven; /* ideal DUT: output = input */

        /* Check each pin */
        for (uint32_t pin = 0; pin < pattern->pin_count; pin++) {
            uint8_t bit_mask = (uint8_t)(1 << pin);
            if (!(vec->pin_mask & bit_mask)) continue;

            uint8_t driven_bit  = (driven  & bit_mask) ? 1 : 0;
            uint8_t expect_bit  = (expected & bit_mask) ? 1 : 0;

            if (driven_bit != expect_bit) {
                result->total_failures++;
                if (result->failing_vector_index == (size_t)-1) {
                    result->failing_vector_index = i;
                    result->failing_pin = pin;
                    result->expected_value = expect_bit;
                    result->actual_value   = driven_bit;
                }
            }
        }

        result->total_vectors_run++;
    }

    result->pattern_passed = (result->total_failures == 0);
    return true;
}

/* --- L1: Cycle Time from Data Rate --- */

double ate_digital_cycle_time_from_rate(double data_rate_mbps)
{
    if (data_rate_mbps <= 0.0) return INFINITY;
    return 1000.0 / data_rate_mbps; /* period_ns = 1000 / rate_Mbps */
}

/* --- L6: Schmoo Plot Search --- */

/**
 * Schmoo plot: 2D parameter sweep to find the pass/fail region.
 *
 * Varies VDD (Y axis) and cycle time (X axis) to map out
 * the operating region of a digital DUT.
 *
 * The resulting grid shows:
 *   - Minimum VDD for operation
 *   - Maximum frequency (minimum cycle time)
 *   - Fmax vs VDD curve (shmoo boundary)
 *
 * Reference: Baker, "CMOS Circuit Design, Layout, and Simulation",
 *   4th Edition, Chapter 18 (Test)
 *
 * Complexity: O(n_vdd * n_cycle)
 */
int ate_digital_schmoo_search(const double *vdd_values,
                               const double *cycle_values,
                               size_t n_vdd, size_t n_cycle,
                               AteResult *result_grid)
{
    if (!vdd_values || !cycle_values || !result_grid) return 0;
    if (n_vdd == 0 || n_cycle == 0) return 0;

    int pass_count = 0;

    for (size_t v = 0; v < n_vdd; v++) {
        double vdd = vdd_values[v];
        for (size_t c = 0; c < n_cycle; c++) {
            double cycle = cycle_values[c];

            /* Simple model: DUT passes if VDD > Vmin and cycle > Tmin */
            double vmin = 2.7;  /* minimum operating voltage */
            double tmin = 10.0; /* minimum cycle time (100MHz max) */

            size_t idx = v * n_cycle + c;
            if (vdd >= vmin && cycle >= tmin) {
                result_grid[idx] = ATE_RESULT_PASS;
                pass_count++;
            } else {
                result_grid[idx] = ATE_RESULT_FAIL;
            }
        }
    }

    return pass_count;
}

/* --- L4: Minimum Detectable Pulse Width --- */

/**
 * Rule of thumb: t_rise (10%-90%) = 0.35 / BW
 * where BW is the -3dB bandwidth in Hz.
 *
 * Minimum pulse width ≈ t_rise (for the pulse to reach full amplitude)
 * If the pulse is shorter than t_rise, the signal doesn't reach
 * the full logic level, causing timing errors.
 *
 * Example: BW = 500 MHz → t_rise = 0.7 ns
 *
 * Reference: Bogatin, "Signal and Power Integrity — Simplified",
 *   Chapter 2 (Time and Frequency Domains)
 *
 * Complexity: O(1)
 */
double ate_digital_min_pulse_width(double bandwidth_hz)
{
    if (bandwidth_hz <= 0.0) return INFINITY;
    return (0.35 / bandwidth_hz) * 1e9; /* result in ns */
}

/* --- L6: Eye Diagram Opening --- */

/**
 * Horizontal eye opening at a given BER target.
 *
 * For random jitter with Gaussian distribution:
 *   eye_width = UI - 2 * Q * σ_tj
 * where Q = sqrt(2) * erfinv(1 - 2*BER)
 *
 * The Q-factor maps BER to sigma multiples.
 * For BER = 1e-12 (common target), Q ≈ 7.03.
 *
 * Reference: Li, "Jitter, Noise, and Signal Integrity at
 *   High-Speed", Prentice Hall, 2007
 *
 * Complexity: O(1)
 */
double ate_digital_eye_opening(double ui_ns, double sigma_tj,
                                double ber_target)
{
    if (sigma_tj < 0.0) sigma_tj = 0.0;
    if (ber_target <= 0.0 || ber_target >= 0.5) ber_target = 1e-12;

    double q = ate_digital_q_factor(ber_target);
    double opening = ui_ns - 2.0 * q * sigma_tj;
    if (opening < 0.0) opening = 0.0;
    return opening;
}

/* --- L3: Q-Factor for BER --- */

/**
 * Q-factor relates BER to signal-to-noise ratio for
 * binary signaling with Gaussian noise.
 *
 * BER = 0.5 * erfc(Q / sqrt(2))
 * Q = sqrt(2) * erfinv(1 - 2*BER)
 *
 * Approximated via the inverse complementary error function.
 * Uses the rational approximation from Winitzki (2008).
 *
 * Common BER → Q mapping:
 *   BER=1e-3 → Q≈3.09
 *   BER=1e-6 → Q≈4.75
 *   BER=1e-9 → Q≈6.00
 *   BER=1e-12→ Q≈7.03
 *   BER=1e-15→ Q≈7.94
 *
 * Reference: Winitzki, "A handy approximation for the error
 *   function and its inverse", 2008
 *
 * Complexity: O(1)
 */
double ate_digital_q_factor(double ber)
{
    if (ber <= 0.0) return 10.0;
    if (ber >= 0.5) return 0.0;

    /* Inverse erfc approximation */
    double x = 1.0 - 2.0 * ber; /* = erf(z) */
    if (fabs(x) >= 1.0) x = copysign(0.999999, x);

    /* Rational approximation for inverse erf */
    double a = 0.147;
    double sign = (x >= 0) ? 1.0 : -1.0;
    double t = log(1.0 - x * x);
    double t2 = 2.0 / (M_PI * a) + t / 2.0;
    double z = sign * sqrt(sqrt(t2 * t2 - t / a) - t2);

    return z * M_SQRT2; /* Q = sqrt(2) * erfinv(1-2*BER) */
}

/* --- L5: Pin Timing Deskew --- */

/**
 * Trace length matching: differences in PCB trace lengths
 * cause different arrival times at the DUT.
 *
 * Propagation delay on FR4 ≈ 150-170 ps/inch (5.7 ps/mm).
 *
 * For DDR memory testing with 200ps UI, a 10mm length mismatch
 * causes 57ps skew = 28% of UI → must be deskewed.
 *
 * Deskew: adjust edge placement to compensate for length mismatch.
 * Longer trace → drive earlier (negative adjustment).
 *
 * Reference: Hall & Heck, "Advanced Signal Integrity for
 *   High-Speed Digital Designs", Chapter 11
 *
 * Complexity: O(1)
 */
double ate_digital_deskew_edge(double nominal_edge_ps,
                                double trace_length_diff_mm,
                                double tpd_per_mm)
{
    return nominal_edge_ps - trace_length_diff_mm * tpd_per_mm;
}

/* --- L6: Period Jitter --- */

/**
 * Period jitter: deviation of each period from the mean.
 *
 * Given consecutive cycle time measurements T_1, T_2, ..., T_N:
 *   Mean period: T_mean = (1/N) * Σ T_i
 *   Period jitter: J_i = T_i - T_mean
 *   RMS jitter: sqrt( (1/N) * Σ J_i² )
 *   Peak-to-peak: max(J_i) - min(J_i)
 *
 * For a PLL with RMS jitter < 10ps, the pk-pk jitter over
 * 10,000 cycles is approximately 14*RMS (for Gaussian).
 *
 * Reference: IEEE Std 2414, "Standard Jitter and Phase Noise"
 *
 * Complexity: O(n)
 */
void ate_digital_period_jitter(const double *periods_ns, size_t n,
                                double *rms_jitter, double *pkpk_jitter)
{
    if (!periods_ns || n < 2) {
        if (rms_jitter)  *rms_jitter  = 0.0;
        if (pkpk_jitter) *pkpk_jitter = 0.0;
        return;
    }

    /* Compute mean period */
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += periods_ns[i];
    }
    double mean = sum / (double)n;

    /* Compute jitter values */
    double rms_sq = 0.0;
    double j_min = INFINITY, j_max = -INFINITY;

    for (size_t i = 0; i < n; i++) {
        double jitter = periods_ns[i] - mean;
        rms_sq += jitter * jitter;
        if (jitter < j_min) j_min = jitter;
        if (jitter > j_max) j_max = jitter;
    }

    if (rms_jitter)  *rms_jitter  = sqrt(rms_sq / (double)n);
    if (pkpk_jitter) *pkpk_jitter = j_max - j_min;
}

/* --- Test Point Selection for JTAG --- */

/**
 * Test Point Insertion: select N best nodes for adding
 * scan/observe points to improve fault coverage.
 *
 * Simple heuristic: select nodes with highest SCOAP
 * observability and lowest controllability as observation
 * points, and vice versa for control points.
 *
 * For each candidate node:
 *   score = w_controllability * (cc_max - cc_node) +
 *           w_observability * (co_max - co_node)
 * where higher score = better test point candidate.
 *
 * Reference: Chickermane & Patel, "An Optimization Based
 *   Approach to the Partial Scan Design Problem", ITC 1990
 *
 * Complexity: O(num_nodes) for scoring
 */
void ate_test_point_select(const uint32_t *cc0, const uint32_t *cc1,
                            const uint32_t *co,
                            size_t num_nodes, size_t num_select,
                            size_t *selected_indices)
{
    if (!cc0 || !cc1 || !co || !selected_indices || num_nodes == 0) return;

    /* Find max values for normalization */
    uint32_t cc_max = 0, co_max = 0;
    for (size_t i = 0; i < num_nodes; i++) {
        uint32_t cc = (cc0[i] > cc1[i]) ? cc0[i] : cc1[i];
        if (cc > cc_max) cc_max = cc;
        if (co[i] > co_max) co_max = co[i];
    }

    /* Compute scores (simple greedy: pick highest scoring nodes) */
    double *scores = (double *)malloc(num_nodes * sizeof(double));
    bool   *picked = (bool *)calloc(num_nodes, sizeof(bool));

    for (size_t i = 0; i < num_nodes; i++) {
        uint32_t cc = (cc0[i] > cc1[i]) ? cc0[i] : cc1[i];
        double cc_score = (cc_max > 0) ? (double)(cc_max - cc) / (double)cc_max : 0.0;
        double co_score = (co_max > 0) ? (double)(co_max - co[i]) / (double)co_max : 0.0;
        scores[i] = cc_score + co_score;
    }

    size_t n_selected = 0;
    while (n_selected < num_select && n_selected < num_nodes) {
        double best_score = -1.0;
        size_t best_idx = 0;
        for (size_t i = 0; i < num_nodes; i++) {
            if (!picked[i] && scores[i] > best_score) {
                best_score = scores[i];
                best_idx = i;
            }
        }
        if (best_score < 0.0) break;
        picked[best_idx] = true;
        selected_indices[n_selected++] = best_idx;
    }

    free(scores);
    free(picked);
}

/* --- Pseudorandom Pattern Generation (LFSR) --- */

/**
 * Linear Feedback Shift Register (LFSR) for pseudo-random
 * pattern generation.
 *
 * Used for BIST pattern generation and stress testing.
 * Polynomial: x^16 + x^5 + x^3 + x^2 + 1 (primitive).
 *
 * LFSR generates 2^N - 1 unique patterns before repeating,
 * providing excellent fault coverage for random-pattern-resistant
 * faults when combined with weighted random patterns.
 *
 * Reference: Bardell, McAnney & Savir, "Built-In Test for
 *   VLSI: Pseudorandom Techniques", Wiley, 1987
 *
 * Complexity: O(num_patterns)
 */
uint16_t ate_lfsr_next(uint16_t state) {
    /* x^16 + x^5 + x^3 + x^2 + 1 */
    uint16_t feedback = ((state >> 5) ^ (state >> 3) ^ (state >> 2) ^ state) & 1;
    return (state >> 1) | (feedback << 15);
}

void ate_lfsr_generate_patterns(uint16_t seed, size_t num_patterns,
                                 uint16_t *patterns)
{
    if (!patterns || num_patterns == 0) return;

    uint16_t state = seed;
    for (size_t i = 0; i < num_patterns; i++) {
        patterns[i] = state;
        state = ate_lfsr_next(state);
    }
}
