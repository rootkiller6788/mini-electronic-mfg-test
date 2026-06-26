/**
 * ate_calibration.c — ATE Calibration Methods Implementation
 *
 * Implements calibration algorithms: 2-point linear, multi-point
 * polynomial, golden unit, uncertainty chain, interleaved ADC,
 * Kalman drift compensation, and calibration interval estimation.
 *
 * Knowledge Coverage:
 *   L1: offset/gain/linearity error, calibration traceability
 *   L2: 2-point and multi-point calibration
 *   L3: Least-squares regression (normal equations, Vandermonde)
 *   L4: GUM measurement uncertainty propagation (ISO/IEC 98-3)
 *   L5: Polynomial curve fitting, interleaved ADC calibration
 *   L8: Kalman filter for drift compensation
 */

#include "ate_calibration.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* --- L2: 2-Point Linear Calibration --- */

/**
 * 2-point calibration characterizes offset and gain errors
 * by measuring two known reference standards.
 *
 * Model: y_corrected = gain * y_raw + offset
 *
 * Solving:
 *   ref_lo = gain * raw_lo + offset  → (1)
 *   ref_hi = gain * raw_hi + offset  → (2)
 *
 *   (2)-(1): ref_hi - ref_lo = gain * (raw_hi - raw_lo)
 *   → gain = (ref_hi - ref_lo) / (raw_hi - raw_lo)
 *   → offset = ref_lo - gain * raw_lo
 *
 * Requirements:
 *   - raw_hi ≠ raw_lo (two distinct points)
 *   - Reference standards must be traceable to NIST
 *
 * Example: calibrating a voltage measurement channel.
 *   Reference 0V: raw = 0.002V  → offset = -0.002V
 *   Reference 5V: raw = 4.998V  → gain = (5-0)/(4.998-0.002)=1.0004
 *
 * Reference: JCGM 100:2008, Annex H (Calibration examples)
 *
 * Complexity: O(1)
 */
bool ate_cal_two_point(double ref_lo, double raw_lo,
                       double ref_hi, double raw_hi,
                       AteCalLinear *cal)
{
    if (!cal) return false;

    double delta_raw = raw_hi - raw_lo;
    if (fabs(delta_raw) < 1e-15) return false;

    cal->gain   = (ref_hi - ref_lo) / delta_raw;
    cal->offset = ref_lo - cal->gain * raw_lo;
    cal->r_squared = 1.0;  /* perfect fit by construction (2 points) */
    cal->max_residual = 0.0;
    cal->calibrate_temp = 25.0;   /* default room temperature */

    return true;
}

/* --- L2: Apply Linear Calibration --- */

double ate_cal_apply_linear(double raw_value, const AteCalLinear *cal)
{
    if (!cal) return raw_value;
    return cal->gain * raw_value + cal->offset;
}

/* --- L5: Polynomial Calibration (Least Squares) --- */

/**
 * Multi-point polynomial calibration via least squares.
 * Fits: y_cor = a0 + a1*x + a2*x^2 + ... + a_{order}*x^{order}
 *
 * Method: Normal equations: (V^T V) a = V^T y
 * where V is the Vandermonde matrix: V[i][j] = x_i^j
 *
 * Requires n_points > order for well-conditioned system.
 * For high orders, use double precision to avoid
 * ill-conditioning of the Vandermonde matrix.
 *
 * For stability with high-order polynomials (order ≥ 3),
 * centers the x-data before fitting:
 *   x_centered = x_raw - mean(x_raw)
 *
 * This reduces the condition number of V^T V significantly.
 *
 * Reference: Press et al., "Numerical Recipes in C",
 *   2nd Ed., Section 15.4 (Polynomial Fitting)
 *
 * Complexity: O(n_points * order^2 + order^3)
 */
