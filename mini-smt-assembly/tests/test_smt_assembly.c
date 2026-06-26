/**
 * test_smt_assembly.c — Comprehensive Test Suite for mini-smt-assembly
 *
 * Tests all core API functions using assert-based verification.
 * Covers L1-L8 knowledge with numerical property checks.
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include <string.h>

#include "smt_core.h"
#include "smt_reflow.h"
#include "smt_paste.h"
#include "smt_placement.h"
#include "smt_quality.h"

/* IEEE 754 tolerance for double comparison */
#define TOL 1e-9
#define TOL_WEAK 1e-3

/* ─── L1 Tests: DPMO / DPU / FPY ──────────────────────────────────── */

static int test_dpmo_dpu_fpy(void)
{
    double d;

    /* DPMO: 100 defects in 1M opportunities = 100 DPMO */
    d = smt_compute_dpmo(100, 1000000);
    assert(d >= 99.0 && d <= 101.0);

    /* DPMO: zero defects = 0 */
    d = smt_compute_dpmo(0, 1000);
    assert(d == 0.0);

    /* DPMO: division by zero protection */
    d = smt_compute_dpmo(100, 0);
    assert(d == 0.0);

    /* DPU */
    d = smt_compute_dpu(50, 100);
    assert(d >= 0.49 && d <= 0.51);

    /* FPY: 95 boards passed out of 100 */
    d = smt_compute_fpy(95, 100);
    assert(d >= 0.94 && d <= 0.96);

    /* FPY: edge case */
    d = smt_compute_fpy(0, 0);
    assert(d == 0.0);

    printf("  [PASS] DPMO/DPU/FPY tests\n");
    return 0;
}

/* ─── L4 Tests: Sigma Level Conversion ────────────────────────────── */

static int test_sigma_level(void)
{
    double sigma;

    /* 3.4 DPMO ≈ 6σ (within reasonable tolerance) */
    sigma = smt_dpmo_to_sigma(3.4);
    assert(sigma >= 5.5 && sigma <= 6.5);

    /* 0 DPMO → 8σ cap */
    sigma = smt_dpmo_to_sigma(0.0);
    assert(sigma == 8.0);

    /* 1,000,000 DPMO → 0σ */
    sigma = smt_dpmo_to_sigma(1e6);
    assert(sigma == 0.0);

    /* 233 DPMO ≈ 5σ */
    sigma = smt_dpmo_to_sigma(233.0);
    assert(sigma >= 4.8 && sigma <= 5.2);

    /* 6210 DPMO ≈ 4σ */
    sigma = smt_dpmo_to_sigma(6210.0);
    assert(sigma >= 3.8 && sigma <= 4.2);

    /* 66807 DPMO ≈ 3σ */
    sigma = smt_dpmo_to_sigma(66807.0);
    assert(sigma >= 2.8 && sigma <= 3.2);

    printf("  [PASS] Sigma level conversion tests\n");
    return 0;
}

/* ─── L1/L4 Tests: Poisson & Rolled Yield ─────────────────────────── */

static int test_yield_models(void)
{
    double y;

    /* Poisson yield: DPU=0 → Y=1 */
    y = smt_poisson_yield(0.0);
    assert(y >= 0.999 && y <= 1.001);

    /* Poisson yield: DPU=1 → Y=1/e ≈ 0.368 */
    y = smt_poisson_yield(1.0);
    assert(y >= 0.36 && y <= 0.37);

    /* Poisson yield: DPU=3 → Y ≈ 0.0498 */
    y = smt_poisson_yield(3.0);
    assert(y >= 0.04 && y <= 0.06);

    /* Rolled throughput yield: 3 stages at 95% each → 0.95³ = 0.857 */
    double stage_yields[] = {0.95, 0.95, 0.95};
    y = smt_roll_throughput_yield(stage_yields, 3);
    assert(y >= 0.85 && y <= 0.86);

    /* RTY with zero yield stage → 0 */
    double bad_yields[] = {0.95, 0.0, 0.90};
    y = smt_roll_throughput_yield(bad_yields, 3);
    assert(y == 0.0);

    /* RTY empty */
    y = smt_roll_throughput_yield(NULL, 0);
    assert(y == 1.0);

    printf("  [PASS] Yield model tests\n");
    return 0;
}

/* ─── L5 Tests: Process Capability Cpk ─────────────────────────────── */

