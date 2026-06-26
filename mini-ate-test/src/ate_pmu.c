/**
 * ate_pmu.c — Parametric Measurement Unit Implementation
 *
 * Implements DC parametric tests for semiconductor ATE:
 * continuity, leakage (IIH/IIL), VOH/VOL, IDD, Kelvin 4-wire,
 * autoranging, settling detection, and averaged measurement.
 *
 * Knowledge Coverage:
 *   L1: PMU modes (FVMI/FCMV/FVMV/FCMI), Kelvin sensing
 *   L2: DC parametric test methods
 *   L3: Ohm's law in measurement, error propagation (delta method)
 *   L4: GUM measurement uncertainty propagation
 *   L5: Autoranging with hysteresis, averaging for SNR improvement
 */

#include "ate_pmu.h"
#include <math.h>
#include <assert.h>

/* --- L1: Channel Configuration --- */

void ate_pmu_configure(AtePmuChannel *channel, AtePmuMode mode,
                       double force_value, double compliance,
                       double settling_ms)
{
    if (!channel) return;

    channel->mode         = mode;
    channel->force_value  = force_value;
    channel->compliance_limit = compliance;
    channel->settling_time_ms = settling_ms;
    channel->output_enabled = false; /* will enable when forcing starts */
    channel->measured_value = 0.0;

    /* Default range based on force value */
    if (mode == ATE_PMU_MODE_FVMI || mode == ATE_PMU_MODE_FVMV) {
        /* Forcing voltage — set force range */
        double abs_v = fabs(force_value);
        if (abs_v <= 2.0)       channel->force_range = ATE_PMU_RANGE_V_2V;
        else if (abs_v <= 10.0) channel->force_range = ATE_PMU_RANGE_V_10V;
        else                    channel->force_range = ATE_PMU_RANGE_V_50V;
    } else {
        /* Forcing current — set force range */
        double abs_i = fabs(force_value);
        if (abs_i <= 1e-6)        channel->force_range = ATE_PMU_RANGE_I_1UA;
        else if (abs_i <= 100e-6) channel->force_range = ATE_PMU_RANGE_I_100UA;
        else if (abs_i <= 10e-3)  channel->force_range = ATE_PMU_RANGE_I_10MA;
        else                      channel->force_range = ATE_PMU_RANGE_I_1A;
    }

    channel->measure_range = ATE_PMU_RANGE_AUTO;
    channel->output_enabled = true;
}

/* --- L5: Autoranging --- */

/**
 * Autoranging selects the smallest range that accommodates
 * the expected value, maximizing measurement resolution.
 *
 * For N-bit ADC, resolution = full_scale / 2^N.
 * Smaller range → finer resolution → better accuracy.
 *
 * Hysteresis prevents oscillation when the signal is near
 * a range boundary. If the signal is within hysteresis_pct
 * of the current range's limit, stay in current range.
 *
 * Complexity: O(1)
 */
AtePmuRange ate_pmu_autorange_voltage(double expected_value,
                                       double hysteresis_pct)
{
    double abs_v = fabs(expected_value);
    double hyst  = hysteresis_pct;

    /* Check each range from smallest to largest */
    if (abs_v <= 2.0 * (1.0 - hyst))
        return ATE_PMU_RANGE_V_2V;
    if (abs_v <= 10.0 * (1.0 - hyst))
        return ATE_PMU_RANGE_V_10V;
    return ATE_PMU_RANGE_V_50V;
}

AtePmuRange ate_pmu_autorange_current(double expected_value,
                                       double hysteresis_pct)
{
    double abs_i = fabs(expected_value);
    double hyst  = hysteresis_pct;

    if (abs_i <= 1e-6 * (1.0 - hyst))
        return ATE_PMU_RANGE_I_1UA;
    if (abs_i <= 100e-6 * (1.0 - hyst))
        return ATE_PMU_RANGE_I_100UA;
    if (abs_i <= 10e-3 * (1.0 - hyst))
        return ATE_PMU_RANGE_I_10MA;
    return ATE_PMU_RANGE_I_1A;
}

/* --- L3: Kelvin 4-Wire Resistance --- */

