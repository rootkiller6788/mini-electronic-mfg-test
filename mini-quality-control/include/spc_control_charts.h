/**
 * spc_control_charts.h - Statistical Process Control Charts (L2, L5)
 *
 * Covers L2 (Core Concepts), L5 (Algorithms/Methods)
 *
 * References:
 *   - Montgomery, "Introduction to Statistical Quality Control" (2020, 8th ed.), Ch 6
 *   - Wheeler & Chambers, "Understanding Statistical Process Control" (2010, 3rd ed.)
 *   - Western Electric, "Statistical Quality Control Handbook" (1956)
 *   - Nelson, "The Shewhart Control Chart" (1984, JQT)
 *   - AIAG, "Statistical Process Control" (SPC 2nd ed., 2005)
 */

#ifndef SPC_CONTROL_CHARTS_H
#define SPC_CONTROL_CHARTS_H

#include "quality_control.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- L5: Control Chart Construction Algorithms ------------------------- */

/**
 * Initialize an X-bar chart.
 * Computes grand mean, R-bar, and sets up UCL/LCL using A2 factors.
 *
 * @param chart         Pre-allocated chart (chart_type must be QC_CHART_XBAR)
 * @param subgroups     Array of subgroup data (means/ranges pre-computed)
 * @param num_subgroups Number of subgroups
 * @param name          Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_xbar_chart_init(qc_control_chart_t *chart,
                       const qc_subgroup_t *subgroups,
                       int num_subgroups,
                       const char *name);

/**
 * Initialize an R chart (range chart).
 * Computes R-bar and sets up UCL/LCL using D3/D4 factors.
 *
 * @param chart         Pre-allocated chart (chart_type must be QC_CHART_R)
 * @param subgroups     Array of subgroup data
 * @param num_subgroups Number of subgroups
 * @param name          Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_r_chart_init(qc_control_chart_t *chart,
                    const qc_subgroup_t *subgroups,
                    int num_subgroups,
                    const char *name);

/**
 * Initialize an S chart (standard deviation chart).
 * Uses B3/B4 factors.
 *
 * @param chart         Pre-allocated chart (chart_type must be QC_CHART_S)
 * @param subgroups     Array of subgroup data
 * @param num_subgroups Number of subgroups
 * @param name          Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_s_chart_init(qc_control_chart_t *chart,
                    const qc_subgroup_t *subgroups,
                    int num_subgroups,
                    const char *name);

/**
 * Initialize a p-chart (fraction nonconforming).
 * Uses binomial distribution: UCL/LCL = p-bar +- 3*sqrt(p-bar*(1-p-bar)/n)
 *
 * @param chart           Pre-allocated chart (chart_type must be QC_CHART_P)
 * @param nonconforming   Array of counts of nonconforming units per subgroup
 * @param subgroup_sizes  Array of subgroup sizes n_i
 * @param num_subgroups   Number of subgroups
 * @param name            Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_p_chart_init(qc_control_chart_t *chart,
                    const int *nonconforming,
                    const int *subgroup_sizes,
                    int num_subgroups,
                    const char *name);

/**
 * Initialize an np-chart (count of nonconforming).
 * UCL/LCL = n*p-bar +- 3*sqrt(n*p-bar*(1-p-bar))
 *
 * @param chart           Pre-allocated chart (chart_type must be QC_CHART_NP)
 * @param nonconforming   Array of counts per subgroup (constant n assumed)
 * @param subgroup_size   Constant subgroup size n
 * @param num_subgroups   Number of subgroups
 * @param name            Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_np_chart_init(qc_control_chart_t *chart,
                     const int *nonconforming,
                     int subgroup_size,
                     int num_subgroups,
                     const char *name);

/**
 * Initialize a c-chart (count of nonconformities).
 * Uses Poisson: UCL/LCL = c-bar +- 3*sqrt(c-bar)
 *
 * @param chart         Pre-allocated chart (chart_type must be QC_CHART_C)
 * @param defects       Array of defect counts per unit
 * @param num_units     Number of units inspected
 * @param name          Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_c_chart_init(qc_control_chart_t *chart,
                    const int *defects,
                    int num_units,
                    const char *name);

/**
 * Initialize a u-chart (nonconformities per unit, varying inspection area).
 * UCL/LCL = u-bar +- 3*sqrt(u-bar/n_i)
 *
 * @param chart         Pre-allocated chart (chart_type must be QC_CHART_U)
 * @param defects       Array of defect counts per subgroup
 * @param areas         Array of inspection areas n_i
 * @param num_groups    Number of subgroups
 * @param name          Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_u_chart_init(qc_control_chart_t *chart,
                    const int *defects,
                    const double *areas,
                    int num_groups,
                    const char *name);

/**
 * Initialize an Individuals (X) and Moving Range (MR) chart pair.
 * For individual data: use moving range of span m (typically m=2).
 *
 * I-chart: UCL/LCL = X-bar +- 3*MR-bar/d2(m)
 * MR-chart: UCL = D4*MR-bar, LCL = D3*MR-bar
 *
 * @param x_chart     [out] Initialized individuals chart
 * @param mr_chart    [out] Initialized moving range chart
 * @param values       Array of individual measurements
 * @param num_values   Number of measurements
 * @param mr_span      Moving range span (default 2)
 * @param name         Characteristic name
 * @return 0 on success, -1 on error
 */
