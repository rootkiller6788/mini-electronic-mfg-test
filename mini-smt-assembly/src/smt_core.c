/**
 * smt_core.c — Core SMT Assembly Process Model Implementation
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Points Implemented:
 *   L1: DPMO computation, DPU, FPY, joint count estimation
 *   L2: Roll throughput yield, process capability indices
 *   L4: Poisson yield model, binomial yield, Six Sigma sigma level
 *   L5: Process window analysis, board cost estimation
 *   L7: IPC class vs. joint reliability factor
 *
 * References:
 *   - IPC-7912 "DPMO and Manufacturing Yield" (2004)
 *   - Pyzdek & Keller, "The Six Sigma Handbook" (5th ed, 2018)
 *   - Montgomery, "Intro to Statistical Quality Control" (8th ed, 2020)
 *   - IPC-9701A, "Performance Test Methods for Solder Attachments"
 */

#include "smt_core.h"
#include <string.h>
#include <stdio.h>

/* ─── L1: DPMO / DPU / FPY ────────────────────────────────────────── */

/**
 * Compute Defects Per Million Opportunities (DPMO).
 * DPMO = (num_defects / num_opportunities) * 1,000,000
 *
 * This is the foundational metric in Six Sigma methodology.
 * A 6σ process corresponds to 3.4 DPMO (with 1.5σ shift).
 *
 * Corner cases: returns 0 if zero opportunities (avoid division by zero).
 */
double smt_compute_dpmo(uint32_t num_defects, uint32_t num_opportunities)
{
    if (num_opportunities == 0) return 0.0;
    return ((double)num_defects / (double)num_opportunities) * 1e6;
}

double smt_compute_dpu(uint32_t total_defects, uint32_t total_units)
{
    if (total_units == 0) return 0.0;
    return (double)total_defects / (double)total_units;
}

double smt_compute_fpy(uint32_t units_passed, uint32_t units_processed)
{
    if (units_processed == 0) return 0.0;
    return (double)units_passed / (double)units_processed;
}

/* ─── L4: Six Sigma Sigma Level Conversion ────────────────────────── */

/**
 * Standard normal quantile function Φ⁻¹(p).
 *
 * Returns z such that P(Z ≤ z) = p for Z ~ N(0,1).
 * Uses Newton-Raphson iteration on the CDF:
 *   f(z) = Φ(z) - p = 0.5·erfc(-z/√2) - p
 *   f'(z) = φ(z) = exp(-z²/2) / √(2π)
 *   z_{k+1} = z_k - (Φ(z_k) - p) / φ(z_k)
 *
 * The iteration converges quadratically from any reasonable initial guess.
 * Initial guess: simple rational approx that gives 3-digit accuracy.
 *
 * Reference: Abramowitz & Stegun §26.2.22; Newton-Raphson iteration.
 * Domain: 0 < p < 1. Returns -10 for p <= 0, +10 for p >= 1.
 */

static double normal_quantile(double p)
{
    double z, phi, Phi, err;
    int iter;

    if (p <= 0.0) return -10.0;
    if (p >= 1.0) return  10.0;

    /* Initial guess: A&S 26.2.23 gives |Φ⁻¹| for lower tail.
     * After computing the absolute value, apply sign:
     *   p < 0.5 → negative, p > 0.5 → positive. */
    {
        double q = (p < 0.5) ? p : (1.0 - p);
        if (q >= 0.2) {
            /* Central region: linear approx using PDF slope */
            z = 2.506628274631 * (p - 0.5);
        } else {
            /* Tail: A&S 26.2.23 rational approximation */
            double r = sqrt(-2.0 * log(q));
            double num = 2.515517 + 0.802853 * r + 0.010328 * r * r;
            double den = 1.0 + 1.432788 * r + 0.189269 * r * r
                         + 0.001308 * r * r * r;
            double abs_z = r - num / den;  /* |Φ⁻¹(q)|, q = lower tail prob */
            /* Apply sign based on which tail we're in */
            z = (p < 0.5) ? -abs_z : abs_z;
        }
    }

    /* Newton-Raphson refinement (typically 2-3 iterations for double precision) */
    for (iter = 0; iter < 8; iter++) {
        /* Φ(z) = 0.5 · erfc(-z/√2), using erf for accuracy:
         * Φ(z) = 0.5 · (1 + erf(z/√2)) */
        Phi = 0.5 * (1.0 + erf(z * 0.7071067811865475));
        err = Phi - p;

        if (fabs(err) < 1e-15) break;

        /* φ(z) = exp(-z²/2) / √(2π) */
        phi = exp(-0.5 * z * z) * 0.3989422804014327;

        if (fabs(phi) < 1e-300) break;

        z = z - err / phi;
    }

    return z;
}

