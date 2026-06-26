/**
 * example_stencil_design.c — Stencil Design for Mixed-Technology SMT Board
 *
 * Demonstrates end-to-end stencil aperture design:
 *   1. Characterize board component mix (fine-pitch QFP + 0201 + BGA)
 *   2. Compute optimal stencil thickness balancing all requirements
 *   3. Verify area ratios for each aperture type
 *   4. Predict paste release efficiency and volume
 *   5. Assess paste slump risk for 0201 components
 *
 * Knowledge: L6 Canonical Problem — Stencil Aperture Optimization
 *
 * Build: gcc -I../include example_stencil_design.c ../src/smt_core.c
 *        ../src/smt_paste.c -lm -o example_stencil_design
 */

#include <stdio.h>
#include <math.h>
#include "smt_core.h"
#include "smt_paste.h"

int main(void)
{
    printf("=== Example: Stencil Design for Mixed-Technology Board ===\n\n");

    /* ─── Step 1: Define component requirements ──────────────────── */
    printf("Component Mix:\n");
    printf("  1× TQFP-100 (0.5mm pitch, pad width ~250 µm)\n");
    printf("  50× 0603 chip (pad ~800 µm × 900 µm)\n");
    printf("  20× 0402 chip (pad ~500 µm × 600 µm)\n");
    printf("  10× 0201 chip (pad ~300 µm × 350 µm)\n");
    printf("  1× BGA-256 (0.8mm pitch, pad ~450 µm diameter)\n\n");

    /* ─── Step 2: Finest aperture constraints ─────────────────────── */
    double min_pad_width = 250.0;  /* TQFP-100 with 0.5mm pitch */
    double min_pad_length = 350.0; /* TQFP pad length */

    /* Compute minimum aperture with standard and nano-coated stencil */
    double min_aperture_std = smt_min_aperture_width(120.0, false);
    printf("Standard stencil (120 µm thick):\n");
    printf("  Min aperture width: %.0f µm (AR ≥ 1.5)\n", min_aperture_std);

    /* Check if TQFP pad fits */
    if (min_pad_width >= min_aperture_std) {
        printf("  ✓ TQFP pad (%.0f µm) meets aspect ratio requirement\n", min_pad_width);
    } else {
        printf("  ⚠ TQFP pad too narrow for 120 µm stencil!\n");
    }

    /* ─── Step 3: Compute optimal stencil thickness ────────────────── */
    double t_opt = smt_optimal_stencil_thickness(min_pad_width);
    printf("\nOptimal stencil thickness: %.0f µm\n", t_opt);

    double min_aperture_opt = smt_min_aperture_width(t_opt, false);
    printf("  Minimum aperture at this thickness: %.0f µm\n", min_aperture_opt);

    /* ─── Step 4: Area ratios for each component type ──────────────── */
    printf("\n--- Area Ratio Analysis (t=%.0f µm) ---\n", t_opt);
    printf("Component        Pad W×L (μm)   Area Ratio   Status\n");
    printf("─────────────────────────────────────────────────────\n");

    struct {
        const char *name;
        double w, l;
    } comps[] = {
        {"TQFP-100",   min_pad_width, min_pad_length},
        {"BGA-256",    450.0, 450.0},
        {"0201 chip",  300.0, 350.0},
        {"0402 chip",  500.0, 600.0},
        {"0603 chip",  800.0, 900.0},
    };
    int n = sizeof(comps)/sizeof(comps[0]);

    double worst_ar = 1.0;
    const char *worst_name = "";

    for (int i = 0; i < n; i++) {
        double ar = smt_area_ratio(comps[i].w, comps[i].l, t_opt);
        const char *status;
        if (ar >= 0.75) {
            status = "GOOD";
        } else if (ar >= 0.66) {
            status = "ACCEPTABLE";
        } else {
            status = "REJECT (IPC-7525B)";
        }
        printf("%-15s %6.0f×%-6.0f  %10.4f   %s\n",
               comps[i].name, comps[i].w, comps[i].l, ar, status);

        if (ar < worst_ar) {
            worst_ar = ar;
            worst_name = comps[i].name;
        }
    }

    printf("\n  IPC-7525B minimum area ratio: 0.66\n");
    printf("  Worst case: %s (AR = %.4f)\n\n", worst_name, worst_ar);

    /* ─── Step 5: Paste release efficiency ──────────────────────────── */
    printf("--- Paste Release Efficiency ---\n");
    /* Try nano-coated for fine pitch */
    for (int i = 0; i < n; i++) {
        double ar = smt_area_ratio(comps[i].w, comps[i].l, t_opt);
        double eff_std = smt_paste_release_efficiency(ar, false);
        double eff_nano = smt_paste_release_efficiency(ar, true);
        printf("%-15s AR=%.3f → std: %.1f%%, nano: %.1f%%\n",
               comps[i].name, ar, eff_std*100.0, eff_nano*100.0);
    }

    /* ─── Step 6: Solder paste rheology and slump ──────────────────── */
    printf("\n--- Paste Slump Risk Assessment ---\n");
    SolderPasteRheology paste;
    paste.viscosity_pa_s = 200.0;
    paste.yield_stress_pa = 50.0;
    paste.power_law_index = 0.5;
    paste.slump_factor = 0.3;
    paste.tack_force_mN = 150.0;

    /* 0201 chip: pad spacing ~150 µm */
    double pad_spacing_0201 = 150.0;
    double slump_risk = smt_paste_slump_risk(&paste, t_opt,
                                              pad_spacing_0201, 3600.0);
    printf("0201 after 1 hour: risk = %.3f\n", slump_risk);
    if (slump_risk > 1.0) {
        printf("  ⚠ HIGH slump risk — consider lower stencil thickness\n");
    } else if (slump_risk > 0.5) {
        printf("  ~ Moderate slump risk — monitor closely\n");
    } else {
        printf("  ✓ Low slump risk\n");
    }

    /* 0603 chip: pad spacing ~400 µm */
    double slump_0603 = smt_paste_slump_risk(&paste, 150.0,
                                              400.0, 3600.0);
    printf("0603 after 1 hour (t=150µm): risk = %.3f\n", slump_0603);

    /* ─── Step 7: Squeegee pressure ────────────────────────────────── */
    printf("\n--- Squeegee Requirements ---\n");
    SqueegeeParams squeegee;
    squeegee.angle_deg = 60.0;
    squeegee.speed_mm_per_s = 40.0;
    squeegee.pressure_N_per_cm = 1.0;

    StencilAperture ap_tqfp;
    ap_tqfp.width_um = min_pad_width;
    ap_tqfp.length_um = min_pad_length;
    ap_tqfp.area_ratio = worst_ar;

    paste.particle_size_d50_um = 30.0;  /* Type 3 powder */

    double pressure = smt_squeegee_pressure(&paste, &squeegee, &ap_tqfp);
    printf("Required squeegee pressure: %.2f N/cm (linear)\n", pressure);
    printf("Typical range: 0.5-3.0 N/cm\n");

    /* ─── Step 8: Paste open time ──────────────────────────────────── */
    double open_time = smt_paste_open_time_s(&paste, 25.0, 50.0);
    printf("\nPaste open time (25°C, 50%% RH): %.1f hours\n",
           open_time / 3600.0);

    printf("\n=== Stencil Design Complete ===\n");
    return 0;
}