static int test_process_capability(void)
{
    SmtProcessWindow window;
    double cpk;

    window.target = 100.0;
    window.lower_limit = 90.0;
    window.upper_limit = 110.0;
    window.estimated_sigma = 2.0;

    /* Cp = (110-90)/(6*2) = 20/12 = 1.667 */
    double cp = smt_process_cp(&window);
    assert(cp >= 1.6 && cp <= 1.7);

    /* Cpk with mean=100 (centered) = same as Cp */
    cpk = smt_process_cpk(&window, 100.0);
    assert(cpk >= 1.6 && cpk <= 1.7);

    /* Cpk with mean=95 (shifted toward LSL) */
    cpk = smt_process_cpk(&window, 95.0);
    /* Cpk = min((95-90)/(3*2), (110-95)/(3*2)) = min(0.833, 2.5) = 0.833 */
    assert(cpk >= 0.8 && cpk <= 0.9);

    /* Null window protection */
    cpk = smt_process_cpk(NULL, 100.0);
    assert(cpk == 0.0);

    printf("  [PASS] Process capability tests\n");
    return 0;
}

/* ─── L1 Tests: Joint Count Estimation ─────────────────────────────── */

static int test_joint_count(void)
{
    SmdPackageType pkgs[] = {SMD_PKG_CHIP, SMD_PKG_SOIC, SMD_PKG_BGA};
    uint32_t counts[] = {100, 10, 1};
    uint32_t total;

    total = smt_estimate_joint_count(pkgs, counts, 3);
    /* Chips=100*2=200, SOIC=10*8=80, BGA=1*100=100 → 380 */
    assert(total == 380);

    printf("  [PASS] Joint count estimation test\n");
    return 0;
}

/* ─── L3/L4 Tests: Thermal Model ──────────────────────────────────── */

static int test_thermal_model(void)
{
    ThermalMass pwb;
    double rate, tau, temp;

    /* PCB: 100g FR-4, cp=1250 J/(kg·K), h=50 W/(m²·K), A=0.01 m² */
    pwb.mass_kg = 0.1;
    pwb.specific_heat_j_per_kg_k = 1250.0;
    pwb.heat_transfer_coeff = 50.0;
    pwb.surface_area_m2 = 0.01;
    pwb.current_temp_c = 25.0;

    /* τ = m·cp/(h·A) = 0.1*1250/(50*0.01) = 125/0.5 = 250s */
    tau = smt_thermal_time_constant(&pwb);
    assert(tau >= 240.0 && tau <= 260.0);

    /* dT/dt at T_amb=200°C: (200-25)/250 = 0.7 °C/s */
    rate = smt_thermal_ramp_rate(&pwb, 200.0);
    assert(rate >= 0.65 && rate <= 0.75);

    /* T after 250s (one τ): T ≈ 200 - (200-25)*exp(-1) ≈ 200 - 175*0.368 ≈ 135.6 */
    temp = smt_thermal_predict_temp(&pwb, 200.0, 250.0);
    assert(temp >= 130.0 && temp <= 140.0);

    /* Null protection */
    rate = smt_thermal_ramp_rate(NULL, 200.0);
    assert(rate == 0.0);

    printf("  [PASS] Thermal model tests\n");
    return 0;
}

/* ─── L5/L6 Tests: Reflow Profile ─────────────────────────────────── */

static int test_reflow_profile(void)
{
    ReflowProfile profile;
    SolderThermalParams alloy;
    uint32_t violations;
    double tal;

    /* Build SAC305 profile with realistic ramp rates for 60s TAL */
    profile.preheat_start_c = 25.0;
    profile.preheat_end_c = 150.0;
    profile.preheat_ramp_rate = 1.5;
    profile.soak_start_c = 150.0;
    profile.soak_end_c = 200.0;
    profile.soak_duration_s = 90.0;
    profile.soak_ramp_rate = 0.5;
    profile.reflow_peak_c = 245.0;
    profile.liquidus_temp_c = 217.0;
    profile.time_above_liquidus_s = 60.0;
    profile.reflow_ramp_rate = 1.0;      /* Slower: ~1°C/s for proper TAL */
    profile.cooling_end_c = 50.0;
    profile.cooling_ramp_rate = 2.0;     /* Slower cooling for TAL */
    profile.max_pcb_delta_t_c = 3.0;

    /* SAC305 alloy params */
    alloy.alloy = ALLOY_SAC305;
    alloy.solidus_temp_c = 217.0;
    alloy.liquidus_temp_c = 217.0;  /* nearly eutectic */
    alloy.peak_min_c = 235.0;
    alloy.peak_max_c = 250.0;
    alloy.preheat_ramp_max = 3.0;
    alloy.cooling_ramp_max = 6.0;

    /* Validate good profile — should have 0 violations */
    violations = smt_validate_reflow_profile(&profile, &alloy);
    assert(violations == 0);

    /* TAL estimation */
    tal = smt_estimate_tal(&profile);
    /* Should be around 30-90 seconds */
    assert(tal >= 20.0 && tal <= 120.0);

    /* Bad profile: peak too high */
    profile.reflow_peak_c = 300.0; /* exceeds alloy max */
    violations = smt_validate_reflow_profile(&profile, &alloy);
    assert(violations > 0);

    /* Restore and check null protection */
    profile.reflow_peak_c = 245.0;
    violations = smt_validate_reflow_profile(NULL, &alloy);
    assert(violations == 999);

    printf("  [PASS] Reflow profile tests\n");
    return 0;
}

