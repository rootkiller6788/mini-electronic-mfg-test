/**
 * smt_placement.h — Component Placement Accuracy and Pick-and-Place Process
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Coverage:
 *   L1 Definitions: Pick-and-place machine (placement head, nozzle, feeder,
 *                   vision system), placement accuracy (Cpk, Cp, μ, σ),
 *                   component misalignment (X, Y, θ offsets), feeder types
 *   L2 Core Concepts: Vision alignment process, placement force control,
 *                   feeder pickup reliability, nozzle selection,
 *                   placement sequence optimization
 *   L3 Math Structures: Bivariate normal distribution for placement offsets,
 *                   Euclidean distance in placement space, angular error
 *   L4 Fundamental Laws: Central Limit Theorem for placement errors,
 *                   propagation of uncertainty
 *   L5 Algorithms: Placement Cpk calculation, feeder assignment,
 *                   placement sequence optimization (TSP heuristic),
 *                   vision system offset correction
 *
 * References:
 *   - IPC-9850A, "Surface Mount Placement Equipment Characterization" (2018)
 *   - Prasad, R., "Surface Mount Technology" (2nd ed, 1997) §7
 *   - JUKI / Panasonic / ASM placement machine technical references
 *   - Montgomery, "Introduction to Statistical Quality Control" (8th ed, 2020)
 */

#ifndef SMT_PLACEMENT_H
#define SMT_PLACEMENT_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include "smt_core.h"    /* SmdPackageType, SmdChipSize */

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L1: Placement Definitions ───────────────────────────────────── */

/** Placement accuracy measurement (2D offset from target) */
typedef struct {
    double x_offset_um;            /* X-axis offset from nominal (µm) */
    double y_offset_um;            /* Y-axis offset from nominal (µm) */
    double theta_offset_deg;       /* Rotational offset (degrees) */
    double euclidean_offset_um;    /* sqrt(x² + y²) resultant offset */
} PlacementOffset;

/** Placement accuracy statistics over a population */
typedef struct {
    double mean_x_um;              /* Mean X offset */
    double mean_y_um;              /* Mean Y offset */
    double sigma_x_um;             /* Standard deviation X */
    double sigma_y_um;             /* Standard deviation Y */
    double sigma_theta_deg;        /* Standard deviation theta */
    double cpk_x;                  /* Process capability X */
    double cpk_y;                  /* Process capability Y */
    double cpk_xy;                 /* Combined XY capability */
    uint32_t num_samples;          /* Number of measurements */
    double defect_rate_ppm;        /* Estimated ppm outside spec */
} PlacementAccuracy;

/** Pick-and-place machine specification */
typedef struct {
    char machine_model[64];
    double placement_accuracy_xy_um;   /* Rated XY accuracy (3σ, µm) */
    double placement_accuracy_theta;   /* Rated θ accuracy (3σ, degrees) */
    uint32_t placement_rate_cph;       /* Max placement rate (components/hour) */
    uint32_t num_heads;                /* Number of placement heads */
    uint32_t num_nozzles;              /* Number of nozzle types available */
    uint32_t feeder_slots_8mm;         /* Number of 8mm tape feeder slots */
    double max_component_height_mm;    /* Tallest component handled */
    double min_chip_size_um;          /* Smallest chip supported (width, µm) */
    double max_pcb_size_mm;           /* Maximum PCB dimension */
    bool vision_bottom;               /* Bottom-side vision capability */
    bool vision_on_the_fly;           /* OTF: vision during head movement */
} PlacementMachineSpec;

/** Component feeder assignment */
typedef struct {
    char component_pn[64];         /* Component part number */
    uint32_t feeder_slot;          /* Assigned feeder slot number */
    uint32_t qty_required;         /* Number of placements needed */
    uint32_t qty_available;        /* Components available in feeder */
    double pickup_time_ms;         /* Time to pick a component */
    double placement_time_ms;      /* Time to place a component */
    double nozzle_type;            /* Nozzle index for this component */
} FeederAssignment;

/** Placement sequence step */
typedef struct {
    char component_pn[64];        /* Part number to place */
    double x_position_mm;         /* Target X on PCB */
    double y_position_mm;         /* Target Y on PCB */
    double rotation_deg;          /* Target rotation */
    uint32_t feeder_slot;         /* Source feeder */
    SmdPackageType package;       /* Package type */
} PlacementStep;

/** Complete placement program */
typedef struct {
    char board_pn[64];
    uint32_t num_steps;
    PlacementStep *steps;          /* Array of placement steps */
    double estimated_cycle_time_s; /* Predicted total placement time */
} PlacementProgram;

/** Vision alignment correction */
typedef struct {
    double measured_x_offset_um;
    double measured_y_offset_um;
    double measured_theta_deg;
    double correction_x_um;        /* Inverse of measured to null */
    double correction_y_um;
    double correction_theta_deg;
    bool alignment_passed;         /* Within spec after correction */
} VisionCorrection;

