/* example_fmea_power_supply.c - FMEA of a DC-DC power supply */
#include "failure_mode_effect.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    printf("=== FMEA: DC-DC Power Supply ===\n\n");

    fa_fmea_config_t fmea;
    fa_fmea_init(&fmea, FA_FMEA_TYPE_DESIGN, "DC-DC Buck Converter 12V to 5V/3A");
    fmea.rpn_threshold = 80;
    fmea.severity_threshold = 7;

    fa_fmea_item_t items[] = {
        {0, "MOSFET Q1", "High-side switch", FA_MODE_SHORT,
         "Gate oxide breakdown due to overvoltage",
         "Switch always on", "Output overvoltage", "Load damage, fire risk",
         9, 3, 5, 0, 0, 0.5, 0.8, 1e-6, 10000,
         "Gate clamp TVS, UVLO", "Add series gate resistor", "EE Team", "Open", 0,0,0,0},
        {0, "Capacitor C1", "Input filter", FA_MODE_OPEN,
         "Electrolyte dry-out at high temp",
         "Increased ripple", "EMI exceeds limits", "System instability",
         5, 6, 4, 0, 0, 0.3, 1.0, 5e-6, 10000,
         "Temp derating guideline", "Use polymer capacitor", "EE Team", "Open", 0,0,0,0},
        {0, "Inductor L1", "Energy storage", FA_MODE_SHORT,
         "Winding insulation breakdown",
         "Overcurrent", "MOSFET stress", "Converter shutdown",
         7, 2, 6, 0, 0, 0.4, 0.9, 5e-7, 10000,
         "Hi-pot testing", "Add margin to saturation", "", "", 0,0,0,0},
        {0, "Controller IC U1", "PWM regulation", FA_MODE_FUNCTIONAL_LOSS,
         "ESD damage during handling",
         "No switching", "No output", "System down",
         8, 4, 3, 0, 0, 0.2, 0.7, 1e-6, 10000,
         "ESD protection diodes", "Improve ESD procedures", "MFG Team", "Open", 0,0,0,0},
        {0, "Diode D1", "Freewheeling", FA_MODE_SHORT,
         "Thermal runaway from overcurrent",
         "Shoot-through", "MOSFET failure", "Converter destruction",
         8, 3, 5, 0, 0, 0.3, 0.8, 8e-7, 10000,
         "Thermal simulation", "Use Schottky with margin", "", "", 0,0,0,0},
    };

    for (int i = 0; i < 5; i++) {
        fa_fmea_add_item(&fmea, &items[i]);
    }

    fa_fmea_compute_all_rpn(&fmea);

    printf("%-20s %-15s %3s %3s %3s %4s %s\n",
           "Component", "Failure Mode", "S", "O", "D", "RPN", "Risk");
    printf("======================================================================\n");

    for (size_t i = 0; i < fmea.n_items; i++) {
        fa_fmea_item_t *item = &fmea.items[i];
        printf("%-20s %-15s %3d %3d %3d %4d %s\n",
               item->item_name,
               item->failure_cause,
               item->severity_rating,
               item->occurrence_rating,
               item->detection_rating,
               item->rpn,
               item->rpn >= fmea.rpn_threshold ? "HIGH" :
               item->severity_rating >= fmea.severity_threshold ? "CRIT-S" : "OK");
    }

    printf("\nTop RPN Items:\n");
    size_t ranked[10];
    fa_fmea_rank_by_rpn(&fmea, ranked);
    for (size_t i = 0; i < fmea.n_items && i < 3; i++) {
        printf("  #%zu: %s (RPN=%d)\n", i+1,
               fmea.items[ranked[i]].item_name,
               fmea.items[ranked[i]].rpn);
    }

    fa_fmeca_result_t fmeca;
    fa_fmea_criticality_analysis(&fmea, FA_CRITICALITY_QUANTITATIVE, &fmeca);
    printf("\nFMECA Summary: %s\n", fmeca.summary);
    fa_fmeca_free(&fmeca);
    fa_fmea_free(&fmea);

    printf("\n=== FMEA Example Complete ===\n");
    return 0;
}
