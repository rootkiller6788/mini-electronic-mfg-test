/**
 * smt_quality.c — SMT Quality Inspection and Defect Analysis
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Points Implemented:
 *   L1: Defect type classification per IPC-A-610H, defect severity,
 *       IPC class-based accept/reject criteria
 *   L2: Pareto analysis (80/20 rule), defect origin stage mapping
 *   L3: ROC curve metrics for AOI, F1 score
 *   L5: AOI threshold optimization via cost function, AQL sampling
 *       plan design (ANSI/ASQ Z1.4), void percentage calculations
 *   L6: Escaped defect probability through multi-stage inspection
 *   L7: Inspection cycle time estimation for production planning
 *   L8: Defect clustering probability (negative binomial model)
 *
 * References:
 *   - IPC-A-610H, "Acceptability of Electronic Assemblies" (2020)
 *   - ANSI/ASQ Z1.4-2008, "Sampling Procedures for Inspection"
 *   - Juran & Godfrey, "Juran's Quality Handbook" (5th ed, 1999)
 *   - Fawcett, "ROC Analysis", Pattern Recognition Letters (2006)
 *   - Friedman et al., "Defect Clustering in IC Manufacture",
 *     IEEE Trans. Semi. Mfg. (1997)
 */

#include "smt_quality.h"
#include <string.h>

/* ─── L1: Defect Classification ───────────────────────────────────── */

/**
 * smt_classify_defect — Determine accept/reject per IPC-A-610H.
 *
 * IPC-A-610H defines three product classes with increasingly
 * stringent acceptance criteria:
 *   Class 1 (General): cosmetic defects tolerated if functional
 *   Class 2 (Dedicated Service): reliable, extended life
 *   Class 3 (High Performance): no compromise, continuous operation
 *
 * Each defect type has class-specific limits.
 *
 * Reference: IPC-A-610H, Tables 8-1 to 8-120.
 */
