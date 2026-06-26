/**
 * ate_mixed_signal.c — Mixed-Signal and RF Testing Implementation
 *
 * Implements ADC testing (histogram, DNL/INL, SNR/SINAD/ENOB/SFDR/THD,
 * sine-wave curve fit), DAC testing, RF testing (EVM, noise figure,
 * IIP3, phase noise, IQ imbalance).
 *
 * Knowledge Coverage:
 *   L1: ENOB, SINAD, SNR, SFDR, THD, INL, DNL, EVM, NF, IIP3, phase noise
 *   L2: Coherent sampling, histogram testing, FFT-based spectral analysis
 *   L3: DFT spectral analysis, IEEE 1241 sine-fit math
 *   L4: IEEE Std 1241-2010 ADC testing standard,
 *       Nyquist sampling theorem in test context
 *   L5: Histogram method, sine-wave curve fit (3-parameter),
 *       FFT-based SNR/SINAD/SFDR/THD, Y-factor noise figure
 *   L6: Full ADC characterization, RF receiver EVM analysis
 *   L7: 5G/WiFi transceiver test applications
 */

#include "ate_mixed_signal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* === L1: ADC Ideal Transition Levels === */

/**
 * For an N-bit ADC with input range [Vmin, Vmax]:
 *   LSB = (Vmax - Vmin) / 2^N
 *   Transition[k] = Vmin + (k + 0.5) * LSB  for k = 0, 1, ..., 2^N-2
 *
 * The 0.5 LSB offset centers each code's decision level
 * in the middle of its input voltage interval.
 * Code 0: input < T[0]
 * Code k: T[k-1] ≤ input < T[k]  for k = 1..2^N-2
 * Code 2^N-1: input ≥ T[2^N-2]
 *
 * Reference: IEEE Std 1241-2010, Section 4.6 (Transition Levels)
 *
 * Complexity: O(2^N)
 */
void ate_adc_ideal_transitions(double *transition_levels,
                                uint32_t n_bits,
                                double vref_min, double vref_max)
{
    if (!transition_levels || n_bits == 0) return;

    size_t n_trans = (size_t)1 << n_bits;
    if (n_trans < 2) return;
    n_trans--; /* 2^N - 1 transitions */

    double lsb = (vref_max - vref_min) / (double)((size_t)1 << n_bits);

    for (size_t k = 0; k < n_trans; k++) {
        transition_levels[k] = vref_min + ((double)k + 0.5) * lsb;
    }
}

/* === L5: ADC Histogram === */

/**
 * Build a histogram of ADC output codes from captured samples.
 *
 * For coherent sine-wave testing:
 *   - Use prime number of cycles to avoid repetitive sampling
 *   - Number of samples should be power of 2 for clean FFT
 *
 * The histogram counts how many times each code appears.
 * For a full-scale sine wave input, the histogram has
 * a characteristic "U-shape" (bathtub curve) because
 * the sine wave spends more time near the peaks.
 *
 * Reference: IEEE Std 1241-2010, Section 4.3 (Histogram Test)
 *
 * Complexity: O(n_samples)
 */
void ate_adc_histogram(const uint32_t *samples, size_t n_samples,
                        uint32_t n_bits, AteAdcHistogram *hist)
{
    if (!samples || !hist || n_samples == 0 || n_bits == 0) return;

    size_t num_codes = (size_t)1 << n_bits;

    hist->num_bins = num_codes;
    hist->total_hits = n_samples;
    hist->code_width_lsb = 1.0;

    /* Allocate and zero bin counts */
    hist->bin_counts = (double *)calloc(num_codes, sizeof(double));
    if (!hist->bin_counts) return;

    hist->min_code = (double)samples[0];
    hist->max_code = (double)samples[0];

    for (size_t i = 0; i < n_samples; i++) {
        uint32_t code = samples[i];
        if (code < num_codes) {
            hist->bin_counts[code] += 1.0;
        }
        if ((double)code < hist->min_code) hist->min_code = (double)code;
        if ((double)code > hist->max_code) hist->max_code = (double)code;
    }
}

/* === L5: DNL from Histogram === */

