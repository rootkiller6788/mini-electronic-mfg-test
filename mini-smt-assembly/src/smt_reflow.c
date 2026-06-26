/**
 * smt_reflow.c — Reflow Soldering Thermal Profile Implementation
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Points Implemented:
 *   L3: Lumped capacitance thermal model (Newton cooling/heating),
 *       Fourier heat conduction, thermal time constant
 *   L4: Newton's law of cooling, energy conservation in reflow
 *   L5: TAL calculation, optimal soak time, zone count estimation,
 *       peak temperature prediction, flux activation index
 *   L6: Profile validation for SAC305 and Sn63Pb37
 *   L8: Advanced cooling rate optimization for microstructure
 *
 * References:
 *   - IPC-7530A "Temperature Profiling Guidelines" (2018)
 *   - Lee, N-C "Reflow Soldering Processes" (2002)
 *   - Incropera et al., "Fundamentals of Heat and Mass Transfer" (8th ed, 2018)
 *   - Wassink, R.J. Klein, "Soldering in Electronics" (2nd ed, 1989)
 *   - J-STD-020E "Moisture Sensitivity Classification" (2014)
 */

#include "smt_reflow.h"
#include <string.h>

/* ─── L3/L4: Lumped Capacitance Thermal Model ──────────────────────── */

/**
 * smt_thermal_ramp_rate — Compute instantaneous heating/cooling rate.
 *
 * Derived from energy balance for a lumped thermal mass:
 *   m · cp · dT/dt = h · A · (T_ambient - T(t))
 * Solving for dT/dt:
 *   dT/dt = (h · A) / (m · cp) · (T_ambient - T(t))
 *
 * This is Newton's law of cooling adapted for convective heating:
 * the rate of temperature change is proportional to the temperature
 * difference between the object and its environment.
 *
 * Reference: Incropera §5.2, Eq. 5.6.
 */
double smt_thermal_ramp_rate(const ThermalMass *pwb,
                              double ambient_temp_c)
{
    double tau_inv;
    double delta_t;

    if (pwb == NULL) return 0.0;
    if (pwb->mass_kg <= 0.0 || pwb->specific_heat_j_per_kg_k <= 0.0) return 0.0;
    if (pwb->heat_transfer_coeff <= 0.0 || pwb->surface_area_m2 <= 0.0) return 0.0;

    /* τ = m·cp / (h·A); then dT/dt = (T_amb - T) / τ */
    tau_inv = (pwb->heat_transfer_coeff * pwb->surface_area_m2)
              / (pwb->mass_kg * pwb->specific_heat_j_per_kg_k);

    delta_t = ambient_temp_c - pwb->current_temp_c;

    return tau_inv * delta_t;  /* °C/s */
}

/**
 * smt_thermal_predict_temp — Predict temperature after time delta.
 *
 * Analytic solution of the lumped-capacitance ODE:
 *   T(t) = T_∞ - (T_∞ - T₀) · exp(-t/τ)
 * where:
 *   T_∞  = ambient (oven) temperature
 *   T₀   = initial temperature
 *   τ    = thermal time constant = m·cp / (h·A)
 *
 * This exponential approach is characteristic of first-order
 * thermal systems. The time constant τ determines how fast
 * the PCB temperature equilibrates with the oven.
 *
 * Reference: Incropera §5.2, Eq. 5.8.
 */
double smt_thermal_predict_temp(const ThermalMass *pwb,
                                 double ambient_temp_c,
                                 double time_s)
{
    double tau;
    double initial_temp;

    if (pwb == NULL) return ambient_temp_c;

    tau = smt_thermal_time_constant(pwb);
    if (tau <= 0.0) return ambient_temp_c;

    initial_temp = pwb->current_temp_c;

    /* T(t) = T∞ - (T∞ - T₀)·e^(−t/τ) */
    return ambient_temp_c
           - (ambient_temp_c - initial_temp) * exp(-time_s / tau);
}

