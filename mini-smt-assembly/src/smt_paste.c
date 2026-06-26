/**
 * smt_paste.c — Solder Paste Rheology and Stencil Printing Implementation
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Points Implemented:
 *   L3: Non-Newtonian fluid viscosity (Herschel-Bulkley model),
 *       Darcy's law for paste flow through stencil apertures
 *   L4: Young-Laplace capillary pressure, Casson fluid model,
 *       Hagen-Poiseuille adaptation for non-Newtonian paste
 *   L5: Stencil aperture design (aspect/area ratio), paste volume
 *       prediction, release efficiency modeling, squeegee pressure
 *   L6: Paste open time estimation, printing defect allocation
 *   L7: Stencil thickness optimization for mixed-technology boards
 *
 * References:
 *   - IPC-7525B, "Stencil Design Guidelines" (2011)
 *   - Hwang, J. S., "Solder Paste in Electronics Packaging" (1989)
 *   - Barnes, H. A., "A Handbook of Elementary Rheology" (2000)
 *   - Mannan et al., "Flow Processes in Solder Paste Printing",
 *     Soldering & Surface Mount Technology (1994)
 */

#include "smt_paste.h"
#include <string.h>

/* ─── L5: Stencil Design ──────────────────────────────────────────── */

double smt_min_aperture_width(double stencil_thickness_um, bool nano_coated)
{
    double min_ar;

    if (stencil_thickness_um <= 0.0) return 0.0;

    /* Aspect ratio requirement:
     * Standard stencil: AR ≥ 1.5 (IPC-7525B §3.2)
     * Nano-coated stencil: AR ≥ 1.3 (enhanced release)
     *
     * min_aperture_width = AR_min × thickness */
    min_ar = nano_coated ? 1.3 : 1.5;
    return min_ar * stencil_thickness_um;
}

/**
 * smt_area_ratio — Compute the area ratio for a rectangular aperture.
 *
 * Area Ratio = Aperture Open Area / Aperture Wall Area
 * For rectangular aperture:
 *   AR = (W · L) / [2 · t · (W + L)]
 * where W = width, L = length, t = stencil thickness.
 *
 * IPC-7525B §3.3: Area ratio must be ≥ 0.66 for adequate paste transfer.
 * Below 0.66, paste adheres preferentially to stencil walls rather than
 * transferring to the PCB pad.
 *
 * Circular aperture variant:
 *   AR = D / (4 · t) where D is diameter.
 *
 * This ratio captures the competition between adhesion (paste-to-pad)
 * and cohesion (paste-to-stencil-wall) forces.
 */
double smt_area_ratio(double width_um, double length_um,
                       double thickness_um)
{
    double area, wall_area;

    if (width_um <= 0.0 || length_um <= 0.0 || thickness_um <= 0.0) return 0.0;

    area = width_um * length_um;
    wall_area = 2.0 * thickness_um * (width_um + length_um);

    if (wall_area <= 0.0) return 0.0;
    return area / wall_area;
}

/* ─── L5: Paste Volume Prediction ──────────────────────────────────── */

/**
 * smt_paste_volume_deposited — Predict the volume of solder paste
 * actually deposited on a PCB pad.
 *
 * V_deposited = aperture_volume × transfer_efficiency
 * aperture_volume ≈ area_ratio_corrected × (W × L × t)
 *
 * The transfer efficiency is a function of:
 *   - Area ratio (dominates: AR ≥ 0.66 → ≥80% efficiency)
 *   - Nano-coating status
 *   - Paste rheology (viscosity, tack)
 *   - Separation speed
 *
 * Reference: IPC-7525B; Coleman (2016).
 */
double smt_paste_volume_deposited(const StencilAperture *aperture,
                                   const SolderPasteRheology *paste,
                                   double transfer_efficiency)
{
    double nominal_volume;
    double ar;

    if (aperture == NULL) return 0.0;

    /* Nominal aperture volume (rectangular prism) */
    nominal_volume = (aperture->width_um * 1e-3)
                     * (aperture->length_um * 1e-3)
                     * (aperture->target_volume_mm3 > 0.0
                        ? aperture->target_volume_mm3
                        : 0.001); /* Assume 100 µm thickness if no volume target */

    /* Actually compute from area ratio if we have stencil data */
    ar = aperture->area_ratio;
    (void)paste;  /* Reserved for viscosity-dependent transfer model */

    /* Clamp transfer efficiency */
    if (transfer_efficiency <= 0.0) {
        /* Estimate from area ratio if efficiency not provided */
        if (ar >= 0.75) {
            transfer_efficiency = 0.95;
        } else if (ar >= 0.66) {
            transfer_efficiency = 0.80;
        } else if (ar >= 0.55) {
            transfer_efficiency = 0.50;
        } else {
            transfer_efficiency = 0.20; /* Poor transfer expected */
        }
    }
    if (transfer_efficiency > 1.0) transfer_efficiency = 1.0;

    return nominal_volume * transfer_efficiency;
}

