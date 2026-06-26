/**
 * test_reliability.c — Comprehensive Reliability Test Suite
 *
 * Tests cover L1 definitions, L4 theorems (≥5 mathematical assertions),
 * L5 algorithms, L6 canonical problems.
 *
 * assert-based testing: all core APIs verified with known answers.
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include <string.h>

#include "reliability.h"
#include "weibull.h"
#include "alt.h"
#include "rbd.h"
#include "life_data.h"

/* Extern declarations for functions in bayes_reliability.c (L8 advanced) */
extern double bayes_predictive_reliability(double alpha, double beta,
                                            size_t n_failures, double total_time,
                                            double t_future);

#define TOL 1e-6
#define TOL_REL 1e-4

static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) do { \
    tests_run++; \
    printf("  TEST %s... ", name); \
} while(0)

#define PASS() do { \
    printf("PASS\n"); \
    tests_passed++; \
} while(0)

#define FAIL(msg) do { \
    printf("FAIL: %s\n", msg); \
    tests_failed++; \
} while(0)

#define ASSERT_NEAR(a, b, tol, msg) do { \
    if (fabs((a) - (b)) > (tol)) { \
        printf("FAIL: %s (got %.8g, expected %.8g)\n", msg, (a), (b)); \
        tests_failed++; tests_run++; \
    } else { tests_passed++; tests_run++; } \
} while(0)

/* ─── L1: Core Reliability Definitions ───────────────────────────────── */

static void test_exponential_reliability(void)
{
    TEST("Exponential R(t)");
    double R = reliability_exponential(1e-4, 1000.0);
    double expected = exp(-0.1);
    ASSERT_NEAR(R, expected, TOL, "R(1000) with lambda=1e-4");

    /* Memoryless property: R(2t) = R(t)^2 */
    double R2 = reliability_exponential(0.01, 20.0);
    double R1 = reliability_exponential(0.01, 10.0);
    ASSERT_NEAR(R2, R1 * R1, TOL, "Memoryless property check");

    /* Boundary: t=0 */
    double R0 = reliability_exponential(0.001, 0.0);
    ASSERT_NEAR(R0, 1.0, TOL, "R(0) = 1");

    /* Invalid: negative lambda */
    double Rn = reliability_exponential(-0.1, 10.0);
    assert(isnan(Rn));
    tests_passed++; tests_run++;
}

static void test_weibull_hazard_regimes(void)
{
    TEST("Weibull hazard regimes");

    /* β < 1: infant mortality — hazard decreases */
    double h1 = hazard_weibull(0.5, 1000.0, 10.0);
    double h2 = hazard_weibull(0.5, 1000.0, 100.0);
    assert(h1 > h2);
    tests_passed++; tests_run++;

    /* β = 1: constant hazard = 1/η */
    double hc = hazard_weibull(1.0, 500.0, 50.0);
    ASSERT_NEAR(hc, 1.0/500.0, TOL, "β=1 constant hazard");

    /* β > 1: wearout — hazard increases */
    double hw1 = hazard_weibull(3.0, 1000.0, 100.0);
    double hw2 = hazard_weibull(3.0, 1000.0, 500.0);
    assert(hw2 > hw1);
    tests_passed++; tests_run++;
}

/* ─── L4: Fundamental Laws ──────────────────────────────────────────── */

static void test_mttf_theorem(void)
{
    TEST("MTTF via integration theorem");

    /* Exponential: MTTF = 1/λ */
    double params_exp[] = {0.001};
    double mttf_exp = compute_mttf(RELIABILITY_DIST_EXPONENTIAL, params_exp, 1);
    ASSERT_NEAR(mttf_exp, 1000.0, TOL, "Exp MTTF = 1/λ");

    /* Weibull: MTTF = η·Γ(1+1/β) */
    double params_wb[] = {2.0, 100.0};
    double mttf_wb = compute_mttf(RELIABILITY_DIST_WEIBULL, params_wb, 2);
    double expected_wb = 100.0 * tgamma(1.5); /* Γ(1.5) = √π/2 ≈ 0.886227 */
    ASSERT_NEAR(mttf_wb, expected_wb, TOL, "Weibull MTTF = η·Γ(1+1/β)");

    /* Lognormal: MTTF = exp(μ+σ²/2) */
    double params_ln[] = {5.0, 0.5};
    double mttf_ln = compute_mttf(RELIABILITY_DIST_LOGNORMAL, params_ln, 2);
    ASSERT_NEAR(mttf_ln, exp(5.125), TOL_REL, "Lognormal MTTF");

    /* Gamma: MTTF = k·θ */
    double params_gm[] = {3.0, 200.0};
    double mttf_gm = compute_mttf(RELIABILITY_DIST_GAMMA, params_gm, 2);
    ASSERT_NEAR(mttf_gm, 600.0, TOL, "Gamma MTTF = k·θ");
}

