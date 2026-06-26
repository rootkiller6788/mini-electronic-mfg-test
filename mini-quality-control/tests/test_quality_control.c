/**
 * test_quality_control.c - Comprehensive test suite for mini-quality-control
 *
 * Tests cover L1-L7 (definitions through applications).
 * Uses standard assert() for verification.
 * All tests validate core formulas, boundary conditions, and correctness.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include <string.h>

#include "quality_control.h"
#include "spc_control_charts.h"
#include "sampling_plans.h"
#include "process_capability.h"
#include "gage_rr.h"

#define EPSILON 1e-9

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { printf("  TEST: %s ... ", name); } while(0)
#define PASS() do { printf("PASSED\n"); tests_passed++; } while(0)
#define FAIL(msg) do { printf("FAILED: %s\n", msg); tests_failed++; } while(0)
#define ASSERT_CLOSE(a, b, eps) do { \
    if (fabs((a) - (b)) > (eps)) { FAIL("value mismatch"); return; } \
} while(0)
#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { FAIL("equality check failed"); return; } \
} while(0)
#define ASSERT_TRUE(cond) do { \
    if (!(cond)) { FAIL("condition false"); return; } \
} while(0)

/* ─── L1: Core Definitions ────────────────────────────────────────────── */

static void test_d2_factor(void) {
    TEST("d2 factor for n=5");
    double d2_5 = qc_d2(5);
    ASSERT_CLOSE(d2_5, 2.32593, 1e-5);
    PASS();
}

static void test_c4_factor(void) {
    TEST("c4 factor for n=10");
    double c4_10 = qc_c4(10);
    ASSERT_CLOSE(c4_10, 0.9726593, 1e-6);
    PASS();
}

static void test_d2_out_of_range(void) {
    TEST("d2 factor for n=0 (invalid)");
    double d2_0 = qc_d2(0);
    ASSERT_CLOSE(d2_0, -1.0, EPSILON);
    PASS();
}

/* ─── L4.1: Shewhart Control Limits ───────────────────────────────────── */

static void test_shewhart_known_sigma(void) {
    TEST("Shewhart limits with known sigma");
    double cl, ucl, lcl;
    qc_shewhart_control_limits(10.0, 2.0, 0.0, 4, &cl, &ucl, &lcl);
    /* n=4: UCL = 10 + 3*2/sqrt(4) = 10 + 3 = 13 */
    ASSERT_CLOSE(cl, 10.0, EPSILON);
    ASSERT_CLOSE(ucl, 13.0, EPSILON);
    ASSERT_CLOSE(lcl, 7.0, EPSILON);
    PASS();
}

static void test_shewhart_unknown_sigma(void) {
    TEST("Shewhart limits with unknown sigma (R-bar method)");
    double cl, ucl, lcl;
    /* A2 for n=5 = 0.57686 */
    qc_shewhart_control_limits(50.0, 0.0, 2.5, 5, &cl, &ucl, &lcl);
    /* UCL = 50 + 0.57686 * 2.5 = 51.44215 */
    ASSERT_CLOSE(cl, 50.0, EPSILON);
    ASSERT_CLOSE(ucl, 50.0 + 0.57686 * 2.5, 1e-4);
    ASSERT_CLOSE(lcl, 50.0 - 0.57686 * 2.5, 1e-4);
    PASS();
}

/* ─── L4.2-L4.3: Cp and Cpk ───────────────────────────────────────────── */

static void test_cp_centered(void) {
    TEST("Cp for centered process");
    /* USL=62, LSL=38, sigma=2 => Cp = 24/(6*2) = 2.0 */
    double cp = qc_cp(62.0, 38.0, 2.0);
    ASSERT_CLOSE(cp, 2.0, EPSILON);
    PASS();
}

static void test_cpk_off_center(void) {
    TEST("Cpk for off-center process");
    /* mu=55, USL=62, LSL=38, sigma=2 */
    /* cpk_upper = (62-55)/(3*2) = 7/6 = 1.1667 */
    /* cpk_lower = (55-38)/(3*2) = 17/6 = 2.8333 */
    /* cpk = min = 1.1667 */
    double cpk = qc_cpk(55.0, 62.0, 38.0, 2.0);
    ASSERT_CLOSE(cpk, (62.0 - 55.0) / 6.0, EPSILON);
    PASS();
}

