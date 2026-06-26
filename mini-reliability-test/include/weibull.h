/**
 * weibull.h — Weibull Distribution and Parameter Estimation
 *
 * Covers L3 (Mathematical Structures), L4 (Weibull Failure Law),
 * L5 (Algorithms: MLE, Rank Regression)
 *
 * The Weibull distribution is the workhorse of reliability engineering.
 * Its flexibility (via shape parameter β) models all three bathtub phases:
 *   β < 1 : infant mortality (decreasing failure rate)
 *   β = 1 : useful life (constant failure rate, exponential)
 *   β > 1 : wearout (increasing failure rate)
 *
 * References:
 *   - Weibull, W. (1951). "A statistical distribution function of wide
 *     applicability." J. Appl. Mech.
 *   - Abernethy, R.B. (2006). "The New Weibull Handbook" (5th ed.)
 *   - Nelson, W. (1982). "Applied Life Data Analysis"
 *   - Lawless, J.F. (2003). "Statistical Models and Methods for Lifetime Data"
 */

#ifndef WEIBULL_H
#define WEIBULL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L3: Weibull Distribution Mathematical Structure ───────────────── */

/**
 * Weibull distribution parameters.
 *
 * 2-parameter (γ=0):           F(t) = 1 - exp(-(t/η)^β)
 * 3-parameter (γ≥0):          F(t) = 1 - exp(-((t-γ)/η)^β),  t ≥ γ
 *
 * β (beta)  — shape parameter (dimensionless)
 * η (eta)   — scale parameter (characteristic life, same unit as t)
 * γ (gamma) — location parameter (failure-free time, same unit as t)
 */
typedef struct {
    double beta;   /* Shape parameter β > 0 */
    double eta;    /* Scale parameter η > 0 (characteristic life) */
    double gamma;  /* Location parameter γ ≥ 0 (3-parameter Weibull) */
} weibull_params_t;

/**
 * Results from a Weibull parameter estimation.
 *
 * Contains fitted parameters, estimation quality metrics,
 * and covariance matrix for uncertainty quantification.
 */
typedef struct {
    weibull_params_t fit;       /* Estimated parameters */
    double covariance[3][3];    /* Asymptotic covariance matrix */
    double log_likelihood;      /* Log-likelihood at optimum */
    double aic;                 /* Akaike Information Criterion */
    double bic;                  /* Bayesian Information Criterion */
    int    iterations;           /* Number of iterations to converge */
    int    converged;            /* 1 if converged, 0 otherwise */
} weibull_fit_t;

/**
 * Confidence bounds for Weibull parameters and derived quantities.
 */
typedef struct {
    double beta_lower;    /* Lower bound for β */
    double beta_upper;    /* Upper bound for β */
    double eta_lower;     /* Lower bound for η */
    double eta_upper;     /* Upper bound for η */
    double reliability_lower;  /* Lower bound for R(t) */
    double reliability_upper;  /* Upper bound for R(t) */
    double b10_lower;     /* Lower bound for B10 life */
    double b10_upper;     /* Upper bound for B10 life */
    double b1_lower;      /* Lower bound for B1 life */
    double b1_upper;      /* Upper bound for B1 life */
    double confidence;    /* Confidence level used (e.g., 0.90) */
} weibull_confidence_t;

/* ─── L3: Weibull Probability Functions ─────────────────────────────── */

/**
 * Weibull Probability Density Function (PDF):
 *
 *   f(t) = (β/η)·(t/η)^(β-1)·exp(-(t/η)^β)
 *
 * @param params  Weibull parameters
 * @param t       Time (t ≥ gamma)
 * @return        PDF value f(t)
 *
 * Complexity: O(1)
 */
double weibull_pdf(const weibull_params_t *params, double t);

/**
 * Weibull Cumulative Distribution Function (CDF):
 *
 *   F(t) = 1 - exp(-((t-γ)/η)^β),  t ≥ γ
 *
 * @param params  Weibull parameters
 * @param t       Time
 * @return        F(t) in [0, 1]
 *
 * Complexity: O(1)
 */
double weibull_cdf(const weibull_params_t *params, double t);

