/**
 * reliability.h — Core Reliability Engineering Definitions
 *
 * Covers L1 (Definitions), L2 (Core Concepts), L4 (Fundamental Laws)
 *
 * References:
 *   - O'Connor & Kleyner, "Practical Reliability Engineering" (2012)
 *   - MIL-HDBK-217F, "Reliability Prediction of Electronic Equipment"
 *   - JEDEC JESD74A, "Early Life Failure Rate Calculation"
 *   - ISO 12489:2013, "Petroleum industries — Reliability modelling"
 *
 * Key definitions:
 *   R(t)      = Reliability at time t (probability of survival)
 *   F(t)      = Unreliability (CDF of failure times)
 *   λ(t)      = Instantaneous failure rate (hazard function)
 *   MTTF      = Mean Time To Failure (non-repairable)
 *   MTBF      = Mean Time Between Failures (repairable)
 *   MTTR      = Mean Time To Repair
 *   FIT       = Failures In Time (per 10^9 device-hours)
 *   A         = Availability = MTBF/(MTBF+MTTR)
 */

#ifndef RELIABILITY_H
#define RELIABILITY_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L1: Core Reliability Types ─────────────────────────────────────── */

/** Distribution families for lifetime modeling */
typedef enum {
    RELIABILITY_DIST_EXPONENTIAL = 0,  /* Constant failure rate */
    RELIABILITY_DIST_WEIBULL,          /* Bathtub-capable (β<1, β=1, β>1) */
    RELIABILITY_DIST_LOGNORMAL,        /* Degradation/fatigue modes */
    RELIABILITY_DIST_NORMAL,           /* Wear-out with small variance */
    RELIABILITY_DIST_GAMMA,            /* Standby redundancy systems */
    RELIABILITY_DIST_COUNT
} reliability_dist_t;

/** Bathtub curve phases (L2 core concept) */
typedef enum {
    BATHTUB_PHASE_INFANT_MORTALITY = 0,  /* Decreasing λ(t), β<1 */
    BATHTUB_PHASE_USEFUL_LIFE,            /* Constant λ(t), β=1 (exponential) */
    BATHTUB_PHASE_WEAROUT                 /* Increasing λ(t), β>1 */
} bathtub_phase_t;

/** Failure severity classification (per MIL-STD-1629A) */
typedef enum {
    FAILURE_SEVERITY_CATASTROPHIC = 0,  /* Complete loss of function/safety */
    FAILURE_SEVERITY_CRITICAL,          /* Major degradation */
    FAILURE_SEVERITY_MARGINAL,          /* Partial degradation */
    FAILURE_SEVERITY_MINOR              /* No significant impact */
} failure_severity_t;

/** Failure mode with mechanism and effect (L1/L2) */
typedef struct {
    const char *mode_name;           /* e.g., "Gate oxide breakdown" */
    const char *mechanism;           /* e.g., "TDDB" */
    const char *effect;              /* e.g., "Increased leakage current" */
    failure_severity_t severity;
    double occurrence_probability;   /* Estimated probability [0,1] */
} failure_mode_t;

/** Core reliability metrics (L1 definitions) */
typedef struct {
    double mttf;          /* Mean Time To Failure [hours] */
    double mtbf;          /* Mean Time Between Failures [hours] */
    double mttr;          /* Mean Time To Repair [hours] */
    double failure_rate;  /* λ [failures/hour] */
    double fit_rate;      /* Failures In Time [per 10^9 hours] */
    double availability;  /* Steady-state availability A = MTBF/(MTBF+MTTR) */
    double reliability_t; /* R(t) at a specified mission time */
    double mission_time;  /* The t used for reliability_t */
} reliability_metrics_t;

/** Bathtub curve model parameters */
typedef struct {
    double infant_mortality_lambda;  /* λ during infant mortality (high) */
    double infant_mortality_duration; /* Duration of infant mortality phase [h] */
    double useful_life_lambda;        /* Constant λ during useful life */
    double useful_life_duration;      /* Duration of useful life [h] */
    double wearout_beta;              /* Weibull shape for wearout (β>1) */
    double wearout_eta;               /* Weibull scale for wearout [h] */
    double transition_1;              /* Time of infant→useful transition */
    double transition_2;              /* Time of useful→wearout transition */
} bathtub_curve_t;

/* ─── L2: Reliability Functions ─────────────────────────────────────── */

