/**
 * life_data_analysis.c — Life Data Analysis with Censoring
 *
 * Implements L3 (Mathematical Structures: survival functions),
 * L5 (Algorithms: Kaplan-Meier, Nelson-Aalen, life tables, log-rank test,
 * exponential/Weibull MLE with censoring, Cox PH model),
 * L7 (Applications: field reliability data analysis, warranty prediction).
 *
 * Proper handling of censored data is what separates professional
 * reliability engineering from naive "average the failure times."
 *
 * References:
 *   - Kaplan & Meier (1958), JASA 53, pp. 457-481
 *   - Nelson, W. (1972), "Theory and applications of hazard plotting
 *     for censored failure data." Technometrics
 *   - Cox, D.R. (1972), "Regression models and life-tables." JRSS B
 *   - Klein & Moeschberger (2003), "Survival Analysis" (2nd ed.)
 *   - Lawless, J.F. (2003), "Statistical Models and Methods for
 *     Lifetime Data" (2nd ed.)
 */

#include "life_data.h"
#include "weibull.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ─── L5: Kaplan-Meier Estimator ─────────────────────────────────────── */

/*
 * Kaplan-Meier (Product-Limit) estimator:
 *
 *   Ŝ(t) = Π_{t_i ≤ t} (1 - d_i/n_i)
 *
 * The KM estimator is the non-parametric maximum likelihood estimator
 * of the survival function under arbitrary right-censoring. It is
 * consistent and asymptotically normal.
 *
 * Algorithm:
 *   1. Sort unique failure times
 *   2. At each failure time t_i:
 *      - n_i = number at risk just before t_i
 *      - d_i = number of failures at t_i
 *      - Update Ŝ(t_i) = Ŝ(t_{i-1})·(1 - d_i/n_i)
 *   3. Censored observations between t_i and t_{i+1} affect n_i
 *      but not Ŝ (no jump at censor times).
 *
 * Greenwood's formula for variance:
 *   Var(Ŝ(t)) = Ŝ(t)²·Σ_{t_i≤t} d_i/(n_i·(n_i-d_i))
 *
 * Log-log confidence intervals:
 *   Lower: Ŝ(t)^(exp(z·σ̂/log(Ŝ(t))))
 *   Upper: Ŝ(t)^(exp(-z·σ̂/log(Ŝ(t))))
 *
 * where σ̂² = Var(Ŝ(t))/Ŝ(t)² = Σ d_i/(n_i·(n_i-d_i)).
 *
 * The log-log transformation ensures CI is always in [0,1] and has
 * better coverage than the linear (naive) CI in the tails.
 *
 * Reference: Kaplan & Meier (1958), Greenwood (1926).
 */
