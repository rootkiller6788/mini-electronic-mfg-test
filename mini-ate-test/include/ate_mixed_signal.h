/**
 * ate_mixed_signal.h — Mixed-Signal and RF Testing
 *
 * Tests for ADC, DAC, PLL, and RF devices in ATE context.
 *
 * Knowledge Coverage:
 *   L1 Definitions: ENOB, SINAD, SNR, SFDR, THD, INL, DNL,
 *                   gain error, offset error, IMD, IP3, noise figure,
 *                   phase noise, S-parameters, constellation EVM
 *   L2 Core Concepts: coherent sampling, windowing, histogram
 *                   testing, sine-wave curve fitting, FFT-based
 *                   spectral analysis, RF power calibration
 *   L3 Math Structures: DFT/FFT spectral analysis,
 *                   IEEE 1241 sine-fit (3-parameter and 4-parameter),
 *                   statistical error bounds for histogram tests
 *   L4 Fundamental Laws: IEEE Std 1241-2010 (ADC testing),
 *                   Nyquist sampling theorem in test context
 *   L5 Algorithms: histogram test for ADC, sine-wave curve fit,
 *                   two-tone IMD test, noise figure Y-factor method,
 *                   phase noise measurement, constellation analysis
 *   L6 Canonical Problems: ADC full characterization (INL/DNL/ENOB),
 *                   PLL lock time/jitter, RF receiver EVM
 *
 * References:
 *   - IEEE Std 1241-2010, "Terminology and Test Methods for
 *     Analog-to-Digital Converters"
 *   - Burns & Roberts, Chapters 6-10 (Analog and Mixed-Signal)
 *   - Agilent/Keysight Application Note 150-10, "Testing ADCs"
 *   - Kester (Analog Devices), "Data Conversion Handbook", 2005
 */

#ifndef ATE_MIXED_SIGNAL_H
#define ATE_MIXED_SIGNAL_H

#include "ate_core.h"

/* === ADC Test Structures === */

/**
 * ADC histogram test bins.
 */
typedef struct {
    double *bin_counts;      /* Hits per code */
    size_t  num_bins;        /* Number of codes (2^N_bits) */
    size_t  total_hits;      /* Total samples in histogram */
    double  min_code;        /* Minimum code observed */
    double  max_code;        /* Maximum code observed */
    double  code_width_lsb;  /* Nominal LSB size */
} AteAdcHistogram;

/**
 * ADC performance summary (per IEEE 1241).
 */
typedef struct {
    double enob;             /* Effective number of bits */
    double sinad_db;         /* Signal-to-noise-and-distortion ratio */
    double snr_db;           /* Signal-to-noise ratio (w/o harmonics) */
    double sfdr_db;          /* Spurious-free dynamic range */
    double thd_db;           /* Total harmonic distortion */
    double inl_lsb;          /* Maximum integral nonlinearity (LSB) */
    double dnl_lsb;          /* Maximum differential nonlinearity (LSB) */
    double gain_error_pct;   /* Gain error (%) */
    double offset_error_lsb; /* Offset error (LSB) */
    double input_range_v;    /* Full-scale input range (Vpp) */
} AteAdcResult;

/**
 * DAC performance summary.
 */
typedef struct {
    double enob;
    double sinad_db;
    double sfdr_db;
    double inl_lsb;
    double dnl_lsb;
    double gain_error_pct;
    double offset_error_mv;
    double output_range_v;
    double settling_time_ns;
} AteDacResult;

/**
 * PLL test results.
 */
typedef struct {
    double lock_frequency_hz;    /* Locked frequency */
    double lock_time_us;         /* Time to achieve lock */
    double period_jitter_rms_ps; /* RMS period jitter */
    double phase_noise_at_1k;    /* Phase noise @ 1 kHz offset (dBc/Hz) */
    double phase_noise_at_10k;   /* Phase noise @ 10 kHz offset */
    double phase_noise_at_100k;  /* Phase noise @ 100 kHz offset */
    double phase_noise_at_1m;    /* Phase noise @ 1 MHz offset */
    double spur_level_db;        /* Reference spur level (dBc) */
    double vco_gain_mhz_v;       /* VCO gain Kvco (MHz/V) */
} AtePllResult;

/**
 * RF receiver test results.
 */
typedef struct {
    double noise_figure_db;   /* Noise figure */
    double gain_db;           /* Gain */
    double ip3_input_dbm;     /* Input third-order intercept */
    double ip2_input_dbm;     /* Input second-order intercept */
    double p1db_input_dbm;    /* Input 1dB compression point */
    double evm_pct;           /* Error vector magnitude (%) */
    double iq_imbalance_db;   /* IQ amplitude imbalance */
    double iq_phase_err_deg;  /* IQ phase error */
    double lo_leakage_dbm;    /* LO leakage */
} AteRfReceiverResult;

/* === ADC Test Functions === */

