/**
 * process_capability.h - Process Capability Analysis (L3, L5)
 *
 * Covers L3 (Mathematical Structures), L5 (Algorithms/Methods)
 *
 * References:
 *   - Kotz & Johnson, "Process Capability Indices" (1993)
 *   - Montgomery, "Introduction to Statistical Quality Control" (2020), Ch 8
 *   - AIAG, "Statistical Process Control" (SPC 2nd ed., 2005), Section 5
 *   - ISO 22514-4:2016, "Statistical methods - Process capability"
 *   - Bothe, "Measuring Process Capability" (1997)
 *   - Pearn & Kotz, "Encyclopedia of Capability Indices" (2006)
 *
 * Key formulas:
 *   Cp  = (USL - LSL) / (6 * sigma_within)
 *   Cpk = min((USL - mu) / (3 * sigma), (mu - LSL) / (3 * sigma))
 *   Pp  = (USL - LSL) / (6 * sigma_overall)
 *   Ppk = min((USL - mu) / (3 * sigma_overall), (mu - LSL) / (3 * sigma_overall))
 *   Cpm = (USL - LSL) / (6 * sqrt(sigma^2 + (mu - T)^2))
 *   Cpmk = min(USL-T, T-LSL) / (3 * sqrt(sigma^2 + (mu - T)^2))
 */

#ifndef PROCESS_CAPABILITY_H
#define PROCESS_CAPABILITY_H

#include "quality_control.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- L3: Extended Process Capability Indices --------------------------- */

/**
 * Cpmk index (L3.1):
 *   Cpmk = min(USL-T, T-LSL) / (3 * sqrt(sigma^2 + (mu - T)^2))
 *
 * Most restrictive index: penalizes both off-centering and off-target.
 *
 * @param mu     Process mean
 * @param sigma  Within-subgroup sigma
 * @param usl    Upper spec limit
 * @param lsl    Lower spec limit
 * @param T      Target value
 * @return Cpmk >= 0
 */
double qc_cpmk(double mu, double sigma, double usl, double lsl, double T);

/**
 * Cp(u) and Cp(l) - one-sided capability indices (L3.2).
 * Useful for characteristics with only one spec limit.
 *
 * @param mu     Process mean
 * @param sigma  Sigma estimate
 * @param spec   Specification limit (upper or lower)
 * @param is_upper 1 for upper spec (USL), 0 for lower spec (LSL)
 * @return One-sided capability index
 */
double qc_cp_one_sided(double mu, double sigma, double spec, int is_upper);

/**
 * Process capability ratio (PCR) and its confidence interval (L3.3, L5):
 *
 *   Cp_lower = Cp * sqrt(chi2_{alpha/2, df} / df)
 *   Cp_upper = Cp * sqrt(chi2_{1-alpha/2, df} / df)
 *
 * where df depends on how sigma was estimated (n*m groups).
 *
 * Reference: Chou et al. (1990), JQT
 *
 * @param cp         Point estimate of Cp
 * @param df         Degrees of freedom for sigma estimate
 * @param confidence 0.95 for 95% CI
 * @param lower      [out] Lower confidence bound
 * @param upper      [out] Upper confidence bound
 * @return 0 on success, -1 on error
 */
int qc_cp_confidence_interval(double cp, int df, double confidence,
                              double *lower, double *upper);

/**
 * Cpk confidence interval (L3.4, L5):
 * Uses Bissell (1990) approximation:
 *   Cpk_hat +- Z_{alpha/2} * sqrt(1/(9n*Cpk_hat^2) + 1/(2*(n-1)))
 *
 * @param cpk        Point estimate of Cpk
 * @param n          Sample size
 * @param confidence 0.95 for 95% CI
 * @param lower      [out] Lower bound
 * @param upper      [out] Upper bound
 * @return 0 on success, -1 on error
 */
int qc_cpk_confidence_interval(double cpk, int n, double confidence,
                               double *lower, double *upper);

/* --- Non-Normal Process Capability (L3, L8) ---------------------------- */

/**
 * Clements' method for non-normal capability indices (L8 advanced).
 * Uses Pearson distribution percentiles instead of normal quantiles.
 *
 * Replaces 6*sigma with U_p - L_p where:
 *   U_p = upper p-th percentile, L_p = lower p-th percentile
 *   p corresponds to +-3 sigma for normal (p=0.00135 for Cp, 0.99865)
 *
 * Cp_clements = (USL - LSL) / (Q(0.99865) - Q(0.00135))
 * Cpk_clements = min((USL - Q(0.5)) / (Q(0.99865) - Q(0.5)),
 *                     (Q(0.5) - LSL) / (Q(0.5) - Q(0.00135)))
 *
 * @param sorted_data  Array of measurements, sorted ascending
 * @param n            Number of measurements
 * @param usl          Upper spec
 * @param lsl          Lower spec
 * @param cp_out       [out] Clements Cp equivalent
 * @param cpk_out      [out] Clements Cpk equivalent
 * @return 0 on success, -1 on error
 */
int qc_capability_clements(const double *sorted_data, int n,
                           double usl, double lsl,
                           double *cp_out, double *cpk_out);

