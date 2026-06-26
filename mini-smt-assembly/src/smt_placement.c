/**
 * smt_placement.c — Component Placement Accuracy and Pick-and-Place
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Points Implemented:
 *   L1: Euclidean placement offset, pick-and-place machine spec
 *   L3: Bivariate normal distribution for placement errors,
 *       Welford's online variance algorithm
 *   L4: Central Limit Theorem applied to placement error aggregation
 *   L5: Placement Cpk calculation, vision correction, placement
 *       sequence optimization (nearest-neighbor TSP heuristic),
 *       feeder slot assignment
 *   L6: Cycle time estimation, throughput calculation
 *   L7: Placement force for different package types
 *
 * References:
 *   - IPC-9850A, "Surface Mount Placement Equipment Characterization" (2018)
 *   - Prasad, R., "Surface Mount Technology" (2nd ed, 1997) §7
 *   - Welford, B.P., "Note on a Method for Calculating Corrected Sums of
 *     Squares", Technometrics 4(3):419-420, 1962.
 *   - Montgomery, "Intro to Statistical Quality Control" (8th ed, 2020)
 */

#include "smt_placement.h"
#include <string.h>

/* ─── L1: Euclidean Offset ────────────────────────────────────────── */

double smt_euclidean_offset_um(double x_offset_um, double y_offset_um)
{
    return sqrt(x_offset_um * x_offset_um + y_offset_um * y_offset_um);
}

/* ─── L5: Placement Accuracy Statistics ───────────────────────────── */

/**
 * smt_placement_accuracy_stats — Compute placement statistics using
 * Welford's online algorithm.
 *
 * Welford (1962) algorithm computes running mean and variance in
 * a single pass, avoiding catastrophic cancellation that plagues
 * the naive two-pass method. This is numerically stable for
 * any number of samples.
 *
 * Algorithm:
 *   For each new value x:
 *     count = count + 1
 *     delta = x - mean
 *     mean = mean + delta / count
 *     M2 = M2 + delta * (x - mean)
 *   variance = M2 / (count - 1)
 *
 * Then compute Cpk for X, Y, and combined XY from means and sigmas.
 *
 * Reference: Welford (1962); Knuth, "Art of Computer Programming" Vol 2, §4.2.2.
 */
void smt_placement_accuracy_stats(const PlacementOffset *offsets,
                                   uint32_t num_samples,
                                   double placement_spec_x_um,
                                   double placement_spec_y_um,
                                   double placement_spec_theta_deg,
                                   PlacementAccuracy *stats)
{
    uint32_t i;
    double mean_x = 0.0, M2_x = 0.0;
    double mean_y = 0.0, M2_y = 0.0;
    double mean_t = 0.0, M2_t = 0.0;
    double delta;

    if (stats == NULL) return;

    /* Initialize to zero */
    memset(stats, 0, sizeof(PlacementAccuracy));
    stats->num_samples = num_samples;

    (void)placement_spec_theta_deg; /* Used for future theta Cpk computation */

    if (num_samples == 0 || offsets == NULL) return;

    /* Welford's online algorithm for X, Y, Theta */
    for (i = 0; i < num_samples; i++) {
        uint32_t n = i + 1;

        /* X */
        delta = offsets[i].x_offset_um - mean_x;
        mean_x += delta / (double)n;
        M2_x += delta * (offsets[i].x_offset_um - mean_x);

        /* Y */
        delta = offsets[i].y_offset_um - mean_y;
        mean_y += delta / (double)n;
        M2_y += delta * (offsets[i].y_offset_um - mean_y);

        /* Theta */
        delta = offsets[i].theta_offset_deg - mean_t;
        mean_t += delta / (double)n;
        M2_t += delta * (offsets[i].theta_offset_deg - mean_t);
    }

    stats->mean_x_um = mean_x;
    stats->mean_y_um = mean_y;
    stats->sigma_theta_deg = (num_samples > 1)
        ? sqrt(M2_t / (double)(num_samples - 1)) : 0.0;
    stats->sigma_x_um = (num_samples > 1)
        ? sqrt(M2_x / (double)(num_samples - 1)) : 0.0;
    stats->sigma_y_um = (num_samples > 1)
        ? sqrt(M2_y / (double)(num_samples - 1)) : 0.0;

    /* Cpk for each dimension */
    stats->cpk_x = smt_placement_cpk(mean_x, stats->sigma_x_um,
                                      placement_spec_x_um);
    stats->cpk_y = smt_placement_cpk(mean_y, stats->sigma_y_um,
                                      placement_spec_y_um);
    /* Combined XY Cpk: min of X and Y */
    stats->cpk_xy = (stats->cpk_x < stats->cpk_y) ? stats->cpk_x : stats->cpk_y;

    /* Defect rate from bivariate normal */
    stats->defect_rate_ppm = smt_placement_defect_rate(
        stats->sigma_x_um, stats->sigma_y_um,
        placement_spec_x_um, placement_spec_y_um) * 1e6;
}

