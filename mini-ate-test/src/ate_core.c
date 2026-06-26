/**
 * ate_core.c — Core ATE Implementation
 *
 * Implements foundational ATE functions: guard band, binning,
 * yield computation, temperature correction, sample sizing,
 * PAT limits, and escape probability.
 *
 * Part of mini-ate-test / mini-electronic-info Module 19
 *
 * Knowledge Coverage:
 *   L1: guard band, test limits, bin classification
 *   L2: test flow resolution, multi-site efficiency
 *   L3: guard band math, temperature correction (Arrhenius/quadratic)
 *   L4: measurement uncertainty propagation, sample size from CLT
 *   L5: Part Average Testing (PAT) per AEC-Q001
 */

#include "ate_core.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* --- L1: Guard Band Computation --- */

/**
 * Guard band = k * sigma_meas
 * Lower test limit = lower_spec + guard_band (tighten lower)
 * Upper test limit = upper_spec - guard_band (tighten upper)
 *
 * The guard band prevents false acceptance of out-of-spec devices
 * due to measurement uncertainty.
 *
 * Reference: ISO 14253-1:2017, "Decision rules for
 * proving conformance or non-conformance with specifications"
 *
 * For 95% consumer risk (k=2):  guard covers ±2*sigma → ~95.45% CI
 * For 99.7% consumer risk (k=3):  guard covers ±3*sigma
 *
 * Complexity: O(1)
 */
void ate_compute_guard_band(double spec_lo, double spec_hi,
                            double sigma_meas, double k_factor,
                            AteTestLimits *limits)
{
    if (!limits) return;

    double guard = k_factor * sigma_meas;

    limits->lower_test_limit = spec_lo + guard;
    limits->upper_test_limit = spec_hi - guard;
    limits->lower_spec_limit = spec_lo;
    limits->upper_spec_limit = spec_hi;
    limits->guard_band_low    = guard;
    limits->guard_band_high   = guard;

    /* If guard exceeds half the spec range, clip test limits
       to midpoint — measurement incapable for this spec */
    double half_range = (spec_hi - spec_lo) / 2.0;
    if (guard >= half_range) {
        double midpoint = (spec_lo + spec_hi) / 2.0;
        limits->lower_test_limit = midpoint;
        limits->upper_test_limit = midpoint;
        limits->guard_band_low   = half_range;
        limits->guard_band_high  = half_range;
    }
}

/* --- L1: Result Classification --- */

AteResult ate_classify_result(double value, const AteTestLimits *limits)
{
    if (!limits) return ATE_RESULT_NOT_TESTED;

    /* Outside specification limits → clear FAIL */
    if (value < limits->lower_spec_limit || value > limits->upper_spec_limit)
        return ATE_RESULT_FAIL;

    /* Inside test limits → PASS (comfortably within spec) */
    if (value >= limits->lower_test_limit && value <= limits->upper_test_limit)
        return ATE_RESULT_PASS;

    /* Between test limit and spec limit → MARGINAL (guard band region) */
    return ATE_RESULT_MARGINAL;
}

/* --- L2: Final Bin Resolution --- */

/**
 * Bin resolution follows priority order:
 * 1. Shorts (safety-critical)
 * 2. Opens (no connectivity)
 * 3. Parametric failures
 * 4. Functional failures
 * 5. Speed (works, but not at rated speed)
 * 6. Good (all passed)
 *
 * This matches industry practice where hard failures are
 * prioritized over soft/performance failures.
 *
 * Complexity: O(n) where n = num_steps
 */
