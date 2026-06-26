/**
 * smt_paste.h — Solder Paste Rheology and Stencil Printing
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Coverage:
 *   L1 Definitions: Solder paste composition (alloy powder + flux vehicle),
 *                   rheology (viscosity, thixotropy, slump, tack),
 *                   stencil parameters (thickness, aperture, aspect ratio,
 *                   area ratio), squeegee (metal vs. polyurethane, angle, pressure)
 *   L2 Core Concepts: Paste release from stencil apertures, rheological
 *                   behavior during printing (shear thinning), flux activity
 *                   timing, paste shelf life and cold storage
 *   L3 Math Structures: Non-Newtonian fluid mechanics (power-law, Herschel-Bulkley),
 *                   Darcy's law for paste flow through stencil, Young-Laplace
 *   L4 Fundamental Laws: Darcy's law, Young-Laplace equation, Casson fluid
 *                   model, Hagen-Poiseuille (modified for non-Newtonian)
 *   L5 Algorithms: Stencil aperture design, paste volume prediction,
 *                   area ratio optimization
 *
 * References:
 *   - IPC-7525B, "Stencil Design Guidelines" (2011)
 *   - IPC-J-STD-005A, "Requirements for Soldering Pastes" (2012)
 *   - Hwang, J. S., "Solder Paste in Electronics Packaging" (1989)
 *   - Barnes, H. A., "A Handbook of Elementary Rheology" (2000)
 */

#ifndef SMT_PASTE_H
#define SMT_PASTE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include "smt_core.h"    /* SolderAlloyType, SmdChipSize, etc. */

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L1: Solder Paste Definitions ────────────────────────────────── */

/** Solder paste composition by weight percentage */
typedef struct {
    SolderAlloyType alloy;
    double alloy_weight_pct;          /* Typically 85-92% (metal content) */
    double flux_weight_pct;           /* Typically 8-15% */
    double rosin_resin_pct;           /* Within flux fraction */
    double activator_pct;             /* Activator within flux */
    double solvent_pct;               /* Solvent within flux */
    SolderPowderType powder_type;     /* Powder particle size distribution */
    double particle_size_d50_um;      /* Median particle diameter */
} SolderPasteComposition;

/** Solder paste rheology model parameters */
typedef struct {
    double viscosity_pa_s;            /* Dynamic viscosity at reference shear rate */
    double reference_shear_rate;      /* Shear rate at which viscosity is measured */
    double yield_stress_pa;           /* Herschel-Bulkley yield stress (if applicable) */
    double power_law_index;           /* n < 1 for shear-thinning (most pastes) */
    double thixotropy_index;          /* Ratio of low-shear to high-shear viscosity */
    double temperature_coeff;         /* Viscosity temperature coefficient (1/K) */
    double slump_factor;              /* Slump tendency (0.0-1.0), lower = better */
    double tack_force_mN;             /* Tackiness force at 25°C (milli-Newtons) */
    double particle_size_d50_um;     /* Median particle diameter (e.g., 30 for Type 3) */
} SolderPasteRheology;

/** Stencil physical parameters */
typedef struct {
    double thickness_um;              /* Stencil thickness, typically 100-150 µm */
    double min_aperture_width_um;     /* Minimum aperture width (depends on thickness) */
    char material[32];                /* "Stainless Steel 304", "Nickel", "Polyimide" */
    char manufacturing[32];           /* "Laser-cut", "Electroformed", "Chemical etch" */
    bool electro_polished;            /* Smooths aperture walls for better release */
    bool nano_coated;                 /* Nano-coating for reduced adhesion */
    double tension_N_per_cm;          /* Mesh tension if using framed stencil */
} StencilSpec;

/** Single stencil aperture geometry (L1) */
typedef struct {
    double width_um;                  /* Aperture width */
    double length_um;                 /* Aperture length */
    double wall_angle_deg;            /* Taper angle (90° = straight wall) */
    double corner_radius_um;          /* Corner rounding radius */
    double aspect_ratio;              /* width / thickness (must be ≥ 1.5 per IPC) */
    double area_ratio;                /* aperture_area / wall_area (must be ≥ 0.66) */
    double target_volume_mm3;         /* Target solder paste volume */
} StencilAperture;

/** Squeegee parameters */
typedef struct {
    double angle_deg;                 /* Attack angle, typically 45-60° */
    double pressure_N_per_cm;         /* Linear pressure along squeegee */
    double speed_mm_per_s;            /* Printing speed, typically 20-80 mm/s */
    char material[32];                /* "Polyurethane", "Metal" */
    double durometer;                 /* Shore A hardness (polyurethane: 70-90) */
} SqueegeeParams;

/** Solder paste printing process parameters */
typedef struct {
    StencilSpec stencil;
    SqueegeeParams squeegee;
    double separation_speed_mm_per_s; /* Stencil-PCB separation speed after print */
    double snap_off_distance_um;      /* Gap between stencil and PCB (contact = 0) */
    double print_cycle_time_s;        /* Total cycle time per print */
    double alignment_tolerance_um;    /* Stencil-to-PCB alignment accuracy */
    double under_stencil_clean_freq;  /* Cleaning every N prints */
    double ambient_temp_c;            /* Printing environment temperature */
    double ambient_humidity_pct;      /* Printing environment humidity */
} PastePrintParams;

