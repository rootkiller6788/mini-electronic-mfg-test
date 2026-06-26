/**
 * reliability_core.c — Core Reliability Metrics and Bathtub Model
 *
 * Implements L1 (Definitions), L2 (Core Concepts: bathtub curve,
 * burn-in), L4 (Fundamental Laws: exponential failure law, MIL-HDBK-217).
 *
 * Each function implements one independent reliability engineering concept.
 */

#include "reliability.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_E
#define M_E 2.71828182845904523536
#endif

/* ─── L1: Exponential Distribution Functions ─────────────────────────── */

/*
 * Exponential reliability: R(t) = exp(-λt)
 *
 * This is the simplest and most fundamental reliability function.
 * Under the exponential model, the failure rate λ is constant,
 * corresponding to the "useful life" phase of the bathtub curve.
 *
 * Theorem: For a Poisson failure process with rate λ, the time to first
 * failure follows an exponential distribution (memoryless property:
 * P(T > t+s | T > s) = P(T > t)).
 *
 * Reference: Davis, D.J. (1952), "An analysis of some failure data."
 *            JASA 47, pp. 113-150.
 */
double reliability_exponential(double lambda, double t)
{
    if (lambda <= 0.0 || t < 0.0) return NAN;
    return exp(-lambda * t);
}

double unreliability_exponential(double lambda, double t)
{
    double r = reliability_exponential(lambda, t);
    if (isnan(r)) return NAN;
    return 1.0 - r;
}

/* ─── L3: Weibull Reliability and Hazard ─────────────────────────────── */

/*
 * Weibull reliability: R(t) = exp(-(t/η)^β)
 *
 * The Weibull distribution (Weibull 1951) is the most versatile lifetime
 * distribution. Its shape parameter β determines the failure rate behavior:
 *   β < 1 → decreasing λ(t) → infant mortality (DFR)
 *   β = 1 → constant λ(t) → useful life (CFR) — reduces to exponential
 *   β > 1 → increasing λ(t) → wearout (IFR)
 *
 * The scale parameter η is the "characteristic life" — the time at which
 * 63.2% of the population has failed (regardless of β).
 */
double reliability_weibull(double beta, double eta, double t)
{
    if (beta <= 0.0 || eta <= 0.0 || t < 0.0) return NAN;
    double x = t / eta;
    return exp(-pow(x, beta));
}

/*
 * Weibull hazard function:
 *
 *   λ(t) = f(t)/R(t) = (β/η)·(t/η)^(β-1)
 *
 * This is the instantaneous failure rate and is the key diagnostic
 * tool for identifying failure regimes:
 *   - β<1: λ(t) decreases monotonically (burn-in removes weak units)
 *   - β=1: λ(t) = 1/η constant (random failures during useful life)
 *   - β>1: λ(t) increases → wearout after characteristic life
 *
 * The hazard function uniquely determines the distribution.
 */
double hazard_weibull(double beta, double eta, double t)
{
    if (beta <= 0.0 || eta <= 0.0 || t < 0.0) return NAN;
    if (t == 0.0 && beta < 1.0) return INFINITY;  /* Pole at t=0 for β<1 */
    if (t == 0.0 && beta > 1.0) return 0.0;       /* Zero at t=0 for β>1 */
    if (t == 0.0 && beta == 1.0) return 1.0 / eta; /* Constant for β=1 */
    return (beta / eta) * pow(t / eta, beta - 1.0);
}

/* ─── L3: Lognormal Reliability ─────────────────────────────────────── */

/*
 * Helper: standard normal CDF using Hart's approximation (Abramowitz &
 * Stegun 26.2.17 with absolute error < 7.5e-8).
 *
 * Φ(x) = P(Z ≤ x), where Z ~ N(0,1)
 */
