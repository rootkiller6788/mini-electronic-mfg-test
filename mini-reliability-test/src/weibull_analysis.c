/**
 * weibull_analysis.c — Weibull Distribution and Parameter Estimation
 *
 * Implements L3 (Mathematical Structures: Weibull PDF/CDF/hazard),
 * L4 (Weibull Failure Law), L5 (Algorithms: MLE, Rank Regression,
 * Fisher Information, Likelihood Ratio Test).
 *
 * Each function implements one independent knowledge point from
 * Weibull reliability theory.
 *
 * References:
 *   - Weibull, W. (1951), J. Appl. Mech.
 *   - Cohen, A.C. (1965), Technometrics
 *   - Abernethy, R.B. (2006), "The New Weibull Handbook" (5th ed.)
 *   - Lawless, J.F. (2003), "Statistical Models and Methods for Lifetime Data"
 *   - Nelson, W. (1982), "Applied Life Data Analysis"
 */

#include "weibull.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ─── L3: Weibull Mathematical Functions ─────────────────────────────── */

/*
 * Weibull PDF:
 *
 *   f(t) = (β/η)·((t-γ)/η)^(β-1) · exp(-((t-γ)/η)^β)
 *
 * For β < 1, f(t) → ∞ as t → γ (pole at origin for γ=0).
 * For β = 1, f(t) is exponential.
 * For β > 1, f(t) = 0 at t = γ and has a mode at t = γ + η·(1 - 1/β)^(1/β).
 */
double weibull_pdf(const weibull_params_t *params, double t)
{
    if (params == NULL || params->beta <= 0.0 ||
        params->eta <= 0.0 || params->gamma < 0.0)
        return NAN;

    if (t < params->gamma) return 0.0;

    double x = (t - params->gamma) / params->eta;
    double beta = params->beta;

    if (x == 0.0) {
        if (beta < 1.0) return INFINITY;
        if (beta == 1.0) return 1.0 / params->eta;
        return 0.0;
    }

    double f = (beta / params->eta) * pow(x, beta - 1.0) * exp(-pow(x, beta));
    return f;
}

/*
 * Weibull CDF:
 *
 *   F(t) = 1 - exp(-((t-γ)/η)^β),   t ≥ γ
 *
 * This is the cumulative fraction of the population that has failed by
 * time t. The CDF is the foundation for median rank plotting positions.
 */
double weibull_cdf(const weibull_params_t *params, double t)
{
    if (params == NULL || params->beta <= 0.0 ||
        params->eta <= 0.0 || params->gamma < 0.0)
        return NAN;

    if (t < params->gamma) return 0.0;

    double x = (t - params->gamma) / params->eta;
    return 1.0 - exp(-pow(x, params->beta));
}

double weibull_reliability(const weibull_params_t *params, double t)
{
    double f = weibull_cdf(params, t);
    if (isnan(f)) return NAN;
    return 1.0 - f;
}

double weibull_hazard(const weibull_params_t *params, double t)
{
    if (params == NULL || params->beta <= 0.0 ||
        params->eta <= 0.0 || params->gamma < 0.0)
        return NAN;

    if (t < params->gamma) return 0.0;

    double x = (t - params->gamma) / params->eta;
    if (x == 0.0) {
        if (params->beta < 1.0) return INFINITY;
        if (params->beta == 1.0) return 1.0 / params->eta;
        return 0.0;
    }

    return (params->beta / params->eta) * pow(x, params->beta - 1.0);
}

/*
 * Weibull mean (MTTF):
 *
 *   μ = γ + η · Γ(1 + 1/β)
 *
 * The gamma function Γ(z) is computed via the standard C library's
 * tgamma() function (C99). For β = 1, this reduces to γ + η
 * (exponential MTTF). The mean is infinite for β ≤ 0; for β > 0,
 * the mean exists.
 *
 * For β < 1, MTTF > η (long right tail).
 * For β = 1, MTTF = η (for γ=0).
 * For β > 1, MTTF < η (and approaches η as β → ∞).
 */
double weibull_mean(const weibull_params_t *params)
{
    if (params == NULL || params->beta <= 0.0 || params->eta <= 0.0)
        return NAN;

    return params->gamma + params->eta * tgamma(1.0 + 1.0 / params->beta);
}