/** Paste print quality result */
typedef struct {
    double volume_transfer_efficiency; /* Actual volume / target volume */
    double area_coverage_pct;          /* Pad coverage percentage */
    double height_uniformity_pct;      /* Paste height consistency */
    bool bridging_detected;            /* Short between adjacent pads */
    bool insufficient_detected;        /* Too little paste */
    bool smear_detected;               /* Paste smeared across PCB */
} PastePrintResult;

/* ─── L5 API: Stencil Design and Paste Engineering ────────────────── */

/**
 * Compute minimum aperture width for given stencil thickness.
 * IPC-7525B guideline: aperture width ≥ 1.5 × thickness for good release.
 * For nano-coated stencils: aperture width ≥ 1.3 × thickness.
 *
 * aspect_ratio = aperture_width / stencil_thickness
 *
 * Reference: IPC-7525B §3.2.
 * Complexity: O(1)
 */
double smt_min_aperture_width(double stencil_thickness_um,
                               bool nano_coated);

/**
 * Compute area ratio for a stencil aperture.
 * Area ratio = aperture_open_area / aperture_wall_area.
 * For rectangular apertures: AR = (W·L) / (2·t·(W+L))
 * Must be ≥ 0.66 per IPC-7525B for adequate paste transfer.
 *
 * Reference: IPC-7525B §3.3; Coleman, "Stencil Design for SMT" (2016).
 * Complexity: O(1)
 */
double smt_area_ratio(double width_um, double length_um,
                       double thickness_um);

/**
 * Predict solder paste volume deposited on a pad.
 * V_deposited = AR_coeff × aperture_volume × transfer_efficiency(T, RH, paste_age)
 * where AR_coeff depends on area ratio and transfer_efficiency
 * accounts for stencil release dynamics.
 *
 * Reference: IPC-7525B, Hwang (1989) §5.
 * Complexity: O(1)
 */
double smt_paste_volume_deposited(const StencilAperture *aperture,
                                   const SolderPasteRheology *paste,
                                   double transfer_efficiency);

/**
 * Calculate the Herschel-Bulkley viscosity for non-Newtonian paste.
 * τ = τ₀ + K·γ̇ⁿ
 * where τ is shear stress, τ₀ is yield stress, K is consistency,
 * γ̇ is shear rate, n is power-law index.
 * Effective viscosity: η = τ/γ̇ = τ₀/γ̇ + K·γ̇ⁿ⁻¹
 *
 * Reference: Barnes (2000), §2.4; Herschel & Bulkley (1926).
 * Complexity: O(1)
 */
double smt_paste_viscosity(const SolderPasteRheology *rheology,
                            double shear_rate);

/**
 * Predict paste release efficiency based on area ratio.
 * Empirical model fitted to IPC-7525B guidelines:
 * Efficiency = 1 / (1 + exp(-k·(AR - AR_crit)))
 * where AR_crit ≈ 0.66 for standard stencils.
 *
 * Complexity: O(1)
 */
double smt_paste_release_efficiency(double area_ratio,
                                     bool nano_coated);

/**
 * Compute optimal stencil thickness for a given minimum aperture width.
 * t_opt = W_min / AR_target where AR_target = 0.75 (gives margin above 0.66).
 *
 * Complexity: O(1)
 */
double smt_optimal_stencil_thickness(double min_aperture_width_um);

/**
 * Estimate paste slump between adjacent pads.
 * Slump risk depends on paste rheology, pad spacing, and time.
 * risk = (slump_factor · t² · g · ρ) / (η · pad_spacing)
 * where t = time since printing, g = gravity, ρ = density, η = viscosity.
 *
 * Complexity: O(1)
 */
double smt_paste_slump_risk(const SolderPasteRheology *paste,
                             double stencil_thickness_um,
                             double pad_spacing_um,
                             double time_since_print_s);

/**
 * Compute required squeegee pressure for full aperture fill.
 * P_required ∝ η · v / (aperture_area · stencil_thickness)
 * based on modified Darcy's law for paste flow.
 *
 * Reference: Mannan et al., "Flow Processes in Solder Paste Printing",
 * Soldering & Surface Mount Technology (1994).
 *
 * Complexity: O(1)
 */
double smt_squeegee_pressure(const SolderPasteRheology *paste,
                              const SqueegeeParams *squeegee,
                              const StencilAperture *aperture);

/**
 * Calculate paste open time (working life on stencil).
 * Open time equation: t_open = t_0 · exp(-k_viscosity · η_0 / η(t))
 * where viscosity increases due to solvent evaporation.
 * Evaporation rate follows Arrhenius: k_evap ∝ exp(E_a/RT).
 *
 * Reference: Hwang (1989) §8.
 * Complexity: O(1)
 */
double smt_paste_open_time_s(const SolderPasteRheology *paste,
                              double ambient_temp_c,
                              double ambient_humidity_pct);

/**
 * Compute soldering defects attributable to printing stage.
 * Per industry studies: ~60-70% of all SMT defects originate at
 * the stencil printing stage.
 * Estimate = total_defects × printing_contribution_factor.
 *
 * Reference: IPC-7095D, "Design and Assembly Process Implementation
 * for BGAs" (2019).
 *
 * Complexity: O(1)
 */
uint32_t smt_estimate_printing_defects(uint32_t total_smt_defects);

#endif /* SMT_PASTE_H */