/**
 * Differential nonlinearity from histogram test.
 *
 * DNL[k] = (count[k] - count_ideal) / count_ideal
 * where count_ideal[k] is the expected count for code k
 * given the input signal's PDF.
 *
 * For a sine wave input A*sin(ωt) + DC:
 * The PDF of the samples is: p(V) = 1 / (π * sqrt(A² - (V-DC)²))
 *
 * For the histogram method without PDF correction
 * (approximating uniform distribution when many codes are hit):
 *   count_ideal = total_hits / num_codes_hit
 *   DNL[k] = count[k] / count_ideal - 1
 *
 * For codes that are not hit (count=0):
 *   DNL[k] = -1.0 (missing code)
 *
 * IEEE 1241 requires sine-wave PDF correction for accurate DNL.
 * This implementation uses the simplified method suitable for
 * ramp histogram (which gives uniform code distribution).
 *
 * Reference: Doernberg, Lee & Hodges, "Full-Speed Testing of
 *   A/D Converters", IEEE JSSC, 1984
 *
 * Complexity: O(num_codes)
 */
void ate_adc_dnl_from_histogram(const AteAdcHistogram *hist,
                                 double *dnl, double *max_dnl)
{
    if (!hist || !hist->bin_counts || hist->num_bins == 0) {
        if (max_dnl) *max_dnl = 0.0;
        return;
    }

    size_t num_codes = hist->num_bins;

    /* Count active codes (codes with non-zero hits) */
    size_t active_codes = 0;
    for (size_t i = 0; i < num_codes; i++) {
        if (hist->bin_counts[i] > 0.0) active_codes++;
    }

    if (active_codes == 0) {
        if (max_dnl) *max_dnl = 0.0;
        return;
    }

    double ideal_count = (double)hist->total_hits / (double)active_codes;
    double dnl_max_abs = 0.0;

    for (size_t i = 0; i < num_codes && dnl; i++) {
        if (hist->bin_counts[i] > 0.0) {
            dnl[i] = hist->bin_counts[i] / ideal_count - 1.0;
        } else {
            dnl[i] = -1.0; /* missing code */
        }
        if (fabs(dnl[i]) > dnl_max_abs) dnl_max_abs = fabs(dnl[i]);
    }

    if (max_dnl) *max_dnl = dnl_max_abs;
}

/* === L5: INL from DNL === */

/**
 * Integral nonlinearity is the cumulative sum of DNL.
 *
 * INL[k] = Σ_{i=0}^{k-1} DNL[i]
 * INL[0] = 0 (by definition)
 *
 * INL represents the deviation of the actual transfer
 * function from the ideal straight line. Units are LSB.
 *
 * Endpoint INL: straight line through first and last transitions.
 * Best-fit INL: straight line that minimizes max INL.
 *
 * Here we compute endpoint INL (simplest definition).
 *
 * Reference: IEEE Std 1241-2010, Section 4.5 (INL)
 *
 * Complexity: O(n_codes)
 */
void ate_adc_inl_from_dnl(const double *dnl, size_t n_codes,
                           double *inl, double *max_inl)
{
    if (!dnl || !inl || n_codes == 0) {
        if (max_inl) *max_inl = 0.0;
        return;
    }

    double cumulative = 0.0;
    double max_abs = 0.0;

    inl[0] = 0.0;
    for (size_t i = 1; i < n_codes; i++) {
        cumulative += dnl[i - 1];
        inl[i] = cumulative;
        if (fabs(cumulative) > max_abs) max_abs = fabs(cumulative);
    }

    if (max_inl) *max_inl = max_abs;
}

/* === L5: SNR from FFT === */

/**
 * Signal-to-Noise Ratio from FFT spectrum.
 *
 * SNR = 10 * log10( P_signal / P_noise )
 *
 * where:
 *   P_signal = |X[signal_bin]|^2
 *   P_noise  = sum over all bins excluding signal and harmonics
 *              of |X[bin]|^2
 *
 * Coherent sampling is assumed: the signal and sampling
 * frequencies are related such that the signal falls
 * exactly on one FFT bin.
 *
 * For non-coherent sampling, windowing (Hann, Blackman-Harris)
 * must be used to reduce spectral leakage.
 *
 * Reference: IEEE Std 1241-2010, Section 4.7 (SNR)
 *
 * Complexity: O(n_fft)
 */
