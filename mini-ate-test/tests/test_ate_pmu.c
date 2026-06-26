/**
 * test_ate_pmu.c — Tests for Parametric Measurement Unit
 */
#include "ate_pmu.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_configure(void) {
    AtePmuChannel ch = {0};
    ate_pmu_configure(&ch, ATE_PMU_MODE_FVMI, 5.0, 0.1, 10.0);
    assert(ch.mode == ATE_PMU_MODE_FVMI);
    assert(fabs(ch.force_value - 5.0) < 1e-9);
    assert(ch.output_enabled == true);
    printf("  PASS: configure\n");
}

static void test_autorange_voltage(void) {
    assert(ate_pmu_autorange_voltage(1.5, 0.1) == ATE_PMU_RANGE_V_2V);
    assert(ate_pmu_autorange_voltage(5.0, 0.1) == ATE_PMU_RANGE_V_10V);
    assert(ate_pmu_autorange_voltage(30.0, 0.1) == ATE_PMU_RANGE_V_50V);
    printf("  PASS: autorange_voltage\n");
}

static void test_autorange_current(void) {
    assert(ate_pmu_autorange_current(0.5e-6, 0.1) == ATE_PMU_RANGE_I_1UA);
    assert(ate_pmu_autorange_current(50e-6, 0.1) == ATE_PMU_RANGE_I_100UA);
    assert(ate_pmu_autorange_current(5e-3, 0.1) == ATE_PMU_RANGE_I_10MA);
    printf("  PASS: autorange_current\n");
}

static void test_kelvin_resistance(void) {
    double r, sigma_r;
    bool ok = ate_pmu_kelvin_resistance(1.0, 1e-3, 1e-6, 1e-9, &r, &sigma_r);
    assert(ok);
    assert(fabs(r - 1000.0) < 0.1);
    assert(sigma_r > 0.0);
    printf("  PASS: kelvin_resistance (R=%.3fΩ, σR=%.6fΩ)\n", r, sigma_r);
}

static void test_continuity(void) {
    AtePmuChannel ch = {0};
    ch.input_resistance = 10e3; /* 10kΩ DUT → 10µA, between 1µA and 90µA */
    AteResult r = ate_pmu_continuity_test(&ch, 0.1, 100.0, 1.0, 1.0);
    assert(r == ATE_RESULT_PASS);
    printf("  PASS: continuity_test (10kΩ DUT)\n");
}

static void test_leakage(void) {
    AtePmuChannel ch = {0};
    double leak_na;
    AteResult r = ate_pmu_leakage_test(&ch, 5.0, 100.0, 10.0, &leak_na);
    assert(r == ATE_RESULT_FAIL); /* forcing 5V on high-Z input → fail */
    printf("  PASS: leakage_test (leak=%.2fnA)\n", leak_na);
}

static void test_output_level(void) {
    AtePmuChannel ch = {0};
    ch.output_resistance = 50.0; /* 50Ω driver */
    double v_out;
    AteResult r = ate_pmu_output_level_test(&ch, 10e-3, 4.0, 0.5, 1.0, &v_out);
    assert(r == ATE_RESULT_PASS); /* 5V-10mA*50Ω=4.5V ≥ 4.0 */
    printf("  PASS: output_level_test (VOH=%.3fV)\n", v_out);
}

static void test_idd(void) {
    AtePmuChannel ch = {0};
    double idd_ma;
    AteResult r = ate_pmu_idd_test(&ch, 5.0, 100.0, 5.0, &idd_ma);
    assert(r == ATE_RESULT_PASS); /* 5V/100Ω = 50mA < 100mA */
    printf("  PASS: idd_test (IDD=%.2fmA)\n", idd_ma);
}

static void test_settling(void) {
    AtePmuChannel ch = {0};
    ch.output_resistance = 50.0;
    ch.force_value = 5.0;
    double settle_ms;
    bool ok = ate_pmu_wait_for_settling(&ch, 0.001, 100.0, &settle_ms);
    assert(ok);
    assert(settle_ms < 100.0);
    printf("  PASS: wait_for_settling (%.3fms)\n", settle_ms);
}

static void test_averaged_measurement(void) {
    AtePmuChannel ch = {0};
    ch.measured_value = 1.0;
    double mean, std_err;
    ate_pmu_averaged_measurement(&ch, 100, 1.0, &mean, &std_err);
    assert(std_err > 0.0);
    printf("  PASS: averaged_measurement (mean=%.6f, SE=%.6f)\n", mean, std_err);
}

static void test_range_resolution(void) {
    double res = ate_pmu_range_resolution(ATE_PMU_RANGE_V_2V, 16);
    assert(fabs(res - 4.0/65536.0) < 1e-12);
    printf("  PASS: range_resolution (%.6f uV)\n", res * 1e6);
}

int main(void) {
    printf("=== test_ate_pmu ===\n");
    test_configure();
    test_autorange_voltage();
    test_autorange_current();
    test_kelvin_resistance();
    test_continuity();
    test_leakage();
    test_output_level();
    test_idd();
    test_settling();
    test_averaged_measurement();
    test_range_resolution();
    printf("=== All tests passed ===\n");
    return 0;
}
