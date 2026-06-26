/**
 * sampling_plan.c - Acceptance Sampling Implementation
 *
 * Implements L5 (Algorithms/Methods) for sampling plan design,
 * ISO 2859 lookup, OC curves, and switching rules.
 *
 * References:
 *   - Dodge & Romig, "Sampling Inspection Tables" (1959)
 *   - ISO 2859-1:1999 / ANSI/ASQ Z1.4-2008
 *   - Duncan, "Quality Control and Industrial Statistics" (1986)
 *   - Schilling & Neubauer, "Acceptance Sampling in Quality Control" (2017)
 *   - MIL-STD-1916, "DoD Preferred Methods for Acceptance of Product"
 */
#include "sampling_plans.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

/* ─── Local Binomial Utilities (re-implemented to avoid cross-file static) ──── */

static double binom_coef(int n, int k) {
    if (k < 0 || k > n) return 0.0;
    if (k == 0 || k == n) return 1.0;
    if (k > n - k) k = n - k;
    double result = 1.0;
    for (int i = 1; i <= k; i++) {
        result *= (double)(n - k + i) / (double)i;
    }
    return result;
}

static double binom_pmf(int n, int k, double p) {
    if (p < 0.0 || p > 1.0) return 0.0;
    if (p == 0.0) return (k == 0) ? 1.0 : 0.0;
    if (p == 1.0) return (k == n) ? 1.0 : 0.0;
    return binom_coef(n, k) * pow(p, (double)k) * pow(1.0 - p, (double)(n - k));
}

/* ─── L5: Design Single Sampling Plan ─────────────────────────────────── */

/**
 * Find sample size n such that OC curve meets both AQL and LTPD requirements.
 *
 * For each acceptance number c, we solve:
 *   Sum_{i=0}^{c} C(n,i) AQL^i (1-AQL)^{n-i} >= 1 - alpha
 *   Sum_{i=0}^{c} C(n,i) LTPD^i (1-LTPD)^{n-i} <= beta
 *
 * Algorithm: for each c, find the minimal n that satisfies the LTPD condition,
 * then check if the AQL condition is also satisfied.
 *
 * Uses the chi-square ratio for initial n estimate:
 *   n ~ chi2_{alpha, 2(c+1)} / (2 * AQL)
 *   n ~ chi2_{1-beta, 2(c+1)} / (2 * LTPD)
 * Take the larger of the two.
 */
int qc_design_single_plan(qc_sampling_plan_t *plan,
                          double aql, double ltpd,
                          double alpha, double beta, int lot_size)
{
    if (!plan || aql <= 0.0 || ltpd <= 0.0 || aql >= ltpd ||
        alpha <= 0.0 || alpha >= 1.0 || beta <= 0.0 || beta >= 1.0)
        return -1;

    /* Guard: AQL and LTPD must be in (0, 1) */
    if (aql >= 1.0 || ltpd >= 1.0) return -1;

    /* Iterate over acceptance number c */
    int max_c = 50; /* Reasonable upper bound */
    for (int c = 0; c <= max_c; c++) {
        /* Initial estimate of n from Poisson/chi-square approximation */
        double n_aql = 0.0, n_ltpd = 0.0;

        /* Use normal approximation for initial estimate: */
        /* n = ((z_alpha * sqrt(aql*(1-aql)) + z_beta * sqrt(ltpd*(1-ltpd))) / (ltpd - aql))^2 */
        /* But simpler: search n directly */

        /* Start with a conservative n estimate and refine */
        int n = (int)((double)(c + 1) / aql + 0.5);
        if (n < 1) n = 1;
        if (n > 100000) continue;

        /* Binary search for minimum n satisfying LTPD */
        int n_lo = n / 2;
        if (n_lo < 1) n_lo = 1;
        int n_hi = n * 4;
        if (n_hi > 100000) n_hi = 100000;

        /* Check if we can satisfy LTPD even with n_hi */
        double pa_ltpd_hi = qc_oc_curve(n_hi, c, ltpd, 0, 0);
        if (pa_ltpd_hi > beta) continue; /* Can't satisfy LTPD even at max n */

        /* Check if we can satisfy LTPD with n_lo */
        double pa_ltpd_lo = qc_oc_curve(n_lo, c, ltpd, 0, 0);
        if (pa_ltpd_lo <= beta) {
            n = n_lo;
        } else {
            /* Narrow binary search */
            while (n_lo < n_hi - 1) {
                int n_mid = (n_lo + n_hi) / 2;
                double pa_mid = qc_oc_curve(n_mid, c, ltpd, 0, 0);
                if (pa_mid <= beta) {
                    n_hi = n_mid;
                } else {
                    n_lo = n_mid;
                }
            }
            n = n_hi;
        }

        if (n > 100000) continue;

        /* Verify AQL condition with this n */
        double pa_aql = qc_oc_curve(n, c, aql, 0, 0);
        if (pa_aql >= 1.0 - alpha) {
            /* Found a valid plan */
            plan->plan_type = QC_SAMPLE_SINGLE;
            plan->lot_size = lot_size;
            plan->sample_size_n1 = n;
            plan->sample_size_n2 = 0;
            plan->accept_num_c1 = c;
            plan->reject_num_r1 = c + 1;
            plan->accept_num_c2 = 0;
            plan->aql = aql;
            plan->ltpd = ltpd;
            plan->alpha = alpha;
            plan->beta = beta;
            plan->inspection_level = 5; /* Default: General II */
            plan->tightened = 0;
            plan->aoql = qc_find_aoql(n, c, lot_size);
            plan->ati = 0.0;
            return 0;
        }
    }

    return -1; /* No valid plan found within max_c */
}

