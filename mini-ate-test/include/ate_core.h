/**
 * ate_core.h — Core ATE Definitions and System Model
 *
 * Part of mini-ate-test (Automatic Test Equipment)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Coverage:
 *   L1 Definitions: DUT, test station, site, handler/prober, load board,
 *                   test program, test flow, binning, pin electronics,
 *                   measurement uncertainty, guard band
 *   L2 Core Concepts: Test insertion flow (wafer sort → package test →
 *                   final test), multi-site testing, concurrent test
 *
 * References:
 *   - Burns & Roberts, "An Introduction to Mixed-Signal IC Test and
 *     Measurement", Oxford, 2001
 *   - Bushnell & Agrawal, "Essentials of Electronic Testing",
 *     Kluwer, 2000
 *   - JESD47, "Stress-Test-Driven Qualification of Integrated Circuits",
 *     JEDEC
 */

#ifndef ATE_CORE_H
#define ATE_CORE_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* === L1: Core Type Definitions === */

/** Result of a single test measurement */
typedef enum {
    ATE_RESULT_PASS = 0,
    ATE_RESULT_FAIL = 1,
    ATE_RESULT_MARGINAL = 2,   /* within guard band but not comfortably */
    ATE_RESULT_NOT_TESTED = 3,
    ATE_RESULT_ABORTED = 4     /* test could not complete */
} AteResult;

/** Device Under Test (DUT) bin classification */
typedef enum {
    ATE_BIN_GOOD = 0,          /* fully functional, all specs met */
    ATE_BIN_OPEN = 1,          /* open circuit / continuity failure */
    ATE_BIN_SHORT = 2,         /* short circuit detected */
    ATE_BIN_PARAM_FAIL = 3,    /* DC parametric out of spec */
    ATE_BIN_FUNC_FAIL = 4,     /* functional vector mismatch */
    ATE_BIN_SPEED_FAIL = 5,    /* fails at rated speed but passes slower */
    ATE_BIN_IDD_FAIL = 6,      /* excessive supply current */
    ATE_BIN_TIMING_FAIL = 7,   /* AC timing violation */
    ATE_BIN_ANALOG_FAIL = 8,   /* analog/mixed-signal out of spec */
    ATE_BIN_RF_FAIL = 9,       /* RF parameter fail */
    ATE_BIN_RETEST = 10,       /* needs re-probe or re-test */
    ATE_BIN_QUALITY_HOLD = 11, /* for quality investigation */
    ATE_BIN_NOT_TESTED = 12,   /* device was not tested */
    ATE_BIN_USER_DEFINED = 100 /* user bins start here */
} AteBin;

/** Test limits with guard bands */
typedef struct {
    double lower_test_limit;   /* test limit (tighter than spec) */
    double upper_test_limit;
    double lower_spec_limit;   /* data sheet specification limit */
    double upper_spec_limit;
    double guard_band_low;     /* spec_low - test_low */
    double guard_band_high;    /* test_high - spec_high */
} AteTestLimits;

/** DUT identification and traceability */
typedef struct {
    char device_name[64];      /* e.g., "LM741", "ATmega328P" */
    char lot_id[32];           /* manufacturing lot */
    char wafer_id[32];         /* wafer identifier */
    uint32_t die_x;            /* die X coordinate on wafer */
    uint32_t die_y;            /* die Y coordinate on wafer */
    char package_type[32];     /* e.g., "QFP-100", "BGA-256" */
    char date_code[16];        /* YYWW format */
} AteDutId;

/** Single measurement result */
typedef struct {
    double measured_value;     /* raw measurement */
    double corrected_value;    /* after calibration */
    AteResult result;          /* pass/fail verdict */
    double measurement_noise;  /* estimated standard deviation */
    int64_t timestamp_ns;      /* time of measurement */
} AteMeasurement;

/** Per-pin measurement record */
typedef struct {
    uint32_t pin_number;
    char pin_name[16];
    double voltage_forced;     /* if forcing voltage */
    double current_measured;
    double voltage_measured;
    double current_forced;     /* if forcing current */
    AteResult continuity;      /* open/short detection */
    AteResult leakage;         /* leakage current test */
} AtePinRecord;