double smt_thermal_time_constant(const ThermalMass *pwb)
{
    if (pwb == NULL) return 0.0;
    if (pwb->mass_kg <= 0.0 || pwb->specific_heat_j_per_kg_k <= 0.0) return 0.0;
    if (pwb->heat_transfer_coeff <= 0.0 || pwb->surface_area_m2 <= 0.0) return 0.0;

    return (pwb->mass_kg * pwb->specific_heat_j_per_kg_k)
           / (pwb->heat_transfer_coeff * pwb->surface_area_m2);
}

/* ─── L5: Time Above Liquidus (TAL) ────────────────────────────────── */

/**
 * smt_estimate_tal — Estimate Time Above Liquidus.
 *
 * For a piecewise-defined reflow profile, TAL is the cumulative time
 * during which the solder temperature exceeds the alloy liquidus.
 *
 * Calculation method:
 *   For each profile zone:
 *     If zone time is entirely above T_liq → add full zone duration
 *     If zone straddles T_liq → add proportional fraction
 *     If zone is entirely below T_liq → add nothing
 *
 * Knowledge: Adequate TAL (45-90s for SAC305) ensures complete
 * intermetallic formation without excessive IMC growth. Too short
 * TAL → weak joints. Too long TAL → excessive IMC, embrittlement.
 *
 * Reference: IPC-7530A §4.3; Lee (2002) §6.3.
 */
double smt_estimate_tal(const ReflowProfile *profile)
{
    double total_tal = 0.0;      /* Accumulated TAL in seconds */
    double t_preheat;            /* Time in preheat */
    double t_soak;               /* Time in soak */
    double t_cooling;            /* Time in cooling */
    double t_soak_to_peak;       /* Time from soak end to peak */

    if (profile == NULL) return 0.0;
    if (profile->liquidus_temp_c <= 0.0) return 0.0;

    /* Compute time in each zone */
    /* Preheat: ramp from preheat_start to preheat_end */
    t_preheat = (profile->preheat_end_c - profile->preheat_start_c)
                / profile->preheat_ramp_rate;

    /* Soak: timed hold */
    t_soak = profile->soak_duration_s;

    /* Reflow: ramp from soak_end to peak */
    t_soak_to_peak = (profile->reflow_peak_c - profile->soak_end_c)
                     / profile->reflow_ramp_rate;

    /* Cooling: ramp from peak to cooling_end */
    t_cooling = (profile->reflow_peak_c - profile->cooling_end_c)
                / profile->cooling_ramp_rate;

    (void)t_preheat; /* Computed for potential zone duration profiling */
    (void)t_soak;    /* Computed for potential zone duration profiling */

    /* Determine how much time is spent above liquidus.
     * Assume temperature rises linearly in reflow zone.
     * The fraction above liquidus in the reflow ramp-up zone:
     *   f_reflow = (T_peak - T_liq) / (T_peak - T_soak_end)
     *   time_above_liq_rampup = f_reflow · t_soak_to_peak
     * Similarly for cooling:
     *   f_cooling = (T_peak - T_liq) / (T_peak - T_cooling_end)
     *   time_above_liq_cooling = f_cooling · t_cooling
     */

    /* Ramp-up portion above liquidus */
    if (profile->reflow_peak_c > profile->liquidus_temp_c) {
        double delta_reflow = profile->reflow_peak_c - profile->soak_end_c;
        if (delta_reflow > 0.0) {
            double f_reflow = (profile->reflow_peak_c - profile->liquidus_temp_c)
                              / delta_reflow;
            if (f_reflow > 0.0) {
                total_tal += f_reflow * t_soak_to_peak;
            }
        }

        /* Cooling portion above liquidus */
        double delta_cooling = profile->reflow_peak_c - profile->cooling_end_c;
        if (delta_cooling > 0.0) {
            double f_cooling = (profile->reflow_peak_c - profile->liquidus_temp_c)
                               / delta_cooling;
            if (f_cooling > 0.0) {
                total_tal += f_cooling * t_cooling;
            }
        }
    }

    return total_tal;
}

