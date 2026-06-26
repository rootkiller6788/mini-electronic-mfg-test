/**
 * bayes_reliability.c — Bayesian Reliability Analysis
 *
 * Implements L8 (Advanced Topics: Bayesian Weibull, conjugate priors,
 * MCMC for reliability, hierarchical models).
 *
 * Bayesian methods are increasingly important in reliability for:
 *   - Combining prior expert knowledge with limited test data
 *   - Small sample inference (e.g., one-shot devices, prototypes)
 *   - Hierarchical modeling of multi-level failure data
 *   - Sequential updating as new field data arrives
 *
 * References:
 *   - Gelman, A. et al. (2014). "Bayesian Data Analysis" (3rd ed.)
 *   - Hamada, M.S. et al. (2008). "Bayesian Reliability."
 *   - Robert, C.P. & Casella, G. (2004). "Monte Carlo Statistical
 *     Methods" (2nd ed.)
 *   - Meeker, W.Q. & Escobar, L.A. (1998). "Statistical Methods for
 *     Reliability Data."
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ─── L8: Conjugate Priors for Exponential Life Data ─────────────────── */

/*
 * Gamma-Poisson conjugate model for exponential failure rates.
 *
 * Prior:     λ ~ Gamma(α, β)
 * Likelihood: Data | λ ~ Exponential(λ) for n units, T total time
 * Posterior: λ | Data ~ Gamma(α + r, β + T)
 *
 * where r = number of failures, T = total time on test.
 *
 * This is the foundational conjugate model in reliability. The gamma
 * prior is flexible (can represent vague or informative prior knowledge)
 * and the update rule is simple additive arithmetic.
 *
 * Prior interpretation:
 *   α = "pseudo-failures" (strength of prior belief)
 *   β = "pseudo-time" (scale of prior belief)
 *   E[λ] = α/β (prior expected failure rate)
 *   Var(λ) = α/β² (prior uncertainty)
 *
 * After observing r failures in T hours:
 *   E[λ|data] = (α+r)/(β+T)  (posterior mean)
 *   Var(λ|data) = (α+r)/(β+T)²  (posterior variance)
 *
 * Reference: Martz, H.F. & Waller, R.A. (1982). "Bayesian Reliability
 *            Analysis." Wiley.
 */
typedef struct {
    double alpha;   /* Shape parameter (pseudo-failures) */
    double beta;    /* Rate parameter (pseudo-time) */
} gamma_prior_t;

/*
 * Update gamma prior with exponential life data.
 *
 * Posterior: Gamma(α + n_failures, β + total_time)
 */
gamma_prior_t bayes_update_gamma_poisson(double alpha, double beta,
                                          size_t n_failures,
                                          double total_time)
{
    gamma_prior_t posterior;
    posterior.alpha = alpha + (double)n_failures;
    posterior.beta  = beta + total_time;

    if (posterior.alpha <= 0.0 || posterior.beta <= 0.0) {
        posterior.alpha = 1e-10;
        posterior.beta  = 1e-10;
    }

    return posterior;
}

/*
 * Posterior predictive reliability for exponential with gamma prior.
 *
 * R(t | data) = (β+T)^(α+r) / (β+T+t)^(α+r)
 *
 * This is the Bayesian posterior predictive reliability — the
 * probability that a future unit survives time t, accounting for
 * both parameter uncertainty (via the posterior) and sampling
 * variability (via the exponential model).
 *
 * Key difference from plug-in (MLE) prediction: the predictive
 * distribution integrates over the posterior, producing wider
 * intervals that honestly reflect parameter uncertainty. This is
 * critical for small samples.
 */
double bayes_predictive_reliability(double alpha, double beta,
                                     size_t n_failures, double total_time,
                                     double t_future)
{
    double alpha_post = alpha + (double)n_failures;
    double beta_post  = beta + total_time;

    if (alpha_post <= 0.0 || beta_post <= 0.0 || t_future < 0.0)
        return NAN;

    return pow(beta_post / (beta_post + t_future), alpha_post);
}

/*
 * Bayesian MTTF estimate with gamma prior (posterior mean):
 *
 *   E[MTTF | data] = (β + T) / (α + r - 1)   for α+r > 1
 *
 * The posterior distribution of MTTF = 1/λ is an inverse-gamma:
 *   MTTF | data ~ Inv-Gamma(α+r, β+T)
 *
 * Posterior mean exists only if α+r > 1.
 * Posterior variance exists only if α+r > 2.
 */
