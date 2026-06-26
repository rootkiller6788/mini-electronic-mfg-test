/**
 * gage_rr.h - Gage Repeatability & Reproducibility / Measurement System Analysis
 *
 * Covers L2 (Core Concepts), L3 (Math Structures), L5 (Algorithms),
 * L7 (Applications - automotive/aerospace MSA)
 *
 * References:
 *   - AIAG, "Measurement Systems Analysis" (MSA 4th ed., 2010)
 *   - Wheeler & Lyday, "Evaluating the Measurement Process" (1989)
 *   - Montgomery & Runger, "Gauge Capability and Designed Experiments" (1993)
 *   - ISO 5725-2:2019, "Accuracy of measurement methods"
 *   - VDA 5, "Measurement and Inspection Processes" (2011, German automotive)
 *
 * Core decomposition (ANOVA method):
 *   Total Variation = Part-to-Part + Repeatability + Reproducibility + Interaction
 *
 *   sigma_total^2 = sigma_pv^2 + sigma_ev^2 + sigma_av^2 + sigma_iv^2
 *
 *   EV (Equipment Variation)     = sigma_ev * K1    (Repeatability)
 *   AV (Appraiser Variation)     = sigma_av * K2    (Reproducibility)
 *   PV (Part Variation)          = sigma_pv * K3
 *   GRR = sqrt(EV^2 + AV^2)
 *
 * Acceptance criteria (AIAG):
 *   %GRR <= 10%:  Acceptable
 *   %GRR 10-30%:  Marginal (acceptable depending on application)
 *   %GRR >= 30%:  Unacceptable
 *
 *   NDC >= 5:  Acceptable discrimination
 *
 * Key terms:
 *   Repeatability: variation when same operator measures same part with same instrument
 *   Reproducibility: variation when different operators measure same part
 *   Bias: difference between observed average and reference value
 *   Linearity: consistency of bias across the measurement range
 *   Stability: measurement system performance over time
 */

#ifndef GAGE_RR_H
#define GAGE_RR_H

#include "quality_control.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- Gage R&R Data Structures (L1, L2) --------------------------------- */

/** Single trial measurement in a Gage R&R study */
typedef struct {
    int    part_id;        /* Part identifier (1..np) */
    int    operator_id;    /* Operator identifier (1..no) */
    int    trial;          /* Replicate number (1..nr) */
    double measurement;    /* Measured value */
    double reference;      /* Known reference/standard value (if available) */
} qc_grr_trial_t;

/** Operator statistics in Gage R&R */
typedef struct {
    int    operator_id;
    double mean;           /* Mean of all measurements by this operator */
    double range;          /* Average range of measurements by this operator */
    double bias;           /* Mean - reference average */
    int    num_measurements;
} qc_grr_operator_stat_t;

/** Part statistics in Gage R&R */
typedef struct {
    int    part_id;
    double mean;           /* Mean across all operators and trials */
    double reference;      /* Known reference value */
    double bias;           /* Mean - reference */
} qc_grr_part_stat_t;

/** Complete Gage R&R study data */
typedef struct {
    qc_grr_type_t study_type;
    int    num_parts;          /* np */
    int    num_operators;      /* no */
    int    num_trials;         /* nr */
    int    total_trials;       /* Total measurements */
    qc_grr_trial_t *trials;   /* Array of all measurements */
    double tolerance;          /* USL - LSL or bilateral tolerance */
    double process_sigma;      /* Historical process sigma (for % of process variation) */
    qc_grr_operator_stat_t *operator_stats;  /* Array of operator stats */
    qc_grr_part_stat_t *part_stats;          /* Array of part stats */
    qc_grr_result_t result;    /* Computed results */
    int    result_computed;    /* 1 if results have been computed */
} qc_grr_study_t;

/* --- Gage R&R Initialization (L5) -------------------------------------- */

/**
 * Initialize a Gage R&R study.
 *
 * @param study         [out] Pre-allocated study struct
 * @param study_type    QC_GRR_CROSSED, QC_GRR_NESTED, or QC_GRR_EXPANDED
 * @param num_parts     Number of parts
 * @param num_operators Number of operators
 * @param num_trials    Number of replicate trials per operator-part
 * @return 0 on success, -1 on error
 */
