/**
 * test_ate_yield.c — Tests for Yield Analysis
 */
#include "ate_yield.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void test_poisson(void) {
    double y = ate_yield_poisson(0.5, 1.0);
    double expected = exp(-0.5);
    assert(fabs(y - expected) < 1e-10);
    printf("  PASS: poisson_yield (%.6f)\n", y);
}

static void test_seeds(void) {
    double y = ate_yield_seeds(0.5, 1.0);
    double expected = 1.0 / 1.5;
    assert(fabs(y - expected) < 1e-10);
    printf("  PASS: seeds_yield (%.6f)\n", y);
}

static void test_murphy(void) {
    double y = ate_yield_murphy(0.5, 1.0);
    /* Y = (1 - exp(-0.5)) / 0.5 */
    double expected = (1.0 - exp(-0.5)) / 0.5;
    assert(fabs(y - expected) < 1e-10);
    printf("  PASS: murphy_yield (%.6f)\n", y);
}

static void test_neg_binomial(void) {
    double y = ate_yield_negative_binomial(0.5, 1.0, 2.0);
    double expected = pow(1.0 + 0.25, -2.0);
    assert(fabs(y - expected) < 1e-10);
    printf("  PASS: neg_binomial_yield (%.6f)\n", y);
}

static void test_effective_d0(void) {
    double d0 = ate_yield_effective_d0(exp(-0.5), 1.0);
    assert(fabs(d0 - 0.5) < 1e-6);
    printf("  PASS: effective_d0 (%.6f)\n", d0);
}

static void test_redundant_repair(void) {
    double y = ate_yield_redundant_repair(1.0, 2);
    /* P(0)+P(1)+P(2) for λ=1: e⁻¹(1+1+1/2)=2.5/e≈0.9197 */
    assert(y > 0.9 && y < 0.95);
    printf("  PASS: redundant_repair (%.4f)\n", y);
}

static void test_cumulative(void) {
    double steps[] = {0.95, 0.98, 0.99};
    double y = ate_yield_cumulative(steps, 3);
    double expected = 0.95 * 0.98 * 0.99;
    assert(fabs(y - expected) < 1e-10);
    printf("  PASS: cumulative_yield (%.6f)\n", y);
}

static void test_gdbn(void) {
    int grid[25] = {1,1,1,1,1, 1,0,0,0,1, 1,0,1,0,1, 1,0,0,0,1, 1,1,1,1,1};
    double score = ate_yield_gdbn_score(grid, 5, 5, 2, 2);
    assert(score > 0.5); /* surrounded by 7 bad neighbors → score > 0.5 */
    printf("  PASS: gdbn_score (%.2f)\n", score);
}

static void test_edge_die(void) {
    assert(ate_yield_is_edge_die(0, 0, 5.0, 5.0, 5.0));
    assert(!ate_yield_is_edge_die(5, 5, 5.0, 5.0, 5.0));
    printf("  PASS: edge_die\n");
}

static void test_morans_i(void) {
    double values[] = {1,0,0,0,1,0,0,0,1}; /* three passing dice on diagonal */
    double adj[81] = {0};
    /* Simple 4-neighbor adjacency for 3x3 */
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
            int i = r*3+c;
            if (r>0) adj[i*9+(r-1)*3+c] = 1;
            if (r<2) adj[i*9+(r+1)*3+c] = 1;
            if (c>0) adj[i*9+r*3+(c-1)] = 1;
            if (c<2) adj[i*9+r*3+(c+1)] = 1;
        }
    }
    double mi = ate_yield_morans_i(values, adj, 9);
    assert(mi > -1.0 && mi < 1.0); /* within Moran's I range [-1,1] */
    (void)mi;
    printf("  PASS: morans_i (%.4f)\n", mi);
}

static void test_pareto(void) {
    uint32_t counts[] = {50, 30, 15, 5};
    const char *names[] = {"open", "short", "param", "speed"};
    size_t n_top;
    ate_yield_pareto_analysis(counts, names, 4, 80.0, &n_top);
    assert(n_top >= 2); /* 50+30=80% met by top 2 */
    printf("  PASS: pareto_analysis (%zu top contributors)\n", n_top);
}

static void test_dppm_to_yield(void) {
    double y = ate_yield_dppm_to_yield(500.0);
    assert(fabs(y - 0.9995) < 1e-10);
    printf("  PASS: dppm_to_yield\n");
}

static void test_ramp_curve(void) {
    double y0 = ate_yield_ramp_curve(0, 0.6, 0.95, 30.0);
    assert(fabs(y0 - 0.6) < 0.01);
    double y_inf = ate_yield_ramp_curve(365, 0.6, 0.95, 30.0);
    assert(y_inf > y0 && y_inf <= 0.95);
    printf("  PASS: ramp_curve (t=0:%.4f, t=365:%.4f)\n", y0, y_inf);
}

static void test_sbl_limits(void) {
    double values[] = {1.0, 1.01, 0.99, 1.02, 0.98, 1.0, 1.01};
    double lower, upper, median, sigma;
    ate_yield_sbl_limits(values, 7, 6.0, &lower, &upper, &median, &sigma);
    assert(lower < median && upper > median);
    printf("  PASS: sbl_limits (median=%.4f, sigma=%.4f)\n", median, sigma);
}

int main(void) {
    printf("=== test_ate_yield ===\n");
    test_poisson();
    test_seeds();
    test_murphy();
    test_neg_binomial();
    test_effective_d0();
    test_redundant_repair();
    test_cumulative();
    test_gdbn();
    test_edge_die();
    test_morans_i();
    test_pareto();
    test_dppm_to_yield();
    test_ramp_curve();
    test_sbl_limits();
    printf("=== All tests passed ===\n");
    return 0;
}