/* ─── L5 API: Placement Engineering ───────────────────────────────── */

/**
 * Compute Euclidean distance offset from X, Y placement errors.
 * d = sqrt(x² + y²)
 * Used for circular error probable (CEP) calculations.
 *
 * Complexity: O(1)
 */
double smt_euclidean_offset_um(double x_offset_um, double y_offset_um);

/**
 * Calculate placement accuracy statistics from measurement samples.
 * Computes mean, sigma, Cpk for X, Y, and combined XY.
 * Uses Welford's online algorithm for numerical stability.
 *
 * Reference: IPC-9850A §4.2; Welford (1962).
 *
 * Complexity: O(n) where n = num_samples.
 */
void smt_placement_accuracy_stats(const PlacementOffset *offsets,
                                   uint32_t num_samples,
                                   double placement_spec_x_um,
                                   double placement_spec_y_um,
                                   double placement_spec_theta_deg,
                                   PlacementAccuracy *stats);

/**
 * Compute Cpk for a single dimension of placement accuracy.
 * Cpk = min((USL - μ)/(3σ), (μ - LSL)/(3σ))
 * where LSL = -spec, USL = +spec (symmetric for placement).
 *
 * Complexity: O(1) after statistics computed.
 */
double smt_placement_cpk(double mean_um, double sigma_um,
                          double tolerance_um);

/**
 * Estimate placement defect rate using bivariate normal distribution.
 * P_defect = 1 - P(|X| < spec_x ∧ |Y| < spec_y)
 * Assuming independent normal errors:
 * P_defect = 1 - [(2Φ(spec_x/σ_x) - 1) · (2Φ(spec_y/σ_y) - 1)]
 *
 * Reference: IPC-9850A, Appendix A.
 * Complexity: O(1)
 */
double smt_placement_defect_rate(double sigma_x_um, double sigma_y_um,
                                  double spec_x_um, double spec_y_um);

/**
 * Compute required number of feeder slots for a placement program.
 * Each unique component PN needs at least one slot.
 * High-volume components may need duplicate slots.
 *
 * Complexity: O(n) where n = num_unique_parts.
 */
uint32_t smt_feeder_slots_required(const char **component_pns,
                                    const uint32_t *quantities,
                                    uint32_t num_unique_parts);

/**
 * Estimate placement cycle time for a program.
 * t_cycle = Σ(pickup_time + movement_time + placement_time + vision_time)
 * Movement time approximated by XY distance / head_speed.
 *
 * Reference: IPC-9850A §5.3; machine datasheet models.
 *
 * Complexity: O(n) where n = num_steps.
 */
double smt_placement_cycle_time(const PlacementProgram *program,
                                 double head_speed_mm_per_s,
                                 double vision_time_per_comp_s);

/**
 * Optimize placement sequence to minimize total head travel distance.
 * Uses nearest-neighbor heuristic (TSP approximation).
 * Also respects: large/heavy components last, fine-pitch first.
 *
 * Complexity: O(n²) for nearest-neighbor heuristic.
 */
void smt_placement_sequence_optimize(PlacementProgram *program,
                                      double head_speed_mm_per_s);

/**
 * Compute vision alignment correction from measured offset.
 * Correction = -measured (to null the offset).
 * Validates the correction is within machine capability.
 *
 * Complexity: O(1)
 */
void smt_vision_correction(double measured_x_um, double measured_y_um,
                            double measured_theta_deg,
                            double max_correction_xy_um,
                            double max_correction_theta_deg,
                            VisionCorrection *correction);

/**
 * Compute nozzle force required for component placement.
 * F_min = max(F_adhesion_overcome, F_contact_min)
 * where F_contact_min ensures proper seating in paste.
 * Typical: 1-5 N for chip components, 3-10 N for larger packages.
 * Over-force risks component cracking or paste squeeze-out.
 *
 * Reference: IPC-7095D §5.4.3.
 *
 * Complexity: O(1)
 */
double smt_placement_force_N(SmdPackageType pkg, SmdChipSize chip_size,
                              double paste_viscosity_pa_s);

/**
 * Calculate placement throughput (components per hour) accounting for
 * non-productive time (feeder changes, board load/unload, errors).
 * Throughput = rated_cph × (1 - non_productive_fraction) × availability
 *
 * Complexity: O(1)
 */
double smt_effective_throughput_cph(double rated_cph,
                                     double non_productive_fraction,
                                     double availability);

/**
 * Calculate yield of the placement stage.
 * Y_placement = exp(-DPU_placement)
 * where DPU_placement = num_placement_defects / boards_processed.
 *
 * Complexity: O(1)
 */
double smt_placement_yield(uint32_t placement_defects,
                            uint32_t boards_processed,
                            uint32_t components_per_board);

#endif /* SMT_PLACEMENT_H */
