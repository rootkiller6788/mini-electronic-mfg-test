/**
 * example_grr_study.c - Gage R&R Study for Electronics Measurement
 *
 * Demonstrates L6 (Canonical Problems) and L7 (Application):
 * Measurement System Analysis for a digital multimeter measuring
 * voltage on PCB test points.
 *
 * Scenario: An automotive electronics plant uses digital multimeters
 * to measure voltage at key test points. A Gage R&R study is conducted
 * with 10 parts, 3 operators, 3 replicates to assess measurement
 * system adequacy for the 5.0V +/- 0.1V specification.
 *
 * Reference: AIAG MSA 4th Edition (2010)
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "quality_control.h"
#include "gage_rr.h"

int main(void)
{
    printf("=== Gage R&R Study: DMM Voltage Measurement ===\n\n");

    int num_parts     = 10;
    int num_operators = 3;
    int num_trials    = 3;

    /* Part reference values (true voltage in volts) */
    double ref_values[10] = {
        4.850, 4.880, 4.910, 4.940, 4.970,
        5.000, 5.030, 5.060, 5.090, 5.120
    };

    /* Tolerance: +/-0.1V -> 0.2V total */
    double tolerance = 0.2;
    double usl = 5.10, lsl = 4.90;

    /* ─── Initialize Gage R&R Study ─── */
    qc_grr_study_t study;
    memset(&study, 0, sizeof(study));

    if (qc_grr_study_init(&study, QC_GRR_CROSSED,
                          num_parts, num_operators, num_trials) != 0) {
        printf("ERROR: Study initialization failed.\n");
        return 1;
    }

    study.tolerance = tolerance;

    /* ─── Add simulated measurements ───
     * Simulate real-world measurement noise:
     *   Operator 1: very consistent (experienced)
     *   Operator 2: slight bias +0.005V
     *   Operator 3: more variation (new operator)
     *   Trial-to-trial: ~0.002V repeatability
     */
    for (int p = 0; p < num_parts; p++) {
        for (int o = 0; o < num_operators; o++) {
            for (int r = 0; r < num_trials; r++) {
                double meas = ref_values[p];

                /* Operator bias */
                if (o == 1) meas += 0.005;  /* Operator 2 reads high */
                if (o == 2) meas -= 0.003;  /* Operator 3 reads low */

                /* Trial noise (repeatability) */
                if (o == 0) meas += (r - 1) * 0.001;
                if (o == 1) meas += (r - 1) * 0.0015;
                if (o == 2) meas += (r - 1) * 0.003;  /* More variation */

                /* Random noise component (simulated with deterministic offset) */
                meas += (p + o + r) * 0.0005;

                qc_grr_add_trial(&study, p, o, r, meas, ref_values[p]);
            }
        }
    }

    /* ─── Analyze using three methods ─── */
    qc_grr_result_t result_range, result_xbar_r, result_anova;

    printf("--- Method 1: Range Method (Quick) ---\n");
    if (qc_grr_range_method(&study, &result_range) == 0) {
        printf("EV (Repeatability):       %.6f V\n", result_range.ev);
        printf("PV (Part Variation):      %.6f V\n", result_range.pv);
        printf("%%GR&R (of Tolerance):     %.2f%%\n", result_range.grr_pct_tolerance);
        printf("NDC:                      %.2f\n", result_range.ndc);
    }

    printf("\n--- Method 2: X-bar & R Method (Traditional AIAG) ---\n");
    if (qc_grr_xbar_r_method(&study, &result_xbar_r) == 0) {
        printf("EV (Repeatability):       %.6f V\n", result_xbar_r.ev);
        printf("AV (Reproducibility):     %.6f V\n", result_xbar_r.av);
        printf("PV (Part Variation):      %.6f V\n", result_xbar_r.pv);
        printf("%%EV (of Total Var):       %.2f%%\n", result_xbar_r.ev_pct);
        printf("%%AV (of Total Var):       %.2f%%\n", result_xbar_r.av_pct);
        printf("%%PV (of Total Var):       %.2f%%\n", result_xbar_r.pv_pct);
        printf("%%GR&R (of Tolerance):     %.2f%%\n", result_xbar_r.grr_pct_tolerance);
        printf("%%GR&R (of Total Var):     %.2f%%\n", result_xbar_r.grr_pct_total);
        printf("NDC:                      %.2f\n", result_xbar_r.ndc);
        printf("Discrimination Ratio:     %.2f\n", qc_grr_discrimination_ratio(&result_xbar_r));
    }

    printf("\n--- Method 3: ANOVA Method (Preferred) ---\n");
    if (qc_grr_anova_method(&study, &result_anova) == 0) {
        printf("EV (Repeatability):       %.6f V\n", result_anova.ev);
        printf("AV (Reproducibility):     %.6f V\n", result_anova.av);
        printf("IV (Interaction):         %.6f V\n", result_anova.iv);
        printf("PV (Part Variation):      %.6f V\n", result_anova.pv);
        printf("%%EV (of Total Var):       %.2f%%\n", result_anova.ev_pct);
        printf("%%AV (of Total Var):       %.2f%%\n", result_anova.av_pct);
        printf("%%PV (of Total Var):       %.2f%%\n", result_anova.pv_pct);
        printf("%%GR&R (of Tolerance):     %.2f%%\n", result_anova.grr_pct_tolerance);
        printf("%%GR&R (of Total Var):     %.2f%%\n", result_anova.grr_pct_total);
        printf("NDC:                      %.2f\n", result_anova.ndc);
        printf("Discrimination Ratio:     %.2f\n", qc_grr_discrimination_ratio(&result_anova));
    }

    /* ─── Bias Analysis ─── */
    printf("\n--- Bias Analysis ---\n");
    double bias, bias_pct, p_value;
    if (qc_grr_bias_analysis(&study, &bias, &bias_pct, &p_value) == 0) {
        printf("Average Bias:             %.6f V\n", bias);
        printf("Bias %% of Tolerance:      %.2f%%\n", bias_pct);
        printf("p-value (H0: bias=0):     %.4f\n", p_value);
        printf("Bias significant?         %s\n", p_value < 0.05 ? "Yes (p<0.05)" : "No");
    }

    /* ─── Acceptance Decision ─── */
    printf("\n--- Final Acceptance Decision ---\n");
    int acceptance;
    const char *recommendation;
    if (qc_grr_acceptance(&result_anova, &acceptance, &recommendation) == 0) {
        const char *status[] = {"ACCEPTABLE", "MARGINAL", "UNACCEPTABLE"};
        printf("Decision: %s\n", status[acceptance]);
        printf("Recommendation: %s\n", recommendation);
    }

    /* ─── Summary ─── */
    printf("\n--- Measurement System Summary ---\n");
    printf("Application:     PCB voltage testing\n");
    printf("Specification:   %.2fV +/- %.2fV\n", (usl+lsl)/2.0, (usl-lsl)/2.0);
    printf("Tolerance:       %.3f V\n", tolerance);
    printf("Parts:           %d\n", num_parts);
    printf("Operators:       %d\n", num_operators);
    printf("Replicates:      %d\n", num_trials);
    printf("Total trials:    %d\n", study.total_trials);

    /* AIAG acceptance criteria */
    printf("\n--- AIAG Criteria Summary ---\n");
    printf("%%GR&R <= 10%%:  ACCEPTABLE\n");
    printf("%%GR&R 10-30%%:  MARGINAL (OK if cost/importance justify)\n");
    printf("%%GR&R  >= 30%%: UNACCEPTABLE (improve measurement system)\n");

    qc_grr_study_free(&study);

    printf("\n=== Gage R&R Study Complete ===\n");
    return 0;
}