/**
 * Compute ideal sine-wave code transition levels.
 * For an N-bit ADC with full-scale range VFS:
 *   T[k] = VFS_min + (k + 0.5) * (VFS / 2^N) for offset binary
 *
 * @param transition_levels Output array of 2^N - 1 transition levels
 * @param n_bits           ADC resolution
 * @param vref_min         Minimum reference voltage
 * @param vref_max         Maximum reference voltage
 */
void ate_adc_ideal_transitions(double *transition_levels,
                                uint32_t n_bits,
                                double vref_min, double vref_max);

/**
 * Build ADC code histogram from captured samples.
 *
 * @param samples      Array of ADC output codes
 * @param n_samples    Number of samples
 * @param n_bits       ADC resolution
 * @param hist         Output: populated histogram
 */
void ate_adc_histogram(const uint32_t *samples, size_t n_samples,
                        uint32_t n_bits, AteAdcHistogram *hist);

/**
 * Compute DNL from code histogram.
 * DNL[k] = (count[k] - count_ideal) / count_ideal
 * where count_ideal = total_hits / num_codes (for full-scale sine).
 * For sine histogram, code density is not uniform but has U-shape.
 * Uses the sine-wave probability density correction per IEEE 1241.
 *
 * @param hist    Populated histogram
 * @param dnl     Output: DNL array [0..num_bins-1] in LSB
 * @param max_dnl Output: maximum absolute DNL
 */
void ate_adc_dnl_from_histogram(const AteAdcHistogram *hist,
                                 double *dnl, double *max_dnl);

/**
 * Compute INL from DNL (cumulative sum).
 * INL[k] = sum_{i=0}^{k-1} DNL[i]
 * INL[0] = 0 by definition.
 *
 * @param dnl     DNL array
 * @param n_codes Number of codes
 * @param inl     Output: INL array
 * @param max_inl Output: maximum absolute INL
 */
void ate_adc_inl_from_dnl(const double *dnl, size_t n_codes,
                           double *inl, double *max_inl);

/**
 * Compute SNR from sine-wave test data (FFT method).
 * SNR = 10*log10( P_signal / (P_total - P_signal - P_harmonics) )
 *
 * @param fft_magnitude   Magnitude spectrum (linear, not dB)
 * @param n_fft           FFT length
 * @param signal_bin      FFT bin containing fundamental
 * @param harmonic_bins   Array of harmonic bin indices
 * @param n_harmonics     Number of harmonics to exclude
 * @return                SNR in dB
 */
double ate_adc_snr_from_fft(const double *fft_magnitude, size_t n_fft,
                             size_t signal_bin,
                             const size_t *harmonic_bins,
                             size_t n_harmonics);

/**
 * Compute SINAD (Signal-to-Noise-and-Distortion).
 * SINAD = 10*log10( P_signal / (P_total - P_signal) )
 * All non-signal bins are considered noise+distortion.
 *
 * @param fft_magnitude   Magnitude spectrum
 * @param n_fft           FFT length
 * @param signal_bin      FFT bin containing fundamental
 * @return                SINAD in dB
 */
double ate_adc_sinad_from_fft(const double *fft_magnitude, size_t n_fft,
                               size_t signal_bin);

/**
 * Convert SINAD to ENOB.
 * ENOB = (SINAD_dB - 1.76) / 6.02
 * This is the IEEE 1241 standard conversion.
 *
 * @param sinad_db  SINAD in dB
 * @return          ENOB (effective number of bits)
 */
double ate_adc_enob_from_sinad(double sinad_db);

/**
 * Compute SFDR (Spurious-Free Dynamic Range).
 * SFDR = 10*log10( P_signal / P_max_spur )
 *
 * @param fft_magnitude   Magnitude spectrum
 * @param n_fft           FFT length
 * @param signal_bin      Signal bin
 * @return                SFDR in dB
 */
double ate_adc_sfdr_from_fft(const double *fft_magnitude, size_t n_fft,
                              size_t signal_bin);

/**
 * Compute THD (Total Harmonic Distortion).
 * THD = 10*log10( sum(P_harmonics) / P_signal )
 *
 * @param fft_magnitude   Magnitude spectrum
 * @param harmonic_bins   Bin indices of harmonics
 * @param n_harmonics     Number of harmonics
 * @param signal_bin      Signal bin
 * @return                THD in dB (negative for good performance)
 */
double ate_adc_thd_from_fft(const double *fft_magnitude,
                             const size_t *harmonic_bins,
                             size_t n_harmonics, size_t signal_bin);

/**
 * 3-parameter sine-wave curve fit (IEEE 1241, fixed frequency).
 * Fits: y[n] = A*cos(2*pi*f0*n*Ts) + B*sin(2*pi*f0*n*Ts) + C
 * to a sampled sine wave with known frequency f0.
 * Returns A, B, C (amplitude cosine, amplitude sine, DC offset).
 * Magnitude = sqrt(A² + B²), Phase = atan2(B, A).
 *
 * @param samples    Sampled data
 * @param n          Number of samples
 * @param f0_hz      Known sine frequency
 * @param sample_rate_hz Sampling rate
 * @param a          Output: cosine amplitude
 * @param b          Output: sine amplitude
 * @param c          Output: DC offset
 */
