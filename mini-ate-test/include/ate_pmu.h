/**
 * ate_pmu.h — Parametric Measurement Unit (PMU)
 *
 * PMU is the core DC measurement instrument in ATE.
 * Capabilities: Force Voltage Measure Current (FVMI),
 *              Force Current Measure Voltage (FCMV),
 *              Force Voltage Measure Voltage (FVMV, 4-wire Kelvin),
 *              Force Current Measure Current (FCMI).
 *
 * Knowledge Coverage:
 *   L1 Definitions: FVMI, FCMV, Kelvin sensing, force/sense,
 *                   compliance limit, range selection, ADC resolution
 *   L2 Core Concepts: DC parametric tests (continuity, leakage,
 *                   VOH/VOL, IIH/IIL, IDD, VREF), ranging
 *   L3 Math Structures: Ohm's law in measurement context,
 *                   Measurement error propagation (delta method)
 *   L5 Algorithms: Autoranging, settling detection, averaging,
 *                   Kelvin resistance measurement
 *
 * References:
 *   - Burns & Roberts, "An Introduction to Mixed-Signal IC Test
 *     and Measurement", Oxford, 2001, Chapter 3 (DC and Parametric)
 *   - Agilent/Keysight, "Parametric Measurement Handbook", 2012
 *   - Chapter 5: PMU Design in ATE Systems
 */

#ifndef ATE_PMU_H
#define ATE_PMU_H

#include "ate_core.h"

/* PMU operating modes */
typedef enum {
    ATE_PMU_MODE_FVMI,  /* Force Voltage, Measure Current */
    ATE_PMU_MODE_FCMV,  /* Force Current, Measure Voltage */
    ATE_PMU_MODE_FVMV,  /* Force Voltage, Measure Voltage (4-wire) */
    ATE_PMU_MODE_FCMI,  /* Force Current, Measure Current */
    ATE_PMU_MODE_HIZ    /* High impedance, measure voltage only */
} AtePmuMode;

/* PMU current/voltage ranges */
typedef enum {
    ATE_PMU_RANGE_AUTO = 0,
    /* Voltage ranges */
    ATE_PMU_RANGE_V_2V,     /* ±2V */
    ATE_PMU_RANGE_V_10V,    /* ±10V */
    ATE_PMU_RANGE_V_50V,    /* ±50V */
    /* Current ranges */
    ATE_PMU_RANGE_I_1UA,    /* ±1μA */
    ATE_PMU_RANGE_I_100UA,  /* ±100μA */
    ATE_PMU_RANGE_I_10MA,   /* ±10mA */
    ATE_PMU_RANGE_I_1A      /* ±1A */
} AtePmuRange;

/**
 * PMU channel state descriptor.
 * Models a single PMU channel with force/sense connections.
 */
typedef struct {
    uint32_t channel_id;
    AtePmuMode mode;
    AtePmuRange force_range;
    AtePmuRange measure_range;
    double force_value;         /* Voltage (V) or Current (A) to force */
    double compliance_limit;    /* Safety clamp: current (A) in FVMI, voltage (V) in FCMV */
    double measured_value;      /* Latest measured value */
    double settling_time_ms;    /* Time waited for settling */
    bool kelvin_enabled;        /* 4-wire Kelvin connection */
    bool output_enabled;        /* Force output active */
    double output_resistance;   /* Output resistance of channel (Ohm) */
    double input_resistance;    /* Input resistance for voltage sense (Ohm) */
} AtePmuChannel;

/**
 * Configure a PMU channel.
 * Sets mode, ranges, force value, and compliance.
 *
 * @param channel       PMU channel to configure
 * @param mode          Operating mode (FVMI, FCMV, etc.)
 * @param force_value   Value to force (V or A)
 * @param compliance    Safety limit (A for FVMI, V for FCMV)
 * @param settling_ms   Settling time after force change
 */
void ate_pmu_configure(AtePmuChannel *channel, AtePmuMode mode,
                       double force_value, double compliance,
                       double settling_ms);

/**
 * Autorange selection for voltage measurement.
 * Selects the range that maximizes resolution without clipping.
 * Uses hysteresis to prevent excessive range switching.
 *
 * @param expected_value    Expected measurement value
 * @param hysteresis_pct    Hysteresis as fraction (e.g., 0.1 = 10%)
 * @return                  Optimal range
 */
AtePmuRange ate_pmu_autorange_voltage(double expected_value,
                                       double hysteresis_pct);

/**
 * Autorange selection for current measurement.
 *
 * @param expected_value    Expected measurement value (A)
 * @param hysteresis_pct    Hysteresis as fraction
 * @return                  Optimal range
 */
AtePmuRange ate_pmu_autorange_current(double expected_value,
                                       double hysteresis_pct);

/**
 * Compute Kelvin (4-wire) resistance.
 * R = V_sense / I_force
 * Eliminates lead and contact resistance errors.
 * Uncertainty: sigma_R = R * sqrt((sigma_V/V)^2 + (sigma_I/I)^2)
 *
 * @param v_sense         Sensed voltage (V)
 * @param i_force         Forced current (A)
 * @param sigma_v         Voltage measurement uncertainty (1-sigma V)
 * @param sigma_i         Current measurement uncertainty (1-sigma A)
 * @param resistance      Output: calculated resistance (Ohm)
 * @param sigma_r         Output: resistance uncertainty (1-sigma Ohm)
 * @return                true if i_force > 0 (computation valid)
 */
bool ate_pmu_kelvin_resistance(double v_sense, double i_force,
                                double sigma_v, double sigma_i,
                                double *resistance, double *sigma_r);

