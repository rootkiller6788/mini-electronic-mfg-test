/**
 * sampling_plans.h - Acceptance Sampling Plans for Electronics Manufacturing
 *
 * Covers L2 (Core Concepts), L4 (Fundamental Laws), L5 (Algorithms)
 *
 * References:
 *   - Dodge & Romig, "Sampling Inspection Tables" (1959, 2nd ed.)
 *   - ISO 2859-1:1999 / ANSI/ASQ Z1.4-2008, "Sampling by Attributes"
 *   - ISO 3951-1:2013, "Sampling by Variables (s method)"
 *   - MIL-STD-1916, "DoD Preferred Methods for Acceptance of Product"
 *   - Schilling & Neubauer, "Acceptance Sampling in Quality Control" (2017, 3rd ed.)
 *
 * Key concepts:
 *   AQL (Acceptable Quality Level): max % defective acceptable as process average
 *   LTPD (Lot Tolerance Percent Defective): % defective with Pa = beta
 *   Producer's Risk (alpha): P(reject good lot | p = AQL)
 *   Consumer's Risk (beta):  P(accept bad lot | p = LTPD)
 *   OC Curve: Pa(p) = P(accept lot | fraction defective = p)
 *   AOQ (Average Outgoing Quality): expected quality after rectification
 *   AOQL: maximum AOQ over all possible incoming quality levels
 *   ATI (Average Total Inspection): expected number inspected per lot
 *   ASN (Average Sample Number): expected sample size for sequential plans
 */

#ifndef SAMPLING_PLANS_H
#define SAMPLING_PLANS_H

#include "quality_control.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- L5: Sampling Plan Design ------------------------------------------ */

/**
 * Design a single sampling plan by attributes.
 * Given AQL, LTPD, alpha, beta, finds (n, c) that satisfies:
 *   Pa(AQL) >= 1 - alpha  (but closer to =)
 *   Pa(LTPD) <= beta
 *
 * Algorithm: Iterates over c, then computes n using the binomial/ratio method.
 * Uses the ratio of chi-square critical values for initial estimates
 * (Duncan, 1986).
 *
 * Reference: Duncan, "Quality Control and Industrial Statistics" (1986, 5th ed.)
 *
 * @param plan       [out] Pre-allocated sampling plan to populate
 * @param aql        Acceptable Quality Level (fraction)
 * @param ltpd       Lot Tolerance Percent Defective (fraction)
 * @param alpha      Producer's risk (typ. 0.05)
 * @param beta       Consumer's risk (typ. 0.10)
 * @param lot_size   Lot size N (0 = infinite)
 * @return 0 on success, -1 if no valid plan found
 */
int qc_design_single_plan(qc_sampling_plan_t *plan,
                          double aql, double ltpd,
                          double alpha, double beta,
                          int lot_size);

/**
 * Design a double sampling plan by attributes.
 * Extends single plan logic to two stages.
 *
 * @param plan       [out] Populated double sampling plan
 * @param aql        Acceptable Quality Level
 * @param ltpd       Lot Tolerance Percent Defective
 * @param alpha      Producer's risk
 * @param beta       Consumer's risk
 * @param lot_size   Lot size
 * @return 0 on success, -1 on failure
 */
int qc_design_double_plan(qc_sampling_plan_t *plan,
                          double aql, double ltpd,
                          double alpha, double beta,
                          int lot_size);

/* --- ISO 2859 / ANSI/ASQ Z1.4 Table Lookup (L5) ------------------------ */

/**
 * Look up sample size code letter from lot size and inspection level.
 * Per ISO 2859-1 Table 1.
 *
 * @param lot_size          Number of items in lot
 * @param inspection_level  0=S4, 1=S3, 2=S2, 3=S1, 4=I, 5=II, 6=III
 * @return Code letter (0=A, 1=B, ..., 15=Q, 16=R)
 */
int qc_iso2859_code_letter(int lot_size, int inspection_level);

/**
 * Look up single sampling plan from ISO 2859-1 Table 2-A (normal inspection).
 *
 * @param code_letter  Sample size code letter (0=A through 16=R)
 * @param aql_index    AQL index (0=0.010%, 1=0.015%, ..., 25=1000, 26=the 26 levels)
 * @param sample_size  [out] Sample size n
 * @param ac           [out] Acceptance number
 * @param re           [out] Rejection number
 * @return 0 on success, -1 if no plan (arrow in table)
 */
int qc_iso2859_single_normal(int code_letter, int aql_index,
                             int *sample_size, int *ac, int *re);

/**
 * Look up tightened single sampling plan (ISO 2859-1 Table 2-B).
 *
 * @param code_letter  Sample size code letter
 * @param aql_index    AQL index
 * @param sample_size  [out]
 * @param ac           [out]
 * @param re           [out]
 * @return 0 on success, -1 on failure
 */
int qc_iso2859_single_tightened(int code_letter, int aql_index,
                                int *sample_size, int *ac, int *re);

/**
 * Look up reduced single sampling plan (ISO 2859-1 Table 2-C).
 *
 * @param code_letter  Sample size code letter
 * @param aql_index    AQL index
 * @param sample_size  [out]
 * @param ac           [out]
 * @param re           [out]
 * @return 0 on success, -1 on failure
 */