void ate_adc_sine_fit_3param(const double *samples, size_t n,
                              double f0_hz, double sample_rate_hz,
                              double *a, double *b, double *c);

/**
 * Compute EVM (Error Vector Magnitude) for QPSK/QAM.
 * EVM = sqrt( |V_measured - V_ideal|^2 ) / |V_ideal_max| * 100%
 *
 * @param measured_i  Array of measured I components
 * @param measured_q  Array of measured Q components
 * @param ideal_i     Array of ideal I components
 * @param ideal_q     Array of ideal Q components
 * @param n_symbols   Number of symbols
 * @param max_mag     Maximum ideal constellation magnitude
 * @return            EVM in percent
 */
double ate_rf_evm_percent(const double *measured_i,
                           const double *measured_q,
                           const double *ideal_i,
                           const double *ideal_q,
                           size_t n_symbols,
                           double max_mag);

/**
 * Noise figure from Y-factor method.
 * NF = ENR_dB - 10*log10(Y - 1)
 * where: ENR = excess noise ratio of noise source
 *        Y = P_hot / P_cold (ratio of power with noise source on/off)
 *
 * @param p_hot_watts    Power measured with noise source ON (W)
 * @param p_cold_watts   Power measured with noise source OFF (W)
 * @param enr_db         ENR of noise source (dB)
 * @return               Noise figure in dB
 */
double ate_rf_noise_figure_yfactor(double p_hot_watts,
                                    double p_cold_watts,
                                    double enr_db);

/**
 * Input IP3 from two-tone test.
 * Measured at power level P_in (per tone), with fundamental P_fund
 * and IM3 product P_im3 (all in dBm):
 *   IIP3 = P_in + (P_fund - P_im3) / 2
 *
 * @param p_in_dbm     Input power per tone (dBm)
 * @param p_fund_dbm   Fundamental output power (dBm)
 * @param p_im3_dbm    IM3 product power (dBm)
 * @return             Input IP3 in dBm
 */
double ate_rf_iip3_two_tone(double p_in_dbm, double p_fund_dbm,
                             double p_im3_dbm);

/**
 * PLL phase noise from spectrum analyzer data.
 * L(f_m) = P_ssb(f_m) / P_carrier [dBc/Hz]
 * Single-sideband phase noise at offset f_m.
 *
 * @param carrier_power_db  Carrier power (dB)
 * @param offset_power_db   Power at offset frequency (dB)
 * @param resolution_bw_hz  Resolution bandwidth (Hz)
 * @return                  Phase noise (dBc/Hz)
 */
double ate_rf_phase_noise(double carrier_power_db,
                           double offset_power_db,
                           double resolution_bw_hz);

/**
 * IQ imbalance computation.
 * Gain imbalance: G_imbalance = 20*log10(gain_I / gain_Q)
 * Phase imbalance: Phi_error = angle(I) - angle(Q) - 90°
 *
 * @param i_waveform   I channel samples
 * @param q_waveform   Q channel samples
 * @param n            Number of samples
 * @param gain_imbal_db Output: gain imbalance in dB
 * @param phase_err_deg Output: phase error in degrees
 */
void ate_rf_iq_imbalance(const double *i_waveform,
                          const double *q_waveform,
                          size_t n,
                          double *gain_imbal_db,
                          double *phase_err_deg);

/**
 * PLL lock detection via frequency error.
 *
 * @param measured_freq_hz  Measured output frequency
 * @param target_freq_hz    Target programmed frequency
 * @param tolerance_ppm     Lock tolerance in ppm
 * @return                  true if |error| < tolerance
 */
bool ate_pll_is_locked(double measured_freq_hz, double target_freq_hz,
                        double tolerance_ppm);

/**
 * Detect settling index in a time series.
 * Returns first index where signal stays within band for hold_count samples.
 *
 * @param time_series    Array of measurements
 * @param n              Number of samples
 * @param target_value   Target settled value
 * @param band_tolerance ±tolerance band
 * @param hold_count     Required consecutive in-band samples
 * @return               Settling index, or -1 if never settled
 */
int ate_detect_settling_index(const double *time_series, size_t n,
                               double target_value, double band_tolerance,
                               size_t hold_count);

/**
 * Two-tone IMD3 in dBc.
 * IMD3 = P_IM3(dBm) - P_fund(dBm)
 */
double ate_rf_imd3_dbc(double p_fund_dbm, double p_im3_dbm);

/**
 * Channel power integration from spectrum.
 */
double ate_rf_channel_power(const double *magnitude_spectrum,
                             size_t start_bin, size_t end_bin,
                             double bin_bandwidth_hz);

/**
 * Adjacent Channel Power Ratio (ACPR).
 */
double ate_rf_acpr(const double *magnitude_spectrum,
                    size_t ch_start, size_t ch_end,
                    size_t adj_start, size_t adj_end);

#endif /* ATE_MIXED_SIGNAL_H */