/*
 * Weibull variance:
 *
 *   Var = η² · [Γ(1 + 2/β) - Γ²(1 + 1/β)]
 *
 * Variance quantifies the spread of lifetimes. For β = 1, Var = η².
 * As β increases, variance decreases (distribution becomes more peaked).
 */
double weibull_variance(const weibull_params_t *params)
{
    if (params == NULL || params->beta <= 0.0 || params->eta <= 0.0)
        return NAN;

    double g1 = tgamma(1.0 + 1.0 / params->beta);
    double g2 = tgamma(1.0 + 2.0 / params->beta);

    return params->eta * params->eta * (g2 - g1 * g1);
}

/*
 * B-life (BX percent life):
 *
 *   B_X = γ + η · (-ln(1 - X/100))^(1/β)
 *
 * B10 is the time when 10% have failed (90% reliable).
 * B1 is the time when 1% have failed (99% reliable).
 * B63.2 = η (characteristic life, independent of β).
 *
 * B-lives are the standard reliability metric in industry.
 * Automotive often uses B10; aerospace uses B1 or B0.1.
 */
double weibull_b_life(const weibull_params_t *params, double percent)
{
    if (params == NULL || params->beta <= 0.0 || params->eta <= 0.0)
        return NAN;
    if (percent <= 0.0 || percent >= 100.0) return NAN;

    double F = percent / 100.0;
    double ln_R = log(1.0 - F);  /* ln(R) where R = 1-F */
    if (ln_R >= 0.0) return params->gamma;  /* F ≈ 0 means t ≈ gamma */

    double x = pow(-ln_R, 1.0 / params->beta);
    return params->gamma + params->eta * x;
}

/* ─── L5: MLE for Complete Data (2-parameter Weibull) ────────────────── */

/*
 * Profile log-likelihood for given β (complete data):
 *
 *   ℓ_profile(β) = n·ln(β) - n·β·ln(η̂(β)) + (β-1)·Σ ln(t_i) - n
 *
 * where η̂(β) = [(1/n)·Σ t_i^β]^(1/β)
 *
 * We maximize ℓ_profile over β using Newton's method, then
 * compute η̂ from the MLE β̂.
 *
 * The profile likelihood approach (Cohen 1965) reduces the 2-D
 * optimization to a 1-D root-finding problem, improving numerical
 * stability.
 */