double ate_adc_snr_from_fft(const double *fft_magnitude, size_t n_fft,
                             size_t signal_bin,
                             const size_t *harmonic_bins,
                             size_t n_harmonics)
{
    if (!fft_magnitude || n_fft == 0 || signal_bin >= n_fft)
        return -INFINITY;

    /* Build a set of bins to exclude (signal + harmonics + DC) */
    bool *exclude = (bool *)calloc(n_fft, sizeof(bool));
    exclude[signal_bin] = true;
    exclude[0] = true; /* DC bin */
    if (harmonic_bins) {
        for (size_t h = 0; h < n_harmonics; h++) {
            if (harmonic_bins[h] < n_fft)
                exclude[harmonic_bins[h]] = true;
        }
    }

    double p_signal = fft_magnitude[signal_bin] * fft_magnitude[signal_bin];
    double p_noise = 0.0;
    size_t n_noise_bins = 0;

    for (size_t i = 0; i < n_fft; i++) {
        if (!exclude[i]) {
            p_noise += fft_magnitude[i] * fft_magnitude[i];
            n_noise_bins++;
        }
    }

    free(exclude);

    if (p_noise < 1e-30 || p_signal < 1e-30) return -INFINITY;

    return 10.0 * log10(p_signal / p_noise);
}

/* === L5: SINAD from FFT === */

/**
 * Signal-to-Noise-and-Distortion ratio.
 *
 * SINAD = 10 * log10( P_signal / (P_total - P_signal) )
 *
 * where P_total = sum of all bin powers (excluding DC).
 * SINAD includes all noise and distortion (harmonics, spurs).
 *
 * SINAD is always ≤ SNR because SNR excludes harmonics.
 *
 * Reference: IEEE Std 1241-2010, Section 4.8 (SINAD)
 *
 * Complexity: O(n_fft)
 */
double ate_adc_sinad_from_fft(const double *fft_magnitude, size_t n_fft,
                               size_t signal_bin)
{
    if (!fft_magnitude || n_fft <= 1 || signal_bin >= n_fft)
        return -INFINITY;

    double p_signal = fft_magnitude[signal_bin] * fft_magnitude[signal_bin];

    /* Exclude DC (bin 0) */
    double p_total_minus_dc = 0.0;
    for (size_t i = 1; i < n_fft; i++) {
        p_total_minus_dc += fft_magnitude[i] * fft_magnitude[i];
    }

    double p_nad = p_total_minus_dc - p_signal; /* noise + distortion */
    if (p_nad < 1e-30 || p_signal < 1e-30) return -INFINITY;

    return 10.0 * log10(p_signal / p_nad);
}

/* === L4: ENOB from SINAD === */

/**
 * Effective Number of Bits.
 *
 * ENOB = (SINAD_dB - 1.76) / 6.02
 *
 * Where 1.76 dB = 10*log10(1.5) comes from the quantization
 * noise power of an ideal N-bit ADC with a full-scale sine wave:
 *   SNR_ideal = 6.02*N + 1.76 dB
 *
 * Derivation:
 *   Quantization noise power = LSB²/12
 *   Full-scale sine power = (2^N * LSB / 2)² / 2 = LSB² * 2^(2N-3)
 *   SNR_ideal = 10*log10(LSB² * 2^(2N-3) / (LSB²/12))
 *             = 10*log10(12 * 2^(2N-3))
 *             = 10*log10(12) + 20*(N)*log10(2) - 30*log10(2)
 *             = 10.79 + 6.02*N - 9.03
 *             = 6.02*N + 1.76 dB
 *
 * Reference: IEEE Std 1241-2010, Section 4.9 (ENOB)
 *
 * Complexity: O(1)
 */
double ate_adc_enob_from_sinad(double sinad_db)
{
    return (sinad_db - 1.76) / 6.02;
}

/* === L5: SFDR from FFT === */

/**
 * Spurious-Free Dynamic Range.
 *
 * SFDR = 10 * log10( P_signal / P_max_spur )
 *
 * Where P_max_spur is the power of the largest spurious
 * frequency component (harmonic or non-harmonic).
 * DC and the signal bin itself are excluded from spur search.
 *
 * SFDR is critical for communication applications where
 * spurs can cause false signal detection (radar) or
 * interfere with adjacent channels (cellular).
 *
 * Reference: Kester, "Data Conversion Handbook",
 *   Section 2.3 (SFDR)
 *
 * Complexity: O(n_fft)
 */
