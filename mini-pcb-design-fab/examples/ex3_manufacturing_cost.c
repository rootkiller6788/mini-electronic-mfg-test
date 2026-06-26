/**
 * ex3_manufacturing_cost.c — Example: PCB Cost Estimation & DFM
 *
 * Demonstrates PCB fabrication cost estimation and design-for-manufacturing
 * analysis. L7 application: prototype vs production cost comparison.
 */

#include "pcb_manufacturing.h"
#include "pcb_drc.h"
#include "pcb_stackup.h"
#include <stdio.h>

int main(void) {
    printf("=== Example 3: PCB Cost Estimation & DFM ===\n\n");

    /* ── Prototype Board Quote ─────────────────────── */
    printf("1. Prototype Board (4-layer, 2×3 inch):\n");
    PCBQuoteParams proto = {
        .board_area_inch2       = 6.0,
        .num_layers             = 4,
        .copper_weight_oz       = 1.0,
        .inner_copper_weight_oz = 0.5,
        .min_trace_space_mils   = 6,
        .min_drill_mils         = 12.0,
        .num_different_drills   = 3,
        .has_blind_buried_vias  = 0,
        .has_impedance_control  = 1,
        .finish                 = FINISH_ENIG,
        .solder_mask_color      = 0,
        .silkscreen_color       = 0,
        .quantity               = 5,
        .lead_time_days         = 5,
        .is_prototype           = 1
    };

    PCBCostEstimate est_proto;
    pcb_cost_estimate(&proto, &est_proto);
    printf("  Unit cost:        $%.2f\n", est_proto.unit_cost);
    printf("  Total cost:       $%.2f\n", est_proto.total_cost);
    printf("  Tooling NRE:      $%.2f\n", est_proto.tooling_nre);
    printf("  Material:         $%.2f\n", est_proto.material_cost);
    printf("  Labor:            $%.2f\n", est_proto.labor_cost);
    printf("  Lead time:        %d days\n",
           pcb_lead_time_estimate(&proto));

    /* ── Production Board Quote ────────────────────── */
    printf("\n2. Production Board (4-layer, 2×3 inch, qty=1000):\n");
    PCBQuoteParams prod = proto;
    prod.quantity = 1000;
    prod.is_prototype = 0;
    prod.lead_time_days = 15;
    prod.finish = FINISH_HASL;

    PCBCostEstimate est_prod;
    pcb_cost_estimate(&prod, &est_prod);
    printf("  Unit cost:        $%.2f\n", est_prod.unit_cost);
    printf("  Total cost:       $%.2f\n", est_prod.total_cost);
    printf("  Tooling NRE:      $%.2f\n", est_prod.tooling_nre);
    printf("  Lead time:        %d days\n",
           pcb_lead_time_estimate(&prod));

    double savings = (est_proto.unit_cost - est_prod.unit_cost) * 100.0 /
                     est_proto.unit_cost;
    printf("  Production saves: %.0f%% per unit vs prototype\n", savings);

    /* ── Advanced HDI Board ────────────────────────── */
    printf("\n3. HDI Board (8-layer, 1×1 inch, qty=100):\n");
    PCBQuoteParams hdi = {
        .board_area_inch2       = 1.0,
        .num_layers             = 8,
        .copper_weight_oz       = 0.5,
        .inner_copper_weight_oz = 0.5,
        .min_trace_space_mils   = 3,
        .min_drill_mils         = 4.0,
        .num_different_drills   = 5,
        .has_blind_buried_vias  = 1,
        .has_impedance_control  = 1,
        .finish                 = FINISH_ENIG,
        .quantity               = 100,
        .lead_time_days         = 15,
        .is_prototype           = 0
    };

    PCBCostEstimate est_hdi;
    pcb_cost_estimate(&hdi, &est_hdi);
    printf("  Unit cost:        $%.2f\n", est_hdi.unit_cost);
    printf("  Total:            $%.2f\n", est_hdi.total_cost);
    printf("  Lead time:        %d days\n",
           pcb_lead_time_estimate(&hdi));

    /* ── Surface Finish Comparison ─────────────────── */
    printf("\n4. Surface Finish Comparison:\n");
    SurfaceFinish finishes[] = {
        FINISH_HASL, FINISH_ENIG, FINISH_IMMERSION_AG,
        FINISH_OSP, FINISH_HARD_GOLD
    };
    const char *fnames[] = {"HASL", "ENIG", "Immersion Ag", "OSP", "Hard Gold"};
    for (int i = 0; i < 5; i++) {
        const SurfaceFinishSpec *spec = surface_finish_spec(finishes[i]);
        printf("  %-14s: cost=%.1fx, shelf=%dmo, RoHS=%s\n",
               fnames[i], spec->cost_factor, (int)spec->shelf_life_months,
               spec->is_pb_free ? "Yes" : "No");
    }

    /* ── Production Metrics ────────────────────────── */
    printf("\n5. Production Yield (Cpk Analysis):\n");
    double trace_widths[] = {5.8, 6.1, 5.9, 6.0, 6.2, 5.7, 6.0, 6.1, 5.9, 6.0};
    double mean, stddev;
    double cpk = process_capability_cpk(trace_widths, 10, 6.5, 5.5, &mean, &stddev);
    printf("  Trace width: mean=%.2f, σ=%.2f mil\n", mean, stddev);
    printf("  Cpk = %.2f (%s)\n", cpk,
           cpk >= 1.67 ? "Excellent (6σ)" :
           cpk >= 1.33 ? "Capable (4σ)" :
           cpk >= 1.0  ? "Marginal" : "Poor");
    double fpy = first_pass_yield_from_dpmo(500.0, 100);
    printf("  FPY @ 500 DPMO, 100 opportunities: %.1f%%\n", fpy * 100.0);

    printf("\n=== Cost & Manufacturing Analysis Complete ===\n");
    return 0;
}
