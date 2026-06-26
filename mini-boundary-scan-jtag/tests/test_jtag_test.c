/**
 * test_jtag_test.c -- Tests for JTAG test algorithms and fault diagnosis
 */

#include "jtag_test.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static int tests_run = 0, tests_passed = 0;
#define TEST(n) do{tests_run++;printf("  TEST %s ... ",n);}while(0)
#define PASS() do{tests_passed++;printf("PASS\n");}while(0)

static void t_pattern_vectors(void) {
    TEST("Pattern generation - vector count");
    assert(jtag_test_min_vectors(JTAG_PATTERN_WALKING_1, 8) == 8);
    assert(jtag_test_min_vectors(JTAG_PATTERN_WALKING_0, 8) == 8);
    assert(jtag_test_min_vectors(JTAG_PATTERN_COUNTING, 8) == 3);
    assert(jtag_test_min_vectors(JTAG_PATTERN_CHECKERBOARD, 8) == 2);
    assert(jtag_test_min_vectors(JTAG_PATTERN_ALL_0, 8) == 1);
    assert(jtag_test_min_vectors(JTAG_PATTERN_ALL_1, 8) == 1);
    PASS();
}

static void t_pattern_walking1(void) {
    TEST("Pattern generation - walking-1");
    uint16_t nv = 0;
    uint32_t vec[8];
    int rc = jtag_test_generate_patterns(JTAG_PATTERN_WALKING_1, 8, vec, &nv, 1);
    assert(rc == JTAG_OK);
    assert(nv == 8);
    /* Vector 0: bit 0 = 1 */
    assert(vec[0] == 0x01);
    /* Vector 1: bit 1 = 1 */
    assert(vec[1] == 0x02);
    /* Vector 3: bit 3 = 1 */
    assert(vec[3] == 0x08);
    /* Vector 7: bit 7 = 1 */
    assert(vec[7] == 0x80);
    PASS();
}

static void t_pattern_counting(void) {
    TEST("Pattern generation - binary counting");
    uint16_t nv = 0;
    uint32_t vec[16];
    int rc = jtag_test_generate_patterns(JTAG_PATTERN_COUNTING, 8, vec, &nv, 1);
    assert(rc == JTAG_OK);
    assert(nv == 3); /* ceil(log2(8)) = 3 */
    /* Vector 0: LSB of each net's index */
    /* Net 0 (000): bit0=0; Net 1 (001): bit0=1; ... */
    /* Pattern encodes binary representation */
    PASS();
}

static void t_fault_coverage(void) {
    TEST("Fault coverage calculation");
    double cov1 = jtag_compute_fault_coverage(1);
    assert(cov1 == 0.5);
    double cov2 = jtag_compute_fault_coverage(2);
    assert(cov2 == 0.75);
    double cov3 = jtag_compute_fault_coverage(10);
    assert(cov3 > 0.999);
    double cov0 = jtag_compute_fault_coverage(0);
    assert(cov0 == 0.0);
    PASS();
}

static void t_diagnose_no_fault(void) {
    TEST("Fault diagnosis - no fault");
    JtagTestSession sess;
    memset(&sess, 0, sizeof(sess));
    uint32_t exp[1] = {0xAA}, act[1] = {0xAA};
    sess.expected = exp; sess.actual = act;
    sess.vector_width = 1; sess.num_vectors = 1;
    uint16_t nf;
    jtag_test_diagnose_faults(&sess, &nf);
    assert(nf == 0);
    PASS();
}

static void t_diagnose_fault(void) {
    TEST("Fault diagnosis - stuck-at fault");
    JtagTestSession sess;
    memset(&sess, 0, sizeof(sess));
    uint32_t exp[1] = {0xFF}, act[1] = {0xFE}; /* bit 0 stuck at 0 */
    sess.expected = exp; sess.actual = act;
    sess.vector_width = 1; sess.num_vectors = 1;
    uint16_t nf;
    jtag_test_diagnose_faults(&sess, &nf);
    assert(nf == 1);
    if (sess.faults) {
        assert(sess.faults[0].net_a == 1);
        free(sess.faults);
    }
    PASS();
}

static void t_recommend_pattern(void) {
    TEST("Adaptive pattern recommendation");
    assert(jtag_test_recommend_pattern(16) == JTAG_PATTERN_WALKING_1);
    assert(jtag_test_recommend_pattern(32) == JTAG_PATTERN_WALKING_1);
    assert(jtag_test_recommend_pattern(64) == JTAG_PATTERN_COUNTING);
    assert(jtag_test_recommend_pattern(200) == JTAG_PATTERN_PSEUDORANDOM);
    PASS();
}

static void t_test_time(void) {
    TEST("Test time estimation");
    double ms = jtag_estimate_test_time(1e6, 100, 32, 100, 16);
    assert(ms > 0.0); /* Should be ~14.8ms */
    assert(jtag_estimate_test_time(1e6, 0, 0, 0, 0) == 0.0);
    assert(jtag_estimate_test_time(0.0, 1, 1, 1, 1) == (double)INFINITY);
    PASS();
}

int main(void) {
    printf("=== test_jtag_test ===\n");
    t_pattern_vectors(); t_pattern_walking1(); t_pattern_counting();
    t_fault_coverage(); t_diagnose_no_fault(); t_diagnose_fault();
    t_recommend_pattern(); t_test_time();
    printf("\n=== %d/%d passed ===\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