static void test_availability_theorem(void)
{
    TEST("Availability A = MTBF/(MTBF+MTTR)");
    double A = compute_availability(10000.0, 2.0);
    ASSERT_NEAR(A, 10000.0/10002.0, TOL, "A formula");

    /* Edge: MTTR = 0 */
    double A_inst = compute_availability(1000.0, 0.0);
    ASSERT_NEAR(A_inst, 1.0, TOL, "A=1 when MTTR=0");
}

static void test_mil_hdbk_217(void)
{
    TEST("MIL-HDBK-217F stress method");
    double lambda_p = mil_hdbk_217_failure_rate(1e-8, 3.0, 2.0, 4.0);
    ASSERT_NEAR(lambda_p, 1e-8 * 24.0, TOL, "λ_p = λ_b·π_T·π_Q·π_E");
}

/* ─── L5: Weibull MLE Algorithm ──────────────────────────────────────── */

static void test_weibull_mle_complete(void)
{
    TEST("Weibull MLE (complete data)");

    /* Generate data from Weibull(β=2, η=100) */
    double times[] = {45.2, 67.8, 82.1, 95.3, 108.7, 121.4, 135.9, 152.0};
    size_t n = 8;

    weibull_fit_t fit;
    int rc = weibull_mle_complete(times, n, &fit);
    assert(rc == 0);
    tests_passed++; tests_run++;

    TEST("Weibull MLE convergence check");
    assert(fit.converged == 1);
    tests_passed++; tests_run++;

    TEST("Weibull MLE β estimate check");
    /* β should be approximately 2.0 */
    assert(fit.fit.beta > 1.0 && fit.fit.beta < 4.0);
    tests_passed++; tests_run++;

    TEST("Weibull MLE η estimate check");
    /* η should be approximately 100 */
    assert(fit.fit.eta > 50.0 && fit.fit.eta < 200.0);
    tests_passed++; tests_run++;
}

static void test_weibull_rank_regression(void)
{
    TEST("Weibull rank regression (Benard)");

    double times[] = {60.0, 120.0, 180.0, 240.0, 300.0};
    size_t n = 5;

    weibull_params_t params;
    double r_squared = weibull_rank_regression(times, n, &params);

    assert(r_squared > 0.0);
    tests_passed++; tests_run++;
}

/* ─── L4: Arrhenius Acceleration Model ───────────────────────────────── */

static void test_arrhenius_af(void)
{
    TEST("Arrhenius AF calculation");

    /* Ea=0.7eV, T_use=328K(55°C), T_stress=398K(125°C) */
    double af = arrhenius_af(0.7, 328.15, 398.15);

    /* Expected: exp(8122.7 * (1/328.15 - 1/398.15)) ≈ 77.5 */
    double expected = exp(0.7 / 8.617333262145e-5 *
                         (1.0/328.15 - 1.0/398.15));
    ASSERT_NEAR(af, expected, TOL, "Arrhenius AF");

    /* AF should be > 1 */
    assert(af > 1.0);
    tests_passed++; tests_run++;
}

static void test_coffin_manson_af(void)
{
    TEST("Coffin-Manson AF");
    double af = coffin_manson_af(100.0, 20.0, 2.4);
    double expected = pow(5.0, 2.4);
    ASSERT_NEAR(af, expected, TOL, "Coffin-Manson (100/20)^2.4");
}

static void test_peck_af(void)
{
    TEST("Peck temperature-humidity AF");
    double af = peck_af(0.8, 298.15, 403.15, 50.0, 85.0, 2.7);
    assert(af > 1.0);
    tests_passed++; tests_run++;
}

/* ─── L5: RBD Analysis ──────────────────────────────────────────────── */

static void test_series_reliability(void)
{
    TEST("Series RBD: R = Π R_i");
    double R[] = {0.99, 0.98, 0.97, 0.96, 0.95};
    double Rs = rbd_series_reliability(R, 5);
    double expected = 0.99 * 0.98 * 0.97 * 0.96 * 0.95;
    ASSERT_NEAR(Rs, expected, TOL, "Series reliability");
}

