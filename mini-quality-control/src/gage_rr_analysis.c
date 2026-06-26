/**
 * gage_rr_analysis.c - Gage R&R / Measurement System Analysis Implementation
 *
 * Implements L5 (Algorithms/Methods), L7 (Applications - MSA for automotive/aerospace)
 *
 * References:
 *   - AIAG, "Measurement Systems Analysis" (MSA 4th ed., 2010)
 *   - Wheeler & Lyday, "Evaluating the Measurement Process" (1989)
 *   - Montgomery & Runger, "Gauge Capability and Designed Experiments" (1993)
 *   - ISO 5725-2:2019, "Accuracy (trueness and precision) of measurement methods"
 *   - Automotive Industry Action Group (AIAG) guidelines for PPAP
 */
#include "gage_rr.h"
#include "process_capability.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* normcdf(), normsinv() are defined in quality_core.c */
/* chi2_quantile_approx() is defined in process_capability.c */

/* ─── Study Initialization and Data Management ────────────────────────── */

int qc_grr_study_init(qc_grr_study_t *study,
                      qc_grr_type_t study_type,
                      int num_parts, int num_operators, int num_trials)
{
    if (!study || num_parts <= 0 || num_operators <= 0 || num_trials <= 0)
        return -1;

    int total = num_parts * num_operators * num_trials;

    study->study_type = study_type;
    study->num_parts = num_parts;
    study->num_operators = num_operators;
    study->num_trials = num_trials;
    study->total_trials = total;
    study->tolerance = 0.0;
    study->process_sigma = 0.0;

    study->trials = (qc_grr_trial_t *)malloc((size_t)total * sizeof(qc_grr_trial_t));
    if (!study->trials) return -1;

    study->operator_stats = (qc_grr_operator_stat_t *)malloc(
        (size_t)num_operators * sizeof(qc_grr_operator_stat_t));
    if (!study->operator_stats) {
        free(study->trials);
        return -1;
    }

    study->part_stats = (qc_grr_part_stat_t *)malloc(
        (size_t)num_parts * sizeof(qc_grr_part_stat_t));
    if (!study->part_stats) {
        free(study->trials);
        free(study->operator_stats);
        return -1;
    }

    /* Initialize trials to zero */
    memset(study->trials, 0, (size_t)total * sizeof(qc_grr_trial_t));
    memset(study->operator_stats, 0, (size_t)num_operators * sizeof(qc_grr_operator_stat_t));
    memset(study->part_stats, 0, (size_t)num_parts * sizeof(qc_grr_part_stat_t));

    memset(&study->result, 0, sizeof(qc_grr_result_t));
    study->result_computed = 0;

    return 0;
}

void qc_grr_study_free(qc_grr_study_t *study)
{
    if (!study) return;
    free(study->trials);
    free(study->operator_stats);
    free(study->part_stats);
    study->trials = NULL;
    study->operator_stats = NULL;
    study->part_stats = NULL;
}

int qc_grr_add_trial(qc_grr_study_t *study,
                     int part_id, int operator_id, int trial,
                     double measurement, double reference)
{
    if (!study || !study->trials) return -1;
    if (part_id < 0 || part_id >= study->num_parts) return -1;
    if (operator_id < 0 || operator_id >= study->num_operators) return -1;
    if (trial < 0 || trial >= study->num_trials) return -1;

    int idx = (part_id * study->num_operators + operator_id) * study->num_trials + trial;
    if (idx >= study->total_trials) return -1;

    study->trials[idx].part_id = part_id;
    study->trials[idx].operator_id = operator_id;
    study->trials[idx].trial = trial;
    study->trials[idx].measurement = measurement;
    study->trials[idx].reference = reference;

    return 0;
}

/* ─── Helper: Compute operator averages ───────────────────────────────── */

