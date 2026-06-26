/**
 * smt_reflow.h — Reflow Soldering Thermal Profiles and Heat Transfer
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Coverage:
 *   L1 Definitions: Reflow zone (preheat, soak/thermal soak, reflow,
 *                   cooling), peak temperature, time above liquidus (TAL),
 *                   ramp rate, ΔT across PCB
 *   L2 Core Concepts: Convection vs. IR vs. vapor phase reflow,
 *                   thermal mass effects, zone temperature setpoints,
 *                   thermocouple profiling
 *   L3 Math Structures: Fourier heat conduction, Newton's cooling law,
 *                   lumped capacitance thermal model
 *   L4 Fundamental Laws: Fourier's law, Newton's law of cooling,
 *                   energy conservation in reflow oven
 *   L5 Algorithms: Zone setpoint optimization, profile prediction,
 *                   soak-time and TAL calculation
 *
 * References:
 *   - IPC-7530A, "Guidelines for Temperature Profiling for Mass
 *     Soldering Processes (Reflow and Wave)" (2018)
 *   - J-STD-020E, "Moisture Sensitivity Classification" (2014)
 *   - Lee, N-C, "Reflow Soldering Processes: SMT, BGA, CSP and
 *     Flip Chip Technologies" (2002)
 *   - Wassink, R.J. Klein, "Soldering in Electronics" (2nd ed, 1989)
 */

#ifndef SMT_REFLOW_H
#define SMT_REFLOW_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include "smt_core.h"                 /* SolderAlloyType, SmdChipSize */

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L1: Reflow Zone Definitions ──────────────────────────────────── */

/** Reflow thermal profile zone enumeration */
typedef enum {
    REFLOW_ZONE_PREHEAT = 0,    /* Room temp → ~150°C, ramp typically 1-3°C/s */
    REFLOW_ZONE_SOAK,           /* 150°C → 200°C, thermal equilibrium, flux activation */
    REFLOW_ZONE_REFLOW,        /* 200°C → peak (>217°C for SAC), solder melting/liquidus */
    REFLOW_ZONE_COOLING,        /* Peak → solidification, ramp typically 2-4°C/s */
    REFLOW_ZONE_COUNT
} ReflowZoneType;

/** Reflow oven type */
typedef enum {
    OVEN_TYPE_CONVECTION = 0,   /* Forced convection (most common) */
    OVEN_TYPE_IR,               /* Infrared radiation */
    OVEN_TYPE_VAPOR_PHASE,      /* Condensation soldering */
    OVEN_TYPE_INDUCTION,        /* Induction heating */
    OVEN_TYPE_COUNT
} ReflowOvenType;

/** Solder paste alloy thermal parameters */
typedef struct {
    SolderAlloyType alloy;         /* Alloy composition (from smt_core.h) */
    double solidus_temp_c;         /* Solidus temperature (melting begins) */
    double liquidus_temp_c;        /* Liquidus temperature (fully liquid) */
    double peak_min_c;             /* Minimum peak temperature for this alloy */
    double peak_max_c;             /* Maximum peak temperature (component limit) */
    double preheat_ramp_max;       /* Maximum ramp rate during preheat (°C/s) */
    double cooling_ramp_max;       /* Maximum cooling ramp rate (°C/s) */
} SolderThermalParams;

/** Reflow thermal profile specification */
typedef struct {
    /* Preheat zone */
    double preheat_start_c;          /* Starting temp, typically ~25°C */
    double preheat_end_c;            /* Ending temp, typically ~150°C */
    double preheat_ramp_rate;        /* °C/s, typically 1.0-3.0 */

    /* Soak zone */
    double soak_start_c;             /* Typically ~150°C */
    double soak_end_c;               /* Typically ~200°C */
    double soak_duration_s;          /* 60-120s typical for SAC305 */
    double soak_ramp_rate;           /* °C/s */

    /* Reflow zone */
    double reflow_peak_c;            /* Peak temperature, typically 235-250°C for SAC */
    double liquidus_temp_c;          /* Alloy liquidus, 217°C for SAC305 */
    double time_above_liquidus_s;    /* TAL = 45-90s typical for SAC305 */
    double reflow_ramp_rate;         /* °C/s, typically 1.5-3.0 */

    /* Cooling zone */
    double cooling_end_c;            /* Below solidification (<183°C for SnPb) */
    double cooling_ramp_rate;        /* °C/s, typically 2.0-4.0 */

    /* Overall */
    double total_profile_time_s;     /* Total time from start to cooling end */
    double max_pcb_delta_t_c;        /* Max temperature difference across PCB */
} ReflowProfile;

/** Reflow oven zone configuration */
typedef struct {
    uint32_t num_zones;              /* Number of heated zones */
    double zone_temps_c[16];         /* Setpoint per zone (max 16 zones) */
    double conveyor_speed_mm_per_s;  /* Conveyor speed in mm/s */
    double zone_length_mm;           /* Length of each zone (assumes uniform) */
    ReflowOvenType oven_type;
    bool nitrogen_atmosphere;        /* N2 reduces oxidation */
    double oxygen_ppm;               /* O2 concentration if N2 used */
} ReflowOvenConfig;

/** Lumped thermal model for a PCB assembly in reflow */
typedef struct {
    double mass_kg;                  /* Mass of PCB+components */
    double specific_heat_j_per_kg_k; /* Effective specific heat capacity */
    double heat_transfer_coeff;      /* h, W/(m²·K), effective convection coeff */
    double surface_area_m2;          /* Effective area for heat transfer */
    double current_temp_c;           /* Current temperature */
} ThermalMass;