bool ate_cal_polynomial(const double *ref_values,
                         const double *raw_values,
                         size_t n_points, uint32_t order,
                         AteCalPolynomial *cal)
{
    if (!ref_values || !raw_values || !cal || n_points <= order || order > 5)
        return false;

    /* Center raw values for numerical stability */
    double x_mean = 0.0;
    for (size_t i = 0; i < n_points; i++)
        x_mean += raw_values[i];
    x_mean /= (double)n_points;

    /* Build normal equations: V^T V * a = V^T y
       With centered data: x' = x - x_mean */
    size_t m = (size_t)order + 1;
    /* We solve a simplified system using Gaussian elimination
       on an (m x m) matrix and (m x 1) vector. */

    /* For stability, build the augmented matrix directly */
    double **A = (double **)malloc(m * sizeof(double *));
    double  *b = (double *)malloc(m * sizeof(double));
    for (size_t i = 0; i < m; i++) {
        A[i] = (double *)calloc(m, sizeof(double));
    }

    for (size_t k = 0; k < n_points; k++) {
        double xc = raw_values[k] - x_mean;
        double y  = ref_values[k];
        double xp = 1.0;
        for (size_t i = 0; i < m; i++) {
            b[i] += y * xp;
            double xp2 = 1.0;
            for (size_t j = 0; j < m; j++) {
                A[i][j] += xp * xp2;
                xp2 *= xc;
            }
            xp *= xc;
        }
    }

    /* Gaussian elimination with partial pivoting */
    for (size_t col = 0; col < m; col++) {
        /* Find pivot */
        size_t pivot = col;
        double max_val = fabs(A[col][col]);
        for (size_t row = col + 1; row < m; row++) {
            if (fabs(A[row][col]) > max_val) {
                max_val = fabs(A[row][col]);
                pivot = row;
            }
        }
        if (max_val < 1e-15) {
            /* Singular — free memory */
            for (size_t i = 0; i < m; i++) free(A[i]);
            free(A); free(b);
            return false;
        }

        /* Swap rows */
        if (pivot != col) {
            double *tmp_row = A[col];
            A[col] = A[pivot];
            A[pivot] = tmp_row;
            double tmp_b = b[col];
            b[col] = b[pivot];
            b[pivot] = tmp_b;
        }

        /* Eliminate below */
        for (size_t row = col + 1; row < m; row++) {
            double factor = A[row][col] / A[col][col];
            for (size_t j = col; j < m; j++) {
                A[row][j] -= factor * A[col][j];
            }
            b[row] -= factor * b[col];
        }
    }

    /* Back substitution */
    double *coeffs = (double *)calloc(m, sizeof(double));
    for (size_t i = m; i-- > 0; ) {
        double sum = b[i];
        for (size_t j = i + 1; j < m; j++) {
            sum -= A[i][j] * coeffs[j];
        }
        if (fabs(A[i][i]) > 1e-15)
            coeffs[i] = sum / A[i][i];
        else
            coeffs[i] = 0.0;
    }

    /* Convert centered coefficients back to raw domain:
       p(x) = sum a_i * (x - x_mean)^i
            = sum(b_i * x^i) where b_k = sum_{i=k}^{n} a_i * C(i,k) * (-x_mean)^{i-k} */
    for (uint32_t k = 0; k <= order; k++) {
        cal->coeffs[k] = 0.0;
        for (size_t i = k; i <= (size_t)order; i++) {
            /* binomial coefficient C(i, k) */
            double binom = 1.0;
            for (size_t j = 1; j <= k; j++)
                binom = binom * (double)(i - k + j) / (double)j;
            double term = coeffs[i] * binom;
            /* Multiply by (-x_mean)^(i-k) */
            double pow_neg = 1.0;
            for (size_t p = 0; p < i - k; p++)
                pow_neg *= -x_mean;
            cal->coeffs[k] += term * pow_neg;
        }
    }
    for (uint32_t k = order + 1; k < 6; k++) {
        cal->coeffs[k] = 0.0;
    }

    /* Compute R-squared and max residual */
    double ss_res = 0.0, ss_tot = 0.0;
    double y_mean = 0.0;
    for (size_t i = 0; i < n_points; i++) y_mean += ref_values[i];
    y_mean /= (double)n_points;

    cal->max_residual = 0.0;
    for (size_t i = 0; i < n_points; i++) {
        double pred = ate_cal_apply_polynomial(raw_values[i], cal);
        double resid = ref_values[i] - pred;
        ss_res += resid * resid;
        double diff = ref_values[i] - y_mean;
        ss_tot += diff * diff;
        if (fabs(resid) > cal->max_residual)
            cal->max_residual = fabs(resid);
    }

    cal->r_squared = (ss_tot > 0.0) ? 1.0 - ss_res / ss_tot : 1.0;
    cal->order = order;
    cal->calibrate_temp = 25.0;

    /* Cleanup */
    for (size_t i = 0; i < m; i++) free(A[i]);
    free(A); free(b); free(coeffs);

    return true;
}