static void compute_operator_stats(qc_grr_study_t *study)
{
    int np = study->num_parts;
    int no = study->num_operators;
    int nr = study->num_trials;

    for (int o = 0; o < no; o++) {
        double sum = 0.0;
        double sum_range = 0.0;
        int count = 0;
        int range_count = 0;

        for (int p = 0; p < np; p++) {
            double part_sum = 0.0;
            double part_max = -1e100, part_min = 1e100;

            for (int r = 0; r < nr; r++) {
                int idx = (p * no + o) * nr + r;
                double v = study->trials[idx].measurement;
                part_sum += v;
                if (v > part_max) part_max = v;
                if (v < part_min) part_min = v;
            }

            sum += part_sum;
            count += nr;
            if (nr > 1) {
                sum_range += (part_max - part_min);
                range_count++;
            }
        }

        study->operator_stats[o].operator_id = o;
        study->operator_stats[o].mean = sum / (double)count;
        study->operator_stats[o].range = (range_count > 0) ? sum_range / (double)range_count : 0.0;
        study->operator_stats[o].num_measurements = count;
    }
}

/* ─── Helper: Compute part averages ───────────────────────────────────── */

static void compute_part_stats(qc_grr_study_t *study)
{
    int np = study->num_parts;
    int no = study->num_operators;
    int nr = study->num_trials;

    for (int p = 0; p < np; p++) {
        double sum = 0.0;
        int count = 0;

        for (int o = 0; o < no; o++) {
            for (int r = 0; r < nr; r++) {
                int idx = (p * no + o) * nr + r;
                sum += study->trials[idx].measurement;
                count++;
            }
        }

        study->part_stats[p].part_id = p;
        study->part_stats[p].mean = sum / (double)count;
    }
}

/* ─── L5.1: Range Method ──────────────────────────────────────────────── */

int qc_grr_range_method(const qc_grr_study_t *study, qc_grr_result_t *result)
{
    if (!study || !result || !study->trials) return -1;

    int no = study->num_operators;
    int np = study->num_parts;
    int nr = study->num_trials;

    compute_operator_stats((qc_grr_study_t *)study);

    /* Compute average range across operators */
    double sum_r = 0.0;
    for (int o = 0; o < no; o++) {
        sum_r += study->operator_stats[o].range;
    }
    double rbar = sum_r / (double)no;

    /* d2* for ranges between nr measurements */
    double d2_star = QC_D2[nr]; /* nr repeated measurements */

    /* GRR = R-bar / d2* */
    double grr_sigma = rbar / d2_star;

    /* Compute part variation */
    compute_part_stats((qc_grr_study_t *)study);
    double part_min = 1e100, part_max = -1e100;
    for (int p = 0; p < np; p++) {
        double pm = study->part_stats[p].mean;
        if (pm < part_min) part_min = pm;
        if (pm > part_max) part_max = pm;
    }
    double part_range = part_max - part_min;
    double d2_parts = QC_D2[(np > 25) ? 25 : np];
    if (d2_parts <= 0.0) d2_parts = 2.0;
    double pv_sigma = part_range / d2_parts;

    /* Fill results */
    double tolerance = study->tolerance;
    result->ev = grr_sigma * 6.0; /* 6 * sigma_ev */
    result->av = 0.0; /* Range method doesn't separate AV */
    result->pv = pv_sigma * 6.0;
    result->iv = 0.0;
    result->total_variance = result->ev * result->ev + result->pv * result->pv;

    if (tolerance > 0.0) {
        result->grr_pct_tolerance = (result->ev / tolerance) * 100.0;
    } else {
        result->grr_pct_tolerance = 0.0;
    }

    double total_var_parts = result->total_variance;
    if (total_var_parts > 0.0) {
        result->grr_pct_total = (result->ev * result->ev / total_var_parts) * 100.0;
        result->ev_pct = (result->ev * result->ev / total_var_parts) * 100.0;
        result->av_pct = 0.0;
        result->pv_pct = (result->pv * result->pv / total_var_parts) * 100.0;
    } else {
        result->grr_pct_total = 100.0;
        result->ev_pct = 100.0;
        result->av_pct = 0.0;
        result->pv_pct = 0.0;
    }

    result->ndc = qc_grr_ndc(result);
    result->is_acceptable = (result->grr_pct_tolerance > 0.0 &&
                             result->grr_pct_tolerance <= 10.0) ? 1 : 0;

    return 0;
}