static void test_cpk_centered_equals_cp(void) {
    TEST("Cpk = Cp when process is centered");
    double cp = qc_cp(62.0, 38.0, 2.0);
    double cpk = qc_cpk(50.0, 62.0, 38.0, 2.0);
    ASSERT_CLOSE(cpk, cp, EPSILON);
    PASS();
}

/* ─── L4.4: Pp/Ppk ────────────────────────────────────────────────────── */

static void test_pp_ppk(void) {
    TEST("Pp and Ppk computation");
    double pp, ppk;
    qc_pp_ppk(50.0, 62.0, 38.0, 2.5, &pp, &ppk);
    ASSERT_CLOSE(pp, 24.0 / (6.0 * 2.5), EPSILON);
    ASSERT_CLOSE(ppk, (50.0 - 38.0) / (3.0 * 2.5), EPSILON);
    PASS();
}

/* ─── L4.5: Taguchi Cpm ───────────────────────────────────────────────── */

static void test_cpm_on_target(void) {
    TEST("Taguchi Cpm when on-target equals Cp");
    double cp = qc_cp(62.0, 38.0, 2.0);
    double cpm = qc_cpm(50.0, 62.0, 38.0, 2.0, 50.0);
    ASSERT_CLOSE(cpm, cp, EPSILON);
    PASS();
}

static void test_cpm_off_target(void) {
    TEST("Taguchi Cpm penalizes off-target");
    /* mu=55, T=50, sigma=2 => tau = sqrt(4+25) = sqrt(29) */
    /* Cpm = 24/(6*sqrt(29)) = 24/(6*5.385) = 0.7428 */
    double cpm = qc_cpm(55.0, 62.0, 38.0, 2.0, 50.0);
    double expected = 24.0 / (6.0 * sqrt(4.0 + 25.0));
    ASSERT_CLOSE(cpm, expected, 1e-3);
    PASS();
}

/* ─── L4.6: OC Curve ──────────────────────────────────────────────────── */

static void test_oc_curve_binomial(void) {
    TEST("OC curve: single plan with c=0, p=AQL");
    /* n=50, c=0, p=0.01 => Pa = (1-0.01)^50 = 0.6050 */
    double pa = qc_oc_curve(50, 0, 0.01, 0, 1000);
    double expected = pow(0.99, 50.0);
    ASSERT_CLOSE(pa, expected, 1e-3);
    PASS();
}

static void test_oc_curve_extremes(void) {
    TEST("OC curve: p=0 accepts (c>=0)");
    double pa_zero = qc_oc_curve(50, 2, 0.0, 0, 1000);
    ASSERT_CLOSE(pa_zero, 1.0, EPSILON);

    TEST("OC curve: p=1 rejects (c finite)");
    double pa_one = qc_oc_curve(50, 2, 1.0, 0, 1000);
    ASSERT_CLOSE(pa_one, 0.0, EPSILON);
    PASS();
}

static void test_oc_curve_poisson(void) {
    TEST("OC curve: Poisson approximation");
    double pa_binom = qc_oc_curve(100, 0, 0.005, 0, 10000);
    double pa_poiss = qc_oc_curve(100, 0, 0.005, 1, 10000);
    /* Should be close for small p, large n */
    ASSERT_CLOSE(pa_binom, pa_poiss, 0.05);
    PASS();
}

/* ─── L4.7-L4.8: AOQ and ATI ──────────────────────────────────────────── */

static void test_aoq(void) {
    TEST("AOQ computation");
    /* n=50, c=0, N=500, p=0.01 => Pa ~ 0.605, AOQ ~ 0.01*0.605*450/500 */
    double aoq = qc_aoq(50, 0, 500, 0.01);
    double pa_expected = pow(0.99, 50.0);
    double expected = 0.01 * pa_expected * 450.0 / 500.0;
    ASSERT_CLOSE(aoq, expected, 1e-3);
    PASS();
}

static void test_ati(void) {
    TEST("ATI for rejecting plan");
    /* n=50, c=0, N=500, p=0.05 => Pa is very small, ATI ~ 500 (full inspection) */
    double ati = qc_ati(50, 0, 500, 0.05);
    ASSERT_TRUE(ati > 400.0); /* Most lots rejected -> full inspection */
    PASS();
}

/* ─── L4.9: Sigma Level Conversion ────────────────────────────────────── */

static void test_dpmo_to_sigma_zero_defects(void) {
    TEST("DPMO->Sigma: zero defects = 6.0");
    double sigma = qc_dpmo_to_sigma(0.0);
    ASSERT_CLOSE(sigma, 6.0, EPSILON);
    PASS();
}