/** Test site configuration (for multi-site testing) */
typedef struct {
    uint32_t site_id;          /* 0..N-1 */
    uint32_t num_sites;        /* total simultaneous sites */
    bool site_enabled;
    AteDutId dut;
} AteSite;

/** ATE system state */
typedef struct {
    char tester_model[64];     /* e.g., "Teradyne UltraFLEX" */
    char handler_model[64];    /* e.g., "Multitest MT9928" */
    uint32_t num_pin_electronics_channels;
    uint32_t num_pmu_channels;
    uint32_t num_rf_ports;
    double system_noise_floor; /* Vrms, AC coupled */
    double max_sample_rate;    /* samples/second */
    uint32_t num_sites;        /* multi-site capacity */
    double ambient_temp_c;     /* ambient temperature */
    double humidity_pct;       /* relative humidity */
    char calibration_date[16]; /* last calibration date */
} AteSystem;

/* === L2: Test Flow and Binning === */

/**
 * Apply guard band to ensure no bad device escapes.
 * Reference: ISO 14253-1, "Geometrical product specifications (GPS)
 * — Inspection by measurement", decision rules.
 *
 * guard_band = k * measurement_uncertainty
 * where k depends on the acceptable false-accept rate.
 * For k=2, ~95% confidence (normal distribution assumption).
 * For k=3, ~99.7% confidence.
 *
 * Lower test limit = lower_spec + guard_band
 * Upper test limit = upper_spec - guard_band
 *
 * @param spec_lo   Lower specification limit
 * @param spec_hi   Upper specification limit
 * @param sigma_meas Measurement uncertainty (1-sigma)
 * @param k_factor  Guard band multiplier (k=2 for 95%)
 * @param limits    Output: computed test limits with bands
 */
void ate_compute_guard_band(double spec_lo, double spec_hi,
                            double sigma_meas, double k_factor,
                            AteTestLimits *limits);

/**
 * Classify measurement result against test limits.
 * Returns pass/fail/marginal verdict.
 *
 * @param value   Measured value
 * @param limits  Test limits (with guard bands)
 * @return        ATE_RESULT_PASS if value within test limits,
 *                ATE_RESULT_MARGINAL if within spec but outside test,
 *                ATE_RESULT_FAIL if outside spec.
 */
AteResult ate_classify_result(double value, const AteTestLimits *limits);

/**
 * Resolve final bin from sequence of test results.
 * Priority: shorts > opens > param > func > speed > good.
 *
 * @param results     Array of AteResult from each test step
 * @param step_names  Array of test step names for bin assignment
 * @param num_steps   Number of test steps
 * @return            Final bin classification
 */
AteBin ate_resolve_final_bin(const AteResult *results,
                             const char **step_names,
                             size_t num_steps);

/**
 * Calculate test yield from bin counts.
 *
 * @param bin_counts  Array of counts per bin
 * @param num_bins    Number of bins
 * @return            Yield as fraction (0.0 to 1.0)
 */
double ate_compute_yield(const uint32_t *bin_counts, size_t num_bins);

/**
 * Calculate parts per million (PPM) defective.
 * Used for expressing defect rates in high-reliability contexts.
 *
 * @param num_bad   Number of failing devices
 * @param total     Total number of devices tested
 * @return          PPM defective (0 if total=0)
 */
double ate_compute_ppm(uint32_t num_bad, uint32_t total);

/**
 * Estimate test time for a given insertion point.
 * t_test = t_index + t_contact + sum_i(t_test_step_i * num_vectors_i)
 *          + t_binning + t_unload
 *
 * @param step_times   Array of per-step times (seconds)
 * @param num_steps    Number of test steps
 * @param t_handler    Handler index/contact/unload time (seconds)
 * @return             Estimated total test time in seconds
 */
double ate_estimate_test_time(const double *step_times, size_t num_steps,
                              double t_handler);

/**
 * Calculate multi-site efficiency.
 * Throughput improvement = N_sites * (1 - overhead)
 * where overhead accounts for parallel resource contention.
 *
 * @param num_sites    Number of simultaneous test sites
 * @param overhead     Fractional overhead (0.0 = no contention)
 * @return             Effective throughput multiplier
 */
double ate_multisite_throughput(uint32_t num_sites, double overhead);

