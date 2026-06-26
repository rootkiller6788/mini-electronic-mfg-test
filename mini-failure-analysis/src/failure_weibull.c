/* failure_weibull.c - Part 1: Distribution Functions */
#include "failure_statistics.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define FA_EPS 1e-12

static double erf_inv_local(double x);

static const double g_lc[9] = {
    0.99999999999980993, 676.5203681218851, -1259.1392167224028,
    771.32342877765313, -176.61502916214059, 12.507343278686905,
    -0.13857109526572012, 9.9843695780195716e-6, 1.5056327351493116e-7
};

double fa_log_gamma(double x)
{
    if (x < 0.5) return log(M_PI / sin(M_PI * x)) - fa_log_gamma(1.0 - x);
    double y = x - 1.0;
    double base = y + 7.0 + 0.5;
    double sum = g_lc[0];
    for (int i = 1; i < 9; i++) sum += g_lc[i] / (y + i);
    return log(sqrt(2.0 * M_PI)) + log(sum) - base + (y + 0.5) * log(base);
}

double fa_gamma_func(double x) { return exp(fa_log_gamma(x)); }

double fa_digamma(double x)
{
    if (x <= 0.0) return 0.0;
    double result = 0.0;
    while (x < 7.0) { result -= 1.0 / x; x += 1.0; }
    double inv_x = 1.0 / x, inv_x2 = inv_x * inv_x;
    result += log(x) - 0.5*inv_x - (1.0/12.0)*inv_x2 + (1.0/120.0)*inv_x2*inv_x2;
    return result;
}

double fa_trigamma(double x)
{
    if (x <= 0.0) return 0.0;
    double result = 0.0;
    while (x < 7.0) { result += 1.0 / (x * x); x += 1.0; }
    double inv_x = 1.0 / x, inv_x2 = inv_x * inv_x, inv_x3 = inv_x2 * inv_x;
    result += inv_x + 0.5*inv_x2 + inv_x3/6.0 - inv_x3*inv_x2/30.0;
    return result;
}

double fa_incomplete_gamma(double a, double x)
{
    if (x < 0.0 || a <= 0.0) return 0.0;
    if (x < a + 1.0) {
        double ap = a, sum = 1.0/a, del = sum;
        for (int n = 1; n <= 100; n++) { ap += 1.0; del *= x/ap; sum += del; }
        return sum * exp(-x + a*log(x) - fa_log_gamma(a));
    } else {
        double b = x + 1.0 - a, c = 1.0/FA_EPS, d = 1.0/b, h = d;
        for (int n = 1; n <= 100; n++) {
            double an = -n * (n - a); b += 2.0;
            d = b + an*d; if (fabs(d) < FA_EPS) d = FA_EPS;
            c = b + an/c; if (fabs(c) < FA_EPS) c = FA_EPS;
            d = 1.0/d; h *= d*c;
        }
        return 1.0 - exp(-x + a*log(x) - fa_log_gamma(a)) * h;
    }
}

static double erf_inv_local(double x)
{
    if (x >= 1.0) return DBL_MAX;
    if (x <= -1.0) return -DBL_MAX;
    if (fabs(x) < FA_EPS) return 0.0;
    double a = 0.147, ln1mx2 = log(1.0 - x*x);
    double term1 = 2.0/(M_PI*a) + ln1mx2*0.5, term2 = ln1mx2/a;
    double sign = (x > 0.0) ? 1.0 : -1.0;
    return sign * sqrt(sqrt(term1*term1 - term2) - term1);
}

double fa_weibull_pdf(double t, double beta, double eta, double gamma)
{
    if (t <= gamma || beta <= 0.0 || eta <= 0.0) return 0.0;
    double x = (t - gamma) / eta;
    return (beta/eta) * pow(x, beta - 1.0) * exp(-pow(x, beta));
}

double fa_weibull_cdf(double t, double beta, double eta, double gamma)
{
    if (t <= gamma || beta <= 0.0 || eta <= 0.0) return 0.0;
    return 1.0 - exp(-pow((t - gamma)/eta, beta));
}

double fa_weibull_reliability(double t, double beta, double eta, double gamma)
{
    if (t <= gamma || beta <= 0.0 || eta <= 0.0) return 1.0;
    return exp(-pow((t - gamma)/eta, beta));
}

double fa_weibull_hazard(double t, double beta, double eta)
{
    if (t <= 0.0 || beta <= 0.0 || eta <= 0.0) return 0.0;
    return (beta/eta) * pow(t/eta, beta - 1.0);
}