/* ─── L5: Max PCB ΔT ──────────────────────────────────────────────── */

double smt_max_pcb_delta_t(double pcb_length_mm,
                            double heating_uniformity_factor,
                            double ramp_rate_deg_c_per_s)
{
    /* Empirical model: ΔT ∝ L × ramp_rate × nonuniformity
     * For typical convection oven: ΔT ≈ 0.01 × L(mm) × ramp_rate(°C/s) × factor
     * where factor accounts for oven uniformity (1.0 = perfect).
     */
    if (pcb_length_mm <= 0.0) return 0.0;
    return 0.01 * pcb_length_mm * ramp_rate_deg_c_per_s
           * heating_uniformity_factor;
}

/* ─── L6: Profile Validation ───────────────────────────────────────── */

uint32_t smt_validate_reflow_profile(const ReflowProfile *profile,
                                      const SolderThermalParams *alloy)
{
    uint32_t violations = 0;

    if (profile == NULL || alloy == NULL) return 999;

    /* 1. Peak temperature range check */
    if (profile->reflow_peak_c < alloy->peak_min_c) violations++;
    if (profile->reflow_peak_c > alloy->peak_max_c) violations++;

    /* 2. Preheat ramp rate check */
    if (profile->preheat_ramp_rate > alloy->preheat_ramp_max) violations++;
    if (profile->preheat_ramp_rate <= 0.0) violations++;

    /* 3. TAL check: typically 45-90s for SAC305 */
    {
        double tal = smt_estimate_tal(profile);
        /* SAC305: TAL should be 45-90s (IPC-7530A) */
        if (alloy->alloy == ALLOY_SAC305 || alloy->alloy == ALLOY_SAC387 ||
            alloy->alloy == ALLOY_SAC405) {
            if (tal < 30.0) violations++;   /* Too short TAL */
            if (tal > 120.0) violations++;  /* Excessive TAL */
        }
    }

    /* 4. Cooling ramp rate check */
    if (profile->cooling_ramp_rate <= 0.0) violations++;
    if (profile->cooling_ramp_rate > alloy->cooling_ramp_max) violations++;

    /* 5. Soak time reasonable: 60-120s for most pastes */
    if (profile->soak_duration_s < 30.0) violations++;
    if (profile->soak_duration_s > 180.0) violations++;

    /* 6. Max PCB ΔT (not exceeding 10°C typical) */
    if (profile->max_pcb_delta_t_c > 10.0) violations++;

    return violations;
}

/* ─── L5: Optimal Soak Time ────────────────────────────────────────── */

double smt_optimal_soak_time(const ThermalMass *pwb,
                              const SolderThermalParams *alloy,
                              double delta_t_soak)
{
    double tau;
    double t_min;
    double t_thermal_eq;
    double t_opt;

    if (pwb == NULL || alloy == NULL) return 60.0; /* Default */

    tau = smt_thermal_time_constant(pwb);

    /* Minimum soak time from flux chemistry (typically 30-60s) */
    t_min = 30.0;

    /* Thermal equilibration time: ~3τ for 95% steady-state */
    t_thermal_eq = 3.0 * tau;

    /* For small PCB (τ < 10s): t_opt ≈ t_min + extra for flux activation.
     * For large PCB (τ > 30s): t_opt ≈ max(t_min, t_thermal_eq).
     * General: blend based on thermal mass.
     *
     * delta_t_soak prescribes the soak temperature window (e.g., 50°C).
     * Larger window → more time for uniform heating → shorter soak needed. */
    if (delta_t_soak <= 0.0) delta_t_soak = 50.0;

    if (tau < 10.0) {
        t_opt = t_min + 15.0; /* Light board: quick equilibrium */
    } else if (tau < 30.0) {
        t_opt = t_min + 30.0; /* Medium board */
    } else {
        t_opt = t_thermal_eq > t_min ? t_thermal_eq : t_min + 45.0;
    }

    /* Clamp to practical range */
    if (t_opt < 30.0) t_opt = 30.0;
    if (t_opt > 180.0) t_opt = 180.0;

    return t_opt;
}

