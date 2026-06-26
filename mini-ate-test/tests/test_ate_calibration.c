/**
 * test_ate_calibration.c — Tests for ATE Calibration
 */
#include "ate_calibration.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void test_two_point(void) {
    AteCalLinear cal;
    bool ok = ate_cal_two_point(0.0, 0.002, 5.0, 4.998, &cal);
    assert(ok);
    double corr = ate_cal_apply_linear(4.998, &cal);
    assert(fabs(corr - 5.0) < 0.001);
    printf("  PASS: two_point_cal\n");
}

static void test_polynomial(void) {
    double ref[] = {0.0, 1.0, 2.0, 3.0, 4.0, 5.0};
    double raw[] = {0.001, 1.002, 2.003, 3.001, 3.998, 4.997};
    AteCalPolynomial cal;
    bool ok = ate_cal_polynomial(ref, raw, 6, 2, &cal);
    assert(ok);
    double corr = ate_cal_apply_polynomial(2.003, &cal);
    assert(fabs(corr - 2.0) < 0.01);
    printf("  PASS: polynomial_cal (R²=%.4f)\n", cal.r_squared);
}

static void test_golden_unit(void) {
    double golden[] = {1.024, 2.048, 3.072};
    double ate[]    = {1.023, 2.050, 3.070};
    double corr[3];
    ate_cal_golden_unit(golden, ate, 3, corr);
    assert(fabs(corr[0] - 0.001) < 0.0001);
    assert(fabs(corr[1] + 0.002) < 0.0001);
    printf("  PASS: golden_unit\n");
}

static void test_uncertainty_chain(void) {
    double steps[] = {2e-6, 5e-6, 10e-6};
    double u = ate_cal_uncertainty_chain(steps, 3, 1e-6);
    assert(u > 10e-6 && u < 12e-6);
    printf("  PASS: uncertainty_chain (u=%.8f)\n", u);
}

static void test_expanded_uncertainty(void) {
    double ua[] = {0.001, 0.002};
    double ub[] = {0.005, 0.003};
    double U = ate_cal_expanded_uncertainty(ua, 2, ub, 2, 2.0);
    assert(U > 0.01);
    printf("  PASS: expanded_uncertainty (U=%.6f)\n", U);
}

static void test_interleaved_adc(void) {
    double samples[] = {1.0, 1.1, 1.0, 1.1, /* chan 0 */
                         0.9, 0.8, 0.9, 0.8}; /* chan 1 */
    double offsets[2], gains[2];
    ate_cal_interleaved_adc(samples, 2, 4, offsets, gains);
    assert(gains[0] > 0.0 && gains[1] > 0.0);
    printf("  PASS: interleaved_adc (off[0]=%.3f, off[1]=%.3f)\n", offsets[0], offsets[1]);
}

static void test_kalman_drift(void) {
    double state[2] = {0.0, 1.0};
    ate_cal_kalman_drift(1.0, 1.0, 0.1, 0.1, 0.2, state);
    assert(state[0] > 0.5 && state[0] < 1.0);
    assert(state[1] < 1.0);
    printf("  PASS: kalman_drift (x=%.4f, P=%.4f)\n", state[0], state[1]);
}

static void test_self_check(void) {
    double corr;
    bool ok = ate_cal_self_check(1.024, 1.025, 0.002, &corr);
    assert(ok);
    assert(corr < 0.0);
    printf("  PASS: self_check\n");
}

static void test_full_scale_error(void) {
    double fse = ate_cal_full_scale_error(10.1, 10.0);
    assert(fabs(fse - 1.0) < 0.1);
    printf("  PASS: full_scale_error\n");
}

static void test_cal_interval(void) {
    double days = ate_cal_interval_days(0.001, 0.0001, 0.01);
    assert(days > 40.0 && days < 50.0);
    printf("  PASS: cal_interval (%.1f days)\n", days);
}

int main(void) {
    printf("=== test_ate_calibration ===\n");
    test_two_point();
    test_polynomial();
    test_golden_unit();
    test_uncertainty_chain();
    test_expanded_uncertainty();
    test_interleaved_adc();
    test_kalman_drift();
    test_self_check();
    test_full_scale_error();
    test_cal_interval();
    printf("=== All tests passed ===\n");
    return 0;
}