static double std_normal_cdf(double x)
{
    /* Hart (1968) rational approximation — Algorithm AS 66 */
    const double p = 0.3275911;
    const double a1 = 0.254829592;
    const double a2 = -0.284496736;
    const double a3 = 1.421413741;
    const double a4 = -1.453152027;
    const double a5 = 1.061405429;

    int sign = (x < 0) ? -1 : 1;
    x = fabs(x);

    double t = 1.0 / (1.0 + p * x);
    double phi = 1.0 - ((((a5 * t + a4) * t + a3) * t + a2) * t + a1) * t
                       * exp(-0.5 * x * x) / sqrt(2.0 * M_PI);

    return (sign > 0) ? phi : (1.0 - phi);
}

/*
 * Lognormal reliability:
 *
 *   R(t) = 1 - Φ((ln(t) - μ)/σ)
 *
 * where μ = E[ln(T)] is the log-mean and σ = SD[ln(T)] is the log-std.
 *
 * The lognormal distribution models degradation/fatigue processes where
 * failure occurs when accumulated damage exceeds a threshold. By the
 * multiplicative central limit theorem, products of many independent
 * random variables approach a lognormal distribution.
 *
 * Used extensively for:
 *   - Semiconductor electromigration lifetime
 *   - Fatigue crack growth (ΔK-driven)
 *   - Recovery times in repairable systems
 *
 * Reference: Goldthwaite, L.R. (1961), "Failure rate study for the
 *            lognormal lifetime model." Proc. 7th Natl. Symp. Reliab. QC.
 */
double reliability_lognormal(double mu, double sigma, double t)
{
    if (sigma <= 0.0 || t <= 0.0) return NAN;
    double z = (log(t) - mu) / sigma;
    return 1.0 - std_normal_cdf(z);
}

/*
 * Gamma reliability: R(t) = 1 - Γ(k, t/θ)/Γ(k)
 *
 * Uses the series representation of the regularized incomplete gamma
 * function P(a, x) = γ(a, x)/Γ(a):
 *
 *   P(a, x) = exp(-x)·x^a · Σ_{j=0}^∞ x^j / Γ(a+j+1)
 *
 * The gamma distribution models standby redundancy: if a system has
 * k identical components in cold standby (one active, k-1 in standby),
 * the system lifetime is Gamma(k, θ) where θ = 1/λ.
 *
 * Reference: Barlow & Proschan (1965), "Mathematical Theory of Reliability."
 */
double reliability_gamma(double shape, double scale, double t)
{
    if (shape <= 0.0 || scale <= 0.0 || t < 0.0) return NAN;
    if (t == 0.0) return 1.0;  /* R(0) = 1 always */

    double x = t / scale;
    double a = shape;

    /* Use series expansion for P(a, x) */
    /* P(a, x) = exp(-x) * x^a * sum_{j=0}^∞ x^j / Γ(a+j+1) */
    /* Compute ln(Gamma(a)) via Stirling's approximation for speed */

    double log_Gamma_a;
    if (a < 0.5) {
        /* Use recurrence Γ(a) = Γ(a+1)/a */
        double ga = tgamma(a + 1.0);
        log_Gamma_a = log(ga) - log(a);
    } else {
        log_Gamma_a = lgamma(a);
    }

    double sum = 1.0 / exp(log_Gamma_a);
    double term = sum;
    double gj = log_Gamma_a;

    for (int j = 1; j <= 200; j++) {
        /* Γ(a+j) = Gamma(a+j-1) * (a+j-1) */
        gj += log(a + j - 1.0);
        term = term * x / exp(log(a + j - 1.0));
        /* Better: term_j = term_{j-1} * x / (a+j-1) but use exp for stability */
        double ratio = x / (a + j - 1.0);
        term = term * ratio;
        sum += term;

        if (term / sum < 1e-15) break;  /* Convergence check */
    }

    double P = exp(-x + a * log(x)) * sum;
    if (P > 1.0) P = 1.0;
    if (P < 0.0) P = 0.0;

    return 1.0 - P;
}

/* ─── L4: MTTF via Integration Theorem ───────────────────────────────── */