/* ─── L5.2: X-bar & R Method ──────────────────────────────────────────── */

int qc_grr_xbar_r_method(const qc_grr_study_t *study, qc_grr_result_t *result)
{
    if (!study || !result || !study->trials) return -1;

    int no = study->num_operators;
    int np = study->num_parts;
    int nr = study->num_trials;

    compute_operator_stats((qc_grr_study_t *)study);
    compute_part_stats((qc_grr_study_t *)study);

    /* EV = R-bar / d2 * K1 */
    double sum_r = 0.0;
    for (int o = 0; o < no; o++) sum_r += study->operator_stats[o].range;
    double rbar = sum_r / (double)no;
    double d2_ev = QC_D2[nr]; /* n = number of trials */
    if (d2_ev <= 0.0) d2_ev = 1.0;

    /* K1 = 5.15/d2 (for 99% CI) or 6.0/d2 (for 99.73% */
    double ev = rbar / d2_ev * 6.0; /* Using 6-sigma convention */

    /* AV = sqrt((X_diff / d2_operators)^2 - EV^2/(nr*np)) */
    double op_mean_min = 1e100, op_mean_max = -1e100;
    for (int o = 0; o < no; o++) {
        double om = study->operator_stats[o].mean;
        if (om < op_mean_min) op_mean_min = om;
        if (om > op_mean_max) op_mean_max = om;
    }
    double xbar_diff = op_mean_max - op_mean_min;
    double d2_op = QC_D2[(no > 25) ? 25 : no];
    if (d2_op <= 0.0) d2_op = 1.0;

    double av_sq = (xbar_diff / d2_op) * (xbar_diff / d2_op) * 36.0 -
                   ev * ev / ((double)nr * (double)np);
    if (av_sq < 0.0) av_sq = 0.0;
    double av = sqrt(av_sq);

    /* PV = R_parts / d2 * 6 */
    double part_mean_min = 1e100, part_mean_max = -1e100;
    for (int p = 0; p < np; p++) {
        double pm = study->part_stats[p].mean;
        if (pm < part_mean_min) part_mean_min = pm;
        if (pm > part_mean_max) part_mean_max = pm;
    }
    double r_parts = part_mean_max - part_mean_min;
    double d2_pv = QC_D2[(np > 25) ? 25 : np];
    if (d2_pv <= 0.0) d2_pv = 2.0;
    double pv = r_parts / d2_pv * 6.0;

    /* Fill results */
    double tolerance = study->tolerance;
    result->ev = ev;
    result->av = av;
    result->pv = pv;
    result->iv = 0.0;

    double grr_sq = ev * ev + av * av;
    double total_var = grr_sq + pv * pv;
    result->total_variance = total_var;

    if (tolerance > 0.0) {
        result->grr_pct_tolerance = (sqrt(grr_sq) / tolerance) * 100.0;
    } else {
        result->grr_pct_tolerance = 0.0;
    }

    if (total_var > 0.0) {
        result->grr_pct_total = (grr_sq / total_var) * 100.0;
        result->ev_pct = (ev * ev / total_var) * 100.0;
        result->av_pct = (av * av / total_var) * 100.0;
        result->pv_pct = (pv * pv / total_var) * 100.0;
    } else {
        result->grr_pct_total = 100.0;
        result->ev_pct = 100.0;
        result->av_pct = 0.0;
        result->pv_pct = 0.0;
    }

    result->ndc = qc_grr_ndc(result);
    result->is_acceptable = (result->grr_pct_tolerance > 0.0 &&
                             result->grr_pct_tolerance <= 10.0) ? 1 : 0;

    return 0;
}

/* ─── L5.3: ANOVA Method ──────────────────────────────────────────────── */