int kaplan_meier_estimate(const life_data_t *data, double confidence,
                           kaplan_meier_t *km)
{
    if (data == NULL || data->n_total == 0 || km == NULL) return -1;
    if (confidence <= 0.0 || confidence >= 1.0) return -1;

    memset(km, 0, sizeof(*km));

    /* Extract failure times (sorted) */
    size_t n = data->n_total;
    double *times = (double *)malloc(n * sizeof(double));
    int *is_event = (int *)malloc(n * sizeof(int));
    if (times == NULL || is_event == NULL) {
        free(times); free(is_event);
        return -1;
    }

    for (size_t i = 0; i < n; i++) {
        times[i] = data->observations[i].time;
        is_event[i] = (data->observations[i].is_censored == 0) ? 1 : 0;
    }

    /* Sort by time */
    /* Bubble sort on both arrays (simple, n is manageable) */
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            if (times[j] < times[i]) {
                double tmp_t = times[i]; times[i] = times[j]; times[j] = tmp_t;
                int tmp_e = is_event[i]; is_event[i] = is_event[j]; is_event[j] = tmp_e;
            }
        }
    }

    /* Count distinct failure times */
    size_t n_distinct = 0;
    for (size_t i = 0; i < n; i++) {
        if (is_event[i]) {
            if (n_distinct == 0 || fabs(times[i] - times[i - (i>0?1:0)]) > 1e-12) {
                n_distinct++;
            }
        }
    }

    if (n_distinct == 0) {
        free(times); free(is_event);
        return -1;  /* No events */
    }

    /* Allocate KM arrays */
    km->time_points = (double *)malloc(n_distinct * sizeof(double));
    km->survival_probs = (double *)malloc(n_distinct * sizeof(double));
    km->cumulative_hazard = (double *)malloc(n_distinct * sizeof(double));
    km->se_survival = (double *)malloc(n_distinct * sizeof(double));
    km->ci_lower = (double *)malloc(n_distinct * sizeof(double));
    km->ci_upper = (double *)malloc(n_distinct * sizeof(double));
    km->at_risk = (size_t *)malloc(n_distinct * sizeof(size_t));
    km->n_events = (size_t *)malloc(n_distinct * sizeof(size_t));
    km->n_points = n_distinct;
    km->confidence = confidence;

    if (!km->time_points || !km->survival_probs || !km->se_survival) {
        km_free(km);
        free(times); free(is_event);
        return -1;
    }

    /* Compute KM estimate */
    size_t at_risk = n;
    double S_hat = 1.0;
    double greenwood_sum = 0.0;
    size_t distinct_idx = 0;
    size_t i = 0;

    while (i < n) {
        double current_t = times[i];
        size_t d = 0;  /* Events at this time */
        size_t c = 0;  /* Censorings at this time */

        while (i < n && fabs(times[i] - current_t) < 1e-12) {
            if (is_event[i]) d++;
            else c++;
            i++;
        }

        if (d > 0) {
            km->time_points[distinct_idx] = current_t;
            km->at_risk[distinct_idx] = at_risk;
            km->n_events[distinct_idx] = d;

            S_hat *= (1.0 - (double)d / (double)at_risk);
            km->survival_probs[distinct_idx] = S_hat;

            /* Cumulative hazard: Nelson-Aalen style */
            double increment = (double)d / (double)at_risk;
            km->cumulative_hazard[distinct_idx] =
                (distinct_idx > 0 ? km->cumulative_hazard[distinct_idx - 1] : 0.0)
                + increment;

            /* Greenwood variance */
            if (at_risk > d) {
                greenwood_sum += (double)d / (double)(at_risk * (at_risk - d));
            }
            double var_log_S = greenwood_sum;
            km->se_survival[distinct_idx] = S_hat * sqrt(var_log_S);

            /* Log-log CI */
            double z_alpha = 1.96;  /* Normal quantile for 95% CI (default) */
            if (fabs(confidence - 0.90) < 0.001) z_alpha = 1.645;
            else if (fabs(confidence - 0.95) < 0.001) z_alpha = 1.96;
            else if (fabs(confidence - 0.99) < 0.001) z_alpha = 2.576;

            double se_log_log = sqrt(var_log_S) / fabs(log(S_hat));
            if (S_hat > 0.0001 && S_hat < 0.9999 && se_log_log > 0.0) {
                double theta = exp(z_alpha * se_log_log);
                km->ci_lower[distinct_idx] = pow(S_hat, theta);
                km->ci_upper[distinct_idx] = pow(S_hat, 1.0 / theta);
            } else {
                km->ci_lower[distinct_idx] = S_hat - z_alpha * km->se_survival[distinct_idx];
                km->ci_upper[distinct_idx] = S_hat + z_alpha * km->se_survival[distinct_idx];
                if (km->ci_lower[distinct_idx] < 0.0) km->ci_lower[distinct_idx] = 0.0;
                if (km->ci_upper[distinct_idx] > 1.0) km->ci_upper[distinct_idx] = 1.0;
            }

            distinct_idx++;
        }

        /* Decrease at_risk by events and censorings at this time */
        at_risk -= (d + c);
    }

    km->n_points = distinct_idx;
    free(times);
    free(is_event);
    return 0;
}

/* ─── L5: Nelson-Aalen Estimator ─────────────────────────────────────── */