int weibull_mle_complete(const double *times, size_t n, weibull_fit_t *fit)
{
    if (times == NULL || n < 2 || fit == NULL) return -1;

    memset(fit, 0, sizeof(*fit));

    /* Check for valid times */
    for (size_t i = 0; i < n; i++) {
        if (times[i] <= 0.0) return -1;
    }

    /* Initial β estimate from coefficient of variation */
    double sum_ln_t = 0.0;
    double sum_ln_t_sq = 0.0;

    for (size_t i = 0; i < n; i++) {
        double ln_t = log(times[i]);
        sum_ln_t += ln_t;
        sum_ln_t_sq += ln_t * ln_t;
    }

    double mean_ln = sum_ln_t / (double)n;
    double var_ln = sum_ln_t_sq / (double)n - mean_ln * mean_ln;
    double beta = (var_ln > 0.0) ? (M_PI / sqrt(6.0 * var_ln)) : 1.0;
    if (beta < 0.1) beta = 0.1;
    if (beta > 10.0) beta = 10.0;

    /* Newton-Raphson on profile log-likelihood score function */
    const int max_iter = 100;
    const double tol = 1e-8;

    for (int iter = 0; iter < max_iter; iter++) {
        /* Compute sum_t_beta, sum_t_beta_ln_t, sum_t_beta_ln_t_sq */
        double sum_tb = 0.0, sum_tb_lnt = 0.0, sum_tb_lnt2 = 0.0;

        for (size_t i = 0; i < n; i++) {
            double tb = pow(times[i], beta);
            double ln_t = log(times[i]);
            sum_tb += tb;
            sum_tb_lnt += tb * ln_t;
            sum_tb_lnt2 += tb * ln_t * ln_t;
        }

        double mean_tb = sum_tb / (double)n;
        (void)mean_tb; /* Available for profile log-likelihood evaluation */

        /* Score: ∂ℓ/∂β = n/β + Σ ln(t_i) - n·Σ(t_i^β·ln(t_i))/Σ(t_i^β) */
        double score = (double)n / beta + sum_ln_t -
                       (double)n * sum_tb_lnt / sum_tb;

        /* Hessian: ∂²ℓ/∂β² = -n/β² - n·[Σ(t_i^β·ln²t_i)/Σ(t_i^β) -
                                     (Σ(t_i^β·ln t_i)/Σ(t_i^β))²] */
        double hess = -(double)n / (beta * beta) -
                      (double)n * (sum_tb_lnt2 / sum_tb -
                                   (sum_tb_lnt / sum_tb) * (sum_tb_lnt / sum_tb));

        if (fabs(hess) < 1e-15) break;

        double step = -score / hess;

        /* Step halving for robustness */
        double lambda = 1.0;
        for (int halve = 0; halve < 10; halve++) {
            double new_beta = beta + lambda * step;
            if (new_beta > 0.05 && new_beta < 50.0) break;
            lambda *= 0.5;
        }

        beta += lambda * step;
        if (beta < 0.05) beta = 0.05;
        if (beta > 50.0) beta = 50.0;

        if (fabs(step) < tol * beta) {
            fit->converged = 1;
            break;
        }
        fit->iterations = iter + 1;
    }

    /* Compute η̂ from β̂ */
    double sum_tb = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum_tb += pow(times[i], beta);
    }
    double eta = pow(sum_tb / (double)n, 1.0 / beta);

    fit->fit.beta = beta;
    fit->fit.eta = eta;
    fit->fit.gamma = 0.0;

    /* Compute log-likelihood */
    double ll = (double)n * log(beta) - (double)n * beta * log(eta);
    for (size_t i = 0; i < n; i++) {
        ll += (beta - 1.0) * log(times[i]) - pow(times[i] / eta, beta);
    }
    fit->log_likelihood = ll;

    /* AIC = -2·ℓ + 2·k, k=2 parameters */
    fit->aic = -2.0 * ll + 4.0;
    /* BIC = -2·ℓ + k·ln(n) */
    fit->bic = -2.0 * ll + 2.0 * log((double)n);

    /* Covariance from observed Fisher information (inverse of -Hessian at MLE) */
    /* Recompute Hessian at optimum */
    sum_tb = 0.0;
    double sum_tb_lnt = 0.0, sum_tb_lnt2 = 0.0;
    for (size_t i = 0; i < n; i++) {
        double tb = pow(times[i], beta);
        double ln_t = log(times[i]);
        sum_tb += tb;
        sum_tb_lnt += tb * ln_t;
        sum_tb_lnt2 += tb * ln_t * ln_t;
    }

    double info_bb = (double)n / (beta * beta) +
                     (double)n * (sum_tb_lnt2 / sum_tb -
                                  (sum_tb_lnt / sum_tb) * (sum_tb_lnt / sum_tb));
    double info_be = (double)n * beta * sum_tb_lnt / (eta * sum_tb) +
                     (double)n / eta;
    double info_ee = (double)n * beta * beta / (eta * eta);

    double det = info_bb * info_ee - info_be * info_be;
    if (fabs(det) > 1e-15) {
        fit->covariance[0][0] = info_ee / det;
        fit->covariance[0][1] = -info_be / det;
        fit->covariance[1][0] = -info_be / det;
        fit->covariance[1][1] = info_bb / det;
    }

    return 0;
}

/* ─── L5: MLE for Censored Data ──────────────────────────────────────── */

/*
 * MLE for Weibull with right-censored data.
 *
 * Log-likelihood with right-censoring:
 *   ℓ = Σ_f [ln(β) - β·ln(η) + (β-1)·ln(t_i) - (t_i/η)^β]
 *       + Σ_c [-(t_i/η)^β]
 *
 * where Σ_f is over failures and Σ_c is over censored times.
 *
 * The censored units contribute only their survival probability R(t_i),
 * not the density f(t_i). This is the key insight: censored data tells us
 * the unit survived past time t_i but not how much longer it would have
 * lived. The likelihood properly accounts for this partial information.
 *
 * We use Newton-Raphson on the 2-D score equations for robustness
 * (covers both β and η simultaneously).
 */
