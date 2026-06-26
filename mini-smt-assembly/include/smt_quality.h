/**
 * smt_quality.h — SMT Quality Inspection, Defect Classification, and AOI
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Coverage:
 *   L1 Definitions: Solder joint defects (bridging, tombstoning, voiding,
 *                   insufficient solder, solder ball, head-in-pillow, opens,
 *                   cold joint, disturbed joint, lifted pad), inspection
 *                   methods (AOI, X-ray, SPI, manual, endoscope)
 *   L2 Core Concepts: Defect classification per IPC-A-610, accept/reject
 *                   criteria, inspection coverage strategies, false call
 *                   vs. escape rate trade-off, first article inspection (FAI)
 *   L3 Math Structures: Receiver Operating Characteristic (ROC) for AOI
 *                   sensitivity/specificity, binomial defect distribution,
 *                   Bayesian defect probability updating
 *   L4 Fundamental Laws: Pareto principle (80/20 rule for defects),
 *                   defect clustering models (negative binomial)
 *   L5 Algorithms: Defect Pareto analysis, AOI threshold optimization,
 *                   sampling plan design (ANSI/ASQ Z1.4), Neyman-Pearson
 *                   for AOI detection
 *   L6 Canonical Problems: Defect root cause analysis in SMT line,
 *                   AOI yield bridge from inspection to quality
 *
 * References:
 *   - IPC-A-610H, "Acceptability of Electronic Assemblies" (2020)
 *   - IPC-J-STD-001H, "Requirements for Soldered Electrical and
 *     Electronic Assemblies" (2020)
 *   - IPC-7095D, "Design and Assembly Process Implementation for BGAs" (2019)
 *   - IPC-A-600K, "Acceptability of Printed Boards" (2020)
 *   - ANSI/ASQ Z1.4-2008, "Sampling Procedures and Tables for
 *     Inspection by Attributes"
 */

#ifndef SMT_QUALITY_H
#define SMT_QUALITY_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include "smt_core.h"    /* IpcClass, SmdPackageType */

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L1: Defect Type Classification ──────────────────────────────── */

/** SMT defect categories per IPC-A-610H */
typedef enum {
    DEFECT_BRIDGING = 0,        /* Solder bridge between adjacent conductors */
    DEFECT_TOMBSTONING,          /* Component stands on one end (Manhattan effect) */
    DEFECT_VOIDING,              /* Gas pockets within solder joint */
    DEFECT_INSUFFICIENT_SOLDER,  /* Too little solder on joint */
    DEFECT_EXCESS_SOLDER,        /* Too much solder */
    DEFECT_SOLDER_BALL,          /* Isolated solder spheres */
    DEFECT_COLD_JOINT,           /* Incomplete reflow, grainy appearance */
    DEFECT_OPEN,                 /* No electrical connection formed */
    DEFECT_HEAD_IN_PILLOW,       /* BGA ball contacts paste but doesn't coalesce */
    DEFECT_NON_WETTING,          /* Solder does not adhere to surface */
    DEFECT_DEWETTING,            /* Solder recedes after initial wetting */
    DEFECT_SKEW,                 /* Component shifted from intended position */
    DEFECT_LIFTED_PAD,           /* Copper pad separated from PCB laminate */
    DEFECT_CRACKED_JOINT,        /* Mechanical crack in solder fillet */
    DEFECT_POPCORNING,           /* Moisture-induced package delamination */
    DEFECT_CONTAMINATION,        /* Foreign material on board */
    DEFECT_DAMAGED_COMPONENT,    /* Physical damage to component body */
    DEFECT_WRONG_COMPONENT,      /* Incorrect part placed */
    DEFECT_MISSING_COMPONENT,    /* No component on pad */
    DEFECT_REVERSED_POLARITY,    /* Component orientation reversed */
    DEFECT_COUNT
} SmtDefectType;

/** Defect severity classification */
typedef enum {
    SEVERITY_CRITICAL = 0,  /* Safety/reliability hazard, field failure */
    SEVERITY_MAJOR,          /* Functional failure, product return */
    SEVERITY_MINOR,          /* Cosmetic or non-functional, customer may notice */
    SEVERITY_INFO            /* Informational only, process indicator */
} DefectSeverity;