/*
 * MTTF = ∫₀^∞ R(t) dt
 *
 * For the exponential distribution: MTTF = 1/λ
 * For the Weibull distribution:      MTTF = η · Γ(1 + 1/β)
 *
 * This fundamental relationship (Cox 1962) derives from integration by parts:
 *   MTTF = E[T] = ∫₀^∞ t·f(t) dt = ∫₀^∞ R(t) dt
 *
 * For the gamma distribution: MTTF = k·θ
 * For the lognormal:           MTTF = exp(μ + σ²/2)
 */
double compute_mttf(reliability_dist_t dist, const double params[],
                    size_t n_params)
{
    if (params == NULL) return NAN;

    switch (dist) {
    case RELIABILITY_DIST_EXPONENTIAL: {
        if (n_params < 1) return NAN;
        double lambda = params[0];
        if (lambda <= 0.0) return NAN;
        return 1.0 / lambda;
    }
    case RELIABILITY_DIST_WEIBULL: {
        if (n_params < 2) return NAN;
        double beta = params[0];
        double eta  = params[1];
        if (beta <= 0.0 || eta <= 0.0) return NAN;
        return eta * tgamma(1.0 + 1.0 / beta);
    }
    case RELIABILITY_DIST_LOGNORMAL: {
        if (n_params < 2) return NAN;
        double mu = params[0];
        double sigma = params[1];
        if (sigma <= 0.0) return NAN;
        return exp(mu + 0.5 * sigma * sigma);
    }
    case RELIABILITY_DIST_GAMMA: {
        if (n_params < 2) return NAN;
        double shape = params[0];
        double scale = params[1];
        if (shape <= 0.0 || scale <= 0.0) return NAN;
        return shape * scale;
    }
    case RELIABILITY_DIST_NORMAL: {
        if (n_params < 2) return NAN;
        /* Normal MTTF = μ (assuming P(T<0) negligible) */
        return params[0];
    }
    default:
        return NAN;
    }
}

/* ─── L1/L4: Availability ────────────────────────────────────────────── */

/*
 * Steady-state availability:
 *
 *   A = MTBF / (MTBF + MTTR)
 *
 * This is the long-run proportion of time that a repairable system is
 * operational. It is derived from the alternating renewal process:
 *   - Uptime ~ Exp(1/MTBF) or any distribution with mean MTBF
 *   - Downtime ~ any distribution with mean MTTR
 *
 * Barlow & Proschan (1965) proved that for any uptime/downtime
 * distributions with finite means, the long-run availability is:
 *   lim_{t→∞} (1/t) ∫₀^t I(up at s) ds = MTBF/(MTBF+MTTR)
 *
 * Key insight: availability depends on the ratio MTTR/MTBF, not on
 * the absolute values. Reducing MTTR is often more cost-effective
 * than increasing MTBF.
 */
double compute_availability(double mtbf, double mttr)
{
    if (mtbf <= 0.0 || mttr < 0.0) return NAN;
    return mtbf / (mtbf + mttr);
}

/*
 * FIT (Failures In Time) conversion:
 *
 *   1 FIT = 1 failure per 10^9 device-hours
 *
 * This is the standard unit for semiconductor reliability.
 * For reference:
 *   - High-reliability automotive IC: < 10 FIT
 *   - Commercial IC: 100-1000 FIT
 *   - System-level (board): 5000-50000 FIT
 *
 * FIT = λ [failures/hour] × 10^9
 */
double lambda_to_fit(double failure_rate)
{
    if (failure_rate < 0.0) return NAN;
    return failure_rate * 1.0e9;
}

/*
 * Bathtub curve hazard function (piecewise model):
 *
 * λ(t) = λ_infant·exp(-α·t) + λ_useful                          (0 ≤ t < t1)
 *        λ_useful                                                (t1 ≤ t < t2)
 *        λ_useful + (β/η)·((t-t2)/η)^(β-1)                      (t ≥ t2)
 *
 * This piecewise model captures the three classical phases:
 *   1. Infant mortality (decreasing λ): early failures from manufacturing
 *      defects, weak components. Modeled as exponentially decaying excess.
 *   2. Useful life (constant λ): random failures at constant rate.
 *   3. Wearout (increasing λ): Weibull wearout as components age.
 *
 * The bathtub curve is the central conceptual model in reliability
 * engineering (O'Connor & Kleyner, 2012).
 */