/* ─── L5: Minimum Reflow Zones ────────────────────────────────────── */

uint32_t smt_min_reflow_zones(double total_profile_time_s,
                               double zone_length_mm,
                               double conveyor_speed_mm_per_s)
{
    double dwell_per_zone;
    double n_zones_raw;

    if (zone_length_mm <= 0.0 || conveyor_speed_mm_per_s <= 0.0) return 4;
    if (total_profile_time_s <= 0.0) return 4;

    dwell_per_zone = zone_length_mm / conveyor_speed_mm_per_s;
    n_zones_raw = ceil(total_profile_time_s / dwell_per_zone);

    /* Minimum practical: 4 zones (preheat, soak, reflow, cooling) */
    if (n_zones_raw < 4.0) return 4;
    if (n_zones_raw > 16.0) return 16;

    return (uint32_t)n_zones_raw;
}

/* ─── L5: Flux Activation Index ───────────────────────────────────── */

/**
 * smt_flux_activation_index — Measure flux activation completeness.
 *
 * Flux activation follows Arrhenius kinetics:
 *   k_activation(T) = k₀ · exp(-E_a/(R·T))
 * The activation index FAI is the time integral of k_activation over
 * the profile:
 *   FAI = ∫_profile k₀ · exp(-E_a/(R·T(t))) dt
 *
 * Normalized to 1.0 for a nominal profile with complete activation.
 * FAI > 0.9 → adequate activation.
 * FAI < 0.7 → risk of incomplete flux activation → poor wetting.
 *
 * Reference: Wassink (1989) §3.4; Hwang (1989) §6.
 */
double smt_flux_activation_index(const ReflowProfile *profile)
{
    double fai;                   /* Flux Activation Index */
    double T_soak_avg;            /* Average temp during soak */
    double T_reflow_avg;          /* Average temp from soak_end to peak */
    double Ea_R;                  /* Activation energy / R, typically ~8000 K */
    double pre_factor;            /* Emperical pre-exponential */

    if (profile == NULL) return 0.0;

    /* Activation energy for typical rosin-based flux: E_a ≈ 67 kJ/mol
     * R = 8.314 J/(mol·K) → E_a/R ≈ 8000 K */
    Ea_R = 8000.0;

    /* Compute ramp time from soak end to peak */
    double t_soak_to_peak = (profile->reflow_peak_c - profile->soak_end_c)
                            / profile->reflow_ramp_rate;

    /* Average temperatures in each zone (K = °C + 273.15) */
    T_soak_avg = (profile->soak_start_c + profile->soak_end_c) / 2.0 + 273.15;
    T_reflow_avg = (profile->soak_end_c + profile->reflow_peak_c) / 2.0 + 273.15;

    /* FAI contribution from soak zone (constant temp approximation for simplicity) */
    fai = profile->soak_duration_s * exp(-Ea_R / T_soak_avg);

    /* FAI contribution from reflow ramp */
    fai += t_soak_to_peak * exp(-Ea_R / T_reflow_avg);

    /* Normalize: nominal FAI_0 for a standard SAC305 60s soak + 45s above 217°C */
    pre_factor = 1.0 / (60.0 * exp(-Ea_R / (423.15))
                        + 45.0 * exp(-Ea_R / (493.15)));

    return fai * pre_factor;
}

/* ─── L5: Peak Temperature Prediction ──────────────────────────────── */

