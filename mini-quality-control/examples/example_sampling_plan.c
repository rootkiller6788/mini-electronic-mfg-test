/**
 * example_sampling_plan.c - Acceptance Sampling Plan Design
 *
 * Demonstrates L6 (Canonical Problems): Design and evaluation of
 * acceptance sampling plans for incoming components inspection.
 *
 * Scenario: An automotive ECU manufacturer receives 10,000 resistors
 * per lot. They want a single sampling plan with AQL=1%, LTPD=5%,
 * alpha=5%, beta=10%. We design the plan, evaluate its OC curve,
 * and compute AOQL.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "quality_control.h"
#include "sampling_plans.h"

int main(void)
{
    printf("=== Acceptance Sampling Plan: ECU Resistor Incoming Inspection ===\n\n");

    /* Design parameters */
    double aql  = 0.01;   /* 1% AQL */
    double ltpd = 0.05;   /* 5% LTPD */
    double alpha = 0.05;  /* 5% producer's risk */
    double beta  = 0.10;  /* 10% consumer's risk */
    int lot_size = 10000;

    /* ─── Design Single Sampling Plan ─── */
    qc_sampling_plan_t plan;
    memset(&plan, 0, sizeof(plan));

    printf("Designing single sampling plan:\n");
    printf("  AQL  = %.1f%%\n", aql * 100.0);
    printf("  LTPD = %.1f%%\n", ltpd * 100.0);
    printf("  alpha = %.0f%%, beta = %.0f%%\n", alpha * 100.0, beta * 100.0);
    printf("  Lot size N = %d\n\n", lot_size);

    if (qc_design_single_plan(&plan, aql, ltpd, alpha, beta, lot_size) != 0) {
        printf("ERROR: Could not design a valid plan.\n");
        return 1;
    }

    printf("--- Plan Parameters ---\n");
    printf("Sample size n:         %d\n", plan.sample_size_n1);
    printf("Acceptance number Ac:  %d\n", plan.accept_num_c1);
    printf("Rejection number Re:   %d\n", plan.reject_num_r1);
    printf("AOQL:                  %.4f%%\n", plan.aoql * 100.0);

    /* ─── OC Curve Points ─── */
    printf("\n--- Operating Characteristic (OC) Curve ---\n");
    printf("  p(%%)    Pa\n");
    printf("  ------  ------\n");

    double p_vals[] = {0.001, 0.005, 0.01, 0.02, 0.03, 0.04, 0.05, 0.07, 0.10};
    int np = sizeof(p_vals) / sizeof(p_vals[0]);

    for (int i = 0; i < np; i++) {
        double pa = qc_oc_curve(plan.sample_size_n1, plan.accept_num_c1,
                                p_vals[i], 0, lot_size);
        printf("  %.2f   %.4f", p_vals[i] * 100.0, pa);
        if (fabs(p_vals[i] - aql) < 0.001)
            printf("  <-- AQL point (Pa >= %.0f%% required)", (1.0 - alpha) * 100.0);
        if (fabs(p_vals[i] - ltpd) < 0.001)
            printf("  <-- LTPD point (Pa <= %.0f%% required)", beta * 100.0);
        printf("\n");
    }

    /* Verify AQL and LTPD constraints */
    double pa_aql  = qc_oc_curve(plan.sample_size_n1, plan.accept_num_c1, aql, 0, lot_size);
    double pa_ltpd = qc_oc_curve(plan.sample_size_n1, plan.accept_num_c1, ltpd, 0, lot_size);

    printf("\n--- Constraint Verification ---\n");
    printf("Pa(AQL=1%%)  = %.4f  (need >= %.4f): %s\n",
           pa_aql, 1.0 - alpha, pa_aql >= 1.0 - alpha ? "PASS" : "FAIL");
    printf("Pa(LTPD=5%%) = %.4f  (need <= %.4f): %s\n",
           pa_ltpd, beta, pa_ltpd <= beta ? "PASS" : "FAIL");

    /* ─── AOQ Analysis ─── */
    printf("\n--- Average Outgoing Quality (AOQ) ---\n");
    printf("After rectifying inspection (rejected lots 100%% inspected):\n");
    printf("  p(%%)    AOQ(%%)\n");
    printf("  ------  -------\n");

    double p_aoq[] = {0.005, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06};
    int n_aoq = sizeof(p_aoq) / sizeof(p_aoq[0]);

    double aoql_found = 0.0;
    for (int i = 0; i < n_aoq; i++) {
        double aoq = qc_aoq(plan.sample_size_n1, plan.accept_num_c1,
                            lot_size, p_aoq[i]);
        printf("  %.2f   %.4f\n", p_aoq[i] * 100.0, aoq * 100.0);
        if (aoq > aoql_found) aoql_found = aoq;
    }
    printf("AOQL (computed):         %.4f%%\n", aoql_found * 100.0);
    printf("AOQL (golden-search):    %.4f%%\n", qc_find_aoql(plan.sample_size_n1, plan.accept_num_c1, lot_size) * 100.0);

    /* ─── ISO 2859 Comparison ─── */
    printf("\n--- ISO 2859-1 / ANSI/ASQ Z1.4 Comparison ---\n");
    int code = qc_iso2859_code_letter(lot_size, 5);
    printf("Lot N=%d, Level II -> Code letter: %c\n", lot_size, 'A' + code);

    int iso_n, iso_ac, iso_re;
    /* Find nearest AQL index (1% -> AQL index 10) */
    if (qc_iso2859_single_normal(code, 10, &iso_n, &iso_ac, &iso_re) == 0) {
        printf("ISO 2859 normal plan: n=%d, Ac=%d, Re=%d\n", iso_n, iso_ac, iso_re);
    }

    /* ─── Lot Inspection Simulation ─── */
    printf("\n--- Lot Inspection Simulation (p=2%%) ---\n");
    qc_lot_result_t result;
    memset(&result, 0, sizeof(result));
    if (qc_inspect_lot(&plan, 0.02, &result) == 0) {
        printf("Sample size:      %d\n", result.sample_size);
        printf("Defectives found: %d (expected)\n", result.defectives_found);
        printf("Acceptance:       %s (Pa=%.4f)\n",
               result.accept ? "ACCEPT" : "REJECT",
               result.prob_acceptance);
    }

    /* ─── ATI Analysis ─── */
    printf("\n--- ATI vs Incoming Quality ---\n");
    double p_ati[] = {0.005, 0.01, 0.02, 0.03, 0.05};
    int n_ati = sizeof(p_ati) / sizeof(p_ati[0]);
    printf("  p(%%)     ATI\n");
    for (int i = 0; i < n_ati; i++) {
        double ati = qc_ati(plan.sample_size_n1, plan.accept_num_c1,
                            lot_size, p_ati[i]);
        printf("  %.2f   %8.1f\n", p_ati[i] * 100.0, ati);
    }

    printf("\n=== Sampling Plan Design Complete ===\n");
    return 0;
}