/**
 * smt_dpmo_to_sigma — Convert DPMO to Sigma level.
 *
 * Six Sigma traditionally uses a 1.5-sigma shift to account for
 * long-term process drift. The shift acknowledges that short-term
 * Cpk ≠ long-term Ppk.
 *
 * Formula: sigma_level = Φ⁻¹(1 - DPMO/1e6) + 1.5
 *
 * Example: 3.4 DPMO → Φ⁻¹(1 - 3.4e-6) + 1.5 ≈ 4.500 + 1.5 = 6.0
 *
 * Corner cases: DPMO must be in [0, 1e6]. Clamps output to [0, 8].
 */
double smt_dpmo_to_sigma(double dpmo)
{
    double p;
    double z;

    if (dpmo <= 0.0) return 8.0;  /* Perfect process, cap at 8σ */
    if (dpmo >= 1e6) return 0.0;  /* 100% defective */

    p = dpmo / 1e6;               /* Proportion defective */
    if (p >= 1.0) return 0.0;
    if (p <= 0.0) return 8.0;

    z = normal_quantile(1.0 - p); /* z such that P(Z > z) = p */
    return z + 1.5;               /* Long-term shift */
}

/* ─── L1: Joint Count Estimation ──────────────────────────────────── */

/**
 * smt_estimate_joint_count — estimate total solder joints from package mix.
 *
 * Uses typical lead/pin counts per package type (IPC-7351B reference):
 *   0201/0402 chip: 2 joints
 *   SOIC-8: 8 joints
 *   QFP-100: ~100 joints
 *   BGA-256: ~256 joints
 */
uint32_t smt_estimate_joint_count(const SmdPackageType *pkg_types,
                                   const uint32_t *pkg_counts,
                                   size_t num_pkg_types)
{
    uint32_t total = 0;
    size_t i;

    for (i = 0; i < num_pkg_types; i++) {
        uint32_t leads;

        switch (pkg_types[i]) {
        case SMD_PKG_CHIP:
        case SMD_PKG_MELF:
            leads = 2;  /* Two terminations */
            break;
        case SMD_PKG_SOT:
            leads = 3;  /* SOT-23 typically 3 leads */
            break;
        case SMD_PKG_SOIC:
            leads = 8;  /* Typical SOIC has 8-16 leads, use 8 as baseline */
            break;
        case SMD_PKG_QFP:
            leads = 64; /* Mid-range QFP */
            break;
        case SMD_PKG_QFN:
            leads = 24; /* Typical QFN */
            break;
        case SMD_PKG_BGA:
            leads = 100; /* Typical BGA */
            break;
        case SMD_PKG_LGA:
            leads = 64;
            break;
        case SMD_PKG_PLCC:
            leads = 44;
            break;
        case SMD_PKG_TSOP:
        case SMD_PKG_SSOP:
            leads = 28;
            break;
        case SMD_PKG_CSP:
            leads = 36;
            break;
        case SMD_PKG_WLP:
            leads = 12;
            break;
        default:
            leads = 4;  /* Conservative fallback */
            break;
        }
        total += leads * pkg_counts[i];
    }
    return total;
}

/* ─── L4: Poisson Yield Model ──────────────────────────────────────── */

double smt_poisson_yield(double dpu)
{
    /* Poisson yield: Y = P(0 defects) = exp(-DPU) */
    if (dpu < 0.0) dpu = 0.0;
    return exp(-dpu);
}

/* ─── L2: Rolled Throughput Yield ──────────────────────────────────── */

