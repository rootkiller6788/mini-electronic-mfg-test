/**
 * smt_intermetallic.c — Intermetallic Compound Growth and Solder Joint
 * Reliability in SMT Assembly
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Points Implemented:
 *   L1: Intermetallic compound (IMC) definitions: Cu6Sn5, Cu3Sn,
 *       Ag3Sn, Ni3Sn4; IMC thickness measurement
 *   L2: IMC formation mechanism during reflow and aging
 *   L3: Diffusion equation (Fick's laws) for IMC growth;
 *       Arrhenius temperature dependence
 *   L4: Fick's second law (parabolic growth), Arrhenius rate law,
 *       Hall-Petch relation (IMC grain size → strength)
 *   L5: IMC thickness prediction after thermal aging,
 *       optimal IMC thickness range
 *   L6: SAC305 vs. SnPb IMC comparison
 *   L7: Automotive thermal cycling IMC reliability assessment
 *   L8: Void formation impact on IMC growth rate
 *
 * References:
 *   - Laurila et al., "Interfacial reactions between lead-free
 *     solders and common base materials", Materials Science &
 *     Engineering: R: Reports, 49(1-2):1-60, 2005.
 *   - Tu, K-N., "Solder Joint Technology: Materials, Properties,
 *     and Reliability" (2007), Springer.
 *   - IPC-9701A, "Performance Test Methods for Solder Attachments"
 *   - JEDEC JESD22-A104D, "Temperature Cycling" (2009)
 */

#include "smt_core.h"
#include <string.h>

/* ─── L1: IMC Type Definitions ────────────────────────────────────── */

/** Intermetallic compound types encountered in SAC solder joints */
typedef enum {
    IMC_CU6SN5 = 0,       /* η-phase, scallop-type at Cu interface */
    IMC_CU3SN,            /* ε-phase, forms between Cu6Sn5 and Cu */
    IMC_AG3SN,            /* Plate-like in bulk solder (SAC) */
    IMC_NI3SN4,           /* Ni barrier finish → Ni3Sn4 */
    IMC_AU_SN,            /* Gold embrittlement compound */
    IMC_AGS_SN,           /* Ag-Sn intermetallic (generic) */
    IMC_TYPE_COUNT
} ImcType;

/** IMC layer measurement */
typedef struct {
    ImcType type;
    double thickness_um;            /* Average IMC thickness */
    double std_deviation_um;        /* Thickness uniformity */
    double aging_time_hours;        /* Thermal aging time */
    double aging_temperature_c;     /* Aging temperature */
} ImcLayer;

/* ─── L1: IMC Property Database ─────────────────────────────────────── */

/** IMC material properties */
typedef struct {
    ImcType type;
    double density_g_per_cm3;
    double youngs_modulus_gpa;
    double hardness_hv;             /* Vickers hardness */
    double electrical_resistivity_uohm_cm; /* µΩ·cm */
    double thermal_expansion_ppm_per_k; /* CTE */
    double fracture_toughness_mpa_sqrt_m; /* K_IC */
    const char *crystal_structure;  /* e.g., "monoclinic η-Cu6Sn5" */
} ImcProperties;

/**
 * Lookup IMC properties from materials database.
 *
 * Cu6Sn5: η-phase, monoclinic at room temp, hexagonal >186°C.
 *   Forms first during soldering. Scallop morphology.
 *   Young's modulus: ~112 GPa; Hardness: ~378 HV.
 *
 * Cu3Sn: ε-phase, orthorhombic. Forms between Cu6Sn5 and Cu
 *   during solid-state aging. More brittle than Cu6Sn5.
 *   Young's modulus: ~134 GPa; Hardness: ~350 HV.
 *
 * Ag3Sn: plate-like intermetallic in Sn-Ag-Cu solders.
 *   Fine Ag3Sn dispersion strengthens the solder joint.
 *   Young's modulus: ~125 GPa; Hardness: ~145 HV.
 *
 * Reference: Laurila et al. (2005), Tables 2-4.
 */