/**
 * Two-way ANOVA with interaction for Gage R&R.
 *
 * Model: Y_ijk = mu + P_i + O_j + (PO)_ij + e_ijk
 *
 * Sums of squares:
 *   SS_P   = no*nr * sum(p_i_bar - y_bar)^2
 *   SS_O   = np*nr * sum(o_j_bar - y_bar)^2
 *   SS_PO  = nr   * sum(y_ij_bar - p_i_bar - o_j_bar + y_bar)^2
 *   SS_E   = sum(y_ijk - y_ij_bar)^2
 *   SS_T   = SS_P + SS_O + SS_PO + SS_E
 *
 * Mean squares: MS = SS / df
 * 
 * Variance components (EMS method):
 *   sigma_ev^2 = MS_E
 *   sigma_iv^2 = max(0, (MS_PO - MS_E) / nr)
 *   sigma_av^2 = max(0, (MS_O - MS_PO) / (np * nr))
 *   sigma_pv^2 = max(0, (MS_P - MS_PO) / (no * nr))
 */
int qc_grr_anova_method(const qc_grr_study_t *study, qc_grr_result_t *result)
{
    if (!study || !result || !study->trials) return -1;

    int np = study->num_parts;
    int no = study->num_operators;
    int nr = study->num_trials;
    int total = study->total_trials;

    /* Compute grand mean */
    double grand_sum = 0.0;
    for (int t = 0; t < total; t++) grand_sum += study->trials[t].measurement;
    double grand_mean = grand_sum / (double)total;

    /* Compute part means: p_bar[i] */
    double *p_bar = (double *)calloc((size_t)np, sizeof(double));
    /* Compute operator means: o_bar[j] */
    double *o_bar = (double *)calloc((size_t)no, sizeof(double));
    /* Compute part-operator means: po_bar[i][j] */
    double **po_bar = (double **)malloc((size_t)np * sizeof(double *));
    if (!p_bar || !o_bar || !po_bar) {
        free(p_bar); free(o_bar);
        if (po_bar) free(po_bar);
        return -1;
    }
    for (int i = 0; i < np; i++) {
        po_bar[i] = (double *)calloc((size_t)no, sizeof(double));
        if (!po_bar[i]) {
            for (int k = 0; k < i; k++) free(po_bar[k]);
            free(po_bar); free(p_bar); free(o_bar);
            return -1;
        }
    }

    for (int p = 0; p < np; p++) {
        for (int o = 0; o < no; o++) {
            for (int r = 0; r < nr; r++) {
                int idx = (p * no + o) * nr + r;
                double v = study->trials[idx].measurement;
                p_bar[p] += v;
                o_bar[o] += v;
                po_bar[p][o] += v;
            }
        }
    }

    for (int p = 0; p < np; p++) p_bar[p] /= (double)(no * nr);
    for (int o = 0; o < no; o++) o_bar[o] /= (double)(np * nr);
    for (int p = 0; p < np; p++)
        for (int o = 0; o < no; o++)
            po_bar[p][o] /= (double)nr;

    /* Sum of Squares: Parts */
    double ss_p = 0.0;
    for (int p = 0; p < np; p++) {
        double diff = p_bar[p] - grand_mean;
        ss_p += diff * diff;
    }
    ss_p *= (double)(no * nr);
    int df_p = np - 1;

    /* Sum of Squares: Operators */
    double ss_o = 0.0;
    for (int o = 0; o < no; o++) {
        double diff = o_bar[o] - grand_mean;
        ss_o += diff * diff;
    }
    ss_o *= (double)(np * nr);
    int df_o = no - 1;

    /* Sum of Squares: Part-Operator Interaction */
    double ss_po = 0.0;
    for (int p = 0; p < np; p++) {
        for (int o = 0; o < no; o++) {
            double diff = po_bar[p][o] - p_bar[p] - o_bar[o] + grand_mean;
            ss_po += diff * diff;
        }
    }
    ss_po *= (double)nr;
    int df_po = (np - 1) * (no - 1);

    /* Sum of Squares: Error (Within / Repeatability) */
    double ss_e = 0.0;
    for (int p = 0; p < np; p++) {
        for (int o = 0; o < no; o++) {
            for (int r = 0; r < nr; r++) {
                int idx = (p * no + o) * nr + r;
                double diff = study->trials[idx].measurement - po_bar[p][o];
                ss_e += diff * diff;
            }
        }
    }
    int df_e = np * no * (nr - 1);

    /* Mean squares */
    double ms_p  = (df_p  > 0) ? ss_p  / (double)df_p  : 0.0;
    double ms_o  = (df_o  > 0) ? ss_o  / (double)df_o  : 0.0;
    double ms_po = (df_po > 0) ? ss_po / (double)df_po : 0.0;
    double ms_e  = (df_e  > 0) ? ss_e  / (double)df_e  : 0.0;

    /* Variance components */
    double sigma_ev = ms_e;
    if (sigma_ev < 0.0) sigma_ev = 0.0;

    double sigma_iv = (ms_po - ms_e) / (double)nr;
    if (sigma_iv < 0.0) sigma_iv = 0.0;

    double sigma_av = (ms_o - ms_po) / (double)(np * nr);
    if (sigma_av < 0.0) sigma_av = 0.0;

    double sigma_pv = (ms_p - ms_po) / (double)(no * nr);
    if (sigma_pv < 0.0) sigma_pv = 0.0;

    /* Convert to 6-sigma spread components */
    double k = 6.0;
    double ev = k * sqrt(sigma_ev);
    double iv = k * sqrt(sigma_iv);
    double av = k * sqrt(sigma_av);
    double pv = k * sqrt(sigma_pv);

    double tolerance = study->tolerance;
    double grr_var = sigma_ev + sigma_iv + sigma_av;
    double total_var = grr_var + sigma_pv;

    result->ev = ev;
    result->av = av;
    result->iv = iv;
    result->pv = pv;
    result->total_variance = total_var;

    if (tolerance > 0.0) {
        result->grr_pct_tolerance = (k * sqrt(grr_var) / tolerance) * 100.0;
    } else {
        result->grr_pct_tolerance = 0.0;
    }

    if (total_var > 0.0) {
        result->grr_pct_total = (grr_var / total_var) * 100.0;
        result->ev_pct = (sigma_ev / total_var) * 100.0;
        result->av_pct = (sigma_av / total_var) * 100.0;
        result->pv_pct = (sigma_pv / total_var) * 100.0;
    } else {
        result->grr_pct_total = 100.0;
        result->ev_pct = 100.0;
        result->av_pct = 0.0;
        result->pv_pct = 0.0;
    }

    result->ndc = qc_grr_ndc(result);
    result->is_acceptable = (result->grr_pct_tolerance > 0.0 &&
                             result->grr_pct_tolerance <= 10.0) ? 1 : 0;

    /* Cleanup */
    for (int i = 0; i < np; i++) free(po_bar[i]);
    free(po_bar);
    free(p_bar);
    free(o_bar);

    return 0;
}