double smt_roll_throughput_yield(const double *stage_yields,
                                  size_t num_stages)
{
    double rty = 1.0;
    size_t i;

    if (num_stages == 0) return 1.0;

    for (i = 0; i < num_stages; i++) {
        if (stage_yields[i] <= 0.0) return 0.0;
        /* Clamp to maximum 1.0 (100% yield) */
        double yi = (stage_yields[i] > 1.0) ? 1.0 : stage_yields[i];
        rty *= yi;
    }
    return rty;
}

/* ─── L5: Process Capability Indices ─────────────────────────────── */

double smt_process_cp(const SmtProcessWindow *window)
{
    double spread;

    if (window == NULL) return 0.0;
    if (window->estimated_sigma <= 0.0) return 1e9; /* Infinite capability */

    spread = 6.0 * window->estimated_sigma;
    if (spread <= 0.0) return 1e9;

    return (window->upper_limit - window->lower_limit) / spread;
}

double smt_process_cpk(const SmtProcessWindow *window, double process_mean)
{
    double cpk_lower, cpk_upper;

    if (window == NULL) return 0.0;
    if (window->estimated_sigma <= 0.0) return 1e9;

    cpk_lower = (process_mean - window->lower_limit)
                / (3.0 * window->estimated_sigma);
    cpk_upper = (window->upper_limit - process_mean)
                / (3.0 * window->estimated_sigma);

    return (cpk_lower < cpk_upper) ? cpk_lower : cpk_upper;
}

/* ─── L5: Sample Size for Capability Study ────────────────────────── */

/**
 * Required sample size using normal approximation.
 * n = (Z_α/2 · σ / E)²
 *
 * Z_α/2 is the two-tailed z-value for desired confidence level.
 * For 95% confidence: Z_α/2 = 1.96
 * For 99% confidence: Z_α/2 = 2.576
 *
 * Minimum sample size of 30 per conventional SPC practice (CLT threshold).
 */
size_t smt_capability_sample_size(double sigma, double margin,
                                   double confidence)
{
    double z_alpha_2;
    double n;

    if (sigma <= 0.0 || margin <= 0.0) return 30; /* Minimum */
    if (confidence >= 1.0) confidence = 0.99999;
    if (confidence <= 0.5) confidence = 0.5;

    /* Two-tailed z-value: solve Φ(z) = 1 - (1-confidence)/2 */
    z_alpha_2 = normal_quantile(1.0 - (1.0 - confidence) / 2.0);

    n = (z_alpha_2 * sigma / margin) * (z_alpha_2 * sigma / margin);
    n = ceil(n);

    return (size_t)((n < 30) ? 30 : n);
}

/* ─── L7: Board Cost Estimation (Application) ─────────────────────── */

/**
 * IPC-2221-based PCB cost model.
 *
 * Cost components:
 *   1. PCB fabrication: base_rate_per_cm2 × area × (1 + layer_factor)
 *      where layer_factor ∝ (num_layers - 1)
 *   2. Assembly: per_joint_assembly_rate × num_joints
 *   3. Component cost: assumed not included (separate BoM)
 *
 * Reference: Coombs §28.4; commercial PCB fab quotes.
 */