static void test_sigma_roundtrip(void) {
    TEST("Sigma <-> DPMO roundtrip");
    double sigma_orig = 4.0;
    double dpmo = qc_sigma_to_dpmo(sigma_orig);
    double sigma_back = qc_dpmo_to_sigma(dpmo);
    ASSERT_CLOSE(sigma_orig, sigma_back, 0.01);
    PASS();
}

/* ─── L4.10: Yield Calculation ────────────────────────────────────────── */

static void test_yield_normal(void) {
    TEST("Normal yield: on-target process");
    double ppm;
    double yield = qc_yield_normal(0.0, 1.0, 3.0, -3.0, &ppm);
    /* Approximately 0.9973 (within +-3 sigma) */
    ASSERT_CLOSE(yield, 0.9973, 0.001);
    ASSERT_CLOSE(ppm, 2700.0, 100.0);
    PASS();
}

/* ─── L4.11: Rolled Throughput Yield ──────────────────────────────────── */

static void test_rolled_yield(void) {
    TEST("Rolled Throughput Yield (10 steps at 99%)");
    double yields[] = {0.99, 0.99, 0.99, 0.99, 0.99,
                       0.99, 0.99, 0.99, 0.99, 0.99};
    double yrt = qc_rolled_throughput_yield(yields, 10);
    double expected = pow(0.99, 10.0);
    ASSERT_CLOSE(yrt, expected, 1e-4);
    PASS();
}

/* ─── Western Electric Rules ───────────────────────────────────────────── */

static void test_western_electric_rule1(void) {
    TEST("Western Electric Rule 1: point beyond 3 sigma");
    qc_control_chart_t chart;
    memset(&chart, 0, sizeof(chart));
    chart.num_subgroups = 2;
    chart.max_subgroups = 10;
    chart.cl = 10.0;
    chart.ucl = 13.0;
    chart.lcl = 7.0;
    chart.sigma_estimate = 1.0;

    qc_subgroup_t sg[2];
    sg[0].xbar = 10.0; /* In control */
    sg[1].xbar = 14.0; /* Out of control */
    chart.subgroups = sg;

    int v = qc_test_rule(&chart, QC_RULE_ONE_POINT_BEYOND_3SIGMA, 1);
    ASSERT_EQ(v, 1);
    PASS();
}

static void test_western_electric_rule1_in_control(void) {
    TEST("Western Electric Rule 1: point within 3 sigma");
    qc_control_chart_t chart;
    memset(&chart, 0, sizeof(chart));
    chart.num_subgroups = 2;
    chart.cl = 10.0;
    chart.ucl = 13.0;
    chart.lcl = 7.0;
    chart.sigma_estimate = 1.0;

    qc_subgroup_t sg[2];
    sg[0].xbar = 10.0;
    sg[1].xbar = 10.5;
    chart.subgroups = sg;

    int v = qc_test_rule(&chart, QC_RULE_ONE_POINT_BEYOND_3SIGMA, 1);
    ASSERT_EQ(v, 0);
    PASS();
}

/* ─── Process Capability Analysis ──────────────────────────────────────── */

static void test_capability_analysis(void) {
    TEST("Full capability analysis");

    /* Simulate 25 subgroups of n=5 from N(50, 2^2) */
    int n_sub = 25, n_per = 5;
    const double *measurements[25];
    int sizes[25];
    qc_subgroup_t *groups = qc_subgroups_alloc(n_sub, n_per);
    assert(groups);

    /* Fill with synthetic data */
    for (int i = 0; i < n_sub; i++) {
        sizes[i] = n_per;
        for (int j = 0; j < n_per; j++) {
            groups[i].measurements[j] = 50.0 + (double)(i - 12) * 0.5 + (double)(j - 2) * 1.0;
        }
        groups[i].xbar = 50.0 + (double)(i - 12) * 0.5;
        groups[i].range = 3.0;
        groups[i].stddev = 1.0;
        groups[i].subgroup_size = n_per;
        measurements[i] = groups[i].measurements;
    }

    qc_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    int rc = qc_capability_analysis(&cap, measurements, sizes, n_sub,
                                    62.0, 38.0, 50.0);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(cap.cp > 0.0);
    ASSERT_TRUE(cap.cpk > 0.0);
    ASSERT_TRUE(cap.pp > 0.0);
    ASSERT_TRUE(cap.ppk > 0.0);

    qc_subgroups_free(groups, n_sub);
    PASS();
}

/* ─── Sampling Plan Design ────────────────────────────────────────────── */

