/**
 * quality_control.h — Core Quality Control Definitions for Electronics Manufacturing
 *
 * Covers L1 (Definitions), L2 (Core Concepts), L4 (Fundamental Laws)
 *
 * References:
 *   - Montgomery, "Introduction to Statistical Quality Control" (2020, 8th ed.)
 *   - Juran & Godfrey, "Juran's Quality Handbook" (1999, 5th ed.)
 *   - ISO 2859-1:1999, "Sampling procedures for inspection by attributes"
 *   - ISO 3951-1:2013, "Sampling procedures for inspection by variables"
 *   - ANSI/ASQ Z1.4-2008, "Sampling Procedures and Tables"
 *   - AIAG, "Measurement Systems Analysis" (MSA 4th ed., 2010)
 *   - IPC-A-610, "Acceptability of Electronic Assemblies"
 *   - JEDEC JESD16-A, "Assessment of Average Outgoing Quality Levels"
 *
 * Key definitions:
 *   Quality     = Degree to which a set of inherent characteristics fulfills requirements
 *   Defect      = Non-fulfillment of a requirement related to an intended use
 *   DPMO        = Defects Per Million Opportunities
 *   Yield       = proportion of conforming units
 *   Cp, Cpk     = Process Capability indices (potential / actual)
 *   Pp, Ppk     = Process Performance indices
 *   AQL         = Acceptable Quality Level (alpha = Producer's Risk)
 *   LTPD        = Lot Tolerance Percent Defective (beta = Consumer's Risk)
 *   OC Curve    = Operating Characteristic: P(accept | p)
 *   AOQ         = Average Outgoing Quality
 *   ATI         = Average Total Inspection
 *   GR&R        = Gage Repeatability and Reproducibility
 */

#ifndef QUALITY_CONTROL_H
#define QUALITY_CONTROL_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- L1: Core Quality Types and Enumerations --------------------------- */

/** Quality characteristic type */
typedef enum {
    QC_CHAR_VARIABLE = 0,   /* Continuous measurement (length, voltage, weight) */
    QC_CHAR_ATTRIBUTE,      /* Discrete count (defects, nonconforming units) */
    QC_CHAR_ORDINAL         /* Ordered categories */
} qc_char_type_t;

/** Defect classification (per IPC-A-610 / MIL-STD-883) */
typedef enum {
    QC_DEFECT_CRITICAL = 0,  /* Safety hazard or renders product unusable */
    QC_DEFECT_MAJOR,         /* Reduces usability or life noticeably */
    QC_DEFECT_MINOR,         /* Does not materially reduce usability */
    QC_DEFECT_COSMETIC       /* Appearance only, no functional impact */
} qc_defect_class_t;

/** Sampling plan type */
typedef enum {
    QC_SAMPLE_SINGLE = 0,    /* One sample of size n, accept if c or fewer defects */
    QC_SAMPLE_DOUBLE,        /* Two stages, reduced average sampling */
    QC_SAMPLE_MULTIPLE,      /* Multiple stages (typically 7) */
    QC_SAMPLE_SEQUENTIAL,    /* After each item inspected, decide accept/reject/continue */
    QC_SAMPLE_CONTINUOUS     /* CSP-1, CSP-2, CSP-3 plans for moving stream */
} qc_sample_type_t;

/** Control chart type subset */
typedef enum {
    QC_CHART_XBAR = 0,       /* X-bar: subgroup means */
    QC_CHART_R,              /* R: subgroup ranges */
    QC_CHART_S,              /* S: subgroup standard deviations */
    QC_CHART_INDIVIDUALS,    /* X: individual measurements */
    QC_CHART_MR,             /* MR: moving range */
    QC_CHART_P,              /* p: fraction nonconforming */
    QC_CHART_NP,             /* np: number nonconforming */
    QC_CHART_C,              /* c: count of nonconformities */
    QC_CHART_U,              /* u: nonconformities per unit */
    QC_CHART_CUSUM,          /* Cumulative sum chart */
    QC_CHART_EWMA,           /* Exponentially weighted moving average */
    QC_CHART_COUNT
} qc_chart_type_t;

