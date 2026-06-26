/**
 * example_spc_dashboard.c - SPC Dashboard for Electronic PCB Assembly
 *
 * Demonstrates L6 (Canonical Problems): Setup of X-bar and R control charts
 * for monitoring solder paste thickness in a PCB assembly line.
 *
 * Scenario: A PCB manufacturer monitors solder paste thickness (mil)
 * applied by a stencil printer. 25 subgroups of n=5 measurements
 * are collected. We construct X-bar and R charts, compute capability
 * indices, and detect out-of-control conditions.
 *
 * Reference: Montgomery (2020), Chapter 6; IPC-A-610
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "quality_control.h"
#include "spc_control_charts.h"
#include "process_capability.h"

int main(void)
{
    printf("=== SPC Dashboard: PCB Solder Paste Thickness ===\n\n");

    /* Specifications: target 5.0 mil, USL 7.0 mil, LSL 3.0 mil */
    double usl = 7.0, lsl = 3.0, target = 5.0;

    /* 25 subgroups of n=5 measurements (simulated) */
    const double raw_data[25][5] = {
        {5.1,4.9,5.0,5.2,4.8}, {5.3,5.1,5.2,5.0,5.1},
        {4.9,5.0,4.8,5.1,5.0}, {5.0,5.2,5.1,4.9,5.3},
        {5.2,5.0,5.1,5.3,4.9}, {5.1,5.1,5.0,5.0,5.2},
        {5.3,5.2,5.4,5.1,5.3}, {5.0,4.9,5.1,5.0,4.8},
        {5.1,5.2,5.0,4.9,5.1}, {5.2,5.1,5.3,5.0,5.2},
        {5.0,5.1,4.9,5.2,5.0}, {5.1,5.0,5.2,5.1,4.9},
        {5.3,5.1,5.2,5.0,5.1}, {4.9,5.0,5.1,4.8,5.0},
        {5.2,5.3,5.1,5.2,5.0}, {5.0,5.1,4.9,5.0,5.2},
        {5.1,5.0,5.0,5.2,5.1}, {5.2,5.3,5.1,5.2,5.0},
        {5.0,4.9,5.1,5.0,5.3}, {5.1,5.2,5.0,5.1,4.9},
        {5.3,5.1,5.2,5.4,5.0}, {5.0,5.1,4.9,5.2,5.0},
        {5.2,5.0,5.1,5.3,5.1}, {4.9,5.0,5.1,4.8,5.2},
        {5.1,5.2,5.0,5.1,5.3}
    };

    /* Allocate subgroups */
    int num_sub = 25, n_per = 5;
    qc_subgroup_t *groups = qc_subgroups_alloc(num_sub, n_per);
    if (!groups) { printf("Allocation failed\n"); return 1; }

    /* Fill raw data and compute statistics */
    for (int i = 0; i < num_sub; i++) {
        for (int j = 0; j < n_per; j++) {
            groups[i].measurements[j] = raw_data[i][j];
        }
        /* Compute subgroup statistics via qc_compute_subgroups */
        groups[i].subgroup_index = i;
        groups[i].subgroup_size = n_per;

        double sum = 0.0, vmin = raw_data[i][0], vmax = raw_data[i][0];
        for (int j = 0; j < n_per; j++) {
            sum += raw_data[i][j];
            if (raw_data[i][j] < vmin) vmin = raw_data[i][j];
            if (raw_data[i][j] > vmax) vmax = raw_data[i][j];
        }
        groups[i].xbar = sum / n_per;
        groups[i].range = vmax - vmin;

        double sum_sq = 0.0;
        for (int j = 0; j < n_per; j++) {
            double d = raw_data[i][j] - groups[i].xbar;
            sum_sq += d * d;
        }
        groups[i].stddev = sqrt(sum_sq / (n_per - 1));
    }

    /* ─── Build X-bar Chart ─── */
    qc_control_chart_t xbar_chart;
    memset(&xbar_chart, 0, sizeof(xbar_chart));
    xbar_chart.chart_type = QC_CHART_XBAR;
    xbar_chart.max_subgroups = num_sub + 10;
    xbar_chart.subgroups = groups;

    if (qc_xbar_chart_init(&xbar_chart, groups, num_sub, "Solder Paste Thickness") != 0) {
        printf("X-bar chart init failed\n");
        qc_subgroups_free(groups, num_sub);
        return 1;
    }

    printf("--- X-bar Chart ---\n");
    printf("Grand Mean (X-double-bar): %.4f mil\n", xbar_chart.grand_mean);
    printf("R-bar:                     %.4f mil\n", xbar_chart.grand_range);
    printf("UCL: %.4f   CL: %.4f   LCL: %.4f\n",
           xbar_chart.ucl, xbar_chart.cl, xbar_chart.lcl);
    printf("Sigma estimate (within):   %.4f mil\n", xbar_chart.sigma_estimate);

    /* ─── Apply Western Electric Rules ─── */
    qc_apply_western_electric_rules(&xbar_chart);
    printf("\n--- Stability Assessment ---\n");
    printf("Out-of-control violations: %d\n", xbar_chart.total_out_of_control);
    printf("Rule 1 (1pt>3s): %d\n", xbar_chart.violations[QC_RULE_ONE_POINT_BEYOND_3SIGMA]);
    printf("Rule 4 (8pt same side): %d\n", xbar_chart.violations[QC_RULE_EIGHT_CONSECUTIVE_SAME_SIDE]);
    printf("Rule 5 (6pt trend): %d\n", xbar_chart.violations[QC_RULE_SIX_TRENDING]);
    printf("Process STABLE: %s\n", xbar_chart.is_stable ? "Yes" : "No");

    /* ─── Process Capability ─── */
    /* Compute subgroups data for capability analysis */
    const double *meas_ptrs[25];
    int sizes[25];
    for (int i = 0; i < num_sub; i++) {
        meas_ptrs[i] = raw_data[i];
        sizes[i] = n_per;
    }

    qc_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    if (qc_capability_analysis(&cap, meas_ptrs, sizes, num_sub, usl, lsl, target) == 0) {
        printf("\n--- Process Capability ---\n");
        printf("Mean:              %.4f mil\n", cap.mu);
        printf("Cp:  %.4f  (potential)\n", cap.cp);
        printf("Cpk: %.4f  (actual)\n", cap.cpk);
        printf("Pp:  %.4f  (perf. potential)\n", cap.pp);
        printf("Ppk: %.4f  (perf. actual)\n", cap.ppk);
        printf("Cpm: %.4f  (Taguchi)\n", cap.cpm);
        printf("Sigma within:      %.4f\n", cap.sigma_within);
        printf("Sigma overall:     %.4f\n", cap.sigma_overall);
        printf("PPM defective:     %.0f\n", cap.ppm_defective);
        printf("Expected yield:    %.4f%%\n", cap.expected_yield * 100.0);
        printf("Z-bench:           %.2f\n", cap.z_bench);
        printf("Process CAPABLE:   %s (Cpk=%.2f %s 1.33)\n",
               cap.is_capable ? "Yes" : "No",
               cap.cpk, cap.cpk >= 1.33 ? ">=" : "<");
    }

    /* ─── Print subgroup report ─── */
    printf("\n--- Subgroup Detail (first 10) ---\n");
    printf("Sub  Mean    Range  StdDev\n");
    for (int i = 0; i < 10; i++) {
        printf("%3d  %6.3f  %5.3f  %6.4f\n",
               i+1, groups[i].xbar, groups[i].range, groups[i].stddev);
    }

    printf("\n=== SPC Dashboard Complete ===\n");
    printf("Recommendation: ");
    if (cap.cpk >= 1.33) {
        printf("Process is capable. Continue monitoring with SPC.\n");
    } else if (cap.cpk >= 1.0) {
        printf("Process is marginally capable. Investigate centering.\n");
    } else {
        printf("Process is NOT capable. Reduce variation or widen specs.\n");
    }

    qc_subgroups_free(groups, num_sub);
    return 0;
}