double ate_adc_sfdr_from_fft(const double *fft_magnitude, size_t n_fft,
                              size_t signal_bin)
{
    if (!fft_magnitude || n_fft <= 2 || signal_bin >= n_fft)
        return -INFINITY;

    double p_signal = fft_magnitude[signal_bin] * fft_magnitude[signal_bin];
    double p_max_spur = 0.0;

    /* Search for maximum spur (exclude DC and signal) */
    for (size_t i = 1; i < n_fft; i++) {
        if (i == signal_bin) continue;
        double p = fft_magnitude[i] * fft_magnitude[i];
        if (p > p_max_spur) p_max_spur = p;
    }

    if (p_max_spur < 1e-30 || p_signal < 1e-30) return -INFINITY;
    return 10.0 * log10(p_signal / p_max_spur);
}

/* === L5: THD from FFT === */

/**
 * Total Harmonic Distortion.
 *
 * THD = 10 * log10( Σ P_harmonics / P_signal )
 *
 * Typically includes harmonics 2 through 5 (or 2 through 10
 * for high-resolution converters).
 *
 * THD is expressed as a negative number in dB (e.g., -72dB).
 * For high-quality audio ADCs, THD < -100dB.
 *
 * Reference: IEEE Std 1241-2010, Section 4.10 (THD)
 *
 * Complexity: O(n_harmonics)
 */
double ate_adc_thd_from_fft(const double *fft_magnitude,
                             const size_t *harmonic_bins,
                             size_t n_harmonics, size_t signal_bin)
{
    if (!fft_magnitude || !harmonic_bins || n_harmonics == 0)
        return 0.0;

    double p_signal = fft_magnitude[signal_bin] * fft_magnitude[signal_bin];
    if (p_signal < 1e-30) return 0.0;

    double p_harmonics = 0.0;
    for (size_t h = 0; h < n_harmonics; h++) {
        size_t bin = harmonic_bins[h];
        p_harmonics += fft_magnitude[bin] * fft_magnitude[bin];
    }

    if (p_harmonics < 1e-30) return -300.0; /* effectively zero */
    return 10.0 * log10(p_harmonics / p_signal);
}

/* === L5: 3-Parameter Sine Fit (IEEE 1241) === */

/**
 * Fits: y[n] = A*cos(ω₀*n*Ts) + B*sin(ω₀*n*Ts) + C
 *
 * where ω₀ is the known frequency.
 *
 * This is a linear least-squares problem:
 *
 * Create matrix D: [cos(ω₀*n*Ts), sin(ω₀*n*Ts), 1] for n=0..N-1
 * Solve: D^T D * [A, B, C]^T = D^T * y
 *
 * For coherent sampling (integer number of cycles):
 *   D^T D simplifies because Σ cos*sin = 0 and Σ cos² ≈ Σ sin² ≈ N/2
 *   This gives closed-form solutions.
 *
 * The fit residual is used to compute additional noise beyond
 * quantization noise.
 *
 * Reference: IEEE Std 1241-2010, Section 4.4.3 (3-Parameter Fit)
 *
 * Complexity: O(N)
 */
