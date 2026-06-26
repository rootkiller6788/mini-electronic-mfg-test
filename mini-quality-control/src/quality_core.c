/**
 * quality_core.c - Core Quality Control Implementation
 *
 * Implements L1, L2, L4 (fundamental quality laws and definitions)
 *
 * References:
 *   - Montgomery, "Introduction to Statistical Quality Control" (2020)
 *   - Shewhart, "Economic Control of Quality of Manufactured Product" (1931)
 *   - Juran & Godfrey, "Juran's Quality Handbook" (1999)
 *   - Motorola Six Sigma methodology
 *   - Dodge & Romig, "Sampling Inspection Tables" (1959)
 */
#include "quality_control.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ─── L2: Control Chart Constants (Shewhart Factors) ──────────────────── */

/*
 * d2 factors for n=2..25.
 * d2(n) = E[R]/sigma for samples from N(0,1).
 * Source: Harter (1960), "Tables of Range and Studentized Range"
 * Also: ASTM E2586-19, Table X2.1
 */
const double QC_D2[26] = {
    0.0,      /* n=0 (unused) */
    0.0,      /* n=1 (undefined) */
    1.12838,  /* n=2 */
    1.69257,  /* n=3 */
    2.05876,  /* n=4 */
    2.32593,  /* n=5 */
    2.53441,  /* n=6 */
    2.70436,  /* n=7 */
    2.84720,  /* n=8 */
    2.97003,  /* n=9 */
    3.07751,  /* n=10 */
    3.17287,  /* n=11 */
    3.25845,  /* n=12 */
    3.33598,  /* n=13 */
    3.40676,  /* n=14 */
    3.47183,  /* n=15 */
    3.53198,  /* n=16 */
    3.58788,  /* n=17 */
    3.64007,  /* n=18 */
    3.68896,  /* n=19 */
    3.73495,  /* n=20 */
    3.77831,  /* n=21 */
    3.81929,  /* n=22 */
    3.85814,  /* n=23 */
    3.89504,  /* n=24 */
    3.93018   /* n=25 */
};

/*
 * c4 factors for n=2..25.
 * c4(n) = E[S]/sigma for samples from N(0,1).
 * c4 = sqrt(2/(n-1)) * Gamma(n/2) / Gamma((n-1)/2)
 */
const double QC_C4[26] = {
    0.0,
    0.0,
    0.7978846,  /* n=2 */
    0.8862269,  /* n=3 */
    0.9213177,  /* n=4 */
    0.9399851,  /* n=5 */
    0.9515332,  /* n=6 */
    0.9593688,  /* n=7 */
    0.9650305,  /* n=8 */
    0.9693103,  /* n=9 */
    0.9726593,  /* n=10 */
    0.9753501,  /* n=11 */
    0.9775586,  /* n=12 */
    0.9794056,  /* n=13 */
    0.9809713,  /* n=14 */
    0.9823157,  /* n=15 */
    0.9834835,  /* n=16 */
    0.9845066,  /* n=17 */
    0.9854100,  /* n=18 */
    0.9862138,  /* n=19 */
    0.9869337,  /* n=20 */
    0.9875820,  /* n=21 */
    0.9881683,  /* n=22 */
    0.9887005,  /* n=23 */
    0.9891851,  /* n=24 */
    0.9896276   /* n=25 */
};

/* A2 = 3 / (d2 * sqrt(n)) */
const double QC_A2[26] = {
    0.0, 0.0,
    1.88079,  /* n=2 */
    1.02335,  /* n=3 */
    0.72859,  /* n=4 */
    0.57686,  /* n=5 */
    0.48320,  /* n=6 */
    0.41929,  /* n=7 */
    0.37259,  /* n=8 */
    0.33667,  /* n=9 */
    0.30824,  /* n=10 */
    0.28513,  /* n=11 */
    0.26587,  /* n=12 */
    0.24960,  /* n=13 */
    0.23559,  /* n=14 */
    0.22331,  /* n=15 */
    0.21237,  /* n=16 */
    0.20253,  /* n=17 */
    0.19364,  /* n=18 */
    0.18546,  /* n=19 */
    0.17798,  /* n=20 */
    0.17111,  /* n=21 */
    0.16479,  /* n=22 */
    0.15894,  /* n=23 */
    0.15349,  /* n=24 */
    0.14842   /* n=25 */
};