/**
 * Weibull Reliability (Survival) Function:
 *
 *   R(t) = exp(-((t-γ)/η)^β),  t ≥ γ
 *
 * @param params  Weibull parameters
 * @param t       Time
 * @return        R(t) in [0, 1]
 *
 * Complexity: O(1)
 */
double weibull_reliability(const weibull_params_t *params, double t);

/**
 * Weibull Hazard (Failure Rate) Function:
 *
 *   λ(t) = (β/η)·((t-γ)/η)^(β-1),  t ≥ γ
 *
 * Properties:
 *   β < 1 → λ(t) decreasing (infant mortality)
 *   β = 1 → λ(t) constant (useful life, exponential)
 *   β > 1 → λ(t) increasing (wearout)
 *
 * @param params  Weibull parameters
 * @param t       Time
 * @return        λ(t)
 *
 * Complexity: O(1)
 */
double weibull_hazard(const weibull_params_t *params, double t);

/**
 * Weibull Mean (MTTF for non-repairable items):
 *
 *   MTTF = γ + η·Γ(1 + 1/β)
 *
 * Uses Lanczos approximation for the gamma function.
 *
 * @param params  Weibull parameters
 * @return        MTTF in same units as t
 *
 * Complexity: O(1)
 */
double weibull_mean(const weibull_params_t *params);

/**
 * Weibull Variance:
 *
 *   Var = η²·[Γ(1+2/β) - Γ²(1+1/β)]
 *
 * @param params  Weibull parameters
 * @return        Variance
 *
 * Complexity: O(1)
 */
double weibull_variance(const weibull_params_t *params);

/**
 * B-life (BX life): time at which X% of population has failed.
 *
 * BX = γ + η·(-ln(1 - X/100))^(1/β)
 *
 * B10 life is the time by which 10% fail (90% reliable).
 * B1 life is the time by which 1% fail (99% reliable).
 *
 * @param params    Weibull parameters
 * @param percent   Percentage failed (e.g., 10 for B10)
 * @return          BX life time
 *
 * Complexity: O(1)
 */
double weibull_b_life(const weibull_params_t *params, double percent);

/* ─── L5: Weibull Parameter Estimation Algorithms ───────────────────── */

/**
 * Maximum Likelihood Estimation (MLE) for 2-parameter Weibull.
 *
 * Solves the system:
 *   ∂ℓ/∂β = 0,  ∂ℓ/∂η = 0
 *
 * where ℓ = Σ ln f(t_i; β, η) is the log-likelihood.
 *
 * Uses Newton-Raphson iteration on the profile likelihood.
 *
 * @param times    Observed failure times (sorted ascending)
 * @param n        Number of observations
 * @param fit      [out] Estimation results
 * @return         0 on success, -1 on failure to converge
 *
 * Reference: Cohen (1965), "Maximum likelihood estimation in the
 *            Weibull distribution based on complete and on censored samples."
 * Complexity: O(n·max_iter) ≈ O(n·50)
 */
int weibull_mle_complete(const double *times, size_t n, weibull_fit_t *fit);

/**
 * MLE for Weibull with right-censored data (Type I censoring).
 *
 * Log-likelihood:
 *   ℓ = Σ_f ln f(t_i) + Σ_c ln R(C_i)
 *
 * where the second sum is over censored observations at times C_i.
 *
 * @param times      Failure/censor times
 * @param censored   Censoring indicator (1=censored, 0=failure)
 * @param n          Number of observations
 * @param fit        [out] Estimation results
 * @return           0 on success, -1 on failure
 *
 * Reference: Lawless (2003), Ch. 4.
 * Complexity: O(n·max_iter)
 */
int weibull_mle_censored(const double *times, const int *censored,
                          size_t n, weibull_fit_t *fit);

/**
 * Median Rank Regression (MRR) for Weibull parameter estimation.
 *
 * Uses Benard's approximation for median ranks:
 *   F(t_i) ≈ (i - 0.3)/(n + 0.4)
 *
 * then linear regression on ln(ln(1/(1-F))) vs ln(t).
 *
 * @param times    Ordered failure times
 * @param n        Number of failures
 * @param params   [out] Estimated Weibull parameters (γ=0)
 * @return         R² of the regression fit (in [0,1]), or -1 on error
 *
 * Reference: Abernethy (2006), "The New Weibull Handbook."
 * Complexity: O(n)
 */