/* ─── L2: Bias Analysis ───────────────────────────────────────────────── */

int qc_grr_bias_analysis(const qc_grr_study_t *study,
                         double *bias, double *bias_pct_tol, double *p_value)
{
    if (!study || !bias || !bias_pct_tol || !p_value || !study->trials)
        return -1;

    int total = study->total_trials;
    int ref_count = 0;
    double sum_diff = 0.0, sum_sq_diff = 0.0;

    for (int t = 0; t < total; t++) {
        if (!isnan(study->trials[t].reference)) {
            double diff = study->trials[t].measurement - study->trials[t].reference;
            sum_diff += diff;
            sum_sq_diff += diff * diff;
            ref_count++;
        }
    }

    if (ref_count <= 1) {
        *bias = 0.0;
        *bias_pct_tol = 0.0;
        *p_value = 1.0;
        return -1;
    }

    *bias = sum_diff / (double)ref_count;

    double var = (sum_sq_diff - (sum_diff * sum_diff) / (double)ref_count) /
                 (double)(ref_count - 1);
    if (var <= 0.0) var = 1e-10;
    double se = sqrt(var / (double)ref_count);
    double t_stat = fabs(*bias) / se;

    /* Approximate t-distribution p-value using normal */
    *p_value = 2.0 * (1.0 - normcdf(t_stat));

    if (study->tolerance > 0.0) {
        *bias_pct_tol = (fabs(*bias) / study->tolerance) * 100.0;
    } else {
        *bias_pct_tol = 0.0;
    }

    return 0;
}

