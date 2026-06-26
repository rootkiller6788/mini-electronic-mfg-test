/**
 * spc_charts.c - Statistical Process Control Chart Implementation
 *
 * Implements L5 (Algorithms/Methods) for SPC chart construction,
 * CUSUM, EWMA, and pattern recognition.
 *
 * References:
 *   - Montgomery, "Statistical Quality Control" (2020), Ch 6-9
 *   - Page, "Continuous Inspection Schemes" (1954), Biometrika
 *   - Roberts, "Control Chart Tests Based on Geometric Moving Averages" (1959)
 *   - Lucas & Saccucci, "EWMA Control Schemes" (1990), Technometrics
 *   - Hawkins & Olwell, "Cumulative Sum Charts and Charting" (1998)
 *   - Brook & Evans, "An Approach to the Probability Distribution of CUSUM Run Length" (1972)
 */
#include "spc_control_charts.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Declaration of shared rule function from quality_core.c */
int rule_fourteen_alternating(const qc_control_chart_t *chart, int idx);

/* ������ Helper: Compute subgroup mean �������������������������������������������������������������������������� */

static double compute_mean(const double *values, int n)
{
    if (!values || n <= 0) return 0.0;
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += values[i];
    return sum / (double)n;
}

/* ������ Helper: Compute subgroup range ������������������������������������������������������������������������ */

static double compute_range(const double *values, int n)
{
    if (!values || n <= 0) return 0.0;
    double vmin = values[0], vmax = values[0];
    for (int i = 1; i < n; i++) {
        if (values[i] < vmin) vmin = values[i];
        if (values[i] > vmax) vmax = values[i];
    }
    return vmax - vmin;
}

/* ������ Helper: Compute sample standard deviation �������������������������������������������������� */

static double compute_stddev(const double *values, int n)
{
    if (!values || n <= 1) return 0.0;
    double mean = compute_mean(values, n);
    double sum_sq = 0.0;
    for (int i = 0; i < n; i++) {
        double d = values[i] - mean;
        sum_sq += d * d;
    }
    return sqrt(sum_sq / (double)(n - 1));
}

/* ������ Helper: Compute median (requires sorted copy) ������������������������������������������ */

static double compute_median(const double *values, int n)
{
    if (!values || n <= 0) return 0.0;

    /* Create sorted copy for median computation */
    double *sorted = (double *)malloc((size_t)n * sizeof(double));
    if (!sorted) return 0.0;

    memcpy(sorted, values, (size_t)n * sizeof(double));

    /* Simple insertion sort (small n for subgroup medians) */
    for (int i = 1; i < n; i++) {
        double key = sorted[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] > key) {
            sorted[j + 1] = sorted[j];
            j--;
        }
        sorted[j + 1] = key;
    }

    double median;
    if (n % 2 == 1) {
        median = sorted[n / 2];
    } else {
        median = (sorted[n/2 - 1] + sorted[n/2]) / 2.0;
    }

    free(sorted);
    return median;
}

/* ������ L5: Compute subgroup statistics from raw data ������������������������������������������ */

int qc_compute_subgroups(const double **measurements,
                         const int *sizes,
                         int num_subgroups,
                         qc_subgroup_t *subgroups)
{
    if (!measurements || !sizes || !subgroups || num_subgroups <= 0)
        return -1;

    for (int i = 0; i < num_subgroups; i++) {
        int n = sizes[i];
        if (n <= 0) return -1;

        subgroups[i].subgroup_index = i;
        subgroups[i].subgroup_size = n;
        subgroups[i].measurements = (double *)measurements[i];
        subgroups[i].xbar   = compute_mean(measurements[i], n);
        subgroups[i].range  = compute_range(measurements[i], n);
        subgroups[i].stddev = compute_stddev(measurements[i], n);
        subgroups[i].median = compute_median(measurements[i], n);
    }
    return 0;
}

/* ������ L5: Estimate sigma within (subgroup variation) ���������������������������������������� */