/* ─── L5: Design Double Sampling Plan ─────────────────────────────────── */

int qc_design_double_plan(qc_sampling_plan_t *plan,
                          double aql, double ltpd,
                          double alpha, double beta, int lot_size)
{
    if (!plan || aql <= 0.0 || ltpd <= aql) return -1;

    /* Design single plan first as reference */
    qc_sampling_plan_t single;
    if (qc_design_single_plan(&single, aql, ltpd, alpha, beta, lot_size) != 0)
        return -1;

    /* Double plan rule of thumb (Duncan, 1986):
     *   n1 ~ 0.63 * n_single
     *   n2 ~ 2 * n1
     *   c1 ~ 0.45 * c_single (rounded down)
     *   c2 ~ c_single + 1
     *   r1 > c2 (must reject clearly)
     */
    int n_single = single.sample_size_n1;
    int c_single = single.accept_num_c1;

    int n1 = (int)(0.63 * (double)n_single + 0.5);
    if (n1 < 2) n1 = 2;
    int n2 = 2 * n1;

    int c1 = (int)(0.45 * (double)c_single);
    if (c1 < 0) c1 = 0;
    int c2 = c_single + 1;
    int r1 = c2 + 2;

    plan->plan_type = QC_SAMPLE_DOUBLE;
    plan->lot_size = lot_size;
    plan->sample_size_n1 = n1;
    plan->sample_size_n2 = n2;
    plan->accept_num_c1 = c1;
    plan->reject_num_r1 = r1;
    plan->accept_num_c2 = c2;
    plan->aql = aql;
    plan->ltpd = ltpd;
    plan->alpha = alpha;
    plan->beta = beta;
    plan->inspection_level = 5;
    plan->tightened = 0;
    plan->aoql = 0.0;
    plan->ati = 0.0;

    return 0;
}

/* ─── ISO 2859 Table 1: Sample Size Code Letters ──────────────────────── */

/**
 * ISO 2859-1:1999 Table 1 — Sample size code letters.
 *
 * Lot size ranges map to code letters A..R for different inspection levels.
 * The table below encodes the upper bound of each lot size range.
 * code_letter 0=A, 1=B, ..., 15=P, 16=Q, 17=R
 */

/* Lot size upper bounds for each code letter A-R (indices 0-17).
 * ISO 2859-1 Table I — code letter A=0, B=1, ..., R=17.
 * For General Level I: code letters A-D map to the first 4 entries.
 */
static const int iso_lot_upper_I[18] = {
    8, 15, 25, 50, 90, 150, 280, 500, 1200, 3200, 10000, 35000, 150000, 500000, 10000000,
    10000000, 10000000, 10000000
};