/* --- L2: Apply Polynomial Calibration --- */

/**
 * Evaluate polynomial with Horner's method.
 * y = a0 + x*(a1 + x*(a2 + x*(a3 + ...)))
 *
 * Horner's method requires only N multiplications and N additions
 * for an N-th degree polynomial, vs O(N^2) for naive evaluation.
 *
 * Reference: Knuth, "The Art of Computer Programming",
 *   Vol. 2, Section 4.6.4 (Polynomial Evaluation)
 *
 * Complexity: O(order)
 */
double ate_cal_apply_polynomial(double raw_value,
                                 const AteCalPolynomial *cal)
{
    if (!cal) return raw_value;

    double result = 0.0;
    for (int i = (int)cal->order; i >= 0; i--) {
        result = result * raw_value + cal->coeffs[i];
    }
    return result;
}

/* --- L5: Golden Unit Calibration --- */

/**
 * Uses a known-good "golden" DUT, fully characterized on a
 * reference ATE, to compute per-parameter correction offsets.
 *
 * For each parameter i:
 *   correction[i] = golden_value[i] - ate_value[i]
 *   corrected_value = ate_measurement + correction[i]
 *
 * This method compensates for systematic differences between
 * ATE systems, including socket, cabling, and instrument
 * differences.
 *
 * Important: the golden DUT must be stable over time
 * (negligible drift between measurements on the two systems).
 *
 * Reference: Burns & Roberts, Section 14.6 (Golden DUT Method)
 *
 * Complexity: O(n_params)
 */
void ate_cal_golden_unit(const double *golden_values,
                          const double *ate_values,
                          size_t n_params,
                          double *corrections)
{
    if (!golden_values || !ate_values || !corrections) return;

    for (size_t i = 0; i < n_params; i++) {
        corrections[i] = golden_values[i] - ate_values[i];
    }
}

/* --- L4: Uncertainty Propagation through Calibration Chain --- */

/**
 * Chain of calibration transfers (NIST → reference lab →
 * working standard → ATE).
 *
 * Each transfer step adds uncertainty. Per GUM:
 *   u_total^2 = u_nist^2 + u_step1^2 + u_step2^2 + ... + u_stepN^2
 *
 * This assumes independent (uncorrelated) uncertainties
 * at each transfer step, which is typically conservative.
 *
 * Example:
 *   NIST primary: u = 1e-6
 *   Transfer to reference lab: u = 2e-6
 *   Transfer to working standard: u = 5e-6
 *   Transfer to ATE: u = 10e-6
 *   Combined: sqrt(1+4+25+100)e-6 = 11.4e-6
 *
 * Reference: ISO/IEC 17025, "General Requirements for the
 *   Competence of Testing and Calibration Laboratories"
 *
 * Complexity: O(n_steps)
 */
double ate_cal_uncertainty_chain(const double *step_uncertainties,
                                  size_t n_steps,
                                  double nist_uncertainty)
{
    double sum_sq = nist_uncertainty * nist_uncertainty;

    if (step_uncertainties) {
        for (size_t i = 0; i < n_steps; i++) {
            sum_sq += step_uncertainties[i] * step_uncertainties[i];
        }
    }

    return sqrt(sum_sq);
}

