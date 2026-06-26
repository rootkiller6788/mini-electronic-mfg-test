/**
 * ex_mixed_signal_test.c — Mixed-Signal ADC and RF Test Example
 *
 * Demonstrates ADC full characterization (histogram, DNL, INL,
 * SNR, SINAD, ENOB, SFDR, THD) and RF receiver testing
 * (EVM, noise figure, IIP3, phase noise, IQ imbalance).
 *
 * This models testing of a 5G NR transceiver (e.g., for a
 * smartphone SoC from Qualcomm, or base station radio from
 * Ericsson/Nokia), covering FR1 (sub-6 GHz) and FR2 (mmWave).
 *
 * Application (L7): 5G NR transceiver production test at
 * assembly & test houses in the smartphone supply chain.
 * Key metrics per 3GPP TS 38.101/38.104.
 */
#include "ate_mixed_signal.h"
#include "ate_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int main(void) {
    printf("============================================\n");
    printf("  Mixed-Signal ADC & RF Test Example\n");
    printf("  5G NR FR1 Transceiver (n78: 3.5 GHz)\n");
    printf("============================================\n\n");

    /* === Part 1: ADC Characterization === */
    printf("--- Part 1: 12-bit ADC Characterization ---\n\n");

    uint32_t n_bits = 12;
    uint32_t n_codes = 1 << n_bits;

    /* Ideal transition levels */
    double *transitions = (double *)malloc((n_codes - 1) * sizeof(double));
    ate_adc_ideal_transitions(transitions, n_bits, 0.0, 3.3);
    printf("ADC: %u-bit, Vref: 0.0-3.3V\n", n_bits);
    printf("LSB: %.4f mV\n", 3.3 / n_codes * 1000.0);
    printf("First transition: %.4f V, Last: %.4f V\n",
           transitions[0], transitions[n_codes - 2]);

    /* Simulated ADC samples (4096 samples, coherent sine wave) */
    size_t n_samples = 4096;
    uint32_t *samples = (uint32_t *)malloc(n_samples * sizeof(uint32_t));

    /* Generate a simulated full-scale sine wave: 
       code[n] = 2048 + 2047 * sin(2*pi*n * 17/4096)  
       (17 cycles in 4096 samples = coherent sampling) */
    for (size_t i = 0; i < n_samples; i++) {
        double phase = 2.0 * M_PI * (double)i * 17.0 / 4096.0;
        double sine_val = 2048.0 + 2047.0 * sin(phase);
        /* Add 0.5 LSB Gaussian noise for quantization effect */
        sine_val += 0.5 * sin((double)(i * 397));
        uint32_t code = (uint32_t)fmax(0, fmin(4095, (int)sine_val));
        samples[i] = code;
    }

    printf("Generated %zu coherent samples (17 cycles)\n\n", n_samples);

    /* Build histogram */
    AteAdcHistogram hist = {0};
    ate_adc_histogram(samples, n_samples, n_bits, &hist);
    printf("Histogram: %zu codes, %zu hits\n",
           hist.num_bins, hist.total_hits);

    /* Compute DNL */
    double *dnl = (double *)malloc(n_codes * sizeof(double));
    double max_dnl;
    ate_adc_dnl_from_histogram(&hist, dnl, &max_dnl);
    printf("Max |DNL|: %.4f LSB\n", max_dnl);

    /* Compute INL */
    double *inl = (double *)malloc(n_codes * sizeof(double));
    double max_inl;
    ate_adc_inl_from_dnl(dnl, n_codes, inl, &max_inl);
    printf("Max |INL|: %.4f LSB\n", max_inl);

    /* FFT analysis (simulated spectrum for demonstration) */
    /* Simulate a single-tone FFT result with harmonics */
    printf("\nFFT Analysis (simulated):\n");
    double fft_mag[2048] = {0};
    /* Signal at bin 17 */
    fft_mag[17] = 1000.0;
    /* Harmonics */
    fft_mag[34] = 1.0;    /* H2 */
    fft_mag[51] = 0.5;    /* H3 */
    fft_mag[68] = 0.3;    /* H4 */
    fft_mag[85] = 0.2;    /* H5 */
    /* Noise floor */
    for (size_t i = 0; i < 2048; i++) {
        if (i != 17 && i != 34 && i != 51 && i != 68 && i != 85) {
            fft_mag[i] = 0.005 + 0.001 * sin((double)(i * 271));
        }
    }

    size_t harm_bins[] = {34, 51, 68, 85};
    double snr   = ate_adc_snr_from_fft(fft_mag, 2048, 17, harm_bins, 4);
    double sinad = ate_adc_sinad_from_fft(fft_mag, 2048, 17);
    double sfdr  = ate_adc_sfdr_from_fft(fft_mag, 2048, 17);
    double thd   = ate_adc_thd_from_fft(fft_mag, harm_bins, 4, 17);
    double enob  = ate_adc_enob_from_sinad(sinad);

    printf("  SNR:   %.2f dB\n", snr);
    printf("  SINAD: %.2f dB\n", sinad);
    printf("  SFDR:  %.2f dB\n", sfdr);
    printf("  THD:   %.2f dB\n", thd);
    printf("  ENOB:  %.2f bits\n", enob);

    /* Check 12-bit ADC specification */
    if (enob >= 10.5) {
        printf("  STATUS: PASS (ENOB ≥ 10.5 for 5G NR mid-band)\n");
    } else {
        printf("  STATUS: FAIL (ENOB < 10.5)\n");
    }

    /* 3-parameter sine fit */
    double fit_data[100];
    for (int i = 0; i < 100; i++) {
        fit_data[i] = 1.0 * cos(2*M_PI*1e6*i/100e6) +
                      0.5 * sin(2*M_PI*1e6*i/100e6) + 1.65;
    }
    double a, b, c;
    ate_adc_sine_fit_3param(fit_data, 100, 1e6, 100e6, &a, &b, &c);
    double magnitude = sqrt(a*a + b*b);
    printf("\n3-param sine fit: A=%.4f, B=%.4f, C=%.4f\n", a, b, c);
    printf("  Magnitude: %.4f V (expected ~1.118 V)\n", magnitude);

    /* === Part 2: RF Receiver Testing === */
    printf("\n--- Part 2: 5G NR RF Receiver Test ---\n\n");

    /* EVM test for 64QAM */
    printf("EVM Test (64QAM, 5G NR):\n");
    double i_meas[] = {1.0, 3.0, -1.0, -3.0, 1.1, 3.1, -0.9, -3.1};
    double q_meas[] = {1.0, 1.0, -1.0, -1.0, 1.1, 1.1, -0.9, -0.9};
    double i_ideal[]= {1.0, 3.0, -1.0, -3.0, 1.0, 3.0, -1.0, -3.0};
    double q_ideal[]= {1.0, 1.0, -1.0, -1.0, 1.0, 1.0, -1.0, -1.0};
    double evm = ate_rf_evm_percent(i_meas, q_meas, i_ideal, q_ideal, 8, 4.2426);
    printf("  EVM: %.2f%%\n", evm);
    if (evm < 8.0) {
        printf("  STATUS: PASS (EVM < 8%% for 64QAM per 3GPP TS 38.104)\n");
    } else {
        printf("  STATUS: FAIL\n");
    }

    /* Noise Figure (Y-factor) */
    printf("\nNoise Figure (Y-factor method):\n");
    double p_hot = 1.5e-12;   /* -88.2 dBm */
    double p_cold = 1.0e-13;  /* -100 dBm */
    double enr = 15.0;        /* 15 dB ENR noise source */
    double nf = ate_rf_noise_figure_yfactor(p_hot, p_cold, enr);
    printf("  P_hot: %.1e W, P_cold: %.1e W\n", p_hot, p_cold);
    printf("  ENR: %.1f dB, Y = %.1f\n", enr, p_hot/p_cold);
    printf("  NF: %.2f dB\n", nf);
    if (nf < 5.0) {
        printf("  STATUS: PASS (NF < 5 dB for 5G NR FR1 receiver)\n");
    }

    /* IIP3 */
    printf("\nTwo-tone IIP3:\n");
    double iip3 = ate_rf_iip3_two_tone(-20.0, -5.0, -50.0);
    printf("  P_in = -20 dBm/tone, P_fund = -5 dBm, P_IM3 = -50 dBm\n");
    printf("  IIP3: %.1f dBm\n", iip3);

    /* Phase Noise */
    printf("\nPhase Noise (at 1 MHz offset):\n");
    double pn = ate_rf_phase_noise(0.0, -90.0, 100000.0);
    printf("  Carrier: 0 dBm, Offset power: -90 dBm @ RBW=100kHz\n");
    printf("  Phase noise: %.1f dBc/Hz @ 1 MHz\n", pn);

    /* IQ Imbalance */
    printf("\nIQ Imbalance:\n");
    double i_q[] = {1,0,-1,0,1,0,-1,0,1,0,-1,0,1,0,-1,0};
    double q_q[] = {0,1,0,-1,0,1,0,-1,0,1,0,-1,0,1,0,-1};
    double g_imb, p_err;
    ate_rf_iq_imbalance(i_q, q_q, 16, &g_imb, &p_err);
    printf("  Gain imbalance: %.2f dB\n", g_imb);
    printf("  Phase error: %.2f°\n", p_err);
    if (fabs(g_imb) < 0.5 && fabs(p_err) < 2.0) {
        printf("  STATUS: PASS (IQ imbalance within 5G NR spec)\n");
    }

    /* Cleanup */
    free(transitions);
    free(samples);
    free(dnl);
    free(inl);
    free(hist.bin_counts);

    printf("\n============================================\n");
    printf("  Mixed-Signal Test Complete\n");
    printf("============================================\n");
    return 0;
}