/* ─── L5 Tests: Optimal Soak & Zone Count ──────────────────────────── */

static int test_soak_and_zones(void)
{
    ThermalMass pwb;
    SolderThermalParams alloy;
    double soak_time;
    uint32_t zones;

    pwb.mass_kg = 0.1;
    pwb.specific_heat_j_per_kg_k = 1250.0;
    pwb.heat_transfer_coeff = 50.0;
    pwb.surface_area_m2 = 0.01;
    pwb.current_temp_c = 25.0;

    alloy.alloy = ALLOY_SAC305;
    alloy.solidus_temp_c = 217.0;
    alloy.liquidus_temp_c = 217.0;
    alloy.peak_min_c = 235.0;
    alloy.peak_max_c = 250.0;
    alloy.preheat_ramp_max = 3.0;
    alloy.cooling_ramp_max = 6.0;

    soak_time = smt_optimal_soak_time(&pwb, &alloy, 50.0);
    assert(soak_time >= 30.0 && soak_time <= 180.0);

    /* 300s profile, 300mm zones, 15mm/s conveyor:
     * dwell = 300/15 = 20s per zone
     * zones = ceil(300/20) = 15 → clamp to 16 */
    zones = smt_min_reflow_zones(300.0, 300.0, 15.0);
    assert(zones >= 4 && zones <= 16);
    assert(zones == 15);  /* ceil(300/20) = 15 */

    /* Minimum 4 zones */
    zones = smt_min_reflow_zones(10.0, 300.0, 100.0);
    assert(zones == 4);

    printf("  [PASS] Soak and zone count tests\n");
    return 0;
}

/* ─── L5 Tests: Stencil Design ─────────────────────────────────────── */

static int test_stencil_design(void)
{
    double ar, min_w, rel_eff;

    /* 150 µm stencil: min aperture = 1.5*150 = 225 µm */
    min_w = smt_min_aperture_width(150.0, false);
    assert(min_w >= 220.0 && min_w <= 230.0);

    /* Nano-coated: 1.3*150 = 195 µm */
    double min_w_nano = smt_min_aperture_width(150.0, true);
    assert(min_w_nano >= 190.0 && min_w_nano <= 200.0);

    /* Area ratio: W=200, L=300, t=150
     * AR = (200*300)/(2*150*(200+300)) = 60000/150000 = 0.4 */
    ar = smt_area_ratio(200.0, 300.0, 150.0);
    assert(ar >= 0.38 && ar <= 0.42);

    /* Area ratio: W=300, L=400, t=125
     * AR = (300*400)/(2*125*(300+400)) = 120000/175000 = 0.686 */
    ar = smt_area_ratio(300.0, 400.0, 125.0);
    assert(ar >= 0.68 && ar <= 0.70);

    /* Release efficiency at AR=0.75 (above critical 0.66) */
    rel_eff = smt_paste_release_efficiency(0.75, false);
    assert(rel_eff > 0.7);  /* Should be high */
    assert(rel_eff <= 0.95); /* Capped at 0.95 */

    /* Release efficiency at AR=0.4 (way below critical) */
    double rel_bad = smt_paste_release_efficiency(0.4, false);
    assert(rel_bad < 0.1);

    /* Optimal stencil thickness for 300 µm aperture */
    double t_opt = smt_optimal_stencil_thickness(300.0);
    assert(t_opt >= 75.0 && t_opt <= 200.0);

    printf("  [PASS] Stencil design tests\n");
    return 0;
}