double bathtub_hazard(const bathtub_curve_t *bathtub, double t)
{
    if (bathtub == NULL || t < 0.0) return NAN;

    if (t < bathtub->transition_1) {
        /* Infant mortality: exponential decay of excess failures */
        double excess = bathtub->infant_mortality_lambda *
                        exp(-t / bathtub->infant_mortality_duration);
        return excess + bathtub->useful_life_lambda;
    } else if (t < bathtub->transition_2) {
        /* Useful life: constant failure rate */
        return bathtub->useful_life_lambda;
    } else {
        /* Wearout: Weibull hazard starting at t2 */
        double t_effective = t - bathtub->transition_2;
        double beta = bathtub->wearout_beta;
        double eta  = bathtub->wearout_eta;
        double wearout_hazard = 0.0;

        if (t_effective > 0.0) {
            wearout_hazard = (beta / eta) *
                             pow(t_effective / eta, beta - 1.0);
        }
        return bathtub->useful_life_lambda + wearout_hazard;
    }
}

/*
 * MIL-HDBK-217F parts stress prediction method:
 *
 *   λ_p = λ_b · π_T · π_Q · π_E
 *
 * This empirical model predicts component failure rates based on
 * base failure rate (λ_b, depends on part type and technology) and
 * "π-factors" that account for:
 *   π_T — Temperature stress (junction temperature effect)
 *   π_Q — Quality level (screening/burn-in benefit)
 *   π_E — Environment (ground benign, airborne, space, etc.)
 *
 * While MIL-HDBK-217F is no longer maintained by DoD (not updated since
 * 1995), it remains widely used as a baseline in commercial and
 * automotive electronics (AEC-Q100 qualification references its
 * methodology).
 *
 * Reference: MIL-HDBK-217F Notice 2 (1995).
 */
double mil_hdbk_217_failure_rate(double lambda_base, double pi_temperature,
                                  double pi_quality, double pi_environment)
{
    if (lambda_base < 0.0 || pi_temperature < 1.0 ||
        pi_quality < 0.0 || pi_environment < 1.0)
        return NAN;
    return lambda_base * pi_temperature * pi_quality * pi_environment;
}

/* ─── L2: Burn-in Optimization ───────────────────────────────────────── */

/*
 * Conditional reliability of burn-in survivors:
 *
 *   R(t_mission | T_burnin) = exp(-((T_burnin + t_mission)/η)^β) /
 *                              exp(-(T_burnin/η)^β)
 *
 * This quantifies the benefit of burn-in: weak units fail during burn-in,
 * so survivors have higher reliability during the mission. The improvement
 * is most dramatic for β < 1 (infant mortality regime).
 *
 * For β < 1, the hazard rate decreases with time, so conditioning on
 * survival during burn-in gives higher R(t_mission | T_burnin) than
 * R(t_mission) for a new unit.
 *
 * For β = 1 (exponential), the memoryless property gives no benefit:
 * R(t | T) = R(t) — burn-in provides no improvement for constant hazard.
 */
double conditional_reliability_burnin(double beta, double eta,
                                       double t_burnin, double t_mission)
{
    if (beta <= 0.0 || eta <= 0.0 || t_burnin < 0.0 || t_mission < 0.0)
        return NAN;

    double R_burnin = reliability_weibull(beta, eta, t_burnin);
    if (R_burnin <= 0.0) return 0.0;  /* No survivors */

    double R_total = reliability_weibull(beta, eta, t_burnin + t_mission);
    return R_total / R_burnin;
}