/* ─── L3: Linearity Analysis ──────────────────────────────────────────── */

int qc_grr_linearity_analysis(const qc_grr_study_t *study,
                              double *slope, double *intercept,
                              double *p_value, double *linearity)
{
    if (!study || !slope || !intercept || !p_value || !linearity)
        return -1;

    int np = study->num_parts;
    int no = study->num_operators;
    int nr = study->num_trials;

    /* Collect part-level biases */
    int n_valid = 0;
    double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_x2 = 0.0;

    for (int p = 0; p < np; p++) {
        double ref = study->part_stats[p].reference;
        if (isnan(ref)) continue;

        double bias_p = study->part_stats[p].mean - ref;
        sum_x += ref;
        sum_y += bias_p;
        sum_xy += ref * bias_p;
        sum_x2 += ref * ref;
        n_valid++;
    }

    if (n_valid < 3) {
        *slope = 0.0;
        *intercept = 0.0;
        *p_value = 1.0;
        *linearity = 0.0;
        return -1;
    }

    /* Simple linear regression */
    double denom = (double)n_valid * sum_x2 - sum_x * sum_x;
    if (fabs(denom) < 1e-10) {
        *slope = 0.0;
        *intercept = sum_y / (double)n_valid;
    } else {
        *slope = ((double)n_valid * sum_xy - sum_x * sum_y) / denom;
        *intercept = (sum_y - *slope * sum_x) / (double)n_valid;
    }

    /* SE of slope */
    double ss_residual = 0.0;
    for (int p = 0; p < np; p++) {
        double ref = study->part_stats[p].reference;
        if (isnan(ref)) continue;
        double pred = *intercept + *slope * ref;
        double residual = (study->part_stats[p].mean - ref) - pred;
        ss_residual += residual * residual;
    }
    double se_slope = sqrt(ss_residual / ((double)n_valid - 2.0) / (sum_x2 - sum_x*sum_x/(double)n_valid));
    double t_slope = fabs(*slope) / (se_slope + 1e-30);
    *p_value = 2.0 * (1.0 - normcdf(t_slope));

    /* Linearity = absolute slope * process variation */
    double range_ref = 0.0;
    double min_ref = 1e100, max_ref = -1e100;
    for (int p = 0; p < np; p++) {
        double ref = study->part_stats[p].reference;
        if (!isnan(ref)) {
            if (ref < min_ref) min_ref = ref;
            if (ref > max_ref) max_ref = ref;
        }
    }
    range_ref = max_ref - min_ref;
    *linearity = fabs(*slope) * range_ref;

    return 0;
}

/* ─── L3: Stability Check ─────────────────────────────────────────────── */

int qc_grr_stability_check(const double *measurements, int num_points,
                           double *trend, int *is_stable)
{
    if (!measurements || !trend || !is_stable || num_points < 5) return -1;

    /* Simple linear regression on time index */
    double sum_x = 0.0, sum_y = 0.0, sum_xy = 0.0, sum_x2 = 0.0;
    for (int i = 0; i < num_points; i++) {
        double x = (double)i;
        double y = measurements[i];
        sum_x += x;
        sum_y += y;
        sum_xy += x * y;
        sum_x2 += x * x;
    }

    double n = (double)num_points;
    double denom = n * sum_x2 - sum_x * sum_x;
    *trend = (denom != 0.0) ? (n * sum_xy - sum_x * sum_y) / denom : 0.0;

    /* Residual standard error */
    double y_mean = sum_y / n;
    double ss_total = 0.0, ss_resid = 0.0;
    for (int i = 0; i < num_points; i++) {
        double pred = y_mean + *trend * ((double)i - sum_x / n);
        double resid = measurements[i] - pred;
        ss_resid += resid * resid;
        ss_total += (measurements[i] - y_mean) * (measurements[i] - y_mean);
    }

    /* Test if trend is significant (t-test on slope) */
    double se_trend = sqrt(ss_resid / (n - 2.0)) / sqrt(sum_x2 - sum_x*sum_x/n);
    double t_stat = fabs(*trend) / (se_trend + 1e-30);

    *is_stable = (t_stat < 2.0) ? 1 : 0; /* |t| < 2 indicates no significant trend */

    return 0;
}