/* ─── L3 Tests: Herschel-Bulkley Viscosity ─────────────────────────── */

static int test_paste_viscosity(void)
{
    SolderPasteRheology paste;
    double eta;

    paste.viscosity_pa_s = 200.0;
    paste.reference_shear_rate = 100.0;
    paste.yield_stress_pa = 50.0;
    paste.power_law_index = 0.5;
    paste.thixotropy_index = 4.0;
    paste.temperature_coeff = 0.02;
    paste.slump_factor = 0.3;
    paste.tack_force_mN = 150.0;

    /* At high shear (1000 s⁻¹, like under squeegee):
     * η = 50/1000 + 200*1000^(-0.5) = 0.05 + 200*0.0316 = 0.05 + 6.32 = 6.37 */
    eta = smt_paste_viscosity(&paste, 1000.0);
    assert(eta >= 5.0 && eta <= 8.0);

    /* At low shear (1 s⁻¹, at rest):
     * η = 50/1 + 200*1^(-0.5) = 50 + 200 = 250 */
    eta = smt_paste_viscosity(&paste, 1.0);
    assert(eta >= 200.0 && eta <= 300.0);

    /* Zero shear → very high viscosity (solid-like) */
    eta = smt_paste_viscosity(&paste, 0.1);
    assert(eta > 500.0);

    /* Null protection */
    eta = smt_paste_viscosity(NULL, 100.0);
    assert(eta == 0.0);

    printf("  [PASS] Paste viscosity tests\n");
    return 0;
}

/* ─── L5 Tests: Squeegee Pressure & Paste Life ─────────────────────── */

static int test_squeegee_and_open_time(void)
{
    SolderPasteRheology paste;
    SqueegeeParams squeegee;
    StencilAperture aperture;
    double pressure, open_time;

    paste.viscosity_pa_s = 200.0;
    paste.reference_shear_rate = 100.0;
    paste.particle_size_d50_um = 30.0;
    paste.yield_stress_pa = 50.0;
    paste.power_law_index = 0.5;
    paste.slump_factor = 0.3;
    paste.tack_force_mN = 150.0;

    squeegee.angle_deg = 60.0;
    squeegee.speed_mm_per_s = 50.0;
    squeegee.pressure_N_per_cm = 1.5;

    aperture.width_um = 250.0;
    aperture.length_um = 300.0;
    aperture.area_ratio = 0.7;

    pressure = smt_squeegee_pressure(&paste, &squeegee, &aperture);
    /* Should be positive and in practical range */
    assert(pressure > 0.0);
    assert(pressure <= 5.0);

    /* Open time at 25°C, 50% RH */
    open_time = smt_paste_open_time_s(&paste, 25.0, 50.0);
    assert(open_time >= 3600.0 && open_time <= 43200.0);  /* 1-12 hours */

    /* Open time shorter at 40°C */
    double ot_hot = smt_paste_open_time_s(&paste, 40.0, 50.0);
    assert(ot_hot < open_time);  /* Hotter = shorter life */

    /* Open time at low humidity */
    double ot_dry = smt_paste_open_time_s(&paste, 25.0, 20.0);
    assert(ot_dry < open_time);  /* Drier = shorter life */

    printf("  [PASS] Squeegee pressure and open time tests\n");
    return 0;
}

/* ─── L5 Tests: Placement Accuracy ─────────────────────────────────── */