DefectDisposition smt_classify_defect(SmtDefectType defect_type,
                                       IpcClass target_class,
                                       SmdPackageType package,
                                       double measured_um,
                                       double limit_um)
{
    (void)package;

    switch (defect_type) {
    case DEFECT_BRIDGING:
        /* Bridging is NEVER acceptable for any class */
        return DISPOSITION_REJECT;

    case DEFECT_TOMBSTONING:
        /* Tombstoned component = open circuit = defect */
        return DISPOSITION_REJECT;

    case DEFECT_OPEN:
        /* Open circuit always rejected */
        return DISPOSITION_REJECT;

    case DEFECT_HEAD_IN_PILLOW:
        /* HIP: BGA ball fails to wet paste. Always reject. */
        return DISPOSITION_REJECT;

    case DEFECT_COLD_JOINT:
        /* Cold joint: incomplete reflow. Reject all classes. */
        return DISPOSITION_REJECT;

    case DEFECT_CRACKED_JOINT:
        /* Any crack in solder fillet = reject */
        return DISPOSITION_REJECT;

    case DEFECT_NON_WETTING:
        /* Non-wetting: reject for all classes */
        return DISPOSITION_REJECT;

    case DEFECT_SKEW:
        /* Lateral component offset.
         * Class 1: ≤ 50% of termination width off pad
         * Class 2: ≤ 25%
         * Class 3: ≤ 25%, with minimum side overhang (per IPC-A-610H §8.3.2) */
        if (target_class == IPC_CLASS_1) {
            return (measured_um < limit_um * 0.5)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        }
        return (measured_um < limit_um * 0.25)
               ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;

    case DEFECT_INSUFFICIENT_SOLDER:
        /* Solder fillet height / area insufficient.
         * Class 1: minimum 50% fillet height
         * Class 2: minimum 75%
         * Class 3: minimum 75% with tighter tolerances */
        if (target_class == IPC_CLASS_1) {
            return (measured_um >= limit_um * 0.5)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        }
        return (measured_um >= limit_um * 0.75)
               ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;

    case DEFECT_EXCESS_SOLDER:
        /* Excess solder: acceptable if no bridging, no violation of
         * lead protrusion limits.
         * Class 1: generous limit
         * Class 2/3: tighter limit */
        if (target_class == IPC_CLASS_1) {
            return (measured_um <= limit_um * 1.5)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        }
        return (measured_um <= limit_um)
               ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;

    case DEFECT_VOIDING:
        /* Voids in solder joint (most critical for BGA and QFN).
         * Class 1: ≤30% void area per joint (IPC-A-610H §8.3.12)
         * Class 2: ≤25% (or ≤30% with process control)
         * Class 3: ≤15% (or ≤20% with justification)
         * Here measured_um = void area %, limit_um = threshold % */
        if (target_class == IPC_CLASS_3) {
            return (measured_um <= 15.0)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        } else if (target_class == IPC_CLASS_2) {
            return (measured_um <= 25.0)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        }
        /* Class 1: up to 30% */
        return (measured_um <= 30.0)
               ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;

    case DEFECT_SOLDER_BALL:
        /* Solder balls: acceptability depends on size and encapsulation.
         * If not encapsulated and >0.13mm, reject for all classes.
         * Encapsulated balls ≤0.25mm OK for Class 2. */
        if (target_class == IPC_CLASS_1) {
            return (measured_um <= 200.0)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        } else if (target_class == IPC_CLASS_2) {
            return (measured_um <= 150.0)
                   ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;
        }
        return (measured_um <= 100.0)
               ? DISPOSITION_ACCEPT : DISPOSITION_REJECT;

    case DEFECT_DEWETTING:
        /* Dewetting. Class 1: allowed if functional.
         * Class 2: limited to 5% of joint area.
         * Class 3: not allowed. */
        if (target_class == IPC_CLASS_3) return DISPOSITION_REJECT;
        return (measured_um <= 5.0)
               ? DISPOSITION_PROCESS_IND : DISPOSITION_REJECT;

    case DEFECT_LIFTED_PAD:
        /* Lifted pad: reject if functional impact. Process-indicator
         * if cosmetic only on non-functional pad. */
        return DISPOSITION_REJECT;

    case DEFECT_POPCORNING:
        /* Package delamination: reject always */
        return DISPOSITION_REJECT;

    case DEFECT_CONTAMINATION:
        /* Foreign material. Class 1: functional only.
         * Class 2/3: clean per IPC-TM-650.
         * Process indicator for organic residue. */
        return DISPOSITION_PROCESS_IND;

    case DEFECT_DAMAGED_COMPONENT:
        /* Physical damage: reject if body cracked.
         * Chip-outs on ceramic body: ≤ specified size may accept. */
        return DISPOSITION_REJECT;

    case DEFECT_WRONG_COMPONENT:
        /* Wrong part number placed: always reject */
        return DISPOSITION_REJECT;

    case DEFECT_MISSING_COMPONENT:
        /* Missing component: always reject */
        return DISPOSITION_REJECT;

    case DEFECT_REVERSED_POLARITY:
        /* Polarity reversal: reject all classes */
        return DISPOSITION_REJECT;

    default:
        return DISPOSITION_REJECT;
    }
}

/* ─── L2: Pareto Analysis ──────────────────────────────────────────── */

/**
 * smt_pareto_analysis — Perform Pareto (80/20) defect analysis.
 *
 * Uses a running sort and cumulative sum to identify the "vital few"
 * defect types responsible for the majority of quality losses.
 *
 * Algorithm:
 *   1. Sort defect_types by count descending
 *   2. Compute cumulative percentages
 *   3. Identify cutoff where cumulative ≥ 80%
 *
 * The 80/20 Pareto principle (Vilfredo Pareto, 1896; applied to quality
 * by J. M. Juran, 1941) states that roughly 80% of effects come from
 * 20% of causes. In SMT, this translates to:
 *   - 20% of defect types cause 80% of total defects
 *   → Focus corrective action on the "vital few"
 *
 * Reference: Juran (1999); Koch, "The 80/20 Principle" (1997).
 */