static void test_sampling_plan_design(void) {
    TEST("Design single sampling plan");
    qc_sampling_plan_t plan;
    memset(&plan, 0, sizeof(plan));
    int rc = qc_design_single_plan(&plan, 0.01, 0.05, 0.05, 0.10, 5000);
    /* Should find a valid plan */
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(plan.sample_size_n1 > 0);
    ASSERT_TRUE(plan.accept_num_c1 >= 0);
    PASS();
}

static void test_iso2859_code_letter(void) {
    TEST("ISO 2859 code letter lookup");
    int cl = qc_iso2859_code_letter(500, 5); /* General II, N=500 */
    /* Lot size 281-500 -> code letter H (index 7) */
    ASSERT_EQ(cl, 7);
    PASS();
}

/* ─── CUSUM ───────────────────────────────────────────────────────────── */

static void test_cusum_detect_shift(void) {
    TEST("CUSUM detects mean shift");
    double values[50];
    double c_plus[50], c_minus[50];
    int sig_idx;

    /* First 25: N(0,1), next 25: N(1,1) */
    for (int i = 0; i < 25; i++) values[i] = 0.0;
    for (int i = 25; i < 50; i++) values[i] = 1.0;

    int rc = qc_cusum_two_sided(values, 50, 0.0, 1.0,
                                 0.5, 5.0, c_plus, c_minus, &sig_idx);
    ASSERT_EQ(rc, 0);
    /* Should detect shift after some delay */
    ASSERT_TRUE(sig_idx > 25);
    PASS();
}

/* ─── EWMA ─────────────────────────────────────────────────────────────── */

static void test_ewma_smoothing(void) {
    TEST("EWMA smoothing");
    double values[] = {10.0, 12.0, 11.0, 13.0, 10.0};
    double ewma[5], ucl[5], lcl[5];

    int rc = qc_ewma_chart(values, 5, 10.0, 1.0, 0.3, 2.7,
                            ewma, ucl, lcl);
    ASSERT_EQ(rc, 0);
    /* EWMA should be between 10 and 13 */
    ASSERT_TRUE(ewma[4] >= 9.5 && ewma[4] <= 13.5);
    PASS();
}

/* ─── Gage R&R ─────────────────────────────────────────────────────────── */

static void test_grr_range_method(void) {
    TEST("Gage R&R Range Method");

    qc_grr_study_t study;
    memset(&study, 0, sizeof(study));
    int rc = qc_grr_study_init(&study, QC_GRR_CROSSED, 5, 2, 2);
    ASSERT_EQ(rc, 0);

    /* Add measurements with some variation */
    double ref_vals[] = {10.0, 12.0, 14.0, 16.0, 18.0};
    for (int p = 0; p < 5; p++) {
        for (int o = 0; o < 2; o++) {
            for (int r = 0; r < 2; r++) {
                double meas = ref_vals[p] + (o - 0.5) * 0.1 + (r - 0.5) * 0.05;
                qc_grr_add_trial(&study, p, o, r, meas, ref_vals[p]);
            }
        }
    }

    study.tolerance = 10.0;

    qc_grr_result_t result;
    rc = qc_grr_range_method(&study, &result);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(result.grr_pct_tolerance >= 0.0);

    qc_grr_study_free(&study);
    PASS();
}

static void test_grr_xbar_r_method(void) {
    TEST("Gage R&R X-bar & R Method");

    qc_grr_study_t study;
    memset(&study, 0, sizeof(study));
    int rc = qc_grr_study_init(&study, QC_GRR_CROSSED, 10, 3, 3);
    ASSERT_EQ(rc, 0);

    /* Fill with simulated data: parts vary a lot, operators vary a little, trials vary tiny bit */
    for (int p = 0; p < 10; p++) {
        double part_base = 100.0 + (double)p * 10.0;
        for (int o = 0; o < 3; o++) {
            for (int r = 0; r < 3; r++) {
                double meas = part_base + (double)(o - 1) * 0.5 + (double)(r - 1) * 0.1;
                qc_grr_add_trial(&study, p, o, r, meas, part_base);
            }
        }
    }
    study.tolerance = 100.0;

    qc_grr_result_t result;
    rc = qc_grr_xbar_r_method(&study, &result);
    ASSERT_EQ(rc, 0);
    /* With small operator/trial variation, %GR&R should be small */
    ASSERT_TRUE(result.grr_pct_tolerance < 30.0);

    qc_grr_study_free(&study);
    PASS();
}

