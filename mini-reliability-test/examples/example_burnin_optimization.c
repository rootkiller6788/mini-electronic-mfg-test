/**
 * example_burnin_optimization.c — Optimal Burn-in Time Calculation
 *
 * L6 Canonical Problem: Determine the optimal burn-in duration for
 * a semiconductor device with infant mortality issues.
 *
 * Burn-in is a screening process where all units are operated at
 * elevated temperature for a period to precipitate early-life
 * failures (infant mortality). The challenge: longer burn-in removes
 * more weak units but costs more and consumes useful life.
 *
 * This example uses the Weibull model for infant mortality (β < 1)
 * and golden-section search to find the cost-minimizing burn-in time.
 *
 * Reference context:
 *   - MIL-STD-883 Method 1015 (Burn-in Test)
 *   - JEDEC JESD22-A108 (Temperature, Bias, and Operating Life)
 *   - AEC-Q100 Rev-H stress test qualification
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "reliability.h"
#include "weibull.h"

int main(void)
{
    printf("=== Burn-in Optimization for Semiconductor Device ===\n\n");

    /* Device parameters (from qualification data) */
    double beta_infant = 0.4;      /* Strong infant mortality */
    double eta_infant  = 200.0;    /* Characteristic life [hours] */
    double t_mission   = 5000.0;   /* Required mission time [hours] */
    double cost_burnin = 0.50;     /* $/hour (equipment, energy, labor) */
    double cost_failure = 5000.0;  /* $ per field failure (warranty, recall) */

    printf("Device Parameters:\n");
    printf("  Weibull β (infant mortality) = %.2f\n", beta_infant);
    printf("  Weibull η (characteristic life) = %.1f hours\n", eta_infant);
    printf("  Mission time                   = %.1f hours (≈%.1f years)\n",
           t_mission, t_mission / (365.25 * 24.0));
    printf("  Burn-in cost                   = $%.2f / hour\n", cost_burnin);
    printf("  Field failure cost             = $%.0f / failure\n\n",
           cost_failure);

    /* Baseline: reliability without burn-in */
    double R_baseline = reliability_weibull(beta_infant, eta_infant,
                                             t_mission);
    printf("Baseline (No Burn-in):\n");
    printf("  R(%.0f hours)  = %.6f\n", t_mission, R_baseline);
    printf("  F(%.0f hours)  = %.6f (%.2f%% failure rate)\n",
           t_mission, 1.0 - R_baseline, (1.0 - R_baseline) * 100.0);
    printf("  Expected failure cost per unit = $%.2f\n\n",
           cost_failure * (1.0 - R_baseline));

    /* Cost analysis for various burn-in durations */
    printf("Burn-in Duration Scan:\n");
    printf("  T_burn[hr]  R_cond      Failures/1000   Cost_test   Cost_field    Total\n");
    printf("  ----------  -------     -------------   ---------   ----------    -----\n");

    double best_T_scan = 0.0;
    double best_cost = INFINITY;

    for (int i = 0; i <= 10; i++) {
        double Tb = i * 50.0;  /* 0 to 500 hours in 50-hour steps */

        double R_cond = conditional_reliability_burnin(
            beta_infant, eta_infant, Tb, t_mission);

        double test_cost = cost_burnin * Tb;
        double field_cost = cost_failure * (1.0 - R_cond);
        double total = test_cost + field_cost;

        printf("  %8.0f    %.6f    %8.1f      $%8.2f  $%9.2f  $%8.2f\n",
               Tb, R_cond,
               (1.0 - R_cond) * 1000.0,
               test_cost, field_cost, total);

        if (total < best_cost) {
            best_cost = total;
            best_T_scan = Tb;
        }
    }

    printf("\n  Best from scan: T=%.0f hr, cost=$%.2f\n\n", best_T_scan, best_cost);

    /* Optimal burn-in via golden-section search */
    double t_opt = 0.0;
    double min_cost = optimize_burnin_duration(beta_infant, eta_infant,
                                                t_mission,
                                                cost_burnin, cost_failure,
                                                &t_opt);

    double R_opt = conditional_reliability_burnin(
        beta_infant, eta_infant, t_opt, t_mission);

    printf("Optimal Burn-in (Golden-Section Search):\n");
    printf("  T_optimal      = %.1f hours (%.1f days)\n",
           t_opt, t_opt / 24.0);
    printf("  Min total cost = $%.2f per unit\n", min_cost);
    printf("  R_cond(T_opt)  = %.6f\n", R_opt);
    printf("  Field failures = %.2f per 100,000 units\n",
           (1.0 - R_opt) * 100000.0);

    /* Compute savings */
    double baseline_cost = cost_failure * (1.0 - R_baseline);
    double savings = baseline_cost - min_cost;
    printf("\n");
    printf("Economic Analysis:\n");
    printf("  Baseline cost (no burn-in):  $%.2f/unit\n", baseline_cost);
    printf("  Optimal burn-in cost:        $%.2f/unit\n", min_cost);
    printf("  Savings per unit:            $%.2f\n", savings);
    printf("  For 100,000 units:           $%.0f saved\n",
           savings * 100000.0);

    /* Check: burn-in provides no benefit for β ≥ 1 */
    printf("\nVerification: Burn-in benefit disappears at β ≥ 1\n");
    for (double beta = 0.8; beta <= 1.4; beta += 0.2) {
        double t_opt_b;
        double cost_b = optimize_burnin_duration(beta, eta_infant,
                                                  t_mission,
                                                  cost_burnin, cost_failure,
                                                  &t_opt_b);
        printf("  β=%.1f: T_opt=%.0f hr, cost=$%.2f%s\n",
               beta, t_opt_b, cost_b,
               (beta >= 1.0) ? " (no benefit)" : "");
    }

    printf("\n=== Burn-in Optimization Complete ===\n");
    return 0;
}