/**
 * Compute reliability R(t) = 1 - F(t) for exponential distribution.
 *
 * R(t) = exp(-λt), where λ is the constant failure rate.
 *
 * @param lambda  Constant failure rate [failures/hour]
 * @param t       Mission time [hours]
 * @return        R(t) in [0, 1]
 *
 * Theorem source: Exponential failure law (Davis, 1952).
 * Complexity: O(1)
 */
double reliability_exponential(double lambda, double t);

/**
 * Compute cumulative failure probability F(t) = 1 - R(t).
 *
 * @param lambda  Constant failure rate
 * @param t       Mission time
 * @return        F(t) in [0, 1]
 */
double unreliability_exponential(double lambda, double t);

/**
 * Compute Weibull reliability R(t) = exp(-(t/η)^β).
 *
 * @param beta   Shape parameter (β > 0)
 * @param eta    Scale parameter (η > 0) [hours]
 * @param t      Mission time [hours]
 * @return       R(t) in [0, 1]
 *
 * Theorem: Weibull (1951). β<1 → infant mortality, β=1 → exponential, β>1 → wearout.
 * Complexity: O(1)
 */
double reliability_weibull(double beta, double eta, double t);

/**
 * Compute Weibull hazard rate λ(t) = (β/η)·(t/η)^(β-1).
 *
 * @param beta   Shape parameter
 * @param eta    Scale parameter [hours]
 * @param t      Time [hours]
 * @return       λ(t) [failures/hour]
 */
double hazard_weibull(double beta, double eta, double t);

/**
 * Compute lognormal reliability R(t) = 1 - Φ((ln(t)-μ)/σ).
 *
 * @param mu     Location parameter (mean of ln(t))
 * @param sigma  Scale parameter (std of ln(t))
 * @param t      Mission time
 * @return       R(t) in [0, 1]
 *
 * Uses the standard normal CDF approximation (Abramowitz & Stegun 26.2.17).
 * Complexity: O(1)
 */
double reliability_lognormal(double mu, double sigma, double t);

/**
 * Compute reliability for a 2-parameter gamma distribution.
 * R(t) = 1 - Γ(k, t/θ)/Γ(k), where Γ(k, z) is the upper incomplete gamma.
 *
 * Uses series expansion for the regularized incomplete gamma function.
 *
 * @param shape  Shape parameter k > 0
 * @param scale  Scale parameter θ > 0
 * @param t      Mission time
 * @return       R(t) in [0, 1]
 * Complexity: O(k) via series expansion
 */
double reliability_gamma(double shape, double scale, double t);

/* ─── L4: Fundamental Reliability Laws ──────────────────────────────── */

/**
 * Compute MTTF from failure data using the area-under-R(t) theorem.
 *
 * MTTF = ∫₀^∞ R(t) dt
 *
 * For exponential: MTTF = 1/λ
 * For Weibull:     MTTF = η·Γ(1 + 1/β)
 *
 * @param dist      Distribution type
 * @param params    Distribution-specific parameter array
 *                  (exp: params[0]=λ; weibull: params[0]=β,params[1]=η)
 * @return          MTTF [hours], or NAN on invalid input
 *
 * Theorem: Cox (1962) renewal theory.
 */
double compute_mttf(reliability_dist_t dist, const double params[], size_t n_params);

/**
 * Compute steady-state availability A = MTBF / (MTBF + MTTR).
 *
 * This is the long-run fraction of time the system is operational.
 *
 * @param mtbf  Mean Time Between Failures [hours]
 * @param mttr  Mean Time To Repair [hours]
 * @return      Availability in [0, 1]
 *
 * Theorem: Barlow & Proschan (1965).
 * Complexity: O(1)
 */
double compute_availability(double mtbf, double mttr);

/**
 * Convert failure rate to FIT (Failures In Time).
 *
 * 1 FIT = 1 failure per 10^9 device-hours.
 *
 * @param failure_rate  λ [failures/hour]
 * @return              FIT rate [per 10^9 hours]
 */
double lambda_to_fit(double failure_rate);

/**
 * Compute bathtub curve hazard rate at time t.
 *
 * λ(t) = {
 *     λ_infant·exp(-α·t) + λ_useful,                   t < t1
 *     λ_useful,                                         t1 ≤ t < t2
 *     λ_useful + (β/η)·((t-t2)/η)^(β-1),               t ≥ t2
 * }
 *
 * This is the piecewise bathtub model (O'Connor & Kleyner 2012).
 *
 * @param bathtub  Bathtub curve parameters
 * @param t        Time [hours]
 * @return         λ(t) [failures/hour]
 */