void smt_pareto_analysis(SmtDefectStats *stats)
{
    struct { SmtDefectType type; uint32_t count; } sorted[DEFECT_COUNT];
    uint32_t i, j;
    uint32_t total;
    uint32_t cumulative;
    uint32_t top_count;

    if (stats == NULL) return;

    /* Copy to sortable structure */
    for (i = 0; i < DEFECT_COUNT; i++) {
        sorted[i].type = (SmtDefectType)i;
        sorted[i].count = stats->defect_counts[i];
    }

    /* Selection sort descending by count */
    for (i = 0; i < DEFECT_COUNT - 1; i++) {
        uint32_t max_idx = i;
        uint32_t max_count = sorted[i].count;
        for (j = i + 1; j < DEFECT_COUNT; j++) {
            if (sorted[j].count > max_count) {
                max_count = sorted[j].count;
                max_idx = j;
            }
        }
        if (max_idx != i) {
            SmtDefectType tmp_type = sorted[i].type;
            uint32_t tmp_count = sorted[i].count;
            sorted[i].type = sorted[max_idx].type;
            sorted[i].count = sorted[max_idx].count;
            sorted[max_idx].type = tmp_type;
            sorted[max_idx].count = tmp_count;
        }
    }

    total = stats->total_defects;
    cumulative = 0;
    top_count = 0;

    /* Clear cumulative array */
    for (i = 0; i < DEFECT_COUNT; i++) {
        stats->pareto_cumulative[i] = 0.0;
    }

    /* Compute cumulative percentages */
    for (i = 0; i < DEFECT_COUNT; i++) {
        if (sorted[i].count == 0) continue;
        cumulative += sorted[i].count;
        if (total > 0) {
            stats->pareto_cumulative[i] = (double)cumulative * 100.0 / (double)total;
        }
        /* Count how many defect types make up top N */
        if (cumulative * 100 <= total * 80) {
            /* Within 80%-of-total threshold */
            top_count = i + 1;
        }
    }

    stats->top_defect_count = top_count;
}

/* ─── L3: AOI ROC Metrics ──────────────────────────────────────────── */

void smt_aoi_roc_metrics(const AoiResult *result,
                          double *tpr, double *fpr,
                          double *ppv, double *npv)
{
    double tp, fp, tn, fn;

    if (result == NULL) {
        if (tpr) *tpr = 0.0;
        if (fpr) *fpr = 0.0;
        if (ppv) *ppv = 0.0;
        if (npv) *npv = 0.0;
        return;
    }

    tp = (double)result->true_positives;
    fp = (double)result->false_positives;
    tn = (double)result->true_negatives;
    fn = (double)result->false_negatives;

    /* TPR = Sensitivity = TP / (TP + FN) */
    if (tpr) {
        if (tp + fn > 0.0)
            *tpr = tp / (tp + fn);
        else
            *tpr = 0.0;
    }

    /* FPR = Fall-out = FP / (FP + TN) */
    if (fpr) {
        if (fp + tn > 0.0)
            *fpr = fp / (fp + tn);
        else
            *fpr = 0.0;
    }

    /* PPV = Precision = TP / (TP + FP) */
    if (ppv) {
        if (tp + fp > 0.0)
            *ppv = tp / (tp + fp);
        else
            *ppv = 0.0;
    }

    /* NPV = Negative Predictive Value = TN / (TN + FN) */
    if (npv) {
        if (tn + fn > 0.0)
            *npv = tn / (tn + fn);
        else
            *npv = 0.0;
    }
}

/* ─── L5: F1 Score for AOI ─────────────────────────────────────────── */

double smt_aoi_f1_score(double sensitivity, double precision)
{
    double denom;

    if (sensitivity <= 0.0 && precision <= 0.0) return 0.0;

    denom = sensitivity + precision;
    if (denom <= 0.0) return 0.0;

    return 2.0 * (sensitivity * precision) / denom;
}

/* ─── L5: AOI Optimal Threshold ────────────────────────────────────── */

/**
 * smt_aoi_optimal_threshold — Compute cost-optimal detection threshold.
 *
 * The optimal operating point on the ROC curve minimizes total cost:
 *   Total Cost = C_escape × FN + C_false_call × FP
 *
 * At the optimal threshold, the slope of the ROC curve equals:
 *   d(TPR)/d(FPR) = (C_false_call / C_escape) × ((1 - prevalence) / prevalence)
 *
 * For a practical threshold selection:
 *   λ_optimal = C_escape / C_false_call
 *   Optimal sensitivity ≈ 1 / (1 + λ × (1-prevalence)/prevalence)
 *
 * This is derived from the Neyman-Pearson lemma and Bayesian decision
 * theory (minimizing Bayes risk).
 *
 * Reference: Fawcett (2006); Duda, Hart & Stork, "Pattern Classification"
 * (2001) §2.4.
 */