/* --- L4: Expanded Uncertainty (GUM) --- */

/**
 * Combines Type A (statistical, from repeated measurements)
 * and Type B (from specifications, calibration certificates,
 * manufacturer data) uncertainties.
 *
 * Type A: evaluated by statistical analysis of repeated observations.
 *   u_A = s / sqrt(n) where s = sample standard deviation
 *
 * Type B: evaluated by means other than statistical analysis.
 *   Typically: u_B = tolerance / divisor
 *     (divisor = sqrt(3) for uniform, 2 for normal, sqrt(6) for triangular)
 *
 * Combined standard uncertainty: u_c = sqrt(Σ u_A² + Σ u_B²)
 * Expanded uncertainty: U = k * u_c
 *   where k is the coverage factor:
 *     k = 2 for ~95% confidence level (most common)
 *     k = 3 for ~99.7% confidence level
 *
 * Reference: JCGM 100:2008, Section 5-6
 *
 * Complexity: O(n_a + n_b)
 */
double ate_cal_expanded_uncertainty(const double *type_a_uncertainties,
                                     size_t n_a,
                                     const double *type_b_uncertainties,
                                     size_t n_b,
                                     double coverage_factor_k)
{
    double sum_sq = 0.0;

    if (type_a_uncertainties) {
        for (size_t i = 0; i < n_a; i++)
            sum_sq += type_a_uncertainties[i] * type_a_uncertainties[i];
    }

    if (type_b_uncertainties) {
        for (size_t i = 0; i < n_b; i++)
            sum_sq += type_b_uncertainties[i] * type_b_uncertainties[i];
    }

    return coverage_factor_k * sqrt(sum_sq);
}

/* --- L5: Interleaved ADC Calibration --- */

/**
 * Time-interleaved ADC arrays suffer from gain, offset, and
 * timing mismatches between channels, creating spurious tones.
 *
 * Calibration per IEEE 1241:
 *   1. Offset_i = mean(samples from channel i)
 *   2. Gain_i   = RMS(all_channels_combined) / RMS(channel_i)
 *
 * After calibration:
 *   sample_corrected[i][k] = (sample[i][k] - offset_i) * gain_i
 *
 * Timing skew calibration (more advanced) requires known
 * reference tone and cross-correlation between channels.
 *
 * Here we implement gain and offset mismatch correction.
 *
 * Reference: IEEE Std 1241-2010, Annex A (ADC Architectures
 *   and Testing)
 *
 * Complexity: O(n_channels * n_samples)
 */
void ate_cal_interleaved_adc(const double *channel_samples,
                              size_t n_channels, size_t n_samples,
                              double *offsets, double *gains)
{
    if (!channel_samples || !offsets || !gains || n_channels == 0)
        return;
    if (n_samples == 0) {
        for (size_t c = 0; c < n_channels; c++) {
            offsets[c] = 0.0;
            gains[c]   = 1.0;
        }
        return;
    }

    /* Compute per-channel offsets (means) and RMS */
    double *chan_offset = (double *)calloc(n_channels, sizeof(double));
    double *chan_rms    = (double *)calloc(n_channels, sizeof(double));

    for (size_t c = 0; c < n_channels; c++) {
        double sum = 0.0, sum_sq = 0.0;
        for (size_t s = 0; s < n_samples; s++) {
            double val = channel_samples[c * n_samples + s];
            sum += val;
            sum_sq += val * val;
        }
        chan_offset[c] = sum / (double)n_samples;
        chan_rms[c]    = sqrt(sum_sq / (double)n_samples);
    }

    /* Compute global RMS (average of per-channel RMS) */
    double global_rms = 0.0;
    for (size_t c = 0; c < n_channels; c++) {
        global_rms += chan_rms[c];
    }
    global_rms /= (double)n_channels;

    /* Compute gain per channel */
    for (size_t c = 0; c < n_channels; c++) {
        offsets[c] = chan_offset[c];
        if (chan_rms[c] > 1e-15)
            gains[c] = global_rms / chan_rms[c];
        else
            gains[c] = 1.0;
    }

    free(chan_offset);
    free(chan_rms);
}