double qc_estimate_sigma_within(const qc_subgroup_t *subgroups,
                                int num_subgroups, int method)
{
    if (!subgroups || num_subgroups <= 0) return -1.0;

    switch (method) {
        case 0: { /* R-bar / d2 method */
            double sum_r = 0.0;
            int total_n = 0;
            for (int i = 0; i < num_subgroups; i++) {
                int n = subgroups[i].subgroup_size;
                if (n < 2 || n > 25) return -1.0;
                sum_r += subgroups[i].range;
                total_n += n;
            }
            double rbar = sum_r / (double)num_subgroups;
            /* Use weighted average d2 (approximate) */
            double avg_d2 = 0.0;
            for (int i = 0; i < num_subgroups; i++) {
                avg_d2 += QC_D2[subgroups[i].subgroup_size];
            }
            avg_d2 /= (double)num_subgroups;
            if (avg_d2 <= 0.0) return -1.0;
            return rbar / avg_d2;
        }
        case 1: { /* S-bar / c4 method */
            double sum_s = 0.0;
            for (int i = 0; i < num_subgroups; i++) {
                int n = subgroups[i].subgroup_size;
                if (n < 2 || n > 25) return -1.0;
                sum_s += subgroups[i].stddev;
            }
            double sbar = sum_s / (double)num_subgroups;
            double avg_c4 = 0.0;
            for (int i = 0; i < num_subgroups; i++) {
                avg_c4 += QC_C4[subgroups[i].subgroup_size];
            }
            avg_c4 /= (double)num_subgroups;
            if (avg_c4 <= 0.0) return -1.0;
            return sbar / avg_c4;
        }
        case 2: { /* Pooled variance */
            double sum_var = 0.0;
            int total_df = 0;
            for (int i = 0; i < num_subgroups; i++) {
                int n = subgroups[i].subgroup_size;
                int df = n - 1;
                double s = subgroups[i].stddev;
                sum_var += (double)df * s * s;
                total_df += df;
            }
            if (total_df <= 0) return -1.0;
            return sqrt(sum_var / (double)total_df);
        }
        default:
            return -1.0;
    }
}

/* ������ L5: Estimate sigma overall (long-term) �������������������������������������������������������� */

double qc_estimate_sigma_overall(const double **measurements,
                                 const int *sizes, int num_subgroups)
{
    if (!measurements || !sizes || num_subgroups <= 0) return -1.0;

    double sum = 0.0, sum_sq = 0.0;
    int total_n = 0;

    for (int i = 0; i < num_subgroups; i++) {
        int n = sizes[i];
        const double *vals = measurements[i];
        for (int j = 0; j < n; j++) {
            double v = vals[j];
            sum += v;
            sum_sq += v * v;
        }
        total_n += n;
    }

    if (total_n <= 1) return -1.0;

    double mean = sum / (double)total_n;
    double variance = (sum_sq - (sum * sum) / (double)total_n) / (double)(total_n - 1);
    if (variance < 0.0) variance = 0.0;

    return sqrt(variance);
}

/* ������ L5: X-bar Chart Initialization ������������������������������������������������������������������������ */