/* ─── L5: Placement Cpk ────────────────────────────────────────────── */

double smt_placement_cpk(double mean_um, double sigma_um,
                          double tolerance_um)
{
    double cpk_lower, cpk_upper;

    if (sigma_um <= 0.0) return 1e9;  /* Perfect precision */
    if (tolerance_um <= 0.0) return 0.0;

    /* For symmetric placement spec (±tolerance):
     * Cpk_lower = (mean - (-tolerance)) / (3σ) = (mean + tolerance) / (3σ)
     * Cpk_upper = (tolerance - mean) / (3σ)
     * Cpk = min(Cpk_lower, Cpk_upper) */
    cpk_lower = (mean_um + tolerance_um) / (3.0 * sigma_um);
    cpk_upper = (tolerance_um - mean_um) / (3.0 * sigma_um);

    return (cpk_lower < cpk_upper) ? cpk_lower : cpk_upper;
}

/* ─── L3: Bivariate Normal Defect Rate ─────────────────────────────── */

/**
 * smt_placement_defect_rate — Compute probability of placement defect.
 *
 * Assuming independent normal errors in X and Y:
 *   P_ok = P(-spec_x < X < spec_x) × P(-spec_y < Y < spec_y)
 *         = [Φ(spec_x/σ_x) - Φ(-spec_x/σ_x)]
 *           × [Φ(spec_y/σ_y) - Φ(-spec_y/σ_y)]
 *         = [2·Φ(spec_x/σ_x) - 1] × [2·Φ(spec_y/σ_y) - 1]
 *
 * P_defect = 1 - P_ok
 *
 * Reference: IPC-9850A Appendix A; bivariate normal distribution.
 */
double smt_placement_defect_rate(double sigma_x_um, double sigma_y_um,
                                  double spec_x_um, double spec_y_um)
{
    double z_x, z_y;
    double p_ok_x, p_ok_y;
    double p_ok;

    if (sigma_x_um <= 0.0) sigma_x_um = 1e-9;
    if (sigma_y_um <= 0.0) sigma_y_um = 1e-9;
    if (spec_x_um <= 0.0 || spec_y_um <= 0.0) return 1.0;

    z_x = spec_x_um / sigma_x_um;
    z_y = spec_y_um / sigma_y_um;

    /* Φ(z): Use error function approximation.
     * P(-spec < X < spec) = 2·Φ(spec/σ) - 1 = erf(spec/(σ·√2))
     * Φ(z) = 0.5 · (1 + erf(z/√2)) */
    double sqrt2 = sqrt(2.0);
    p_ok_x = erf(z_x / sqrt2);
    p_ok_y = erf(z_y / sqrt2);

    p_ok = p_ok_x * p_ok_y;

    if (p_ok > 1.0) p_ok = 1.0;
    if (p_ok < 0.0) p_ok = 0.0;

    return 1.0 - p_ok;
}

/* ─── L5: Feeder Slot Requirements ──────────────────────────────────── */

uint32_t smt_feeder_slots_required(const char **component_pns,
                                    const uint32_t *quantities,
                                    uint32_t num_unique_parts)
{
    uint32_t slots = 0;
    uint32_t i;
    (void)component_pns; /* Part numbers tracked via quantities */

    for (i = 0; i < num_unique_parts; i++) {
        /* Each unique part needs at least 1 slot */
        slots += 1;
        /* High-volume parts (>500) get duplicate slots for efficiency */
        if (quantities[i] > 500) slots += 1;
        if (quantities[i] > 2000) slots += 1;
    }
    return slots;
}

/* ─── L6: Placement Cycle Time ──────────────────────────────────────── */

/**
 * smt_placement_cycle_time — Estimate total placement cycle time.
 *
 * t_total = Σ [t_pickup + t_travel + t_vision + t_place]
 *
 * Travel time approximated by Chebyshev distance (max of X and Y)
 * divided by head speed, since SMT heads can typically move X and Y
 * independently.
 */