AteBin ate_resolve_final_bin(const AteResult *results,
                             const char **step_names,
                             size_t num_steps)
{
    if (!results || num_steps == 0) return ATE_BIN_NOT_TESTED;

    AteBin final_bin = ATE_BIN_GOOD;
    bool has_marginal = false;

    for (size_t i = 0; i < num_steps; i++) {
        if (results[i] == ATE_RESULT_FAIL) {
            /* Determine bin type from step name */
            if (step_names && step_names[i]) {
                if (strstr(step_names[i], "short") ||
                    strstr(step_names[i], "SHORT"))
                    return ATE_BIN_SHORT;
                if (strstr(step_names[i], "open") ||
                    strstr(step_names[i], "OPEN") ||
                    strstr(step_names[i], "cont"))
                    final_bin = ATE_BIN_OPEN;
                else if (strstr(step_names[i], "param") ||
                         strstr(step_names[i], "leak") ||
                         strstr(step_names[i], "VOH") ||
                         strstr(step_names[i], "VOL") ||
                         strstr(step_names[i], "IDD"))
                    final_bin = ATE_BIN_PARAM_FAIL;
                else if (strstr(step_names[i], "func") ||
                         strstr(step_names[i], "vector") ||
                         strstr(step_names[i], "pattern"))
                    final_bin = ATE_BIN_FUNC_FAIL;
                else if (strstr(step_names[i], "speed") ||
                         strstr(step_names[i], "timing"))
                    final_bin = ATE_BIN_SPEED_FAIL;
                else if (strstr(step_names[i], "analog") ||
                         strstr(step_names[i], "ADC") ||
                         strstr(step_names[i], "DAC"))
                    final_bin = ATE_BIN_ANALOG_FAIL;
                else if (strstr(step_names[i], "RF") ||
                         strstr(step_names[i], "rf"))
                    final_bin = ATE_BIN_RF_FAIL;
                else
                    final_bin = ATE_BIN_PARAM_FAIL;
            }

            /* Short circuit return: shorts detected → immediate */
            if (results[i] == ATE_RESULT_FAIL &&
                step_names && step_names[i] &&
                strstr(step_names[i], "short"))
                return ATE_BIN_SHORT;
        } else if (results[i] == ATE_RESULT_MARGINAL) {
            has_marginal = true;
        }
    }

    /* If any fail was found beyond short, return the worst non-short bin */
    if (final_bin != ATE_BIN_GOOD)
        return final_bin;

    /* All passed but some were marginal → quality hold for investigation */
    if (has_marginal)
        return ATE_BIN_QUALITY_HOLD;

    return ATE_BIN_GOOD;
}

/* --- L2: Yield Computation --- */

double ate_compute_yield(const uint32_t *bin_counts, size_t num_bins)
{
    if (!bin_counts || num_bins == 0) return 0.0;

    uint32_t total = 0;
    for (size_t i = 0; i < num_bins; i++) {
        total += bin_counts[i];
    }
    if (total == 0) return 0.0;

    double good = (double)bin_counts[ATE_BIN_GOOD];
    return good / (double)total;
}

/* --- L1: PPM Defective --- */

double ate_compute_ppm(uint32_t num_bad, uint32_t total)
{
    if (total == 0) return 0.0;
    return ((double)num_bad / (double)total) * 1e6;
}

/* --- L2: Test Time Estimation --- */

/**
 * Total test time model:
 *   T_total = T_handler + Σ T_step_i
 * where T_handler = index_time + contact_time + binning_time + unload_time.
 *
 * For multi-site: amortized_time = T_total / N_sites (if fully parallel)
 * but resource contention adds overhead.
 *
 * Reference: SIA Roadmap, "Test and Test Equipment", 2005
 *
 * Complexity: O(n)
 */
double ate_estimate_test_time(const double *step_times, size_t num_steps,
                              double t_handler)
{
    if (!step_times || num_steps == 0) return t_handler;

    double total = t_handler;
    for (size_t i = 0; i < num_steps; i++) {
        total += step_times[i];
    }
    return total;
}

/* --- L2: Multi-site Throughput --- */

/**
 * Multi-site efficiency model:
 *   Effective throughput = N_sites * (1 - overhead)
 *
 * Overhead sources: resource sharing (shared PMU), index time
 * (all sites move together), test program serial sections.
 *
 * With 0% overhead: N_sites = 4 gives 4x throughput.
 * Typical overhead: 10-20% due to shared resources.
 *
 * Complexity: O(1)
 */
double ate_multisite_throughput(uint32_t num_sites, double overhead)
{
    if (num_sites == 0 || overhead >= 1.0 || overhead < 0.0) return 0.0;
    return (double)num_sites * (1.0 - overhead);
}

/* --- L3: Temperature Correction --- */

/**
 * Semiconductor parameter temperature correction using
 * the standard quadratic model.
 *
 * V(T) = V(T0) * (1 + TC1*(T-T0) + TC2*(T-T0)²)
 *
 * TC1: linear temperature coefficient (ppm/°C)
 * TC2: quadratic temperature coefficient (ppb/°C²)
 *
 * This model is used for:
 *   - Bandgap voltage references (TC1 ~ 10-50 ppm/°C)
 *   - ADC/DAC reference drift
 *   - Resistor temperature dependence
 *
 * For TC1 and TC2 given in ppm and ppb, convert internally.
 *
 * Reference: Widlar, "New Developments in IC Voltage Regulators",
 *   IEEE JSSC, 1971 (bandgap reference temperature compensation)
 *
 * Complexity: O(1)
 */