static int test_placement_accuracy(void)
{
    PlacementOffset offsets[5];
    PlacementAccuracy stats;
    double cpk, defect_rate;
    uint32_t i;

    /* Simulate 5 placement measurements */
    for (i = 0; i < 5; i++) {
        offsets[i].x_offset_um = (double)((int)i - 2) * 5.0;  /* -10,-5,0,5,10 */
        offsets[i].y_offset_um = (double)((int)i - 2) * 3.0;  /* -6,-3,0,3,6 */
        offsets[i].theta_offset_deg = 0.1 * (double)((int)i - 2);
    }

    smt_placement_accuracy_stats(offsets, 5, 50.0, 50.0, 1.0, &stats);

    /* Mean X should be near 0 */
    assert(stats.mean_x_um >= -1.0 && stats.mean_x_um <= 1.0);

    /* Sigma X should be around 7.9 (sample sd of [-10,-5,0,5,10]) */
    assert(stats.sigma_x_um >= 6.0 && stats.sigma_x_um <= 10.0);

    /* Cpk X should be reasonable */
    assert(stats.cpk_x > 0.5);

    /* Euclidean offset */
    double d = smt_euclidean_offset_um(3.0, 4.0);
    assert(d >= 4.9 && d <= 5.1);

    /* Cpk */
    cpk = smt_placement_cpk(2.0, 5.0, 50.0);
    /* Cpk = min((2+50)/(3*5), (50-2)/(3*5)) = min(3.467, 3.2) = 3.2 */
    assert(cpk >= 3.0 && cpk <= 3.5);

    /* Defect rate with σ=25, spec=50: P(|X|<spec/σ=2) → Φ(2)=0.97725
     * P_ok = erf(2/√2)² = 0.9545² ≈ 0.911 → defect ≈ 8.9% */
    defect_rate = smt_placement_defect_rate(25.0, 25.0, 50.0, 50.0);
    assert(defect_rate >= 0.08 && defect_rate <= 0.10);

    /* Good process: σ=10, spec=50: z=5, P_ok ≈ erf(5/√2=3.54)² → near 1.0 */
    double good_rate = smt_placement_defect_rate(10.0, 10.0, 50.0, 50.0);
    assert(good_rate <= 0.001);

    printf("  [PASS] Placement accuracy tests\n");
    return 0;
}

/* ─── L5 Tests: Vision Correction ──────────────────────────────────── */

static int test_vision_correction(void)
{
    VisionCorrection corr;

    /* Component offset +10 µm X, -5 µm Y, +0.5° θ */
    smt_vision_correction(10.0, -5.0, 0.5, 50.0, 5.0, &corr);

    assert(corr.correction_x_um >= -10.1 && corr.correction_x_um <= -9.9);
    assert(corr.correction_y_um >= 4.9 && corr.correction_y_um <= 5.1);
    assert(corr.correction_theta_deg >= -0.51 && corr.correction_theta_deg <= -0.49);
    assert(corr.alignment_passed == true); /* Within limits */

    /* Out-of-range correction */
    smt_vision_correction(100.0, 0.0, 0.0, 50.0, 5.0, &corr);
    assert(corr.alignment_passed == false);

    printf("  [PASS] Vision correction tests\n");
    return 0;
}

/* ─── L5 Tests: Throughput ─────────────────────────────────────────── */

static int test_throughput(void)
{
    double tput;

    /* Rated 40k CPH, 15% non-productive, 90% availability */
    tput = smt_effective_throughput_cph(40000.0, 0.15, 0.90);
    /* = 40000 * 0.85 * 0.90 = 30600 */
    assert(tput >= 30000.0 && tput <= 31000.0);

    /* Zero rated */
    tput = smt_effective_throughput_cph(0.0, 0.5, 1.0);
    assert(tput == 0.0);

    printf("  [PASS] Throughput tests\n");
    return 0;
}

/* ─── L1/L2 Tests: Defect Classification ───────────────────────────── */

static int test_defect_classification(void)
{
    DefectDisposition d;

    /* Bridging always rejected */
    d = smt_classify_defect(DEFECT_BRIDGING, IPC_CLASS_1, SMD_PKG_CHIP, 0.0, 0.0);
    assert(d == DISPOSITION_REJECT);

    d = smt_classify_defect(DEFECT_BRIDGING, IPC_CLASS_3, SMD_PKG_CHIP, 0.0, 0.0);
    assert(d == DISPOSITION_REJECT);

    /* Voiding: Class 1 accepts up to 30% */
    d = smt_classify_defect(DEFECT_VOIDING, IPC_CLASS_1, SMD_PKG_BGA, 20.0, 30.0);
    assert(d == DISPOSITION_ACCEPT);

    /* Voiding: Class 3 rejects above 15% */
    d = smt_classify_defect(DEFECT_VOIDING, IPC_CLASS_3, SMD_PKG_BGA, 20.0, 15.0);
    assert(d == DISPOSITION_REJECT);

    /* Open circuit always rejected */
    d = smt_classify_defect(DEFECT_OPEN, IPC_CLASS_1, SMD_PKG_CHIP, 0.0, 0.0);
    assert(d == DISPOSITION_REJECT);

    /* Missing component always rejected */
    d = smt_classify_defect(DEFECT_MISSING_COMPONENT, IPC_CLASS_3, SMD_PKG_BGA, 0.0, 0.0);
    assert(d == DISPOSITION_REJECT);

    printf("  [PASS] Defect classification tests\n");
    return 0;
}