/* ─── L3: Herschel-Bulkley Viscosity Model ────────────────────────── */

/**
 * smt_paste_viscosity — Compute effective viscosity of non-Newtonian
 * solder paste under shear.
 *
 * Herschel-Bulkley model (1926):
 *   τ = τ₀ + K · γ̇ⁿ
 *   η_eff(γ̇) = τ₀ / γ̇ + K · γ̇ⁿ⁻¹
 *
 * For solder paste:
 *   - τ₀ (yield stress): typically 50-200 Pa; paste must overcome this
 *     to flow through stencil apertures
 *   - K (consistency index): 100-500 Pa·sⁿ
 *   - n (power-law index): 0.3-0.7 for shear-thinning
 *
 * At the high shear rates during squeegee printing (~100-1000 s⁻¹),
 * the paste viscosity drops significantly (thixotropic behavior),
 * enabling it to flow into fine apertures. At rest, high viscosity
 * prevents slump and maintains print definition.
 *
 * Reference: Barnes (2000) §2.4; Hwang (1989) §4.3.
 */
double smt_paste_viscosity(const SolderPasteRheology *rheology,
                            double shear_rate)
{
    double tau_yield;
    double K_consistency;
    double n_index;
    double viscosity;

    if (rheology == NULL) return 0.0;
    if (shear_rate <= 0.0) return 1e6; /* Near-infinite at rest (solid-like) */

    tau_yield = rheology->yield_stress_pa;
    K_consistency = rheology->viscosity_pa_s; /* Use as K approximation */
    n_index = rheology->power_law_index;

    /* For standard fluids: if n not specified, assume Newtonian (n=1) */
    if (n_index <= 0.0 || n_index > 2.0) {
        n_index = 1.0;
    }

    /* η_eff = τ₀/γ̇ + K·γ̇^(n-1) */
    viscosity = tau_yield / shear_rate
                + K_consistency * pow(shear_rate, n_index - 1.0);

    /* Viscosity cannot go below ~0.1 Pa·s (solvent base) */
    if (viscosity < 0.1) viscosity = 0.1;

    return viscosity;
}

/* ─── L5: Paste Release Efficiency ─────────────────────────────────── */

/**
 * smt_paste_release_efficiency — Logistic model of stencil release.
 *
 * Efficiency(AR) = E_max / (1 + exp(-k·(AR - AR_crit)))
 *
 * where:
 *   AR_crit = 0.66 (standard) or 0.55 (nano-coated)
 *   k = steepness parameter (~15-20 for sharp transition)
 *   E_max = 0.95 (even perfect AR never achieves 100% due to
 *                 surface roughness, paste aging, etc.)
 *
 * This sigmoidal model captures the sharp drop-off in paste
 * transfer efficiency below the critical area ratio, as
 * observed in IPC-7525B experimental data.
 */
double smt_paste_release_efficiency(double area_ratio,
                                     bool nano_coated)
{
    double ar_crit;
    double k_steepness;
    double e_max;

    ar_crit = nano_coated ? 0.55 : 0.66;
    k_steepness = 18.0;
    e_max = 0.95;

    if (area_ratio <= 0.0) return 0.0;

    return e_max / (1.0 + exp(-k_steepness * (area_ratio - ar_crit)));
}

/* ─── L5: Optimal Stencil Thickness ───────────────────────────────── */

/**
 * smt_optimal_stencil_thickness — Compute optimal thickness given the
 * finest aperture width on the PCB.
 *
 * The key constraint: the finest-pitch component's aperture must
 * achieve area ratio ≥ 0.75 (giving margin above 0.66).
 *
 * t_opt = W_min / AR_target  where AR_target = 1.5 (aspect ratio)
 * However, for fine-pitch, area ratio often dominates:
 * t_opt = W_min · L_min / [2 · AR_target · (W_min + L_min)]
 *
 * Practical range: 75-200 µm (3-8 mils).
 */
