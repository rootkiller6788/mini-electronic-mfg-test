/**
 * ate_calibration.h — ATE Calibration Methods
 *
 * All measurements depend on calibration to remove systematic errors.
 * Calibration transfers accuracy from a traceable reference standard
 * to the ATE measurement path.
 *
 * Knowledge Coverage:
 *   L1 Definitions: systematic error, random error, offset error,
 *                   gain error, linearity error, calibration factor,
 *                   golden unit, transfer standard
 *   L2 Core Concepts: 1-point (offset), 2-point (offset+gain),
 *                   multi-point (nonlinearity) calibration,
 *                   self-calibration, calibration traceability chain
 *   L3 Math Structures: Least-squares linear regression,
 *                   Polynomial curve fitting, error propagation
 *   L4 Fundamental Laws: GUM (Guide to Uncertainty in Measurement,
 *                   ISO/IEC 98-3), measurement uncertainty budget
 *   L5 Algorithms: LMS linear cal, polynomial cal, interleaved ADC cal,
 *                   golden DUT method, system-level cal
 *   L8 Advanced: time-varying drift compensation with Kalman filtering
 *
 * References:
 *   - ISO/IEC Guide 98-3 (GUM), "Uncertainty of measurement", 2008
 *   - JCGM 100:2008, "Evaluation of measurement data — GUM"
 *   - Burns & Roberts, Chapter 14 (Calibration and Accuracy Verification)
 */

#ifndef ATE_CALIBRATION_H
#define ATE_CALIBRATION_H

#include "ate_core.h"

/**
 * Linear calibration model: y_corrected = (y_raw - offset) / gain
 * 2-point calibration: measure two known standards.
 *   offset = A * (D2*R1 - D1*R2) / (R2 - R1) ... simplified using
 *   linear regression on (raw, reference) pairs.
 */
typedef struct {
    double offset;         /* Additive offset error */
    double gain;           /* Multiplicative gain error (≠ 1) */
    double r_squared;      /* Fit quality: 1.0 = perfect linear */
    double max_residual;   /* Maximum residual in fit range */
    double calibrate_temp; /* Temperature during calibration (°C) */
    char   reference_id[64]; /* Traceable reference standard ID */
} AteCalLinear;

/**
 * Polynomial calibration model: y_cor = a0 + a1*y_raw + a2*y_raw^2 + ...
 * Order 3-5 typical for ADC/DAC linearity correction.
 * Uses least-squares polynomial fit.
 */
typedef struct {
    double coeffs[6];      /* a0..a5; zero for unused orders */
    uint32_t order;        /* Polynomial order (1-5) */
    double r_squared;      /* Fit quality */
    double max_residual;
    double calibrate_temp;
} AteCalPolynomial;

/**
 * Multi-range calibration — separate cal coefficients per range.
 * Used when different ranges have different gain/offset errors.
 */
typedef struct {
    double *offsets;       /* Array of offsets per range */
    double *gains;         /* Array of gains per range */
    size_t  num_ranges;    /* Number of ranges */
    double  calibrate_temp;
} AteCalMultiRange;

/**
 * Perform 2-point linear calibration.
 * Uses two reference standards (lo and hi) to determine offset and gain.
 *
 * y_corrected = gain * y_raw + offset
 * Where: gain = (ref_hi - ref_lo) / (raw_hi - raw_lo)
 *        offset = ref_lo - gain * raw_lo
 *
 * @param ref_lo       Low reference value
 * @param raw_lo       Raw measurement of low reference
 * @param ref_hi       High reference value
 * @param raw_hi       Raw measurement of high reference
 * @param cal          Output: calibration coefficients
 * @return             true if raw_hi ≠ raw_lo (computable)
 */
bool ate_cal_two_point(double ref_lo, double raw_lo,
                       double ref_hi, double raw_hi,
                       AteCalLinear *cal);

/**
 * Apply linear calibration to a raw measurement.
 *
 * @param raw_value    Raw instrument reading
 * @param cal          Linear calibration coefficients
 * @return             Corrected measurement value
 */
double ate_cal_apply_linear(double raw_value, const AteCalLinear *cal);

/**
 * Perform multi-point polynomial calibration.
 * Fits polynomial y_cor = sum_{i=0}^{order} a_i * y_raw^i
 * using least-squares normal equations.
 *
 * @param ref_values   Array of reference values
 * @param raw_values   Array of corresponding raw readings
 * @param n_points     Number of calibration points (> order)
 * @param order        Polynomial order (1-5)
 * @param cal          Output: polynomial coefficients
 * @return             true if fit succeeded (Vandermonde non-singular)
 */
bool ate_cal_polynomial(const double *ref_values,
                         const double *raw_values,
                         size_t n_points, uint32_t order,
                         AteCalPolynomial *cal);

/**
 * Apply polynomial calibration correction.
 *
 * @param raw_value   Raw instrument reading
 * @param cal         Polynomial calibration coefficients
 * @return            Corrected measurement value
 */
double ate_cal_apply_polynomial(double raw_value,
                                 const AteCalPolynomial *cal);

