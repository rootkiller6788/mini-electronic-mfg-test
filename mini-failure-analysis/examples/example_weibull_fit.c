/* example_weibull_fit.c - Weibull parameter estimation from failure data */
#include "failure_statistics.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void)
{
    double times[] = {120, 280, 430, 610, 840, 1100, 1450, 1900, 2500, 3400};
    int censored[] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1};
    size_t n = 10;

    printf("=== Weibull Parameter Estimation Example ===\n\n");
    printf("Input: %zu units tested, times (hours):\n", n);
    for (size_t i = 0; i < n; i++)
        printf("  %zu: %.0f hrs %s\n", i+1, times[i], censored[i] ? "(censored)" : "");

    fa_weibull_fit_t mle_fit;
    int rc = fa_weibull_mle(times, censored, n, &mle_fit);
    printf("\nMLE Results (converged: %s):\n", rc == 0 ? "yes" : "no");
    printf("  beta = %.4f\n", mle_fit.params.beta);
    printf("  eta  = %.2f hours\n", mle_fit.params.eta);
    printf("  MTTF = %.2f hours\n", mle_fit.params.mttf);
    printf("  B10  = %.2f hours\n", mle_fit.params.b10_life);
    printf("  Median = %.2f hours\n", mle_fit.params.median);
    printf("  Log-Likelihood = %.2f\n", mle_fit.log_likelihood);
    printf("  AIC = %.2f\n", mle_fit.aic);

    fa_weibull_fit_t rr_fit;
    fa_weibull_rr(times, censored, n, &rr_fit);
    printf("\nRank Regression Results:\n");
    printf("  beta = %.4f\n", rr_fit.params.beta);
    printf("  eta  = %.2f hours\n", rr_fit.params.eta);

    printf("\nReliability at 1000 hours:\n");
    double R1000_mle = fa_weibull_reliability(1000.0, mle_fit.params.beta,
                                               mle_fit.params.eta, 0.0);
    double R1000_rr  = fa_weibull_reliability(1000.0, rr_fit.params.beta,
                                               rr_fit.params.eta, 0.0);
    printf("  MLE: R(1000) = %.4f\n", R1000_mle);
    printf("  RR:  R(1000) = %.4f\n", R1000_rr);

    printf("\n=== Example Complete ===\n");
    return 0;
}
