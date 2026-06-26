/**
 * example_defect_analysis.c — SMT Defect Pareto Analysis and AOI Evaluation
 *
 * Demonstrates end-to-end SMT quality analysis:
 *   1. Collect defect data from an SMT production line
 *   2. Perform Pareto analysis (80/20 rule)
 *   3. Compute DPMO and yield metrics
 *   4. Evaluate AOI system performance (ROC, F1 score)
 *   5. Design AQL sampling plan for quality inspection
 *   6. Model defect clustering probability
 *   7. Compute escaped defect rate through inspection chain
 *
 * Knowledge: L6 Canonical Problem — Defect Root Cause Analysis
 *
 * Build: gcc -I../include example_defect_analysis.c ../src/smt_core.c
 *        ../src/smt_quality.c -lm -o example_defect_analysis
 */

#include <stdio.h>
#include <string.h>
#include "smt_core.h"
#include "smt_quality.h"

int main(void)
{
    printf("=== Example: SMT Defect Analysis and AOI Evaluation ===\n\n");

    /* ─── Step 1: Production data ──────────────────────────────────── */
    uint32_t boards_produced = 10000;
    uint32_t boards_passed = 9200;
    uint32_t total_joints = 8000000;  /* 800 joints × 10000 boards */
    uint32_t total_defects = 2500;

    printf("Production Run Summary:\n");
    printf("  Boards produced:  %u\n", boards_produced);
    printf("  Boards passed:    %u\n", boards_passed);
    printf("  Total joints:     %u\n", total_joints);
    printf("  Total defects:    %u\n\n", total_defects);

    /* ─── Step 2: DPMO and Yield ──────────────────────────────────── */
    double dpmo = smt_compute_dpmo(total_defects, total_joints);
    double fpy = smt_compute_fpy(boards_passed, boards_produced);
    double sigma = smt_dpmo_to_sigma(dpmo);
    double dpu_val = smt_compute_dpu(total_defects, boards_produced);

    printf("Quality Metrics:\n");
    printf("  DPMO:   %.1f\n", dpmo);
    printf("  Sigma Level:  %.2fσ\n", sigma);
    printf("  FPY:    %.2f%%\n", fpy * 100.0);
    printf("  DPU:    %.4f\n", dpu_val);
    printf("  Poisson Y:  %.4f (%.2f%%)\n\n",
           smt_poisson_yield(dpu_val),
           smt_poisson_yield(dpu_val) * 100.0);

    /* ─── Step 3: Defect Pareto ────────────────────────────────────── */
    SmtDefectStats stats;
    memset(&stats, 0, sizeof(stats));

    /* Realistic defect distribution from SMT line */
    stats.defect_counts[DEFECT_BRIDGING] = 650;
    stats.defect_counts[DEFECT_INSUFFICIENT_SOLDER] = 520;
    stats.defect_counts[DEFECT_VOIDING] = 380;
    stats.defect_counts[DEFECT_TOMBSTONING] = 280;
    stats.defect_counts[DEFECT_COLD_JOINT] = 200;
    stats.defect_counts[DEFECT_SKEW] = 150;
    stats.defect_counts[DEFECT_OPEN] = 120;
    stats.defect_counts[DEFECT_SOLDER_BALL] = 90;
    stats.defect_counts[DEFECT_HEAD_IN_PILLOW] = 60;
    stats.defect_counts[DEFECT_MISSING_COMPONENT] = 30;
    stats.defect_counts[DEFECT_EXCESS_SOLDER] = 20;
    stats.total_defects = 2500;
    stats.boards_inspected = boards_produced;

    smt_pareto_analysis(&stats);

    printf("Pareto Analysis (80/20 Rule):\n");
    printf("  Top %u defect types account for ≥80%% of defects\n",
           stats.top_defect_count);

    /* Print descending order of defects (from pareto sort) */
    /* Since pareto_analysis sorts internally, we need to match
     * the cumulative array with the original type. For educational
     * output, we manually rank the known top defects. */
    printf("\n  Defect Distribution:\n");
    struct { SmtDefectType t; uint32_t cnt; } dd[] = {
        {DEFECT_BRIDGING, 650}, {DEFECT_INSUFFICIENT_SOLDER, 520},
        {DEFECT_VOIDING, 380}, {DEFECT_TOMBSTONING, 280},
        {DEFECT_COLD_JOINT, 200}, {DEFECT_SKEW, 150},
        {DEFECT_OPEN, 120}, {DEFECT_SOLDER_BALL, 90},
        {DEFECT_HEAD_IN_PILLOW, 60}, {DEFECT_MISSING_COMPONENT, 30}
    };
    /* Map defect type enum to name string (full DEFECT_COUNT table) */
    static const char *defect_names[] = {
        [DEFECT_BRIDGING] = "Bridging",
        [DEFECT_TOMBSTONING] = "Tombstoning",
        [DEFECT_VOIDING] = "Voiding",
        [DEFECT_INSUFFICIENT_SOLDER] = "Insufficient Solder",
        [DEFECT_EXCESS_SOLDER] = "Excess Solder",
        [DEFECT_SOLDER_BALL] = "Solder Ball",
        [DEFECT_COLD_JOINT] = "Cold Joint",
        [DEFECT_OPEN] = "Open Circuit",
        [DEFECT_HEAD_IN_PILLOW] = "Head-in-Pillow",
        [DEFECT_NON_WETTING] = "Non-wetting",
        [DEFECT_DEWETTING] = "Dewetting",
        [DEFECT_SKEW] = "Skew",
        [DEFECT_LIFTED_PAD] = "Lifted Pad",
        [DEFECT_CRACKED_JOINT] = "Cracked Joint",
        [DEFECT_POPCORNING] = "Popcorning",
        [DEFECT_CONTAMINATION] = "Contamination",
        [DEFECT_DAMAGED_COMPONENT] = "Damaged Component",
        [DEFECT_WRONG_COMPONENT] = "Wrong Component",
        [DEFECT_MISSING_COMPONENT] = "Missing Component",
        [DEFECT_REVERSED_POLARITY] = "Reversed Polarity",
        [DEFECT_COUNT] = NULL
    };
    uint32_t cumulative = 0;
    for (int i = 0; i < 10; i++) {
        cumulative += dd[i].cnt;
        double pct = (double)dd[i].cnt * 100.0 / (double)total_defects;
        double cum_pct = (double)cumulative * 100.0 / (double)total_defects;
        printf("    %2d. %-22s %4u  (%5.1f%%)  cum: %5.1f%%\n",
               i+1, defect_names[(int)dd[i].t], dd[i].cnt, pct, cum_pct);
    }

    printf("\n  Focus corrective action on top %u defect types.\n",
           stats.top_defect_count);

    /* ─── Step 4: AOI system evaluation ─────────────────────────────── */
    printf("\n--- AOI System Performance ---\n");

    AoiResult aoi;
    aoi.true_positives = 2125;   /* Correctly caught */
    aoi.false_positives = 200;   /* False calls (over-reject) */
    aoi.true_negatives = 7997300; /* Correctly passed */
    aoi.false_negatives = 375;   /* Escaped defects */
    aoi.total_joints = total_joints;

    double tpr, fpr, ppv, npv;
    smt_aoi_roc_metrics(&aoi, &tpr, &fpr, &ppv, &npv);

    printf("  True Positives:  %u  (defects correctly flagged)\n", aoi.true_positives);
    printf("  False Positives: %u  (good joints flagged → operator verify)\n", aoi.false_positives);
    printf("  False Negatives: %u  (defects missed → escaped!)\n", aoi.false_negatives);
    printf("\n  Sensitivity (TPR): %.3f  (%.1f%% of real defects caught)\n",
           tpr, tpr*100.0);
    printf("  Specificity:       %.4f\n", 1.0 - fpr);
    printf("  Precision (PPV):   %.3f\n", ppv);
    printf("  F1 Score:          %.3f\n", smt_aoi_f1_score(tpr, ppv));
    printf("  Fall-out (FPR):    %.5f\n", fpr);

    /* Optimal threshold analysis */
    double threshold = smt_aoi_optimal_threshold(5000.0, 10.0,
                                                    (double)total_defects/total_joints);
    printf("\n  Cost-optimal threshold: %.5f\n", threshold);
    printf("  (based on $5000/escape, $10/false-call cost model)\n");

    /* ─── Step 5: AQL sampling plan ─────────────────────────────────── */
    printf("\n--- AQL Sampling Plan ---\n");
    uint32_t n_sample, ac, re;
    smt_aql_sampling_plan(1.0, 1.0, 1.0, &n_sample, &ac, &re);
    printf("  Normal inspection, AQL=1.0%%:\n");
    printf("  Sample size:  %u\n", n_sample);
    printf("  Accept if ≤ %u defects; Reject if ≥ %u defects\n", ac, re);

    /* ─── Step 6: Defect clustering ─────────────────────────────────── */
    printf("\n--- Defect Clustering Model ---\n");
    double mean_def = (double)total_defects / (double)boards_produced;
    printf("  Mean defects/board: %.3f\n", mean_def);
    printf("  Clustering parameter (r=1.5):\n");
    for (int k = 0; k <= 4; k++) {
        double pk = smt_defect_clustering_probability(k, mean_def, 1.5);
        printf("    P(%d defects) = %.4f\n", k, pk);
    }

    /* ─── Step 7: Multi-stage escape ─────────────────────────────────── */
    printf("\n--- Inspection Chain Escape Rate ---\n");
    double p_defect = (double)total_defects / (double)total_joints;
    double p_escape_aoi = smt_escape_probability(p_defect, 0.85);
    double p_escape_ict = smt_escape_probability(p_escape_aoi, 0.92);
    double p_escape_fct = smt_escape_probability(p_escape_ict, 0.98);
    printf("  Defect rate:             %.6f\n", p_defect);
    printf("  Post-AOI escape rate:    %.8f  (AOI: 85%% sensitive)\n", p_escape_aoi);
    printf("  Post-ICT escape rate:    %.10f  (ICT: 92%% sensitive)\n", p_escape_ict);
    printf("  Post-FCT escape rate:    %.12f  (FCT: 98%% sensitive)\n", p_escape_fct);
    printf("  Residual field defect rate: %.2f PPM\n", p_escape_fct * 1e6);

    printf("\n=== Defect Analysis Complete ===\n");
    return 0;
}