int weibull_mle_censored(const double *times, const int *censored,
                          size_t n, weibull_fit_t *fit)
{
    if (times == NULL || censored == NULL || n < 2 || fit == NULL)
        return -1;

    memset(fit, 0, sizeof(*fit));

    /* Count failures and validate */
    size_t n_fail = 0;
    double sum_ln_t_fail = 0.0;
    for (size_t i = 0; i < n; i++) {
        if (times[i] <= 0.0) return -1;
        if (censored[i] == 0) {
            n_fail++;
            sum_ln_t_fail += log(times[i]);
        }
    }
    if (n_fail < 2) return -1;  /* Need at least 2 failures */

    /* Initial estimates */
    double beta = 1.5;  /* Moderate wearout */
    double eta = times[n-1];  /* Largest time */

    const int max_iter = 100;
    const double tol = 1e-7;

    for (int iter = 0; iter < max_iter; iter++) {
        double sum_tb = 0.0, sum_tb_lnt = 0.0, sum_tb_lnt2 = 0.0;

        for (size_t i = 0; i < n; i++) {
            double tb = pow(times[i] / eta, beta);
            /* Compute ln(t_i/eta) = ln(t_i) - ln(eta) */
            double ln_ratio = log(times[i]) - log(eta);
            sum_tb += tb;
            sum_tb_lnt += tb * ln_ratio;
            sum_tb_lnt2 += tb * ln_ratio * ln_ratio;
        }

        /* Score equations */
        double s_beta = (double)n_fail / beta + sum_ln_t_fail -
                        (double)n_fail * log(eta) - sum_tb_lnt;
        double s_eta = -(double)n_fail * beta / eta + (beta / eta) * sum_tb;

        /* Hessian */
        double h_bb = -(double)n_fail / (beta * beta) - sum_tb_lnt2;
        double h_be = -(double)n_fail / eta + sum_tb / eta +
                      (beta / eta) * sum_tb_lnt;
        double h_ee = (double)n_fail * beta / (eta * eta) -
                      beta * (beta + 1.0) * sum_tb / (eta * eta);

        /* Solve 2×2 system: H·Δ = -∇ */
        double det = h_bb * h_ee - h_be * h_be;
        if (fabs(det) < 1e-15) break;

        double delta_beta = -(s_beta * h_ee - s_eta * h_be) / det;
        double delta_eta  = -(s_eta * h_bb - s_beta * h_be) / det;

        /* Step halving */
        double lambda = 1.0;
        for (int halve = 0; halve < 10; halve++) {
            double nb = beta + lambda * delta_beta;
            double ne = eta + lambda * delta_eta;
            if (nb > 0.05 && nb < 50.0 && ne > 0.0) break;
            lambda *= 0.5;
        }

        double new_beta = beta + lambda * delta_beta;
        double new_eta  = eta  + lambda * delta_eta;

        if (new_beta < 0.05) new_beta = 0.05;
        if (new_beta > 50.0) new_beta = 50.0;
        if (new_eta <= 0.0) new_eta = times[n-1] * 0.5;

        if (fabs(new_beta - beta) < tol * beta &&
            fabs(new_eta - eta)  < tol * eta) {
            fit->converged = 1;
            beta = new_beta;
            eta  = new_eta;
            break;
        }

        beta = new_beta;
        eta  = new_eta;
        fit->iterations = iter + 1;
    }

    fit->fit.beta = beta;
    fit->fit.eta = eta;
    fit->fit.gamma = 0.0;

    /* Compute log-likelihood */
    double ll = 0.0;
    for (size_t i = 0; i < n; i++) {
        double tb = pow(times[i] / eta, beta);
        if (censored[i] == 0) {
            ll += log(beta) - beta * log(eta) +
                  (beta - 1.0) * log(times[i]) - tb;
        } else {
            ll += -tb;
        }
    }
    fit->log_likelihood = ll;
    fit->aic = -2.0 * ll + 4.0;
    fit->bic = -2.0 * ll + 2.0 * log((double)n);

    return 0;
}

/* ─── L5: Median Rank Regression ─────────────────────────────────────── */

/*
 * Median rank regression (MRR) is the graphical method for Weibull
 * parameter estimation. It transforms the Weibull CDF:
 *
 *   F(t) = 1 - exp(-(t/η)^β)
 *
 * to linear form:
 *   ln(ln(1/(1-F))) = β·ln(t) - β·ln(η)
 *
 * Let y = ln(ln(1/(1-F))) and x = ln(t). Then y = β·x + α where α = -β·ln(η).
 *
 * The median rank is estimated using Benard's approximation:
 *   F̂(t_i) = (i - 0.3)/(n + 0.4)
 *
 * This is more accurate than the simple i/n for small samples because
 * it provides an approximately median-unbiased estimate of F(t_i).
 *
 * R² > 0.9 indicates good Weibull fit.
 */