/* --- L8: Kalman Drift Compensation --- */

/**
 * 1D Kalman filter for tracking calibration drift.
 *
 * State vector: [estimated_true_value, error_covariance]
 *
 * Model:
 *   Prediction: x_k|k-1 = x_k-1|k-1 + drift_rate * dt
 *               P_k|k-1 = P_k-1|k-1 + Q (process noise)
 *   Update:     K = P_k|k-1 / (P_k|k-1 + R)
 *               x_k|k = x_k|k-1 + K * (z_k - x_k|k-1)
 *               P_k|k = (1 - K) * P_k|k-1
 * where Q = process_noise^2, R = measurement_noise^2
 *
 * Applications:
 *   - Tracking reference voltage drift over days
 *   - Compensating temperature-induced calibration changes
 *   - Detecting calibration anomalies (large innovations)
 *
 * Reference: Kalman, "A New Approach to Linear Filtering
 *   and Prediction Problems", Trans. ASME, 1960
 *
 * Complexity: O(1) per update
 */
void ate_cal_kalman_drift(double measurement, double dt,
                           double drift_rate,
                           double process_noise, double meas_noise,
                           double state[2])
{
    double x = state[0];  /* current state estimate */
    double p = state[1];  /* current error covariance */

    /* Prediction step */
    double x_pred = x + drift_rate * dt;
    double p_pred = p + process_noise * process_noise * dt;

    /* Measurement update */
    double k_gain = p_pred / (p_pred + meas_noise * meas_noise);
    double x_upd  = x_pred + k_gain * (measurement - x_pred);
    double p_upd  = (1.0 - k_gain) * p_pred;

    state[0] = x_upd;
    state[1] = p_upd;
}

/* --- L5: Self-Calibration Check --- */

/**
 * Periodic self-calibration: measure internal precision reference
 * and verify it's within acceptable drift.
 *
 * Many ATE systems include:
 *   - Precision bandgap voltage reference (e.g., 1.024V ±0.05%)
 *   - Precision resistor network (e.g., 10kΩ ±0.01%)
 *   - Temperature sensor for ambient compensation
 *
 * If drift exceeds max_allowable, the ATE needs external
 * calibration using traceable standards.
 *
 * Complexity: O(1)
 */
bool ate_cal_self_check(double internal_ref, double measured,
                         double max_allowable_drift,
                         double *correction_needed)
{
    double error = measured - internal_ref;
    if (correction_needed) *correction_needed = -error;
    return (fabs(error) <= max_allowable_drift);
}

/* --- L1: Full Scale Error --- */

double ate_cal_full_scale_error(double measured_max, double full_scale)
{
    if (fabs(full_scale) < 1e-15) return 0.0;
    return (measured_max - full_scale) / fabs(full_scale) * 100.0;
}

/* --- L5: Calibration Interval Estimation --- */

/**
 * Recommendation for next calibration date based on
 * observed drift rate.
 *
 * Per NCSL RP-1:
 *   If drift is within 80% of tolerance → extend interval
 *   If drift exceeds tolerance → shorten interval
 *
 * Interval = (max_error - current_error) / drift_rate_per_day
 * with safety factor of 0.5 applied.
 *
 * Reference: NCSL RP-1, "Establishment and Adjustment of
 *   Calibration Intervals"
 *
 * Complexity: O(1)
 */
double ate_cal_interval_days(double current_error,
                              double drift_rate_per_day,
                              double max_allowable_error)
{
    if (drift_rate_per_day <= 0.0) return 365.0; /* default: 1 year */

    double margin = max_allowable_error - current_error;
    if (margin <= 0.0) return 0.0; /* already out of tolerance */

    double interval = margin / drift_rate_per_day;
    /* Apply 50% safety factor */
    return interval * 0.5;
}
