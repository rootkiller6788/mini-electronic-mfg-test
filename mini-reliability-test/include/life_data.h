/**
 * life_data.h — Life Data Analysis with Censoring
 *
 * Covers L3 (Mathematical Structures: survival analysis),
 * L5 (Algorithms: Kaplan-Meier, Nelson-Aalen, Type I/II censoring MLE),
 * L7 (Applications: field reliability data analysis)
 *
 * Life data analysis handles the reality that not all test units fail:
 * some are "censored" (removed before failure or still operating at
 * test end). Proper handling of censoring is essential for unbiased
 * reliability estimation.
 *
 * References:
 *   - Kaplan & Meier (1958), "Nonparametric estimation from incomplete
 *     observations." JASA
 *   - Nelson, W. (1982). "Applied Life Data Analysis"
 *   - Klein & Moeschberger (2003). "Survival Analysis" (2nd ed.)
 *   - Lawless, J.F. (2003). "Statistical Models and Methods for Lifetime Data"
 *   - Cox, D.R. & Oakes, D. (1984). "Analysis of Survival Data"
 */

#ifndef LIFE_DATA_H
#define LIFE_DATA_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L3: Censoring Types ────────────────────────────────────────────── */

/** Censoring types in reliability life data */
typedef enum {
    CENSOR_NONE = 0,   /* Complete data: all units failed */
    CENSOR_RIGHT,       /* Right-censored: unit still operating at end */
    CENSOR_LEFT,        /* Left-censored: failure occurred before observation */
    CENSOR_INTERVAL,    /* Interval-censored: failure between two times */
    CENSOR_TYPE_I,      /* Type I (time-censored): test stops at fixed time */
    CENSOR_TYPE_II      /* Type II (failure-censored): test stops at r-th failure */
} censor_type_t;

/** A single life data observation */
typedef struct {
    double time;            /* Failure or censoring time */
    int    is_censored;     /* 1 if right-censored, 0 if failure */
    int    is_left_censored;/* 1 if left-censored */
    double left_interval;   /* Lower bound for interval-censored data */
    double right_interval;  /* Upper bound for interval-censored data */
    int    failure_mode;    /* Failure mode code (0 = unknown) */
} life_observation_t;

/** Complete life data set */
typedef struct {
    life_observation_t *observations;  /* Array of observations */
    size_t n_total;                    /* Total number of observations */
    size_t n_failures;                 /* Number of observed failures */
    size_t n_censored;                 /* Number of censored observations */
    censor_type_t censor_type;        /* Dominant censoring type */
    double total_test_time;            /* Sum of all times (failures + censor times) */
} life_data_t;

/**
 * Kaplan-Meier (Product-Limit) survival estimate.
 *
 * Ŝ(t) = Π_{t_i ≤ t} [1 - d_i/n_i]
 *
 * where d_i = number of failures at time t_i
 *       n_i = number at risk just before t_i
 *
 * This non-parametric estimator handles right-censored data without
 * assuming any parametric distribution.
 */
typedef struct {
    double *time_points;       /* Distinct failure times (sorted) */
    double *survival_probs;    /* Ŝ(t) at each time point */
    double *cumulative_hazard; /* Cumulative hazard Ĥ(t) */
    double *se_survival;       /* Greenwood's formula standard error */
    double *ci_lower;          /* Log-log transformed lower CI */
    double *ci_upper;          /* Log-log transformed upper CI */
    size_t  *at_risk;          /* Number at risk at each time */
    size_t  *n_events;         /* Number of events at each time */
    size_t  n_points;          /* Number of distinct time points */
    double  confidence;        /* Confidence level used (e.g., 0.95) */
} kaplan_meier_t;

/**
 * Nelson-Aalen cumulative hazard estimate.
 *
 * H̃(t) = Σ_{t_i ≤ t} d_i/n_i
 *
 * Alternative to Kaplan-Meier-based hazard estimation.
 * For large samples, H̃(t) ≈ -ln(Ŝ(t)).
 */
