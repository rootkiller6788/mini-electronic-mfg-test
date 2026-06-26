/**
 * test_ate_digital.c — Tests for Digital Pattern Testing
 */
#include "ate_digital.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void test_edge_lead_time(void) {
    double t = ate_digital_edge_lead_time(3.3, 1.0);
    assert(fabs(t - 3.3) < 0.01);
    printf("  PASS: edge_lead_time\n");
}

static void test_timing_closure(void) {
    /* First: a failing timing set (violation) */
    AteTimingSet ts_fail = {100.0, 10.0, 90.0, 90.0, 5.0, ATE_FMT_NRZ};
    double sm, hm;
    bool ok = ate_digital_timing_closure(&ts_fail, 5.0, &sm, &hm);
    assert(!ok); /* setup_margin = 100-90-5-10 = -5 → violation */

    /* Good timing set with sufficient margins */
    AteTimingSet ts_good = {100.0, 5.0, 0.0, 50.0, 5.0, ATE_FMT_NRZ};
    ok = ate_digital_timing_closure(&ts_good, 5.0, &sm, &hm);
    assert(ok);
    assert(sm >= 0.0);
    assert(hm >= 0.0);
    printf("  PASS: timing_closure (fail detected, good passes)\n");
}

static void test_walking_ones(void) {
    AteDigitalPattern pat = {0};
    bool ok = ate_digital_generate_walking_ones(&pat, 4);
    assert(ok);
    assert(pat.num_vectors == 8);
    assert(pat.pin_count == 4);
    free(pat.vectors);
    printf("  PASS: walking_ones\n");
}

static void test_walking_zeros(void) {
    AteDigitalPattern pat = {0};
    bool ok = ate_digital_generate_walking_zeros(&pat, 4);
    assert(ok);
    assert(pat.num_vectors == 8);
    assert(pat.pin_count == 4);
    free(pat.vectors);
    printf("  PASS: walking_zeros\n");
}

static void test_count_pattern(void) {
    AteDigitalPattern pat = {0};
    bool ok = ate_digital_generate_count_pattern(&pat, 4, 8);
    assert(ok);
    assert(pat.num_vectors == 8);
    assert(pat.pin_count == 4);
    free(pat.vectors);
    printf("  PASS: count_pattern\n");
}

static void test_digital_execute(void) {
    AteDigitalPattern pat = {0};
    ate_digital_generate_walking_ones(&pat, 4);
    AteDigitalResult result;
    bool ok = ate_digital_execute(&pat, &result);
    assert(ok);
    assert(result.pattern_passed);
    free(pat.vectors);
    printf("  PASS: digital_execute\n");
}

static void test_cycle_time(void) {
    double t = ate_digital_cycle_time_from_rate(100.0);
    assert(fabs(t - 10.0) < 0.01);
    printf("  PASS: cycle_time_from_rate\n");
}

static void test_schmoo(void) {
    double vdds[] = {2.5, 2.8, 3.0, 3.3};
    double cycles[] = {5.0, 10.0, 15.0, 20.0};
    AteResult grid[16];
    int passes = ate_digital_schmoo_search(vdds, cycles, 4, 4, grid);
    assert(passes > 0);
    printf("  PASS: schmoo_search (%d passing combinations)\n", passes);
}

static void test_min_pulse_width(void) {
    double w = ate_digital_min_pulse_width(500e6);
    assert(w > 0.5 && w < 1.0);
    printf("  PASS: min_pulse_width (%.3fns)\n", w);
}

static void test_eye_opening(void) {
    double eye = ate_digital_eye_opening(1000.0, 10.0, 1e-12);
    assert(eye < 1000.0 && eye > 800.0);
    printf("  PASS: eye_opening (%.1fps)\n", eye);
}

static void test_q_factor(void) {
    double q = ate_digital_q_factor(1e-12);
    assert(q > 6.5 && q < 7.5);
    printf("  PASS: q_factor (%.4f)\n", q);
}

static void test_deskew(void) {
    double edge = ate_digital_deskew_edge(100.0, 5.0, 5.7);
    assert(fabs(edge - 71.5) < 0.1);
    printf("  PASS: deskew_edge\n");
}

static void test_period_jitter(void) {
    double periods[] = {10.0, 10.1, 9.9, 10.0, 10.2, 9.8, 10.0, 10.1};
    double rms, pkpk;
    ate_digital_period_jitter(periods, 8, &rms, &pkpk);
    assert(rms > 0.0);
    assert(pkpk > 0.0);
    printf("  PASS: period_jitter (RMS=%.3fns, PkPk=%.3fns)\n", rms, pkpk);
}

int main(void) {
    printf("=== test_ate_digital ===\n");
    test_edge_lead_time();
    test_timing_closure();
    test_walking_ones();
    test_walking_zeros();
    test_count_pattern();
    test_digital_execute();
    test_cycle_time();
    test_schmoo();
    test_min_pulse_width();
    test_eye_opening();
    test_q_factor();
    test_deskew();
    test_period_jitter();
    printf("=== All tests passed ===\n");
    return 0;
}