void ate_adc_sine_fit_3param(const double *samples, size_t n,
                              double f0_hz, double sample_rate_hz,
                              double *a, double *b, double *c)
{
    if (!samples || n < 3 || !a || !b || !c) {
        if (a) *a = 0.0;
        if (b) *b = 0.0;
        if (c) *c = 0.0;
        return;
    }

    double omega = 2.0 * M_PI * f0_hz / sample_rate_hz;

    /* Build normal equations for D^T D and D^T y */
    double s_cos_sq = 0.0, s_sin_sq = 0.0;
    double s_cos_sin = 0.0, s_cos = 0.0, s_sin = 0.0;
    double s_y_cos = 0.0, s_y_sin = 0.0, s_y = 0.0;

    for (size_t i = 0; i < n; i++) {
        double phi = omega * (double)i;
        double cos_phi = cos(phi);
        double sin_phi = sin(phi);
        double y = samples[i];

        s_cos_sq  += cos_phi * cos_phi;
        s_sin_sq  += sin_phi * sin_phi;
        s_cos_sin += cos_phi * sin_phi;
        s_cos     += cos_phi;
        s_sin     += sin_phi;
        s_y_cos   += y * cos_phi;
        s_y_sin   += y * sin_phi;
        s_y       += y;
    }

    /* For coherent sampling, off-diagonal terms ≈ 0.
       Use full 3x3 solution via closed-form for robustness. */

    double DTD[9] = {
        s_cos_sq, s_cos_sin, s_cos,
        s_cos_sin, s_sin_sq, s_sin,
        s_cos,     s_sin,    (double)n
    };

    double DTy[3] = { s_y_cos, s_y_sin, s_y };

    /* Solve 3x3 using Cramer's rule */
    double det = DTD[0] * (DTD[4] * DTD[8] - DTD[5] * DTD[7])
               - DTD[1] * (DTD[3] * DTD[8] - DTD[5] * DTD[6])
               + DTD[2] * (DTD[3] * DTD[7] - DTD[4] * DTD[6]);

    if (fabs(det) < 1e-15) {
        /* Fallback: degenerate case */
        *a = 0.0; *b = 0.0; *c = s_y / (double)n;
        return;
    }

    /* Cramer's rule for each variable */
    double det_a = DTy[0] * (DTD[4] * DTD[8] - DTD[5] * DTD[7])
                 - DTD[1] * (DTy[1] * DTD[8] - DTD[5] * DTy[2])
                 + DTD[2] * (DTy[1] * DTD[7] - DTD[4] * DTy[2]);

    double det_b = DTD[0] * (DTy[1] * DTD[8] - DTD[5] * DTy[2])
                 - DTy[0] * (DTD[3] * DTD[8] - DTD[5] * DTD[6])
                 + DTD[2] * (DTD[3] * DTy[2] - DTy[1] * DTD[6]);

    double det_c = DTD[0] * (DTD[4] * DTy[2] - DTy[1] * DTD[7])
                 - DTD[1] * (DTD[3] * DTy[2] - DTy[1] * DTD[6])
                 + DTy[0] * (DTD[3] * DTD[7] - DTD[4] * DTD[6]);

    *a = det_a / det;
    *b = det_b / det;
    *c = det_c / det;
}

/* === L6: EVM (Error Vector Magnitude) === */

/**
 * EVM measures the modulation quality for QPSK/QAM signals.
 *
 * EVM_rms = sqrt( (1/N) * Σ |V_measured - V_ideal|² ) / |V_ideal_max| * 100%
 *
 * For each symbol n:
 *   V_measured[n] = I_meas[n] + j*Q_meas[n]
 *   V_ideal[n]    = I_ideal[n] + j*Q_ideal[n]
 *
 * EVM indicates:
 *   - Transmitter linearity
 *   - Phase noise contribution
 *   - IQ imbalance effects
 *   - ADC/DAC impairments
 *
 * For 256QAM: EVM < 1% for reliable demodulation
 * For QPSK: EVM < 17.5% for BER < 1e-6
 * For 64QAM (LTE): EVM < 8%
 * For 5G NR 256QAM: EVM < 3.5%
 *
 * Reference: ETSI TS 138.104 (5G NR Base Station Conformance)
 *   Section 6.5.2 (Transmitter EVM)
 *
 * Complexity: O(n_symbols)
 */
double ate_rf_evm_percent(const double *measured_i,
                           const double *measured_q,
                           const double *ideal_i,
                           const double *ideal_q,
                           size_t n_symbols,
                           double max_mag)
{
    if (!measured_i || !measured_q || !ideal_i || !ideal_q ||
        n_symbols == 0 || max_mag <= 0.0)
        return 100.0;

    double sum_sq_error = 0.0;
    for (size_t i = 0; i < n_symbols; i++) {
        double di = measured_i[i] - ideal_i[i];
        double dq = measured_q[i] - ideal_q[i];
        sum_sq_error += di * di + dq * dq;
    }

    double rms_error = sqrt(sum_sq_error / (double)n_symbols);
    return (rms_error / max_mag) * 100.0;
}

/* === L5: Noise Figure (Y-Factor Method) === */