/** IPC-A-610 accept/reject disposition */
typedef enum {
    DISPOSITION_ACCEPT = 0,      /* Meets criteria for target class */
    DISPOSITION_PROCESS_IND = 1, /* Accept but indicates process needs adjustment */
    DISPOSITION_REJECT = 2       /* Does not meet criteria, repair/scrap */
} DefectDisposition;

/** Single SMT defect record (L1) */
typedef struct {
    SmtDefectType type;
    DefectSeverity severity;
    DefectDisposition disposition;
    char component_refdes[16];    /* Component reference designator */
    char location_description[128]; /* e.g., "U3 pin 14, bridging to R7 pad 1" */
    double measured_dimension_um; /* Relevant measurement (e.g., void diameter) */
    double limit_um;              /* Specification limit */
    SmtProcessStage origin_stage; /* Likely process stage where defect originated */
    IpcClass target_ipc_class;    /* Acceptance class for disposition */
} SmtDefect;

/** Aggregate defect statistics for a board or lot */
typedef struct {
    uint32_t defect_counts[DEFECT_COUNT]; /* Count per defect type */
    uint32_t total_defects;
    uint32_t boards_inspected;
    uint32_t joints_per_board;
    double dpmo;
    double pareto_cumulative[DEFECT_COUNT]; /* Cumulative % for Pareto */
    uint32_t top_defect_count;              /* Number of defect types in top N */
} SmtDefectStats;

/** AOI inspection parameters (L2 Core Concept) */
typedef struct {
    double sensitivity;            /* True positive rate (recall) [0,1] */
    double specificity;            /* True negative rate [0,1] */
    double false_call_rate;        /* False positive rate = 1 - specificity */
    double escape_rate;            /* False negative rate = 1 - sensitivity */
    double inspection_time_per_board_s; /* Cycle time */
    double pixel_resolution_um;    /* Camera resolution */
    uint32_t num_cameras;          /* Multi-angle / 3D cameras */
    bool supports_3d;              /* 3D solder paste / joint measurement */
    bool supports_color;           /* Color inspection capability */
} AoiSystemParams;

/** AOI inspection result per board */
typedef struct {
    uint32_t true_positives;       /* Actual defects correctly detected */
    uint32_t false_positives;      /* False calls (over-rejection) */
    uint32_t true_negatives;       /* Correctly identified as good */
    uint32_t false_negatives;      /* Missed defects (escapes) */
    uint32_t total_joints;         /* Joints inspected */
} AoiResult;

/** SPI (Solder Paste Inspection) parameters */
typedef struct {
    double height_accuracy_um;     /* Z-axis measurement accuracy */
    double volume_accuracy_pct;    /* Volume measurement accuracy */
    double xy_resolution_um;       /* Lateral resolution */
    double cycle_time_s;           /* Inspection time */
    bool detect_bridging;          /* Paste bridging detection */
    bool detect_insufficient;      /* Insufficient paste detection */
} SpiSystemParams;

/* ─── L5 API: Quality Engineering ────────────────────────────────── */

/**
 * Classify a defect according to IPC-A-610H acceptance criteria.
 * Returns the disposition (Accept/Process-Indicator/Reject) for
 * a given IPC class based on defect type and measured dimension.
 *
 * Reference: IPC-A-610H, Tables 8-1 through 8-xx.
 *
 * Complexity: O(1)
 */
DefectDisposition smt_classify_defect(SmtDefectType defect_type,
                                       IpcClass target_class,
                                       SmdPackageType package,
                                       double measured_um,
                                       double limit_um);

/**
 * Compute Pareto analysis on defect counts.
 * Sorts defect types by frequency descending and computes
 * cumulative percentage. Identifies "vital few" vs "trivial many".
 * The classic 80/20 rule: typically 20% of defect types account for
 * 80% of total defects.
 *
 * Reference: Juran & Godfrey, "Juran's Quality Handbook" (5th ed, 1999).
 *
 * Complexity: O(d log d) where d = DEFECT_COUNT.
 */
void smt_pareto_analysis(SmtDefectStats *stats);

