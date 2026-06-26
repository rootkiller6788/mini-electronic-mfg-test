/**
 * example_system_rbd.c — System Reliability from RBD Analysis
 *
 * L6 Canonical Problem: Compute system reliability for an automotive
 * ECU (Electronic Control Unit) using Reliability Block Diagrams.
 *
 * Models a realistic ECU architecture with:
 *   - Power supply (series: regulator + capacitor + inductor)
 *   - Microcontroller + watchdog (parallel redundancy)
 *   - CAN transceiver (series with MCU)
 *   - Sensor interfaces (k-out-of-n: 2 of 3 for safety)
 *
 * ISO 26262 ASIL context: safety-critical automotive electronics
 * must demonstrate system-level reliability targets.
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "rbd.h"
#include "reliability.h"

int main(void)
{
    printf("=== System Reliability: Automotive ECU RBD ===\n\n");

    /* Define mission profile */
    double t_mission = 10.0 * 365.25 * 24.0;  /* 10 years in hours */
    printf("Mission profile: %.0f hours (10 years, 24/7 operation)\n\n",
           t_mission);

    /* ========================================
     * Subsystem 1: Power Supply (Series)
     * ======================================== */
    printf("--- Subsystem 1: Power Supply (Series) ---\n");

    /* Components with failure rates (FIT) per MIL-HDBK-217F / AEC-Q100 */
    /* λ values converted to reliability at t_mission via exponential model */

    /* Voltage regulator: λ = 50 FIT → R = exp(-50e-9 * t_mission) */
    double lambda_reg = 50.0e-9;
    double R_reg = reliability_exponential(lambda_reg, t_mission);

    /* Capacitor (electrolytic, wearout): λ = 20 FIT + wearout */
    double lambda_cap = 20.0e-9;
    double R_cap = reliability_exponential(lambda_cap, t_mission);

    /* TVS diode: λ = 5 FIT */
    double lambda_tvs = 5.0e-9;
    double R_tvs = reliability_exponential(lambda_tvs, t_mission);

    double ps_components[] = {R_reg, R_cap, R_tvs};
    double R_ps = rbd_series_reliability(ps_components, 3);

    printf("  Regulator:    R = %.6f (λ = %.0f FIT)\n",
           R_reg, lambda_reg * 1e9);
    printf("  Capacitor:    R = %.6f (λ = %.0f FIT)\n",
           R_cap, lambda_cap * 1e9);
    printf("  TVS Diode:    R = %.6f (λ = %.0f FIT)\n",
           R_tvs, lambda_tvs * 1e9);
    printf("  Power Supply: R = %.6f (F = %.4f%%)\n\n",
           R_ps, (1.0 - R_ps) * 100.0);

    /* ========================================
     * Subsystem 2: MCU + Watchdog (Parallel)
     * ======================================== */
    printf("--- Subsystem 2: MCU + Watchdog (Parallel Redundancy) ---\n");

    /* Main MCU: λ = 100 FIT */
    double lambda_mcu = 100.0e-9;
    double R_mcu = reliability_exponential(lambda_mcu, t_mission);

    /* External watchdog MCU: λ = 60 FIT (simpler chip) */
    double lambda_wdog = 60.0e-9;
    double R_wdog = reliability_exponential(lambda_wdog, t_mission);

    double mcu_components[] = {R_mcu, R_wdog};
    double R_mcu_sys = rbd_parallel_reliability(mcu_components, 2);

    printf("  Main MCU:      R = %.6f (λ = %.0f FIT)\n",
           R_mcu, lambda_mcu * 1e9);
    printf("  Watchdog MCU:  R = %.6f (λ = %.0f FIT)\n",
           R_wdog, lambda_wdog * 1e9);
    printf("  MCU Subsystem: R = %.6f (F = %.6f%%)\n",
           R_mcu_sys, (1.0 - R_mcu_sys) * 100.0);
    printf("  Improvement over single MCU: %.4f%% failure reduction\n\n",
           ((1.0 - R_mcu) - (1.0 - R_mcu_sys)) / (1.0 - R_mcu) * 100.0);

    /* ========================================
     * Subsystem 3: Sensor Interface (2-of-3)
     * ======================================== */
    printf("--- Subsystem 3: Sensor Interface (2-of-3 Voting) ---\n");

    /* Three redundant sensor channels */
    double lambda_sens = 80.0e-9;  /* 80 FIT per channel */
    double R_sens = reliability_exponential(lambda_sens, t_mission);

    double sens_comp[] = {R_sens, R_sens, R_sens};
    double R_sens_sys = rbd_k_of_n_reliability(sens_comp, 3, 2);

    printf("  Per Channel:   R = %.6f (λ = %.0f FIT)\n",
           R_sens, lambda_sens * 1e9);
    printf("  2-of-3 System: R = %.6f (F = %.6f%%)\n",
           R_sens_sys, (1.0 - R_sens_sys) * 100.0);
    printf("  Single channel F / 2-of-3 F = %.1f× improvement\n\n",
           (1.0 - R_sens) / (1.0 - R_sens_sys));

    /* ========================================
     * Top-Level: Series of Subsystems
     * ======================================== */
    printf("--- Top-Level System (Series of Subsystems) ---\n");

    /* Also include CAN transceiver */
    double lambda_can = 30.0e-9;
    double R_can = reliability_exponential(lambda_can, t_mission);

    printf("  CAN Transceiver: R = %.6f (λ = %.0f FIT)\n",
           R_can, lambda_can * 1e9);

    double system_blocks[] = {R_ps, R_mcu_sys, R_can, R_sens_sys};
    double R_system = rbd_series_reliability(system_blocks, 4);

    printf("\n");
    printf("  ========================================\n");
    printf("  SYSTEM RELIABILITY (10-year mission)\n");
    printf("  ========================================\n");
    printf("  R_system = %.6f\n", R_system);
    printf("  F_system = %.6f (%.4f%%)\n",
           1.0 - R_system, (1.0 - R_system) * 100.0);
    printf("\n");

    /* System-level failure rate (assuming exponential system) */
    double lambda_system = -log(R_system) / t_mission;
    printf("  λ_system = %.2f FIT\n", lambda_system * 1e9);
    printf("  MTBF_system = %.0f hours (%.1f years)\n",
           1.0 / lambda_system, 1.0 / (lambda_system * 365.25 * 24.0));

    /* ========================================
     * Birnbaum Importance Analysis
     * ======================================== */
    printf("\n--- Birnbaum Importance Analysis ---\n");

    rbd_block_t ecu_blocks[] = {
        {"Power_Supply",       R_ps,      75.0e-9, RBD_CONFIG_COUNT, 0, 0},
        {"MCU_Subsystem",      R_mcu_sys, 100.0e-9, RBD_CONFIG_COUNT, 0, 0},
        {"CAN_Transceiver",    R_can,     30.0e-9, RBD_CONFIG_COUNT, 0, 0},
        {"Sensor_Interface",   R_sens_sys, 80.0e-9, RBD_CONFIG_COUNT, 0, 0}
    };

    rbd_system_t ecu_system = {
        .system_name = "Automotive_ECU",
        .root_config = RBD_SERIES,
        .blocks = ecu_blocks,
        .n_blocks = 4
    };

    size_t n_imp;
    double *imp_values;
    size_t *imp_indices;

    int rc = rbd_birnbaum_importance(&ecu_system, &n_imp,
                                      &imp_values, &imp_indices);
    if (rc == 0) {
        printf("  Component               Birnbaum Importance\n");
        printf("  ---------               -------------------\n");
        for (size_t i = 0; i < n_imp; i++) {
            printf("  %-22s %.6f\n",
                   ecu_blocks[imp_indices[i]].name, imp_values[i]);
        }

        /* Recommend improvement: component with (1-R_i)·I_B(i) largest */
        double max_improvement = 0.0;
        size_t max_idx = 0;
        for (size_t i = 0; i < n_imp; i++) {
            double potential = imp_values[i] *
                               (1.0 - ecu_blocks[i].reliability);
            if (potential > max_improvement) {
                max_improvement = potential;
                max_idx = i;
            }
        }
        printf("\n  *** Reliability improvement priority: %s ***\n",
               ecu_blocks[max_idx].name);
        printf("      Potential ΔR = %.6f (if component made perfect)\n",
               max_improvement);

        free(imp_values);
        free(imp_indices);
    }

    printf("\n=== RBD Analysis Complete ===\n");

    /* ========================================
     * Redundancy Optimization
     * ======================================== */
    printf("\n--- Redundancy Optimization: CAN Transceiver ---\n");
    printf("  Target system reliability contribution from CAN: 0.9999\n");

    size_t n_opt;
    double total_cost;
    rc = rbd_redundancy_optimization(0.9999, R_can, 1.0, &n_opt, &total_cost);
    if (rc == 0) {
        printf("  Optimal parallel CAN transceivers: %zu\n", n_opt);
        double R_can_parallel_arr[3];
        for (size_t i = 0; i < n_opt; i++) R_can_parallel_arr[i] = R_can;
        double R_can_opt = rbd_parallel_reliability(R_can_parallel_arr, n_opt);
        printf("  Achieved reliability: %.6f\n", R_can_opt);
    }

    return 0;
}