/*
 * Nelson-Aalen cumulative hazard estimator:
 *
 *   H̃(t) = Σ_{t_i ≤ t} d_i/n_i
 *
 * The NA estimator provides a direct estimate of the cumulative hazard
 * H(t) = -ln(S(t)). It is more natural than KM for hazard-based
 * analysis (e.g., checking Weibull fit via ln(H̃(t)) vs ln(t) plot).
 *
 * For the Weibull distribution, H(t) = (t/η)^β, so:
 *   ln(H̃(t)) = β·ln(t) - β·ln(η)
 *
 * A plot of ln(H̃(t)) vs ln(t) that is approximately linear suggests
 * a Weibull distribution is appropriate.
 *
 * Aalen's variance estimator (Aalen 1978):
 *   Var(H̃(t)) = Σ_{t_i ≤ t} d_i/n_i²
 *
 * Reference: Nelson (1972), Aalen (1978).
 */
int nelson_aalen_estimate(const life_data_t *data, nelson_aalen_t *na)
{
    if (data == NULL || data->n_total == 0 || na == NULL) return -1;

    memset(na, 0, sizeof(*na));

    size_t n = data->n_total;
    double *etimes = (double *)malloc(n * sizeof(double));
    int *is_ev = (int *)malloc(n * sizeof(int));
    if (etimes == NULL || is_ev == NULL) {
        free(etimes); free(is_ev); return -1;
    }

    for (size_t i = 0; i < n; i++) {
        etimes[i] = data->observations[i].time;
        is_ev[i] = (data->observations[i].is_censored == 0) ? 1 : 0;
    }

    /* Sort */
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            if (etimes[j] < etimes[i]) {
                double tmp = etimes[i]; etimes[i] = etimes[j]; etimes[j] = tmp;
                int tmpe = is_ev[i]; is_ev[i] = is_ev[j]; is_ev[j] = tmpe;
            }
        }
    }

    /* Count events */
    size_t n_events = 0;
    for (size_t i = 0; i < n; i++) if (is_ev[i]) n_events++;
    if (n_events == 0) { free(etimes); free(is_ev); return -1; }

    na->time_points = (double *)malloc(n_events * sizeof(double));
    na->cumulative_hazard = (double *)malloc(n_events * sizeof(double));
    na->se_hazard = (double *)malloc(n_events * sizeof(double));
    na->n_points = n_events;

    if (!na->time_points || !na->cumulative_hazard || !na->se_hazard) {
        na_free(na); free(etimes); free(is_ev); return -1;
    }

    size_t at_risk = n;
    double H = 0.0;
    double var_H = 0.0;
    size_t event_idx = 0;
    size_t i = 0;

    while (i < n && event_idx < n_events) {
        double current_t = etimes[i];
        size_t d = 0, c = 0;

        while (i < n && fabs(etimes[i] - current_t) < 1e-12) {
            if (is_ev[i]) d++; else c++;
            i++;
        }

        if (d > 0) {
            na->time_points[event_idx] = current_t;
            H += (double)d / (double)at_risk;
            na->cumulative_hazard[event_idx] = H;
            var_H += (double)d / (double)(at_risk * at_risk);
            na->se_hazard[event_idx] = sqrt(var_H);
            event_idx++;
        }

        at_risk -= (d + c);
    }

    na->n_points = event_idx;
    free(etimes); free(is_ev);
    return 0;
}

/* ─── L5: Life Table ─────────────────────────────────────────────────── */

/*
 * Life table (actuarial) estimate for grouped failure data.
 *
 * Divides time into intervals and estimates the conditional
 * probability of failure within each interval, accounting for
 * withdrawals (censored observations).
 *
 * Effective number exposed to risk (actuarial adjustment):
 *   n'_i = n_i - w_i/2
 *
 * where n_i enters and w_i withdraw during interval i.
 * This assumes withdrawals occur uniformly throughout the interval.
 *
 * Conditional probability of failure in interval i:
 *   q̂_i = d_i / n'_i
 *
 * Conditional probability of survival: p̂_i = 1 - q̂_i
 *
 * Cumulative survival: Ŝ_i = Π_{j=1}^i p̂_j
 *
 * Reference: Cutler, S.J. & Ederer, F. (1958),
 *            "Maximum utilization of the life table method in
 *            analyzing survival." J. Chron. Dis.
 */