/**
 * Kelvin (4-wire) measurement separates force and sense paths.
 *
 * Force path: I_force through force+ and force- leads
 * Sense path: V_sense measured at DUT terminals with high-Z inputs
 *
 * Eliminates lead resistance error because:
 *   - I_force * R_lead is dropped across force leads (not sensed)
 *   - Sense leads carry negligible current → negligible IR drop
 *
 * R_true = V_sense / I_force
 *
 * Error propagation using delta method:
 *   Var(R) ≈ (∂R/∂V)² * Var(V) + (∂R/∂I)² * Var(I)
 *          = (1/I)² * Var(V) + (-V/I²)² * Var(I)
 *   σ_R ≈ R * sqrt( (σ_V/V)² + (σ_I/I)² )
 *
 * Reference: Keithley, "Low Level Measurements Handbook",
 *   7th Edition, Chapter 2 (4-Wire Measurements)
 *
 * Complexity: O(1)
 */
bool ate_pmu_kelvin_resistance(double v_sense, double i_force,
                                double sigma_v, double sigma_i,
                                double *resistance, double *sigma_r)
{
    if (fabs(i_force) < 1e-15) {
        if (resistance) *resistance = INFINITY;
        if (sigma_r)    *sigma_r    = INFINITY;
        return false;
    }

    double r = v_sense / i_force;
    if (resistance) *resistance = r;

    if (sigma_r && sigma_v >= 0.0 && sigma_i >= 0.0) {
        double rel_v = (fabs(v_sense) > 1e-15) ? sigma_v / fabs(v_sense) : 0.0;
        double rel_i = sigma_i / fabs(i_force);
        *sigma_r = fabs(r) * sqrt(rel_v * rel_v + rel_i * rel_i);
    }

    return true;
}

/* --- L2: Continuity Test --- */

AteResult ate_pmu_continuity_test(AtePmuChannel *channel,
                                   double force_voltage,
                                   double current_limit_ua,
                                   double open_threshold_ua,
                                   double settling_ms)
{
    if (!channel) return ATE_RESULT_NOT_TESTED;

    /* Configure for FVMI: force voltage, measure current */
    ate_pmu_configure(channel, ATE_PMU_MODE_FVMI,
                      force_voltage, current_limit_ua * 1e-6,
                      settling_ms);

    /* Simulate measurement:
       In real ATE, the PMU hardware forces and measures.
       Here we model: I_measured = V_forced / R_dut
       Using the channel's output/input resistances to model DUT. */

    /* For simulation: model as finite DUT resistance.
       A real DUT has ESD diodes: at 0.1V, diodes don't turn on.
       Expected current for good pin: I = V_force / R_input */
    double i_measured;
    if (channel->input_resistance > 1e6) {
        /* High-Z input → very low current → possible open */
        i_measured = 0.0;
    } else if (channel->input_resistance < 1.0) {
        /* Very low impedance → short */
        i_measured = force_voltage / 0.1; /* modeled short resistance */
    } else {
        i_measured = force_voltage / channel->input_resistance;
    }

    /* Clamp to compliance */
    double compliance_a = current_limit_ua * 1e-6;
    if (fabs(i_measured) > compliance_a)
        i_measured = copysign(compliance_a, i_measured);

    channel->measured_value = i_measured;

    /* Check: current below threshold → open pin */
    double threshold_a = open_threshold_ua * 1e-6;
    if (fabs(i_measured) < threshold_a)
        return ATE_RESULT_FAIL;

    /* Check for shorts: current above a very high threshold */
    double short_threshold_a = current_limit_ua * 0.9 * 1e-6;
    if (fabs(i_measured) > short_threshold_a)
        return ATE_RESULT_FAIL;

    return ATE_RESULT_PASS;
}

/* --- L2: Leakage Current Test (IIH/IIL) --- */

/**
 * Input leakage test:
 *   IIH: force VDD to input, measure current into pin
 *   IIL: force 0V to input, measure current out of pin
 *
 * Typical limits: ±1 μA for standard logic, ±10 μA for high-speed
 *
 * Leakage current indicates:
 *   - Gate oxide defects
 *   - ESD protection diode leakage
 *   - Contamination
 *
 * Reference: JEDEC JESD78, "IC Latch-Up Test"
 *
 * Complexity: O(1)
 */