/**
 * Y-factor method for noise figure using a calibrated
 * noise source (e.g., a noise diode with known ENR).
 *
 * Step 1: Measure power with noise source OFF → P_cold
 * Step 2: Measure power with noise source ON  → P_hot
 * Step 3: Y = P_hot / P_cold (linear ratio)
 * Step 4: NF = ENR_dB - 10*log10(Y - 1)
 *
 * Derivation:
 *   P_hot = G * k * B * (T_cold + T_e + T_hot_enr)
 *   P_cold = G * k * B * (T_cold + T_e)
 *   Y = (T_cold + T_e + T_hot_enr) / (T_cold + T_e)
 *   T_e = (T_hot_enr - Y * T_cold) / (Y - 1)
 *   NF  = 10*log10(1 + T_e/T0) where T0 = 290K
 *   Simplified: NF_dB = ENR_dB - 10*log10(Y - 1)
 *
 * Reference: Agilent Application Note 57-1,
 *   "Fundamentals of RF and Microwave Noise Figure Measurements"
 *
 * Complexity: O(1)
 */
double ate_rf_noise_figure_yfactor(double p_hot_watts,
                                    double p_cold_watts,
                                    double enr_db)
{
    if (p_cold_watts <= 0.0 || p_hot_watts <= p_cold_watts)
        return INFINITY;

    double y = p_hot_watts / p_cold_watts;
    double y_minus_one = y - 1.0;

    if (y_minus_one <= 0.0) return INFINITY;

    double nf_db = enr_db - 10.0 * log10(y_minus_one);
    return nf_db;
}

/* === L5: Input IP3 (Two-Tone Test) === */

/**
 * Two-tone third-order intercept point.
 *
 * When two tones at f1 and f2 are input, third-order
 * intermodulation products appear at 2f1-f2 and 2f2-f1.
 *
 * IIP3 = P_in + (P_fund - P_IM3) / 2
 *
 * where P_in = input power per tone (dBm),
 *       P_fund = output fundamental power (dBm),
 *       P_IM3 = output IM3 product power (dBm).
 *
 * The factor 1/2 arises because IM3 grows at 3× the rate
 * of the fundamental (slope 3:1 on log-log plot).
 *
 * Example: P_in = -10 dBm, P_fund = 10 dBm,
 *          P_IM3 = -30 dBm
 *          IIP3 = -10 + (10 - (-30))/2 = -10 + 20 = +10 dBm
 *
 * For a receiver with IIP3 = +10 dBm and -20 dBm interferers,
 * the IM3 products will be at approximately:
 *   P_IM3 = 3*(-20) - 2*(+10) = -60 - 20 = -80 dBm
 *
 * Reference: Razavi, "RF Microelectronics", 2nd Ed.,
 *   Chapter 2 (Nonlinearity)
 *
 * Complexity: O(1)
 */
double ate_rf_iip3_two_tone(double p_in_dbm, double p_fund_dbm,
                             double p_im3_dbm)
{
    return p_in_dbm + (p_fund_dbm - p_im3_dbm) / 2.0;
}

/* === L5: Phase Noise === */

/**
 * Phase noise measurement from spectrum analyzer.
 *
 * L(f_m) = P_ssb(f_offset) / P_carrier [dBc/Hz]
 *
 * where P_ssb is the single-sideband noise power at offset
 * f_m from the carrier, measured in a 1 Hz bandwidth.
 *
 * If measured with resolution bandwidth RBW (Hz):
 *   L(f_m) = P_measured_ssb(dB) - P_carrier(dB) - 10*log10(RBW)
 *
 * Example: carrier = 0 dBm, offset power = -70 dBm at RBW=100 Hz
 *          Phase noise = -70 - 0 - 20 = -90 dBc/Hz
 *
 * Phase noise limits for various standards:
 *   GSM: -121 dBc/Hz @ 600 kHz offset
 *   WiFi 802.11ac: -102 dBc/Hz @ 1 MHz offset
 *   5G NR FR1: -95 dBc/Hz @ 1 MHz offset
 *
 * Reference: IEEE Std 1139, "Standard Definitions of Physical
 *   Quantities for Fundamental Frequency and Time Metrology"
 *
 * Complexity: O(1)
 */
double ate_rf_phase_noise(double carrier_power_db,
                           double offset_power_db,
                           double resolution_bw_hz)
{
    if (resolution_bw_hz <= 0.0) return -INFINITY;
    return offset_power_db - carrier_power_db - 10.0 * log10(resolution_bw_hz);
}