/* D3, D4 for R chart (n=2..25) */
const double QC_D3[26] = {
    0.0, 0.0,
    0.0, 0.0, 0.0, 0.0, 0.0,
    0.0757,   /* n=7 */
    0.1362,   /* n=8 */
    0.1840,   /* n=9 */
    0.2227,   /* n=10 */
    0.2554,   /* n=11 */
    0.2833,   /* n=12 */
    0.3074,   /* n=13 */
    0.3286,   /* n=14 */
    0.3474,   /* n=15 */
    0.3643,   /* n=16 */
    0.3791,   /* n=17 */
    0.3924,   /* n=18 */
    0.4044,   /* n=19 */
    0.4151,   /* n=20 */
    0.4248,   /* n=21 */
    0.4337,   /* n=22 */
    0.4418,   /* n=23 */
    0.4493,   /* n=24 */
    0.4562    /* n=25 */
};

const double QC_D4[26] = {
    0.0, 0.0,
    3.2665,  /* n=2 */
    2.5746,  /* n=3 */
    2.2821,  /* n=4 */
    2.1145,  /* n=5 */
    2.0038,  /* n=6 */
    1.9243,  /* n=7 */
    1.8637,  /* n=8 */
    1.8160,  /* n=9 */
    1.7767,  /* n=10 */
    1.7442,  /* n=11 */
    1.7164,  /* n=12 */
    1.6924,  /* n=13 */
    1.6713,  /* n=14 */
    1.6526,  /* n=15 */
    1.6361,  /* n=16 */
    1.6213,  /* n=17 */
    1.6079,  /* n=18 */
    1.5959,  /* n=19 */
    1.5849,  /* n=20 */
    1.5749,  /* n=21 */
    1.5657,  /* n=22 */
    1.5573,  /* n=23 */
    1.5496,  /* n=24 */
    1.5424    /* n=25 */
};

/* B3, B4 for S chart (n=2..25) */
const double QC_B3[26] = {
    0.0, 0.0,
    0.0, 0.0, 0.0, 0.0,
    0.0297,   /* n=6 */
    0.1181,   /* n=7 */
    0.1851,   /* n=8 */
    0.2391,   /* n=9 */
    0.2837,   /* n=10 */
    0.3213,   /* n=11 */
    0.3537,   /* n=12 */
    0.3817,   /* n=13 */
    0.4063,   /* n=14 */
    0.4282,   /* n=15 */
    0.4479,   /* n=16 */
    0.4655,   /* n=17 */
    0.4815,   /* n=18 */
    0.4961,   /* n=19 */
    0.5096,   /* n=20 */
    0.5220,   /* n=21 */
    0.5335,   /* n=22 */
    0.5441,   /* n=23 */
    0.5540,   /* n=24 */
    0.5633    /* n=25 */
};

const double QC_B4[26] = {
    0.0, 0.0,
    3.2665,  /* n=2 */
    2.5682,  /* n=3 */
    2.2660,  /* n=4 */
    2.0890,  /* n=5 */
    1.9701,  /* n=6 */
    1.8819,  /* n=7 */
    1.8149,  /* n=8 */
    1.7609,  /* n=9 */
    1.7163,  /* n=10 */
    1.6787,  /* n=11 */
    1.6463,  /* n=12 */
    1.6183,  /* n=13 */
    1.5937,  /* n=14 */
    1.5718,  /* n=15 */
    1.5521,  /* n=16 */
    1.5345,  /* n=17 */
    1.5185,  /* n=18 */
    1.5039,  /* n=19 */
    1.4904,  /* n=20 */
    1.4780,  /* n=21 */
    1.4665,  /* n=22 */
    1.4559,  /* n=23 */
    1.4460,  /* n=24 */
    1.4367    /* n=25 */
};

/* ─── L2: Factor Lookup ───────────────────────────────────────────────── */

double qc_d2(int n) {
    if (n < 2 || n > 25) return -1.0;
    return QC_D2[n];
}

double qc_c4(int n) {
    if (n < 2 || n > 25) return -1.0;
    return QC_C4[n];
}

/* ─── L4.1: Shewhart Control Limits ───────────────────────────────────── */