/* ─── NDC and Discrimination Ratio ────────────────────────────────────── */

double qc_grr_ndc(const qc_grr_result_t *result)
{
    if (!result) return 0.0;

    /* NDC = sqrt(2) * sigma_PV / sigma_GRR */
    double grr_var = result->ev * result->ev +
                     result->av * result->av +
                     result->iv * result->iv;
    double pv_var = result->pv * result->pv;

    if (grr_var <= 0.0) return 1e6; /* Perfect measurement system */

    return sqrt(2.0 * pv_var / grr_var);
}

double qc_grr_discrimination_ratio(const qc_grr_result_t *result)
{
    if (!result) return 1.0;

    double grr_var = result->ev * result->ev +
                     result->av * result->av +
                     result->iv * result->iv;
    double pv_var = result->pv * result->pv;

    if (grr_var <= 0.0) return 1e6;

    return (pv_var + grr_var) / grr_var;
}

/* ─── Acceptance Decision ─────────────────────────────────────────────── */

int qc_grr_acceptance(const qc_grr_result_t *result,
                      int *acceptance, const char **recommendation)
{
    if (!result || !acceptance || !recommendation) return -1;

    double pct = result->grr_pct_tolerance;
    if (pct <= 0.0) pct = result->grr_pct_total;

    if (pct <= 10.0) {
        *acceptance = 0;
        *recommendation = "ACCEPTABLE: Measurement system is adequate.";
    } else if (pct <= 30.0) {
        *acceptance = 1;
        *recommendation = "MARGINAL: May be acceptable depending on application importance and cost.";
    } else {
        *acceptance = 2;
        *recommendation = "UNACCEPTABLE: Measurement system must be improved.";
    }

    return 0;
}

/* ─── Confidence Intervals (Satterthwaite) ────────────────────────────── */

int qc_grr_confidence_intervals(const qc_grr_study_t *study,
                                const qc_grr_result_t *result,
                                double confidence,
                                double *ev_lower, double *ev_upper,
                                double *av_lower, double *av_upper,
                                double *grr_lower, double *grr_upper)
{
    if (!study || !result || !ev_lower || !ev_upper ||
        !av_lower || !av_upper || !grr_lower || !grr_upper)
        return -1;

    /* Satterthwaite effective df for ANOVA components */
    int np = study->num_parts;
    int no = study->num_operators;
    int nr = study->num_trials;

    int df_ev = np * no * (nr - 1);      /* Error df */
    int df_av = no - 1;                   /* Operator df */
    int df_pv = np - 1;                   /* Part df */

    double alpha = 1.0 - confidence;
    double alpha_2 = alpha / 2.0;

    /* Chi-square bounds using Wilson-Hilferty approximation */
    /* chi2_quantile_approx() from process_capability.c */

    /* EV bounds */
    if (df_ev > 0) {
        double chi2_l = chi2_quantile_approx(alpha_2, df_ev);
        double chi2_u = chi2_quantile_approx(1.0 - alpha_2, df_ev);
        *ev_lower = result->ev * sqrt((double)df_ev / chi2_u);
        *ev_upper = result->ev * sqrt((double)df_ev / chi2_l);
    } else {
        *ev_lower = *ev_upper = result->ev;
    }

    /* AV bounds */
    if (df_av > 0) {
        double chi2_l = chi2_quantile_approx(alpha_2, df_av);
        double chi2_u = chi2_quantile_approx(1.0 - alpha_2, df_av);
        *av_lower = result->av * sqrt((double)df_av / chi2_u);
        *av_upper = result->av * sqrt((double)df_av / chi2_l);
    } else {
        *av_lower = *av_upper = result->av;
    }

    /* GRR bounds (combined, approximate df via Satterthwaite) */
    double ev_sq = result->ev * result->ev;
    double av_sq = result->av * result->av;
    double iv_sq = result->iv * result->iv;
    double grr_sq = ev_sq + av_sq + iv_sq;

    if (grr_sq > 0.0 && df_ev > 0) {
        /* Satterthwaite df for GRR */
        double num_df = grr_sq * grr_sq;
        double den_df = (ev_sq * ev_sq) / (double)df_ev;
        if (df_av > 0) den_df += (av_sq * av_sq) / (double)df_av;
        if (den_df <= 0.0) den_df = 1.0;
        double df_grr = num_df / den_df;
        int df_grr_int = (int)(df_grr + 0.5);
        if (df_grr_int < 1) df_grr_int = 1;

        double chi2_l = chi2_quantile_approx(alpha_2, df_grr_int);
        double chi2_u = chi2_quantile_approx(1.0 - alpha_2, df_grr_int);
        *grr_lower = sqrt(grr_sq) * sqrt((double)df_grr_int / chi2_u);
        *grr_upper = sqrt(grr_sq) * sqrt((double)df_grr_int / chi2_l);
    } else {
        *grr_lower = *grr_upper = sqrt(grr_sq);
    }

    return 0;
}