/**
 * Temperature correction for semiconductor parameters.
 * Many parameters follow Arrhenius or linear temperature drift.
 * For bandgap references: Vref(T) = Vref(T0) * (1 + TC1*(T-T0) + TC2*(T-T0)^2)
 * where TC1 (linear tempco) and TC2 (quadratic tempco).
 *
 * @param value_at_t0   Value at reference temperature T0
 * @param temp_current  Current temperature (°C)
 * @param temp_ref      Reference temperature (typically 25°C)
 * @param tc1           Linear temperature coefficient (ppm/°C)
 * @param tc2           Quadratic temperature coefficient (ppb/°C²)
 * @return              Temperature-corrected value
 */
double ate_temp_correct(double value_at_t0, double temp_current,
                        double temp_ref, double tc1, double tc2);

/**
 * Compute required sample size for statistical test limits.
 * Based on: n = (Z_alpha/2 * sigma / margin)^2
 * where Z_alpha/2 is the critical z-value for desired confidence.
 *
 * @param sigma       Estimated process standard deviation
 * @param margin      Desired margin of error
 * @param confidence  Confidence level (e.g., 0.95 for 95%)
 * @return            Required sample size (minimum 1)
 */
size_t ate_sample_size_for_limits(double sigma, double margin,
                                  double confidence);

/**
 * Part Average Testing (PAT) limits computation.
 * PAT is mandated by AEC-Q001 for automotive ICs.
 * Limits = mean ± k * sigma, where k is typically 6.
 *
 * @param values     Array of measured values from sample
 * @param n          Number of samples
 * @param k_sigma    Number of standard deviations for limit
 * @param lower      Output: lower PAT limit
 * @param upper      Output: upper PAT limit
 */
void ate_pat_limits(const double *values, size_t n, double k_sigma,
                    double *lower, double *upper);

/**
 * Test escape rate estimation.
 * Probability that a defective DUT passes test due to
 * measurement uncertainty covering the defect.
 *
 * For normal distributions with guard band k*sigma:
 * P_escape = P(N(0,1) < -k) when defect = lower spec limit.
 *
 * @param k_factor  Guard band multiplier
 * @return          Escape probability (false accept rate)
 */
double ate_escape_probability(double k_factor);

/**
 * Process a single pin electronics measurement and classify.
 * Computes continuity check and leakage from forced V/I values.
 *
 * @param record   Per-pin record (modified with continuity/leakage results)
 * @param v_limits Voltage test limits (may be NULL)
 * @param i_limits Current test limits (may be NULL)
 * @return         Overall pass/fail for this pin
 */
AteResult ate_process_pin_measurement(AtePinRecord *record,
                                       const AteTestLimits *v_limits,
                                       const AteTestLimits *i_limits);

/**
 * Dynamic PAT update using Welford's online algorithm.
 * Continuously updates running statistics and limits.
 *
 * @param new_measurement  Latest DUT measurement
 * @param k_sigma          Sigma multiplier for limits
 * @param running_mean     [in/out] Running mean
 * @param running_variance [in/out] Running variance
 * @param count            [in/out] Number of samples processed
 * @param lower_limit      [out] Updated lower PAT limit
 * @param upper_limit      [out] Updated upper PAT limit
 */
void ate_dynamic_pat_update(double new_measurement,
                             double k_sigma,
                             double *running_mean,
                             double *running_variance,
                             size_t *count,
                             double *lower_limit,
                             double *upper_limit);

/**
 * Process capability index Cpk.
 * Cpk = min((USL-μ)/(3σ), (μ-LSL)/(3σ))
 *
 * @param values  Array of measurements
 * @param n       Number of measurements
 * @param lsl     Lower specification limit
 * @param usl     Upper specification limit
 * @return        Cpk value (∞ if σ ≈ 0)
 */
double ate_process_cpk(const double *values, size_t n,
                       double lsl, double usl);

/**
 * Gauge R&R — measurement repeatability as % of tolerance.
 * EV = 5.15 * σ_measurement
 * %GRR = EV / (USL - LSL) * 100%
 *
 * @param repeated_measurements  Array of repeated measurements
 * @param n                      Number of measurements
 * @param lsl                    Lower spec limit
 * @param usl                    Upper spec limit
 * @return                       %GRR (0-100)
 */
double ate_gauge_rr_percent(const double *repeated_measurements, size_t n,
                             double lsl, double usl);

#endif /* ATE_CORE_H */