void qc_shewhart_control_limits(double grand_mean, double sigma,
                                double range_bar, int n,
                                double *cl, double *ucl, double *lcl)
{
    /* Guard: null pointers */
    if (!cl || !ucl || !lcl) return;
    if (n < 2) { *cl = grand_mean; *ucl = grand_mean; *lcl = grand_mean; return; }

    *cl = grand_mean;

    if (sigma > 0.0) {
        /* Known sigma: UCL/LCL = mu +- 3*sigma/sqrt(n) */
        double se = sigma / sqrt((double)n);
        *ucl = grand_mean + 3.0 * se;
        *lcl = grand_mean - 3.0 * se;
    } else {
        /* Unknown sigma, use R-bar and A2 factor */
        if (n > 25) n = 25;
        double a2 = QC_A2[n];
        *ucl = grand_mean + a2 * range_bar;
        *lcl = grand_mean - a2 * range_bar;
    }
}

/* ─── L4.2: Process Capability Cp ─────────────────────────────────────── */

double qc_cp(double usl, double lsl, double sigma_within)
{
    /* Guard against zero/negative sigma and invalid spec width */
    if (sigma_within <= 0.0) return 0.0;
    if (usl <= lsl) return 0.0;

    return (usl - lsl) / (6.0 * sigma_within);
}

/* ─── L4.3: Process Capability Cpk ────────────────────────────────────── */

double qc_cpk(double mu, double usl, double lsl, double sigma_within)
{
    if (sigma_within <= 0.0) return 0.0;
    if (usl <= lsl) return 0.0;

    double cpu = (usl - mu) / (3.0 * sigma_within);
    double cpl = (mu - lsl) / (3.0 * sigma_within);

    return (cpu < cpl) ? cpu : cpl;
}

/* ─── L4.4: Process Performance Pp/Ppk ────────────────────────────────── */

void qc_pp_ppk(double mu, double usl, double lsl, double sigma_overall,
               double *pp, double *ppk)
{
    if (!pp || !ppk) return;

    if (sigma_overall <= 0.0 || usl <= lsl) {
        *pp = 0.0;
        *ppk = 0.0;
        return;
    }

    *pp = (usl - lsl) / (6.0 * sigma_overall);

    double cpu = (usl - mu) / (3.0 * sigma_overall);
    double cpl = (mu - lsl) / (3.0 * sigma_overall);
    *ppk = (cpu < cpl) ? cpu : cpl;
}

/* ─── L4.5: Taguchi Cpm ───────────────────────────────────────────────── */

double qc_cpm(double mu, double usl, double lsl, double sigma, double T)
{
    if (sigma <= 0.0 || usl <= lsl) return 0.0;

    double bias = mu - T;
    double tau = sqrt(sigma * sigma + bias * bias);

    if (tau <= 0.0) return 0.0;

    return (usl - lsl) / (6.0 * tau);
}

/* ─── L4.6: OC Curve - Probability of Acceptance ──────────────────────── */

/**
 * Binomial coefficient C(n,k) computed safely.
 * Uses multiplicative formula to avoid overflow: C(n,k) = product (n-k+i)/i.
 */
static double binomial_coef(int n, int k) {
    if (k < 0 || k > n) return 0.0;
    if (k == 0 || k == n) return 1.0;
    if (k > n - k) k = n - k;  /* Use smaller k */

    double result = 1.0;
    for (int i = 1; i <= k; i++) {
        result *= (double)(n - k + i) / (double)i;
    }
    return result;
}

/**
 * Binomial probability mass function: P(X=k) = C(n,k) * p^k * (1-p)^(n-k)
 */
static double binomial_pmf(int n, int k, double p) {
    if (p < 0.0 || p > 1.0) return 0.0;
    if (p == 0.0) return (k == 0) ? 1.0 : 0.0;
    if (p == 1.0) return (k == n) ? 1.0 : 0.0;

    return binomial_coef(n, k) * pow(p, (double)k) * pow(1.0 - p, (double)(n - k));
}

/**
 * Poisson PDF approximation: P(X=k) = (lambda^k * exp(-lambda)) / k!
 */
static double poisson_pmf(double lambda, int k) {
    if (lambda <= 0.0) return (k == 0) ? 1.0 : 0.0;
    if (k < 0) return 0.0;

    double log_p = k * log(lambda) - lambda;
    for (int i = 2; i <= k; i++) log_p -= log((double)i);
    return exp(log_p);
}

/**
 * Hypergeometric PDF: P(X=k) = C(D,k) * C(N-D, n-k) / C(N, n)
 * D = p * N (defective items in lot), n = sample size, N = lot size, k = found defects
 */