double smt_aoi_optimal_threshold(double cost_per_escape,
                                  double cost_per_false_call,
                                  double prevalence)
{
    double lambda;  /* Cost ratio */

    if (cost_per_false_call <= 0.0) return 0.0;
    if (prevalence <= 0.0) prevalence = 0.001;
    if (prevalence >= 1.0) prevalence = 0.999;

    lambda = cost_per_escape / cost_per_false_call;

    /* Optimal operating point where slope = λ × (1-prev)/prev */
    /* This returns a recommended threshold setting (normalized 0-1 scale).
     * In practice, this would map to an AOI algorithm parameter.
     * Higher value = more conservative (fewer escapes, more false calls). */
    double threshold = 1.0 / (1.0 + lambda * (1.0 - prevalence) / prevalence);

    return threshold;
}

/* ─── L5: AQL Sampling Plan ─────────────────────────────────────────── */

/**
 * smt_aql_sampling_plan — Determine sample size and accept/reject numbers
 * per ANSI/ASQ Z1.4-2008.
 *
 * Given:
 *   - lot_size_percent: lot size as percentage of maximum (for scaling)
 *   - aql_pct: Acceptable Quality Level in percent (e.g., 1.0, 2.5, 4.0)
 *   - inspection_strictness: 1.0 = normal, 1.5 = tightened, 0.7 = reduced
 *
 * Normal approximation method for attribute sampling:
 *   n ≈ (Z² · p · (1-p)) / E²
 *   Ac ≈ n · AQL/100 - Z · sqrt(n · AQL/100 · (1-AQL/100))
 *
 * Zero-based Ac for critical defects (C=0 plans for IPC Class 3).
 *
 * Reference: ANSI/ASQ Z1.4-2008 Table II-A; ISO 2859-1:1999.
 */
void smt_aql_sampling_plan(double lot_size_percent, double aql_pct,
                            double inspection_strictness,
                            uint32_t *sample_size,
                            uint32_t *accept_number,
                            uint32_t *reject_number)
{
    double n_raw;
    double p;         /* Proportion defective at AQL */
    double z_factor;  /* Based on strictness */
    double E;         /* Margin of error */
    double Ac_raw;

    if (sample_size == NULL || accept_number == NULL ||
        reject_number == NULL) return;

    p = aql_pct / 100.0;
    if (p <= 0.0) p = 0.01;      /* Default AQL = 1.0% */
    if (p >= 1.0) p = 0.065;     /* Max AQL = 6.5% */

    /* Z factor: Normal = 1.96 (95% confidence), Tightened = 2.58 (99%) */
    if (inspection_strictness >= 1.4) {
        z_factor = 2.576;  /* 99% confidence */
    } else if (inspection_strictness >= 0.8) {
        z_factor = 1.96;   /* 95% confidence (normal) */
    } else {
        z_factor = 1.645;  /* 90% confidence (reduced) */
    }

    /* Margin of error: 10% of AQL for critical, 20% for major */
    E = p * 0.15;

    /* Sample size via normal approximation */
    n_raw = (z_factor * z_factor * p * (1.0 - p)) / (E * E);

    /* Scale by lot size */
    n_raw *= lot_size_percent;

    /* Round up to standard sample sizes per ANSI Z1.4:
     * 2,3,5,8,13,20,32,50,80,125,200,315,500,800,1250,2000 */
    uint32_t std_sizes[] = {2,3,5,8,13,20,32,50,80,125,200,315,500,800,1250,2000};
    uint32_t ns = (uint32_t)n_raw;
    uint32_t s;
    for (s = 0; s < 16; s++) {
        if (std_sizes[s] >= ns) {
            ns = std_sizes[s];
            break;
        }
    }
    if (ns < 2) ns = 2;

    *sample_size = ns;

    /* Accept number: AQL·n adjusted by Z */
    Ac_raw = p * (double)ns - z_factor * sqrt(p * (1.0 - p) * (double)ns);
    if (Ac_raw < 0.0) Ac_raw = 0.0;

    /* Round to integer (Accept number must be integer) */
    *accept_number = (uint32_t)(Ac_raw + 0.5);
    *reject_number = *accept_number + 1;
}

/* ─── L5: Void Percentage ──────────────────────────────────────────── */

double smt_void_percentage(double total_void_area_um2,
                            double joint_area_um2)
{
    if (joint_area_um2 <= 0.0) return 0.0;
    if (total_void_area_um2 <= 0.0) return 0.0;

    return (total_void_area_um2 / joint_area_um2) * 100.0;
}