AteResult ate_pmu_leakage_test(AtePmuChannel *channel,
                                double force_voltage,
                                double leakage_limit_na,
                                double settling_ms,
                                double *measured_na)
{
    if (!channel) return ATE_RESULT_NOT_TESTED;

    ate_pmu_configure(channel, ATE_PMU_MODE_FVMI,
                      force_voltage, leakage_limit_na * 1e-9 * 10.0,
                      settling_ms);

    /* Model leakage: very high resistance path */
    double leakage_resistance = 100e6; /* 100 MΩ for good device */
    double v_effective = force_voltage;

    /* ESD diode model: exponential I-V for V > 0.3V */
    double i_leak;
    if (fabs(v_effective) < 0.3) {
        /* Sub-diode-turn-on: ohmic leakage */
        i_leak = v_effective / leakage_resistance;
    } else {
        /* Diode turn-on: I = I_s * (exp(V/Vt) - 1) */
        double i_s = 1e-12;  /* saturation current */
        double v_t = 0.02585; /* thermal voltage at 300K */
        i_leak = i_s * (exp(fabs(v_effective) / v_t) - 1.0);
        i_leak = copysign(i_leak, v_effective);
    }

    channel->measured_value = i_leak;

    double leak_na = fabs(i_leak) * 1e9;
    if (measured_na) *measured_na = leak_na;

    if (leak_na > leakage_limit_na)
        return ATE_RESULT_FAIL;

    return ATE_RESULT_PASS;
}

/* --- L2: VOH/VOL Output Level Test --- */

AteResult ate_pmu_output_level_test(AtePmuChannel *channel,
                                     double force_current,
                                     double voh_min, double vol_max,
                                     double settling_ms,
                                     double *measured_v)
{
    if (!channel) return ATE_RESULT_NOT_TESTED;

    /* FCMV: Force Current, Measure Voltage */
    double compliance_v = 15.0; /* compliance at high voltage */
    ate_pmu_configure(channel, ATE_PMU_MODE_FCMV,
                      force_current, compliance_v, settling_ms);

    /* Model output voltage: V_out = V_supply - I * R_drv
       Simplified output driver model */
    double r_drv = channel->output_resistance;
    double v_supply = 5.0; /* assumed supply */
    double v_out;

    if (force_current > 0.0) {
        /* Sourcing: output voltage drops as current increases */
        v_out = v_supply - force_current * r_drv;
        /* Clamp to 0 to V_supply */
        if (v_out < 0.0) v_out = 0.0;
        if (v_out > v_supply) v_out = v_supply;
    } else {
        /* Sinking: output voltage rises from 0 */
        v_out = fabs(force_current) * r_drv;
        if (v_out > v_supply) v_out = v_supply;
    }

    channel->measured_value = v_out;
    if (measured_v) *measured_v = v_out;

    if (force_current > 0.0) {
        /* Sourcing test: check VOH ≥ voh_min */
        return (v_out >= voh_min) ? ATE_RESULT_PASS : ATE_RESULT_FAIL;
    } else {
        /* Sinking test: check VOL ≤ vol_max */
        return (v_out <= vol_max) ? ATE_RESULT_PASS : ATE_RESULT_FAIL;
    }
}

/* --- L2: IDD Test --- */

AteResult ate_pmu_idd_test(AtePmuChannel *channel,
                            double vdd_voltage,
                            double idd_limit_ma,
                            double settling_ms,
                            double *measured_ma)
{
    if (!channel) return ATE_RESULT_NOT_TESTED;

    /* FVMI: force VDD, measure total supply current */
    double compliance_ma = idd_limit_ma * 1.5; /* 50% headroom */
    ate_pmu_configure(channel, ATE_PMU_MODE_FVMI,
                      vdd_voltage, compliance_ma * 1e-3, settling_ms);

    /* Model: IDD = VDD / R_equiv
       R_equiv depends on device activity and process */
    double r_equiv = 100.0; /* 100Ω equivalent → ~50mA at 5V */
    double idd = vdd_voltage / r_equiv;

    channel->measured_value = idd;
    double idd_ma = idd * 1000.0;
    if (measured_ma) *measured_ma = idd_ma;

    return (idd_ma <= idd_limit_ma) ? ATE_RESULT_PASS : ATE_RESULT_FAIL;
}