/** Western Electric / Nelson control chart rules */
typedef enum {
    QC_RULE_ONE_POINT_BEYOND_3SIGMA = 0,   /* Rule 1: 1 point > 3sigma */
    QC_RULE_TWO_OF_THREE_BEYOND_2SIGMA,    /* Rule 2: 2/3 consecutive > 2sigma same side */
    QC_RULE_FOUR_OF_FIVE_BEYOND_1SIGMA,    /* Rule 3: 4/5 consecutive > 1sigma same side */
    QC_RULE_EIGHT_CONSECUTIVE_SAME_SIDE,   /* Rule 4: 8 consecutive on same side of CL */
    QC_RULE_SIX_TRENDING,                  /* Rule 5: 6 consecutive increasing/decreasing */
    QC_RULE_FOURTEEN_ALTERNATING,          /* Rule 6: 14 consecutive alternating up/down */
    QC_RULE_FIFTEEN_WITHIN_1SIGMA,         /* Rule 7: 15 consecutive within +-1sigma */
    QC_RULE_EIGHT_BEYOND_1SIGMA_EITHER,    /* Rule 8: 8 consecutive beyond +-1sigma either side */
    QC_RULE_COUNT
} qc_rule_type_t;

/** Gage R&R study type */
typedef enum {
    QC_GRR_CROSSED = 0,      /* Parts x Operators x Replicates, all operators measure all parts */
    QC_GRR_NESTED,           /* Operators nested within parts (destructive testing) */
    QC_GRR_EXPANDED          /* Additional factors: lab, fixture, day */
} qc_grr_type_t;

/** Process stability state */
typedef enum {
    QC_STABLE = 0,           /* In statistical control */
    QC_UNSTABLE_MEAN_SHIFT,  /* Mean has shifted */
    QC_UNSTABLE_VAR_INCREASE,/* Variance has increased */
    QC_UNSTABLE_TREND,       /* Monotonic trend */
    QC_UNSTABLE_CYCLIC,      /* Periodic pattern */
    QC_UNSTABLE_STRATIFICATION /* Reduced within-subgroup variation */
} qc_stability_state_t;

/* --- L1: Core Data Structures ------------------------------------------ */

/** A single quality characteristic measurement */
typedef struct {
    double value;              /* Measured value */
    double usl;                /* Upper specification limit */
    double lsl;                /* Lower specification limit */
    double target;             /* Target (nominal) value */
    const char *name;          /* Characteristic name (e.g. "Solder joint height") */
    qc_char_type_t char_type;  /* Variable or attribute */
    int is_within_spec;        /* 1 if LSL <= value <= USL, 0 otherwise */
} qc_measurement_t;

/** A defect record */
typedef struct {
    const char *defect_code;   /* e.g., "SJ-001" for solder joint defect */
    const char *description;   /* e.g., "Insufficient solder" */
    qc_defect_class_t severity;
    const char *location;      /* PCB reference designator */
    const char *process_step;  /* e.g., "Wave soldering", "Pick-and-place" */
    int quantity_found;
    double dpmo;               /* Defects per million opportunities */
} qc_defect_record_t;

/** Process capability indices (L1 + L3 mathematical structure) */
typedef struct {
    double cp;                 /* Cp = (USL-LSL)/(6*sigma_within) -- potential */
    double cpk;                /* Cpk = min((USL-mu)/(3*sigma), (mu-LSL)/(3*sigma)) -- actual */
    double pp;                 /* Pp = (USL-LSL)/(6*sigma_overall) -- performance potential */
    double ppk;                /* Ppk = min((USL-mu)/(3*sigma_overall), ...) -- actual performance */
    double cpm;                /* Taguchi Cpm = (USL-LSL)/(6*sqrt(sigma^2+(mu-T)^2)) */
    double mu;                 /* Process mean */
    double sigma_within;       /* Within-subgroup sigma estimate (R-bar/d2 or S-bar/c4) */
    double sigma_overall;      /* Overall (long-term) sigma estimate */
    double sigma_target;       /* Maximum allowable sigma per spec */
    double usl;                /* Upper spec limit */
    double lsl;                /* Lower spec limit */
    double target;             /* Nominal target */
    int    is_capable;         /* Cpk >= capability threshold (typically 1.33) */
    double ppm_defective;      /* Estimated defective ppm */
    double expected_yield;     /* Proportion within spec */
    double z_bench;            /* Z-bench (sigma level) = 3*Cpk */
} qc_capability_t;

/**
 * Acceptance sampling plan parameters (L1 + L4: Dodge-Romig theory)
 *
 * Key relationships:
 *   alpha = P(reject | p = AQL)     = Producer's Risk  (Type I error)
 *   beta  = P(accept | p = LTPD)    = Consumer's Risk   (Type II error)
 */