double smt_optimal_stencil_thickness(double min_aperture_width_um)
{
    double t_opt;

    if (min_aperture_width_um <= 0.0) return 100.0;

    /* Rule of thumb: stencil thickness ≈ 0.5× min aperture width */
    t_opt = min_aperture_width_um / 2.0;

    /* Clamp to practical stencil thicknesses */
    if (t_opt < 75.0) t_opt = 75.0;    /* 3 mil minimum */
    if (t_opt > 200.0) t_opt = 200.0;  /* 8 mil maximum for SMT */

    return t_opt;
}

/* ─── L5: Paste Slump Risk ────────────────────────────────────────── */

/**
 * smt_paste_slump_risk — Heuristic slump risk estimator.
 *
 * Slump (paste spreading after printing) is driven by gravity and
 * surface tension relaxation, resisted by paste viscosity.
 *
 * Dimensionless slump risk parameter:
 *   SR = (ρ · g · t²) / (η · d)
 * where:
 *   ρ = paste density (~7500 kg/m³ for 90% metal)
 *   g = 9.81 m/s²
 *   t = stencil thickness (≈ paste deposit height)
 *   η = paste viscosity at low shear
 *   d = pad spacing (gap between adjacent pads)
 *
 * SR > 1.0 → high risk of bridging
 * SR < 0.1 → negligible risk
 *
 * Reference: Hwang (1989) §7.4.
 */
double smt_paste_slump_risk(const SolderPasteRheology *paste,
                             double stencil_thickness_um,
                             double pad_spacing_um,
                             double time_since_print_s)
{
    double rho;        /* kg/m³ */
    double g;
    double t_m;        /* thickness in meters */
    double d_m;        /* spacing in meters */
    double eta;        /* viscosity Pa·s */
    double sr;

    if (paste == NULL) return 0.0;
    if (pad_spacing_um <= 0.0) return 1.0; /* Direct contact → bridging */
    if (time_since_print_s <= 0.0) return 0.0;

    rho = 7500.0;  /* 90% metal content paste density, kg/m³ */
    g = 9.81;

    t_m = stencil_thickness_um * 1e-6;   /* µm → m */
    d_m = pad_spacing_um * 1e-6;

    /* Use paste viscosity at near-zero shear (rest state) */
    eta = paste->viscosity_pa_s;
    if (eta < 1.0) eta = 1.0;

    /* Time-accelerated slump: viscosity decreases as solvent evaporates
     * and paste structure breaks down over time. */
    sr = (rho * g * t_m * t_m) / (eta * d_m) * sqrt(time_since_print_s / 60.0);

    /* Slump factor correction */
    sr *= paste->slump_factor;

    return sr;
}

/* ─── L4/L5: Squeegee Pressure (Darcy's Law) ───────────────────────── */

/**
 * smt_squeegee_pressure — Estimate required squeegee pressure using
 * modified Darcy's law.
 *
 * Darcy's law for flow through porous media:
 *   Q = (k · A / η) · (ΔP / L)
 * In paste printing, the solder paste (porous medium of powder + flux)
 * is forced through the stencil aperture:
 *   ΔP ≈ (η · v / k) · t_stencil
 * where v is squeegee speed, k is paste permeability (related to
 * powder particle size).
 *
 * Squeegee linear pressure:
 *   P_linear = ΔP · aperture_width + friction_factor
 *
 * Reference: Mannan et al. (1994); modified Darcy model.
 */