/* ─── L5 API: Reflow Profile Engineering ──────────────────────────── */

/**
 * Calculate the lumped-capacitance temperature rate of change.
 * Derived from energy balance: m·cp·dT/dt = h·A·(T_ambient - T(t))
 * This is Newton's law of cooling applied to heating:
 *   dT/dt = (h·A / (m·cp)) · (T_ambient - T(t))
 * Reference: Incropera et al., "Fundamentals of Heat and Mass Transfer"
 * (8th ed, 2018), §5.2 Lumped Capacitance Method.
 *
 * Complexity: O(1)
 */
double smt_thermal_ramp_rate(const ThermalMass *pwb,
                              double ambient_temp_c);

/**
 * Predict PCB temperature after time t given constant ambient temp.
 * Analytic solution: T(t) = T_ambient - (T_ambient - T_0)·exp(-t/τ)
 * where τ = m·cp/(h·A) is the thermal time constant.
 *
 * Complexity: O(1)
 */
double smt_thermal_predict_temp(const ThermalMass *pwb,
                                 double ambient_temp_c,
                                 double time_s);

/**
 * Calculate the thermal time constant for a PCB assembly.
 * τ = m·cp / (h·A)
 *
 * Complexity: O(1)
 */
double smt_thermal_time_constant(const ThermalMass *pwb);

/**
 * Estimate Time Above Liquidus (TAL) for a given profile.
 * TAL is the cumulative time the solder spends above the liquidus
 * temperature—critical for IMC formation and joint reliability.
 * Calculated by integrating the profile sections that exceed T_liq.
 *
 * Reference: IPC-7530A §4.3; J-STD-020E.
 *
 * Complexity: O(1) for analytical profile.
 */
double smt_estimate_tal(const ReflowProfile *profile);

/**
 * Calculate the maximum permissible ΔT across a PCB.
 * ΔT_max is limited by component thermal shock sensitivity
 * and differential thermal expansion risks.
 * PCB ΔT estimate: ΔT ≈ (PCB_length / h·A) · heating_nonuniformity_factor.
 *
 * Reference: IPC-7530A §5.2.
 *
 * Complexity: O(1)
 */
double smt_max_pcb_delta_t(double pcb_length_mm,
                            double heating_uniformity_factor,
                            double ramp_rate_deg_c_per_s);

/**
 * Validate whether a reflow profile meets the alloy requirements.
 * Checks: peak temp within [T_peak_min, T_peak_max], TAL within limits,
 * ramp rates within maximums, cooling rate within max.
 *
 * Returns the number of violations (0 = valid profile).
 *
 * Complexity: O(1)
 */
uint32_t smt_validate_reflow_profile(const ReflowProfile *profile,
                                      const SolderThermalParams *alloy);

/**
 * Compute optimal soak zone duration for a given board.
 * Balances flux activation chemistry against thermal budget.
 * t_soak_opt = t_soak_min + k·(τ_pcb)·ln(ΔT_soak / ΔT_target)
 *
 * Reference: Lee (2002), §6.4; practical rules from IPC-7530A.
 *
 * Complexity: O(1)
 */
double smt_optimal_soak_time(const ThermalMass *pwb,
                              const SolderThermalParams *alloy,
                              double delta_t_soak);

/**
 * Compute the number of reflow oven zones required.
 * Using a simplified 1D heating model: N_zones ≥ total_time / dwell_per_zone
 * where dwell_per_zone = zone_length / conveyor_speed.
 *
 * Complexity: O(1)
 */
uint32_t smt_min_reflow_zones(double total_profile_time_s,
                               double zone_length_mm,
                               double conveyor_speed_mm_per_s);

/**
 * Calculate flux activation completeness based on time-temperature integral.
 * The flux activation index (FAI) measures how much of the flux has been
 * consumed. FAI = ∫_t0^t soak_rate(T(t)) dt where soak_rate(T) follows
 * Arrhenius temperature dependence.
 *
 * Reference: Wassink (1989), "Soldering in Electronics" §3.4.
 *
 * Complexity: O(1) for piecewise-linear profile.
 */
double smt_flux_activation_index(const ReflowProfile *profile);

/**
 * Compute peak reflow temperature as a function of zone setpoints.
 * Uses empirical weighted average of zone temperatures adjusted for
 * conveyor speed: T_peak = Σ(w_i · T_zone_i) + T_ambient_bias
 * where weights incorporate thermal time constant and zone dwell.
 *
 * Complexity: O(n_zones)
 */
double smt_predict_peak_temperature(const ReflowOvenConfig *oven);

/**
 * Compute the recommended cooling rate for optimal solder joint
 * microstructure. Too fast → brittle joints (excess Ag3Sn plates).
 * Too slow → coarse grains, poor fatigue resistance.
 * Optimal: 2-4 °C/s for SAC305.
 *
 * Reference: Lee (2002), §8.3; IPC-7530A §5.4.
 *
 * Complexity: O(1)
 */
double smt_optimal_cooling_rate(SolderAlloyType alloy);

/**
 * Compute energy consumption of a reflow pass.
 * E = P_rated · total_time · duty_cycle_adjustment
 * where duty_cycle adjusts for convective heat loss.
 *
 * Complexity: O(1)
 */
double smt_reflow_energy_kwh(double rated_power_kw,
                              double profile_time_s,
                              double duty_cycle);

#endif /* SMT_REFLOW_H */