double fa_weibull_mttf(double beta, double eta)
{
    if (beta <= 0.0 || eta <= 0.0) return 0.0;
    return eta * fa_gamma_func(1.0 + 1.0/beta);
}

double fa_weibull_variance(double beta, double eta)
{
    if (beta <= 0.0 || eta <= 0.0) return 0.0;
    double g1 = fa_gamma_func(1.0 + 1.0/beta);
    double g2 = fa_gamma_func(1.0 + 2.0/beta);
    return eta * eta * (g2 - g1*g1);
}

double fa_weibull_quantile(double p, double beta, double eta, double gamma)
{
    if (p <= 0.0 || p >= 1.0 || beta <= 0.0 || eta <= 0.0) return 0.0;
    return gamma + eta * pow(-log(1.0 - p), 1.0/beta);
}

double fa_exponential_pdf(double t, double lambda)
{
    if (t < 0.0 || lambda <= 0.0) return 0.0;
    return lambda * exp(-lambda * t);
}

double fa_exponential_cdf(double t, double lambda)
{
    if (t < 0.0 || lambda <= 0.0) return 0.0;
    return 1.0 - exp(-lambda * t);
}

double fa_exponential_reliability(double t, double lambda)
{
    if (t < 0.0 || lambda <= 0.0) return 1.0;
    return exp(-lambda * t);
}

double fa_exponential_quantile(double p, double lambda)
{
    if (p <= 0.0 || p >= 1.0 || lambda <= 0.0) return 0.0;
    return -log(1.0 - p) / lambda;
}

double fa_lognormal_pdf(double t, double mu, double sigma)
{
    if (t <= 0.0 || sigma <= 0.0) return 0.0;
    double z = (log(t) - mu) / sigma;
    return (1.0/(t*sigma*sqrt(2.0*M_PI))) * exp(-0.5*z*z);
}

double fa_lognormal_cdf(double t, double mu, double sigma)
{
    if (t <= 0.0) return 0.0;
    if (sigma <= 0.0) return (t >= exp(mu)) ? 1.0 : 0.0;
    double z = (log(t) - mu)/sigma;
    return 0.5 * (1.0 + erf(z/sqrt(2.0)));
}

double fa_lognormal_reliability(double t, double mu, double sigma)
{ return 1.0 - fa_lognormal_cdf(t, mu, sigma); }

double fa_lognormal_hazard(double t, double mu, double sigma)
{
    double R = fa_lognormal_reliability(t, mu, sigma);
    if (R <= 0.0) return DBL_MAX;
    return fa_lognormal_pdf(t, mu, sigma)/R;
}

double fa_lognormal_quantile(double p, double mu, double sigma)
{
    if (p <= 0.0 || p >= 1.0 || sigma <= 0.0) return 0.0;
    double z = sqrt(2.0) * erf_inv_local(2.0*p - 1.0);
    return exp(mu + sigma*z);
}

double fa_normal_pdf(double x, double mu, double sigma)
{
    if (sigma <= 0.0) return 0.0;
    double z = (x - mu)/sigma;
    return (1.0/(sigma*sqrt(2.0*M_PI))) * exp(-0.5*z*z);
}

double fa_normal_cdf(double x, double mu, double sigma)
{
    if (sigma <= 0.0) return (x >= mu) ? 1.0 : 0.0;
    double z = (x - mu)/sigma;
    return 0.5 * (1.0 + erf(z/sqrt(2.0)));
}
/* failure_weibull.c - Part 2: Rank Estimation and MLE */

static int cmp_dbl(const void *a, const void *b) {
    double da = *(const double*)a, db = *(const double*)b;
    return (da > db) - (da < db);
}