double bayes_mttf_posterior_mean(double alpha, double beta,
                                  size_t n_failures, double total_time)
{
    double alpha_post = alpha + (double)n_failures;

    /* Mean of Inv-Gamma only exists for shape > 1 */
    if (alpha_post <= 1.0) return INFINITY;

    double beta_post = beta + total_time;
    return beta_post / (alpha_post - 1.0);
}

/*
 * Bayesian credible interval for exponential failure rate λ.
 *
 * Equal-tailed interval:
 *   Lower: Gamma(α_post, β_post) quantile at α/2
 *   Upper: Gamma(α_post, β_post) quantile at 1-α/2
 *
 * Uses the Wilson-Hilferty χ² approximation for gamma quantiles.
 *
 * @param alpha        Prior alpha
 * @param beta         Prior beta
 * @param n_failures   Observed failures
 * @param total_time   Total test time
 * @param credibility  Credible level (e.g., 0.90)
 * @param lambda_lower [out] Lower bound for λ
 * @param lambda_upper [out] Upper bound for λ
 * @return             0 on success
 */
int bayes_lambda_credible_interval(double alpha, double beta,
                                    size_t n_failures, double total_time,
                                    double credibility,
                                    double *lambda_lower,
                                    double *lambda_upper)
{
    if (credibility <= 0.0 || credibility >= 1.0) return -1;
    if (lambda_lower == NULL || lambda_upper == NULL) return -1;

    double alpha_post = alpha + (double)n_failures;
    double beta_post  = beta + total_time;
    double tail_prob = (1.0 - credibility) / 2.0;

    if (alpha_post <= 0.0 || beta_post <= 0.0) return -1;

    /*
     * Gamma quantile approximation:
     * If X ~ Gamma(k, θ), then 2X/θ ~ χ²(2k)
     *
     * So: λ_lower = χ²(tail_prob, 2α_post) / (2β_post)
     *     λ_upper = χ²(1-tail_prob, 2α_post) / (2β_post)
     *
     * Wilson-Hilferty χ² quantile: χ²_p,ν ≈ ν·(1 - 2/(9ν) + z_p·√(2/(9ν)))³
     */

    /* Normal quantile for lower tail p = tail_prob (< 0.5).
     * Abramowitz & Stegun 26.2.23 works for p ≥ 0.5. For p < 0.5: z(p) = -z(1-p). */
    double z_lo = 0.0, z_hi = 0.0;
    {
        double p_lo = tail_prob;
        double p_use = (p_lo < 0.5) ? (1.0 - p_lo) : p_lo;
        if (p_use < 0.0001) p_use = 0.0001;
        if (p_use > 0.9999) p_use = 0.9999;
        double t = sqrt(log(1.0 / ((1.0 - p_use) * (1.0 - p_use))));
        double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
        double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
        double num = c0 + c1 * t + c2 * t * t;
        double den = 1.0 + d1 * t + d2 * t * t + d3 * t * t * t;
        double z_val = t - num / den;
        z_lo = (p_lo < 0.5) ? -z_val : z_val;
    }

    /* Normal quantile for upper tail p = 1-tail_prob (> 0.5). Formula works directly. */
    {
        double p_hi = 1.0 - tail_prob;
        if (p_hi < 0.0001) p_hi = 0.0001;
        if (p_hi > 0.9999) p_hi = 0.9999;
        double t = sqrt(log(1.0 / ((1.0 - p_hi) * (1.0 - p_hi))));
        double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
        double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
        double num = c0 + c1 * t + c2 * t * t;
        double den = 1.0 + d1 * t + d2 * t * t + d3 * t * t * t;
        z_hi = t - num / den;
    }

    double nu = 2.0 * alpha_post;

    /* χ² quantile via Wilson-Hilferty */
    double term = 2.0 / (9.0 * nu);
    double chi2_lower = nu * pow(1.0 - term + z_lo * sqrt(term), 3.0);
    double chi2_upper = nu * pow(1.0 - term + z_hi * sqrt(term), 3.0);
    if (chi2_lower < 0.0) chi2_lower = 0.001;
    if (chi2_upper < 0.0) chi2_upper = 0.001;

    *lambda_lower = chi2_lower / (2.0 * beta_post);
    *lambda_upper = chi2_upper / (2.0 * beta_post);

    return 0;
}