int qc_xbar_chart_init(qc_control_chart_t *chart,
                       const qc_subgroup_t *subgroups,
                       int num_subgroups, const char *name)
{
    if (!chart || !subgroups || num_subgroups <= 0) return -1;
    if (chart->chart_type != QC_CHART_XBAR) return -1;

    /* Compute grand mean */
    double sum_xbar = 0.0, sum_r = 0.0;
    int avg_n = 0;
    for (int i = 0; i < num_subgroups; i++) {
        sum_xbar += subgroups[i].xbar;
        sum_r += subgroups[i].range;
        avg_n += subgroups[i].subgroup_size;
    }

    chart->grand_mean = sum_xbar / (double)num_subgroups;
    chart->grand_range = sum_r / (double)num_subgroups;
    chart->sigma_estimate = chart->grand_range / qc_d2(avg_n / num_subgroups);

    /* Set control limits using A2 */
    int typ_n = avg_n / num_subgroups;
    if (typ_n < 2) typ_n = 2;
    if (typ_n > 25) typ_n = 25;
    double a2 = QC_A2[typ_n];

    chart->cl = chart->grand_mean;
    chart->ucl = chart->grand_mean + a2 * chart->grand_range;
    chart->lcl = chart->grand_mean - a2 * chart->grand_range;
    chart->ucl_warning = chart->grand_mean + 2.0/3.0 * (chart->ucl - chart->grand_mean);
    chart->lcl_warning = chart->grand_mean - 2.0/3.0 * (chart->grand_mean - chart->lcl);

    chart->characteristic_name = name;
    chart->num_subgroups = num_subgroups;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: R Chart Initialization �������������������������������������������������������������������������������� */

int qc_r_chart_init(qc_control_chart_t *chart,
                    const qc_subgroup_t *subgroups,
                    int num_subgroups, const char *name)
{
    if (!chart || !subgroups || num_subgroups <= 0) return -1;
    if (chart->chart_type != QC_CHART_R) return -1;

    double sum_r = 0.0;
    int avg_n = 0;
    for (int i = 0; i < num_subgroups; i++) {
        sum_r += subgroups[i].range;
        avg_n += subgroups[i].subgroup_size;
    }

    chart->grand_range = sum_r / (double)num_subgroups;
    chart->sigma_estimate = chart->grand_range / qc_d2(avg_n / num_subgroups);

    int typ_n = avg_n / num_subgroups;
    if (typ_n < 2) typ_n = 2;
    if (typ_n > 25) typ_n = 25;

    chart->cl = chart->grand_range;
    chart->ucl = QC_D4[typ_n] * chart->grand_range;
    chart->lcl = QC_D3[typ_n] * chart->grand_range;

    chart->characteristic_name = name;
    chart->num_subgroups = num_subgroups;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: S Chart Initialization �������������������������������������������������������������������������������� */

int qc_s_chart_init(qc_control_chart_t *chart,
                    const qc_subgroup_t *subgroups,
                    int num_subgroups, const char *name)
{
    if (!chart || !subgroups || num_subgroups <= 0) return -1;
    if (chart->chart_type != QC_CHART_S) return -1;

    double sum_s = 0.0;
    int avg_n = 0;
    for (int i = 0; i < num_subgroups; i++) {
        sum_s += subgroups[i].stddev;
        avg_n += subgroups[i].subgroup_size;
    }

    chart->grand_stddev = sum_s / (double)num_subgroups;
    chart->sigma_estimate = chart->grand_stddev / qc_c4(avg_n / num_subgroups);

    int typ_n = avg_n / num_subgroups;
    if (typ_n < 2) typ_n = 2;
    if (typ_n > 25) typ_n = 25;

    chart->cl = chart->grand_stddev;
    chart->ucl = QC_B4[typ_n] * chart->grand_stddev;
    chart->lcl = QC_B3[typ_n] * chart->grand_stddev;

    chart->characteristic_name = name;
    chart->num_subgroups = num_subgroups;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: p-Chart Initialization �������������������������������������������������������������������������������� */

int qc_p_chart_init(qc_control_chart_t *chart,
                    const int *nonconforming,
                    const int *subgroup_sizes,
                    int num_subgroups, const char *name)
{
    if (!chart || !nonconforming || !subgroup_sizes || num_subgroups <= 0)
        return -1;

    int total_defectives = 0, total_inspected = 0;
    for (int i = 0; i < num_subgroups; i++) {
        total_defectives += nonconforming[i];
        total_inspected += subgroup_sizes[i];
    }

    if (total_inspected <= 0) return -1;

    double pbar = (double)total_defectives / (double)total_inspected;
    double avg_n = (double)total_inspected / (double)num_subgroups;

    chart->cl = pbar;
    chart->ucl = pbar + 3.0 * sqrt(pbar * (1.0 - pbar) / avg_n);
    if (chart->ucl > 1.0) chart->ucl = 1.0;
    chart->lcl = pbar - 3.0 * sqrt(pbar * (1.0 - pbar) / avg_n);
    if (chart->lcl < 0.0) chart->lcl = 0.0;
    chart->sigma_estimate = sqrt(pbar * (1.0 - pbar) / avg_n);

    chart->characteristic_name = name;
    chart->num_subgroups = num_subgroups;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: np-Chart Initialization ������������������������������������������������������������������������������ */

int qc_np_chart_init(qc_control_chart_t *chart,
                     const int *nonconforming,
                     int subgroup_size, int num_subgroups,
                     const char *name)
{
    if (!chart || !nonconforming || subgroup_size <= 0 || num_subgroups <= 0)
        return -1;

    int total = 0;
    for (int i = 0; i < num_subgroups; i++) total += nonconforming[i];

    double n = (double)subgroup_size;
    double pbar = (double)total / (n * (double)num_subgroups);
    double np_bar = n * pbar;
    double sigma_np = sqrt(n * pbar * (1.0 - pbar));

    chart->cl = np_bar;
    chart->ucl = np_bar + 3.0 * sigma_np;
    chart->lcl = np_bar - 3.0 * sigma_np;
    if (chart->lcl < 0.0) chart->lcl = 0.0;
    chart->sigma_estimate = sigma_np;

    chart->characteristic_name = name;
    chart->num_subgroups = num_subgroups;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: c-Chart Initialization �������������������������������������������������������������������������������� */

int qc_c_chart_init(qc_control_chart_t *chart,
                    const int *defects, int num_units,
                    const char *name)
{
    if (!chart || !defects || num_units <= 0) return -1;

    int total = 0;
    for (int i = 0; i < num_units; i++) total += defects[i];

    double cbar = (double)total / (double)num_units;

    chart->cl = cbar;
    chart->ucl = cbar + 3.0 * sqrt(cbar);
    chart->lcl = cbar - 3.0 * sqrt(cbar);
    if (chart->lcl < 0.0) chart->lcl = 0.0;
    chart->sigma_estimate = sqrt(cbar);

    chart->characteristic_name = name;
    chart->num_subgroups = num_units;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: u-Chart Initialization �������������������������������������������������������������������������������� */

int qc_u_chart_init(qc_control_chart_t *chart,
                    const int *defects, const double *areas,
                    int num_groups, const char *name)
{
    if (!chart || !defects || !areas || num_groups <= 0) return -1;

    int total_d = 0;
    double total_area = 0.0;
    for (int i = 0; i < num_groups; i++) {
        total_d += defects[i];
        total_area += areas[i];
    }

    if (total_area <= 0.0) return -1;
    double ubar = (double)total_d / total_area;

    chart->cl = ubar;

    /* Variable limits: use average area for chart display */
    double avg_area = total_area / (double)num_groups;
    chart->ucl = ubar + 3.0 * sqrt(ubar / avg_area);
    chart->lcl = ubar - 3.0 * sqrt(ubar / avg_area);
    if (chart->lcl < 0.0) chart->lcl = 0.0;
    chart->sigma_estimate = sqrt(ubar / avg_area);

    chart->characteristic_name = name;
    chart->num_subgroups = num_groups;
    chart->is_stable = 1;

    return 0;
}

/* ������ L5: I-MR Chart Initialization �������������������������������������������������������������������������� */

int qc_imr_chart_init(qc_control_chart_t *x_chart,
                      qc_control_chart_t *mr_chart,
                      const double *values, int num_values,
                      int mr_span, const char *name)
{
    if (!x_chart || !mr_chart || !values || num_values < 2 || mr_span < 2)
        return -1;

    /* I-chart: individual values */
    double sum_x = 0.0;
    for (int i = 0; i < num_values; i++) sum_x += values[i];
    double xbar = sum_x / (double)num_values;

    /* Moving ranges */
    double sum_mr = 0.0;
    int mr_count = 0;
    for (int i = mr_span - 1; i < num_values; i++) {
        double vmin = values[i], vmax = values[i];
        for (int j = i - mr_span + 1; j <= i; j++) {
            if (values[j] < vmin) vmin = values[j];
            if (values[j] > vmax) vmax = values[j];
        }
        sum_mr += (vmax - vmin);
        mr_count++;
    }

    if (mr_count <= 0) return -1;
    double mrbar = sum_mr / (double)mr_count;
    double sigma_mr = mrbar / QC_D2[mr_span];

    x_chart->chart_type = QC_CHART_INDIVIDUALS;
    x_chart->cl = xbar;
    x_chart->ucl = xbar + 3.0 * sigma_mr;
    x_chart->lcl = xbar - 3.0 * sigma_mr;
    x_chart->sigma_estimate = sigma_mr;
    x_chart->characteristic_name = name;

    mr_chart->chart_type = QC_CHART_MR;
    mr_chart->cl = mrbar;
    mr_chart->ucl = QC_D4[2] * mrbar; /* Moving range of span 2 uses n=2 factors */
    mr_chart->lcl = 0.0;
    mr_chart->sigma_estimate = sigma_mr;

    return 0;
}

/* ������ L5: CUSUM Two-Sided Tabular ������������������������������������������������������������������������������ */

int qc_cusum_two_sided(const double *values, int num_values,
                       double target_mean, double sigma,
                       double k, double h,
                       double *c_plus, double *c_minus, int *signal_index)
{
    if (!values || !c_plus || !c_minus || !signal_index || num_values <= 0)
        return -1;
    if (sigma <= 0.0) return -1;

    /* Reference value K = k * sigma, Decision interval H = h * sigma */
    double K = k * sigma;
    double H = h * sigma;

    c_plus[0] = 0.0;
    c_minus[0] = 0.0;
    *signal_index = -1;

    for (int i = 0; i < num_values; i++) {
        double dev = values[i] - target_mean;

        if (i == 0) {
            c_plus[i] = fmax(0.0, dev - K);
            c_minus[i] = fmax(0.0, -(dev + K));
        } else {
            c_plus[i] = fmax(0.0, c_plus[i-1] + dev - K);
            c_minus[i] = fmax(0.0, c_minus[i-1] - dev - K);
        }

        /* Check for signal */
        if (*signal_index < 0 && (c_plus[i] > H || c_minus[i] > H)) {
            *signal_index = i;
        }
    }

    return 0;
}

/* ������ L5: EWMA Chart �������������������������������������������������������������������������������������������������������� */

int qc_ewma_chart(const double *values, int num_values,
                  double target_mean, double sigma,
                  double lambda, double L,
                  double *ewma, double *ucl, double *lcl)
{
    if (!values || !ewma || !ucl || !lcl || num_values <= 0) return -1;
    if (sigma <= 0.0 || lambda <= 0.0 || lambda > 1.0) return -1;

    /* Initialize with target mean */
    ewma[0] = lambda * values[0] + (1.0 - lambda) * target_mean;

    for (int i = 1; i < num_values; i++) {
        ewma[i] = lambda * values[i] + (1.0 - lambda) * ewma[i-1];
    }

    /* Control limits vary with i for small i; converge to steady-state */
    for (int i = 0; i < num_values; i++) {
        double factor = lambda / (2.0 - lambda) * (1.0 - pow(1.0 - lambda, 2.0 * (double)(i + 1)));
        double width = L * sigma * sqrt(factor);
        ucl[i] = target_mean + width;
        lcl[i] = target_mean - width;
    }

    return 0;
}

/* ������ L5: Full Capability Analysis ���������������������������������������������������������������������������� */

int qc_capability_analysis(qc_capability_t *capability,
                           const double **measurements,
                           const int *sizes, int num_subgroups,
                           double usl, double lsl, double target)
{
    if (!capability || !measurements || !sizes || num_subgroups <= 0)
        return -1;

    /* Compute subgroups first */
    qc_subgroup_t *subgroups = (qc_subgroup_t *)malloc((size_t)num_subgroups * sizeof(qc_subgroup_t));
    if (!subgroups) return -1;

    if (qc_compute_subgroups(measurements, sizes, num_subgroups, subgroups) != 0) {
        free(subgroups);
        return -1;
    }

    /* Estimate within-subgroup sigma (prefer S-bar method for n>=5) */
    double sigma_w = qc_estimate_sigma_within(subgroups, num_subgroups, 1);
    double sigma_o = qc_estimate_sigma_overall(measurements, sizes, num_subgroups);

    /* Compute grand mean */
    double sum_xbar = 0.0;
    for (int i = 0; i < num_subgroups; i++) sum_xbar += subgroups[i].xbar;
    double mu = sum_xbar / (double)num_subgroups;

    /* Fill capability struct */
    capability->usl = usl;
    capability->lsl = lsl;
    capability->target = target;
    capability->mu = mu;
    capability->sigma_within = sigma_w;
    capability->sigma_overall = sigma_o;

    /* Cp, Cpk */
    capability->cp  = qc_cp(usl, lsl, sigma_w);
    capability->cpk = qc_cpk(mu, usl, lsl, sigma_w);

    /* Pp, Ppk */
    qc_pp_ppk(mu, usl, lsl, sigma_o, &capability->pp, &capability->ppk);

    /* Cpm */
    capability->cpm = qc_cpm(mu, usl, lsl, sigma_w, target);

    /* Sigma target */
    capability->sigma_target = (usl - lsl) / (6.0 * 1.33); /* For Cpk=1.33 */

    /* Is capable? */
    capability->is_capable = (capability->cpk >= 1.33) ? 1 : 0;

    /* PPM defective and yield */
    capability->expected_yield = qc_yield_normal(mu, sigma_o, usl, lsl,
                                                  &capability->ppm_defective);

    /* Z-bench */
    capability->z_bench = 3.0 * capability->cpk;

    free(subgroups);
    return 0;
}

/* ������ L5: Subgroup Memory Management ������������������������������������������������������������������������ */

qc_subgroup_t *qc_subgroups_alloc(int num_subgroups, int subgroup_size)
{
    if (num_subgroups <= 0 || subgroup_size <= 0) return NULL;

    qc_subgroup_t *groups = (qc_subgroup_t *)malloc((size_t)num_subgroups * sizeof(qc_subgroup_t));
    if (!groups) return NULL;

    for (int i = 0; i < num_subgroups; i++) {
        groups[i].measurements = (double *)malloc((size_t)subgroup_size * sizeof(double));
        if (!groups[i].measurements) {
            /* Free previously allocated */
            for (int j = 0; j < i; j++) free(groups[j].measurements);
            free(groups);
            return NULL;
        }
        groups[i].subgroup_index = i;
        groups[i].subgroup_size = subgroup_size;
    }
    return groups;
}

void qc_subgroups_free(qc_subgroup_t *subgroups, int num_subgroups)
{
    if (!subgroups) return;
    for (int i = 0; i < num_subgroups; i++) {
        free(subgroups[i].measurements);
    }
    free(subgroups);
}

/* ������ L5: Add Subgroup to Existing Chart (Phase II) ������������������������������������������ */

int qc_chart_add_subgroup(qc_control_chart_t *chart,
                          const qc_subgroup_t *subgroup, int *violations)
{
    if (!chart || !subgroup) return -1;
    if (chart->num_subgroups >= chart->max_subgroups) return -1;

    int idx = chart->num_subgroups;
    chart->subgroups[idx] = *subgroup;
    chart->num_subgroups++;

    /* Check all rules for this new point */
    int viol_mask = 0;
    for (int r = 0; r < QC_RULE_COUNT; r++) {
        if (qc_test_rule(chart, (qc_rule_type_t)r, idx)) {
            viol_mask |= (1 << r);
        }
    }

    if (violations) *violations = viol_mask;
    return 0;
}

/* ������ L5: ARL for Shewhart Chart �������������������������������������������������������������������������������� */
/* ARL0 = 1/(2*Phi(-k)) where k is the sigma multiple */

double qc_arl_shewhart(double k_sigma)
{
    if (k_sigma <= 0.0) return 1.0;

    /* Phi(-k) = 1 - Phi(k) — normcdf() from quality_core.c */

    double alpha_single_tail = 1.0 - normcdf(k_sigma);
    double alpha = 2.0 * alpha_single_tail; /* Two-sided */

    if (alpha <= 0.0) return 1e9;
    return 1.0 / alpha;
}

/* ������ L5: ARL for CUSUM (Markov Chain Approximation) ���������������������������������������� */

double qc_arl_cusum(double delta, double k, double h, int num_states)
{
    /* Simplified: uses Siegmund's approximation for one-sided CUSUM */
    /* ARL ~ (exp(-2*Delta*b) + 2*Delta*b - 1) / (2*Delta^2) */
    /* where Delta = (delta - k), b = h + 1.166 */

    if (delta >= k) {
        /* Out-of-control ARL: Siegmund (1985) approximation */
        double Delta_star = delta - k;
        double b = h + 1.166;
        double arg = -2.0 * Delta_star * b;
        if (arg < -50.0) return 1.0; /* Very fast detection */

        double arl = (exp(arg) + 2.0 * Delta_star * b - 1.0) / (2.0 * Delta_star * Delta_star);
        if (arl < 1.0) arl = 1.0;
        return arl;
    } else {
        /* In-control ARL: ARL0 */
        double Delta_star = k - delta; /* Delta_star > 0 for in-control */
        double denom = 2.0 * Delta_star * Delta_star;
        if (denom <= 0.0) return 1e9;

        double num = exp(2.0 * Delta_star * h) - 2.0 * Delta_star * h - 1.0;
        return num / denom;
    }
}

/* ������ L5: ARL for EWMA (Approximation) �������������������������������������������������������������������� */
/* Siegmund's approximation adapted from Lucas & Saccucci (1990) */

double qc_arl_ewma(double delta, double lambda, double L, int num_states)
{
    /* Re-parameterize: r = lambda / (2 - lambda) */
    double r = lambda / (2.0 - lambda);
    double steady_width = L * sqrt(r);

        if (delta == 0.0) {
        /* In-control ARL */
        double arg = steady_width * steady_width / 2.0;
        double arl0 = sqrt(2.0 * M_PI) * exp(arg) / (2.0 * steady_width);
        return arl0;
    } else {
        /* Out-of-control: shift detection */
        double w = fabs(delta) - 1.5 * (1.0 - lambda);
        if (w <= 0.0) return 1e9;
        /* Simple exponential decay approximation */
        return 1.0 / (1.0 - exp(-w * steady_width));
    }
}

/* ������ Pattern Recognition (L5, L8) ���������������������������������������������������������������������������� */

int qc_detect_stratification(const qc_control_chart_t *chart)
{
    if (!chart || chart->num_subgroups < 15) return 0;
    if (chart->sigma_estimate <= 0.0) return 0;

    double inner = chart->sigma_estimate * 1.5;
    double ucl_inner = chart->cl + inner;
    double lcl_inner = chart->cl - inner;

    int count_within = 0;
    for (int i = 0; i < chart->num_subgroups; i++) {
        double x = chart->subgroups[i].xbar;
        if (x >= lcl_inner && x <= ucl_inner) count_within++;
    }

    /* Stratification: >90% of points within +-1.5 sigma */
    double pct_within = (double)count_within / (double)chart->num_subgroups;
    return (pct_within > 0.90) ? 1 : 0;
}

int qc_detect_mixture(const qc_control_chart_t *chart)
{
    if (!chart || chart->num_subgroups < 15) return 0;
    if (chart->sigma_estimate <= 0.0) return 0;

    double outer = chart->sigma_estimate * 2.0;
    double ucl_outer = chart->cl + outer;
    double lcl_outer = chart->cl - outer;
    double inner = chart->sigma_estimate * 0.75;
    double ucl_inner = chart->cl + inner;
    double lcl_inner = chart->cl - inner;

    int count_outer = 0, count_inner = 0;
    for (int i = 0; i < chart->num_subgroups; i++) {
        double x = chart->subgroups[i].xbar;
        if (x > ucl_outer || x < lcl_outer) count_outer++;
        if (x >= lcl_inner && x <= ucl_inner) count_inner++;
    }

    /* Mixture: few near center, many near control limits */
    double pct_center = (double)count_inner / (double)chart->num_subgroups;
    double pct_outer = (double)count_outer / (double)chart->num_subgroups;
    return (pct_center < 0.40 && pct_outer > 0.05) ? 1 : 0;
}

int qc_detect_systematic_variable(const qc_control_chart_t *chart)
{
    if (!chart || chart->num_subgroups < 14) return 0;

    /* Check 14+ alternating up-down points */
    return rule_fourteen_alternating(chart, chart->num_subgroups - 1);
}

double qc_autocorrelation_subgroups(const qc_control_chart_t *chart)
{
    if (!chart || chart->num_subgroups < 3) return 0.0;

    int n = chart->num_subgroups;

    /* Compute mean */
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += chart->subgroups[i].xbar;
    double mean = sum / (double)n;

    /* Compute lag-1 autocorrelation */
    double num = 0.0, den = 0.0;
    for (int i = 0; i < n; i++) {
        double dev_i = chart->subgroups[i].xbar - mean;
        den += dev_i * dev_i;
        if (i < n - 1) {
            double dev_j = chart->subgroups[i + 1].xbar - mean;
            num += dev_i * dev_j;
        }
    }

    if (den <= 0.0) return 0.0;
    return num / den;
}
