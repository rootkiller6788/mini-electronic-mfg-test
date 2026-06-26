/* example_fta_battery.c - Fault Tree Analysis of Li-ion battery failure */
#include "failure_diagnostics.h"
#include <stdio.h>
#include <math.h>

int main(void)
{
    printf("=== FTA: Li-ion Battery Failure ===\n\n");

    fa_fta_node_t *top = fa_fta_create_gate(0, FA_FTA_GATE_OR, "Battery Failure");
    fa_fta_node_t *cell_fail = fa_fta_create_gate(1, FA_FTA_GATE_OR, "Cell Failure");
    fa_fta_node_t *bms_fail = fa_fta_create_gate(2, FA_FTA_GATE_OR, "BMS Failure");
    fa_fta_node_t *pack_fail = fa_fta_create_gate(3, FA_FTA_GATE_AND, "Pack Mechanical Failure");

    fa_fta_node_t *thermal = fa_fta_create_event(4, FA_FTA_EVENT_BASIC, "Thermal Runaway");
    fa_fta_node_t *dendrite = fa_fta_create_event(5, FA_FTA_EVENT_BASIC, "Li Dendrite Short");
    fa_fta_node_t *aging    = fa_fta_create_event(6, FA_FTA_EVENT_BASIC, "Capacity Fade");

    fa_fta_node_t *soc_fail = fa_fta_create_event(7, FA_FTA_EVENT_BASIC, "SOC Estimation Error");
    fa_fta_node_t *bal_fail = fa_fta_create_event(8, FA_FTA_EVENT_BASIC, "Cell Balancing Failure");

    fa_fta_node_t *seal    = fa_fta_create_event(9, FA_FTA_EVENT_BASIC, "Seal Breach");
    fa_fta_node_t *impact  = fa_fta_create_event(10, FA_FTA_EVENT_BASIC, "External Impact");

    fa_fta_set_probability(thermal, 1e-6);
    fa_fta_set_probability(dendrite, 5e-7);
    fa_fta_set_probability(aging, 2e-5);
    fa_fta_set_probability(soc_fail, 1e-5);
    fa_fta_set_probability(bal_fail, 8e-6);
    fa_fta_set_probability(seal, 3e-7);
    fa_fta_set_probability(impact, 1e-7);

    fa_fta_add_child(cell_fail, thermal);
    fa_fta_add_child(cell_fail, dendrite);
    fa_fta_add_child(cell_fail, aging);
    fa_fta_add_child(bms_fail, soc_fail);
    fa_fta_add_child(bms_fail, bal_fail);
    fa_fta_add_child(pack_fail, seal);
    fa_fta_add_child(pack_fail, impact);
    fa_fta_add_child(top, cell_fail);
    fa_fta_add_child(top, bms_fail);
    fa_fta_add_child(top, pack_fail);

    fa_fta_evaluate_top(top);
    printf("TOP Event: P(TOP) = %.6e\n\n", top->node_probability);

    printf("Sub-system Contributions:\n");
    printf("  Cell Failure:     P = %.6e\n", cell_fail->node_probability);
    printf("  BMS Failure:      P = %.6e\n", bms_fail->node_probability);
    printf("  Pack Mech Fail:   P = %.6e\n", pack_fail->node_probability);

    fa_fta_result_t result;
    fa_fta_compute_importance(top, &result);
    printf("\nImportance Measures:\n");
    printf("  Birnbaum (thermal):     %.6f\n", result.birnbaum_importance ? result.birnbaum_importance[0] : 0.0);
    printf("  Criticality (thermal):  %.6f\n", result.criticality_importance ? result.criticality_importance[0] : 0.0);

    fa_fta_free_tree(top);
    printf("\n=== FTA Example Complete ===\n");
    return 0;
}