double ate_temp_correct(double value_at_t0, double temp_current,
                        double temp_ref, double tc1, double tc2)
{
    double delta_t  = temp_current - temp_ref;
    double tc1_frac = tc1 * 1e-6;   /* ppm → fraction */
    double tc2_frac = tc2 * 1e-9;   /* ppb → fraction */

    double correction = 1.0 + tc1_frac * delta_t + tc2_frac * delta_t * delta_t;
    return value_at_t0 * correction;
}

/* --- L4: Sample Size for Statistical Limits --- */

/**
 * Based on Central Limit Theorem: sample mean ≈ N(μ, σ²/n)
 * Margin of error = Z * σ / sqrt(n)
 * Therefore: n = (Z * σ / margin)²
 *
 * Z for confidence level:
 *   90% → 1.645
 *   95% → 1.960
 *   99% → 2.576
 *   99.9% → 3.291
 *
 * Uses rational approximation of probit function:
 *   Z(p) = t - (c0 + c1*t + c2*t²) / (1 + d1*t + d2*t² + d3*t³)
 *   where t = sqrt(-2*ln(1-p))
 *
 * Reference: Abramowitz & Stegun, Handbook of Mathematical Functions,
 *   26.2.23 (rational approximation of inverse normal CDF)
 *
 * Complexity: O(1)
 */
size_t ate_sample_size_for_limits(double sigma, double margin,
                                  double confidence)
{
    if (sigma <= 0.0 || margin <= 0.0 || confidence <= 0.0) return 1;
    if (confidence >= 1.0) confidence = 0.9999;

    /* Rational approximation for Z-score (probit) */
    double p = (1.0 + confidence) / 2.0;
    if (p <= 0.5) return 1;
    double q = 1.0 - p;
    double t = sqrt(-2.0 * log(q));

    /* Constants from Abramowitz & Stegun 26.2.23 */
    double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
    double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;

    double z = t - (c0 + c1 * t + c2 * t * t) /
                    (1.0 + d1 * t + d2 * t * t + d3 * t * t * t);

    double n = (z * sigma / margin) * (z * sigma / margin);
    size_t result = (size_t)ceil(n);
    return (result < 1) ? 1 : result;
}

/* --- L5: Part Average Testing (PAT) Limits --- */

/**
 * PAT limits per AEC-Q001:
 *   Limit = μ ± k * σ
 *
 * Where k is typically 6 (six-sigma PAT) or higher for automotive.
 *
 * Uses numerically stable two-pass algorithm:
 *   Pass 1: compute mean
 *   Pass 2: compute variance = Σ(x_i - μ)² / (n-1)
 *
 * The two-pass approach is more accurate than the single-pass
 * Welford method when n is small (< 1000) and avoids catastrophic
 * cancellation.
 *
 * Reference: AEC-Q001 Rev-D, "Guidelines for Part Average Testing",
 *   Automotive Electronics Council
 *
 * Complexity: O(n)
 */
void ate_pat_limits(const double *values, size_t n, double k_sigma,
                    double *lower, double *upper)
{
    if (!values || n < 2 || !lower || !upper) {
        if (lower) *lower = 0.0;
        if (upper) *upper = 0.0;
        return;
    }

    /* Compute mean */
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += values[i];
    }
    double mean = sum / (double)n;

    /* Compute sample standard deviation */
    double var_sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        double diff = values[i] - mean;
        var_sum += diff * diff;
    }
    double sigma = sqrt(var_sum / (double)(n - 1));

    double spread = k_sigma * sigma;
    *lower = mean - spread;
    *upper = mean + spread;
}

/* --- L4: Test Escape Probability --- */

