/**
 * process_capability.c - Process Capability Implementation
 *
 * Implements L3 (Mathematical Structures), L5 (Algorithms),
 * L8 (Advanced: non-normal capability, Box-Cox transformation)
 *
 * References:
 *   - Kotz & Johnson, "Process Capability Indices" (1993)
 *   - Pearn & Kotz, "Encyclopedia of Capability Indices" (2006)
 *   - Clements, "Process Capability Calculations for Non-Normal Distributions" (1989)
 *   - Box & Cox, "An Analysis of Transformations" (1964), JRSS B
 *   - Chou et al., "Confidence Intervals for Cp" (1990), JQT
 *   - Bissell, "How Reliable is Your Capability Index?" (1990), Applied Statistics
 */
#include "process_capability.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

/* normcdf(), normsinv() are defined in quality_core.c */

/* ─── L3.1: Cpmk Index ────────────────────────────────────────────────── */

double qc_cpmk(double mu, double sigma, double usl, double lsl, double T)
{
    if (sigma <= 0.0 || usl <= lsl) return 0.0;

    double bias = mu - T;
    double tau = sqrt(sigma * sigma + bias * bias);

    if (tau <= 0.0) return 0.0;

    double min_spec = (usl - T) < (T - lsl) ? (usl - T) : (T - lsl);
    if (min_spec <= 0.0) return 0.0;

    return min_spec / (3.0 * tau);
}

/* ─── L3.2: One-Sided Capability Index ────────────────────────────────── */

double qc_cp_one_sided(double mu, double sigma, double spec, int is_upper)
{
    if (sigma <= 0.0) return 0.0;

    if (is_upper) {
        /* Cp(upper) = (USL - mu) / (3 * sigma) */
        return (spec - mu) / (3.0 * sigma);
    } else {
        /* Cp(lower) = (mu - LSL) / (3 * sigma) */
        return (mu - spec) / (3.0 * sigma);
    }
}

/* ─── L3.3: Cp Confidence Interval ───────────────────────────────────── */

/**
 * Chi-square critical value approximation (Wilson-Hilferty).
 * Returns chi2_{p, df} for df > 0, p in (0, 1).
 */
double chi2_quantile_approx(double p, int df)
{
    if (df <= 0) return 0.0;
    if (p <= 0.0 || p >= 1.0) return (p <= 0.01) ? 0.0 : 1e9;

    /* Wilson-Hilferty approximation */
    double z = normsinv(p);
    double mean = (double)df;
    double var = 2.0 * mean;

    double chi2 = mean * pow(1.0 - 2.0/(9.0*mean) + z * sqrt(2.0/(9.0*mean)), 3.0);

    if (chi2 < 0.0) chi2 = 0.0;
    return chi2;
}

int qc_cp_confidence_interval(double cp, int df, double confidence,
                              double *lower, double *upper)
{
    if (!lower || !upper || cp <= 0.0 || df <= 0) return -1;

    double alpha = 1.0 - confidence;
    double alpha_2 = alpha / 2.0;

    double chi2_lower = chi2_quantile_approx(alpha_2, df);
    double chi2_upper = chi2_quantile_approx(1.0 - alpha_2, df);

    if (chi2_lower <= 0.0 || chi2_upper <= 0.0) return -1;

    *lower = cp * sqrt(chi2_lower / (double)df);
    *upper = cp * sqrt(chi2_upper / (double)df);

    return 0;
}

/* ─── L3.4: Cpk Confidence Interval ──────────────────────────────────── */

int qc_cpk_confidence_interval(double cpk, int n, double confidence,
                               double *lower, double *upper)
{
    if (!lower || !upper || n <= 1) return -1;

    /* Bissell (1990) approximation:
     *   SE(Cpk) ~ sqrt(1/(9*n*Cpk^2) + 1/(2*(n-1)))
     */
    if (cpk <= 0.0) {
        *lower = 0.0;
        *upper = 0.0;
        return 0;
    }

    double alpha = 1.0 - confidence;
    double z = normsinv(1.0 - alpha / 2.0);

    double se = sqrt(1.0/(9.0 * (double)n * cpk * cpk + 1e-30) +
                     1.0/(2.0 * (double)(n - 1)));

    *lower = cpk - z * se;
    *upper = cpk + z * se;

    if (*lower < 0.0) *lower = 0.0;

    return 0;
}

