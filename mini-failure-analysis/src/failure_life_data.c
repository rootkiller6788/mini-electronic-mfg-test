/* failure_life_data.c - Life Data Analysis and Accelerated Testing */
#include "failure_analysis.h"
#include "failure_statistics.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

typedef struct {
    double   reliability_target;
    double   confidence_level;
    size_t   n_units;
    size_t   n_failures_allowed;
    double   test_duration;
    double   acceleration_factor;
    double   equivalent_life;
} fa_reliability_demo_t;

int fa_demonstration_test_design(double mttf_goal, double confidence,
                                  double test_time, double accel_factor,
                                  size_t *n_units, size_t *max_failures)
{
    if (!n_units || !max_failures) return -1;
    if (mttf_goal <= 0 || confidence <= 0 || confidence >= 1) return -2;

    double t_equiv = test_time * accel_factor;
    double chi2_alpha;

    if (confidence >= 0.90) chi2_alpha = 4.605;
    else if (confidence >= 0.80) chi2_alpha = 3.219;
    else chi2_alpha = 2.408;

    *max_failures = 0;
    double min_units = chi2_alpha * mttf_goal / (2.0 * t_equiv);
    *n_units = (size_t)ceil(min_units);
    if (*n_units < 3) *n_units = 3;

    return 0;
}

int fa_sudden_death_test_design(size_t n_units, size_t n_subsystems,
                                 size_t *n_groups, size_t *units_per_group)
{
    if (!n_groups || !units_per_group) return -1;
    if (n_units < 4 || n_subsystems < 2) return -2;

    *n_groups = n_subsystems;
    *units_per_group = n_units / n_subsystems;
    if (*units_per_group < 2) {
        *n_groups = n_units / 2;
        *units_per_group = 2;
    }
    return 0;
}

int fa_step_stress_analysis(const double *step_times, const double *step_stresses,
                              size_t n_steps, const double *failure_times,
                              const int *failure_step, size_t n_failures,
                              double *cumulative_damage, double *mttf_estimate)
{
    if (!step_times || !step_stresses || !failure_times || !failure_step ||
        !cumulative_damage || !mttf_estimate) return -1;
    if (n_steps < 2 || n_failures < 3) return -2;

    double total_damage = 0.0;
    for (size_t i = 0; i < n_failures; i++) {
        int fs = failure_step[i];
        if (fs < 0 || (size_t)fs >= n_steps) continue;

        double damage = 0.0;
        for (int s = 0; s <= fs; s++) {
            double stress_ratio = step_stresses[s] / step_stresses[0];
            double duration = (s < fs) ? step_times[s] :
                (failure_times[i] - (fs > 0 ? step_times[fs-1] : 0));
            if (duration < 0) duration = 0;
            damage += stress_ratio * stress_ratio * duration;
        }
        total_damage += damage;
    }

    *cumulative_damage = total_damage / (double)n_failures;
    *mttf_estimate = *cumulative_damage / step_stresses[0];

    return 0;
}

int fa_warranty_analysis(const double *failure_times, size_t n,
                          double warranty_period,
                          double *warranty_return_rate,
                          double *expected_warranty_cost,
                          double unit_cost, double repair_cost)
{
    if (!failure_times || !warranty_return_rate || !expected_warranty_cost)
        return -1;
    if (n == 0 || warranty_period <= 0) return -2;

    size_t in_warranty = 0;
    for (size_t i = 0; i < n; i++)
        if (failure_times[i] <= warranty_period) in_warranty++;

    *warranty_return_rate = (double)in_warranty / (double)n;

    fa_weibull_fit_t fit;
    int *censors = (int*)calloc(n, sizeof(int));
    if (censors) {
        for (size_t i = 0; i < n; i++) censors[i] = 0;
        if (fa_weibull_mle(failure_times, censors, n, &fit) <= 1) {
            double F_warranty = fa_weibull_cdf(warranty_period,
                fit.params.beta, fit.params.eta, 0.0);
            *warranty_return_rate = F_warranty;
        }
        free(censors);
    }

    *expected_warranty_cost = *warranty_return_rate * repair_cost;
    return 0;
}

int fa_maintenance_schedule_optimize(const fa_weibull_fit_t *life_fit,
                                      double preventive_cost,
                                      double corrective_cost,
                                      double *optimal_interval,
                                      double *cost_per_hour)
{
    if (!life_fit || !optimal_interval || !cost_per_hour) return -1;
    if (life_fit->params.beta <= 1.0) {
        *optimal_interval = 1e9;
        *cost_per_hour = corrective_cost / life_fit->params.mttf;
        return 0;
    }

    double beta = life_fit->params.beta;
    double eta = life_fit->params.eta;

    double best_cost = 1e300;
    double best_T = life_fit->params.mttf;

    for (int i = 1; i <= 100; i++) {
        double T = life_fit->params.mttf * (double)i / 25.0;
        double F_T = 1.0 - exp(-pow(T/eta, beta));
        double R_T = 1.0 - F_T;
        double cost = (preventive_cost * R_T + corrective_cost * F_T) / T;
        if (cost < best_cost) {
            best_cost = cost;
            best_T = T;
        }
    }

    *optimal_interval = best_T;
    *cost_per_hour = best_cost;
    return 0;
}

int fa_field_return_analysis(const fa_failure_record_t *records, size_t n,
                              double *early_failure_rate,
                              double *steady_state_rate,
                              double *wearout_onset_time)
{
    if (!records || n < 20 || !early_failure_rate ||
        !steady_state_rate || !wearout_onset_time) return -1;

    /* Sort by time to failure */
    double *times = (double*)malloc(n * sizeof(double));
    int *cens = (int*)malloc(n * sizeof(int));
    if (!times || !cens) { free(times); free(cens); return -2; }

    for (size_t i = 0; i < n; i++) {
        times[i] = records[i].time_to_failure;
        cens[i] = records[i].censored;
    }

    /* Simple insertion sort */
    for (size_t i = 1; i < n; i++) {
        double kt = times[i]; int kc = cens[i];
        size_t j = i;
        while (j > 0 && times[j-1] > kt) {
            times[j] = times[j-1]; cens[j] = cens[j-1]; j--;
        }
        times[j] = kt; cens[j] = kc;
    }

    /* Three-region piecewise analysis */
    size_t nf_total = 0;
    for (size_t i = 0; i < n; i++) if (!cens[i]) nf_total++;

    size_t region1_end = n / 5;
    size_t region2_end = 4 * n / 5;

    size_t nf1 = 0;
    double sum_dt1 = 0;
    for (size_t i = 1; i < region1_end && i < n; i++) {
        if (!cens[i]) nf1++;
        sum_dt1 += times[i] - times[i-1];
    }
    *early_failure_rate = (sum_dt1 > 0) ? (double)nf1 / sum_dt1 : 0.01;

    size_t nf2 = 0;
    double sum_dt2 = 0;
    for (size_t i = region1_end + 1; i < region2_end && i < n; i++) {
        if (!cens[i]) nf2++;
        sum_dt2 += times[i] - times[i-1];
    }
    *steady_state_rate = (sum_dt2 > 0) ? (double)nf2 / sum_dt2 : 0.001;

    *wearout_onset_time = times[region2_end];

    free(times);
    free(cens);
    return 0;
}