/* ─── L8: Bayesian Weibull via Metropolis-Hastings ───────────────────── */

/**
 * Bayesian Weibull model with independent priors:
 *   β ~ Gamma(a_β, b_β)
 *   η ~ Gamma(a_η, b_η)   (or inverse-gamma for conjugacy approximation)
 *
 * Uses random-walk Metropolis-Hastings (RWMH) algorithm to sample
 * from the posterior distribution p(β, η | data).
 *
 * This is a Monte Carlo Markov Chain (MCMC) approach that can handle
 * any prior specification and arbitrarily censored data. Unlike MLE,
 * MCMC provides full posterior distributions, enabling:
 *   - Credible intervals for any function of parameters
 *   - Posterior distribution of reliability at any time
 *   - Model comparison via Bayes factors
 */
typedef struct {
    double *beta_samples;    /* Posterior samples of β */
    double *eta_samples;     /* Posterior samples of η */
    size_t n_samples;        /* Number of samples */
    size_t n_burnin;         /* Burn-in period */
    double acceptance_rate;  /* MH acceptance rate */
} bayes_weibull_result_t;

/*
 * Log-posterior for Weibull with gamma priors and right-censored data:
 *
 *   log p(β,η|data) ∝ log p(data|β,η) + log p(β) + log p(η)
 *
 * where:
 *   log p(data|β,η) = Σ_f [ln(β)-β·ln(η)+(β-1)·ln(t_i)-(t_i/η)^β]
 *                      + Σ_c [-(t_i/η)^β]
 *   log p(β) = (a_β-1)·ln(β) - b_β·β  (log gamma prior)
 *   log p(η) = (a_η-1)·ln(η) - b_η·η
 */
static double weibull_log_posterior(double beta, double eta,
                                     const double *times, const int *censored,
                                     size_t n,
                                     double a_beta, double b_beta,
                                     double a_eta, double b_eta)
{
    if (beta <= 0.0 || eta <= 0.0) return -INFINITY;

    double log_post = 0.0;

    /* Likelihood */
    for (size_t i = 0; i < n; i++) {
        double ratio = times[i] / eta;
        double tb = pow(ratio, beta);

        if (censored[i] == 0) {
            /* Failure: log f(t) */
            log_post += log(beta) - beta * log(eta) +
                        (beta - 1.0) * log(times[i]) - tb;
        } else {
            /* Right-censored: log R(t) */
            log_post += -tb;
        }
    }

    /* Priors */
    if (a_beta > 0.0 && b_beta > 0.0) {
        log_post += (a_beta - 1.0) * log(beta) - b_beta * beta;
    }
    if (a_eta > 0.0 && b_eta > 0.0) {
        log_post += (a_eta - 1.0) * log(eta) - b_eta * eta;
    }

    return log_post;
}

/*
 * Random-walk Metropolis-Hastings for Bayesian Weibull.
 *
 * Proposes new (β*, η*) from log-normal random walk:
 *   β* = β·exp(ε_β),  ε_β ~ N(0, σ_β²)
 *   η* = η·exp(ε_η),  ε_η ~ N(0, σ_η²)
 *
 * This log-normal proposal automatically respects positivity constraints
 * and handles the typically skewed posterior.
 *
 * Acceptance probability:
 *   α = min(1, p(β*,η*|data)·J(β,η|β*,η*) / p(β,η|data)·J(β*,η*|β,η))
 *
 * For log-normal symmetric random walk, J cancels.
 *
 * @param times      Failure/censor times
 * @param censored   Censoring indicators (1=censored, 0=failure)
 * @param n          Number of observations
 * @param a_beta, b_beta  Gamma prior hyperparameters for β
 * @param a_eta, b_eta    Gamma prior hyperparameters for η
 * @param n_iter     Number of MCMC iterations
 * @param prop_sd_beta  Proposal standard deviation for log(β)
 * @param prop_sd_eta   Proposal standard deviation for log(η)
 * @param result     [out] MCMC results
 * @return           0 on success
 *
 * Reference: Upadhyay, S.K. et al. (2001), "Bayesian analysis
 *            of the Weibull failure model." Metron.
 */