double weibull_rank_regression(const double *times, size_t n,
                                weibull_params_t *params)
{
    if (times == NULL || n < 3 || params == NULL) return -1.0;

    /* Transform to x = ln(t), y = ln(ln(1/(1-F))) */
    double sum_x = 0.0, sum_y = 0.0;
    double sum_xx = 0.0, sum_xy = 0.0, sum_yy = 0.0;

    for (size_t i = 0; i < n; i++) {
        if (times[i] <= 0.0) return -1.0;

        double F_hat = ((double)(i + 1) - 0.3) / ((double)n + 0.4);
        /* Clamp F for numerical stability */
        if (F_hat < 1e-10) F_hat = 1e-10;
        if (F_hat > 1.0 - 1e-10) F_hat = 1.0 - 1e-10;

        double x = log(times[i]);
        double y = log(-log(1.0 - F_hat));

        sum_x  += x;
        sum_y  += y;
        sum_xx += x * x;
        sum_xy += x * y;
        sum_yy += y * y;
    }

    double mean_x = sum_x / (double)n;
    double mean_y = sum_y / (double)n;

    double Sxx = sum_xx - (double)n * mean_x * mean_x;
    double Sxy = sum_xy - (double)n * mean_x * mean_y;
    double Syy = sum_yy - (double)n * mean_y * mean_y;

    if (Sxx <= 0.0) return -1.0;

    double slope = Sxy / Sxx;          /* β̂ */
    double intercept = mean_y - slope * mean_x;  /* α̂ = -β·ln(η̂) */

    double beta_hat = slope;
    if (beta_hat <= 0.0) return -1.0;

    double eta_hat = exp(-intercept / beta_hat);

    params->beta  = beta_hat;
    params->eta   = eta_hat;
    params->gamma = 0.0;

    /* R² = (Sxy)²/(Sxx·Syy) */
    double r_squared = (Sxy * Sxy) / (Sxx * Syy);
    return r_squared;
}

/* ─── L5: Fisher Information Matrix ──────────────────────────────────── */

/*
 * The Fisher information matrix quantifies the expected information
 * about the parameters (β, η) in a sample of size n.
 *
 * For the 2-parameter Weibull, the elements are:
 *   I_{ββ} = n/β² + (n/η²)·E[(t/η)^β·ln²(t/η)]·η²
 *
 * The observed Fisher information (negative Hessian at MLE) is
 * used instead for finite-sample inference. Its inverse gives
 * the asymptotic covariance matrix of (β̂, η̂).
 */
int weibull_fisher_info(const double *times, size_t n,
                         const weibull_params_t *params,
                         double fisher[4])
{
    if (times == NULL || n < 2 || params == NULL || fisher == NULL)
        return -1;
    if (params->beta <= 0.0 || params->eta <= 0.0) return -1;

    double beta = params->beta;
    double eta  = params->eta;

    double sum_tb = 0.0, sum_tb_lnt = 0.0, sum_tb_lnt2 = 0.0;

    for (size_t i = 0; i < n; i++) {
        double x = times[i] / eta;
        double tb = pow(x, beta);
        double ln_x = log(x);
        sum_tb += tb;
        sum_tb_lnt += tb * ln_x;
        sum_tb_lnt2 += tb * ln_x * ln_x;
    }

    /* Observed information (negative Hessian) */
    fisher[0] = (double)n / (beta * beta) + sum_tb_lnt2;          /* I_{ββ} */
    fisher[1] = (double)n / eta +
                (beta / eta) * sum_tb_lnt;                        /* I_{βη} */
    fisher[2] = fisher[1];                                        /* symmetric */
    fisher[3] = -(double)n * beta / (eta * eta) +
                beta * (beta + 1.0) * sum_tb / (eta * eta);      /* I_{ηη} */

    return 0;
}

/* ─── L4: Weibull Confidence Bounds ──────────────────────────────────── */

/*
 * Confidence bounds via Wald method (asymptotic normality of MLE).
 *
 * (θ̂ - θ) ∼ N(0, I⁻¹(θ̂))
 *
 * For R(t): use delta method:
 *   Var(R̂(t)) ≈ (∂R/∂β)²·Var(β̂) + (∂R/∂η)²·Var(η̂)
 *                    + 2·(∂R/∂β)·(∂R/∂η)·Cov(β̂,η̂)
 *
 * Log-log transformation is used for R(t) to ensure bounds in [0,1].
 */