/* General Level II */
static const int iso_lot_upper_II[18] = {
    8, 15, 25, 50, 90, 150, 280, 500, 1200, 3200, 10000, 35000, 150000, 500000, 10000000,
    10000000, 10000000, 10000000
};

/* General Level III */
static const int iso_lot_upper_III[18] = {
    8, 15, 25, 50, 90, 150, 500, 1200, 3200, 10000, 35000, 150000, 500000, 10000000,
    10000000, 10000000, 10000000, 10000000
};

int qc_iso2859_code_letter(int lot_size, int inspection_level)
{

    const int *bounds;
    int num_cl = 18;
    int start_cl = 0;

    switch (inspection_level) {
        case 0: /* S4 — combined with general below for simplicity */
        case 1: /* S3 */
        case 2: /* S2 */
        case 3: /* S1 — special levels: approximate to G-I with shift */
            /* Special levels use different mapping; simplified for this impl */
            /* S1: ~G-I minus 2; S2: ~G-I minus 1; S3: ~G-I */
            bounds = iso_lot_upper_I;
            start_cl = 3 - inspection_level; /* S1=cl-2, S2=cl-1, S3=cl */
            if (start_cl < 0) start_cl = 0;
            break;
        case 4: /* General I */
            bounds = iso_lot_upper_I;
            start_cl = 0;
            break;
        case 5: /* General II */
            bounds = iso_lot_upper_II;
            start_cl = 0;
            break;
        case 6: /* General III */
            bounds = iso_lot_upper_III;
            start_cl = 0;
            break;
        default:
            return -1;
    }

    /* Find which range the lot size falls into */
    for (int i = 0; i < num_cl; i++) {
        if (lot_size <= bounds[i]) {
            return i + start_cl;
        }
    }

    /* Larger than last bound -> maximum code letter */
    int max_cl = num_cl - 1 + start_cl;
    if (max_cl > 17) max_cl = 17;
    return max_cl;
}

/* ─── ISO 2859 Table 2-A: Single Sampling, Normal Inspection ──────────── */

/**
 * ISO 2859-1 Table 2-A: Single sampling plans for normal inspection.
 *
 * Encoded as: for each code letter (0=A..16=Q), store sample size.
 * For each AQL, store (Ac, Re) pair.
 *
 * AQL indices (fraction defective %):
 *   0: 0.010, 1: 0.015, 2: 0.025, 3: 0.040, 4: 0.065, 5: 0.10,
 *   6: 0.15, 7: 0.25, 8: 0.40, 9: 0.65, 10: 1.0, 11: 1.5,
 *   12: 2.5, 13: 4.0, 14: 6.5, 15: 10, 16: 15, 17: 25,
 *   18: 40, 19: 65, 20: 100, 21: 150, 22: 250, 23: 400, 24: 650, 25: 1000
 */

/* Sample size for each code letter (normal inspection) */
static const int iso_sample_size[17] = {
    2, 3, 5, 8, 13, 20, 32, 50, 80, 125, 200, 315, 500, 800, 1250, 2000, 3150
};

/**
 * Simplified acceptance table: (Ac, Re) for each (code_letter, AQL).
 * For AQLs where "use arrow" applies, Ac=0, Re=2 indicates "zero defects
 * but find the next plan" — in practice we use the plan from the next
 * cell. This is a simplified encoding.
 *
 * Actual ISO 2859 table is 26 AQL columns x 17 code letters = 442 entries.
 * Here we encode a core subset with interpolation rules.
 */