/* === L6: IQ Imbalance === */

/**
 * IQ imbalance computation for direct-conversion receivers.
 *
 * Gain imbalance: G_imbalance = 20*log10(gain_I / gain_Q)
 * Phase imbalance: φ_error = angle between I and Q - 90°
 *
 * Computation method: use correlation between I and Q channels.
 * For ideal quadrature signals: I(t) = A*cos(ωt), Q(t) = A*sin(ωt)
 *   mean(I²) = mean(Q²) = A²/2
 *   mean(I*Q) = 0
 *
 * With gain imbalance G: Q'(t) = (1+G) * A * sin(ωt)
 *   mean(Q'²) / mean(I²) = (1+G)²
 *   gain_imbalance_db = 10*log10(mean(Q²) / mean(I²))
 *
 * With phase error φ: Q'(t) = A * sin(ωt + φ)
 *   I(t)*Q'(t) = A²*cos(ωt)*sin(ωt+φ)
 *              = A²*cos(ωt)*(sin(ωt)cos(φ) + cos(ωt)sin(φ))
 *   mean(I*Q') = A²*sin(φ)/2
 *   mean(I²) = A²/2
 *   sin(φ) = mean(I*Q') / mean(I²)
 *   phase_error = arcsin(mean(I*Q') / mean(I²)) in degrees
 *
 * Reference: Tubbax et al., "Compensation of IQ Imbalance
 *   in OFDM Systems", IEEE ICC, 2003
 *
 * Complexity: O(n)
 */
void ate_rf_iq_imbalance(const double *i_waveform,
                          const double *q_waveform,
                          size_t n,
                          double *gain_imbal_db,
                          double *phase_err_deg)
{
    if (!i_waveform || !q_waveform || n < 2) {
        if (gain_imbal_db) *gain_imbal_db = 0.0;
        if (phase_err_deg) *phase_err_deg = 0.0;
        return;
    }

    double sum_i2 = 0.0, sum_q2 = 0.0, sum_iq = 0.0;
    for (size_t k = 0; k < n; k++) {
        sum_i2 += i_waveform[k] * i_waveform[k];
        sum_q2 += q_waveform[k] * q_waveform[k];
        sum_iq += i_waveform[k] * q_waveform[k];
    }

    /* Gain imbalance */
    if (gain_imbal_db) {
        if (sum_i2 > 1e-15 && sum_q2 > 1e-15) {
            *gain_imbal_db = 10.0 * log10(sum_q2 / sum_i2);
        } else {
            *gain_imbal_db = 0.0;
        }
    }

    /* Phase error */
    if (phase_err_deg) {
        if (sum_i2 > 1e-15) {
            double sin_phi = sum_iq / sum_i2;
            /* Clamp to [-1, 1] for arcsin */
            if (sin_phi > 1.0) sin_phi = 1.0;
            if (sin_phi < -1.0) sin_phi = -1.0;
            *phase_err_deg = asin(sin_phi) * 180.0 / M_PI;
        } else {
            *phase_err_deg = 0.0;
        }
    }
}

/* === PLL Lock Detection === */

/**
 * PLL lock detection via frequency error.
 * Lock is declared when |f_measured - f_target| < lock_tolerance.
 *
 * In production ATE, PLL is typically tested by:
 *   1. Programming the PLL to a target frequency
 *   2. Measuring the output frequency with a frequency counter
 *   3. Verifying it's within lock tolerance
 *
 * Additionally, lock time is measured from PLL enable to
 * frequency settling within tolerance.
 *
 * Reference: Banerjee, "PLL Performance, Simulation and Design",
 *   5th Ed., Chapter 28 (Test and Measurement)
 *
 * Complexity: O(1)
 */
bool ate_pll_is_locked(double measured_freq_hz, double target_freq_hz,
                        double tolerance_ppm)
{
    if (target_freq_hz <= 0.0) return false;
    double error_ppm = fabs(measured_freq_hz - target_freq_hz)
                       / target_freq_hz * 1e6;
    return (error_ppm <= tolerance_ppm);
}

/* === Settling Time Detection === */