typedef struct {
    double *time_points;        /* Distinct event times */
    double *cumulative_hazard;  /* H̃(t) at each time */
    double *se_hazard;          /* Standard error (Aalen's formula) */
    size_t  n_points;
} nelson_aalen_t;

/**
 * Life table (actuarial) estimate for grouped data.
 *
 * Divides time axis into intervals and estimates survival within each.
 * Useful for large data sets or when exact failure times are unknown.
 */
typedef struct {
    double *interval_start;     /* Start of each interval */
    double *interval_end;       /* End of each interval */
    size_t *n_entering;         /* Number entering interval */
    size_t *n_withdrawn;        /* Number withdrawn (censored) in interval */
    size_t *n_exposed;          /* Effective number exposed to risk */
    size_t *n_deaths;           /* Number of failures in interval */
    double *cond_prob_death;    /* Conditional probability of failure */
    double *cond_prob_survival; /* Conditional probability of survival */
    double *cumulative_survival;/* Cumulative survival to end of interval */
    double *hazard_rate;        /* Hazard rate within interval */
    double *se_cum_survival;    /* Standard error (Greenwood) */
    size_t  n_intervals;        /* Number of intervals */
} life_table_t;

/* ─── L5: Non-Parametric Estimators ──────────────────────────────────── */

/**
 * Compute Kaplan-Meier survival estimate from right-censored data.
 *
 * Ŝ(t) = Π_{t_i ≤ t} (1 - d_i/n_i)
 *
 * Also computes Greenwood confidence intervals (log-log transformation
 * for better coverage in the tails).
 *
 * @param data        Life data with failures and right-censored times
 * @param confidence  Confidence level for CIs (e.g., 0.95)
 * @param km          [out] Kaplan-Meier estimate (caller must free via km_free)
 * @return            0 on success, -1 on error
 *
 * Reference: Kaplan & Meier (1958).
 * Complexity: O(n log n) due to sorting
 */
int kaplan_meier_estimate(const life_data_t *data, double confidence,
                           kaplan_meier_t *km);

/**
 * Compute Nelson-Aalen cumulative hazard estimate.
 *
 * H̃(t) = Σ_{t_i ≤ t} d_i/n_i
 *
 * Provides an alternative hazard estimate that can be more stable
 * than the KM-derived hazard for small samples.
 *
 * @param data   Life data
 * @param na     [out] Nelson-Aalen estimate (caller frees via na_free)
 * @return       0 on success
 *
 * Reference: Nelson (1972), Aalen (1978).
 * Complexity: O(n log n)
 */
int nelson_aalen_estimate(const life_data_t *data, nelson_aalen_t *na);

/**
 * Compute life table (actuarial) survival estimate.
 *
 * Divides time [0, T_max] into n_intervals equal-width bins
 * and computes survival using the actuarial method.
 *
 * @param data          Life data
 * @param n_intervals   Number of time intervals
 * @param t_max         Maximum time to consider
 * @param table         [out] Life table (caller frees via lt_free)
 * @return              0 on success
 *
 * Reference: Cutler & Ederer (1958).
 * Complexity: O(n_intervals·n)
 */
int life_table_estimate(const life_data_t *data, size_t n_intervals,
                         double t_max, life_table_t *table);

/**
 * Log-rank test for comparing two survival curves.
 *
 * H0: S1(t) = S2(t) for all t
 * H1: S1(t) ≠ S2(t) for some t
 *
 * Test statistic: (O - E)²/V ~ χ²(1) under H0
 *
 * @param data1   Group 1 life data
 * @param data2   Group 2 life data
 * @param chi_sq  [out] χ² test statistic
 * @param p_value [out] p-value
 * @return        0 on success
 *
 * Reference: Mantel (1966), Peto & Peto (1972).
 * Complexity: O((n1+n2) log(n1+n2))
 */
int log_rank_test(const life_data_t *data1, const life_data_t *data2,
                   double *chi_sq, double *p_value);

/* ─── L5: Parametric Survival Models ────────────────────────────────── */