/* ─── L5 Tests: Pareto Analysis ────────────────────────────────────── */

static int test_pareto_analysis(void)
{
    SmtDefectStats stats;
    memset(&stats, 0, sizeof(stats));

    /* Set up defect counts: 50 bridging, 30 insufficient, 10 cold, 5 voiding, 5 others */
    stats.defect_counts[DEFECT_BRIDGING] = 50;
    stats.defect_counts[DEFECT_INSUFFICIENT_SOLDER] = 30;
    stats.defect_counts[DEFECT_COLD_JOINT] = 10;
    stats.defect_counts[DEFECT_VOIDING] = 5;
    stats.defect_counts[DEFECT_OPEN] = 3;
    stats.defect_counts[DEFECT_TOMBSTONING] = 2;
    stats.total_defects = 100;
    stats.boards_inspected = 10;

    smt_pareto_analysis(&stats);

    /* Top defect should be bridging at 50% cumulative */
    assert(stats.top_defect_count >= 1);  /* At least some top defects */

    /* Cumulative should reach 100% (or near it) */
    /* Find max cumulative */
    double max_cum = 0.0;
    for (int i = 0; i < DEFECT_COUNT; i++) {
        if (stats.pareto_cumulative[i] > max_cum)
            max_cum = stats.pareto_cumulative[i];
    }
    assert(max_cum >= 99.0 && max_cum <= 100.0);

    printf("  [PASS] Pareto analysis tests\n");
    return 0;
}

/* ─── L3 Tests: AOI ROC Metrics ────────────────────────────────────── */

static int test_aoi_roc(void)
{
    AoiResult result;
    double tpr, fpr, ppv, npv, f1;

    result.true_positives = 85;
    result.false_positives = 10;
    result.true_negatives = 890;
    result.false_negatives = 15;
    result.total_joints = 1000;

    smt_aoi_roc_metrics(&result, &tpr, &fpr, &ppv, &npv);

    /* TPR = 85/(85+15) = 0.85 */
    assert(tpr >= 0.84 && tpr <= 0.86);
    /* FPR = 10/(10+890) = 0.0111 */
    assert(fpr >= 0.010 && fpr <= 0.012);
    /* PPV = 85/(85+10) = 0.895 */
    assert(ppv >= 0.89 && ppv <= 0.90);
    /* NPV = 890/(890+15) = 0.983 */
    assert(npv >= 0.98 && npv <= 0.99);

    /* F1 score */
    f1 = smt_aoi_f1_score(tpr, ppv);
    /* F1 = 2*0.85*0.895/(0.85+0.895) = 1.5215/1.745 = 0.872 */
    assert(f1 >= 0.86 && f1 <= 0.88);

    /* AOI optimal threshold */
    double threshold = smt_aoi_optimal_threshold(1000.0, 10.0, 0.01);
    /* λ=100, prev=0.01: threshold = 1/(1+100*0.99/0.01) ≈ 1/9901 ≈ 0.0001 */
    assert(threshold >= 0.0 && threshold <= 1.0);

    printf("  [PASS] AOI ROC metrics tests\n");
    return 0;
}

/* ─── L5 Tests: AQL Sampling Plan ──────────────────────────────────── */

static int test_aql_sampling(void)
{
    uint32_t n, ac, re;

    smt_aql_sampling_plan(1.0, 1.0, 1.0, &n, &ac, &re);
    assert(n >= 2);
    assert(ac < re);

    printf("  [PASS] AQL sampling plan test\n");
    return 0;
}

/* ─── L5 Tests: Defect Clustering ──────────────────────────────────── */

static int test_defect_clustering(void)
{
    double p;

    /* Mean=1, clustering=2: P(0) should be around p^r = (2/3)^2 = 0.444 */
    p = smt_defect_clustering_probability(0, 1.0, 2.0);
    assert(p >= 0.4 && p <= 0.5);

    /* P(1) */
    p = smt_defect_clustering_probability(1, 1.0, 2.0);
    assert(p > 0.0);

    /* No defects expected → P(0)=1 */
    p = smt_defect_clustering_probability(0, 0.0, 1.0);
    assert(p >= 0.99);

    printf("  [PASS] Defect clustering tests\n");
    return 0;
}

/* ─── L5/L6 Tests: IMC Growth ────────────────────────────────────────
 * Note: These functions are defined in smt_intermetallic.c but need
 * declarations. They test IMC physics independently.
 * Declare externally for this test file.
 */