ImcProperties smt_imc_properties(ImcType imc_type)
{
    ImcProperties prop;
    memset(&prop, 0, sizeof(prop));
    prop.type = imc_type;

    switch (imc_type) {
    case IMC_CU6SN5:
        prop.density_g_per_cm3 = 8.28;
        prop.youngs_modulus_gpa = 112.3;
        prop.hardness_hv = 378.0;
        prop.electrical_resistivity_uohm_cm = 17.5;
        prop.thermal_expansion_ppm_per_k = 16.3;
        prop.fracture_toughness_mpa_sqrt_m = 1.4;
        prop.crystal_structure = "monoclinic η-Cu6Sn5";
        break;
    case IMC_CU3SN:
        prop.density_g_per_cm3 = 8.90;
        prop.youngs_modulus_gpa = 134.2;
        prop.hardness_hv = 350.0;
        prop.electrical_resistivity_uohm_cm = 8.9;
        prop.thermal_expansion_ppm_per_k = 19.0;
        prop.fracture_toughness_mpa_sqrt_m = 1.7;
        prop.crystal_structure = "orthorhombic ε-Cu3Sn";
        break;
    case IMC_AG3SN:
        prop.density_g_per_cm3 = 9.86;
        prop.youngs_modulus_gpa = 125.0;
        prop.hardness_hv = 145.0;
        prop.electrical_resistivity_uohm_cm = 5.8;
        prop.thermal_expansion_ppm_per_k = 12.5;
        prop.fracture_toughness_mpa_sqrt_m = 2.3;
        prop.crystal_structure = "orthorhombic Ag3Sn";
        break;
    case IMC_NI3SN4:
        prop.density_g_per_cm3 = 8.65;
        prop.youngs_modulus_gpa = 140.0;
        prop.hardness_hv = 440.0;
        prop.electrical_resistivity_uohm_cm = 28.5;
        prop.thermal_expansion_ppm_per_k = 13.7;
        prop.fracture_toughness_mpa_sqrt_m = 3.5;
        prop.crystal_structure = "monoclinic Ni3Sn4";
        break;
    case IMC_AU_SN:
        prop.density_g_per_cm3 = 14.5;
        prop.youngs_modulus_gpa = 90.0;
        prop.hardness_hv = 120.0;
        prop.electrical_resistivity_uohm_cm = 10.0;
        prop.thermal_expansion_ppm_per_k = 14.0;
        prop.fracture_toughness_mpa_sqrt_m = 2.0;
        prop.crystal_structure = "hexagonal AuSn4";
        break;
    default:
        prop.density_g_per_cm3 = 8.0;
        prop.youngs_modulus_gpa = 100.0;
        prop.hardness_hv = 200.0;
        prop.crystal_structure = "unknown";
        break;
    }
    return prop;
}

/* ─── L3/L4: IMC Growth Kinetics (Fick's Diffusion Law) ───────────── */

/**
 * smt_imc_growth_thickness — Predict IMC thickness after isothermal aging.
 *
 * IMC growth follows parabolic kinetics (Fick's second law with
 * diffusion-controlled growth):
 *
 *   X(t) = X₀ + √(K · t)
 *
 * where:
 *   X(t) = IMC thickness at time t
 *   X₀   = initial IMC thickness (as-reflowed)
 *   K    = growth rate constant (μm²/s or μm²/hr)
 *   t    = aging time
 *
 * The growth rate constant K follows Arrhenius temperature
 * dependence:
 *
 *   K(T) = K₀ · exp(-Q/(R·T))
 *
 * where:
 *   K₀ = pre-exponential factor
 *   Q  = activation energy for diffusion (~50-100 kJ/mol for Cu-Sn)
 *   R  = universal gas constant = 8.314 J/(mol·K)
 *   T  = absolute temperature (K)
 *
 * Typical values for Cu6Sn5 growth in SAC305/Cu interface:
 *   Q ≈ 85 kJ/mol
 *   K₀ ≈ 0.1-1.0 cm²/s  (varies by interface condition)
 *
 * Reference: Laurila et al. (2005), §3.2; Tu (2007) §5.3.
 */