typedef struct {
    qc_sample_type_t plan_type;
    int    lot_size;          /* N: number of items in the lot */
    int    sample_size_n1;    /* n1: first-stage sample size */
    int    sample_size_n2;    /* n2: second-stage sample size (double plans) */
    int    accept_num_c1;     /* Ac1: first-stage acceptance number */
    int    reject_num_r1;     /* Re1: first-stage rejection number */
    int    accept_num_c2;     /* Ac2: combined acceptance number */
    double aql;               /* Acceptable Quality Level (fraction defective) */
    double ltpd;              /* Lot Tolerance Percent Defective */
    double alpha;             /* Producer's risk (default 0.05) */
    double beta;              /* Consumer's risk (default 0.10) */
    int    inspection_level;  /* ISO 2859: I, II, III (general) or S1-S4 (special) */
    int    tightened;         /* 0=normal, 1=tightened, 2=reduced inspection */
    double aoql;              /* Average Outgoing Quality Limit */
    double ati;               /* Average Total Inspection */
} qc_sampling_plan_t;

/** Lot inspection result */
typedef struct {
    int    lot_id;
    int    lot_size;
    int    sample_size;
    int    defectives_found;
    int    accept;            /* 1=accepted, 0=rejected */
    double prob_acceptance;   /* Probability of acceptance at this quality level */
    double aoq;               /* Average Outgoing Quality after rectification */
    double actual_quality;    /* Estimated lot fraction defective */
} qc_lot_result_t;

/** Control chart subgroup data */
typedef struct {
    int    subgroup_index;
    int    subgroup_size;     /* n: number of measurements in subgroup */
    double *measurements;     /* Array of size subgroup_size */
    double xbar;              /* Subgroup mean */
    double range;             /* Subgroup range (max - min) */
    double stddev;            /* Subgroup standard deviation */
    double median;            /* Subgroup median */
} qc_subgroup_t;

/**
 * Full control chart structure (L2 Core Concept)
 *
 * Shewhart model:  x ~ N(mu, sigma^2/n),  CL = mu,  UCL/LCL = mu +- 3*sigma/sqrt(n)
 */
typedef struct {
    qc_chart_type_t chart_type;
    const char *characteristic_name;
    int    num_subgroups;
    int    max_subgroups;
    qc_subgroup_t *subgroups;    /* Dynamic array of subgroups */
    double grand_mean;           /* X-double-bar: overall mean of subgroup means */
    double grand_range;          /* R-bar: average of subgroup ranges */
    double grand_stddev;         /* S-bar: average of subgroup standard deviations */
    double cl;                   /* Center line */
    double ucl;                  /* Upper control limit */
    double lcl;                  /* Lower control limit */
    double ucl_warning;          /* Upper warning limit (+-2sigma) */
    double lcl_warning;          /* Lower warning limit (+-2sigma) */
    double sigma_estimate;       /* Estimated process sigma */
    int    violations[QC_RULE_COUNT]; /* Count of each rule violation */
    int    total_out_of_control;
    int    is_stable;
    qc_stability_state_t stability;
} qc_control_chart_t;

/** Measurement System Analysis (Gage R&R) results (L7 Application) */
typedef struct {
    double total_variance;
    double ev;                   /* Equipment variation = Repeatability */
    double av;                   /* Appraiser variation = Reproducibility */
    double pv;                   /* Part-to-part variation */
    double iv;                   /* Interaction (operator x part) */
    double grr_pct_tolerance;    /* %GR&R of tolerance */
    double grr_pct_total;        /* %GR&R of total variation */
    double ndc;                  /* Number of distinct categories */
    int    is_acceptable;        /* 1 if GR&R <= 10% (or 30% depending on criteria) */
    double ev_pct;
    double av_pct;
    double pv_pct;
} qc_grr_result_t;

/** Six Sigma project metrics (L7 Application) */
typedef struct {
    double dpmo;                 /* Defects per million opportunities */
    double sigma_level;          /* Process sigma (Z-bench + 1.5 shift) */
    double first_pass_yield;     /* Y_FP */
    double rolled_throughput;    /* Y_RT = product of Y_FPi */
    double copq;                 /* Cost of poor quality (% of revenue) */
    int    num_defects;
    int    num_opportunities;
    int    num_units;
} qc_sixsigma_metrics_t;

/** Pareto analysis structure (L2 concept) */
typedef struct {
    const char *category_name;
    int    count;
    double cumulative_pct;
    int    is_vital_few;         /* In top ~20% contributing ~80% */
} qc_pareto_item_t;

/* --- Internal Math Utilities (shared across compilation units) ---------- */

/**
 * Normal CDF (Phi function).
 * Abramowitz-Stegun approximation, accurate to ~7.5e-8.
 */