int qc_iso2859_single_reduced(int code_letter, int aql_index,
                              int *sample_size, int *ac, int *re);

/* --- Lot Acceptance Simulation (L5, L6) --------------------------------- */

/**
 * Simulate a single lot inspection and return the result.
 *
 * @param plan            Sampling plan to use
 * @param true_defective  p: actual fraction defective in the lot
 * @param result          [out] Populated lot result
 * @return 0 on success, -1 on error
 */
int qc_inspect_lot(const qc_sampling_plan_t *plan,
                   double true_defective,
                   qc_lot_result_t *result);

/**
 * Simulate a double sampling lot inspection.
 *
 * @param plan            Double sampling plan
 * @param true_defective  Actual fraction defective
 * @param result          [out] Lot result
 * @return 0 on success, -1 on error
 */
int qc_inspect_lot_double(const qc_sampling_plan_t *plan,
                          double true_defective,
                          qc_lot_result_t *result);

/* --- OC Curve Computation (L5) ----------------------------------------- */

/**
 * Compute OC curve points for a single sampling plan over a range of p.
 *
 * @param n             Sample size
 * @param c             Acceptance number
 * @param p_values      Array of p (fraction defective) values
 * @param num_points    Number of p values
 * @param pa_values     [out] Array of P(accept) values
 * @param method        0=Binomial, 1=Poisson, 2=Hypergeometric
 * @param lot_size      N (for hypergeometric)
 * @return 0 on success, -1 on error
 */
int qc_oc_curve_full(int n, int c,
                     const double *p_values, int num_points,
                     double *pa_values, int method, int lot_size);

/**
 * Compute OC curve for a double sampling plan.
 *
 * @param n1            First stage sample size
 * @param c1            First stage acceptance number
 * @param r1            First stage rejection number
 * @param n2            Second stage sample size
 * @param c2            Combined acceptance number
 * @param p_values      Array of p values
 * @param num_points    Number of points
 * @param pa_values     [out] Array of P(accept) values
 * @return 0 on success, -1 on error
 */
int qc_oc_curve_double(int n1, int c1, int r1, int n2, int c2,
                       const double *p_values, int num_points,
                       double *pa_values);

/**
 * Find AOQL (Average Outgoing Quality Limit) for a single sampling plan.
 * Searches for max AOQ over p using golden-section search.
 *
 * AOQ(p) = p * Pa(p) * (N-n)/N  for rectifying inspection
 *
 * @param n         Sample size
 * @param c         Acceptance number
 * @param lot_size  N
 * @return AOQL (maximum AOQ)
 */
double qc_find_aoql(int n, int c, int lot_size);

/**
 * Find the indifference quality (p at Pa=0.50) for a single plan.
 *
 * @param n  Sample size
 * @param c  Acceptance number
 * @return p_50 (fraction defective giving Pa = 0.50)
 */
double qc_indifference_quality(int n, int c);

/* --- Switching Rules (ISO 2859, L5) ------------------------------------ */

/**
 * Determine whether switching from normal to tightened inspection is needed.
 * Rule: 2 out of 5 consecutive lots rejected on original inspection.
 *
 * @param lot_results   Array of recent lot results (most recent last)
 * @param num_results   Number of results to check (should be >= 5)
 * @return 1 if switch to tightened, 0 to stay at normal
 */
int qc_switching_normal_to_tightened(const qc_lot_result_t *lot_results,
                                     int num_results);

/**
 * Determine whether switching from tightened to normal is permitted.
 * Rule: 5 consecutive lots accepted on tightened inspection.
 *
 * @param lot_results   Recent lot results
 * @param num_results   Number of results
 * @return 1 if can switch to normal, 0 otherwise
 */
int qc_switching_tightened_to_normal(const qc_lot_result_t *lot_results,
                                     int num_results);

/* --- Variables Sampling (ISO 3951, L5, L8) ----------------------------- */

/**
 * Compute acceptance constant k for variables sampling (s-method).
 *
 * For a single specification limit:
 *   Q_U = (USL - X-bar) / s
 *   Q_L = (X-bar - LSL) / s
 *   Accept if Q >= k
 *
 * k is such that: P(Accept | p = AQL) = 1 - alpha
 * Based on non-central t-distribution approximation.
 *
 * @param n             Sample size
 * @param aql           AQL fraction
 * @param alpha         Producer's risk
 * @param usl           Upper spec (INFINITY if one-sided lower)
 * @param lsl           Lower spec (-INFINITY if one-sided upper)
 * @return k value, or -1 on error
 */
double qc_variables_k(int n, double aql, double alpha,
                      double usl, double lsl);

/* --- MIL-STD-1916 Zero Acceptance Number Plans (L5, L7 DoD) ------------- */

/**
 * Get MIL-STD-1916 sample size based on verification level and lot size.
 * "Zero acceptance number" plans: c = 0, variable n.
 *
 * Reference: MIL-STD-1916, "DoD Preferred Methods for Acceptance of Product"
 *
 * @param lot_size       Lot size
 * @param vl             Verification level (1-7, 1=most strict)
 * @param sample_size    [out] Required sample size n (c=0 implied)
 * @return 0 on success, -1 on error
 */
int qc_milstd1916_plan(int lot_size, int vl, int *sample_size);

#ifdef __cplusplus
}
#endif

#endif /* SAMPLING_PLANS_H */