int life_table_estimate(const life_data_t *data, size_t n_intervals,
                         double t_max, life_table_t *table)
{
    if (data == NULL || n_intervals == 0 || t_max <= 0.0 || table == NULL)
        return -1;

    memset(table, 0, sizeof(*table));

    size_t n = data->n_total;

    /* Allocate arrays */
    table->n_intervals = n_intervals;
    table->interval_start = (double *)calloc(n_intervals, sizeof(double));
    table->interval_end = (double *)calloc(n_intervals, sizeof(double));
    table->n_entering = (size_t *)calloc(n_intervals, sizeof(size_t));
    table->n_withdrawn = (size_t *)calloc(n_intervals, sizeof(size_t));
    table->n_exposed = (size_t *)calloc(n_intervals, sizeof(size_t));
    table->n_deaths = (size_t *)calloc(n_intervals, sizeof(size_t));
    table->cond_prob_death = (double *)calloc(n_intervals, sizeof(double));
    table->cond_prob_survival = (double *)calloc(n_intervals, sizeof(double));
    table->cumulative_survival = (double *)calloc(n_intervals, sizeof(double));
    table->hazard_rate = (double *)calloc(n_intervals, sizeof(double));
    table->se_cum_survival = (double *)calloc(n_intervals, sizeof(double));

    if (!table->interval_start) { lt_free(table); return -1; }

    /* Define intervals */
    double dt = t_max / (double)n_intervals;
    for (size_t i = 0; i < n_intervals; i++) {
        table->interval_start[i] = i * dt;
        table->interval_end[i] = (i + 1) * dt;
    }

    /* Count entering, dying, withdrawing in each interval */
    for (size_t i = 0; i < n; i++) {
        double t = data->observations[i].time;
        int is_failure = (data->observations[i].is_censored == 0);

        size_t intv = (size_t)(t / dt);
        if (intv >= n_intervals) intv = n_intervals - 1;

        if (is_failure) {
            table->n_deaths[intv]++;
        } else {
            table->n_withdrawn[intv]++;
        }
    }

    /* Compute entering population */
    table->n_entering[0] = n;
    for (size_t i = 1; i < n_intervals; i++) {
        table->n_entering[i] = table->n_entering[i-1] -
                                table->n_deaths[i-1] - table->n_withdrawn[i-1];
    }

    /* Compute conditional probabilities and cumulative survival */
    double S = 1.0;
    double greenwood_sum = 0.0;

    for (size_t i = 0; i < n_intervals; i++) {
        /* Effective number exposed */
        table->n_exposed[i] = table->n_entering[i] - table->n_withdrawn[i] / 2;
        if (table->n_exposed[i] == 0) continue;

        table->cond_prob_death[i] = (double)table->n_deaths[i] /
                                     (double)table->n_exposed[i];
        table->cond_prob_survival[i] = 1.0 - table->cond_prob_death[i];

        S *= table->cond_prob_survival[i];
        table->cumulative_survival[i] = S;

        /* Hazard rate per unit time within interval */
        table->hazard_rate[i] = (double)table->n_deaths[i] /
            (dt * ((double)table->n_exposed[i] -
             (double)table->n_deaths[i] / 2.0));

        /* Greenwood SE */
        if (table->n_exposed[i] > table->n_deaths[i]) {
            greenwood_sum += (double)table->n_deaths[i] /
                ((double)table->n_exposed[i] *
                 ((double)table->n_exposed[i] - (double)table->n_deaths[i]));
        }
        table->se_cum_survival[i] = S * sqrt(greenwood_sum);
    }

    return 0;
}

/* ─── L5: Log-Rank Test ──────────────────────────────────────────────── */

/*
 * Log-rank test for comparing two survival curves (H0: S1 = S2).
 *
 * The test is based on the hypergeometric distribution at each
 * distinct failure time. Under H0, the expected number of failures
 * in group 1 at time t_i, given the margins, is:
 *
 *   E_1i = n_1i · d_i / n_i
 *
 * where n_1i = number at risk in group 1,
 *       n_i = total at risk,
 *       d_i = total failures.
 *
 * Test statistic:
 *   χ² = (Σ (O_1i - E_1i))² / Σ V_i
 *
 * where V_i = n_1i·n_2i·d_i·(n_i-d_i) / (n_i²·(n_i-1))
 *
 * Under H0, χ² ∼ χ²(1).
 *
 * The log-rank test is most powerful when hazard ratios are proportional
 * (Cox PH assumption). For crossing hazards, use the Wilcoxon test instead.
 *
 * Reference: Mantel, N. (1966), "Evaluation of survival data and two
 *            new rank order statistics arising in its consideration."
 *            Cancer Chemotherapy Reports.
 */