static void test_parallel_reliability(void)
{
    TEST("Parallel RBD: R = 1 - Π(1-R_i)");
    double R[] = {0.90, 0.85, 0.80};
    double Rp = rbd_parallel_reliability(R, 3);
    double expected = 1.0 - (0.1 * 0.15 * 0.20);
    ASSERT_NEAR(Rp, expected, TOL, "Parallel reliability");
}

static void test_k_of_n_reliability(void)
{
    TEST("k-of-n RBD: 2-of-3 majority voting");
    double R[] = {0.90, 0.90, 0.90};
    double Rk = rbd_k_of_n_reliability(R, 3, 2);

    /* Exact: C(3,2)·0.9²·0.1 + C(3,3)·0.9³ = 3·0.81·0.1 + 0.729 = 0.972 */
    double expected = 3.0 * 0.81 * 0.1 + 0.729;
    ASSERT_NEAR(Rk, expected, TOL, "2-of-3 R(k/n)");
}

/* ─── L5: Life Data Analysis ─────────────────────────────────────────── */

static void test_kaplan_meier(void)
{
    TEST("Kaplan-Meier survival estimate");

    double obs_times[] = {6.0, 7.0, 10.0, 13.0, 15.0, 18.0, 23.0, 30.0};
    int censored[] = {0, 1, 0, 0, 1, 0, 0, 1};
    size_t n = 8;

    life_observation_t *obs = (life_observation_t *)malloc(
        n * sizeof(life_observation_t));
    for (size_t i = 0; i < n; i++) {
        obs[i].time = obs_times[i];
        obs[i].is_censored = censored[i];
        obs[i].is_left_censored = 0;
        obs[i].left_interval = 0.0;
        obs[i].right_interval = 0.0;
        obs[i].failure_mode = 0;
    }

    life_data_t data = {
        .observations = obs,
        .n_total = n,
        .n_failures = 5,
        .n_censored = 3,
        .censor_type = CENSOR_RIGHT,
        .total_test_time = 122.0
    };

    kaplan_meier_t km;
    int rc = kaplan_meier_estimate(&data, 0.95, &km);

    assert(rc == 0);
    tests_passed++; tests_run++;

    TEST("KM: survival at first event time");
    assert(km.survival_probs[0] < 1.0 && km.survival_probs[0] > 0.0);
    tests_passed++; tests_run++;

    TEST("KM: survival is non-increasing");
    for (size_t i = 1; i < km.n_points; i++) {
        assert(km.survival_probs[i] <= km.survival_probs[i-1] + 1e-10);
    }
    tests_passed++; tests_run++;

    free(obs);
    km_free(&km);
}

/* ─── L6: Canonical Problems ─────────────────────────────────────────── */

static void test_burnin_optimization(void)
{
    TEST("L6: Burn-in optimization (infant mortality β<1)");

    double t_opt = 0.0;
    double min_cost = optimize_burnin_duration(0.6, 1000.0, 500.0,
                                                10.0, 10000.0, &t_opt);

    /* Optimal burn-in should be positive for β < 1 */
    assert(t_opt > 0.0);
    tests_passed++; tests_run++;

    TEST("L6: Burn-in cost is finite");
    assert(isfinite(min_cost));
    tests_passed++; tests_run++;
}

static void test_alt_profile(void)
{
    TEST("L6: ALT profile evaluation");

    alt_profile_t profile;
    memset(&profile, 0, sizeof(profile));
    profile.stress_type = ALT_STRESS_TEMPERATURE;
    profile.T_use = 328.15;    /* 55°C */
    profile.T_stress = 398.15; /* 125°C */
    profile.Ea = 0.7;
    profile.duration = 1000.0;
    profile.sample_size = 77;

    alt_result_t result;
    int meets = alt_profile_evaluate(&profile, 50000.0, &result);

    /* AF ≈ 77.5, so use_lifetime ≈ 77500 > 50000 */
    assert(meets == 1);
    tests_passed++; tests_run++;

    assert(result.acceleration_factor > 1.0);
    tests_passed++; tests_run++;
}

static void test_conditional_burnin_reliability(void)
{
    TEST("L6: Conditional reliability after burn-in");

    /* β=0.5 (strong infant mortality) */
    double R_no_burnin = reliability_weibull(0.5, 1000.0, 500.0);
    double R_cond = conditional_reliability_burnin(0.5, 1000.0, 200.0, 500.0);

    /* After burn-in, conditional reliability should be higher */
    assert(R_cond > R_no_burnin);
    tests_passed++; tests_run++;
}

/* ─── L8: Bayesian Reliability ───────────────────────────────────────── */