int qc_grr_study_init(qc_grr_study_t *study,
                      qc_grr_type_t study_type,
                      int num_parts, int num_operators, int num_trials);

/**
 * Free memory associated with a Gage R&R study.
 *
 * @param study  Study to free
 */
void qc_grr_study_free(qc_grr_study_t *study);

/**
 * Add a trial measurement to the study.
 *
 * @param study       Gage R&R study
 * @param part_id     Part ID (0-based index < num_parts)
 * @param operator_id Operator ID (0-based index < num_operators)
 * @param trial       Trial number (0-based index < num_trials)
 * @param measurement Measured value
 * @param reference   Known reference value (use NAN if unknown)
 * @return 0 on success, -1 on error
 */
int qc_grr_add_trial(qc_grr_study_t *study,
                     int part_id, int operator_id, int trial,
                     double measurement, double reference);

/* --- Gage R&R Analysis Methods (L5) ------------------------------------ */

/**
 * Range Method (simplified Gage R&R, L5.1):
 *
 * GRR = R-bar / d2*
 * where R-bar = average of operator ranges
 *
 * Quick but less accurate than ANOVA. Suitable for small studies.
 *
 * @param study         Populated Gage R&R study
 * @param result        [out] Computed results
 * @return 0 on success, -1 on error
 */
int qc_grr_range_method(const qc_grr_study_t *study, qc_grr_result_t *result);

/**
 * Average and Range Method (X-bar & R method, L5.2):
 *
 * EV = R-bar / d2(nr) * K1
 * AV = sqrt((X-bar_diff / d2*) * K2)^2 - EV^2/(nr*np))
 * PV = R_parts / d2* * K3
 *
 * This is the traditional AIAG method. Control chart approach.
 *
 * @param study         Populated study
 * @param result        [out] Computed results
 * @return 0 on success, -1 on error
 */
int qc_grr_xbar_r_method(const qc_grr_study_t *study, qc_grr_result_t *result);

/**
 * ANOVA Method (preferred, L5.3):
 *
 * Decomposes total variance using two-way ANOVA with interaction:
 *
 *   Y_ijk = mu + P_i + O_j + (PO)_ij + epsilon_ijk
 *
 * Variance components estimated via mean squares:
 *   sigma_ev^2 = MS_error
 *   sigma_iv^2 = (MS_PO - MS_error) / nr   (if interaction significant)
 *   sigma_av^2 = (MS_O - MS_PO) / (np * nr)
 *   sigma_pv^2 = (MS_P - MS_PO) / (no * nr)
 *
 * Reference: Montgomery & Runger (1993), JQT
 *
 * @param study         Populated study
 * @param result        [out] Computed results
 * @return 0 on success, -1 on error
 */
int qc_grr_anova_method(const qc_grr_study_t *study, qc_grr_result_t *result);

/* --- Gage Performance Metrics (L2, L3) --------------------------------- */

/**
 * Compute bias (accuracy) of the measurement system.
 *
 *   Bias = X-bar_observed - Reference
 *
 * Tests if bias is statistically significant using one-sample t-test.
 *
 * @param study         Populated study
 * @param bias          [out] Average bias
 * @param bias_pct_tol  [out] Bias as % of tolerance
 * @param p_value       [out] p-value for H0: bias=0
 * @return 0 on success, -1 on error
 */
int qc_grr_bias_analysis(const qc_grr_study_t *study,
                         double *bias, double *bias_pct_tol, double *p_value);

/**
 * Compute linearity of the measurement system (L3).
 *
 * Linearity = consistency of bias across the measurement range.
 * Fitted model:  bias_j = a + b * reference_j + error
 *
 * H0: slope b = 0 (linearity acceptable)
 *
 * @param study       Study with reference values populated
 * @param slope       [out] Slope of bias vs reference
 * @param intercept   [out] Intercept
 * @param p_value     [out] p-value for H0: slope=0
 * @param linearity   [out] Linearity as % of process variation
 * @return 0 on success, -1 on error
 */
int qc_grr_linearity_analysis(const qc_grr_study_t *study,
                              double *slope, double *intercept,
                              double *p_value, double *linearity);