static double hypergeometric_pmf(int N, int D, int n, int k) {
    if (k < 0 || k > n || k > D) return 0.0;
    if (n - k > N - D) return 0.0;

    return binomial_coef(D, k) * binomial_coef(N - D, n - k) / binomial_coef(N, n);
}

double qc_oc_curve(int n, int c, double p, int method, int lot_size)
{
    /* Guard against invalid inputs */
    if (n <= 0 || c < 0) return -1.0;
    if (p < 0.0) p = 0.0;
    if (p > 1.0) p = 1.0;

    double pa = 0.0;

    switch (method) {
        case 0: { /* Binomial */
            for (int k = 0; k <= c; k++) {
                pa += binomial_pmf(n, k, p);
            }
            break;
        }
        case 1: { /* Poisson approximation (n large, p small) */
            double lambda = (double)n * p;
            for (int k = 0; k <= c; k++) {
                pa += poisson_pmf(lambda, k);
            }
            break;
        }
        case 2: { /* Hypergeometric (finite lot) */
            if (lot_size <= 0) return -1.0;
            int D = (int)(p * (double)lot_size + 0.5);
            if (D < 0) D = 0;
            if (D > lot_size) D = lot_size;
            for (int k = 0; k <= c && k <= n && k <= D; k++) {
                pa += hypergeometric_pmf(lot_size, D, n, k);
            }
            break;
        }
        default:
            return -1.0;
    }

    /* Clamp to [0, 1] to handle floating-point edge cases */
    if (pa < 0.0) pa = 0.0;
    if (pa > 1.0) pa = 1.0;
    return pa;
}

/* ─── L4.7: Average Outgoing Quality (AOQ) ────────────────────────────── */

double qc_aoq(int n, int c, int lot_size, double p)
{
    if (n <= 0 || c < 0 || lot_size <= n || p < 0.0 || p > 1.0)
        return -1.0;

    double pa = qc_oc_curve(n, c, p, 0, lot_size);
    if (pa < 0.0) return -1.0;

    /* AOQ = p * Pa * (N-n)/N for rectifying inspection */
    double correction = (double)(lot_size - n) / (double)lot_size;
    return p * pa * correction;
}

/* ─── L4.8: Average Total Inspection (ATI) ────────────────────────────── */

double qc_ati(int n, int c, int lot_size, double p)
{
    if (n <= 0 || c < 0 || lot_size <= n || p < 0.0 || p > 1.0)
        return -1.0;

    double pa = qc_oc_curve(n, c, p, 0, lot_size);
    if (pa < 0.0) return -1.0;

    /* ATI = n + (1 - Pa) * (N - n) for rectifying single sampling */
    return (double)n + (1.0 - pa) * (double)(lot_size - n);
}

/* ─── Rational Approx of Normal CDF Inverse (L4.9 helper) ─────────────── */

/**
 * Abramowitz-Stegun approximation of Phi^{-1}(p).
 * Reference: Abramowitz & Stegun 26.2.23 (Algorithm AS 241)
 * Accurate to ~1.5e-9 for 1e-38 < p < 1-1e-38.
 */