int qc_imr_chart_init(qc_control_chart_t *x_chart,
                      qc_control_chart_t *mr_chart,
                      const double *values,
                      int num_values,
                      int mr_span,
                      const char *name);

/* --- Cumulative Sum (CUSUM) Control Chart (L5, L8 advanced) ------------ */

/**
 * CUSUM tabular (two-sided) algorithm.
 *
 * High-side:  C_i^+ = max(0, C_{i-1}^+ + (x_i - mu_0) - K)
 * Low-side:   C_i^- = max(0, C_{i-1}^- + (mu_0 - x_i) - K)
 *
 * Signal when C_i^+ > H or C_i^- > H.
 * K = k*sigma (reference value, typically k=0.5 for 1-sigma shift detection)
 * H = h*sigma (decision interval, typically h=4 or 5)
 *
 * Reference: Page (1954), Biometrika; Hawkins & Olwell (1998)
 *
 * @param values        Array of individual measurements
 * @param num_values    Number of measurements
 * @param target_mean   Target process mean mu_0
 * @param sigma         Process standard deviation
 * @param k             Reference value parameter (typ. 0.5)
 * @param h             Decision interval parameter (typ. 4.0 or 5.0)
 * @param c_plus        [out] Array of CUSUM+ values (size num_values)
 * @param c_minus       [out] Array of CUSUM- values (size num_values)
 * @param signal_index  [out] First index where signal occurs (-1 if none)
 * @return 0 on success, -1 on null pointer
 */
int qc_cusum_two_sided(const double *values, int num_values,
                       double target_mean, double sigma,
                       double k, double h,
                       double *c_plus, double *c_minus,
                       int *signal_index);

/* --- EWMA Control Chart (L5, L8 advanced) ------------------------------- */

/**
 * Exponentially Weighted Moving Average (EWMA).
 *
 * z_i = lambda*x_i + (1-lambda)*z_{i-1},  z_0 = mu_0
 *
 * Control limits at subgroup i:
 *   UCL/LCL = mu_0 +- L*sigma*sqrt(lambda/(2-lambda)*(1-(1-lambda)^(2i)))
 *
 * Reference: Roberts (1959), Technometrics; Lucas & Saccucci (1990)
 *
 * @param values        Array of individual measurements
 * @param num_values    Number of measurements
 * @param target_mean   Target process mean mu_0
 * @param sigma         Process standard deviation
 * @param lambda        Smoothing parameter (0 < lambda <= 1, typ. 0.1-0.3)
 * @param L             Width of control limits (typ. 2.6-3.0)
 * @param ewma          [out] Array of EWMA values (size num_values)
 * @param ucl           [out] Array of upper control limits
 * @param lcl           [out] Array of lower control limits
 * @return 0 on success, -1 on error
 */
int qc_ewma_chart(const double *values, int num_values,
                  double target_mean, double sigma,
                  double lambda, double L,
                  double *ewma, double *ucl, double *lcl);

/* --- Process Capability Subgroup Analysis (L5) -------------------------- */

/**
 * Compute subgroup statistics (mean, range, stddev, median) from raw data.
 *
 * @param measurements 2D array: measurements[subgroup][item]
 * @param sizes        Subgroup sizes (can vary)
 * @param num_subgroups Number of subgroups
 * @param subgroups    [out] Pre-allocated array of qc_subgroup_t (num_subgroups)
 * @return 0 on success, -1 on error
 */
int qc_compute_subgroups(const double **measurements,
                         const int *sizes,
                         int num_subgroups,
                         qc_subgroup_t *subgroups);

/**
 * Estimate process sigma from subgroup statistics.
 * Method 0: R-bar / d2(n)  (range method)
 * Method 1: S-bar / c4(n)  (stddev method, preferred for n >= 5)
 * Method 2: Pooled variance  sqrt(sum((n_i-1)*s_i^2)/sum(n_i-1))
 *
 * @param subgroups    Array of subgroup data
 * @param num_subgroups Number of subgroups
 * @param method       Estimation method (0, 1, or 2)
 * @return Estimated sigma_within, or -1 on error
 */
double qc_estimate_sigma_within(const qc_subgroup_t *subgroups,
                                int num_subgroups,
                                int method);

/**
 * Estimate overall sigma (long-term) from all individual data.
 * Treats all measurements as one population.
 *
 * @param measurements 2D array
 * @param sizes        Subgroup sizes
 * @param num_subgroups Number of subgroups
 * @return sigma_overall, or -1 on error
 */
double qc_estimate_sigma_overall(const double **measurements,
                                 const int *sizes,
                                 int num_subgroups);