/**
 * Detect when a signal has settled to within a specified band.
 * Used for PLL lock time, DAC settling, amplifier step response.
 *
 * Scans a time series and finds the first index where all
 * subsequent samples (for hold_count additional samples)
 * remain within the specified band.
 *
 * Band: target_value ± band_tolerance
 *
 * Complexity: O(n) worst case
 */
int ate_detect_settling_index(const double *time_series, size_t n,
                               double target_value, double band_tolerance,
                               size_t hold_count)
{
    if (!time_series || n < hold_count + 1) return -1;

    for (size_t i = 0; i < n - hold_count; i++) {
        bool all_in_band = true;
        for (size_t j = 0; j <= hold_count; j++) {
            if (fabs(time_series[i + j] - target_value) > band_tolerance) {
                all_in_band = false;
                break;
            }
        }
        if (all_in_band) return (int)i;
    }

    return -1; /* never settled */
}

/* === Two-Tone IMD Measurement === */

/**
 * Two-tone IMD (Intermodulation Distortion) test.
 *
 * Input: two tones at f1 and f2 with equal amplitude A
 * Output spectrum contains:
 *   - Fundamentals at f1, f2
 *   - IM2 products at f1-f2, f1+f2
 *   - IM3 products at 2f1-f2, 2f2-f1
 *   - IM5 products at 3f1-2f2, 3f2-2f1
 *
 * IMD3_dBc = P_im3_dBm - P_fund_dBm (negative value)
 * OIP3 = P_fund_dBm + |IMD3_dBc|/2
 * IIP3 = OIP3 - Gain_dB
 *
 * Reference: Pedro & Carvalho, "Intermodulation Distortion
 *   in Microwave and Wireless Circuits", Artech House, 2003
 *
 * Complexity: O(1)
 */
double ate_rf_imd3_dbc(double p_fund_dbm, double p_im3_dbm)
{
    return p_im3_dbm - p_fund_dbm;
}

/* === Channel Power Measurement === */

/**
 * Channel power from spectrum data using rectangular
 * integration over specified bandwidth.
 *
 * P_channel = Σ (magnitude[bin]^2) * (BW_per_bin / RBW)
 *
 * where BW_per_bin = sample_rate / N_fft.
 *
 * Common measurements:
 *   - Occupied Bandwidth (OBW): 99% power bandwidth
 *   - Adjacent Channel Power Ratio (ACPR): P_adjacent / P_channel
 *
 * Used in testing power amplifiers and transmitters per
 * 3GPP spectral emission masks.
 *
 * Reference: 3GPP TS 36.141 (E-UTRA Base Station Conformance)
 *
 * Complexity: O(n_bins)
 */
double ate_rf_channel_power(const double *magnitude_spectrum,
                             size_t start_bin, size_t end_bin,
                             double bin_bandwidth_hz)
{
    if (!magnitude_spectrum || end_bin < start_bin || bin_bandwidth_hz <= 0.0)
        return 0.0;

    double power = 0.0;
    for (size_t i = start_bin; i <= end_bin; i++) {
        power += magnitude_spectrum[i] * magnitude_spectrum[i];
    }
    return power;
}

/* === ACPR (Adjacent Channel Power Ratio) === */

/**
 * ACPR measurement for verifying spectral emission compliance.
 *
 * ACPR_upper = 10*log10(P_adjacent_upper / P_channel)
 * ACPR_lower = 10*log10(P_adjacent_lower / P_channel)
 *
 * Typical requirements:
 *   WCDMA: ACPR < -45 dBc
 *   LTE: ACPR < -45 dBc
 *   5G NR: ACPR < -45 dBc (FR1)
 *
 * Complexity: O(n_bins)
 */
double ate_rf_acpr(const double *magnitude_spectrum,
                    size_t ch_start, size_t ch_end,
                    size_t adj_start, size_t adj_end)
{
    if (!magnitude_spectrum) return 0.0;

    double p_channel = 0.0;
    for (size_t i = ch_start; i <= ch_end; i++)
        p_channel += magnitude_spectrum[i] * magnitude_spectrum[i];

    double p_adjacent = 0.0;
    for (size_t i = adj_start; i <= adj_end; i++)
        p_adjacent += magnitude_spectrum[i] * magnitude_spectrum[i];

    if (p_channel < 1e-30) return -INFINITY;
    return 10.0 * log10(p_adjacent / p_channel);
}