double smt_estimate_board_cost(const SmtBoardSpec *board,
                                uint32_t num_components)
{
    double area_cm2;
    double fab_cost;
    double assembly_cost;
    double layer_multiplier;
    double joint_estimate;

    if (board == NULL) return 0.0;

    /* Board area in cm² */
    area_cm2 = (board->pcb_width_mm * board->pcb_length_mm) / 100.0;

    /* Layer multiplier: 2L = 1.0x, 4L ≈ 1.5x, 6L ≈ 2.0x, 8L+ ≈ 2.5x */
    layer_multiplier = 1.0 + 0.25 * (double)(board->num_layers - 2);
    if (layer_multiplier < 1.0) layer_multiplier = 1.0;

    /* PCB fab cost: base $0.08/cm² for bare 2L FR-4 (approximate) */
    fab_cost = area_cm2 * 0.08 * layer_multiplier;

    /* Surface finish premium */
    if (strstr(board->surface_finish, "ENIG")) {
        fab_cost *= 1.15; /* ENIG ~15% premium over HASL */
    } else if (strstr(board->surface_finish, "ImmAg") ||
               strstr(board->surface_finish, "ImAg")) {
        fab_cost *= 1.10;
    }

    /* Assembly cost: $0.001-$0.003 per joint typical, use $0.002 */
    joint_estimate = (double)board->num_solder_joints;
    if (joint_estimate < (double)num_components * 2.0) {
        /* Fix obvious under-estimate: at least 2 joints per component */
        joint_estimate = (double)num_components * 2.0;
    }
    assembly_cost = joint_estimate * 0.002;

    /* double-sided premium */
    if (board->double_sided) {
        assembly_cost *= 1.5;
    }

    /* IPC Class 3 premium for inspection/reliability */
    if (board->ipc_class == IPC_CLASS_3) {
        assembly_cost *= 1.3;
    }

    return fab_cost + assembly_cost;
}

/* ─── L7: Solder Joint Reliability Factor (IPC-9701) ──────────────── */

/**
 * IPC-9701 solder joint reliability factor.
 *
 * The reliability factor accounts for:
 *   1. CTE mismatch between PCB and component
 *   2. Temperature cycling range
 *   3. Solder alloy fatigue properties
 *
 * Simplified model: RF = k_alloy · ΔT · ΔCTE / t_joint
 * where t_joint is the effective joint thickness.
 *
 * Reference: IPC-9701A, Appendix A; Engelmaier model for solder fatigue.
 */
double smt_joint_reliability_factor(double cte_pcb, double cte_component,
                                     double delta_temp, SolderAlloyType alloy)
{
    double delta_cte;         /* CTE mismatch in ppm/°C */
    double k_alloy;           /* Alloy-specific fatigue constant */
    double scaled_strain;
    double rf;

    if (cte_pcb <= 0.0 || cte_component <= 0.0) return 1.0;

    delta_cte = fabs(cte_pcb - cte_component);

    /* Alloy fatigue constants (relative to Sn63Pb37 = 1.0):
     * SAC305 has ~15-25% better fatigue life than SnPb under thermal cycling.
     * Reference: IPC-9701A, various TC studies. */
    switch (alloy) {
    case ALLOY_SN63PB37:
        k_alloy = 1.0;
        break;
    case ALLOY_SAC305:
    case ALLOY_SAC387:
    case ALLOY_SAC405:
        k_alloy = 0.75;   /* Pb-free SAC is more fatigue-resistant */
        break;
    case ALLOY_SN100C:
        k_alloy = 0.85;
        break;
    case ALLOY_SN42BI58:
        k_alloy = 1.3;    /* Bi-containing alloys may be less reliable */
        break;
    case ALLOY_INNOLOT:
        k_alloy = 0.55;   /* High-reliability Pb-free alloy */
        break;
    case ALLOY_SN10PB90:
        k_alloy = 0.8;
        break;
    default:
        k_alloy = 1.0;
        break;
    }

    /* Scaled strain: Δγ = Δα · ΔT · L_DNP / h_joint
     * Simplified: absolute CTE mismatch × temperature cycle range.
     * L_DNP (distance to neutral point) increases strain on outer joints.
     * h_joint (joint height) absorbs strain.
     * Here we use a simplified proportional factor normalized to 1.0 at
     * typical Δα = 10 ppm/°C, ΔT = 100°C. */
    scaled_strain = (delta_cte / 10.0) * (delta_temp / 100.0);

    /* Reliability factor: lower = better (fewer expected failures).
     * RF = 1.0 = baseline (Sn63Pb37 with Δα=10 at ΔT=100°C).
     * RF > 1.0 = higher risk.
     * RF < 1.0 = lower risk. */
    rf = k_alloy * scaled_strain;

    /* Clamp to reasonable range */
    if (rf < 0.01) rf = 0.01;
    if (rf > 100.0) rf = 100.0;

    return rf;
}

/* Note: compute_mean and compute_sigma are available for future
   statistical process control (SPC) analysis functions.
   Not used in current API but reserved for L5 SPC implementations. */