double smt_imc_growth_thickness(double initial_thickness_um,
                                 double growth_rate_constant_um2_per_hr,
                                 double aging_time_hours)
{
    double growth_contribution;

    if (aging_time_hours < 0.0) return initial_thickness_um;
    if (growth_rate_constant_um2_per_hr < 0.0) return initial_thickness_um;

    /* Parabolic growth: X(t) = X₀ + √(K·t) */
    growth_contribution = sqrt(growth_rate_constant_um2_per_hr * aging_time_hours);

    return initial_thickness_um + growth_contribution;
}

/**
 * smt_imc_growth_rate — Compute IMC growth rate via Arrhenius law.
 *
 * K(T) = K₀ · exp(-Q/(R·T))
 *
 * where T is in Kelvin.
 *
 * Reference: Laurila et al. (2005), Eq. 1; standard Arrhenius.
 */
double smt_imc_growth_rate(double pre_exponential_um2_per_hr,
                            double activation_energy_kj_per_mol,
                            double temperature_c)
{
    double T_K;
    double R;
    double exponent;

    if (pre_exponential_um2_per_hr <= 0.0) return 0.0;

    T_K = temperature_c + 273.15;
    if (T_K <= 0.0) return 0.0;

    R = 8.314e-3;  /* kJ/(mol·K) */

    exponent = -activation_energy_kj_per_mol / (R * T_K);

    /* Prevent underflow */
    if (exponent < -50.0) return 0.0;

    return pre_exponential_um2_per_hr * exp(exponent);
}

/**
 * smt_imc_critical_thickness — Compute the critical IMC thickness at
 * which solder joint reliability degrades significantly.
 *
 * From fracture mechanics and experimental data:
 *   - Cu6Sn5: critical ~5-10 µm (brittle fracture dominates)
 *   - Cu3Sn: critical ~3-5 µm (more brittle than Cu6Sn5)
 *   - Total IMC: critical ~8-15 µm for SAC solders
 *
 * Below critical thickness: IMC provides metallurgical bond strength.
 * Above critical thickness: IMC brittleness dominates, cracking
 * initiates at IMC/solder interface under thermal stress.
 *
 * The Hall-Petch relationship connects IMC grain size to strength:
 *   σ_y = σ₀ + k_HP / √d
 * where d is grain diameter. Fine-grained IMC is stronger but
 * grain growth during aging coarsens the microstructure.
 *
 * Reference: Tu (2007) §9; Frear et al., "The Mechanics of Solder
 * Alloy Interconnects" (1994) §5.
 */
double smt_imc_critical_thickness(SolderAlloyType alloy)
{
    switch (alloy) {
    case ALLOY_SAC305:
    case ALLOY_SAC387:
    case ALLOY_SAC405:
        /* SAC joints: total IMC > 10 µm indicates potential
         * embrittlement. Allow slightly more for automotive
         * thermal cycling (HTS). Higher Ag content promotes
         * thicker IMC at interface. */
        return 10.0;
    case ALLOY_SN63PB37:
        /* SnPb eutectic forms thinner IMC but Pb-rich layer
         * can cause interface weakness above ~8 µm. */
        return 8.0;
    case ALLOY_SN100C:
        /* Low-Ag, Ni-stabilized: more resistant to IMC coarsening,
         * critical ~12 µm due to finer grain structure. */
        return 12.0;
    case ALLOY_SN42BI58:
        /* Bi-containing: critical ~6 µm (bismuth embrittlement risk) */
        return 6.0;
    case ALLOY_INNOLOT:
        /* High-reliability alloy: critical ~15 µm due to
         * microalloying with Ni, Sb that stabilizes the interface. */
        return 15.0;
    default:
        return 10.0;
    }
}

/* ─── L5: IMC Thickness Estimation from Process Parameters ─────────── */