int log_rank_test(const life_data_t *data1, const life_data_t *data2,
                   double *chi_sq, double *p_value)
{
    if (data1 == NULL || data2 == NULL || chi_sq == NULL || p_value == NULL)
        return -1;
    if (data1->n_total == 0 || data2->n_total == 0) return -1;

    /* Combine and sort event times */
    size_t n1 = data1->n_total;
    size_t n2 = data2->n_total;
    size_t n_total = n1 + n2;

    double *all_times = (double *)malloc(n_total * sizeof(double));
    int *group = (int *)malloc(n_total * sizeof(int));
    int *is_event_all = (int *)malloc(n_total * sizeof(int));
    if (!all_times || !group || !is_event_all) {
        free(all_times); free(group); free(is_event_all);
        return -1;
    }

    for (size_t i = 0; i < n1; i++) {
        all_times[i] = data1->observations[i].time;
        group[i] = 1;
        is_event_all[i] = (data1->observations[i].is_censored == 0) ? 1 : 0;
    }
    for (size_t i = 0; i < n2; i++) {
        all_times[n1 + i] = data2->observations[i].time;
        group[n1 + i] = 2;
        is_event_all[n1 + i] = (data2->observations[i].is_censored == 0) ? 1 : 0;
    }

    /* Sort by time */
    for (size_t i = 0; i < n_total; i++) {
        for (size_t j = i + 1; j < n_total; j++) {
            if (all_times[j] < all_times[i]) {
                double tmp = all_times[i]; all_times[i] = all_times[j]; all_times[j] = tmp;
                int tmpg = group[i]; group[i] = group[j]; group[j] = tmpg;
                int tmpe = is_event_all[i]; is_event_all[i] = is_event_all[j];
                is_event_all[j] = tmpe;
            }
        }
    }

    /* Compute at-risk counts and log-rank statistic */
    size_t n1_risk = n1, n2_risk = n2;
    double O_minus_E = 0.0;
    double V_total = 0.0;
    size_t idx = 0;

    while (idx < n_total) {
        double current_t = all_times[idx];
        size_t d1 = 0, d2 = 0, c1 = 0, c2 = 0;

        while (idx < n_total && fabs(all_times[idx] - current_t) < 1e-12) {
            if (group[idx] == 1) {
                if (is_event_all[idx]) d1++; else c1++;
            } else {
                if (is_event_all[idx]) d2++; else c2++;
            }
            idx++;
        }

        size_t d = d1 + d2;
        size_t n_risk = n1_risk + n2_risk;

        if (d > 0 && n_risk > 0) {
            double E1 = (double)n1_risk * (double)d / (double)n_risk;
            O_minus_E += ((double)d1 - E1);

            if (n_risk > 1) {
                double V = (double)n1_risk * (double)n2_risk *
                           (double)d * (double)(n_risk - d) /
                           ((double)n_risk * (double)n_risk * (double)(n_risk - 1));
                V_total += V;
            }
        }

        n1_risk -= (d1 + c1);
        n2_risk -= (d2 + c2);
    }

    free(all_times); free(group); free(is_event_all);

    if (V_total <= 0.0) return -1;

    *chi_sq = (O_minus_E * O_minus_E) / V_total;

    /* P-value from χ²(1) using normal approximation */
    double z = sqrt(*chi_sq);
    /* Upper tail: P(Z > z) = 1 - Φ(z) */
    /* Use the same rational approximation as before */
    double abs_z = fabs(z);
    double t_val = 1.0 / (1.0 + 0.3275911 * abs_z);
    double a1 = 0.254829592, a2 = -0.284496736, a3 = 1.421413741;
    double a4 = -1.453152027, a5 = 1.061405429;
    double phi_z = 1.0 - ((((a5 * t_val + a4) * t_val + a3) * t_val +
                           a2) * t_val + a1) * t_val *
                          exp(-0.5 * abs_z * abs_z) / sqrt(2.0 * M_PI);
    *p_value = 2.0 * (1.0 - phi_z);  /* Two-sided */
    if (*p_value > 1.0) *p_value = 1.0;
    if (*p_value < 0.0) *p_value = 0.0;

    return 0;
}