/* --- Full Capability Analysis (L5) ------------------------------------- */

/**
 * Perform complete process capability analysis.
 * Computes Cp, Cpk, Pp, Ppk, Cpm, and estimated PPM defective.
 *
 * @param capability   [out] Pre-allocated capability struct
 * @param measurements 2D array of measurements
 * @param sizes        Subgroup sizes
 * @param num_subgroups Number of subgroups
 * @param usl          Upper specification limit
 * @param lsl          Lower specification limit
 * @param target       Target (nominal) value
 * @return 0 on success, -1 on error
 */
int qc_capability_analysis(qc_capability_t *capability,
                           const double **measurements,
                           const int *sizes,
                           int num_subgroups,
                           double usl, double lsl, double target);

/* --- Control Chart Subgroup Allocation (L5) ---------------------------- */

/**
 * Allocate and initialize subgroups from raw data for control chart use.
 *
 * @param num_subgroups  Number of subgroups to allocate
 * @param subgroup_size  Size of each subgroup
 * @return Dynamically allocated array of subgroups (caller must free)
 */
qc_subgroup_t *qc_subgroups_alloc(int num_subgroups, int subgroup_size);

/**
 * Free subgroup data allocated by qc_subgroups_alloc.
 *
 * @param subgroups   Array to free
 * @param num_subgroups Number of subgroups
 */
void qc_subgroups_free(qc_subgroup_t *subgroups, int num_subgroups);

/* --- Control Chart Update for Phase II Monitoring (L5) ----------------- */

/**
 * Add a new subgroup to an existing control chart (Phase II monitoring).
 * Does NOT recalculate control limits — uses Phase I limits for monitoring.
 *
 * @param chart       Existing control chart with Phase I limits
 * @param subgroup    New subgroup data to add
 * @param violations  [out] Bitmask of rules violated (0 = none, bit i = rule i)
 * @return 0 on success, -1 on error or if chart full
 */
int qc_chart_add_subgroup(qc_control_chart_t *chart,
                          const qc_subgroup_t *subgroup,
                          int *violations);

/* --- Control Chart Performance Metrics (L5, L8) ------------------------- */

/**
 * Compute Average Run Length (ARL) for a Shewhart X-bar chart.
 * ARL = 1 / alpha, where alpha = P(point outside limits | process in control)
 *
 * For 3-sigma limits: ARL0 = 1/(2*Phi(-3)) approx 370.4
 *
 * @param k_sigma      Width of control limits in sigma units (typ. 3.0)
 * @return ARL0 (in-control average run length)
 */
double qc_arl_shewhart(double k_sigma);

/**
 * Compute ARL for a CUSUM chart at given mean shift delta (in sigma units).
 * Uses Markov chain approximation (Brook & Evans, 1972).
 *
 * @param delta         Mean shift in sigma units
 * @param k             Reference value parameter
 * @param h             Decision interval
 * @param num_states    Number of Markov chain states (typ. 30-60)
 * @return Approximate ARL
 */
double qc_arl_cusum(double delta, double k, double h, int num_states);

/**
 * Compute ARL for an EWMA chart at given mean shift delta.
 * Uses Siegmund's approximation or Markov chain method.
 *
 * @param delta         Mean shift in sigma units
 * @param lambda        EWMA smoothing parameter
 * @param L             Control limit width multiplier
 * @param num_states    Markov chain states (typ. 50)
 * @return Approximate ARL
 */
double qc_arl_ewma(double delta, double lambda, double L, int num_states);

/* --- Control Chart Pattern Recognition (L5, L8 - AI/advanced) ---------- */

/**
 * Detect stratification pattern: reduced within-subgroup variation
 * indicates multiple process streams being combined.
 *
 * Stratification: most points within +-1.5 sigma of center line.
 *
 * @param chart  Control chart with subgroups loaded
 * @return 1 if stratification detected, 0 otherwise
 */
int qc_detect_stratification(const qc_control_chart_t *chart);

/**
 * Detect mixture pattern: two or more distinct process distributions.
 * Mixture: many points near or beyond +-2 sigma, few near center.
 *
 * @param chart  Control chart with subgroups loaded
 * @return 1 if mixture detected, 0 otherwise
 */
int qc_detect_mixture(const qc_control_chart_t *chart);

/**
 * Detect systematic variable: points appear in a predictable up-down pattern.
 *
 * @param chart  Control chart
 * @return 1 if systematic pattern detected, 0 otherwise
 */
int qc_detect_systematic_variable(const qc_control_chart_t *chart);

/**
 * Compute autocorrelation of subgroup means (lag-1).
 * Significant autocorrelation violates independence assumption.
 *
 * @param chart  Control chart with subgroups
 * @return Lag-1 autocorrelation coefficient in [-1, 1]
 */
double qc_autocorrelation_subgroups(const qc_control_chart_t *chart);

#ifdef __cplusplus
}
#endif

#endif /* SPC_CONTROL_CHARTS_H */