int weibull_confidence_bounds(const weibull_fit_t *fit, double t_mission,
                               double confidence, weibull_confidence_t *bounds)
{
    if (fit == NULL || !fit->converged || bounds == NULL) return -1;
    if (t_mission <= fit->fit.gamma) return -1;
    if (confidence <= 0.0 || confidence >= 1.0) return -1;

    memset(bounds, 0, sizeof(*bounds));

    double beta = fit->fit.beta;
    double eta  = fit->fit.eta;
    double alpha = 1.0 - confidence;

    /* Standard normal quantile for (1-α/2) */
    double z = 0.0;
    {
        /* Rational approximation for normal quantile (Abramowitz & Stegun) */
        double p = 1.0 - alpha / 2.0;
        if (p > 0.9999) p = 0.9999;
        if (p < 0.0001) p = 0.0001;
        double t_val = sqrt(log(1.0 / ((1.0 - p) * (1.0 - p))));
        double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
        double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
        double num = c0 + c1 * t_val + c2 * t_val * t_val;
        double den = 1.0 + d1 * t_val + d2 * t_val * t_val + d3 * t_val * t_val * t_val;
        z = t_val - num / den;
    }

    double se_beta = sqrt(fit->covariance[0][0]);
    double se_eta  = sqrt(fit->covariance[1][1]);

    bounds->beta_lower = beta - z * se_beta;
    bounds->beta_upper = beta + z * se_beta;
    if (bounds->beta_lower < 0.0) bounds->beta_lower = 0.001;

    bounds->eta_lower = eta - z * se_eta;
    bounds->eta_upper = eta + z * se_eta;
    if (bounds->eta_lower <= 0.0) bounds->eta_lower = 0.001 * eta;

    /* Delta method for R(t) */
    double x = (t_mission - fit->fit.gamma) / eta;
    double R = weibull_reliability(&fit->fit, t_mission);

    if (x > 0.0) {
        double dR_db = R * (-pow(x, beta) * log(x));
        double dR_de = R * (beta / eta) * pow(x, beta);

        double var_R = dR_db * dR_db * fit->covariance[0][0] +
                       dR_de * dR_de * fit->covariance[1][1] +
                       2.0 * dR_db * dR_de * fit->covariance[0][1];

        /* Log-log transformation for bounds in [0,1] */
        double se_loglog = sqrt(var_R) / (R * fabs(log(R)));
        if (R < 0.9999 && R > 0.0001 && se_loglog > 0.0) {
            double lower_loglog = exp(log(-log(R)) - z * se_loglog);
            double upper_loglog = exp(log(-log(R)) + z * se_loglog);
            bounds->reliability_lower = exp(-upper_loglog);
            bounds->reliability_upper = exp(-lower_loglog);
        } else {
            bounds->reliability_lower = R - z * sqrt(var_R);
            bounds->reliability_upper = R + z * sqrt(var_R);
        }

        if (bounds->reliability_lower < 0.0) bounds->reliability_lower = 0.0;
        if (bounds->reliability_upper > 1.0) bounds->reliability_upper = 1.0;
    } else {
        bounds->reliability_lower = R;
        bounds->reliability_upper = R;
    }

    /* B-lives */
    weibull_params_t lb = {bounds->beta_lower, bounds->eta_lower, fit->fit.gamma};
    weibull_params_t ub = {bounds->beta_upper, bounds->eta_upper, fit->fit.gamma};

    bounds->b10_lower = weibull_b_life(&lb, 10.0);
    bounds->b10_upper = weibull_b_life(&ub, 10.0);
    bounds->b1_lower  = weibull_b_life(&lb, 1.0);
    bounds->b1_upper  = weibull_b_life(&ub, 1.0);
    bounds->confidence = confidence;

    return 0;
}

/* ─── L4: Likelihood Ratio Test ──────────────────────────────────────── */

/*
 * Likelihood ratio test (Wilks' theorem):
 *
 *   D = -2·(ℓ_reduced - ℓ_full) ∼ χ²(df) under H0
 *
 * Wilks (1938) proved that twice the log-likelihood difference
 * asymptotically follows a χ² distribution with degrees of freedom
 * equal to the difference in number of parameters.
 *
 * P-value is computed using the regularized incomplete gamma function
 * P(a, x) = γ(a, x)/Γ(a), giving the upper tail probability.
 */