double normsinv(double p) {
    if (p <= 0.0) return -10.0;
    if (p >= 1.0) return 10.0;

    double q = p - 0.5;
    double r, val;

    if (fabs(q) <= 0.425) {
        /* Central region: AS241 algorithm */
        r = 0.180625 - q * q;
        /* Numerator: a0 + a1*r + a2*r^2 + ... + a7*r^7 */
        double num = (((((((
            2.5090809287301226727e+3) * r +
            3.3430575583588128105e+4) * r +
            6.7265770927008700853e+4) * r +
            4.5921953931549871457e+4) * r +
            1.3731693765509461125e+4) * r +
            1.9715909503065514427e+3) * r +
            1.3314166789178437745e+2) * r +
            3.3871328727963666080e+0;
        /* Denominator: 1 + d1*r + d2*r^2 + ... + d7*r^7 */
        double den = (((((((
            5.2264952788528545610e+3) * r +
            2.8729085735721942674e+4) * r +
            3.9307895800092710610e+4) * r +
            2.1213794301586595867e+4) * r +
            5.3941960214247511077e+3) * r +
            6.8718700749205790830e+2) * r +
            4.2313330701600911252e+1) * r +
            1.0;
        val = q * num / den;
    } else {
        /* Tail region */
        if (q > 0.0) r = 1.0 - p; else r = p;
        r = sqrt(-log(r));

        if (r <= 5.0) {
            r -= 1.6;
            double num = (((((((
                7.74545014278341407640e-4) * r +
                2.27238449892691845833e-2) * r +
                2.41780725177450611770e-1) * r +
                1.27045825245236838258e+0) * r +
                3.64784832476320460504e+0) * r +
                5.76949722146069140550e+0) * r +
                4.63033784615654529590e+0) * r +
                1.42343711074968357734e+0;
            double den = (((((((
                1.05075007164441684324e-9) * r +
                5.47593808499534494600e-4) * r +
                1.51986665636164571966e-2) * r +
                1.48103976427480074590e-1) * r +
                6.89767334985100004550e-1) * r +
                1.67638483018380384940e+0) * r +
                2.05319162663775882187e+0) * r +
                1.0;
            val = num / den;
        } else {
            r -= 5.0;
            double num = (((((((
                2.01033439929228813265e-7) * r +
                2.71155556874348757815e-5) * r +
                1.24266094738807843860e-3) * r +
                2.65321895265761230930e-2) * r +
                2.96560571828504891230e-1) * r +
                1.78482653991729133580e+0) * r +
                5.46378491116411436990e+0) * r +
                6.65790464350110377720e+0;
            double den = (((((((
                2.04426310338993978564e-15) * r +
                1.42151175831644588870e-7) * r +
                1.84631831751005468180e-5) * r +
                7.86869131145613259100e-4) * r +
                1.48753612908506148525e-2) * r +
                1.36929880922735805310e-1) * r +
                5.99832206555887937690e-1) * r +
                1.0;
            val = num / den;
        }
        if (q < 0.0) val = -val;
    }
    return val;
}

/**
 * Abramowitz-Stegun approximation of Phi(x) = CDF of N(0,1).
 * Reference: Abramowitz & Stegun 26.2.17
 * Accurate to ~7.5e-8.
 */