/**
 * Probability that a defective device passes the test
 * (false accept / consumer's risk).
 *
 * For a device exactly at the specification limit,
 * the probability that measurement noise pushes the
 * measured value inside the test limit is:
 *   P_escape = Φ(-k)
 *
 * where k is the guard band multiplier in sigma units,
 * and Φ is the standard normal CDF.
 *
 * Uses the Abramowitz & Stegun approximation for Φ(x).
 *
 * Example results:
 *   k=2: P_escape ≈ 0.0228 (2.28% — ~22,750 ppm)
 *   k=3: P_escape ≈ 0.00135 (0.135% — ~1,350 ppm)
 *   k=4: P_escape ≈ 3.17e-5 (~32 ppm)
 *   k=6: P_escape ≈ 9.87e-10 (~1 ppb)
 *
 * This is why automotive (AEC-Q001) uses k=6: to achieve
 * near-zero test escapes for safety-critical applications.
 *
 * Complexity: O(1)
 */
double ate_escape_probability(double k_factor)
{
    if (k_factor <= 0.0) return 0.5; /* no guard band → 50% escape */

    double x = -k_factor;
    double abs_x = fabs(x);

    /* Standard normal CDF approximation
       Abramowitz & Stegun 7.1.26, error < 1.5e-7 */
    double t = 1.0 / (1.0 + 0.2316419 * abs_x);
    double d = 0.3989422804014327; /* 1/sqrt(2*pi) */
    double poly = t * (0.319381530 +
                       t * (-0.356563782 +
                       t * (1.781477937 +
                       t * (-1.821255978 +
                       t * 1.330274429))));
    double cdf = 1.0 - d * exp(-0.5 * abs_x * abs_x) * poly;

    /* For negative x (P_escape case), CDF of negative = 1 - CDF of |x| */
    if (x < 0.0) {
        return 1.0 - cdf;
    }
    return cdf;
}

/* --- Core Function: DUT measurement processing --- */

/**
 * Process a single Pin Electronics measurement and classify.
 * Computes: (a) raw measurement, (b) noise estimate,
 * (c) continuity pass/fail, (d) leakage pass/fail.
 *
 * Complexity: O(1)
 */
AteResult ate_process_pin_measurement(AtePinRecord *record,
                                       const AteTestLimits *v_limits,
                                       const AteTestLimits *i_limits)
{
    if (!record) return ATE_RESULT_NOT_TESTED;

    /* Continuity check: if forcing voltage, must see reasonable current */
    if (record->voltage_forced > 0.01) {
        /* For continuity, current should be > threshold */
        double r_est = record->voltage_forced / fmax(record->current_measured, 1e-12);
        /* Short if R < 1 ohm, Open if R > 10 Mohm */
        if (r_est < 1.0) {
            record->continuity = ATE_RESULT_FAIL; /* short */
        } else if (r_est > 10e6) {
            record->continuity = ATE_RESULT_FAIL; /* open */
        } else {
            record->continuity = ATE_RESULT_PASS;
        }
    }

    /* Classify voltage and current measurements */
    /* (Uses the caller's limit sets) */
    if (v_limits) {
        AteResult v_result = ate_classify_result(record->voltage_measured, v_limits);
        if (v_result != ATE_RESULT_PASS && record->continuity == ATE_RESULT_PASS)
            return v_result;
    }

    if (i_limits) {
        AteResult i_result = ate_classify_result(record->current_measured, i_limits);
        if (i_result != ATE_RESULT_PASS)
            return i_result;
    }

    if (record->continuity == ATE_RESULT_FAIL)
        return ATE_RESULT_FAIL;

    return ATE_RESULT_PASS;
}

/* --- Statistical Binning: Dynamic Part Average Testing (DPAT) --- */

/**
 * Dynamic PAT: continuously update limits as more parts are tested.
 * Uses Welford's online algorithm for mean and variance.
 *
 * Reference: Welford, "Note on a method for calculating
 * corrected sums of squares and products", Technometrics, 1962
 *
 * For k samples processed:
 *   M1 = M1_prev + (x - M1_prev) / k
 *   M2 = M2_prev + (x - M1_prev) * (x - M1)
 *   mean = M1, variance = M2 / (k-1)
 *
 * Complexity: O(1) per update
 */
typedef struct {
    double m1;       /* running mean */
    double m2;       /* running sum of squared differences */
    size_t count;    /* number of samples processed */
} AteRunningStats;

static void running_stats_init(AteRunningStats *rs) {
    rs->m1 = 0.0;
    rs->m2 = 0.0;
    rs->count = 0;
}

