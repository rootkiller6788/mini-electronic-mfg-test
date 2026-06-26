#ifndef FAILURE_STATISTICS_H
#define FAILURE_STATISTICS_H
#include <stddef.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * L3: Mathematical Structures ? Reliability Distributions
 * Reference: Meeker & Escobar (1998), Nelson (1990), Lawless (2003)
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * Weibull Distribution
 * PDF: f(t) = (beta/eta)*(t/eta)^(beta-1) * exp(-(t/eta)^beta)
 * CDF: F(t) = 1 - exp(-(t/eta)^beta)
 * Reliability: R(t) = exp(-(t/eta)^beta)
 * Hazard: h(t) = (beta/eta)*(t/eta)^(beta-1)
 * MTTF = eta * Gamma(1 + 1/beta)
 * ------------------------------------------------------------------------- */
typedef struct {
    double   beta;            /* Shape parameter (> 0) */
    double   eta;             /* Scale parameter (> 0), characteristic life */
    double   gamma_location;  /* Location parameter (3-parameter Weibull, 0 for 2P) */
    double   mttf;            /* Pre-computed MTTF */
    double   variance;        /* Pre-computed variance */
    double   median;          /* Median life: t_50 = eta * (ln 2)^(1/beta) */
    double   b10_life;        /* B10 life: t where F(t) = 0.10 */
} fa_weibull_params_t;

/* -------------------------------------------------------------------------
 * Exponential Distribution (special case of Weibull with beta=1)
 * PDF: f(t) = lambda * exp(-lambda*t)
 * CDF: F(t) = 1 - exp(-lambda*t)
 * MTTF = 1/lambda
 * Hazard: h(t) = lambda (constant)
 * ------------------------------------------------------------------------- */
typedef struct {
    double   lambda;           /* Failure rate (constant) */
    double   mttf;             /* 1/lambda */
    double   b10_life;         /* -ln(0.9) / lambda */
} fa_exponential_params_t;

/* -------------------------------------------------------------------------
 * Log-Normal Distribution
 * PDF: f(t) = 1/(t*sigma*sqrt(2*pi)) * exp(-(ln t - mu)^2 / (2*sigma^2))
 * MTTF = exp(mu + sigma^2/2)
 * Median = exp(mu)
 * ------------------------------------------------------------------------- */
typedef struct {
    double   mu;              /* Location (log scale) */
    double   sigma;           /* Scale (log scale), > 0 */
    double   mttf;            /* exp(mu + sigma^2/2) */
    double   variance;        /* exp(2*mu + sigma^2)*(exp(sigma^2) - 1) */
    double   median;          /* exp(mu) */
} fa_lognormal_params_t;

/* -------------------------------------------------------------------------
 * Normal (Gaussian) Distribution for nonnegative life data
 * ------------------------------------------------------------------------- */
typedef struct {
    double   mu;
    double   sigma;
} fa_normal_params_t;

/* -------------------------------------------------------------------------
 * Distribution type identifiers
 * ------------------------------------------------------------------------- */
typedef enum {
    FA_DIST_WEIBULL_2P   = 0,
    FA_DIST_WEIBULL_3P   = 1,
    FA_DIST_EXPONENTIAL  = 2,
    FA_DIST_LOGNORMAL    = 3,
    FA_DIST_NORMAL       = 4,
    FA_DIST_GAMMA        = 5,
    FA_DIST_COUNT        = 6
} fa_distribution_type_t;

/* =========================================================================
 * L3: Censoring Types
 * ========================================================================= */

/** Censoring type ? how incomplete data is handled */
typedef enum {
    FA_CENSOR_NONE           = 0,  /* All failures observed, no censoring */
    FA_CENSOR_RIGHT          = 1,  /* Time-censored (Type I) ? fixed time */
    FA_CENSOR_FAILURE        = 2,  /* Failure-censored (Type II) ? fixed # failures */
    FA_CENSOR_INTERVAL       = 3,  /* Interval censoring ? between inspections */
    FA_CENSOR_RANDOM         = 4   /* Random right censoring ? loss to follow-up */
} fa_censor_type_t;

/* =========================================================================
 * L5: Rank Estimation Structures
 * ========================================================================= */

/**
 * @brief Median rank approximation methods
 *
 * For i-th failure out of n samples:
 *   Mean rank:    F_i = i / (n + 1)
 *   Median rank:  F_i = (i - 0.3) / (n + 0.4)  (Benard's approximation)
 *   Kaplan-Meier: nonparametric estimator accounting for censoring
 */
typedef struct {
    size_t   n_total;          /* Total samples in study */
    size_t   n_failed;         /* Number of observed failures */
    size_t   n_censored;       /* Number of censored observations */
    double  *time_points;      /* [n_failed] sorted failure times */
    double  *rank_estimates;   /* [n_failed] F(t) estimates */
    double  *kaplan_meier;     /* [n_failed] KM survival estimates */
    int      method;           /* 0=mean, 1=median, 2=KM */
} fa_rank_data_t;

/* =========================================================================
 * L5: Weibull Parameter Estimation
 * ========================================================================= */

/**
 * @brief MLE estimation result for Weibull
 *
 * Maximum likelihood estimators:
 *   L(beta, eta) = ?_{i=1}^n f(t_i)^{?_i} * R(t_i)^{1-?_i}
 *   where ?_i = 1 if failure, 0 if censored
 */