/**
 * Maximum likelihood estimation for exponential distribution
 * with right-censored data.
 *
 * λ̂ = n_failures / Σ t_i     (total time on test estimator)
 *
 * Under Type I censoring at time T:
 *   λ̂ = r / [Σ_f t_i + (n-r)·T]
 *
 * @param data      Life data (may include censored)
 * @param lambda    [out] Estimated failure rate
 * @param se_lambda [out] Standard error of λ̂ (delta method)
 * @return          0 on success
 *
 * Reference: Epstein & Sobel (1953).
 * Complexity: O(n)
 */
int exponential_mle_censored(const life_data_t *data,
                              double *lambda, double *se_lambda);

/**
 * Maximum likelihood estimation for 2-parameter Weibull with
 * general right-censoring.
 *
 * Uses Newton-Raphson on the profile log-likelihood:
 *   ℓ(β,η) = r·ln(β) - r·β·ln(η) + (β-1)·Σ_f ln(t_i)
 *            - Σ (t_i/η)^β
 *
 * where r = number of failures, Σ_f is sum over failures,
 * and Σ is sum over all observations.
 *
 * @param data   Life data
 * @param beta   [out] Estimated shape parameter
 * @param eta    [out] Estimated scale parameter
 * @return       0 on success, -1 if algorithm fails to converge
 *
 * Reference: Cohen (1965), Lawless (2003) Ch. 4.
 * Complexity: O(n·max_iter) ≈ O(n·30)
 */
int life_weibull_mle_censored(const life_data_t *data, double *beta, double *eta);

/**
 * Parametric survival function evaluation at time t.
 *
 * Evaluates S(t) = exp(-Λ(t)) for exponential or Weibull models.
 *
 * @param dist_type   0=exponential, 1=weibull
 * @param params      Distribution parameters
 * @param t           Time
 * @return            S(t) in [0,1]
 */
double parametric_survival(int dist_type, const double *params, double t);

/**
 * Compute restricted mean survival time (RMST) up to time τ.
 *
 * RMST(τ) = ∫₀^τ S(t) dt
 *
 * This is the expected lifetime within [0, τ], which is always
 * well-defined even when MTTF is not (e.g., Weibull with β<1).
 *
 * Uses numerical integration (Simpson's rule).
 *
 * @param dist_type  0=exponential, 1=weibull
 * @param params     Distribution parameters
 * @param tau        Upper time limit
 * @param n_steps    Number of integration steps
 * @return           RMST(τ)
 *
 * Reference: Royston & Parmar (2013).
 * Complexity: O(n_steps)
 */
double restricted_mean_survival(int dist_type, const double *params,
                                 double tau, size_t n_steps);

/* ─── L4: Cox Proportional Hazards Model ──────────────────────────────── */

/**
 * Partial likelihood for Cox proportional hazards model.
 *
 * h(t|X) = h0(t)·exp(β'X)
 *
 * where h0(t) is an unspecified baseline hazard and β is a vector
 * of regression coefficients. This is the cornerstone of survival
 * regression analysis (Cox, 1972).
 *
 * @param times            Failure/censor times (sorted)
 * @param status           Event indicator (1=failure, 0=censored)
 * @param covariates       Covariate matrix (n × p, row-major)
 * @param n                Number of observations
 * @param p                Number of covariates
 * @param beta             [in/out] Initial → estimated coefficients
 * @param log_likelihood   [out] Log partial likelihood at optimum
 * @return                 0 on success
 *
 * Reference: Cox, D.R. (1972), "Regression models and life-tables."
 *            JRSS B.
 * Complexity: O(n²·p·max_iter) via Newton-Raphson
 */
int cox_ph_fit(const double *times, const int *status,
                const double *covariates, size_t n, size_t p,
                double *beta, double *log_likelihood);

/* ─── Memory Management ──────────────────────────────────────────────── */

void km_free(kaplan_meier_t *km);
void na_free(nelson_aalen_t *na);
void lt_free(life_table_t *table);
void life_data_free(life_data_t *data);

#ifdef __cplusplus
}
#endif

#endif /* LIFE_DATA_H */