static void test_grr_anova_method(void) {
    TEST("Gage R&R ANOVA Method");

    qc_grr_study_t study;
    memset(&study, 0, sizeof(study));
    int rc = qc_grr_study_init(&study, QC_GRR_CROSSED, 5, 2, 3);
    ASSERT_EQ(rc, 0);

    for (int p = 0; p < 5; p++) {
        double part_base = 20.0 + (double)p * 5.0;
        for (int o = 0; o < 2; o++) {
            for (int r = 0; r < 3; r++) {
                double meas = part_base + (double)(o - 0.5) * 0.3 + (double)(r - 1) * 0.1;
                qc_grr_add_trial(&study, p, o, r, meas, part_base);
            }
        }
    }
    study.tolerance = 30.0;

    qc_grr_result_t result;
    rc = qc_grr_anova_method(&study, &result);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(result.ev >= 0.0);
    ASSERT_TRUE(result.pv > 0.0);

    qc_grr_study_free(&study);
    PASS();
}

static void test_grr_acceptance(void) {
    TEST("Gage R&R acceptance criterion");
    qc_grr_result_t result;
    memset(&result, 0, sizeof(result));
    /* 5% GRR = acceptable */
    result.grr_pct_tolerance = 5.0;

    int acceptance;
    const char *rec;
    qc_grr_acceptance(&result, &acceptance, &rec);
    ASSERT_EQ(acceptance, 0); /* Acceptable */
    PASS();
}

/* ─── Non-Normal Capability ───────────────────────────────────────────── */

static void test_clements_method(void) {
    TEST("Clements non-normal capability");

    double data[30];
    /* Log-normal-like data (right-skewed) */
    for (int i = 0; i < 30; i++) {
        data[i] = exp((double)(i - 15) / 10.0);
    }

    /* Sort data */
    for (int i = 0; i < 30; i++) {
        for (int j = i + 1; j < 30; j++) {
            if (data[i] > data[j]) {
                double tmp = data[i];
                data[i] = data[j];
                data[j] = tmp;
            }
        }
    }

    double cp, cpk;
    int rc = qc_capability_clements(data, 30, 5.0, 0.1, &cp, &cpk);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(cp > 0.0);
    PASS();
}

/* ─── Six Sigma Metrics ────────────────────────────────────────────────── */

static void test_sixsigma_assessment(void) {
    TEST("Six Sigma assessment");

    double yields[] = {0.95, 0.96, 0.97, 0.98, 0.99};
    qc_sixsigma_metrics_t metrics;
    memset(&metrics, 0, sizeof(metrics));

    /* 50 defects, 1000 opportunities, 100 units */
    int rc = qc_sixsigma_assessment(50, 1000, 100, yields, 5, &metrics);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(metrics.sigma_level > 0.0);
    ASSERT_TRUE(metrics.first_pass_yield > 0.0 && metrics.first_pass_yield < 1.0);
    ASSERT_TRUE(metrics.rolled_throughput > 0.0);
    PASS();
}

/* ─── COPQ ─────────────────────────────────────────────────────────────── */

static void test_copq(void) {
    TEST("COPQ estimation (3-sigma)");
    double copq = qc_estimate_copq(3.0);
    ASSERT_TRUE(copq > 0.15 && copq < 0.50); /* 3-sigma ~25-40% */
    PASS();
}

static void test_copq_6sigma(void) {
    TEST("COPQ estimation (6-sigma)");
    double copq = qc_estimate_copq(6.0);
    ASSERT_TRUE(copq < 0.01); /* 6-sigma <1% */
    PASS();
}

/* ─── Control Chart Initialization ────────────────────────────────────── */

static void test_xbar_chart_basic(void) {
    TEST("X-bar chart initialization");

    int n_sub = 20, n_per = 5;
    qc_subgroup_t *groups = qc_subgroups_alloc(n_sub, n_per);
    assert(groups);

    for (int i = 0; i < n_sub; i++) {
        for (int j = 0; j < n_per; j++) {
            groups[i].measurements[j] = 100.0 + (double)(i % 4) * 0.5;
        }
        groups[i].xbar = 100.0 + (double)(i % 4) * 0.5;
        groups[i].range = 0.5;
        groups[i].stddev = 0.2;
        groups[i].subgroup_size = n_per;
    }

    qc_control_chart_t chart;
    memset(&chart, 0, sizeof(chart));
    chart.chart_type = QC_CHART_XBAR;
    chart.max_subgroups = n_sub + 10;

    int rc = qc_xbar_chart_init(&chart, groups, n_sub, "Test Char");
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(chart.ucl > chart.cl);
    ASSERT_TRUE(chart.lcl < chart.cl);

    qc_subgroups_free(groups, n_sub);
    PASS();
}

