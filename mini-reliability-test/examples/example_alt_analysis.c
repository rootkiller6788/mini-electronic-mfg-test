/**
 * example_alt_analysis.c — ALT Data Analysis: Capacitor Life Projection
 *
 * L6 Canonical Problem: Given accelerated test data from HTOL testing
 * of electrolytic capacitors at 125°C, project lifetime at 55°C use
 * condition using the Arrhenius model and Weibull analysis.
 *
 * This example demonstrates the complete ALT workflow:
 *   1. Fit Weibull distribution to accelerated test data
 *   2. Compute Arrhenius acceleration factor
 *   3. Project B10 life to use conditions
 *   4. Compute confidence bounds
 *
 * Reference context: Automotive ECU capacitor qualification per AEC-Q200.
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "reliability.h"
#include "weibull.h"
#include "alt.h"

int main(void)
{
    printf("=== ALT Data Analysis: Capacitor Life Projection ===\n\n");

    /* Step 1: Accelerated test data (50 capacitors, tested at 125°C to failure) */
    double times_125C[] = {
         480.0,  620.0,  710.0,  780.0,  850.0,
         920.0,  980.0, 1050.0, 1120.0, 1200.0,
        1280.0, 1360.0, 1450.0, 1550.0, 1660.0,
        1780.0, 1920.0, 2080.0, 2280.0, 2560.0
    };
    size_t n = 20;

    printf("Step 1: Fit Weibull to HTOL data at 125°C\n");
    printf("  n = %zu capacitors tested to failure\n", n);

    /* Weibull MLE */
    weibull_fit_t fit;
    int rc = weibull_mle_complete(times_125C, n, &fit);
    if (rc != 0) {
        printf("  ERROR: Weibull MLE failed to converge\n");
        return 1;
    }

    printf("  β (shape)      = %.3f\n", fit.fit.beta);
    printf("  η (scale)      = %.1f hours\n", fit.fit.eta);
    printf("  Log-likelihood = %.2f\n", fit.log_likelihood);
    printf("  AIC            = %.2f\n", fit.aic);

    /* B10 and B1 life at stress */
    double B10_stress = weibull_b_life(&fit.fit, 10.0);
    double B1_stress  = weibull_b_life(&fit.fit, 1.0);
    printf("  B10 life @125°C = %.1f hours (%.1f days)\n",
           B10_stress, B10_stress/24.0);
    printf("  B1 life @125°C  = %.1f hours (%.1f days)\n",
           B1_stress, B1_stress/24.0);

    printf("\n");

    /* Step 2: Arrhenius acceleration factor */
    double Ea = 0.85;  /* eV — typical for electrolytic capacitor wearout */
    double T_use = 55.0 + 273.15;     /* 328.15 K */
    double T_stress = 125.0 + 273.15; /* 398.15 K */

    double AF = arrhenius_af(Ea, T_use, T_stress);
    printf("Step 2: Arrhenius Acceleration Factor\n");
    printf("  Ea = %.2f eV\n", Ea);
    printf("  T_use    = 55°C (%.1f K)\n", T_use);
    printf("  T_stress = 125°C (%.1f K)\n", T_stress);
    printf("  AF = exp[(Ea/k)·(1/T_use - 1/T_stress)]\n");
    printf("      = exp[(%.2f/%.6e)·(1/%.1f - 1/%.1f)]\n",
           Ea, 8.617333262145e-5, T_use, T_stress);
    printf("      = %.1f\n", AF);

    printf("\n");

    /* Step 3: Project life to use conditions */
    double B10_use = arrhenius_lifetime(Ea, T_use, T_stress, B10_stress);
    double B1_use  = arrhenius_lifetime(Ea, T_use, T_stress, B1_stress);

    printf("Step 3: Lifetime Projection to 55°C Use Condition\n");
    printf("  B10 life @55°C = B10_stress × AF\n");
    printf("                 = %.1f × %.1f\n", B10_stress, AF);
    printf("                 = %.1f hours\n", B10_use);
    printf("                 = %.1f years\n", B10_use / (365.25 * 24.0));
    printf("  B1 life @55°C  = %.1f hours (%.1f years)\n",
           B1_use, B1_use / (365.25 * 24.0));

    printf("\n");

    /* Step 4: Confidence bounds on B10 at use */
    weibull_confidence_t bounds;
    rc = weibull_confidence_bounds(&fit, B10_use / AF, 0.90, &bounds);
    if (rc == 0) {
        printf("Step 4: 90%% Confidence Bounds on B10 (at use condition)\n");
        printf("  B10 lower: %.1f hours (%.1f years)\n",
               arrhenius_lifetime(Ea, T_use, T_stress, bounds.b10_lower),
               arrhenius_lifetime(Ea, T_use, T_stress, bounds.b10_lower) /
               (365.25 * 24.0));
        printf("  B10 point: %.1f hours (%.1f years)\n",
               B10_use, B10_use / (365.25 * 24.0));
        printf("  B10 upper: %.1f hours (%.1f years)\n",
               arrhenius_lifetime(Ea, T_use, T_stress, bounds.b10_upper),
               arrhenius_lifetime(Ea, T_use, T_stress, bounds.b10_upper) /
               (365.25 * 24.0));
    }

    printf("\n");

    /* Step 5: Reliability at mission time */
    double t_mission = 5.0 * 365.25 * 24.0;  /* 5 years in hours */
    double eta_use = arrhenius_lifetime(Ea, T_use, T_stress, fit.fit.eta);
    double R_mission = reliability_weibull(fit.fit.beta, eta_use, t_mission);

    printf("Step 5: Reliability at 5-Year Mission\n");
    printf("  η (characteristic life) @55°C = %.1f hours\n", eta_use);
    printf("  R(5 years) = exp(-(5·365.25·24/%.1f)^%.3f)\n",
           eta_use, fit.fit.beta);
    printf("             = %.6f\n", R_mission);
    printf("  Failure probability at 5 years = %.4f%%\n",
           (1.0 - R_mission) * 100.0);

    printf("\n=== Analysis Complete ===\n");
    return 0;
}