/**
 * Box-Cox transformation-based capability analysis (L8).
 *
 * Finds lambda to transform data to normality:
 *   y^(lambda) = (y^lambda - 1) / lambda  if lambda != 0
 *   y^(lambda) = ln(y)                    if lambda = 0
 *
 * Then computes Cp/Cpk on transformed scale and maps back.
 *
 * @param data       Raw measurements (must be > 0)
 * @param n          Number of measurements
 * @param usl        USL in original units (> 0)
 * @param lsl        LSL in original units (> 0)
 * @param cap_out    [out] Capability struct populated with results
 * @param lambda_out [out] Selected Box-Cox lambda
 * @return 0 on success, -1 on error
 */
int qc_capability_boxcox(const double *data, int n,
                         double usl, double lsl,
                         qc_capability_t *cap_out,
                         double *lambda_out);

/* --- Capability for Attributes (L3, L5) -------------------------------- */

/**
 * Binomial process capability (L3.5):
 *
 *   Z = Phi^{-1}(1 - p_bar)  (inverse normal CDF)
 *   Sigma level = Z + 1.5
 *
 * @param nonconforming  Sum of nonconforming units
 * @param total          Total units inspected
 * @param sigma_level    [out] Sigma level
 * @param dpmo           [out] DPMO
 * @return 0 on success, -1 on error
 */
int qc_capability_binomial(int nonconforming, int total,
                           double *sigma_level, double *dpmo);

/**
 * Poisson process capability (L3.6):
 *
 *   dpmo = (c_bar / opportunities_per_unit) * 10^6
 *   sigma_level = Phi^{-1}(1 - dpmo/10^6) + 1.5
 *
 * @param total_defects          Total defect count
 * @param total_units            Total units inspected
 * @param opportunities_per_unit Maximum defects per unit
 * @param sigma_level            [out]
 * @param dpmo                   [out]
 * @return 0 on success, -1 on error
 */
int qc_capability_poisson(int total_defects, int total_units,
                          int opportunities_per_unit,
                          double *sigma_level, double *dpmo);

/* --- Capability Target Setting (L5) ------------------------------------ */

/**
 * Compute minimum required Cpk to achieve target PPM defective.
 *
 * PPM = 2 * Phi(-3*Cpk) * 10^6  (approximate, centered case)
 * or solving: Cpk = -Phi^{-1}(PPM / (2*10^6)) / 3
 *
 * @param target_ppm  Maximum allowable PPM defective
 * @return Required minimum Cpk
 */
double qc_required_cpk_for_ppm(double target_ppm);

/**
 * Compute the maximum allowable sigma for given Cpk and spec limits.
 *
 *   sigma_max_lower = (mu - LSL) / (3 * Cpk_min)
 *   sigma_max_upper = (USL - mu) / (3 * Cpk_min)
 *   sigma_max = min(sigma_max_lower, sigma_max_upper)
 *
 * @param mu       Current or target process mean
 * @param usl      Upper spec
 * @param lsl      Lower spec
 * @param cpk_min  Minimum acceptable Cpk
 * @return Maximum allowable sigma (inf if no limit)
 */
double qc_max_allowable_sigma(double mu, double usl, double lsl, double cpk_min);

/* --- Capability Comparison (L5) ---------------------------------------- */

/**
 * Compare two process capability analyses using hypothesis test framework.
 * Tests H0: Cpk1 = Cpk2 vs H1: Cpk1 != Cpk2
 *
 * Uses approximate normal test statistic based on Bissell (1990).
 *
 * @param cap1        Capability results for process 1
 * @param cap2        Capability results for process 2
 * @param n1          Sample size for process 1
 * @param n2          Sample size for process 2
 * @param p_value     [out] Two-sided p-value
 * @return 0 on success, -1 on error
 */
int qc_capability_compare(const qc_capability_t *cap1,
                          const qc_capability_t *cap2,
                          int n1, int n2, double *p_value);

/* --- Motorola Six Sigma Assessment (L7 application) -------------------- */

/**
 * Perform full Six Sigma assessment for a process.
 *
 * @param num_defects       Total defects found
 * @param num_opportunities Total defect opportunities
 * @param num_units         Total units produced
 * @param yields            Array of per-step first-pass yields
 * @param num_steps         Number of process steps
 * @param metrics           [out] Populated Six Sigma metrics
 * @return 0 on success, -1 on error
 */
int qc_sixsigma_assessment(int num_defects, int num_opportunities, int num_units,
                           const double *yields, int num_steps,
                           qc_sixsigma_metrics_t *metrics);

/**
 * Estimate COPQ (Cost of Poor Quality) as percentage of revenue.
 * Based on sigma level: COPQ ~ f(sigma) per Juran.
 *
 * Approximate mapping (Motorola/Breyfogle):
 *   3-sigma: ~25% of revenue
 *   4-sigma: ~15%
 *   5-sigma: ~5%
 *   6-sigma: <1%
 *
 * @param sigma_level  Process sigma level
 * @return COPC as fraction of revenue [0, 1]
 */
double qc_estimate_copq(double sigma_level);

/* --- Shared Utility: Chi-square quantile approximation (Wilson-Hilferty) --- */
double chi2_quantile_approx(double p, int df);

#ifdef __cplusplus
}
#endif

#endif /* PROCESS_CAPABILITY_H */