double weibull_rank_regression(const double *times, size_t n,
                                weibull_params_t *params);

/**
 * Fisher information matrix for 2-parameter Weibull MLE.
 *
 * I(β,η) = [ -∂²ℓ/∂β²    -∂²ℓ/∂β∂η  ]
 *          [ -∂²ℓ/∂η∂β   -∂²ℓ/∂η²   ]
 *
 * The inverse of the Fisher information gives the asymptotic
 * covariance matrix. Used for confidence interval construction.
 *
 * @param times    Failure times
 * @param n        Number of observations
 * @param params   MLE parameter estimates
 * @param fisher   [out] 2×2 Fisher information matrix (flat, row-major)
 * @return         0 on success
 *
 * Complexity: O(n)
 */
int weibull_fisher_info(const double *times, size_t n,
                         const weibull_params_t *params,
                         double fisher[4]);

/**
 * Compute confidence bounds for Weibull MLE estimates using
 * the asymptotic normality of MLE (Wald method).
 *
 * Uses the observed Fisher information to construct approximate
 * (1-α)·100% confidence intervals.
 *
 * @param fit         Fitted Weibull model (from MLE)
 * @param t_mission   Mission time for R(t) confidence bounds
 * @param confidence  Confidence level (e.g., 0.90)
 * @param bounds      [out] Confidence bounds
 * @return            0 on success
 *
 * Reference: Meeker & Escobar (1998), "Statistical Methods for
 *            Reliability Data."
 * Complexity: O(1)
 */
int weibull_confidence_bounds(const weibull_fit_t *fit, double t_mission,
                               double confidence, weibull_confidence_t *bounds);

/**
 * Likelihood ratio test for comparing reduced vs full Weibull models.
 *
 * Test statistic: D = -2·(ℓ_reduced - ℓ_full)
 * D ~ χ²(df) under H0.
 *
 * Used to test:
 *   - H0: β=1 (exponential) vs H1: β≠1 (Weibull)
 *   - H0: γ=0 (2-parameter) vs H1: γ≠0 (3-parameter)
 *
 * @param loglik_full     Log-likelihood of full model
 * @param loglik_reduced  Log-likelihood of reduced model
 * @param df              Degrees of freedom (difference in #params)
 * @return                p-value of the test
 *
 * Complexity: O(1) using χ² approximation
 */
double weibull_likelihood_ratio_test(double loglik_full,
                                      double loglik_reduced, int df);

/* ─── L4: Weibull Distribution Properties ────────────────────────────── */

/**
 * Mixed Weibull distribution for populations with multiple failure modes.
 *
 * F(t) = p·F1(t) + (1-p)·F2(t)
 *
 * where F1 and F2 are Weibull CDFs with different parameters.
 * p is the mixing proportion (fraction of subpopulation 1).
 *
 * This models competing failure mechanisms (e.g., infant mortality +
 * wearout occurring simultaneously in different subpopulations).
 *
 * @param p         Mixing proportion [0,1]
 * @param params1   Weibull parameters for subpopulation 1
 * @param params2   Weibull parameters for subpopulation 2
 * @param t         Time
 * @return          Mixed CDF value in [0,1]
 *
 * Reference: Jiang & Murthy (1995).
 * Complexity: O(1)
 */
double weibull_mixed_cdf(double p,
                          const weibull_params_t *params1,
                          const weibull_params_t *params2,
                          double t);

/**
 * Weibull competing risk model.
 *
 * R(t) = R1(t)·R2(t)·...·Rk(t)
 *      = exp(-(t/η1)^β1)·exp(-(t/η2)^β2)·...·exp(-(t/ηk)^βk)
 *
 * When multiple failure mechanisms act independently, the system
 * survives only if all mechanisms survive.
 *
 * @param params_array  Array of k Weibull parameter sets
 * @param k             Number of competing risks
 * @param t             Time
 * @return              System reliability in [0,1]
 *
 * Complexity: O(k)
 */
double weibull_competing_risk_reliability(const weibull_params_t *params_array,
                                           size_t k, double t);

#ifdef __cplusplus
}
#endif

#endif /* WEIBULL_H */