typedef struct {
    fa_weibull_params_t  params;
    double               log_likelihood;
    double               aic;             /* AIC = -2*ln(L) + 2*k */
    double               bic;             /* BIC = -2*ln(L) + k*ln(n) */
    double               fisher_beta_var; /* Asymptotic variance of beta */
    double               fisher_eta_var;  /* Asymptotic variance of eta */
    int                  converged;       /* 1 if MLE converged */
    size_t               iterations;
} fa_weibull_fit_t;

/* =========================================================================
 * L3: Goodness-of-fit Statistics
 * ========================================================================= */

typedef struct {
    double   anderson_darling;  /* AD statistic */
    double   ad_p_value;        /* Approximate p-value */
    double   cramer_von_mises;  /* CvM statistic */
    double   kolmogorov_smirnov;/* KS statistic */
    double   ks_p_value;        /* Approximate KS p-value */
    double   correlation_r;     /* Linear correlation on probability plot */
    int      best_distribution; /* Index of best-fitting distribution */
    char     best_name[32];
} fa_goodness_of_fit_t;

/* =========================================================================
 * API: Distribution Functions
 * ========================================================================= */

/* Weibull distribution */
double fa_weibull_pdf(double t, double beta, double eta, double gamma);
double fa_weibull_cdf(double t, double beta, double eta, double gamma);
double fa_weibull_reliability(double t, double beta, double eta, double gamma);
double fa_weibull_hazard(double t, double beta, double eta);
double fa_weibull_mttf(double beta, double eta);
double fa_weibull_variance(double beta, double eta);
double fa_weibull_quantile(double p, double beta, double eta, double gamma);

/* Exponential distribution */
double fa_exponential_pdf(double t, double lambda);
double fa_exponential_cdf(double t, double lambda);
double fa_exponential_reliability(double t, double lambda);
double fa_exponential_quantile(double p, double lambda);

/* Log-normal distribution */
double fa_lognormal_pdf(double t, double mu, double sigma);
double fa_lognormal_cdf(double t, double mu, double sigma);
double fa_lognormal_reliability(double t, double mu, double sigma);
double fa_lognormal_hazard(double t, double mu, double sigma);
double fa_lognormal_quantile(double p, double mu, double sigma);

/* Normal distribution */
double fa_normal_pdf(double x, double mu, double sigma);
double fa_normal_cdf(double x, double mu, double sigma);

/* Gamma function and related */
double fa_gamma_func(double x);
double fa_digamma(double x);
double fa_trigamma(double x);
double fa_log_gamma(double x);
double fa_incomplete_gamma(double a, double x);

/* =========================================================================
 * API: Parameter Estimation
 * ========================================================================= */

/* Rank estimation */
int  fa_compute_ranks(const double *times, const int *censored, size_t n,
                       fa_rank_data_t *ranks);
void fa_free_ranks(fa_rank_data_t *ranks);

/* Weibull MLE estimation */
int  fa_weibull_mle(const double *times, const int *censored, size_t n,
                     fa_weibull_fit_t *fit);
int  fa_weibull_mle_3p(const double *times, const int *censored, size_t n,
                        fa_weibull_fit_t *fit);
int  fa_weibull_rr(const double *times, const int *censored, size_t n,
                    fa_weibull_fit_t *fit);  /* Rank Regression on X */

/* Exponential MLE */
int  fa_exponential_mle(const double *times, const int *censored, size_t n,
                         fa_exponential_params_t *params);

/* Lognormal MLE */
int  fa_lognormal_mle(const double *times, const int *censored, size_t n,
                       fa_lognormal_params_t *params);

/* Normal MLE */
int  fa_normal_mle(const double *data, size_t n,
                    fa_normal_params_t *params);

/* Confidence bounds (Fisher information matrix method) */
int  fa_weibull_confidence_bounds(const fa_weibull_fit_t *fit,
                                   double confidence_level,
                                   double *beta_lower, double *beta_upper,
                                   double *eta_lower, double *eta_upper);

/* Goodness of fit */
int  fa_goodness_of_fit_test(const double *times, const int *censored,
                              size_t n, fa_goodness_of_fit_t *gof);

/* =========================================================================
 * API: Survival Analysis (L5 advanced)
 * ========================================================================= */

/* Kaplan-Meier nonparametric estimator */
int  fa_kaplan_meier(const double *times, const int *censored, size_t n,
                      double **survival_curve, double **time_points,
                      size_t *n_unique);

/* Nelson-Aalen cumulative hazard estimator */
int  fa_nelson_aalen(const double *times, const int *censored, size_t n,
                      double **cum_hazard, double **time_points, size_t *n_points);

/* Log-rank test for two-sample comparison */
int  fa_log_rank_test(const double *times_a, const int *censored_a, size_t na,
                       const double *times_b, const int *censored_b, size_t nb,
                       double *chi_squared, double *p_value);

/* =========================================================================
 * API: Accelerated Life Test Analysis
 * ========================================================================= */

/* Arrhenius-Weibull model: life-stress relationship */
int  fa_arrhenius_weibull_fit(const double *times, const int *censored,
                               const double *temperatures, size_t n,
                               double *ea, double *beta, double *a_intercept,
                               double *r_squared);

/* Inverse power law model */
int  fa_inverse_power_law_fit(const double *times, const int *censored,
                               const double *voltages, size_t n,
                               double *exponent_n, double *beta,
                               double *r_squared);

/* Accelerated test design */
int  fa_alt_test_design(double use_temp, double use_voltage,
                         double *stress_temps, size_t n_levels,
                         size_t *samples_per_level, double *expected_duration);

#ifdef __cplusplus
}
#endif

#endif /* FAILURE_STATISTICS_H */
