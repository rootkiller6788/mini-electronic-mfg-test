/**
 * ex1_basic_stackup.c — Example: PCB stackup creation and validation
 *
 * Demonstrates creating standard PCB stackup configurations
 * and validating them against manufacturing constraints.
 * L6 canonical problem: multi-layer stackup design.
 */

#include "pcb_stackup.h"
#include <stdio.h>

int main(void) {
    printf("=== Example 1: PCB Stackup Design ===\n\n");

    /* 2-layer standard stackup */
    PCBStackup s2;
    stackup_create_2layer(&s2);
    printf("2-Layer Stackup: %s\n", s2.description);
    printf("  Layers: %zu, Total thickness: %.1f mil\n",
           s2.num_layers, s2.total_thickness_mils);
    for (size_t i = 0; i < s2.num_layers; i++) {
        printf("  [%zu] %-20s type=%d thickness=%.1f mil\n",
               i+1, s2.layers[i].name, s2.layers[i].type,
               s2.layers[i].thickness_mils);
    }

    /* 4-layer controlled-impedance stackup */
    printf("\n4-Layer Controlled-Impedance Stackup:\n");
    PCBStackup s4;
    stackup_create_4layer_standard(&s4);
    printf("  %s\n", s4.description);
    printf("  Impedance controlled: %s, Target Z0: %.1f Ω\n",
           s4.impedance_controlled ? "Yes" : "No", s4.target_impedance);
    printf("  Total thickness: %.1f mil (%.2f mm)\n",
           s4.total_thickness_mils, s4.total_thickness_mils * 0.0254);

    /* Validate */
    char warnings[8][128];
    int nw = stackup_validate(&s4, warnings, 8);
    printf("  Validation warnings: %d\n", nw);
    for (int w = 0; w < nw; w++) {
        printf("    ⚠ %s\n", warnings[w]);
    }

    /* 4-layer RF stackup (Rogers 4350B) */
    printf("\n4-Layer RF Stackup (Rogers 4350B on top):\n");
    PCBStackup srf;
    stackup_create_4layer_rf(&srf);
    printf("  %s\n", srf.description);
    printf("  Total thickness: %.1f mil\n", srf.total_thickness_mils);
    double dk_eff = stackup_effective_dk(&srf, 0, 3);
    printf("  Effective Dk (L1 to L3): %.2f\n", dk_eff);

    /* Flex PCB */
    printf("\n4-Layer Flex PCB:\n");
    PCBStackup sflex;
    stackup_create_flex_4layer(&sflex);
    printf("  %s\n", sflex.description);
    printf("  Total thickness: %.1f mil\n", sflex.total_thickness_mils);

    printf("\n=== Stackup Design Complete ===\n");
    return 0;
}