int bayes_weibull_mcmc(const double *times, const int *censored,
                        size_t n, size_t n_iter,
                        double a_beta, double b_beta,
                        double a_eta, double b_eta,
                        double prop_sd_beta, double prop_sd_eta,
                        bayes_weibull_result_t *result)
{
    if (times == NULL || censored == NULL || n < 2 ||
        n_iter < 100 || result == NULL)
        return -1;

    size_t n_burnin = n_iter / 4;
    size_t n_keep = n_iter - n_burnin;

    double *beta_chain = (double *)malloc(n_keep * sizeof(double));
    double *eta_chain = (double *)malloc(n_keep * sizeof(double));
    if (beta_chain == NULL || eta_chain == NULL) {
        free(beta_chain); free(eta_chain); return -1;
    }

    /* Initialize at prior means */
    double beta_cur = (a_beta > 0.0 && b_beta > 0.0) ? a_beta / b_beta : 1.5;
    double eta_cur  = (a_eta > 0.0 && b_eta > 0.0) ? a_eta / b_eta : 1000.0;

    if (beta_cur <= 0.0) beta_cur = 1.5;
    if (eta_cur <= 0.0) eta_cur = 1000.0;

    double lp_cur = weibull_log_posterior(beta_cur, eta_cur,
                                           times, censored, n,
                                           a_beta, b_beta,
                                           a_eta, b_eta);

    size_t n_accepted = 0;
    size_t sample_idx = 0;

    /* Simple PRNG (LCG) for reproducibility — NOT cryptographic */
    unsigned int seed = 12345u;

    for (size_t iter = 0; iter < n_iter; iter++) {
        /* Generate two uniform random numbers via LCG */
        seed = seed * 1103515245u + 12345u;
        double u1_lcg = (double)(seed & 0x7FFFFFFF) / (double)0x80000000;
        seed = seed * 1103515245u + 12345u;
        double u2_lcg = (double)(seed & 0x7FFFFFFF) / (double)0x80000000;

        /* Box-Muller transform: normal random variate */
        if (u1_lcg < 1e-10) u1_lcg = 1e-10;
        double eps_beta = sqrt(-2.0 * log(u1_lcg)) * cos(2.0 * M_PI * u2_lcg);

        seed = seed * 1103515245u + 12345u;
        u1_lcg = (double)(seed & 0x7FFFFFFF) / (double)0x80000000;
        seed = seed * 1103515245u + 12345u;
        u2_lcg = (double)(seed & 0x7FFFFFFF) / (double)0x80000000;
        if (u1_lcg < 1e-10) u1_lcg = 1e-10;
        double eps_eta = sqrt(-2.0 * log(u1_lcg)) * cos(2.0 * M_PI * u2_lcg);

        /* Propose new values from log-normal random walk */
        double beta_prop = beta_cur * exp(prop_sd_beta * eps_beta);
        double eta_prop  = eta_cur  * exp(prop_sd_eta  * eps_eta);

        if (beta_prop <= 0.0 || eta_prop <= 0.0) {
            /* Reject invalid proposal */
            if (iter >= n_burnin && sample_idx < n_keep) {
                beta_chain[sample_idx] = beta_cur;
                eta_chain[sample_idx]  = eta_cur;
                sample_idx++;
            }
            continue;
        }

        double lp_prop = weibull_log_posterior(beta_prop, eta_prop,
                                                times, censored, n,
                                                a_beta, b_beta,
                                                a_eta, b_eta);

        /* Log-acceptance ratio (Jacobian cancels for log-normal RW) */
        double log_alpha = lp_prop - lp_cur;

        /* Generate uniform random number for acceptance */
        seed = seed * 1103515245u + 12345u;
        double u_accept = (double)(seed & 0x7FFFFFFF) / (double)0x80000000;

        if (log_alpha >= 0.0 || log(u_accept) < log_alpha) {
            /* Accept */
            beta_cur = beta_prop;
            eta_cur  = eta_prop;
            lp_cur   = lp_prop;
            n_accepted++;
        }

        /* Store post-burnin */
        if (iter >= n_burnin && sample_idx < n_keep) {
            beta_chain[sample_idx] = beta_cur;
            eta_chain[sample_idx]  = eta_cur;
            sample_idx++;
        }
    }

    result->beta_samples = beta_chain;
    result->eta_samples  = eta_chain;
    result->n_samples    = n_keep;
    result->n_burnin     = n_burnin;
    result->acceptance_rate = (double)n_accepted / (double)n_iter;

    return 0;
}