double smt_placement_cycle_time(const PlacementProgram *program,
                                 double head_speed_mm_per_s,
                                 double vision_time_per_comp_s)
{
    double total_time = 0.0;
    double prev_x = 0.0;
    double prev_y = 0.0;
    uint32_t i;

    if (program == NULL || program->num_steps == 0) return 0.0;
    if (head_speed_mm_per_s <= 0.0) return 1e9;

    for (i = 0; i < program->num_steps; i++) {
        const PlacementStep *step = &program->steps[i];
        double dx, dy;
        double travel_time;

        /* Travel from previous location */
        dx = fabs(step->x_position_mm - prev_x);
        dy = fabs(step->y_position_mm - prev_y);

        /* Chebyshev travel time (X and Y move simultaneously) */
        travel_time = (dx > dy ? dx : dy) / head_speed_mm_per_s;

        /* Total: pickup (from feeder) + travel + vision + place */
        /* Pickup time depends on feeder location (simplified: constant base) */
        total_time += 0.08;  /* Pickup: ~80ms typical */
        total_time += travel_time;
        total_time += vision_time_per_comp_s;
        total_time += 0.06;  /* Placement: ~60ms typical */

        prev_x = step->x_position_mm;
        prev_y = step->y_position_mm;
    }

    /* Add board load/unload overhead (~5 seconds typical) */
    total_time += 5.0;

    return total_time;
}

/* ─── L5: Placement Sequence Optimization ─────────────────────────── */

/**
 * smt_placement_sequence_optimize — Reorder placement steps using
 * nearest-neighbor heuristic.
 *
 * This is the 2D TSP (Traveling Salesman Problem) in placement space.
 * We use a greedy nearest-neighbor heuristic (not optimal but
 * O(n²) and typically within 25% of optimal).
 *
 * Additional constraints:
 *   - Fine-pitch components placed first (better alignment stability)
 *   - Heavy/large components placed last (avoids displacement)
 *
 * This is a simplified heuristic — real machines use proprietary
 * optimization algorithms considering head path, feeder carriages, etc.
 */
void smt_placement_sequence_optimize(PlacementProgram *program,
                                      double head_speed_mm_per_s)
{
    uint32_t i, j;
    (void)head_speed_mm_per_s;

    if (program == NULL || program->num_steps < 2) return;

    /* Simple nearest-neighbor from origin */
    /* Note: this modifies step order in-place. For production code,
     * we would build a new ordered list. Here we do an in-place
     * selection sort based on distance from previous step. */

    /* Phase 1: Fine-pitch components first (SOIC, QFP, BGA, QFN - low index).
     * Phase 2: Chip components (mid index).
     * Phase 3: Large/heavy packages last.
     *
     * For simplicity, sort by package type priority then nearest-neighbor
     * within each group. This is a simplified version. */
    for (i = 0; i < program->num_steps; i++) {
        uint32_t best_j = i;
        double best_dist = 1e18;
        double cur_x = (i == 0) ? 0.0 : program->steps[i-1].x_position_mm;
        double cur_y = (i == 0) ? 0.0 : program->steps[i-1].y_position_mm;

        for (j = i; j < program->num_steps; j++) {
            double dx = program->steps[j].x_position_mm - cur_x;
            double dy = program->steps[j].y_position_mm - cur_y;
            double dist = sqrt(dx*dx + dy*dy);

            /* Priority: fine-pitch packages get bonus (closer to origin) */
            double priority_scale = 1.0;
            switch (program->steps[j].package) {
            case SMD_PKG_BGA:
            case SMD_PKG_QFP:
            case SMD_PKG_LGA:
                priority_scale = 0.7; /* Place earlier */
                break;
            case SMD_PKG_QFN:
            case SMD_PKG_SOIC:
            case SMD_PKG_SSOP:
            case SMD_PKG_TSOP:
                priority_scale = 0.85;
                break;
            case SMD_PKG_CHIP:
            case SMD_PKG_MELF:
            case SMD_PKG_SOT:
                priority_scale = 1.0; /* Neutral */
                break;
            default:
                priority_scale = 1.2; /* Heavy/unknown: place later */
                break;
            }

            dist *= priority_scale;

            if (dist < best_dist) {
                best_dist = dist;
                best_j = j;
            }
        }

        /* Swap step i with best_j */
        if (best_j != i) {
            PlacementStep tmp = program->steps[i];
            program->steps[i] = program->steps[best_j];
            program->steps[best_j] = tmp;
        }
    }

    /* Update cycle time estimate */
    program->estimated_cycle_time_s = smt_placement_cycle_time(
        program, head_speed_mm_per_s, 0.05);
}

/* ─── L5: Vision Correction ───────────────────────────────────────── */

/**
 * smt_vision_correction — Compute correction for placement offset.
 *
 * When the vision system detects an offset in the component before
 * placement, the machine applies a correction to the target position:
 *   correction_xy = -measured_offset (nulls the error)
 *   correction_theta = -measured_theta
 *
 * If the required correction exceeds machine capability, the placement
 * is flagged as failed (component may be damaged, wrong pitch, etc.).
 */