/**
 * Compute stability of the measurement system (L3).
 *
 * Stability = change in bias over time.
 * Typically monitored using X-bar & R charts on a standard.
 *
 * @param measurements  Array of measurements on a standard over time
 * @param num_points    Number of time points
 * @param trend         [out] Estimated drift rate (units per measurement)
 * @param is_stable     [out] 1 if stable (no significant trend), 0 otherwise
 * @return 0 on success, -1 on error
 */
int qc_grr_stability_check(const double *measurements, int num_points,
                           double *trend, int *is_stable);

/* --- Number of Distinct Categories (L2) -------------------------------- */

/**
 * Compute NDC (Number of Distinct Categories) = sigma_PV/sigma_GRR * sqrt(2).
 *
 * Interpretation (AIAG):
 *   NDC >= 5: Measurement system can distinguish enough part categories
 *   NDC 2-4: Capable of only coarse distinctions
 *   NDC < 2: Cannot distinguish parts from measurement error
 *
 * @param result  Gage R&R results
 * @return NDC >= 1.0
 */
double qc_grr_ndc(const qc_grr_result_t *result);

/* --- Discrimination Ratio (L2) ----------------------------------------- */

/**
 * Compute Discrimination Ratio = (sigma_PV^2 + sigma_GRR^2) / sigma_GRR^2.
 *
 * Also known as the signal-to-noise ratio for the measurement system.
 * DR >= 10 corresponds to %GRR <= 10%.
 *
 * @param result  Gage R&R results
 * @return Discrimination ratio >= 1.0
 */
double qc_grr_discrimination_ratio(const qc_grr_result_t *result);

/* --- Gage Acceptance Decision (L5, L7 automotive) ---------------------- */

/**
 * Determine if measurement system is acceptable per AIAG criteria.
 *
 * Criteria:
 *   %GRR <= 10%: Acceptable (returns 0)
 *   %GRR 10-30%: Marginal  (returns 1, acceptable if importance/cost justify)
 *   %GRR >= 30%: Unacceptable (returns 2)
 *
 * @param result          Computed Gage R&R results
 * @param acceptance      [out] 0=acceptable, 1=marginal, 2=unacceptable
 * @param recommendation  [out] Human-readable recommendation string
 * @return 0 on success, -1 on error
 */
int qc_grr_acceptance(const qc_grr_result_t *result,
                      int *acceptance, const char **recommendation);

/* --- Confidence Intervals for GRR Components (L5, L8) ------------------ */

/**
 * Compute confidence intervals for GRR variance components.
 * Uses Satterthwaite approximation for degrees of freedom.
 *
 * @param study           Gage R&R study
 * @param result          ANOVA results
 * @param confidence      0.95 for 95% CI
 * @param ev_lower        [out] Lower bound for EV
 * @param ev_upper        [out] Upper bound for EV
 * @param av_lower        [out]
 * @param av_upper        [out]
 * @param grr_lower       [out]
 * @param grr_upper       [out]
 * @return 0 on success, -1 on error
 */
int qc_grr_confidence_intervals(const qc_grr_study_t *study,
                                const qc_grr_result_t *result,
                                double confidence,
                                double *ev_lower, double *ev_upper,
                                double *av_lower, double *av_upper,
                                double *grr_lower, double *grr_upper);

/* --- Attribute Gage R&R (L5, L7) --------------------------------------- */

/**
 * Attribute Gage R&R: Assess agreement for pass/fail measurements.
 *
 * Uses Cohen's Kappa statistic for within-operator and between-operator
 * agreement on categorical (go/no-go) decisions.
 *
 * @param assessments  2D array: assessments[operator][part][trial] = 0 or 1
 * @param num_operators Number of operators
 * @param num_parts     Number of parts
 * @param num_trials    Number of repeated trials per operator-part
 * @param kappa_within  [out] Average within-operator kappa
 * @param kappa_between [out] Between-operator kappa
 * @return 0 on success, -1 on error
 */
int qc_grr_attribute_kappa(const int ***assessments,
                           int num_operators, int num_parts, int num_trials,
                           double *kappa_within, double *kappa_between);

#ifdef __cplusplus
}
#endif

#endif /* GAGE_RR_H */