/* ─── L8: Defect Clustering Probability ────────────────────────────── */

/**
 * smt_defect_clustering_probability — Negative binomial probability
 * of observing k defects when defects cluster.
 *
 * SMT defects exhibit spatial clustering because:
 *   - Consecutive boards share process conditions
 *   - Adjacent components share paste/flux conditions
 *   - Single root cause may produce multiple defects
 *
 * The negative binomial distribution models over-dispersion
 * (variance > mean) characteristic of clustered defects:
 *
 *   P(K=k) = C(r+k-1, k) · p^r · (1-p)^k
 *
 * where:
 *   r = mean² / (variance - mean)  is the clustering parameter
 *   p = r / (r + mean)
 *
 * Small r → high clustering (variance ≫ mean).
 * Large r → approaches Poisson (variance ≈ mean, r→∞).
 *
 * Reference: Friedman et al. (1997); Stapper, "LSI Yield Modeling
 * and Process Monitoring", IBM J. Res. Dev. (1986).
 */
double smt_defect_clustering_probability(uint32_t k_defects,
                                          double mean_defects,
                                          double clustering_param)
{
    double r;        /* Clustering parameter */
    double p;        /* Success probability parameter */
    double prob;
    double log_prob;
    uint32_t i;

    if (mean_defects <= 0.0) {
        return (k_defects == 0) ? 1.0 : 0.0;
    }

    r = clustering_param;
    if (r <= 0.0) r = 1.0;  /* Moderate clustering default */

    /* p = r / (r + μ) */
    p = r / (r + mean_defects);
    if (p <= 0.0 || p >= 1.0) {
        /* Fallback: negative binomial degenerates */
        return (k_defects == 0) ? exp(-mean_defects) : 0.0;
    }

    /* log(P) = r·log(p) + k·log(1-p) + log(Γ(r+k)) - log(Γ(k+1)) - log(Γ(r)) */
    /* Compute log of binomial coefficient iteratively for stability */
    log_prob = r * log(p) + (double)k_defects * log(1.0 - p);

    /* log(C(r+k-1, k)) = Σ_{i=1}^{k} log((r + k - i) / (k - i + 1)) */
    for (i = 1; i <= k_defects && i <= 1000; i++) {
        double ratio = (r + (double)k_defects - (double)i) / (double)i;
        if (ratio > 0.0) {
            log_prob += log(ratio);
        }
    }

    prob = exp(log_prob);

    if (prob > 1.0) prob = 1.0;
    if (prob < 0.0) prob = 0.0;

    return prob;
}

/* ─── L5: Process Capability Cp ────────────────────────────────────── */

double smt_quality_cp(double usl, double lsl, double sigma)
{
    double spread;

    if (sigma <= 0.0) return 1e9;
    spread = 6.0 * sigma;
    if (spread <= 0.0) return 1e9;

    return (usl - lsl) / spread;
}

/* ─── L6: Escape Probability ───────────────────────────────────────── */

/**
 * smt_escape_probability — Compute probability a defect escapes detection.
 *
 * P_escape = P(defect present) × P(not detected | defect present)
 *          = defect_rate × (1 - sensitivity)
 *
 * For a multi-stage inspection process:
 *   P_escape_total = Π_i P(escape at stage i)
 *
 * Reference: IPC-9261A; Bayesian inspection effectiveness models.
 */
double smt_escape_probability(double defect_rate, double sensitivity)
{
    if (defect_rate < 0.0) defect_rate = 0.0;
    if (defect_rate > 1.0) defect_rate = 1.0;
    if (sensitivity < 0.0) sensitivity = 0.0;
    if (sensitivity > 1.0) sensitivity = 1.0;

    return defect_rate * (1.0 - sensitivity);
}

/* ─── L7: Inspection Cycle Time ────────────────────────────────────── */

double smt_inspection_cycle_time(uint32_t num_boards,
                                  double inspection_time_per_board_s,
                                  double handling_time_per_board_s)
{
    double time_per_board;

    if (num_boards == 0) return 0.0;

    time_per_board = inspection_time_per_board_s + handling_time_per_board_s;
    if (time_per_board < 0.0) time_per_board = 0.0;

    return (double)num_boards * time_per_board;
}