/**
 * smt_imc_thickness_after_assembly — Estimate Cu6Sn5 IMC thickness
 * immediately after reflow (as-soldered condition).
 *
 * During the reflow process, Cu6Sn5 IMC forms at the solder-Cu
 * interface. The growth follows diffusion-controlled kinetics with
 * Arrhenius temperature dependence:
 *
 *   X_as_reflowed ≈ X₀ + K₀ · √(TAL) · exp(-Ea/(R·T_peak))
 *
 * where:
 *   X₀ = 0.8 µm (minimum from initial wetting)
 *   K₀ = 3500 µm/√s (pre-exponential factor for liquid-state growth)
 *   Ea/R ≈ 5000 K (activation energy / gas constant for Cu-Sn diffusion)
 *   TAL in seconds, T_peak in Kelvin
 *
 * Typical as-reflowed IMC thickness: 1.5-4.0 µm for SAC305 on Cu.
 *
 * Reference: Lee (2002) §6.3; Laurila et al. (2005);
 *           K. N. Tu, "Solder Joint Technology" (2007) §5.
 */
double smt_imc_thickness_after_assembly(double tal_seconds,
                                         double peak_temperature_c)
{
    double T_peak_K;
    double tal_root;
    double diffusivity_factor;

    if (tal_seconds <= 0.0) return 0.8;  /* Minimum from wetting only */
    if (peak_temperature_c <= 200.0) return 0.5;

    T_peak_K = peak_temperature_c + 273.15;
    tal_root = sqrt(tal_seconds);

    /* Arrhenius diffusivity: D(T) ∝ exp(-Ea/(R·T))
     * Ea/R ≈ 5000 K for Cu dissolution in liquid Sn. */
    diffusivity_factor = exp(-5000.0 / T_peak_K);

    /* Growth: X ≈ 0.8 + 3500 · √(TAL) · D(T) */
    return 0.8 + 3500.0 * tal_root * diffusivity_factor;
}

/* ─── L7: Automotive Thermal Cycling IMC Reliability ──────────────── */

/**
 * smt_imc_reliability_index — Compute a reliability index for solder
 * joints under thermal cycling conditions.
 *
 * The reliability index combines:
 *   1. IMC thickness relative to critical value
 *   2. Temperature cycling range
 *   3. CTE mismatch
 *
 * RI = (X_imc / X_crit) × (ΔT / ΔT_ref) × (ΔCTE / ΔCTE_ref)
 *
 * RI > 1.0 → high risk of thermal fatigue failure
 * RI < 0.5 → good reliability margin
 *
 * This simplified index captures the Engelmaier fatigue model's
 * key dependencies. It is used for initial reliability screening
 * before detailed FEA (finite element analysis).
 *
 * Reference: IPC-9701A, Appendix A; Engelmaier, "Fatigue Life of
 * Leadless Chip Carrier Solder Joints", IEEE Trans. CHMT (1983).
 */
double smt_imc_reliability_index(double imc_thickness_um,
                                  double critical_thickness_um,
                                  double cte_pcb_ppm,
                                  double cte_component_ppm,
                                  double delta_temperature_c)
{
    double thickness_ratio;
    double cte_mismatch;
    double delta_t_ratio;
    double index_val;

    if (critical_thickness_um <= 0.0) return 1e9;

    /* Thickness ratio: how close IMC is to critical */
    thickness_ratio = imc_thickness_um / critical_thickness_um;

    /* CTE mismatch normalized to 10 ppm/°C baseline */
    cte_mismatch = fabs(cte_pcb_ppm - cte_component_ppm) / 10.0;
    if (cte_mismatch < 0.01) cte_mismatch = 0.01;

    /* Temperature range normalized to 100°C (typical thermal cycle) */
    delta_t_ratio = fabs(delta_temperature_c) / 100.0;
    if (delta_t_ratio < 0.01) delta_t_ratio = 0.01;

    index_val = thickness_ratio * cte_mismatch * delta_t_ratio;

    return index_val;
}

/**
 * smt_imc_lifetime_cycles — Estimate thermal fatigue lifetime.
 *
 * Coffin-Manson fatigue model for solder joints:
 *   N_f = C · (Δε_p)^(-m)
 * where:
 *   N_f  = cycles to failure
 *   Δε_p = inelastic strain range per cycle
 *   C, m = material constants
 *
 * For SAC305: C ≈ 0.1-0.3, m ≈ 2.0-2.5 (depends on IMC thickness)
 * Δε_p ≈ ΔCTE · ΔT · L_D / h (simplified shear strain)
 *
 * Reference: IPC-9701A; Engelmaier (1983); Syed, "Accumulated Creep
 * Strain and Energy Density Based Thermal Fatigue Life Prediction
 * Models for SnAgCu Solder Joints", ECTC (2004).
 */