/**
 * Golden unit calibration.
 * Uses a known-good reference DUT to characterize the full
 * measurement path, including socket, load board, and cabling.
 *
 * For each test parameter i:
 *   cal_i = (value_at_reference_system_i - value_at_ate_i)
 * Then: corrected_value = raw_value + cal_correction
 *
 * @param golden_values    Reference measurements from calibrated system
 * @param ate_values       Same DUT measured on this ATE
 * @param n_params         Number of test parameters
 * @param corrections      Output: per-parameter correction values
 */
void ate_cal_golden_unit(const double *golden_values,
                          const double *ate_values,
                          size_t n_params,
                          double *corrections);

/**
 * Transfer standard calibration chain traceability.
 * Computes accumulated uncertainty through N calibration levels:
 *   u_total^2 = u_nist^2 + sum_{i=1..N} u_step_i^2
 * where u_nist is the NIST primary standard uncertainty.
 *
 * @param step_uncertainties  Array of per-step standard uncertainties
 * @param n_steps            Number of calibration transfer steps
 * @param nist_uncertainty   NIST primary standard uncertainty (1-sigma)
 * @return                   Combined standard uncertainty (1-sigma)
 */
double ate_cal_uncertainty_chain(const double *step_uncertainties,
                                  size_t n_steps,
                                  double nist_uncertainty);

/**
 * Measurement uncertainty budget builder (per GUM).
 * Combines Type A (statistical) and Type B (other sources)
 * uncertainties into expanded uncertainty.
 *
 * U = k * sqrt(sum(u_A^2) + sum(u_B^2))
 *
 * @param type_a_uncertainties  Array of Type A standard uncertainties
 * @param n_a                   Number of Type A components
 * @param type_b_uncertainties  Array of Type B standard uncertainties
 * @param n_b                   Number of Type B components
 * @param coverage_factor_k     Coverage factor (k=2 for ~95% confidence)
 * @return                      Expanded uncertainty U
 */
double ate_cal_expanded_uncertainty(const double *type_a_uncertainties,
                                     size_t n_a,
                                     const double *type_b_uncertainties,
                                     size_t n_b,
                                     double coverage_factor_k);

/**
 * Interleaved ADC calibration per IEEE Std 1241-2010.
 * For an N-ADC interleaved array, calibrates gain and offset
 * mismatches between channels to minimize spurs.
 *
 * Offset_i = mean(channel_i_samples)
 * Gain_i = RMS(ref_samples) / RMS(channel_i_samples)
 *
 * @param channel_samples  2D array: [n_channels][n_samples_per_channel]
 * @param n_channels       Number of interleaved ADCs
 * @param n_samples        Samples per channel
 * @param offsets          Output: per-channel offsets
 * @param gains            Output: per-channel gains
 */
void ate_cal_interleaved_adc(const double *channel_samples,
                              size_t n_channels, size_t n_samples,
                              double *offsets, double *gains);

/**
 * Temperature drift compensation with Kalman filter prediction.
 * Models drift as: x[k+1] = x[k] + drift_rate * dt + process_noise
 * Measurement: z[k] = x[k] + measurement_noise
 *
 * @param measurement      Current measurement
 * @param dt               Time since last update (hours)
 * @param drift_rate       Expected drift rate (units/hour)
 * @param process_noise    Process noise variance (sigma^2)
 * @param meas_noise       Measurement noise variance (sigma^2)
 * @param state            State: [0]=estimated_value, [1]=covariance
 */
void ate_cal_kalman_drift(double measurement, double dt,
                           double drift_rate,
                           double process_noise, double meas_noise,
                           double state[2]);

/**
 * Self-calibration via internal reference.
 * Many modern ATE systems include internal precision references
 * (bandgap voltage, precision resistor) for periodic self-cal.
 *
 * Computes the correction needed: corr = V_internal_ref - V_measured
 * and validates that |corr| < max_allowable_drift.
 *
 * @param internal_ref      Known internal reference value
 * @param measured          Measured value of internal reference
 * @param max_allowable_drift Maximum allowed deviation
 * @param correction_needed Output: correction to apply
 * @return                  true if within allowable drift
 */
bool ate_cal_self_check(double internal_ref, double measured,
                         double max_allowable_drift,
                         double *correction_needed);

/**
 * Full scale error (FSE) calculation.
 * FSE = (max measured - full scale) / full scale * 100%
 * Common specification for ADC/DAC linearity.
 *
 * @param measured_max   Maximum measured value
 * @param full_scale     Nominal full scale value
 * @return               FSE in percentage
 */
double ate_cal_full_scale_error(double measured_max, double full_scale);

/**
 * Calibration interval estimation based on drift rate.
 * Uses the method from NCSL RP-1: Establishment of Calibration Intervals.
 * T_cal = (max_allowable_error - current_error) / drift_rate
 *
 * @param current_error       Current observed error from last check
 * @param drift_rate_per_day  Observed drift rate (units/day)
 * @param max_allowable_error Maximum tolerable error
 * @return                    Recommended calibration interval in days
 */
double ate_cal_interval_days(double current_error,
                              double drift_rate_per_day,
                              double max_allowable_error);

#endif /* ATE_CALIBRATION_H */