/* ─── L5: Required Cpk for Target PPM ─────────────────────────────────── */

double qc_required_cpk_for_ppm(double target_ppm)
{
    if (target_ppm <= 0.0) return 6.0; /* Unrealistic but cap */

    double p = target_ppm / 1000000.0;
    if (p <= 0.0) return 6.0;

    /* Assumes centered process: PPM/2 = 1 - Phi(3*Cpk) */
    /* => Cpk = -Phi^{-1}(PPM/(2*10^6)) / 3 */
    double tail_prob = target_ppm / 2000000.0; /* Two-sided */

    if (tail_prob <= 0.0) return 6.0;
    if (tail_prob >= 1.0) return 0.0;

    double z = normsinv(1.0 - tail_prob);
    if (z < 0.0) z = 0.0;

    return z / 3.0;
}

/* ─── L5: Max Allowable Sigma ─────────────────────────────────────────── */

double qc_max_allowable_sigma(double mu, double usl, double lsl, double cpk_min)
{
    if (cpk_min <= 0.0) return 1e9; /* No constraint */

    double sigma_upper = (usl - mu) / (3.0 * cpk_min);
    double sigma_lower = (mu - lsl) / (3.0 * cpk_min);

    double sigma_max = (sigma_upper < sigma_lower) ? sigma_upper : sigma_lower;
    if (sigma_max < 0.0) sigma_max = 0.0;

    return sigma_max;
}

/* ─── L8: Clements Method for Non-Normal Capability ───────────────────── */

/**
 * Find value at percentile p from sorted data using linear interpolation.
 */
static double percentile_from_sorted(const double *sorted_data, int n, double p)
{
    if (!sorted_data || n <= 0 || p < 0.0 || p > 1.0) return 0.0;

    double position = p * (double)(n + 1);

    if (position <= 1.0) return sorted_data[0];
    if (position >= (double)n) return sorted_data[n - 1];

    int idx = (int)position - 1;
    double frac = position - (double)(idx + 1);

    if (idx < 0) idx = 0;
    if (idx >= n - 1) return sorted_data[n - 1];

    return sorted_data[idx] + frac * (sorted_data[idx + 1] - sorted_data[idx]);
}

int qc_capability_clements(const double *sorted_data, int n,
                           double usl, double lsl,
                           double *cp_out, double *cpk_out)
{
    if (!sorted_data || !cp_out || !cpk_out || n < 10) return -1;
    if (usl <= lsl) return -1;

    /* For normal distribution: +-3 sigma covers 99.73%, so:
     *   upper quantile = 0.99865, lower = 0.00135, median = 0.50
     */
    double q_upper = percentile_from_sorted(sorted_data, n, 0.99865);
    double q_lower = percentile_from_sorted(sorted_data, n, 0.00135);
    double q_median = percentile_from_sorted(sorted_data, n, 0.50);

    double spread = q_upper - q_lower;
    if (spread <= 0.0) {
        *cp_out = 0.0;
        *cpk_out = 0.0;
        return 0;
    }

    /* Clements Cp */
    *cp_out = (usl - lsl) / spread;

    /* Clements Cpk */
    double cpk_upper = (usl - q_median) / (q_upper - q_median);
    double cpk_lower = (q_median - lsl) / (q_median - q_lower);
    *cpk_out = (cpk_upper < cpk_lower) ? cpk_upper : cpk_lower;

    if (*cpk_out < 0.0) *cpk_out = 0.0;

    return 0;
}

/* ─── L8: Box-Cox Transformation Capability ───────────────────────────── */

/**
 * Box-Cox transformation: y = (x^lambda - 1) / lambda  (lambda != 0)
 *                          y = ln(x)                   (lambda == 0)
 *
 * The transformed data should be approximately normal.
 * We then compute Cp/Cpk on the transformed scale using the
 * transformed spec limits.
 *
 * Lambda is chosen to maximize the log-likelihood:
 *   L(lambda) = -(n/2)*ln(sigma_lambda^2) + (lambda-1)*sum(ln(x_i))
 *
 * This implementation uses a simple grid search over lambda in [-5, 5].
 */

static double boxcox_transform(double x, double lambda)
{
    if (lambda == 0.0) {
        return log(x);
    } else {
        return (pow(x, lambda) - 1.0) / lambda;
    }
}

