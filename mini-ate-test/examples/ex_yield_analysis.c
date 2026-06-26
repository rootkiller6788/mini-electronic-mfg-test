/**
 * ex_yield_analysis.c — Yield Analysis and Wafer Map Example
 *
 * Demonstrates yield modeling, wafer map analysis,
 * GDBN outlier detection, Pareto failure analysis,
 * and yield ramp prediction.
 *
 * This example models a semiconductor foundry (e.g., TSMC, Samsung)
 * producing automotive-grade SoCs with target DPM < 10.
 *
 * Application (L7): Foundry yield ramp for advanced nodes (5nm, 3nm)
 * used by Tesla (FSD chip), Apple (A-series), Qualcomm (Snapdragon),
 * and automotive suppliers for ISO 26262 functional safety.
 */
#include "ate_yield.h"
#include "ate_core.h"
#include "ate_fault.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("============================================\n");
    printf("  Semiconductor Yield Analysis Example\n");
    printf("  Automotive SoC — 5nm FinFET Process\n");
    printf("============================================\n\n");

    /* === Process Parameters === */
    double d0_logic = 0.05;   /* 0.05 defects/cm² (mature 5nm) */
    double d0_memory = 0.03;  /* memory has lower D0 due to regularity */
    double area_total = 0.85; /* 85 mm² = 0.85 cm² */
    double area_repairable = 0.15; /* 15 mm² repairable memory */

    printf("Process: 5nm FinFET\n");
    printf("Die area: %.2f cm² (%.0f mm²)\n", area_total, area_total * 100);
    printf("Defect density (logic):  %.3f /cm²\n", d0_logic);
    printf("Defect density (memory): %.3f /cm²\n", d0_memory);
    printf("Repairable memory area: %.2f cm²\n\n", area_repairable);

    /* === Yield Model Comparison === */
    printf("--- Yield Model Comparison ---\n");
    printf("%-25s %10s\n", "Model", "Yield");
    printf("---------------------------------------\n");

    double y_poisson = ate_yield_poisson(d0_logic, area_total);
    double y_seeds   = ate_yield_seeds(d0_logic, area_total);
    double y_murphy  = ate_yield_murphy(d0_logic, area_total);
    double y_nb2     = ate_yield_negative_binomial(d0_logic, area_total, 2.0);
    double y_nb5     = ate_yield_negative_binomial(d0_logic, area_total, 5.0);

    printf("%-25s %9.2f%%\n", "Poisson", y_poisson * 100.0);
    printf("%-25s %9.2f%%\n", "Seeds", y_seeds * 100.0);
    printf("%-25s %9.2f%%\n", "Murphy", y_murphy * 100.0);
    printf("%-25s %9.2f%%\n", "NegBinomial (α=2)", y_nb2 * 100.0);
    printf("%-25s %9.2f%%\n", "NegBinomial (α=5)", y_nb5 * 100.0);

    /* === Redundant Memory Repair === */
    printf("\n--- Redundant Memory Repair ---\n");
    double lambda_mem = d0_memory * area_repairable;
    printf("Expected memory faults: %.3f\n", lambda_mem);

    uint32_t spares[] = {0, 1, 2, 4, 8};
    printf("%-10s %10s\n", "Spares", "Post-Repair Yield");
    printf("---------------------------------------\n");
    for (int i = 0; i < 5; i++) {
        double y_repair = ate_yield_redundant_repair(lambda_mem, spares[i]);
        printf("%-10u %9.4f%%\n", spares[i], y_repair * 100.0);
    }

    /* === Wafer Map Analysis === */
    printf("\n--- Wafer Map Analysis (10×10 grid) ---\n");

    /* Simulated wafer map: 1=pass, 0=fail */
    int wafer_map[100] = {
        1,1,1,1,1,1,1,1,1,1,
        1,1,1,0,1,1,1,1,1,1,
        1,1,1,1,1,0,1,1,1,1,
        1,0,1,1,1,1,0,1,1,1,
        1,1,1,1,1,1,1,1,1,1,
        1,1,0,1,1,1,1,0,1,1,
        1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,0,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1
    };

    int good = 0, bad = 0;
    for (int i = 0; i < 100; i++) {
        if (wafer_map[i]) good++; else bad++;
    }
    printf("Good dice: %d, Bad dice: %d, Wafer yield: %.1f%%\n",
           good, bad, (double)good / 10.0);

    /* GDBN analysis for die (3,2) which is near bad dice */
    double gdbn = ate_yield_gdbn_score(wafer_map, 10, 10, 2, 3);
    printf("\nGDBN analysis for die(2,3):\n");
    printf("  Neighborhood fail rate: %.1f%%\n", gdbn * 100.0);
    if (gdbn > 0.375) {  /* > 3 of 8 bad */
        printf("  WARNING: High GDBN score → potential latent defect!\n");
        printf("  ACTION: Suppress this die per AEC-Q100 GDBN rule.\n");
    }

    /* Edge die detection */
    printf("\nEdge die detection (wafer center at 5,5, radius 5):\n");
    int edge_count = 0;
    for (uint32_t y = 0; y < 10; y++) {
        for (uint32_t x = 0; x < 10; x++) {
            if (ate_yield_is_edge_die(x, y, 5.0, 5.0, 5.0)) {
                edge_count++;
            }
        }
    }
    printf("  Edge dice: %d (typically discarded)\n", edge_count);

    /* === Pareto Failure Analysis === */
    printf("\n--- Pareto Failure Analysis ---\n");
    uint32_t fail_counts[] = {50, 30, 10, 5, 3, 2};
    const char *fail_names[] = {
        "Metal bridge shorts",
        "Gate oxide pinholes",
        "Contact opens",
        "Via resistance high",
        "STI divot",
        "CMP dishing"
    };
    size_t n_top;
    ate_yield_pareto_analysis(fail_counts, fail_names, 6, 80.0, &n_top);
    printf("Top %zu categories account for 80%% of failures:\n", n_top);

    /* Sort manually for display */
    int order[6] = {0, 1, 2, 3, 4, 5};
    for (int i = 0; i < 6; i++) {
        for (int j = i + 1; j < 6; j++) {
            if (fail_counts[order[i]] < fail_counts[order[j]]) {
                int t = order[i]; order[i] = order[j]; order[j] = t;
            }
        }
    }
    /* Display ranked failure causes */
    uint32_t total_fails = 0;
    for (int i = 0; i < 6; i++) total_fails += fail_counts[i];
    uint32_t cum = 0;
    for (int i = 0; i < 6; i++) {
        cum += fail_counts[order[i]];
        printf("  %d. %-25s: %u (%.1f%%)\n",
               i+1, fail_names[order[i]],
               fail_counts[order[i]],
               (double)cum / (double)total_fails * 100.0);
    }

    /* === Yield Ramp Prediction === */
    printf("\n--- Yield Ramp Prediction ---\n");
    printf("Learning time constant: τ = 60 days (new 5nm node)\n");
    printf("Initial yield: 32.0%%, Mature yield: 95.0%%\n\n");

    double t_points[] = {0, 30, 60, 90, 120, 180, 365};
    printf("%-10s %10s %12s\n", "Day", "Yield", "DPM");
    printf("---------------------------------------\n");
    for (int i = 0; i < 7; i++) {
        double y = ate_yield_ramp_curve(t_points[i], 0.32, 0.95, 60.0);
        double dpm = (1.0 - y) * 1e6;
        printf("%-10.0f %9.2f%% %11.0f\n", t_points[i], y * 100.0, dpm);
    }

    /* === Minimum Fault Coverage for DPM Target === */
    printf("\n--- DPM vs Fault Coverage (Williams-Brown) ---\n");
    double yield_base = 0.90;
    printf("Base yield: %.0f%%\n", yield_base * 100.0);
    printf("%-10s %15s\n", "Target DPM", "Min Fault Coverage");
    printf("---------------------------------------\n");

    double dpm_targets[] = {1000, 500, 100, 50, 10, 1};
    for (int i = 0; i < 6; i++) {
        double dl = dpm_targets[i] / 1e6;
        double fc = ate_fault_min_coverage_for_dpm(yield_base, dl);
        printf("%-10.0f %14.4f%%\n", dpm_targets[i], fc * 100.0);
    }

    printf("\n============================================\n");
    printf("  Yield Analysis Complete\n");
    printf("============================================\n");
    return 0;
}