double smt_imc_lifetime_cycles(double imc_thickness_um,
                                double critical_thickness_um,
                                double cte_pcb_ppm,
                                double cte_component_ppm,
                                double delta_temperature_c,
                                double component_length_mm,
                                double joint_height_um)
{
    double delta_cte;
    double delta_strain;
    double C_coffin;      /* Coffin-Manson coefficient */
    double m_exponent;    /* Coffin-Manson exponent */
    double n_f;

    /* CTE mismatch strain */
    delta_cte = fabs(cte_pcb_ppm - cte_component_ppm) * 1e-6; /* ppm/K → /K */

    /* Simplified shear strain range per cycle:
     * Δγ ≈ (ΔCTE · ΔT · L_D) / h
     * where L_D = distance to neutral point = component_length / 2 for center NP */
    if (joint_height_um <= 0.0) joint_height_um = 100.0;  /* Typical: 100 µm */
    if (component_length_mm <= 0.0) component_length_mm = 5.0;

    delta_strain = (delta_cte * delta_temperature_c * (component_length_mm / 2.0))
                   / (joint_height_um * 1e-3);

    /* Coffin-Manson parameters depend on IMC thickness */
    if (critical_thickness_um <= 0.0) critical_thickness_um = 1.0;
    double thickness_ratio = imc_thickness_um / critical_thickness_um;

    if (thickness_ratio < 0.5) {
        /* Thin IMC: ductility-dominated, higher fatigue resistance */
        C_coffin = 0.5;
        m_exponent = 1.5;
    } else if (thickness_ratio < 1.0) {
        /* Moderate IMC: mixed mode */
        C_coffin = 0.2;
        m_exponent = 2.0;
    } else {
        /* Thick IMC: brittleness-dominated, lower fatigue resistance */
        C_coffin = 0.05;
        m_exponent = 2.0;
    }

    /* Coffin-Manson: N_f = C · (Δε_p)^(-m) */
    if (delta_strain <= 0.0) return 1e9;

    n_f = C_coffin * pow(delta_strain, -m_exponent);

    return n_f;
}

/* ─── L8: Void Effect on IMC Growth ────────────────────────────────── */

/**
 * smt_imc_void_acceleration — Compute IMC growth acceleration due to
 * voids in the solder joint.
 *
 * Voids accelerate local IMC growth because:
 *   1. Voids reduce the effective diffusion cross-section,
 *      locally concentrating Cu flux through remaining area
 *   2. Void surfaces provide heterogeneous nucleation sites
 *   3. The plated-through effect: Cu dissolution into
 *      void cavity gas accelerates interfacial reactions
 *
 * Acceleration factor: AF = 1 + α · void_area_fraction
 * where α ≈ 2-5 for typical SAC/Cu systems.
 *
 * Reference: Yunus et al., "Effect of Voids on the Reliability of
 * BGA Solder Joints", Microelectronics Reliability (2003).
 */
double smt_imc_void_acceleration(double void_area_fraction)
{
    double alpha;  /* Void acceleration coefficient */

    if (void_area_fraction <= 0.0) return 1.0;
    if (void_area_fraction >= 1.0) void_area_fraction = 1.0;

    /* α depends on void location: interfacial voids (at the pad)
     * are more damaging than bulk voids. Use α = 3.5 as average. */
    alpha = 3.5;

    return 1.0 + alpha * void_area_fraction;
}

/**
 * smt_imc_effective_thickness_with_voids — Compute effective IMC
 * thickness accounting for void-accelerated growth.
 *
 * X_effective = X_base · AF_voids
 * where AF_voids is the void acceleration factor.
 */
double smt_imc_effective_thickness_with_voids(double base_thickness_um,
                                               double void_area_fraction)
{
    double af;

    af = smt_imc_void_acceleration(void_area_fraction);

    return base_thickness_um * af;
}