double normcdf(double x) {
    const double a1 =  0.254829592;
    const double a2 = -0.284496736;
    const double a3 =  1.421413741;
    const double a4 = -1.453152027;
    const double a5 =  1.061405429;
    const double p  =  0.3275911;

    int sign = (x < 0.0) ? -1 : 1;
    x = fabs(x) / sqrt(2.0);

    double t = 1.0 / (1.0 + p * x);
    double y = 1.0 - (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t * exp(-x * x);

    return 0.5 * (1.0 + sign * y);
}

/* ─── L4.9: DPMO <-> Sigma Level Conversion ───────────────────────────── */

double qc_dpmo_to_sigma(double dpmo)
{
    if (dpmo <= 0.0) return 6.0;  /* Best-case (arbitrary cap) */
    if (dpmo >= 1000000.0) return 0.0;

    /* Z_bench = Phi^{-1}(1 - dpmo/1e6) */
    double p_ok = 1.0 - dpmo / 1000000.0;

    /* Guard: if dpmo is near 1e6, avoid normsinv(0) */
    if (p_ok <= 0.0) return 0.0;
    if (p_ok >= 1.0) return 6.0;

    double z_bench = normsinv(p_ok);

    /* Sigma level with 1.5 shift */
    double sigma_level = z_bench + 1.5;
    if (sigma_level < 0.0) sigma_level = 0.0;
    return sigma_level;
}

double qc_sigma_to_dpmo(double sigma_level)
{
    if (sigma_level <= 0.0) return 1000000.0;
    if (sigma_level >= 6.0) return 3.4;  /* Classic 6-sigma DPMO */

    double z_bench = sigma_level - 1.5;
    double p_ok = normcdf(z_bench);
    double dpmo = (1.0 - p_ok) * 1000000.0;
    if (dpmo < 0.0) dpmo = 0.0;
    return dpmo;
}

/* ─── L4.10: Yield from Normal Distribution ───────────────────────────── */

double qc_yield_normal(double mu, double sigma, double usl, double lsl,
                       double *ppm_defective)
{
    if (sigma <= 0.0) {
        if (ppm_defective) *ppm_defective = 0.0;
        return (mu >= lsl && mu <= usl) ? 1.0 : 0.0;
    }

    double z_usl = (usl - mu) / sigma;
    double z_lsl = (lsl - mu) / sigma;

    double phi_usl = normcdf(z_usl);
    double phi_lsl = normcdf(z_lsl);

    double yield = phi_usl - phi_lsl;
    if (yield < 0.0) yield = 0.0;
    if (yield > 1.0) yield = 1.0;

    if (ppm_defective) {
        *ppm_defective = (1.0 - yield) * 1000000.0;
    }

    return yield;
}

/* ─── L4.11: Rolled Throughput Yield ──────────────────────────────────── */

double qc_rolled_throughput_yield(const double *yields, int k)
{
    if (!yields || k <= 0) return 0.0;

    double yrt = 1.0;
    for (int i = 0; i < k; i++) {
        /* Guard: each yield must be in [0,1] */
        double yi = yields[i];
        if (yi < 0.0) yi = 0.0;
        if (yi > 1.0) yi = 1.0;
        yrt *= yi;
        if (yrt <= 0.0) return 0.0;
    }
    return yrt;
}

/* ─── L2: Western Electric Rule Application ───────────────────────────── */

/**
 * Check Rule 1: One point beyond 3-sigma limits.
 * Examines a single subgroup.
 */
static int rule_one_point_beyond_3sigma(const qc_control_chart_t *chart, int idx)
{
    if (idx < 0 || idx >= chart->num_subgroups) return 0;

    double xbar = chart->subgroups[idx].xbar;
    return (xbar > chart->ucl || xbar < chart->lcl) ? 1 : 0;
}

/**
 * Check Rule 2: Two of three consecutive points beyond 2-sigma (same side).
 */
static int rule_two_of_three_beyond_2sigma(const qc_control_chart_t *chart, int idx)
{
    if (idx < 2 || idx >= chart->num_subgroups) return 0;

    double sigma = chart->sigma_estimate;
    if (sigma <= 0.0) return 0;

    double ucl2 = chart->cl + 2.0 * sigma;
    double lcl2 = chart->cl - 2.0 * sigma;

    /* Check triples ending at idx: (idx-2, idx-1, idx) */
    int above = 0, below = 0;
    for (int j = idx - 2; j <= idx; j++) {
        double x = chart->subgroups[j].xbar;
        if (x > ucl2) above++;
        if (x < lcl2) below++;
    }

    /* Must be same side (all high or all low) and at least 2 of 3 */
    if (above >= 2 && below == 0) return 1;
    if (below >= 2 && above == 0) return 1;
    return 0;
}

/**
 * Check Rule 3: Four of five consecutive > 1-sigma same side.
 */
static int rule_four_of_five_beyond_1sigma(const qc_control_chart_t *chart, int idx)
{
    if (idx < 4 || idx >= chart->num_subgroups) return 0;

    double sigma = chart->sigma_estimate;
    if (sigma <= 0.0) return 0;

    double ucl1 = chart->cl + sigma;
    double lcl1 = chart->cl - sigma;

    int above = 0, below = 0;
    for (int j = idx - 4; j <= idx; j++) {
        double x = chart->subgroups[j].xbar;
        if (x > ucl1) above++;
        if (x < lcl1) below++;
    }

    if (above >= 4 && below == 0) return 1;
    if (below >= 4 && above == 0) return 1;
    return 0;
}

/**
 * Check Rule 4: Eight consecutive points on same side of center line.
 */
static int rule_eight_consecutive_same_side(const qc_control_chart_t *chart, int idx)
{
    if (idx < 7 || idx >= chart->num_subgroups) return 0;

    int all_above = 1, all_below = 1;
    for (int j = idx - 7; j <= idx; j++) {
        double x = chart->subgroups[j].xbar;
        if (x <= chart->cl) all_above = 0;
        if (x >= chart->cl) all_below = 0;
    }
    return (all_above || all_below) ? 1 : 0;
}

/**
 * Check Rule 5: Six consecutive points trending (all increasing or decreasing).
 */
static int rule_six_trending(const qc_control_chart_t *chart, int idx)
{
    if (idx < 5 || idx >= chart->num_subgroups) return 0;

    int increasing = 1, decreasing = 1;
    for (int j = idx - 4; j <= idx; j++) {
        double prev = chart->subgroups[j-1].xbar;
        double curr = chart->subgroups[j].xbar;
        if (curr <= prev) increasing = 0;
        if (curr >= prev) decreasing = 0;
    }
    return (increasing || decreasing) ? 1 : 0;
}

/**
 * Check Rule 6: Fourteen consecutive points alternating up and down.
 */
int rule_fourteen_alternating(const qc_control_chart_t *chart, int idx)
{
    if (idx < 13 || idx >= chart->num_subgroups) return 0;

    for (int j = idx - 11; j <= idx; j++) {
        double d1 = chart->subgroups[j-1].xbar - chart->subgroups[j-2].xbar;
        double d2 = chart->subgroups[j].xbar - chart->subgroups[j-1].xbar;
        /* Alternating: d1 and d2 must have opposite signs */
        if (d1 * d2 >= 0.0) return 0;
    }
    return 1;
}

/**
 * Check Rule 7: Fifteen consecutive points within +-1 sigma.
 */
static int rule_fifteen_within_1sigma(const qc_control_chart_t *chart, int idx)
{
    if (idx < 14 || idx >= chart->num_subgroups) return 0;

    double sigma = chart->sigma_estimate;
    if (sigma <= 0.0) return 0;

    double ucl1 = chart->cl + sigma;
    double lcl1 = chart->cl - sigma;

    for (int j = idx - 14; j <= idx; j++) {
        double x = chart->subgroups[j].xbar;
        if (x > ucl1 || x < lcl1) return 0;
    }
    return 1;
}

/**
 * Check Rule 8: Eight consecutive points beyond +-1 sigma (either side).
 */
static int rule_eight_beyond_1sigma_either(const qc_control_chart_t *chart, int idx)
{
    if (idx < 7 || idx >= chart->num_subgroups) return 0;

    double sigma = chart->sigma_estimate;
    if (sigma <= 0.0) return 0;

    double ucl1 = chart->cl + sigma;
    double lcl1 = chart->cl - sigma;

    for (int j = idx - 7; j <= idx; j++) {
        double x = chart->subgroups[j].xbar;
        if (x >= lcl1 && x <= ucl1) return 0;
    }
    return 1;
}

/* Rule dispatch table */
typedef int (*rule_func)(const qc_control_chart_t *, int);
static const rule_func RULE_FUNCS[QC_RULE_COUNT] = {
    rule_one_point_beyond_3sigma,
    rule_two_of_three_beyond_2sigma,
    rule_four_of_five_beyond_1sigma,
    rule_eight_consecutive_same_side,
    rule_six_trending,
    rule_fourteen_alternating,
    rule_fifteen_within_1sigma,
    rule_eight_beyond_1sigma_either
};

int qc_test_rule(qc_control_chart_t *chart, qc_rule_type_t rule, int subgroup_index)
{
    if (!chart || rule < 0 || rule >= QC_RULE_COUNT) return 0;
    return RULE_FUNCS[rule](chart, subgroup_index);
}

int qc_apply_western_electric_rules(qc_control_chart_t *chart)
{
    if (!chart) return -1;

    int total = 0;

    /* Initialize violation counts */
    for (int r = 0; r < QC_RULE_COUNT; r++) {
        chart->violations[r] = 0;
    }

    /* Test each subgroup against each rule */
    for (int i = 0; i < chart->num_subgroups; i++) {
        for (int r = 0; r < QC_RULE_COUNT; r++) {
            if (RULE_FUNCS[r](chart, i)) {
                chart->violations[r]++;
            }
        }
    }

    for (int r = 0; r < QC_RULE_COUNT; r++) {
        total += chart->violations[r];
    }

    chart->total_out_of_control = total;
    chart->is_stable = (total == 0) ? 1 : 0;

    /* Determine stability state */
    if (total == 0) {
        chart->stability = QC_STABLE;
    } else {
        /* Default to worst common case */
        if (chart->violations[QC_RULE_ONE_POINT_BEYOND_3SIGMA] > 0) {
            chart->stability = QC_UNSTABLE_MEAN_SHIFT;
        } else if (chart->violations[QC_RULE_SIX_TRENDING] > 0) {
            chart->stability = QC_UNSTABLE_TREND;
        } else if (chart->violations[QC_RULE_FIFTEEN_WITHIN_1SIGMA] > 0) {
            chart->stability = QC_UNSTABLE_STRATIFICATION;
        } else {
            chart->stability = QC_UNSTABLE_MEAN_SHIFT;
        }
    }

    return total;
}
