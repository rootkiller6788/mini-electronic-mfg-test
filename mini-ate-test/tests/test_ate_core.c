/**
 * test_ate_core.c — Tests for ATE Core functions
 */
#include "ate_core.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void test_guard_band(void) {
    AteTestLimits limits;
    ate_compute_guard_band(0.0, 5.0, 0.05, 2.0, &limits);
    assert(limits.lower_test_limit > 0.0);
    assert(limits.upper_test_limit < 5.0);
    assert(limits.guard_band_low > 0.0);
    assert(limits.guard_band_high > 0.0);
    printf("  PASS: guard_band\n");
}

static void test_classify_result(void) {
    AteTestLimits limits;
    ate_compute_guard_band(0.0, 5.0, 0.1, 2.0, &limits);
    assert(ate_classify_result(2.5, &limits) == ATE_RESULT_PASS);
    assert(ate_classify_result(-0.1, &limits) == ATE_RESULT_FAIL);
    assert(ate_classify_result(5.1, &limits) == ATE_RESULT_FAIL);
    assert(ate_classify_result(0.05, &limits) == ATE_RESULT_MARGINAL);
    printf("  PASS: classify_result\n");
}

static void test_resolve_final_bin(void) {
    AteResult results[] = {ATE_RESULT_PASS, ATE_RESULT_PASS};
    const char *names[]  = {"cont_test", "param_test"};
    assert(ate_resolve_final_bin(results, names, 2) == ATE_BIN_GOOD);

    AteResult fail_results[] = {ATE_RESULT_FAIL, ATE_RESULT_PASS};
    const char *fail_names[]  = {"short_test", "param_test"};
    assert(ate_resolve_final_bin(fail_results, fail_names, 2) == ATE_BIN_SHORT);

    printf("  PASS: resolve_final_bin\n");
}

static void test_compute_yield(void) {
    uint32_t bins[] = {900, 50, 50}; /* good, open, short */
    double y = ate_compute_yield(bins, 3);
    assert(fabs(y - 0.90) < 0.01);
    printf("  PASS: compute_yield\n");
}

static void test_compute_ppm(void) {
    double ppm = ate_compute_ppm(500, 1000000);
    assert(fabs(ppm - 500.0) < 0.1);
    printf("  PASS: compute_ppm\n");
}

static void test_estimate_test_time(void) {
    double steps[] = {0.001, 0.002, 0.003};
    double t = ate_estimate_test_time(steps, 3, 0.5);
    assert(fabs(t - 0.506) < 0.001);
    printf("  PASS: estimate_test_time\n");
}

static void test_multisite_throughput(void) {
    double tp = ate_multisite_throughput(4, 0.1);
    assert(fabs(tp - 3.6) < 0.01);
    printf("  PASS: multisite_throughput\n");
}

static void test_temp_correct(void) {
    double v = ate_temp_correct(1.25, 85.0, 25.0, 50.0, 0.0);
    double expected = 1.25 * (1.0 + 50e-6 * 60.0);
    assert(fabs(v - expected) / expected < 1e-9);
    printf("  PASS: temp_correct\n");
}

static void test_sample_size(void) {
    size_t n = ate_sample_size_for_limits(0.1, 0.02, 0.95);
    assert(n >= 90 && n <= 100); /* ~97 for Z=1.96 */
    printf("  PASS: sample_size (n=%zu)\n", n);
}

static void test_pat_limits(void) {
    double values[] = {1.0, 1.02, 0.98, 1.01, 0.99, 1.0, 1.01, 0.98, 1.02, 1.0};
    double lower, upper;
    ate_pat_limits(values, 10, 6.0, &lower, &upper);
    assert(lower < 1.0);
    assert(upper > 1.0);
    printf("  PASS: pat_limits (lower=%.4f, upper=%.4f)\n", lower, upper);
}

static void test_escape_probability(void) {
    double p2 = ate_escape_probability(2.0);
    double p3 = ate_escape_probability(3.0);
    double p6 = ate_escape_probability(6.0);
    assert(p2 < 0.05);
    assert(p3 < 0.01);
    assert(p6 < 0.001);
    printf("  PASS: escape_probability (k=2:%.6f, k=3:%.6f, k=6:%.9f)\n", p2, p3, p6);
}

static void test_dynamic_pat(void) {
    double mean = 0.0, var = 0.0;
    size_t count = 0;
    double lower, upper;
    double samples[] = {1.0, 1.02, 0.99, 1.01, 0.98};
    for (int i = 0; i < 5; i++) {
        ate_dynamic_pat_update(samples[i], 6.0, &mean, &var, &count, &lower, &upper);
    }
    assert(count == 5);
    assert(lower < mean && upper > mean);
    printf("  PASS: dynamic_pat\n");
}

static void test_process_cpk(void) {
    double values[] = {1.0, 1.01, 0.99, 1.02, 0.98, 1.0, 1.0, 0.99};
    double cpk = ate_process_cpk(values, 8, 0.95, 1.05);
    assert(cpk > 1.0);
    printf("  PASS: process_cpk (cpk=%.3f)\n", cpk);
}

static void test_gauge_rr(void) {
    double measurements[] = {5.001, 5.002, 4.999, 5.000, 5.001, 4.998, 5.000, 5.001, 4.999, 5.000};
    double grr = ate_gauge_rr_percent(measurements, 10, 4.9, 5.1);
    assert(grr < 30.0); /* should be acceptable */
    printf("  PASS: gauge_rr (%%GRR=%.2f%%)\n", grr);
}

int main(void) {
    printf("=== test_ate_core ===\n");
    test_guard_band();
    test_classify_result();
    test_resolve_final_bin();
    test_compute_yield();
    test_compute_ppm();
    test_estimate_test_time();
    test_multisite_throughput();
    test_temp_correct();
    test_sample_size();
    test_pat_limits();
    test_escape_probability();
    test_dynamic_pat();
    test_process_cpk();
    test_gauge_rr();
    printf("=== All tests passed ===\n");
    return 0;
}