/*
 * Optimal burn-in duration via golden-section search (Kiefer 1953).
 *
 * Minimizes: C(T) = C_burnin·T + C_failure·[1 - R_cond(T, T_mission)]
 *
 * where C_burnin is the cost per hour of burn-in (including testing
 * equipment, energy, delayed delivery) and C_failure is the cost of
 * a field failure (warranty, recall, reputation).
 *
 * The cost-minimizing burn-in time balances the cost of testing against
 * the cost of field failures. For β < 1, the optimum is finite;
 * for β ≥ 1, the optimum is 0 (no burn-in benefit).
 *
 * Golden-section search converges to ε tolerance in O(log(1/ε)) iterations.
 * We use ε = 0.01 hours here.
 *
 * Reference: Nguyen, D.G. & Murthy, D.N.P. (1982),
 *            "Optimal burn-in time to minimize cost for products sold
 *            under warranty." IIE Transactions.
 */
double optimize_burnin_duration(double beta, double eta, double t_mission,
                                 double cost_burnin, double cost_failure,
                                 double *t_opt)
{
    if (beta <= 0.0 || eta <= 0.0 || t_mission <= 0.0 ||
        cost_burnin <= 0.0 || cost_failure <= 0.0 || t_opt == NULL)
        return NAN;

    /* For β ≥ 1, burn-in provides no benefit (memoryless or increasing hazard) */
    if (beta >= 1.0) {
        *t_opt = 0.0;
        return cost_failure * (1.0 - reliability_weibull(beta, eta, t_mission));
    }

    const double golden_ratio = 0.618033988749895;
    const double tol = 0.01;

    /* Search range: [0, 3*eta] — burn-in longer than 3η rarely optimal */
    double a = 0.0;
    double b = 3.0 * eta;

    /* Cost function: C(T) = C_burnin·T + C_failure·(1 - R_cond(T)) */
    /* Inline the computation at each evaluation point */

    double c = b - golden_ratio * (b - a);
    double d = a + golden_ratio * (b - a);

    while (fabs(b - a) > tol) {
        double Rc = conditional_reliability_burnin(beta, eta, c, t_mission);
        double fc = cost_burnin * c + cost_failure * (1.0 - Rc);

        double Rd = conditional_reliability_burnin(beta, eta, d, t_mission);
        double fd = cost_burnin * d + cost_failure * (1.0 - Rd);

        if (fc < fd) {
            b = d;
            d = c;
            c = b - golden_ratio * (b - a);
        } else {
            a = c;
            c = d;
            d = a + golden_ratio * (b - a);
        }
    }

    *t_opt = (a + b) / 2.0;
    double R_opt = conditional_reliability_burnin(beta, eta, *t_opt, t_mission);
    return cost_burnin * (*t_opt) + cost_failure * (1.0 - R_opt);
}

/* ─── L7: Empirical Reliability from Field/Lab Data ──────────────────── */

/*
 * Compute empirical reliability metrics from observed failure times.
 *
 * MTTF_empirical = (1/n) · Σ t_i
 * R_empirical(t) = n_survive(t) / n
 *
 * This is the simplest non-parametric reliability estimate.
 * It is unbiased for complete data (no censoring).
 *
 * Application context (L7): Field reliability analysis for automotive
 * ECUs. AEC-Q100 qualification data is typically complete (all units
 * tested to failure), so the empirical MTTF is directly computable.
 *
 * For censored data, use Kaplan-Meier (see life_data.c).
 */
int empirical_reliability_metrics(const double *times, size_t n,
                                   double t, reliability_metrics_t *metrics)
{
    if (times == NULL || n == 0 || metrics == NULL) return -1;
    if (t < 0.0) return -1;

    memset(metrics, 0, sizeof(*metrics));

    /* Compute MTTF as mean of times */
    double sum = 0.0;
    size_t n_survive = 0;
    double min_time = times[0];
    double max_time = times[0];

    for (size_t i = 0; i < n; i++) {
        if (times[i] < 0.0) return -1;
        sum += times[i];
        if (times[i] > t) n_survive++;
        if (times[i] < min_time) min_time = times[i];
        if (times[i] > max_time) max_time = times[i];
    }

    double mttf = sum / (double)n;
    double R_t = (double)n_survive / (double)n;
    double lambda_hat = 1.0 / mttf;

    metrics->mttf = mttf;
    metrics->mtbf = mttf;          /* Non-repairable: MTBF = MTTF */
    metrics->mttr = 0.0;           /* Non-repairable: no repair */
    metrics->failure_rate = lambda_hat;
    metrics->fit_rate = lambda_hat * 1.0e9;
    metrics->availability = 1.0;   /* Non-repairable is always "available" until fail */
    metrics->reliability_t = R_t;
    metrics->mission_time = t;

    return 0;
}