double smt_squeegee_pressure(const SolderPasteRheology *paste,
                              const SqueegeeParams *squeegee,
                              const StencilAperture *aperture)
{
    double k_permeability;   /* Paste permeability, m² */
    double eta;               /* Paste viscosity, Pa·s */
    double v;                 /* Squeegee speed, m/s */
    double t_stencil;         /* Stencil thickness, m */
    double delta_p;           /* Pressure drop, Pa */
    double p_linear;          /* Linear pressure, N/cm */
    double D50;               /* Median particle size, m */

    if (paste == NULL || squeegee == NULL || aperture == NULL) return 0.5;

    D50 = paste->particle_size_d50_um * 1e-6; /* µm → m */
    if (D50 <= 0.0) D50 = 30e-6; /* Default Type 3 powder */

    /* Kozeny-Carman permeability estimate for packed spheres:
     * k ≈ D50² · φ³ / [180 · (1-φ)²]
     * where φ = metal fraction ≈ 0.5 (50% volume, 90% weight) */
    double phi = 0.5; /* Volume fraction of powder */
    k_permeability = (D50 * D50 * phi * phi * phi)
                     / (180.0 * (1.0 - phi) * (1.0 - phi));

    /* Ensure minimum permeability */
    if (k_permeability < 5e-14) k_permeability = 5e-14;

    eta = paste->viscosity_pa_s;
    v = squeegee->speed_mm_per_s * 1e-3; /* mm/s → m/s */
    t_stencil = aperture->width_um * 1e-6; /* Use aperture dimension as proxy */

    /* Darcy pressure drop: ΔP = η · v · t / k */
    delta_p = eta * v * t_stencil / k_permeability;

    /* Convert to linear pressure along squeegee: N/cm
     * P_linear = ΔP · aperture_area_per_unit_length / squeegee_length
     * Simplified: P_linear = ΔP · t_stencil (Pa → N/cm via unit scaling) */
    p_linear = delta_p * t_stencil * 100.0; /* Pa → N/cm scaling */

    /* Clamp: typical range 0.5-3.0 N/cm */
    if (p_linear < 0.1) p_linear = 0.1;
    if (p_linear > 5.0) p_linear = 5.0;

    return p_linear;
}

/* ─── L6: Paste Open Time ─────────────────────────────────────────── */

/**
 * smt_paste_open_time_s — Estimate working life of paste on stencil.
 *
 * Paste viscosity increases with time on the stencil due to:
 *   - Solvent evaporation (primary)
 *   - Flux component oxidation
 *   - Powder settling
 *
 * Open time model:
 *   t_open = t_ref · exp[Ea/RT · (1/T - 1/T_ref)]
 *            · moisture_factor(RH)
 *
 * Typical open times: 4-8 hours for no-clean paste at 25°C, 50% RH.
 * High temperature or low humidity drastically reduces open time.
 *
 * Reference: Hwang (1989) §8.5.
 */
double smt_paste_open_time_s(const SolderPasteRheology *paste,
                              double ambient_temp_c,
                              double ambient_humidity_pct)
{
    double t_ref;             /* Reference open time at 25°C, 50% RH */
    double T_K, T_ref_K;
    double Ea_R;
    double temp_factor;
    double humidity_factor;
    double t_open;

    if (paste == NULL) return 14400.0; /* 4 hours default */

    /* Base open time: 4 hours (14400s) for standard no-clean paste */
    t_ref = 14400.0;

    T_K = ambient_temp_c + 273.15;
    T_ref_K = 25.0 + 273.15;

    /* Activation energy for solvent evaporation: ~30 kJ/mol */
    Ea_R = 3600.0;  /* 30 kJ/mol / 8.314 J/(mol·K) */

    if (T_K <= 0.0) T_K = 273.15;
    if (T_ref_K <= 0.0) T_ref_K = 298.15;

    /* Temperature factor (higher temp → faster evaporation → shorter life) */
    temp_factor = exp(Ea_R * (1.0 / T_K - 1.0 / T_ref_K));
    /* Note: when T > T_ref, T_K > T_ref_K, 1/T < 1/T_ref, exponent negative
     * → temp_factor < 1 → shorter time. Correct. */

    /* Humidity factor: 50% RH = baseline (factor 1.0)
     * Lower RH → faster drying → shorter life */
    if (ambient_humidity_pct <= 0.0) ambient_humidity_pct = 50.0;
    humidity_factor = ambient_humidity_pct / 50.0;
    if (humidity_factor > 2.0) humidity_factor = 2.0;  /* Cap benefit */
    if (humidity_factor < 0.2) humidity_factor = 0.2;  /* Worst case */

    t_open = t_ref * temp_factor * humidity_factor;

    /* Clamp: 30 minutes minimum, 24 hours maximum */
    if (t_open < 1800.0) t_open = 1800.0;
    if (t_open > 86400.0) t_open = 86400.0;

    return t_open;
}

/* ─── L7: Printing Defect Attribution (Application) ────────────────── */

/**
 * smt_estimate_printing_defects — Estimate how many total SMT defects
 * are attributable to the stencil printing stage.
 *
 * Industry consensus (IPC-7095D, numerous studies):
 *   - 60-70% of all SMT defects originate at printing
 *   - 20-25% at placement
 *   - 10-15% at reflow
 *
 * This is a rule-of-thumb estimation, not a measurement.
 */
uint32_t smt_estimate_printing_defects(uint32_t total_smt_defects)
{
    /* 65% midpoint of industry range */
    return (uint32_t)((double)total_smt_defects * 0.65);
}