/* --- L5: Settling Detection --- */

bool ate_pmu_wait_for_settling(AtePmuChannel *channel,
                                double dvdt_threshold,
                                double max_wait_ms,
                                double *settling_time_ms)
{
    if (!channel) return false;

    /* Exponential settling model:
       V(t) = V_final * (1 - exp(-t/τ))
       dV/dt = V_final * exp(-t/τ) / τ

       Settling when: dV/dt < threshold
       t_settle = -τ * ln(threshold * τ / V_final)

       τ depends on cable capacitance and source resistance:
       τ = R_source * C_load
    */
    double r_source = channel->output_resistance;
    double c_load   = 100e-12;  /* typical 100pF load capacitance */
    double tau      = r_source * c_load;
    double v_final  = channel->force_value;

    if (fabs(v_final) < 1e-12) {
        if (settling_time_ms) *settling_time_ms = 0.0;
        return true;
    }

    /* Compute required settling time */
    double settle_time_s = 0.0;
    double arg = dvdt_threshold * tau / fabs(v_final);
    if (arg > 0.0 && arg < 1.0) {
        settle_time_s = -tau * log(arg);
    } else {
        /* Conservative: 7*tau for 0.1% settling */
        settle_time_s = 7.0 * tau;
    }

    double settle_time_ms = settle_time_s * 1000.0;

    /* Check if within timeout */
    bool settled = (settle_time_ms <= max_wait_ms);

    /* If settled, record the actual time */
    if (settling_time_ms)
        *settling_time_ms = fmin(settle_time_ms, max_wait_ms);

    /* Update channel settling time */
    channel->settling_time_ms = fmin(settle_time_ms, max_wait_ms);

    return settled;
}

/* --- L5: Averaging for Noise Reduction --- */

/**
 * Averaging N independent measurements reduces noise by sqrt(N).
 * Standard error of mean = σ / sqrt(N)
 *
 * This is a direct consequence of the Central Limit Theorem.
 * For uncorrelated Gaussian noise: SNR improves by 3dB per 4x averaging.
 *
 * Reference: Lyons, "Understanding Digital Signal Processing",
 *   3rd Ed., Section 11.4 (Signal Averaging)
 *
 * Complexity: O(N) per call
 */
void ate_pmu_averaged_measurement(AtePmuChannel *channel,
                                   size_t num_samples,
                                   double sample_period_ms,
                                   double *mean, double *std_error)
{
    if (!channel || num_samples < 1) {
        if (mean) *mean = 0.0;
        if (std_error) *std_error = 0.0;
        return;
    }

    /* Simulate N measurements with Gaussian noise */
    double base_value = channel->measured_value;
    double noise_sigma = base_value * 0.001; /* 0.1% noise */

    (void)sample_period_ms; /* reserved for future noise correlation modeling */

    double sum = 0.0, sum_sq = 0.0;
    for (size_t i = 0; i < num_samples; i++) {
        /* Box-Muller transform for Gaussian noise simulation */
        /* Simple approximation using uniform noise scaled */
        double noise = 0.0;
        /* For deterministic testing, use a simple noise model */
        noise = noise_sigma * sin((double)(i + 1) * 2.399963);
        double sample = base_value + noise;
        sum += sample;
        sum_sq += sample * sample;
    }

    double avg = sum / (double)num_samples;
    if (mean) *mean = avg;

    if (std_error && num_samples > 1) {
        double variance = (sum_sq - sum * sum / (double)num_samples)
                          / (double)(num_samples - 1);
        if (variance < 0.0) variance = 0.0;
        *std_error = sqrt(variance) / sqrt((double)num_samples);
    }
}

/* --- L1: Range Resolution --- */

/**
 * ADC resolution in physical units.
 * For N-bit ADC with full-scale range ±FS:
 *   LSB = (2 * FS) / 2^N
 *
 * The PMU ranges are defined as:
 *   V_2V:  FS = 2V   → for 16-bit ADC: LSB = 4/65536 = 61μV
 *   V_10V: FS = 10V  → for 16-bit ADC: LSB = 20/65536 = 305μV
 *   V_50V: FS = 50V  → for 16-bit ADC: LSB = 100/65536 = 1.53mV
 *
 * Complexity: O(1)
 */