/*
 * Posterior summary from MCMC samples.
 *
 * Computes posterior mean, median, and 95% credible interval
 * for β and η from the MCMC chain.
 */
typedef struct {
    double beta_mean;
    double beta_median;
    double beta_ci_lower;
    double beta_ci_upper;
    double eta_mean;
    double eta_median;
    double eta_ci_lower;
    double eta_ci_upper;
    double b10_mean;
    double b10_ci_lower;
    double b10_ci_upper;
} bayes_weibull_summary_t;

/*
 * Compute posterior summary statistics from MCMC output.
 */
int bayes_weibull_summarize(const bayes_weibull_result_t *mcmc,
                             bayes_weibull_summary_t *summary)
{
    if (mcmc == NULL || mcmc->n_samples == 0 || summary == NULL)
        return -1;

    memset(summary, 0, sizeof(*summary));

    size_t n = mcmc->n_samples;

    /* Sort samples for quantile computation */
    double *beta_sorted = (double *)malloc(n * sizeof(double));
    double *eta_sorted  = (double *)malloc(n * sizeof(double));
    double *b10_vals    = (double *)malloc(n * sizeof(double));
    if (!beta_sorted || !eta_sorted || !b10_vals) {
        free(beta_sorted); free(eta_sorted); free(b10_vals);
        return -1;
    }

    memcpy(beta_sorted, mcmc->beta_samples, n * sizeof(double));
    memcpy(eta_sorted,  mcmc->eta_samples,  n * sizeof(double));

    /* Simple insertion sort (n is moderate, after burn-in) */
    for (size_t i = 1; i < n; i++) {
        double key_b = beta_sorted[i];
        double key_e = eta_sorted[i];
        size_t j = i;
        while (j > 0 && beta_sorted[j-1] > key_b) {
            beta_sorted[j] = beta_sorted[j-1];
            eta_sorted[j]  = eta_sorted[j-1];
            j--;
        }
        beta_sorted[j] = key_b;
        eta_sorted[j]  = key_e;
    }

    /* Means */
    double sum_beta = 0.0, sum_eta = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum_beta += mcmc->beta_samples[i];
        sum_eta  += mcmc->eta_samples[i];
        /* B10 life for this sample */
        double b = mcmc->beta_samples[i];
        double e = mcmc->eta_samples[i];
        b10_vals[i] = e * pow(-log(0.90), 1.0 / b);
    }
    summary->beta_mean = sum_beta / (double)n;
    summary->eta_mean  = sum_eta  / (double)n;

    /* Medians and 95% CI (equal-tailed) */
    size_t idx_lower = (size_t)(0.025 * (double)n);
    size_t idx_median = n / 2;
    size_t idx_upper = (size_t)(0.975 * (double)n);

    if (idx_lower >= n) idx_lower = 0;
    if (idx_upper >= n) idx_upper = n - 1;

    summary->beta_median  = beta_sorted[idx_median];
    summary->beta_ci_lower = beta_sorted[idx_lower];
    summary->beta_ci_upper = beta_sorted[idx_upper];

    /* Sort eta for quantiles */
    for (size_t i = 1; i < n; i++) {
        double key = eta_sorted[i];
        size_t j = i;
        while (j > 0 && eta_sorted[j-1] > key) {
            eta_sorted[j] = eta_sorted[j-1];
            j--;
        }
        eta_sorted[j] = key;
    }

    summary->eta_median   = eta_sorted[idx_median];
    summary->eta_ci_lower = eta_sorted[idx_lower];
    summary->eta_ci_upper = eta_sorted[idx_upper];

    /* B10 summary */
    /* Sort b10_vals */
    for (size_t i = 1; i < n; i++) {
        double key = b10_vals[i];
        size_t j = i;
        while (j > 0 && b10_vals[j-1] > key) {
            b10_vals[j] = b10_vals[j-1];
            j--;
        }
        b10_vals[j] = key;
    }

    summary->b10_mean    = 0.0;
    for (size_t i = 0; i < n; i++) summary->b10_mean += b10_vals[i];
    summary->b10_mean    /= (double)n;
    summary->b10_ci_lower = b10_vals[idx_lower];
    summary->b10_ci_upper = b10_vals[idx_upper];

    free(beta_sorted); free(eta_sorted); free(b10_vals);
    return 0;
}