extern double smt_imc_growth_thickness(double initial_thickness_um,
    double growth_rate_constant_um2_per_hr, double aging_time_hours);
extern double smt_imc_growth_rate(double pre_exponential_um2_per_hr,
    double activation_energy_kj_per_mol, double temperature_c);
extern double smt_imc_critical_thickness(SolderAlloyType alloy);
extern double smt_imc_thickness_after_assembly(double tal_seconds,
    double peak_temperature_c);
extern double smt_imc_reliability_index(double imc_thickness_um,
    double critical_thickness_um, double cte_pcb_ppm, double cte_component_ppm,
    double delta_temperature_c);
extern double smt_imc_lifetime_cycles(double imc_thickness_um,
    double critical_thickness_um, double cte_pcb_ppm, double cte_component_ppm,
    double delta_temperature_c, double component_length_mm, double joint_height_um);
extern double smt_imc_void_acceleration(double void_area_fraction);
extern double smt_imc_effective_thickness_with_voids(double base_thickness_um,
    double void_area_fraction);

static int test_imc_physics(void)
{
    double thickness, rate, critical, x_as_reflowed, ri, cycles, af, x_eff;

    /* Growth rate at 150°C (typical HTS aging) */
    rate = smt_imc_growth_rate(1.0e6, 85.0, 150.0);
    assert(rate > 0.0);

    /* Growth rate at 25°C (room temp, essentially zero) */
    rate = smt_imc_growth_rate(1.0e6, 85.0, 25.0);
    assert(rate < 1.0);

    /* IMC thickness after 100 hours at growth rate K=0.01 µm²/hr */
    thickness = smt_imc_growth_thickness(1.0, 0.01, 100.0);
    /* X = 1.0 + sqrt(1.0) = 2.0 */
    assert(thickness >= 1.9 && thickness <= 2.1);

    /* Critical thickness for SAC305 */
    critical = smt_imc_critical_thickness(ALLOY_SAC305);
    assert(critical >= 8.0 && critical <= 12.0);

    /* As-reflowed IMC thickness with TAL=60s, peak=245°C */
    x_as_reflowed = smt_imc_thickness_after_assembly(60.0, 245.0);
    assert(x_as_reflowed >= 0.5 && x_as_reflowed <= 5.0);

    /* Reliability index */
    ri = smt_imc_reliability_index(4.0, 10.0, 16.0, 6.0, 125.0);
    /* thickness_ratio=0.4, cte_mismatch=|16-6|/10=1.0, deltaT/100=1.25
     * RI = 0.4 * 1.0 * 1.25 = 0.5 */
    assert(ri >= 0.0 && ri <= 1.0);

    /* Lifetime: should be finite and physically reasonable.
     * Thin IMC (2µm vs 10µm critical), CTE mismatch 10ppm, 125°C range.
     * Coffin-Manson: N_f = C·(Δε)^(-m). Use values that give finite cycles. */
    cycles = smt_imc_lifetime_cycles(2.0, 10.0, 16.0, 6.0, 125.0, 10.0, 100.0);
    assert(cycles > 10.0);   /* Finite fatigue life expected */

    /* Thick IMC → shorter life */
    double short_life = smt_imc_lifetime_cycles(12.0, 10.0, 16.0, 6.0, 125.0, 10.0, 100.0);
    assert(short_life < cycles);  /* Thicker IMC must be worse */

    /* Low CTE mismatch → very long life */
    double long_life = smt_imc_lifetime_cycles(2.0, 10.0, 8.0, 7.0, 50.0, 5.0, 100.0);
    assert(long_life > cycles);  /* Less stress = more cycles */

    /* Void acceleration */
    af = smt_imc_void_acceleration(0.0);
    assert(af >= 0.99 && af <= 1.01);  /* No voids = no acceleration */

    af = smt_imc_void_acceleration(0.3);
    assert(af >= 2.0 && af <= 2.1);  /* 30% voids ≈ 2x acceleration */

    /* Effective thickness with voids */
    x_eff = smt_imc_effective_thickness_with_voids(4.0, 0.2);
    assert(x_eff > 4.0);  /* Should amplify */

    printf("  [PASS] IMC physics tests\n");
    return 0;
}

/* ─── L7 Tests: Escape Probability & Inspection ────────────────────── */

