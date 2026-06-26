/**
 * example_reflow_profile.c — Reflow Profile Design for SAC305 SMT Assembly
 *
 * Demonstrates end-to-end reflow profile engineering:
 *   1. Define PCB thermal mass and compute time constant
 *   2. Design a reflow profile for SAC305 alloy
 *   3. Validate against IPC-7530A alloy requirements
 *   4. Compute Time Above Liquidus (TAL) and Flux Activation Index
 *   5. Predict peak temperature from oven zone setpoints
 *
 * Knowledge: L6 Canonical Problem — Reflow Soldering Profile Design
 *
 * Build: gcc -I../include example_reflow_profile.c ../src/smt_core.c
 *        ../src/smt_reflow.c ../src/smt_quality.c -lm -o example_reflow_profile
 */

#include <stdio.h>
#include <math.h>
#include "smt_core.h"
#include "smt_reflow.h"

int main(void)
{
    printf("=== Example: Reflow Profile Design for SAC305 ===\n\n");

    /* ─── Step 1: Model the PCB thermal mass ──────────────────────── */
    ThermalMass pcb;
    pcb.mass_kg = 0.15;                    /* 150g PCB+components */
    pcb.specific_heat_j_per_kg_k = 1250.0; /* FR-4 with copper */
    pcb.heat_transfer_coeff = 50.0;        /* Convection oven, W/(m²·K) */
    pcb.surface_area_m2 = 0.016;           /* 100×160mm board, both sides */
    pcb.current_temp_c = 25.0;             /* Room temperature */

    double tau = smt_thermal_time_constant(&pcb);
    printf("PCB thermal time constant τ = %.1f seconds\n", tau);
    printf("  (τ = m·cp/(h·A), characteristic thermal response time)\n\n");

    /* ─── Step 2: Design a SAC305 reflow profile ──────────────────── */
    ReflowProfile profile;
    profile.preheat_start_c = 25.0;
    profile.preheat_end_c   = 150.0;
    profile.preheat_ramp_rate = 1.5;        /* °C/s, IPC-7530A: 1-3°C/s */

    profile.soak_start_c = 150.0;
    profile.soak_end_c   = 200.0;
    profile.soak_duration_s = 90.0;         /* Flux activation window */
    profile.soak_ramp_rate = 0.5;

    profile.reflow_peak_c = 245.0;          /* SAC305 peak: 235-250°C */
    profile.liquidus_temp_c = 217.0;        /* SAC305 melts at ~217°C */
    profile.time_above_liquidus_s = 60.0;   /* Target TAL: 45-90s */
    profile.reflow_ramp_rate = 1.0;

    profile.cooling_end_c = 50.0;           /* Below 183°C solidification */
    profile.cooling_ramp_rate = 2.0;        /* Optimal 2-4°C/s for SAC */

    profile.max_pcb_delta_t_c = 3.0;        /* Acceptable gradient */

    printf("Profile design:\n");
    printf("  Preheat: %.0f → %.0f°C @ %.1f°C/s\n",
           profile.preheat_start_c, profile.preheat_end_c,
           profile.preheat_ramp_rate);
    printf("  Soak:    %.0f → %.0f°C, %.0fs\n",
           profile.soak_start_c, profile.soak_end_c,
           profile.soak_duration_s);
    printf("  Reflow:  %.0f → %.0f°C (peak) @ %.1f°C/s\n",
           profile.soak_end_c, profile.reflow_peak_c,
           profile.reflow_ramp_rate);
    printf("  Cooling: %.0f → %.0f°C @ %.1f°C/s\n\n",
           profile.reflow_peak_c, profile.cooling_end_c,
           profile.cooling_ramp_rate);

    /* ─── Step 3: Validate against SAC305 requirements ────────────── */
    SolderThermalParams sac305;
    sac305.alloy = ALLOY_SAC305;
    sac305.solidus_temp_c = 217.0;
    sac305.liquidus_temp_c = 217.0;
    sac305.peak_min_c = 235.0;
    sac305.peak_max_c = 250.0;
    sac305.preheat_ramp_max = 3.0;
    sac305.cooling_ramp_max = 6.0;

    uint32_t violations = smt_validate_reflow_profile(&profile, &sac305);
    printf("Profile validation: %u violations\n", violations);
    if (violations == 0) {
        printf("  ✓ Profile meets IPC-7530A SAC305 requirements\n\n");
    } else {
        printf("  ⚠ Profile has issues — adjust parameters\n\n");
    }

    /* ─── Step 4: Compute Time Above Liquidus ─────────────────────── */
    double tal = smt_estimate_tal(&profile);
    printf("Time Above Liquidus (TAL): %.1f seconds\n", tal);
    printf("  (IPC-7530A recommended: 45-90s for SAC305)\n\n");

    /* ─── Step 5: Flux Activation Index ────────────────────────────── */
    double fai = smt_flux_activation_index(&profile);
    printf("Flux Activation Index: %.3f\n", fai);
    if (fai >= 0.9) {
        printf("  ✓ Adequate flux activation\n\n");
    } else if (fai >= 0.7) {
        printf("  ~ Marginal flux activation — consider longer soak\n\n");
    } else {
        printf("  ⚠ Insufficient flux activation — risk of poor wetting\n\n");
    }

    /* ─── Step 6: Oven zone prediction ─────────────────────────────── */
    ReflowOvenConfig oven;
    oven.num_zones = 8;
    oven.zone_temps_c[0] = 120.0;
    oven.zone_temps_c[1] = 150.0;
    oven.zone_temps_c[2] = 170.0;
    oven.zone_temps_c[3] = 185.0;
    oven.zone_temps_c[4] = 200.0;
    oven.zone_temps_c[5] = 230.0;
    oven.zone_temps_c[6] = 260.0;
    oven.zone_temps_c[7] = 100.0;
    oven.conveyor_speed_mm_per_s = 15.0;
    oven.zone_length_mm = 300.0;
    oven.oven_type = OVEN_TYPE_CONVECTION;
    oven.nitrogen_atmosphere = true;
    oven.oxygen_ppm = 500.0;

    double predicted_peak = smt_predict_peak_temperature(&oven);
    printf("Oven zone setpoints predict T_peak ≈ %.0f°C\n", predicted_peak);

    uint32_t min_zones = smt_min_reflow_zones(300.0, 300.0, 15.0);
    printf("Minimum oven zones required: %u\n", min_zones);

    /* ─── Step 7: Energy consumption ───────────────────────────────── */
    double total_time = 300.0; /* ~5 min profile */
    double energy = smt_reflow_energy_kwh(12.0, total_time, 0.5);
    printf("Estimated energy: %.3f kWh per board\n", energy);

    /* ─── Step 8: Optimal cooling rate ─────────────────────────────── */
    double cool_opt = smt_optimal_cooling_rate(ALLOY_SAC305);
    printf("Optimal cooling rate for SAC305: %.1f°C/s\n", cool_opt);

    printf("\n=== Reflow Profile Design Complete ===\n");
    return 0;
}