static double boxcox_log_likelihood(const double *data, int n, double lambda)
{
    if (n <= 1) return -1e9;

    double sum_trans = 0.0, sum_sq_trans = 0.0;
    double sum_log = 0.0;

    for (int i = 0; i < n; i++) {
        double y = boxcox_transform(data[i], lambda);
        sum_trans += y;
        sum_sq_trans += y * y;
        sum_log += log(data[i]);
    }

    double mean = sum_trans / (double)n;
    double var = (sum_sq_trans - (sum_trans * sum_trans) / (double)n) / (double)(n - 1);
    if (var <= 0.0) return -1e9;

    return -(double)n / 2.0 * log(var) + (lambda - 1.0) * sum_log;
}

int qc_capability_boxcox(const double *data, int n,
                         double usl, double lsl,
                         qc_capability_t *cap_out, double *lambda_out)
{
    if (!data || !cap_out || !lambda_out || n < 10) return -1;
    if (usl <= lsl) return -1;

    /* Validate data > 0 */
    for (int i = 0; i < n; i++) {
        if (data[i] <= 0.0) return -1;
    }

    /* Grid search for best lambda */
    double best_lambda = 1.0;
    double best_ll = -1e100;

    for (int g = -50; g <= 50; g++) {
        double lambda = (double)g / 10.0;
        double ll = boxcox_log_likelihood(data, n, lambda);
        if (ll > best_ll) {
            best_ll = ll;
            best_lambda = lambda;
        }
    }

    *lambda_out = best_lambda;

    /* Transform data and spec limits */
    double *transformed = (double *)malloc((size_t)n * sizeof(double));
    if (!transformed) return -1;

    for (int i = 0; i < n; i++) {
        transformed[i] = boxcox_transform(data[i], best_lambda);
    }

    double usl_trans = boxcox_transform(usl, best_lambda);
    double lsl_trans = boxcox_transform(lsl, best_lambda);
    double target_trans = boxcox_transform((usl + lsl) / 2.0, best_lambda);

    /* Compute mean and sigma of transformed data */
    double sum = 0.0, sum_sq = 0.0;
    for (int i = 0; i < n; i++) {
        sum += transformed[i];
        sum_sq += transformed[i] * transformed[i];
    }
    double mean_trans = sum / (double)n;
    double var_trans = (sum_sq - (sum * sum) / (double)n) / (double)(n - 1);
    if (var_trans <= 0.0) { free(transformed); return -1; }
    double sigma_trans = sqrt(var_trans);

    /* Compute Cp/Cpk on transformed scale */
    cap_out->mu = mean_trans; /* Stored as transformed */
    cap_out->sigma_within = sigma_trans;
    cap_out->sigma_overall = sigma_trans;
    cap_out->cp = qc_cp(usl_trans, lsl_trans, sigma_trans);
    cap_out->cpk = qc_cpk(mean_trans, usl_trans, lsl_trans, sigma_trans);
    cap_out->pp = cap_out->cp;
    cap_out->ppk = cap_out->cpk;
    cap_out->cpm = qc_cpm(mean_trans, usl_trans, lsl_trans, sigma_trans, target_trans);
    cap_out->is_capable = (cap_out->cpk >= 1.33) ? 1 : 0;

    /* Yield on transformed scale */
    cap_out->expected_yield = qc_yield_normal(mean_trans, sigma_trans,
                                              usl_trans, lsl_trans,
                                              &cap_out->ppm_defective);
    cap_out->z_bench = 3.0 * cap_out->cpk;
    cap_out->usl = usl_trans;
    cap_out->lsl = lsl_trans;
    cap_out->target = target_trans;
    cap_out->sigma_target = (usl_trans - lsl_trans) / (6.0 * 1.33);

    free(transformed);
    return 0;
}

/* ─── L3.5: Binomial Capability ───────────────────────────────────────── */

int qc_capability_binomial(int nonconforming, int total,
                           double *sigma_level, double *dpmo)
{
    if (!sigma_level || !dpmo || total <= 0) return -1;

    double p = (double)nonconforming / (double)total;
    if (p < 0.0) p = 0.0;
    if (p > 1.0) p = 1.0;

    *dpmo = p * 1000000.0;
    *sigma_level = qc_dpmo_to_sigma(*dpmo);

    return 0;
}