/* ─── Attribute Gage R&R: Cohen's Kappa ───────────────────────────────── */

int qc_grr_attribute_kappa(const int ***assessments,
                           int num_operators, int num_parts, int num_trials,
                           double *kappa_within, double *kappa_between)
{
    if (!assessments || !kappa_within || !kappa_between) return -1;
    if (num_operators < 2 || num_parts < 2 || num_trials < 2) return -1;

    /* Within-operator kappa: agreement across repeated trials */
    double sum_kappa_within = 0.0;
    int n_within = 0;

    for (int o = 0; o < num_operators; o++) {
        for (int p = 0; p < num_parts; p++) {
            /* Count agreements among trials */
            int count_pass = 0, count_fail = 0;
            for (int t = 0; t < num_trials; t++) {
                if (assessments[o][p][t] == 1) count_pass++;
                else count_fail++;
            }

            /* P_observed = (pass^2 + fail^2) / (num_trials^2) for all pairs */
            double p_obs = (double)(count_pass * count_pass + count_fail * count_fail) /
                           (double)(num_trials * num_trials);

            /* P_chance = ((pass/N)^2 + (fail/N)^2) */
            double p_chance = 0.5; /* 50/50 chance by convention for two categories */

            if (fabs(1.0 - p_chance) > 1e-10) {
                double kappa = (p_obs - p_chance) / (1.0 - p_chance);
                sum_kappa_within += kappa;
                n_within++;
            }
        }
    }

    *kappa_within = (n_within > 0) ? sum_kappa_within / (double)n_within : 0.0;

    /* Between-operator kappa: agreement between operators */
    double sum_kappa_between = 0.0;
    int n_between = 0;

    for (int o1 = 0; o1 < num_operators; o1++) {
        for (int o2 = o1 + 1; o2 < num_operators; o2++) {
            int agree = 0, total_parts = 0;
            for (int p = 0; p < num_parts; p++) {
                int vote1 = 0; /* Majority vote for operator o1 */
                for (int t = 0; t < num_trials; t++) vote1 += assessments[o1][p][t];
                int result1 = (vote1 > num_trials / 2) ? 1 : 0;

                int vote2 = 0;
                for (int t = 0; t < num_trials; t++) vote2 += assessments[o2][p][t];
                int result2 = (vote2 > num_trials / 2) ? 1 : 0;

                if (result1 == result2) agree++;
                total_parts++;
            }

            double p_obs = (total_parts > 0) ? (double)agree / (double)total_parts : 0.0;
            double p_chance = 0.5;

            if (fabs(1.0 - p_chance) > 1e-10) {
                double kappa = (p_obs - p_chance) / (1.0 - p_chance);
                sum_kappa_between += kappa;
                n_between++;
            }
        }
    }

    *kappa_between = (n_between > 0) ? sum_kappa_between / (double)n_between : 0.0;

    return 0;
}