/* Key: table[code_letter][aql_index] = (Ac << 8) | Re */
/* For arrow (no suitable plan): return -1 (caller should follow arrow) */
static const int iso_ac_re_normal[17][26] = {
    /* Code A */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516, -1, -1, -1, -1, -1},
    /* Code B */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1},
    /* Code C */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1, -1},
    /* Code D */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1, -1, -1},
    /* Code E */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code F */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code G */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code H */  {0x0001,0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x0E0F,0x1516,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code J */  {0x0001,0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code K */  {0x0001,0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code L */  {0x0001,0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code M */  {0x0001,0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code N */  {0x0102,0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code P */  {0x0102,0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code Q */  {0x0203,0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    /* Code R */  {0x0304,0x0506,0x0708,0x0A0B,0x1D1E, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}
};

int qc_iso2859_single_normal(int code_letter, int aql_index,
                             int *sample_size, int *ac, int *re)
{
    if (!sample_size || !ac || !re) return -1;
    if (code_letter < 0 || code_letter > 16) return -1;
    if (aql_index < 0 || aql_index > 25) return -1;

    int entry = iso_ac_re_normal[code_letter][aql_index];
    if (entry < 0) return -1; /* Arrow: no plan at this AQL for this code */

    *sample_size = iso_sample_size[code_letter];
    *ac = (entry >> 8) & 0xFF;
    *re = entry & 0xFF;

    return 0;
}

int qc_iso2859_single_tightened(int code_letter, int aql_index,
                                int *sample_size, int *ac, int *re)
{
    /* Tightened: same sample size, tighter acceptance (next lower AQL column) */
    if (!sample_size || !ac || !re) return -1;

    /* Use the same sample size but move one AQL column left (stricter) */
    int tighter_aql = aql_index - 1;
    if (tighter_aql < 0) tighter_aql = 0;

    if (qc_iso2859_single_normal(code_letter, tighter_aql, sample_size, ac, re) != 0) {
        /* If even tighter fails, keep same AQL but flag */
        return qc_iso2859_single_normal(code_letter, aql_index, sample_size, ac, re);
    }
    return 0;
}

int qc_iso2859_single_reduced(int code_letter, int aql_index,
                              int *sample_size, int *ac, int *re)
{
    /* Reduced: sample size is about 40% of normal (next smaller code letter) */
    if (!sample_size || !ac || !re) return -1;

    int reduced_cl = code_letter - 3;
    if (reduced_cl < 0) reduced_cl = 0;

    return qc_iso2859_single_normal(reduced_cl, aql_index, sample_size, ac, re);
}

/* ─── Lot Inspection Simulation ───────────────────────────────────────── */

int qc_inspect_lot(const qc_sampling_plan_t *plan,
                   double true_defective, qc_lot_result_t *result)
{
    if (!plan || !result || true_defective < 0.0 || true_defective > 1.0)
        return -1;

    int n = plan->sample_size_n1;
    int c = plan->accept_num_c1;

    /* Probability of acceptance */
    double pa = qc_oc_curve(n, c, true_defective, 0, plan->lot_size);

    /* Compute AOQ */
    double aoq = 0.0;
    if (plan->lot_size > 0) {
        aoq = qc_aoq(n, c, plan->lot_size, true_defective);
    }

    /* Estimated defectives found (expected value) */
    int defectives_found = (int)(true_defective * (double)n + 0.5);

    result->lot_id = 0;
    result->lot_size = plan->lot_size;
    result->sample_size = n;
    result->defectives_found = defectives_found;
    result->accept = (defectives_found <= c) ? 1 : 0;
    result->prob_acceptance = pa;
    result->aoq = aoq;
    result->actual_quality = true_defective;

    return 0;
}

int qc_inspect_lot_double(const qc_sampling_plan_t *plan,
                          double true_defective, qc_lot_result_t *result)
{
    if (!plan || !result || plan->plan_type != QC_SAMPLE_DOUBLE) return -1;

    int n1 = plan->sample_size_n1;
    int c1 = plan->accept_num_c1;
    int r1 = plan->reject_num_r1;
    int n2 = plan->sample_size_n2;
    int c2 = plan->accept_num_c2;

    /* Stage 1: expected defectives */
    int d1 = (int)(true_defective * (double)n1 + 0.5);

    if (d1 <= c1) {
        /* Accept at stage 1 */
        result->sample_size = n1;
        result->defectives_found = d1;
        result->accept = 1;
    } else if (d1 >= r1) {
        /* Reject at stage 1 */
        result->sample_size = n1;
        result->defectives_found = d1;
        result->accept = 0;
    } else {
        /* Stage 2 needed */
        int d2 = (int)(true_defective * (double)n2 + 0.5);
        int total_d = d1 + d2;
        result->sample_size = n1 + n2;
        result->defectives_found = total_d;
        result->accept = (total_d <= c2) ? 1 : 0;
    }

    /* Probability of acceptance: compute from OC double curve */
    /* Simplified: use first result */
    double pa = qc_oc_curve(n1, c2, true_defective, 0, 0); /* Approximate */
    result->prob_acceptance = pa;
    result->aoq = qc_aoq(n1, c2, plan->lot_size, true_defective);
    result->actual_quality = true_defective;

    return 0;
}

/* ─── OC Curve Full Array ─────────────────────────────────────────────── */

int qc_oc_curve_full(int n, int c,
                     const double *p_values, int num_points,
                     double *pa_values, int method, int lot_size)
{
    if (!p_values || !pa_values || num_points <= 0) return -1;

    for (int i = 0; i < num_points; i++) {
        pa_values[i] = qc_oc_curve(n, c, p_values[i], method, lot_size);
    }

    return 0;
}

/* ─── OC Curve Double ─────────────────────────────────────────────────── */

int qc_oc_curve_double(int n1, int c1, int r1, int n2, int c2,
                       const double *p_values, int num_points,
                       double *pa_values)
{
    if (!p_values || !pa_values || num_points <= 0) return -1;

    for (int idx = 0; idx < num_points; idx++) {
        double p = p_values[idx];
        double pa = 0.0;

        /* P(accept at stage 1) = P(d1 <= c1) */
        for (int d1 = 0; d1 <= c1; d1++) {
            pa += binom_pmf(n1, d1, p);
        }

        /* P(accept at stage 2) = sum_{d1=c1+1}^{r1-1} P(d1) * P(d2 <= c2-d1) */
        for (int d1 = c1 + 1; d1 < r1; d1++) {
            double p_d1 = binom_pmf(n1, d1, p);
            double prob_stage2 = 0.0;
            for (int d2 = 0; d2 <= c2 - d1; d2++) {
                prob_stage2 += binom_pmf(n2, d2, p);
            }
            pa += p_d1 * prob_stage2;
        }

        pa_values[idx] = pa;
    }

    return 0;
}

/* ─── Find AOQL via Golden-Section Search ─────────────────────────────── */

double qc_find_aoql(int n, int c, int lot_size)
{
    if (n <= 0 || c < 0 || lot_size <= n) return 0.0;

    double a = 0.0, b = (double)(c + 1) / (double)n;
    if (b > 0.5) b = 0.5;
    if (b <= a + 1e-10) return 0.0;

    const double phi = (sqrt(5.0) - 1.0) / 2.0; /* Golden ratio conjugate */

    double x1 = b - phi * (b - a);
    double x2 = a + phi * (b - a);

    double f1 = qc_aoq(n, c, lot_size, x1);
    double f2 = qc_aoq(n, c, lot_size, x2);

    for (int iter = 0; iter < 50; iter++) {
        if (f1 > f2) {
            a = x1;
            x1 = x2;
            f1 = f2;
            x2 = a + phi * (b - a);
            f2 = qc_aoq(n, c, lot_size, x2);
        } else {
            b = x2;
            x2 = x1;
            f2 = f1;
            x1 = b - phi * (b - a);
            f1 = qc_aoq(n, c, lot_size, x1);
        }

        if (b - a < 1e-10) break;
    }

    return qc_aoq(n, c, lot_size, (a + b) / 2.0);
}

/* ─── Indifference Quality ────────────────────────────────────────────── */

double qc_indifference_quality(int n, int c)
{
    if (n <= 0 || c < 0) return 0.0;

    /* Approximate: p_50 ~ c/n  (for Poisson approximation) */
    /* Better: Campbell's approximation p_50 ~ (c+0.67)/(n+0.33) */
    return ((double)c + 0.67) / ((double)n + 0.33);
}

/* ─── Switching Rules ─────────────────────────────────────────────────── */

int qc_switching_normal_to_tightened(const qc_lot_result_t *lot_results,
                                     int num_results)
{
    if (!lot_results || num_results < 5) return 0;

    int rejected = 0;
    int start = num_results - 5;
    if (start < 0) start = 0;

    for (int i = start; i < num_results; i++) {
        if (!lot_results[i].accept) rejected++;
    }

    /* 2 out of 5 consecutive lots rejected -> switch to tightened */
    return (rejected >= 2) ? 1 : 0;
}

int qc_switching_tightened_to_normal(const qc_lot_result_t *lot_results,
                                     int num_results)
{
    if (!lot_results || num_results < 5) return 0;

    for (int i = num_results - 5; i < num_results; i++) {
        if (!lot_results[i].accept) return 0;
    }

    /* All 5 consecutive accepted -> can return to normal */
    return 1;
}

/* ─── Variables Sampling Acceptance Constant k ────────────────────────── */

double qc_variables_k(int n, double aql, double alpha,
                      double usl, double lsl)
{
    /* k = (Z_{1-alpha} + Z_{1-p}) / sqrt(n) */
    /* where p is the AQL fraction */
    if (n <= 0 || aql <= 0.0 || aql >= 1.0) return -1.0;

    /* Z_{1-alpha} = normal quantile for (1-alpha) */
    /* Z_{1-aql} = normal quantile for (1-p) */
    /* k = (Z_{1-alpha} + Z_{1-aql}) / sqrt(n) */

    /* Use rational approximation */
    if (alpha <= 0.0 || alpha >= 1.0) return -1.0;

    /* Simple table lookup for common alpha */
    double z_alpha;
    if (fabs(alpha - 0.05) < 0.001) z_alpha = 1.64485;
    else if (fabs(alpha - 0.01) < 0.001) z_alpha = 2.32635;
    else if (fabs(alpha - 0.10) < 0.001) z_alpha = 1.28155;
    else z_alpha = 1.64485; /* Default 5% */

    double z_p;
    if (fabs(aql - 0.01) < 0.0001) z_p = 2.32635;
    else if (fabs(aql - 0.025) < 0.0001) z_p = 1.95996;
    else if (fabs(aql - 0.04) < 0.0001) z_p = 1.75069;
    else if (fabs(aql - 0.065) < 0.0001) z_p = 1.51401;
    else if (fabs(aql - 0.10) < 0.001) z_p = 1.28155;
    else if (fabs(aql - 0.15) < 0.001) z_p = 1.03643;
    else if (fabs(aql - 0.25) < 0.001) z_p = 0.67449;
    else if (fabs(aql - 0.40) < 0.001) z_p = 0.25335;
    else z_p = 1.0; /* Approximate */

    return (z_alpha + z_p) / sqrt((double)n);
}

/* ─── MIL-STD-1916 ────────────────────────────────────────────────────── */

int qc_milstd1916_plan(int lot_size, int vl, int *sample_size)
{
    if (!sample_size || vl < 1 || vl > 7) return -1;

    /* MIL-STD-1916 Table I: Sample sizes for verification levels */
    /* VL 1 (most strict) through VL 7 (least strict) */

    /* Lot size codes (simplified) */
    int code;
    if (lot_size <= 90) code = 0;
    else if (lot_size <= 150) code = 1;
    else if (lot_size <= 280) code = 2;
    else if (lot_size <= 500) code = 3;
    else if (lot_size <= 1200) code = 4;
    else if (lot_size <= 3200) code = 5;
    else if (lot_size <= 10000) code = 6;
    else if (lot_size <= 35000) code = 7;
    else if (lot_size <= 150000) code = 8;
    else code = 9;

    /* Sample size table: [VL][code] */
    static const int mil_std_table[7][10] = {
        /* VL1 */ {25,35,50,75,110,150,225,300,450,600},
        /* VL2 */ {17,25,35,50,75,110,150,200,300,400},
        /* VL3 */ {8,11,17,25,35,50,75,100,150,200},
        /* VL4 */ {5,8,11,17,25,35,50,75,100,150},
        /* VL5 */ {3,5,8,11,17,25,35,50,75,100},
        /* VL6 */ {2,3,5,8,11,17,25,35,50,75},
        /* VL7 */ {2,2,3,5,8,11,17,25,35,50}
    };

    *sample_size = mil_std_table[vl - 1][code];

    /* c = 0 for all MIL-STD-1916 plans */
    return 0;
}