static int test_escape_and_inspection(void)
{
    double p_escape;

    /* 1% defect rate, 95% sensitivity → 0.01*0.05 = 0.0005 escaped */
    p_escape = smt_escape_probability(0.01, 0.95);
    assert(p_escape >= 0.0004 && p_escape <= 0.0006);

    /* 50% defect rate, 100% sensitivity → 0 escape */
    p_escape = smt_escape_probability(0.5, 1.0);
    assert(p_escape >= -1e-9 && p_escape <= 1e-9);

    /* Cycle time: 100 boards, 30s inspection + 5s handling */
    double cycle = smt_inspection_cycle_time(100, 30.0, 5.0);
    assert(cycle >= 3495.0 && cycle <= 3505.0);

    printf("  [PASS] Escape probability and inspection tests\n");
    return 0;
}

/* ─── L7 Tests: Board Cost Estimation ──────────────────────────────── */

static int test_board_cost(void)
{
    SmtBoardSpec board;
    double cost;

    memset(&board, 0, sizeof(board));
    strcpy(board.board_pn, "TEST-001");
    strcpy(board.board_rev, "A");
    strcpy(board.surface_finish, "ENIG");
    board.pcb_width_mm = 100.0;
    board.pcb_length_mm = 160.0;
    board.pcb_thickness_mm = 1.6;
    board.num_layers = 4;
    board.num_solder_joints = 500;
    board.ipc_class = IPC_CLASS_2;
    board.double_sided = false;

    cost = smt_estimate_board_cost(&board, 200);
    /* Area=160cm²; fab: 160*0.08*1.5(4L)*1.15(ENIG) ≈ $22.08
     * assembly: 500*0.002 = $1.00
     * total ≈ $23.08 */
    assert(cost >= 10.0 && cost <= 50.0);

    printf("  [PASS] Board cost estimation tests\n");
    return 0;
}

/* ─── L7 Tests: Joint Reliability ──────────────────────────────────── */

static int test_joint_reliability(void)
{
    double rf;

    /* Typical FR-4 (CTE≈16 ppm/°C) with Al2O3 ceramic (CTE≈6 ppm/°C),
     * SAC305 alloy, 125°C temperature cycle. */
    rf = smt_joint_reliability_factor(16.0, 6.0, 125.0, ALLOY_SAC305);
    /* k_alloy=0.75, delta_cte=10, scaled_strain=(10/10)*(125/100)=1.25
     * rf = 0.75*1.25 = 0.9375 */
    assert(rf >= 0.8 && rf <= 1.1);

    /* Sn63Pb37 baseline should be ~1.0 */
    double rf_snpb = smt_joint_reliability_factor(16.0, 6.0, 100.0, ALLOY_SN63PB37);
    assert(rf_snpb >= 0.9 && rf_snpb <= 1.1);

    printf("  [PASS] Joint reliability tests\n");
    return 0;
}

/* ─── Main Test Runner ──────────────────────────────────────────────── */

int main(void)
{
    int failures = 0;
    printf("=== mini-smt-assembly Test Suite ===\n\n");

    /* L1 - Definitions */
    printf("[L1] Testing core definitions...\n");
    failures += test_dpmo_dpu_fpy();
    failures += test_joint_count();
    failures += test_defect_classification();

    /* L3 - Math Structures */
    printf("\n[L3] Testing mathematical structures...\n");
    failures += test_thermal_model();
    failures += test_paste_viscosity();
    failures += test_aoi_roc();

    /* L4 - Fundamental Laws */
    printf("\n[L4] Testing fundamental laws...\n");
    failures += test_sigma_level();
    failures += test_yield_models();

    /* L5 - Algorithms */
    printf("\n[L5] Testing algorithms...\n");
    failures += test_process_capability();
    failures += test_reflow_profile();
    failures += test_soak_and_zones();
    failures += test_stencil_design();
    failures += test_squeegee_and_open_time();
    failures += test_placement_accuracy();
    failures += test_vision_correction();
    failures += test_throughput();
    failures += test_pareto_analysis();
    failures += test_aql_sampling();
    failures += test_defect_clustering();

    /* L6 - IMC Physics */
    printf("\n[L6] Testing IMC canonical problems...\n");
    failures += test_imc_physics();

    /* L7 - Applications */
    printf("\n[L7] Testing applications...\n");
    failures += test_escape_and_inspection();
    failures += test_board_cost();
    failures += test_joint_reliability();

    printf("\n=== Results: %d test groups failed ===\n", failures);
    return failures;
}