/*
 * Free MCMC results.
 */
void bayes_weibull_free(bayes_weibull_result_t *result)
{
    if (result == NULL) return;
    free(result->beta_samples);
    free(result->eta_samples);
    memset(result, 0, sizeof(*result));
}

/* ─── L8: Hierarchical Bayesian Reliability ──────────────────────────── */

/*
 * Hierarchical model for multi-batch reliability data.
 *
 * When data comes from multiple batches/lots, a hierarchical model
 * shares information across batches via hyper-priors:
 *
 *   λ_b ~ Gamma(α, β)     for batch b = 1, ..., B
 *   t_{b,i} ~ Exp(λ_b)    for unit i in batch b
 *   α ~ Gamma(a_α, b_α)   hyper-prior on shape
 *   β ~ Gamma(a_β, b_β)   hyper-prior on rate
 *
 * The hyper-priors induce "shrinkage": extreme batch estimates are
 * pulled toward the population mean, reducing variance at the cost
 * of slight bias. This is the James-Stein effect in reliability.
 *
 * We use an empirical Bayes (EB) approximation: estimate α, β from
 * the batch-level MLEs using method of moments, then compute
 * shrunken estimates for each batch.
 */

/*
 * Empirical Bayes shrinkage for batch failure rates.
 *
 * Given batch-level MLEs λ̂_b with sample sizes n_b and total time T_b,
 * compute:
 *   Grand mean: λ̄ = Σ w_b·λ̂_b / Σ w_b  (weighted by precision)
 *   Between-batch variance: τ² = max(0, Var(λ̂) - mean(SE²))
 *
 * Then shrunken estimate for batch b:
 *   λ̃_b = (λ̂_b/SE²_b + λ̄/τ²) / (1/SE²_b + 1/τ²)
 *
 * This is the empirical Bayes estimator that minimizes mean squared
 * error by trading bias for variance reduction.
 *
 * Reference: Efron, B. & Morris, C. (1975), "Data analysis using
 *            Stein's estimator and its generalizations." JASA.
 *
 * @param lambda_mle     Batch-level MLEs of failure rate
 * @param se_mle         Batch-level standard errors of MLE
 * @param n_batches      Number of batches
 * @param lambda_shrunk  [out] Shrunken estimates
 * @return               0 on success
 */
int empirical_bayes_shrinkage(const double *lambda_mle,
                               const double *se_mle,
                               size_t n_batches,
                               double *lambda_shrunk)
{
    if (lambda_mle == NULL || se_mle == NULL ||
        lambda_shrunk == NULL || n_batches < 2)
        return -1;

    /* Compute weighted grand mean */
    double sum_w_lambda = 0.0;
    double sum_w = 0.0;

    for (size_t i = 0; i < n_batches; i++) {
        if (se_mle[i] <= 0.0) return -1;
        double w = 1.0 / (se_mle[i] * se_mle[i]);
        sum_w_lambda += w * lambda_mle[i];
        sum_w += w;
    }

    double lambda_bar = sum_w_lambda / sum_w;

    /* Between-batch variance via method of moments */
    double ss = 0.0;
    double mean_se2 = 0.0;

    for (size_t i = 0; i < n_batches; i++) {
        ss += (lambda_mle[i] - lambda_bar) * (lambda_mle[i] - lambda_bar);
        mean_se2 += se_mle[i] * se_mle[i];
    }

    double tau_sq = ss / (double)(n_batches - 1) - mean_se2 / (double)n_batches;
    if (tau_sq < 0.0) tau_sq = 0.0;  /* Negative variance → zero shrinkage */

    /* Shrunken estimates */
    for (size_t i = 0; i < n_batches; i++) {
        double vi = se_mle[i] * se_mle[i];

        if (tau_sq > 0.0) {
            /* James-Stein positive-part estimator */
            double B = vi / (vi + tau_sq);
            lambda_shrunk[i] = lambda_bar + (1.0 - B) * (lambda_mle[i] - lambda_bar);
        } else {
            /* All batches identical → use grand mean */
            lambda_shrunk[i] = lambda_bar;
        }
    }

    return 0;
}