int fa_compute_ranks(const double *times, const int *censored, size_t n,
                      fa_rank_data_t *ranks)
{
    if (!times || !censored || !ranks || n == 0) return -1;
    size_t nf = 0;
    for (size_t i = 0; i < n; i++) if (!censored[i]) nf++;
    if (nf == 0) return -2;

    memset(ranks, 0, sizeof(*ranks));
    ranks->n_total = n;
    ranks->n_failed = nf;
    ranks->n_censored = n - nf;
    ranks->method = 1;

    ranks->time_points = (double*)malloc(nf * sizeof(double));
    ranks->rank_estimates = (double*)malloc(nf * sizeof(double));
    ranks->kaplan_meier = (double*)malloc(nf * sizeof(double));
    if (!ranks->time_points || !ranks->rank_estimates || !ranks->kaplan_meier) {
        fa_free_ranks(ranks);
        return -3;
    }

    double *sorted = (double*)malloc(n * sizeof(double));
    if (!sorted) { fa_free_ranks(ranks); return -4; }
    memcpy(sorted, times, n * sizeof(double));
    qsort(sorted, n, sizeof(double), cmp_dbl);

    double *unique_t = (double*)malloc(n * sizeof(double));
    size_t nu = 0;
    for (size_t i = 0; i < n; i++) {
        int dup = 0;
        for (size_t j = 0; j < nu; j++)
            if (fabs(sorted[i] - unique_t[j]) < 1e-9) { dup = 1; break; }
        if (!dup) unique_t[nu++] = sorted[i];
    }

    size_t ri = 0;
    for (size_t u = 0; u < nu && ri < nf; u++) {
        size_t d_t = 0;
        for (size_t i = 0; i < n; i++)
            if (fabs(times[i] - unique_t[u]) < 1e-9 && !censored[i]) d_t++;
        if (d_t == 0) continue;
        ranks->time_points[ri] = unique_t[u];
        ranks->rank_estimates[ri] = ((double)(ri + 1) - 0.3) / ((double)n + 0.4);
        ri++;
    }
    ranks->n_failed = ri;

    double surv = 1.0;
    size_t at_risk = n;
    ri = 0;
    for (size_t u = 0; u < nu && ri < ranks->n_failed; u++) {
        size_t d_t = 0, c_t = 0;
        for (size_t i = 0; i < n; i++) {
            if (fabs(times[i] - unique_t[u]) < 1e-9) {
                if (censored[i]) c_t++; else d_t++;
            }
        }
        if (d_t > 0 && at_risk > 0)
            surv *= 1.0 - (double)d_t / (double)at_risk;
        if (d_t > 0)
            ranks->kaplan_meier[ri++] = surv;
        at_risk -= (d_t + c_t);
    }

    free(sorted);
    free(unique_t);
    return 0;
}

void fa_free_ranks(fa_rank_data_t *ranks)
{
    if (!ranks) return;
    free(ranks->time_points);
    free(ranks->rank_estimates);
    free(ranks->kaplan_meier);
    memset(ranks, 0, sizeof(*ranks));
}

static int weibull_mle_internal(const double *times, const int *censored,
                                 size_t n, size_t nf, double *beta_out,
                                 double *eta_out)
{
    double sum = 0, sum_sq = 0;
    for (size_t i = 0; i < n; i++) {
        if (!censored[i]) { sum += times[i]; sum_sq += times[i]*times[i]; }
    }
    double mean = sum/nf;
    double var = (sum_sq/nf) - mean*mean;
    if (var <= 0) var = mean*mean*0.01;
    double cv = sqrt(var)/mean;
    double beta = 1.0/cv;
    if (beta < 0.3) beta = 0.3;
    if (beta > 10.0) beta = 10.0;

    for (size_t iter = 0; iter < 200; iter++) {
        double stb = 0, stbl = 0, stbl2 = 0, slf = 0;
        for (size_t i = 0; i < n; i++) {
            if (times[i] <= 0) continue;
            double tb = pow(times[i], beta);
            double lnt = log(times[i]);
            stb += tb;
            stbl += tb * lnt;
            stbl2 += tb * lnt * lnt;
            if (!censored[i]) slf += lnt;
        }
        if (stb < 1e-12) break;
        double score = 1.0/beta + slf/(double)nf - stbl/stb;
        double stbsq = stb*stb;
        double deriv = -1.0/(beta*beta) - (stbl2*stb - stbl*stbl)/stbsq;
        if (fabs(deriv) < 1e-12) break;
        double delta = score/deriv;
        beta -= delta;
        if (beta <= 0.01) beta = 0.01;
        if (beta > 50) beta = 50;
        if (fabs(delta) < 1e-6) break;
    }

    double stb = 0;
    for (size_t i = 0; i < n; i++)
        stb += pow(times[i], beta);
    double eta = pow(stb/(double)nf, 1.0/beta);
    *beta_out = beta;
    *eta_out = eta;
    return 0;
}