double normcdf(double x);

/**
 * Inverse Normal CDF (Phi^{-1}).
 * Abramowitz-Stegun Algorithm AS 241, accurate to ~1.5e-9.
 */
double normsinv(double p);

/* --- L4: Fundamental Quality Laws (function prototypes) ---------------- */

/**
 * Shewhart Control Limits (L4.1):
 *   For X-bar chart (known sigma): UCL/LCL = mu +- 3*sigma/sqrt(n)
 *   For X-bar chart (unknown sigma, using R): UCL/LCL = X-double-bar +- A2*R-bar
 *   where A2 = 3/(d2*sqrt(n))
 *
 * Reference: Shewhart (1931), "Economic Control of Quality"
 *
 * @param grand_mean  X-double-bar
 * @param sigma       Known process sigma (use 0 for unknown)
 * @param range_bar   R-bar (used when sigma=0)
 * @param n           Subgroup size
 * @param cl          [out] Center line
 * @param ucl         [out] Upper control limit
 * @param lcl         [out] Lower control limit
 */
void qc_shewhart_control_limits(double grand_mean, double sigma,
                                double range_bar, int n,
                                double *cl, double *ucl, double *lcl);

/**
 * Process Capability Cp (L4.2):
 *   Cp = (USL - LSL) / (6*sigma)
 *
 * Measures potential capability: spread of process relative to spec width.
 * Cp >= 1.33 conventionally "capable"; Cp >= 1.67 "excellent".
 * Assumes process centered at target. For off-center use Cpk.
 *
 * @param usl          Upper specification limit
 * @param lsl          Lower specification limit
 * @param sigma_within Within-subgroup sigma estimate
 * @return Cp index (>= 0)
 */
double qc_cp(double usl, double lsl, double sigma_within);

/**
 * Process Capability Cpk (L4.3):
 *   Cpk = min((USL - mu)/(3*sigma), (mu - LSL)/(3*sigma))
 *
 * Accounts for process centering. Cpk <= Cp always.
 * Cpk = Cp when mu = (USL+LSL)/2.
 *
 * @param mu           Process mean
 * @param usl          Upper specification limit
 * @param lsl          Lower specification limit
 * @param sigma_within Within-subgroup sigma estimate
 * @return Cpk index
 */
double qc_cpk(double mu, double usl, double lsl, double sigma_within);

/**
 * Process Performance Pp/Ppk (L4.4):
 *   Pp  = (USL-LSL)/(6*sigma_overall)  -- long-term potential
 *   Ppk = min((USL-mu)/(3*sigma_overall), (mu-LSL)/(3*sigma_overall)) -- long-term actual
 *
 * Difference from Cp/Cpk: uses overall sigma (total) instead of within-subgroup sigma.
 * Automotive (AIAG): Pp >= 1.67, Ppk >= 1.33
 *
 * @param mu             Process mean
 * @param usl            Upper spec limit
 * @param lsl            Lower spec limit
 * @param sigma_overall  Total (long-term) sigma
 * @param pp             [out] Pp index
 * @param ppk            [out] Ppk index
 */
void qc_pp_ppk(double mu, double usl, double lsl, double sigma_overall,
               double *pp, double *ppk);

/**
 * Taguchi Cpm (L4.5):
 *   Cpm = (USL - LSL) / (6 * sqrt(sigma^2 + (mu - T)^2))
 *
 * Penalizes deviation from target value T, not just spec limits.
 * Used when being on-target matters as much as being in-spec.
 *
 * @param mu    Process mean
 * @param usl   Upper spec limit
 * @param lsl   Lower spec limit
 * @param sigma Standard deviation
 * @param T     Target (nominal) value
 * @return Cpm index (>= 0)
 */
double qc_cpm(double mu, double usl, double lsl, double sigma, double T);

/**
 * OC Curve - Probability of Acceptance (L4.6):
 *   For single sampling plan (n, c):
 *   P_a(p) = sum_{i=0}^{c} C(n,i) * p^i * (1-p)^(n-i)
 *
 * Uses binomial distribution (hypergeometric or Poisson approximation
 * for large N/n ratios).
 *
 * @param n           Sample size
 * @param c           Acceptance number
 * @param p           True lot fraction defective
 * @param method      0=Binomial, 1=Poisson approx, 2=Hypergeometric (needs N)
 * @param lot_size    N for hypergeometric (ignored if method!=2)
 * @return P_accept in [0,1]
 */