/* ─── L5: Exponential MLE with Censoring ──────────────────────────────── */

/*
 * Exponential MLE with right-censored data:
 *
 *   λ̂ = n_failures / T_total
 *
 * where T_total = Σ t_i (failures) + Σ C_i (censored times).
 *
 * This is the "total time on test" (TTT) estimator, which is the
 * MLE for exponential with Type I or random right-censoring.
 *
 * Standard error via delta method:
 *   SE(λ̂) = √(n_failures) / T_total
 *
 * Reference: Epstein, B. & Sobel, M. (1953),
 *            "Life testing." JASA 48, pp. 486-502.
 */
int exponential_mle_censored(const life_data_t *data,
                              double *lambda, double *se_lambda)
{
    if (data == NULL || data->n_total == 0 ||
        lambda == NULL || se_lambda == NULL)
        return -1;

    size_t nf = 0;
    double t_total = 0.0;

    for (size_t i = 0; i < data->n_total; i++) {
        t_total += data->observations[i].time;
        if (!data->observations[i].is_censored) nf++;
    }

    if (nf == 0 || t_total <= 0.0) return -1;

    *lambda = (double)nf / t_total;
    *se_lambda = sqrt((double)nf) / t_total;

    return 0;
}

/*
 * Weibull MLE with censored data (wrapper using life_data_t).
 * Delegates to the weibull_mle_censored algorithm in weibull_analysis.c.
 */
int life_weibull_mle_censored(const life_data_t *data, double *beta, double *eta)
{
    if (data == NULL || data->n_total < 2 || beta == NULL || eta == NULL)
        return -1;

    double *times = (double *)malloc(data->n_total * sizeof(double));
    int *censored = (int *)malloc(data->n_total * sizeof(int));
    if (times == NULL || censored == NULL) {
        free(times); free(censored); return -1;
    }

    for (size_t i = 0; i < data->n_total; i++) {
        times[i] = data->observations[i].time;
        censored[i] = data->observations[i].is_censored;
    }

    weibull_fit_t fit;
    int rc = weibull_mle_censored(times, censored, data->n_total, &fit);

    free(times); free(censored);

    if (rc != 0) return -1;

    *beta = fit.fit.beta;
    *eta  = fit.fit.eta;
    return 0;
}

/*
 * Parametric survival function evaluation.
 *
 * S(t | model) = exp(-Λ(t))
 *
 * For exponential: Λ(t) = λ·t
 * For Weibull:     Λ(t) = (t/η)^β
 */
double parametric_survival(int dist_type, const double *params, double t)
{
    if (params == NULL || t < 0.0) return NAN;

    if (dist_type == 0) {
        /* Exponential: params[0] = λ */
        double lambda = params[0];
        if (lambda <= 0.0) return NAN;
        return exp(-lambda * t);
    } else if (dist_type == 1) {
        /* Weibull: params[0]=β, params[1]=η */
        double beta = params[0];
        double eta  = params[1];
        if (beta <= 0.0 || eta <= 0.0) return NAN;
        return exp(-pow(t / eta, beta));
    }

    return NAN;
}

/*
 * Restricted Mean Survival Time (RMST) up to horizon τ.
 *
 * RMST(τ) = ∫₀^τ S(t) dt
 *
 * RMST is always finite (unlike MTTF which can be ∞ for Weibull
 * with β ≤ 1). It answers "what is the expected lifetime within
 * the first τ hours?"
 *
 * Uses Simpson's 1/3 rule for numerical integration.
 */
double restricted_mean_survival(int dist_type, const double *params,
                                 double tau, size_t n_steps)
{
    if (params == NULL || tau <= 0.0 || n_steps < 2) return NAN;

    /* Ensure n_steps is even for Simpson's rule */
    if (n_steps % 2 != 0) n_steps++;

    double h = tau / (double)n_steps;
    double sum = parametric_survival(dist_type, params, 0.0) +
                 parametric_survival(dist_type, params, tau);

    if (isnan(sum)) return NAN;

    for (size_t i = 1; i < n_steps; i++) {
        double t = i * h;
        double St = parametric_survival(dist_type, params, t);
        if (isnan(St)) return NAN;
        sum += (i % 2 == 0) ? 2.0 * St : 4.0 * St;
    }

    return (h / 3.0) * sum;
}