static void running_stats_update(AteRunningStats *rs, double x) {
    rs->count++;
    double delta = x - rs->m1;
    rs->m1 += delta / (double)rs->count;
    double delta2 = x - rs->m1;
    rs->m2 += delta * delta2;
}

static double running_stats_mean(const AteRunningStats *rs) {
    return rs->m1;
}

static double running_stats_variance(const AteRunningStats *rs) {
    if (rs->count < 2) return 0.0;
    return rs->m2 / (double)(rs->count - 1);
}

static double running_stats_sigma(const AteRunningStats *rs) {
    return sqrt(running_stats_variance(rs));
}

/**
 * Dynamic PAT limit computation.
 * Continuously updates statistics and computes
 * dynamic limits for real-time outlier detection.
 *
 * Uses the Welford running stats internally.
 *
 * Reference: Nappi et al., "Dynamic PAT for
 * Automotive IC Testing", ITC 2018
 *
 * Complexity: O(1) amortized per part
 */
void ate_dynamic_pat_update(double new_measurement,
                             double k_sigma,
                             double *running_mean,
                             double *running_variance,
                             size_t *count,
                             double *lower_limit,
                             double *upper_limit)
{
    AteRunningStats rs;
    running_stats_init(&rs);

    /* Initialize from incoming state */
    rs.m1 = *running_mean;
    rs.m2 = (*running_variance) * (double)(*count > 1 ? *count - 1 : 0);
    rs.count = *count;

    running_stats_update(&rs, new_measurement);

    *running_mean     = running_stats_mean(&rs);
    *running_variance = running_stats_variance(&rs);
    *count            = rs.count;

    double sigma  = running_stats_sigma(&rs);
    double spread = k_sigma * sigma;
    *lower_limit = rs.m1 - spread;
    *upper_limit = rs.m1 + spread;
}

/* --- Cpk (Process Capability Index) --- */

/**
 * Compute Cpk for a test parameter.
 * Cpk = min( (USL - μ) / (3σ), (μ - LSL) / (3σ) )
 *
 * Cpk ≥ 1.33: capable (4-sigma process)
 * Cpk ≥ 1.67: well capable (5-sigma process)
 * Cpk ≥ 2.00: excellent (6-sigma process — automotive target)
 *
 * Reference: Juran's Quality Handbook, Chapter 22
 *
 * Complexity: O(n)
 */
double ate_process_cpk(const double *values, size_t n,
                       double lsl, double usl)
{
    if (!values || n < 2) return 0.0;

    double sum = 0.0, sum_sq = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += values[i];
        sum_sq += values[i] * values[i];
    }
    double mean = sum / (double)n;
    double variance = (sum_sq - sum * sum / (double)n) / (double)(n - 1);
    if (variance < 0.0) variance = 0.0;
    double sigma = sqrt(variance);
    if (sigma < 1e-15) return INFINITY;

    double cpu = (usl - mean) / (3.0 * sigma);
    double cpl = (mean - lsl) / (3.0 * sigma);
    return fmin(cpu, cpl);
}

/* --- Repeatability (Gauge R&R) --- */

/**
 * Compute measurement repeatability as % of tolerance.
 * Used in Gauge Repeatability & Reproducibility (GR&R) studies.
 *
 * EV (Equipment Variation) = 5.15 * sigma_measurement
 *   (5.15 = multiplier for 99% spread of normal distribution)
 * %EV = EV / (USL - LSL) * 100%
 *
 * GR&R criteria:
 *   < 10%: acceptable
 *   10-30%: marginal (may be acceptable based on application)
 *   > 30%: unacceptable
 *
 * Reference: AIAG MSA Manual, 4th Edition, 2010
 *
 * Complexity: O(n)
 */
double ate_gauge_rr_percent(const double *repeated_measurements, size_t n,
                             double lsl, double usl)
{
    if (!repeated_measurements || n < 2) return 100.0;

    double sum = 0.0, sum_sq = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += repeated_measurements[i];
        sum_sq += repeated_measurements[i] * repeated_measurements[i];
    }
    double variance = (sum_sq - sum * sum / (double)n) / (double)(n - 1);
    if (variance < 0.0) variance = 0.0;
    double sigma = sqrt(variance);
    double tolerance = usl - lsl;
    if (tolerance <= 0.0) return 100.0;

    double ev = 5.15 * sigma;  /* 99% spread of normal dist */
    return (ev / tolerance) * 100.0;
}