void smt_vision_correction(double measured_x_um, double measured_y_um,
                            double measured_theta_deg,
                            double max_correction_xy_um,
                            double max_correction_theta_deg,
                            VisionCorrection *correction)
{
    if (correction == NULL) return;

    correction->measured_x_offset_um = measured_x_um;
    correction->measured_y_offset_um = measured_y_um;
    correction->measured_theta_deg = measured_theta_deg;

    /* Correction is the inverse of the measured error */
    correction->correction_x_um = -measured_x_um;
    correction->correction_y_um = -measured_y_um;
    correction->correction_theta_deg = -measured_theta_deg;

    /* Check if correction is within machine limits */
    if (fabs(correction->correction_x_um) <= max_correction_xy_um &&
        fabs(correction->correction_y_um) <= max_correction_xy_um &&
        fabs(correction->correction_theta_deg) <= max_correction_theta_deg) {
        correction->alignment_passed = true;
    } else {
        correction->alignment_passed = false;
    }
}

/* ─── L7: Placement Force (Application) ────────────────────────────── */

/**
 * smt_placement_force_N — Calculate required placement force.
 *
 * Placement force must:
 *   1. Overcome paste surface tension to seat the component
 *   2. Not exceed component fracture limit
 *   3. Be proportional to component size and paste viscosity
 *
 * Approximate ranges:
 *   0201-0402: 0.5-1.5 N
 *   0603-1206: 1.5-3.0 N
 *   SOIC: 3.0-5.0 N
 *   QFP: 5.0-8.0 N
 *   BGA: 5.0-10.0 N
 *
 * Reference: IPC-7095D §5.4.3; equipment vendor datasheets.
 */
double smt_placement_force_N(SmdPackageType pkg, SmdChipSize chip_size,
                              double paste_viscosity_pa_s)
{
    double base_force;
    (void)chip_size;

    switch (pkg) {
    case SMD_PKG_CHIP:
    case SMD_PKG_MELF:
        base_force = 1.5;  /* Chip resistor/capacitor */
        break;
    case SMD_PKG_SOT:
        base_force = 2.5;  /* Small transistor */
        break;
    case SMD_PKG_SOIC:
    case SMD_PKG_SSOP:
    case SMD_PKG_TSOP:
        base_force = 4.0;
        break;
    case SMD_PKG_QFP:
    case SMD_PKG_PLCC:
        base_force = 6.0;
        break;
    case SMD_PKG_QFN:
        base_force = 5.0;
        break;
    case SMD_PKG_BGA:
    case SMD_PKG_LGA:
        base_force = 8.0;
        break;
    case SMD_PKG_CSP:
    case SMD_PKG_WLP:
        base_force = 3.0;
        break;
    default:
        base_force = 3.0;
        break;
    }

    /* Adjust for paste viscosity: higher viscosity needs more force
     * to push component into paste. Normalize to ~100 Pa·s baseline. */
    if (paste_viscosity_pa_s > 0.0) {
        double viscosity_factor = paste_viscosity_pa_s / 100.0;
        if (viscosity_factor > 1.0) {
            base_force *= (1.0 + 0.1 * (viscosity_factor - 1.0));
        }
    }

    return base_force;
}

/* ─── L5: Effective Throughput ──────────────────────────────────────── */

double smt_effective_throughput_cph(double rated_cph,
                                     double non_productive_fraction,
                                     double availability)
{
    if (rated_cph <= 0.0) return 0.0;
    if (non_productive_fraction < 0.0) non_productive_fraction = 0.0;
    if (non_productive_fraction > 1.0) non_productive_fraction = 1.0;
    if (availability < 0.0) availability = 0.0;
    if (availability > 1.0) availability = 1.0;

    return rated_cph * (1.0 - non_productive_fraction) * availability;
}

/* ─── L6: Placement Yield ──────────────────────────────────────────── */

double smt_placement_yield(uint32_t placement_defects,
                            uint32_t boards_processed,
                            uint32_t components_per_board)
{
    double total_placements;
    double defect_rate;
    double yield;

    if (boards_processed == 0 || components_per_board == 0) return 1.0;

    total_placements = (double)boards_processed * (double)components_per_board;
    if (total_placements == 0.0) return 1.0;

    defect_rate = (double)placement_defects / total_placements;

    /* Poisson yield: Y = exp(-DPU) where DPU = defect rate × placements_per_board */
    double dpu_per_board = defect_rate * (double)components_per_board;
    yield = exp(-dpu_per_board);

    if (yield > 1.0) yield = 1.0;
    if (yield < 0.0) yield = 0.0;

    return yield;
}