double qc_oc_curve(int n, int c, double p, int method, int lot_size);

/**
 * Average Outgoing Quality (AOQ) (L4.7, Dodge-Romig):
 *   AOQ(p) ~ p * P_a(p) * (N-n)/N  for rectifying inspection
 *
 * AOQL = max_p AOQ(p) is the worst-case outgoing quality.
 *
 * @param n         Sample size
 * @param c         Acceptance number
 * @param lot_size  N
 * @param p         Fraction defective
 * @return AOQ in [0,1]
 */
double qc_aoq(int n, int c, int lot_size, double p);

/**
 * Average Total Inspection (ATI) (L4.8, Dodge-Romig):
 *   ATI = n + (1 - P_a(p)) * (N - n)  for rectifying single sampling
 *
 * @param n         Sample size
 * @param c         Acceptance number
 * @param lot_size  N
 * @param p         True fraction defective
 * @return ATI in [n, N]
 */
double qc_ati(int n, int c, int lot_size, double p);

/**
 * DPMO -> Sigma Level conversion (L4.9):
 *   Z_bench = Phi^{-1}(1 - DPMO/10^6)
 *   Sigma Level = Z_bench + 1.5  (standard 1.5sigma shift assumption)
 *
 * Reference: Motorola Six Sigma methodology
 *
 * @param dpmo  Defects per million opportunities
 * @return Sigma level (with 1.5sigma shift)
 */
double qc_dpmo_to_sigma(double dpmo);

/**
 * Sigma Level -> DPMO conversion (L4.9 inverse):
 *
 * @param sigma_level  Process sigma (with 1.5sigma shift)
 * @return DPMO
 */
double qc_sigma_to_dpmo(double sigma_level);

/**
 * Yield calculation (L4.10):
 *   Y = Phi((USL-mu)/sigma) - Phi((LSL-mu)/sigma)
 *
 * Also returns ppm defective = (1-Y) * 10^6
 *
 * @param mu            Process mean
 * @param sigma         Overall process sigma
 * @param usl           Upper spec
 * @param lsl           Lower spec
 * @param ppm_defective [out] Estimated PPM defective
 * @return Yield in [0,1]
 */
double qc_yield_normal(double mu, double sigma, double usl, double lsl,
                       double *ppm_defective);

/**
 * Rolled Throughput Yield (L4.11):
 *   Y_RT = product_{i=1}^{k} Y_FPi
 *
 * Accounts for hidden factory: defects found and fixed before final test.
 *
 * @param yields  Array of k first-pass yields
 * @param k       Number of process steps
 * @return Y_RT in [0,1]
 */
double qc_rolled_throughput_yield(const double *yields, int k);

/* --- L2: Process Limits and Constants ---------------------------------- */

/** d2 factors for estimating sigma from R-bar (subgroup sizes 2..25) */
extern const double QC_D2[26];

/** c4 factors for estimating sigma from S-bar (subgroup sizes 2..25) */
extern const double QC_C4[26];

/** A2 factors for X-bar chart control limits using R-bar: A2 = 3/(d2*sqrt(n)) */
extern const double QC_A2[26];

/** D3, D4 factors for R chart control limits */
extern const double QC_D3[26];
extern const double QC_D4[26];

/** B3, B4 factors for S chart control limits */
extern const double QC_B3[26];
extern const double QC_B4[26];

/**
 * Get d2 factor for subgroup size n (2 <= n <= 25).
 * d2 = E[R]/sigma: relates mean range to population sigma for normal data.
 */
double qc_d2(int n);

/**
 * Get c4 factor for subgroup size n (2 <= n <= 25).
 * c4 = E[S]/sigma: bias correction for sample standard deviation.
 */
double qc_c4(int n);

/* --- Western Electric Rule Detection (L2) ------------------------------- */

/**
 * Apply all Western Electric / Nelson rules to a control chart.
 * Updates chart->violations[] and chart->total_out_of_control.
 *
 * @param chart  Populated control chart with subgroups and control limits
 * @return Number of distinct violations found
 */
int qc_apply_western_electric_rules(qc_control_chart_t *chart);

/**
 * Test a single rule on one subgroup within chart context.
 *
 * @param chart     Control chart
 * @param rule      Which rule to test
 * @param subgroup_index  Index of latest subgroup
 * @return 1 if rule triggered, 0 otherwise
 */
int qc_test_rule(qc_control_chart_t *chart, qc_rule_type_t rule,
                 int subgroup_index);

#ifdef __cplusplus
}
#endif

#endif /* QUALITY_CONTROL_H */