/**
 * Compute the AOI Receiver Operating Characteristic (ROC) metrics.
 * Given AOI system parameters and ground truth, computes:
 *   TPR = TP / (TP + FN)   (sensitivity)
 *   FPR = FP / (FP + TN)   (fall-out)
 *   PPV = TP / (TP + FP)   (precision)
 *   NPV = TN / (TN + FN)   (negative predictive value)
 *
 * Reference: Fawcett, "ROC Analysis in Pattern Recognition",
 * Pattern Recognition Letters (2006).
 *
 * Complexity: O(1)
 */
void smt_aoi_roc_metrics(const AoiResult *result,
                          double *tpr, double *fpr,
                          double *ppv, double *npv);

/**
 * Compute the F1 score (harmonic mean of precision and recall)
 * for AOI system evaluation.
 * F1 = 2 · (Precision · Recall) / (Precision + Recall)
 *
 * Complexity: O(1)
 */
double smt_aoi_f1_score(double sensitivity, double precision);

/**
 * Calculate the cost-optimal AOI detection threshold.
 * Balances false-call cost (operator verification time) vs.
 * escape cost (field failure, rework).
 * Optimal: λ = (C_escape / C_false_call)
 * Threshold T* minimizes total cost = λ·FN + FP.
 *
 * Reference: Neyman-Pearson lemma applied to AOI economics.
 *
 * Complexity: O(1)
 */
double smt_aoi_optimal_threshold(double cost_per_escape,
                                  double cost_per_false_call,
                                  double prevalence);

/**
 * Compute acceptable quality level (AQL) sampling plan metrics.
 * Per ANSI/ASQ Z1.4, for given lot size and inspection level.
 * Returns: sample_size, accept_number, reject_number.
 * Uses normal approximation: n = (Z_α/(2·E))² · p(1-p)
 *
 * Reference: ANSI/ASQ Z1.4-2008; ISO 2859-1:1999.
 *
 * Complexity: O(1)
 */
void smt_aql_sampling_plan(double lot_size_percent, double aql_pct,
                            double inspection_strictness,
                            uint32_t *sample_size,
                            uint32_t *accept_number,
                            uint32_t *reject_number);

/**
 * Estimate void percentage using area ratio computation.
 * IPC-A-610H: Class 3 BGA voids ≤ 15% per joint (≤ 25% for Class 1/2).
 * void_pct = (sum of void_areas / joint_area) × 100
 *
 * Reference: IPC-7095D §6.2; IPC-A-610H §8.3.12.
 *
 * Complexity: O(1)
 */
double smt_void_percentage(double total_void_area_um2,
                            double joint_area_um2);

/**
 * Compute defect clustering probability using negative binomial.
 * SMT defects often cluster rather than appearing randomly.
 * P(k) = C(r+k-1,k) · p^r · (1-p)^k
 * where r is the clustering parameter (small r = more clustering).
 *
 * Reference: Friedman et al., "Defect Clustering in IC Manufacture",
 * IEEE Trans. Semiconductor Manufacturing (1997).
 *
 * Complexity: O(1)
 */
double smt_defect_clustering_probability(uint32_t k_defects,
                                          double mean_defects,
                                          double clustering_param);

/**
 * Process capability ratio Cp for a quality characteristic.
 * Cp = (USL - LSL) / (6σ)
 * Standard thresholds: Cp ≥ 1.33 acceptable, ≥ 1.67 good, ≥ 2.0 excellent.
 *
 * Complexity: O(1)
 */
double smt_quality_cp(double usl, double lsl, double sigma);

/**
 * Compute escaped defect probability through inspection.
 * P(escape) = (1 - sensitivity) · defect_probability
 * where sensitivity = TPR of the inspection system.
 *
 * Reference: IPC-9261A, "In-Service DPMO and Yield Estimation" (2018).
 *
 * Complexity: O(1)
 */
double smt_escape_probability(double defect_rate, double sensitivity);

/**
 * Estimate total inspection time for a batch.
 * Used for planning AOI and SPI resources.
 * T_total = N_boards · (T_inspection_per_board + T_handling)
 *
 * Complexity: O(1)
 */
double smt_inspection_cycle_time(uint32_t num_boards,
                                  double inspection_time_per_board_s,
                                  double handling_time_per_board_s);

#endif /* SMT_QUALITY_H */