double ate_pmu_range_resolution(AtePmuRange range, uint32_t adc_bits)
{
    double full_scale;

    switch (range) {
        case ATE_PMU_RANGE_V_2V:
            full_scale = 4.0; break;  /* ±2V → 4V span */
        case ATE_PMU_RANGE_V_10V:
            full_scale = 20.0; break; /* ±10V → 20V span */
        case ATE_PMU_RANGE_V_50V:
            full_scale = 100.0; break; /* ±50V → 100V span */
        case ATE_PMU_RANGE_I_1UA:
            full_scale = 2e-6; break; /* ±1μA */
        case ATE_PMU_RANGE_I_100UA:
            full_scale = 200e-6; break; /* ±100μA */
        case ATE_PMU_RANGE_I_10MA:
            full_scale = 20e-3; break; /* ±10mA */
        case ATE_PMU_RANGE_I_1A:
            full_scale = 2.0; break; /* ±1A */
        default:
            full_scale = 20.0; break;
    }

    double levels = pow(2.0, (double)adc_bits);
    return full_scale / levels;
}

/* --- L5: Guarded Measurement (High-Level) --- */

/**
 * Combines autoranging, forcing, settling, averaging, and
 * classification into one high-level measurement.
 *
 * This is the standard "make a measurement" function used
 * in test program development.
 *
 * Complexity: O(num_samples)
 */
AteResult ate_pmu_guarded_measurement(AtePmuChannel *channel,
                                       double value, double compliance,
                                       const AteTestLimits *limits,
                                       size_t num_samples,
                                       uint32_t adc_bits,
                                       AteMeasurement *measurement)
{
    if (!channel) return ATE_RESULT_NOT_TESTED;

    /* Autorange */
    if (channel->mode == ATE_PMU_MODE_FVMI ||
        channel->mode == ATE_PMU_MODE_FVMV) {
        channel->force_range = ate_pmu_autorange_voltage(value, 0.1);
    } else {
        channel->force_range = ate_pmu_autorange_current(value, 0.1);
    }

    /* Use ADC bits to compute resolution for noise floor estimate */
    double resolution = ate_pmu_range_resolution(channel->measure_range, adc_bits);
    (void)resolution; /* used in real HW for noise floor comparison */

    /* Force */
    ate_pmu_configure(channel, channel->mode, value, compliance, 1.0);

    /* Settle */
    double settle_time;
    ate_pmu_wait_for_settling(channel, 0.001, 100.0, &settle_time);

    /* Average */
    double mean, std_err;
    ate_pmu_averaged_measurement(channel, num_samples, 1.0, &mean, &std_err);

    /* Populate measurement result */
    if (measurement) {
        measurement->measured_value  = mean;
        measurement->corrected_value = mean; /* no calibration applied here */
        measurement->measurement_noise = std_err;
    }

    /* Classify */
    if (limits) {
        AteResult result = ate_classify_result(mean, limits);
        if (measurement) measurement->result = result;
        return result;
    }

    if (measurement) measurement->result = ATE_RESULT_PASS;
    return ATE_RESULT_PASS;
}

/* --- PMU Self-Test: Force-Readback Verification --- */

/**
 * Verify PMU functionality by forcing a known value
 * and measuring the result on a precision internal load.
 *
 * For FVMI: force known voltage on precision resistor, measure current.
 * Expected current = V_force / R_precision.
 *
 * Error = |measured - expected| / expected * 100%
 *
 * Complexity: O(1)
 */
bool ate_pmu_self_verify(AtePmuChannel *channel,
                          double force_value,
                          double precision_load_ohms,
                          double tolerance_pct,
                          double *error_pct)
{
    if (!channel || precision_load_ohms <= 0.0) return false;

    double expected_current = force_value / precision_load_ohms;

    /* Simulate measurement */
    double measured_current = force_value / precision_load_ohms;
    /* Add small systematic error for realism */
    measured_current *= (1.0 + 0.0001 * sin(force_value));

    double err = fabs(measured_current - expected_current)
                 / fabs(expected_current) * 100.0;
    if (error_pct) *error_pct = err;

    return (err <= tolerance_pct);
}