double bathtub_hazard(const bathtub_curve_t *bathtub, double t);

/**
 * Estimate component failure rate using MIL-HDBK-217F stress method.
 *
 * λ_p = λ_b · π_T · π_Q · π_E
 *
 * where λ_b is the base failure rate and π factors account for temperature,
 * quality, and environment.
 *
 * @param lambda_base    Base failure rate from part type
 * @param pi_temperature Temperature stress factor
 * @param pi_quality     Quality factor
 * @param pi_environment Environment factor
 * @return               Predicted failure rate
 *
 * Reference: MIL-HDBK-217F Notice 2 (1995).
 * Complexity: O(1)
 */
double mil_hdbk_217_failure_rate(double lambda_base, double pi_temperature,
                                  double pi_quality, double pi_environment);

/* ─── L2: Burn-in Optimization ──────────────────────────────────────── */

/**
 * Compute conditional reliability for burn-in survivors.
 *
 * R(t | T_burnin) = R(T_burnin + t) / R(T_burnin)
 *
 * This is the probability of surviving an additional mission time t
 * given survival through burn-in period T_burnin.
 *
 * @param beta        Weibull shape parameter
 * @param eta         Weibull scale parameter [hours]
 * @param t_burnin     Burn-in duration [hours]
 * @param t_mission   Mission time after burn-in [hours]
 * @return            Conditional reliability in [0, 1]
 *
 * Theorem: Conditional probability (Bayes).
 * Complexity: O(1)
 */
double conditional_reliability_burnin(double beta, double eta,
                                       double t_burnin, double t_mission);

/**
 * Compute optimal burn-in duration by minimizing total cost.
 *
 * Total cost = C_burnin·T_burnin + C_failure·(1 - R_cond(T_burnin, T_mission))
 *
 * Uses golden-section search to find the optimal T_burnin.
 *
 * @param beta        Weibull shape (must be β < 1 for infant mortality)
 * @param eta         Weibull scale [hours]
 * @param t_mission   Required mission time [hours]
 * @param cost_burnin Cost per hour of burn-in
 * @param cost_failure Cost of field failure
 * @param t_opt       [out] Optimal burn-in duration [hours]
 * @return            Minimum total cost
 *
 * Reference: Jensen & Petersen (1982), Nguyen & Murthy (1982).
 * Complexity: O(log(T_max/ε)) via golden-section search
 */
double optimize_burnin_duration(double beta, double eta, double t_mission,
                                 double cost_burnin, double cost_failure,
                                 double *t_opt);

/* ─── L7: Application Helpers ───────────────────────────────────────── */

/**
 * Compute system reliability metrics from a set of observed failure times.
 *
 * This is the "empirical reliability" from field/lab data:
 *   - MTTF = (1/n)·Σ t_i  (for complete data)
 *   - R(t) estimated by proportion surviving past t
 *
 * @param times     Array of failure times (sorted ascending)
 * @param n         Number of observed times
 * @param t         Mission time for R(t) estimate
 * @param metrics   [out] Computed metrics
 * @return          0 on success, -1 on invalid input
 *
 * Application: Field reliability analysis for automotive ECU (AEC-Q100 context).
 */
int empirical_reliability_metrics(const double *times, size_t n,
                                   double t, reliability_metrics_t *metrics);

/**
 * Compute confidence bounds for exponential MTTF using χ² distribution.
 *
 * Lower: 2·T / χ²(α/2, 2r+2)
 * Upper: 2·T / χ²(1-α/2, 2r)
 *
 * where T = total test time, r = number of failures.
 *
 * @param total_time  Total accumulated test time [hours]
 * @param n_failures  Number of observed failures
 * @param confidence  Confidence level (e.g., 0.90 for 90%)
 * @param lower       [out] Lower confidence bound for MTTF
 * @param upper       [out] Upper confidence bound for MTTF
 * @return            0 on success, -1 on invalid input
 *
 * Reference: Epstein & Sobel (1953).
 * Complexity: O(1) using χ² approximation
 */
int mttf_confidence_bounds_exponential(double total_time, size_t n_failures,
                                        double confidence,
                                        double *lower, double *upper);

#ifdef __cplusplus
}
#endif

#endif /* RELIABILITY_H */