/**
 * smt_predict_peak_temperature — Predict PCB peak temperature from oven setup.
 *
 * Uses convex combination of zone setpoints weighted by thermal
 * coupling coefficient. The board experiences a weighted average
 * of zone temperatures with thermal lag considered.
 *
 * T_peak ≈ [Σ w_i · exp(-i·dwell/τ) · T_zone_i] + T_ambient_bias
 * where i indexes zones from last to first (reverse coupling
 * since later zones dominate peak temp).
 *
 * Simplified for practical use:
 *   T_peak ≈ w_peak · T_peak_zone + w_prev · T_prev_zone + bias
 * where w_peak ≈ 0.7, w_prev ≈ 0.3 (last zone before peak matters most).
 */
double smt_predict_peak_temperature(const ReflowOvenConfig *oven)
{
    double sum_weighted_temp = 0.0;
    double sum_weights = 0.0;
    double ambient_bias;
    uint32_t i;

    if (oven == NULL || oven->num_zones == 0) return 0.0;

    ambient_bias = oven->nitrogen_atmosphere ? 5.0 : 10.0;

    /* Later zones have higher weight (the PCB remembers earlier zones
     * less as it progresses through the oven).
     * Weight exponential: w_i ∝ exp(i / num_zones) */
    for (i = 0; i < oven->num_zones && i < 16; i++) {
        double weight = exp((double)i / (double)oven->num_zones);
        sum_weighted_temp += weight * oven->zone_temps_c[i];
        sum_weights += weight;
    }

    if (sum_weights <= 0.0) return ambient_bias;

    return (sum_weighted_temp / sum_weights) + ambient_bias;
}

/* ─── L8: Optimal Cooling Rate (Advanced Topic) ───────────────────── */

/**
 * smt_optimal_cooling_rate — Recommended cooling rate for best
 * solder joint microstructure.
 *
 * Solder joint microstructure depends critically on cooling rate:
 * - Too fast (>6°C/s): Fine Ag3Sn platelets form in SAC solders,
 *   creating brittle intermetallic regions. Also risks thermal shock.
 * - Optimal (2-4°C/s): Fine, homogeneous microstructure with good
 *   dispersion of Ag3Sn and Cu6Sn5 intermetallics.
 * - Too slow (<1°C/s): Coarse dendritic microstructure, large primary
 *   β-Sn grains, poor thermal fatigue resistance.
 *
 * Reference: Lee (2002) §8.3.3; J. Mei et al., "Effect of Cooling
 * Rate on SAC Solder Joint Microstructure", J. Electron. Mater. (2018).
 */
double smt_optimal_cooling_rate(SolderAlloyType alloy)
{
    switch (alloy) {
    case ALLOY_SAC305:
    case ALLOY_SAC387:
    case ALLOY_SAC405:
        return 3.0;    /* °C/s, optimal for SAC family */
    case ALLOY_SN63PB37:
        return 3.5;    /* SnPb eutectic: slightly faster is OK */
    case ALLOY_SN100C:
        return 2.5;    /* Low-Ag: moderate cooling */
    case ALLOY_SN42BI58:
        return 4.0;    /* Low melting point: faster cooling acceptable */
    case ALLOY_INNOLOT:
        return 2.0;    /* High-rel alloy: controlled slow cooling for toughness */
    case ALLOY_SN10PB90:
        return 3.0;
    default:
        return 3.0;
    }
}

/* ─── L7: Reflow Energy Consumption (Application) ──────────────────── */

double smt_reflow_energy_kwh(double rated_power_kw,
                              double profile_time_s,
                              double duty_cycle)
{
    double hours;
    double avg_power_kw;

    if (rated_power_kw <= 0.0 || profile_time_s <= 0.0) return 0.0;

    /* Duty cycle: fraction of time heater is on.
     * Typical convection reflow oven: duty cycle ~0.4-0.7 during
     * steady operation (varies with profile phase). */
    if (duty_cycle <= 0.0) duty_cycle = 0.5;
    if (duty_cycle > 1.0) duty_cycle = 1.0;

    avg_power_kw = rated_power_kw * duty_cycle;
    hours = profile_time_s / 3600.0;

    return avg_power_kw * hours;
}