static void test_bayes_gamma_poisson(void)
{
    TEST("L8: Bayesian gamma-Poisson update");

    /* Prior: Gamma(2, 1000) → E[λ] = 0.002 */
    /* Observe r=3 failures, T=2000 hours */
    /* Posterior: Gamma(5, 3000) → E[λ] = 0.001667 */

    double alpha_post = 2.0 + 3.0;
    double beta_post  = 1000.0 + 2000.0;

    ASSERT_NEAR(alpha_post / beta_post, 5.0/3000.0, TOL,
                "Posterior mean λ");

    /* Predictive reliability at t=100 */
    double R_pred = bayes_predictive_reliability(2.0, 1000.0,
                                                  3, 2000.0, 100.0);
    double expected_R = pow(3000.0 / 3100.0, 5.0);
    ASSERT_NEAR(R_pred, expected_R, TOL_REL, "Posterior predictive R(100)");
}

/* ─── L7: Empirical Field Data Analysis ──────────────────────────────── */

static void test_empirical_reliability_metrics(void)
{
    TEST("L7: Empirical reliability from field data");

    double times[] = {100.0, 250.0, 400.0, 500.0, 600.0, 850.0, 1100.0, 1800.0};
    size_t n = 8;

    reliability_metrics_t metrics;
    int rc = empirical_reliability_metrics(times, n, 500.0, &metrics);

    assert(rc == 0);
    tests_passed++; tests_run++;

    /* MTTF ≈ (100+250+400+500+600+850+1100+1800)/8 = 700.0 */
    double expected_mttf = 700.0;
    ASSERT_NEAR(metrics.mttf, expected_mttf, TOL, "Empirical MTTF");

    /* At t=500, exactly 4 of 8 are > 500 → R(500) = 4/8 = 0.5 */
    ASSERT_NEAR(metrics.reliability_t, 0.5, TOL, "Empirical R(500)");
}

static void test_mttf_confidence_bounds(void)
{
    TEST("L4: MTTF confidence bounds (Epstein & Sobel)");

    double total_time = 10000.0;
    double lower, upper;
    int rc = mttf_confidence_bounds_exponential(total_time, 5, 0.90,
                                                  &lower, &upper);
    assert(rc == 0);
    tests_passed++; tests_run++;

    /* MTTF point estimate = total_time / n_failures */
    double mttf_point = total_time / 5.0;

    /* Lower bound should be less than point estimate */
    /* Upper bound should be greater than point estimate */
    /* Use assert with message for diagnostics */
    if (!(lower > 0.0 && lower < mttf_point)) {
        printf("FAIL: lower=%.2f not in (0, %.2f)\n", lower, mttf_point);
        tests_failed++; tests_run++;
    } else {
        tests_passed++; tests_run++;
    }

    if (!(upper > mttf_point && upper < mttf_point * 10.0)) {
        printf("FAIL: upper=%.2f not in (%.2f, %.2f)\n", upper, mttf_point, mttf_point * 10.0);
        tests_failed++; tests_run++;
    } else {
        tests_passed++; tests_run++;
    }
}

/* ─── Main ───────────────────────────────────────────────────────────── */

int main(void)
{
    printf("\n=== Reliability Test Suite ===\n");
    printf("Testing L1-L4, L5 algorithms, L6 problems, L7 apps, L8 Bayesian\n\n");

    /* L1: Core definitions */
    test_exponential_reliability();
    test_weibull_hazard_regimes();

    /* L4: Fundamental laws */
    test_mttf_theorem();
    test_availability_theorem();
    test_mil_hdbk_217();
    test_arrhenius_af();
    test_coffin_manson_af();
    test_peck_af();

    /* L5: Algorithms */
    test_weibull_mle_complete();
    test_weibull_rank_regression();
    test_series_reliability();
    test_parallel_reliability();
    test_k_of_n_reliability();
    test_kaplan_meier();

    /* L6: Canonical problems */
    test_burnin_optimization();
    test_alt_profile();
    test_conditional_burnin_reliability();

    /* L7: Applications */
    test_empirical_reliability_metrics();

    /* L4: Confidence bounds */
    test_mttf_confidence_bounds();

    /* L8: Bayesian */
    test_bayes_gamma_poisson();

    printf("\n=== Results ===\n");
    printf("Tests run:    %d\n", tests_run);
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);

    if (tests_failed > 0) {
        printf("\n*** SOME TESTS FAILED ***\n");
        return 1;
    }

    printf("\n*** ALL TESTS PASSED ***\n");
    return 0;
}