/* ─── L3.6: Poisson Capability ────────────────────────────────────────── */

int qc_capability_poisson(int total_defects, int total_units,
                          int opportunities_per_unit,
                          double *sigma_level, double *dpmo)
{
    if (!sigma_level || !dpmo || total_units <= 0 || opportunities_per_unit <= 0)
        return -1;

    double avg_defects_per_unit = (double)total_defects / (double)total_units;
    double dpmo_val = avg_defects_per_unit / (double)opportunities_per_unit * 1000000.0;

    *dpmo = dpmo_val;
    *sigma_level = qc_dpmo_to_sigma(dpmo_val);

    return 0;
}

/* ─── Capability Comparison ───────────────────────────────────────────── */

int qc_capability_compare(const qc_capability_t *cap1,
                          const qc_capability_t *cap2,
                          int n1, int n2, double *p_value)
{
    if (!cap1 || !cap2 || !p_value || n1 <= 1 || n2 <= 1) return -1;

    /* Test H0: Cpk1 = Cpk2 using Bissell standard errors */
    double cpk1 = cap1->cpk;
    double cpk2 = cap2->cpk;

    /* Avoid division by zero */
    double cpk_avg = (fabs(cpk1) + fabs(cpk2) + 1e-10) / 2.0;

    double se1 = sqrt(1.0/(9.0*(double)n1*cpk_avg*cpk_avg + 1e-30) +
                      1.0/(2.0*((double)n1-1.0)));
    double se2 = sqrt(1.0/(9.0*(double)n2*cpk_avg*cpk_avg + 1e-30) +
                      1.0/(2.0*((double)n2-1.0)));

    double z_stat = (cpk1 - cpk2) / sqrt(se1*se1 + se2*se2);

    /* Two-sided p-value */
    *p_value = 2.0 * (1.0 - normcdf(fabs(z_stat)));
    if (*p_value > 1.0) *p_value = 1.0;
    if (*p_value < 0.0) *p_value = 0.0;

    return 0;
}

/* ─── Motorola Six Sigma Assessment (L7 automotive) ──────────────────── */

int qc_sixsigma_assessment(int num_defects, int num_opportunities, int num_units,
                           const double *yields, int num_steps,
                           qc_sixsigma_metrics_t *metrics)
{
    if (!metrics || num_units <= 0) return -1;

    metrics->num_defects = num_defects;
    metrics->num_opportunities = num_opportunities > 0 ? num_opportunities : 1;
    metrics->num_units = num_units;

    /* DPMO */
    if (num_opportunities > 0) {
        metrics->dpmo = (double)num_defects /
                       ((double)num_opportunities * (double)num_units) * 1000000.0;
    } else {
        metrics->dpmo = 0.0;
    }

    /* Sigma Level */
    metrics->sigma_level = qc_dpmo_to_sigma(metrics->dpmo);

    /* First Pass Yield */
    if (num_units > 0) {
        metrics->first_pass_yield = 1.0 - (double)num_defects /
                                    (double)(num_units * num_opportunities);
    } else {
        metrics->first_pass_yield = 0.0;
    }

    /* Rolled Throughput Yield */
    metrics->rolled_throughput = qc_rolled_throughput_yield(yields, num_steps);

    /* Estimate COPQ */
    metrics->copq = qc_estimate_copq(metrics->sigma_level);

    return 0;
}

/* ─── COPQ Estimation ─────────────────────────────────────────────────── */

double qc_estimate_copq(double sigma_level)
{
    /* Juran / Six Sigma academy approximate mapping:
     * Sigma | COPQ (% of revenue)
     *   2    | >40%
     *   3    | 25-40%
     *   4    | 15-25%
     *   5    | 5-15%
     *   6    | <1%
     *
     * Exponential decay model: COPQ ~ exp(a - b * sigma_level)
     */

    if (sigma_level <= 1.5) return 0.50;  /* 50% of revenue */
    if (sigma_level >= 6.0) return 0.003; /* 0.3% (classic 3.4 ppm) */

    /* Fit: COPQ(sigma) = exp(0.383 - 0.553 * sigma) */
    double copq = exp(0.383 - 0.553 * sigma_level);

    if (copq > 0.50) copq = 0.50;
    if (copq < 0.001) copq = 0.001;

    return copq;
}