/* ─── L4: Cox Proportional Hazards Model ─────────────────────────────── */

/*
 * Cox PH model partial likelihood maximization.
 *
 * h(t|X) = h0(t) · exp(β'X)
 *
 * The partial likelihood (Cox 1972) eliminates the nuisance baseline
 * hazard h0(t), making the β coefficients estimable without specifying
 * the baseline distribution. This is the key innovation.
 *
 * Partial likelihood (Breslow approximation for ties):
 *   PL(β) = Π_{i: event} [exp(β'X_i) / Σ_{j∈R(t_i)} exp(β'X_j)]
 *
 * where R(t_i) is the risk set at failure time t_i.
 *
 * We use Newton-Raphson to maximize log(PL).
 *
 * Reference: Cox, D.R. (1972), "Regression models and life-tables."
 *            JRSS B, 34, pp. 187-202.
 */
int cox_ph_fit(const double *times, const int *status,
                const double *covariates, size_t n, size_t p,
                double *beta, double *log_likelihood)
{
    if (times == NULL || status == NULL || covariates == NULL ||
        n < 2 || p < 1 || beta == NULL) return -1;

    /* Count events */
    size_t n_events = 0;
    for (size_t i = 0; i < n; i++) if (status[i] == 1) n_events++;
    if (n_events < 2) return -1;

    /* Sort by time (move event indices) */
    size_t *order = (size_t *)malloc(n * sizeof(size_t));
    if (order == NULL) return -1;
    for (size_t i = 0; i < n; i++) order[i] = i;

    /* Simple sort by time */
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            if (times[order[j]] < times[order[i]]) {
                size_t tmp = order[i]; order[i] = order[j]; order[j] = tmp;
            }
        }
    }

    /* Initialize beta to zeros */
    for (size_t j = 0; j < p; j++) beta[j] = 0.0;

    /* Newton-Raphson */
    const int max_iter = 30;
    const double tol = 1e-6;

    double *score = (double *)calloc(p, sizeof(double));
    double *hessian = (double *)calloc(p * p, sizeof(double));
    double *grad_exp = (double *)calloc(p, sizeof(double));
    if (!score || !hessian || !grad_exp) {
        free(order); free(score); free(hessian); free(grad_exp);
        return -1;
    }

    for (int iter = 0; iter < max_iter; iter++) {
        memset(score, 0, p * sizeof(double));
        memset(hessian, 0, p * p * sizeof(double));

        double ll = 0.0;

        /* For each event time (in sorted order) */
        for (size_t i = 0; i < n; i++) {
            size_t idx = order[i];
            if (status[idx] != 1) continue;

            /* Compute risk set sum and gradient sums */
            double risk_sum = 0.0;
            memset(grad_exp, 0, p * sizeof(double));

            /* Risk set: all observations with time >= times[idx] */
            for (size_t j = 0; j < n; j++) {
                size_t ridx = order[j];
                if (times[ridx] < times[idx] - 1e-10) continue;

                double xb = 0.0;
                for (size_t k = 0; k < p; k++) {
                    xb += beta[k] * covariates[ridx * p + k];
                }
                double exp_xb = exp(xb);
                risk_sum += exp_xb;

                for (size_t k = 0; k < p; k++) {
                    grad_exp[k] += exp_xb * covariates[ridx * p + k];
                }
            }

            /* Update log-likelihood */
            double xb_i = 0.0;
            for (size_t k = 0; k < p; k++) {
                xb_i += beta[k] * covariates[idx * p + k];
            }
            ll += xb_i - log(risk_sum);

            /* Update score and Hessian */
            for (size_t k = 0; k < p; k++) {
                score[k] += covariates[idx * p + k] - grad_exp[k] / risk_sum;
            }

            for (size_t k = 0; k < p; k++) {
                for (size_t l = 0; l < p; l++) {
                    double exp_contrib = 0.0;
                    /* This is O(n) per (k,l) pair — acceptable for small p */
                    for (size_t j = 0; j < n; j++) {
                        size_t ridx = order[j];
                        if (times[ridx] < times[idx] - 1e-10) continue;
                        double xb_j = 0.0;
                        for (size_t m = 0; m < p; m++)
                            xb_j += beta[m] * covariates[ridx * p + m];
                        exp_contrib += exp(xb_j) *
                            covariates[ridx * p + k] * covariates[ridx * p + l];
                    }
                    hessian[k * p + l] -= (exp_contrib / risk_sum -
                        (grad_exp[k] * grad_exp[l]) / (risk_sum * risk_sum));
                }
            }
        }

        if (log_likelihood != NULL) *log_likelihood = ll;

        /* Check convergence */
        double max_score = 0.0;
        for (size_t k = 0; k < p; k++) {
            if (fabs(score[k]) > max_score) max_score = fabs(score[k]);
        }
        if (max_score < tol) break;

        /* Solve Hessian·Δβ = score (small p, simple Gaussian elimination) */
        /* Invert 1×1 or 2×2 directly */
        double delta[8] = {0};  /* Support up to p=8 */
        if (p == 1) {
            delta[0] = score[0] / hessian[0];
        } else if (p == 2) {
            double det = hessian[0] * hessian[3] - hessian[1] * hessian[2];
            if (fabs(det) < 1e-10) break;
            delta[0] = (score[0] * hessian[3] - score[1] * hessian[1]) / det;
            delta[1] = (hessian[0] * score[1] - score[0] * hessian[2]) / det;
        } else {
            /* For p > 2, use simple Jacobi iteration to solve H·x = s */
            for (int inner = 0; inner < 20; inner++) {
                double new_delta[8] = {0};
                for (size_t k = 0; k < p; k++) {
                    double sum_hd = 0.0;
                    for (size_t l = 0; l < p; l++) {
                        if (l != k) sum_hd += hessian[k * p + l] * delta[l];
                    }
                    new_delta[k] = (score[k] - sum_hd) / hessian[k * p + k];
                }
                double max_d = 0.0;
                for (size_t k = 0; k < p; k++) {
                    max_d = fmax(max_d, fabs(new_delta[k] - delta[k]));
                    delta[k] = new_delta[k];
                }
                if (max_d < 1e-8) break;
            }
        }

        /* Update beta with step halving */
        double step = 1.0;
        for (int halve = 0; halve < 5; halve++) {
            int ok = 1;
            for (size_t k = 0; k < p; k++) {
                if (fabs(beta[k] + step * delta[k]) > 10.0) { ok = 0; break; }
            }
            if (ok) break;
            step *= 0.5;
        }

        for (size_t k = 0; k < p; k++) {
            beta[k] += step * delta[k];
        }
    }

    free(order); free(score); free(hessian); free(grad_exp);
    return 0;
}

/* ─── Memory Management ──────────────────────────────────────────────── */

void km_free(kaplan_meier_t *km)
{
    if (km == NULL) return;
    free(km->time_points);
    free(km->survival_probs);
    free(km->cumulative_hazard);
    free(km->se_survival);
    free(km->ci_lower);
    free(km->ci_upper);
    free(km->at_risk);
    free(km->n_events);
    memset(km, 0, sizeof(*km));
}

void na_free(nelson_aalen_t *na)
{
    if (na == NULL) return;
    free(na->time_points);
    free(na->cumulative_hazard);
    free(na->se_hazard);
    memset(na, 0, sizeof(*na));
}

void lt_free(life_table_t *table)
{
    if (table == NULL) return;
    free(table->interval_start);
    free(table->interval_end);
    free(table->n_entering);
    free(table->n_withdrawn);
    free(table->n_exposed);
    free(table->n_deaths);
    free(table->cond_prob_death);
    free(table->cond_prob_survival);
    free(table->cumulative_survival);
    free(table->hazard_rate);
    free(table->se_cum_survival);
    memset(table, 0, sizeof(*table));
}

void life_data_free(life_data_t *data)
{
    if (data == NULL) return;
    free(data->observations);
    memset(data, 0, sizeof(*data));
}