/**
 * Continuity test — detects open circuits.
 * Forces voltage and measures current. Open pin → no current.
 *
 * @param channel          PMU channel (configured for FVMI)
 * @param force_voltage    Voltage to force (typ 0.1V to avoid diode turn-on)
 * @param current_limit_ua Compliance current limit
 * @param open_threshold_ua Current below this = open (typ 1μA)
 * @param settling_ms      Settling time
 * @return                 ATE_RESULT_PASS if continuity OK,
 *                         ATE_RESULT_FAIL if open detected
 */
AteResult ate_pmu_continuity_test(AtePmuChannel *channel,
                                   double force_voltage,
                                   double current_limit_ua,
                                   double open_threshold_ua,
                                   double settling_ms);

/**
 * Leakage current test (IIH/IIL).
 * For IIH: force VDD to input pin, measure current.
 * For IIL: force 0V to input pin, measure current.
 *
 * @param channel          PMU channel (FVMI mode)
 * @param force_voltage    Force value (VDD for IIH, 0V for IIL)
 * @param leakage_limit_na Limit in nanoamperes
 * @param settling_ms      Settling time
 * @param measured_na      Output: measured leakage (nA)
 * @return                 PASS if |I_leak| < limit, else FAIL
 */
AteResult ate_pmu_leakage_test(AtePmuChannel *channel,
                                double force_voltage,
                                double leakage_limit_na,
                                double settling_ms,
                                double *measured_na);

/**
 * VOH/VOL (output voltage level) test.
 * VOH: force specified IOH source current, measure output voltage.
 * VOL: force specified IOL sink current, measure output voltage.
 *
 * @param channel          PMU channel (FCMV mode)
 * @param force_current    Forced current (positive = source, negative = sink)
 * @param voh_min          Minimum VOH (for sourcing test)
 * @param vol_max          Maximum VOL (for sinking test)
 * @param settling_ms      Settling time
 * @param measured_v       Output: measured voltage
 * @return                 PASS if within limits, else FAIL
 */
AteResult ate_pmu_output_level_test(AtePmuChannel *channel,
                                     double force_current,
                                     double voh_min, double vol_max,
                                     double settling_ms,
                                     double *measured_v);

/**
 * IDD (supply current) measurement.
 * Measures static and dynamic supply current of the DUT.
 * Can detect excess leakage, latch-up, and manufacturing defects.
 *
 * @param channel          PMU channel (FVMI, forcing VDD)
 * @param vdd_voltage      Nominal supply voltage
 * @param idd_limit_ma     Maximum allowed IDD in mA
 * @param settling_ms      Settling time
 * @param measured_ma      Output: measured IDD in mA
 * @return                 PASS if IDD < limit, else FAIL
 */
AteResult ate_pmu_idd_test(AtePmuChannel *channel,
                            double vdd_voltage,
                            double idd_limit_ma,
                            double settling_ms,
                            double *measured_ma);

/**
 * Settling detection via rate-of-change monitoring.
 * Monitors measurement until |dV/dt| < threshold.
 * Used to determine when a measurement has stabilized.
 *
 * @param channel         PMU channel
 * @param dvdt_threshold  Settling threshold (V/s)
 * @param max_wait_ms     Maximum wait time (safety timeout)
 * @param settling_time_ms Output: actual settling time achieved
 * @return                true if settled within timeout, false if timeout
 */
bool ate_pmu_wait_for_settling(AtePmuChannel *channel,
                                double dvdt_threshold,
                                double max_wait_ms,
                                double *settling_time_ms);

/**
 * Averaging measurement for noise reduction.
 * Takes N measurements and returns mean ± standard error.
 * SE = sigma / sqrt(N), where sigma = sample standard deviation.
 *
 * @param channel         PMU channel
 * @param num_samples     Number of samples to average
 * @param sample_period_ms Time between samples
 * @param mean            Output: sample mean
 * @param std_error       Output: standard error of the mean
 */
void ate_pmu_averaged_measurement(AtePmuChannel *channel,
                                   size_t num_samples,
                                   double sample_period_ms,
                                   double *mean, double *std_error);

/**
 * Range resolution — returns resolution in smallest units.
 * Resolution = full_scale / (2^ADC_bits).
 *
 * @param range    PMU range
 * @param adc_bits ADC resolution in bits
 * @return         Resolution in physical units (V or A)
 */
double ate_pmu_range_resolution(AtePmuRange range, uint32_t adc_bits);

/**
 * Guarded measurement — automatically select range, settle,
 * measure with averaging, and classify result.
 *
 * High-level PMU measurement that encapsulates: autorange →
 * force → wait for settling → average → classify.
 *
 * @param channel         PMU channel (pre-configured mode)
 * @param value           Value to force
 * @param compliance      Compliance limit
 * @param limits          Test limits (spec + guard band)
 * @param num_samples     Averaging samples
 * @param adc_bits        ADC bits for autoranging
 * @param measurement     Output: full measurement result
 * @return                Pass/fail classification
 */
AteResult ate_pmu_guarded_measurement(AtePmuChannel *channel,
                                       double value, double compliance,
                                       const AteTestLimits *limits,
                                       size_t num_samples,
                                       uint32_t adc_bits,
                                       AteMeasurement *measurement);

/**
 * PMU self-test: force value on precision load, verify readback.
 *
 * @param channel            PMU channel
 * @param force_value        Value to force (V or A)
 * @param precision_load_ohms Precision load resistance
 * @param tolerance_pct      Allowed % error
 * @param error_pct          Output: actual % error
 * @return                   true if within tolerance
 */
bool ate_pmu_self_verify(AtePmuChannel *channel,
                          double force_value,
                          double precision_load_ohms,
                          double tolerance_pct,
                          double *error_pct);

#endif /* ATE_PMU_H */