int fa_weibull_mle(const double *times, const int *censored, size_t n,
                    fa_weibull_fit_t *fit)
{
    if (!times || !censored || !fit || n < 3) return -1;
    memset(fit, 0, sizeof(*fit));
    size_t nf = 0;
    for (size_t i = 0; i < n; i++) {
        if (!censored[i]) nf++;
        if (times[i] <= 0) return -2;
    }
    if (nf < 2) return -3;

    double beta, eta;
    weibull_mle_internal(times, censored, n, nf, &beta, &eta);
    fit->params.beta = beta;
    fit->params.eta  = eta;
    fit->params.gamma_location = 0;
    fit->params.mttf = fa_weibull_mttf(beta, eta);
    fit->params.variance = fa_weibull_variance(beta, eta);
    fit->params.median = fa_weibull_quantile(0.5, beta, eta, 0);
    fit->params.b10_life = fa_weibull_quantile(0.10, beta, eta, 0);
    fit->converged = 1;
    fit->iterations = 1;

    double ll = 0;
    for (size_t i = 0; i < n; i++) {
        if (!censored[i])
            ll += log(beta/eta) + (beta-1)*log(times[i]/eta)
                  - pow(times[i]/eta, beta);
        else
            ll -= pow(times[i]/eta, beta);
    }
    fit->log_likelihood = ll;
    fit->aic = -2*ll + 4;
    fit->bic = -2*ll + 2*log((double)n);
    return 0;
}

int fa_weibull_mle_3p(const double *times, const int *censored, size_t n,
                       fa_weibull_fit_t *fit)
{
    if (!times || !censored || !fit || n < 5) return -1;
    double t_min = times[0];
    for (size_t i = 1; i < n; i++)
        if (times[i] < t_min) t_min = times[i];

    double best_ll = -1e300, best_gamma = 0;
    fa_weibull_fit_t best_fit;
    int n_grid = 50;
    for (int k = 0; k < n_grid; k++) {
        double gamma = (t_min * 0.95) * (double)k / (double)(n_grid - 1);
        double *shifted = (double*)malloc(n * sizeof(double));
        if (!shifted) continue;
        int valid = 1;
        for (size_t i = 0; i < n; i++) {
            shifted[i] = times[i] - gamma;
            if (shifted[i] <= 0 && !censored[i]) { valid = 0; break; }
        }
        if (valid) {
            fa_weibull_fit_t cand;
            if (fa_weibull_mle(shifted, censored, n, &cand) <= 1) {
                if (cand.log_likelihood > best_ll) {
                    best_ll = cand.log_likelihood;
                    best_gamma = gamma;
                    best_fit = cand;
                }
            }
        }
        free(shifted);
    }
    *fit = best_fit;
    fit->params.gamma_location = best_gamma;
    return 0;
}

int fa_weibull_rr(const double *times, const int *censored, size_t n,
                   fa_weibull_fit_t *fit)
{
    if (!times || !censored || !fit || n < 5) return -1;
    fa_rank_data_t ranks;
    ranks.method = 1;
    if (fa_compute_ranks(times, censored, n, &ranks) != 0) return -2;
    size_t nf = ranks.n_failed;
    if (nf < 3) { fa_free_ranks(&ranks); return -3; }

    double sum_x = 0, sum_y = 0, sum_xy = 0, sum_x2 = 0;
    for (size_t i = 0; i < nf; i++) {
        double F = ranks.rank_estimates[i];
        if (F <= 0) F = 1e-6;
        if (F >= 1.0) F = 1.0 - 1e-6;
        double x = log(ranks.time_points[i]);
        double y = log(-log(1.0 - F));
        sum_x += x; sum_y += y;
        sum_xy += x*y; sum_x2 += x*x;
    }
    double denom = nf*sum_x2 - sum_x*sum_x;
    if (fabs(denom) < 1e-12) { fa_free_ranks(&ranks); return -4; }
    double beta = (nf*sum_xy - sum_x*sum_y)/denom;
    double inter = (sum_y - beta*sum_x)/nf;
    double eta = exp(-inter/beta);

    memset(fit, 0, sizeof(*fit));
    fit->params.beta = beta;
    fit->params.eta = eta;
    fit->params.mttf = fa_weibull_mttf(beta, eta);
    fit->params.variance = fa_weibull_variance(beta, eta);
    fit->params.median = fa_weibull_quantile(0.5, beta, eta, 0);
    fit->params.b10_life = fa_weibull_quantile(0.10, beta, eta, 0);
    fit->converged = 1;
    fa_free_ranks(&ranks);
    return 0;
}

