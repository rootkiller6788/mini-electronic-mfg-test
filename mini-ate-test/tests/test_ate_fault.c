/**
 * test_ate_fault.c — Tests for Fault Models and DFT
 */
#include "ate_fault.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void test_fault_collapse(void) {
    AteFaultList input = {0};
    AteFault faults_arr[4];
    /* Two equivalent stuck-at-0 faults on same gate */
    faults_arr[0] = (AteFault){"NAND1", 1, ATE_FAULT_SA0, 0};
    faults_arr[1] = (AteFault){"NAND1", 2, ATE_FAULT_SA0, 0};
    faults_arr[2] = (AteFault){"NOR1", 1, ATE_FAULT_SA1, 1};
    faults_arr[3] = (AteFault){"NOR1", 2, ATE_FAULT_SA1, 1};
    input.faults = faults_arr;
    input.num_faults = 4;
    input.capacity = 4;

    AteFaultList collapsed = {0};
    size_t n = ate_fault_collapse(&input, &collapsed, 2);
    assert(n == 2); /* 2 equivalence classes */
    free(collapsed.faults);
    printf("  PASS: fault_collapse (%zu → %zu faults)\n", input.num_faults, n);
}

static void test_fault_coverage(void) {
    AteFaultCoverage cov;
    ate_fault_compute_coverage(90, 5, 100, &cov);
    assert(fabs(cov.coverage_pct - 94.7368) < 0.1);
    assert(fabs(cov.test_efficiency - 90.0) < 0.1);
    printf("  PASS: fault_coverage (%.2f%%)\n", cov.coverage_pct);
}

static void test_serial_sim(void) {
    uint8_t good_outputs[] = {0xAA, 0x55};
    uint8_t faulty[] = {0xAA, 0x55,   /* fault 0: same as good → not detected */
                         0xAB, 0x55};  /* fault 1: different → detected */
    uint8_t mask[1] = {0};
    ate_fault_serial_sim(good_outputs, 2, faulty, 2, mask);
    assert((mask[0] & 0x02) != 0); /* fault 1 detected */
    printf("  PASS: serial_sim\n");
}

static void test_detect_bridge(void) {
    assert(ate_fault_detect_bridge(0, 1, ATE_FAULT_BRIDGE_AND, 0, 1));
    assert(!ate_fault_detect_bridge(0, 0, ATE_FAULT_BRIDGE_AND, 0, 0));
    assert(ate_fault_detect_bridge(1, 0, ATE_FAULT_BRIDGE_OR, 1, 0));
    printf("  PASS: detect_bridge\n");
}

static void test_scoap(void) {
    uint32_t cc0_in[] = {1, 1};
    uint32_t cc1_in[] = {1, 1};
    uint32_t co_in[]  = {0, 0};
    uint32_t cc0_out, cc1_out, co_out;
    ate_fault_scoap_compute('A', 2, cc0_in, cc1_in, co_in,
                             &cc0_out, &cc1_out, &co_out);
    /* AND gate: CC0 = min(1,1)+1=2, CC1 = 1+1+1=3 */
    assert(cc0_out == 2);
    assert(cc1_out == 3);
    printf("  PASS: scoap (CC0=%u, CC1=%u, CO=%u)\n", cc0_out, cc1_out, co_out);
}

static void test_iddq_limits(void) {
    double samples[] = {0.5, 0.6, 0.55, 0.45, 0.5, 0.55, 0.6, 0.5};
    double limit, mean, sigma;
    ate_fault_iddq_limits(samples, 8, 6.0, &limit, &mean, &sigma);
    assert(limit > mean);
    printf("  PASS: iddq_limits (mean=%.3f, limit=%.3f)\n", mean, limit);
}

static void test_min_coverage(void) {
    double fc = ate_fault_min_coverage_for_dpm(0.80, 0.0005);
    assert(fc > 0.99 && fc < 1.0);
    printf("  PASS: min_coverage_for_dpm (FC_min=%.4f)\n", fc);
}

int main(void) {
    printf("=== test_ate_fault ===\n");
    test_fault_collapse();
    test_fault_coverage();
    test_serial_sim();
    test_detect_bridge();
    test_scoap();
    test_iddq_limits();
    test_min_coverage();
    printf("=== All tests passed ===\n");
    return 0;
}