/*
 * Confidence bounds for exponential MTTF (Epstein & Sobel 1953).
 *
 * For Type II censored data (r failures out of n units, test stops at
 * r-th failure), the total time on test is:
 *   T = Σ_{i=1}^r t_i + (n-r)·t_r
 *
 * Then 2·T/MTTF ~ χ²(2r), giving:
 *   Lower: 2·T / χ²_{1-α/2, 2r}
 *   Upper: 2·T / χ²_{α/2, 2r+2}
 *
 * For complete data (r = n), T = Σ t_i and the bounds use 2n and 2n+2 df.
 *
 * We use the Wilson-Hilferty χ² approximation for percentile computation:
 *   χ²_p,ν ≈ ν·(1 - 2/(9ν) + z_p·√[2/(9ν)])³
 *
 * where z_p is the standard normal percentile.
 */
int mttf_confidence_bounds_exponential(double total_time, size_t n_failures,
                                        double confidence,
                                        double *lower, double *upper)
{
    if (total_time <= 0.0 || n_failures == 0 ||
        confidence <= 0.0 || confidence >= 1.0 ||
        lower == NULL || upper == NULL)
        return -1;

    /* Standard normal percentiles for two-sided (1-α) interval */
    double alpha = 1.0 - confidence;
    double z_lower = 0.0, z_upper = 0.0;

    /* Normal quantile approximation (Abramowitz & Stegun 26.2.23, error < 4.5e-4).
     * The rational approximation works for p ≥ 0.5. For p < 0.5, use symmetry:
     * z(p) = -z(1-p). */
    {
        /* For lower tail p = α/2 (typically 0.05): use p' = 1-α/2, compute z, negate */
        double p0 = alpha / 2.0;
        double p0_use = (p0 < 0.5) ? (1.0 - p0) : p0;
        {
            double t0 = sqrt(log(1.0 / ((1.0 - p0_use) * (1.0 - p0_use))));
            double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
            double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
            double num0 = c0 + c1 * t0 + c2 * t0 * t0;
            double den0 = 1.0 + d1 * t0 + d2 * t0 * t0 + d3 * t0 * t0 * t0;
            double z0 = t0 - num0 / den0;
            z_lower = (p0 < 0.5) ? -z0 : z0;
        }

        /* For upper tail p = 1-α/2 (typically 0.95): works directly */
        double p1 = 1.0 - alpha / 2.0;
        {
            double t1 = sqrt(log(1.0 / ((1.0 - p1) * (1.0 - p1))));
            double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
            double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
            double num1 = c0 + c1 * t1 + c2 * t1 * t1;
            double den1 = 1.0 + d1 * t1 + d2 * t1 * t1 + d3 * t1 * t1 * t1;
            z_upper = t1 - num1 / den1;
        }
    }

    /* Wilson-Hilferty χ² quantile approximation */
    double nu_lower = 2.0 * (double)n_failures;
    double nu_upper = 2.0 * (double)n_failures + 2.0;

    double term_lo = 2.0 / (9.0 * nu_lower);
    double chi2_lower = nu_lower * pow(1.0 - term_lo + z_upper * sqrt(term_lo), 3.0);

    double term_up = 2.0 / (9.0 * nu_upper);
    double chi2_upper = nu_upper * pow(1.0 - term_up + z_lower * sqrt(term_up), 3.0);

    *lower = 2.0 * total_time / chi2_lower;
    *upper = 2.0 * total_time / chi2_upper;

    (void)z_upper; /* Suppress unused warning if no other use */
    return 0;
}