/* ─── Boundary Condition Tests ────────────────────────────────────────── */

static void test_cp_zero_sigma(void) {
    TEST("Cp with zero sigma");
    double cp = qc_cp(10.0, 5.0, 0.0);
    ASSERT_EQ(cp, 0.0);
    PASS();
}

static void test_cp_inverted_specs(void) {
    TEST("Cp with inverted spec limits");
    double cp = qc_cp(5.0, 10.0, 1.0); /* USL < LSL */
    ASSERT_CLOSE(cp, 0.0, EPSILON);
    PASS();
}

static void test_oc_curve_invalid_inputs(void) {
    TEST("OC curve with invalid n");
    double pa = qc_oc_curve(0, 2, 0.01, 0, 1000);
    ASSERT_CLOSE(pa, -1.0, EPSILON);
    PASS();
}

static void test_null_pointer_guards(void) {
    TEST("Null pointer guard in pp_ppk");
    double pp, ppk;
    qc_pp_ppk(50.0, 62.0, 38.0, 2.0, NULL, &ppk);
    PASS();
}

/* ─── Auto-correlation ────────────────────────────────────────────────── */

static void test_autocorrelation(void) {
    TEST("Subgroup autocorrelation");

    qc_control_chart_t chart;
    memset(&chart, 0, sizeof(chart));
    chart.num_subgroups = 10;

    qc_subgroup_t sg[10];
    for (int i = 0; i < 10; i++) {
        sg[i].xbar = sin((double)i * 0.5);
    }
    chart.subgroups = sg;

    double r1 = qc_autocorrelation_subgroups(&chart);
    ASSERT_TRUE(r1 >= -1.0 && r1 <= 1.0);
    PASS();
}

/* ─── MIL-STD-1916 ────────────────────────────────────────────────────── */

static void test_milstd1916(void) {
    TEST("MIL-STD-1916 plan lookup");
    int n;
    int rc = qc_milstd1916_plan(500, 3, &n);
    ASSERT_EQ(rc, 0);
    ASSERT_TRUE(n > 0);
    PASS();
}

/* ─── Run All Tests ────────────────────────────────────────────────────── */

int main(void) {
    printf("=== mini-quality-control Test Suite ===\n\n");

    printf("--- L1: Core Definitions ---\n");
    test_d2_factor();
    test_c4_factor();
    test_d2_out_of_range();

    printf("\n--- L4: Fundamental Laws ---\n");
    test_shewhart_known_sigma();
    test_shewhart_unknown_sigma();
    test_cp_centered();
    test_cpk_off_center();
    test_cpk_centered_equals_cp();
    test_pp_ppk();
    test_cpm_on_target();
    test_cpm_off_target();
    test_oc_curve_binomial();
    test_oc_curve_extremes();
    test_oc_curve_poisson();
    test_aoq();
    test_ati();
    test_dpmo_to_sigma_zero_defects();
    test_sigma_roundtrip();
    test_yield_normal();
    test_rolled_yield();

    printf("\n--- L2: Western Electric Rules ---\n");
    test_western_electric_rule1();
    test_western_electric_rule1_in_control();

    printf("\n--- L5: Algorithms ---\n");
    test_capability_analysis();
    test_sampling_plan_design();
    test_iso2859_code_letter();
    test_cusum_detect_shift();
    test_ewma_smoothing();

    printf("\n--- L7: Gage R&R ---\n");
    test_grr_range_method();
    test_grr_xbar_r_method();
    test_grr_anova_method();
    test_grr_acceptance();

    printf("\n--- L8: Advanced ---\n");
    test_clements_method();

    printf("\n--- L7: Six Sigma ---\n");
    test_sixsigma_assessment();
    test_copq();
    test_copq_6sigma();

    printf("\n--- L5: Control Charts ---\n");
    test_xbar_chart_basic();

    printf("\n--- Boundary Conditions ---\n");
    test_cp_zero_sigma();
    test_cp_inverted_specs();
    test_oc_curve_invalid_inputs();
    test_null_pointer_guards();

    printf("\n--- Miscellaneous ---\n");
    test_autocorrelation();
    test_milstd1916();

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);

    return (tests_failed > 0) ? 1 : 0;
}