int fa_exponential_mle(const double *times, const int *censored, size_t n,
                        fa_exponential_params_t *params)
{
    if (!times || !censored || !params || n == 0) return -1;
    double sum_t = 0;
    size_t nf = 0;
    for (size_t i = 0; i < n; i++) {
        sum_t += times[i];
        if (!censored[i]) nf++;
    }
    if (nf == 0) return -2;
    double lambda = (double)nf / sum_t;
    memset(params, 0, sizeof(*params));
    params->lambda = lambda;
    params->mttf = 1.0/lambda;
    params->b10_life = -log(0.9)/lambda;
    return 0;
}

int fa_lognormal_mle(const double *times, const int *censored, size_t n,
                      fa_lognormal_params_t *params)
{
    if (!times || !params || n == 0) return -1;
    double sum_ln = 0, sum_ln2 = 0;
    size_t nf = 0;
    for (size_t i = 0; i < n; i++) {
        if (!censored[i] && times[i] > 0) {
            double lt = log(times[i]);
            sum_ln += lt;
            sum_ln2 += lt*lt;
            nf++;
        }
    }
    if (nf < 2) return -2;
    double mu = sum_ln/nf;
    double sigma_sq = (sum_ln2/nf) - mu*mu;
    if (sigma_sq < 0) sigma_sq = 1e-6;
    double sigma = sqrt(sigma_sq);
    memset(params, 0, sizeof(*params));
    params->mu = mu;
    params->sigma = sigma;
    params->mttf = exp(mu + sigma*sigma*0.5);
    params->variance = exp(2*mu + sigma*sigma)*(exp(sigma*sigma) - 1);
    params->median = exp(mu);
    return 0;
}

int fa_normal_mle(const double *data, size_t n, fa_normal_params_t *params)
{
    if (!data || !params || n < 2) return -1;
    double sum = 0, sum2 = 0;
    for (size_t i = 0; i < n; i++) {
        sum += data[i];
        sum2 += data[i]*data[i];
    }
    double mu = sum/n;
    double var = (sum2/n) - mu*mu;
    if (var < 0) var = 1e-6;
    params->mu = mu;
    params->sigma = sqrt(var);
    return 0;
}

/* Part 3: Kaplan-Meier, Nelson-Aalen, Log-Rank, Confidence Bounds, GoF, ALT */


int fa_kaplan_meier(const double *times, const int *censored, size_t n,
                      double **survival_curve, double **time_points,
                      size_t *n_unique)
{
    if (!times || !censored || !survival_curve || !time_points || !n_unique || n == 0)
        return -1;

    typedef struct { double t; int c; } pair_t;
    pair_t *pairs = (pair_t*)malloc(n * sizeof(pair_t));
    if (!pairs) return -2;

    for (size_t i = 0; i < n; i++) { pairs[i].t = times[i]; pairs[i].c = censored[i]; }

    for (size_t i = 1; i < n; i++) {
        pair_t key = pairs[i];
        size_t j = i;
        while (j > 0 && pairs[j-1].t > key.t) { pairs[j] = pairs[j-1]; j--; }
        pairs[j] = key;
    }

    *n_unique = 0;
    double prev = -1.0;
    for (size_t i = 0; i < n; i++) {
        if (!pairs[i].c && fabs(pairs[i].t - prev) > 1e-9) {
            (*n_unique)++;
            prev = pairs[i].t;
        }
    }

    if (*n_unique == 0) { free(pairs); return -3; }

    *survival_curve = (double*)malloc(*n_unique * sizeof(double));
    *time_points    = (double*)malloc(*n_unique * sizeof(double));
    if (!*survival_curve || !*time_points) {
        free(*survival_curve); free(*time_points); free(pairs);
        return -4;
    }

    double surv = 1.0;
    size_t at_risk = n;
    size_t km_idx = 0;

    for (size_t i = 0; i < n; ) {
        double current_t = pairs[i].t;
        size_t d = 0, cc = 0;
        while (i < n && fabs(pairs[i].t - current_t) < 1e-9) {
            if (pairs[i].c) cc++; else d++;
            i++;
        }
        if (d > 0 && at_risk > 0) {
            surv *= 1.0 - (double)d / (double)at_risk;
            (*survival_curve)[km_idx] = surv;
            (*time_points)[km_idx] = current_t;
            km_idx++;
        }
        at_risk -= (d + cc);
    }
    *n_unique = km_idx;
    free(pairs);
    return 0;
}