double weibull_likelihood_ratio_test(double loglik_full,
                                      double loglik_reduced, int df)
{
    if (loglik_full < loglik_reduced - 1e-10 || df < 1) return NAN;

    double D = -2.0 * (loglik_reduced - loglik_full);
    if (D < 0.0) D = 0.0;

    /* χ² upper tail probability using incomplete gamma */
    /* P(χ²_df > D) = 1 - P(df/2, D/2) where P is regularized lower gamma */
    double a = (double)df / 2.0;
    double x = D / 2.0;

    /* Compute γ(a, x)/Γ(a) via series if x < a+1, else via continued fraction */
    double p_val;
    if (x < a + 1.0) {
        /* Series expansion for lower regularized gamma */
        double sum = 1.0 / a;
        double term = sum;
        for (int i = 1; i <= 200; i++) {
            term *= x / (a + (double)i);
            sum += term;
            if (term < sum * 1e-15) break;
        }
        double log_gamma_a = lgamma(a);
        sum *= exp(-x + a * log(x) - log_gamma_a);
        p_val = 1.0 - sum;
    } else {
        /* Continued fraction (Lentz's algorithm) for upper tail */
        /* Here we use the asymptotic tail: P(χ² > D) ≈ exp(-D/2)·(D/2)^(df/2-1) */
        double log_p = -x + (a - 1.0) * log(x) - lgamma(a) - (a - 1.0) * log(2.0);
        p_val = exp(log_p);
    }

    if (p_val > 1.0) p_val = 1.0;
    if (p_val < 0.0) p_val = 0.0;

    return p_val;
}

/* ─── L4: Mixed Weibull and Competing Risks ──────────────────────────── */

/*
 * Mixed Weibull CDF for populations with two subpopulations:
 *
 *   F(t) = p·F₁(t) + (1-p)·F₂(t)
 *
 * where F₁ and F₂ are Weibull CDFs with different parameters.
 *
 * This models the common scenario where a manufactured population
 * contains two distinct subpopulations:
 *   - A "weak" subpopulation (fraction p) with β<1 (infant mortality)
 *   - A "strong" subpopulation (fraction 1-p) with β>1 (wearout)
 *
 * Mixed Weibulls are fit using the Expectation-Maximization (EM) algorithm
 * or direct MLE (not implemented here — this is the evaluation function).
 *
 * Reference: Jiang & Murthy (1995), "Modeling failure data by
 *            mixture of two Weibull distributions: a graphical approach."
 */
double weibull_mixed_cdf(double p,
                          const weibull_params_t *params1,
                          const weibull_params_t *params2,
                          double t)
{
    if (p < 0.0 || p > 1.0 || params1 == NULL || params2 == NULL)
        return NAN;

    double F1 = weibull_cdf(params1, t);
    double F2 = weibull_cdf(params2, t);

    if (isnan(F1) || isnan(F2)) return NAN;

    return p * F1 + (1.0 - p) * F2;
}

/*
 * Competing risk model for Weibull failure mechanisms:
 *
 *   R(t) = Π_{j=1}^k R_j(t)
 *        = exp(-Σ_{j=1}^k (t/η_j)^β_j)
 *
 * This models a system where k independent failure mechanisms
 * operate simultaneously. The system survives only if it survives
 * ALL mechanisms (series reliability at the mechanism level).
 *
 * The overall hazard is additive:
 *   λ(t) = Σ λ_j(t) = Σ (β_j/η_j)·(t/η_j)^(β_j-1)
 *
 * Even if each mechanism is Weibull, the overall distribution is NOT
 * Weibull (unless all β_j are equal). This is the competing risks
 * paradox: the observed failure time distribution can be deceptively
 * complex even when individual mechanisms are simple.
 *
 * Reference: Crowder, M. (2001), "Classical Competing Risks."
 */
double weibull_competing_risk_reliability(const weibull_params_t *params_array,
                                           size_t k, double t)
{
    if (params_array == NULL || k == 0) return NAN;

    double sum_exp = 0.0;
    for (size_t j = 0; j < k; j++) {
        if (params_array[j].beta <= 0.0 || params_array[j].eta <= 0.0)
            return NAN;
        if (t >= params_array[j].gamma) {
            double x = (t - params_array[j].gamma) / params_array[j].eta;
            sum_exp += pow(x, params_array[j].beta);
        }
    }

    return exp(-sum_exp);
}
