/**
 * ex_digital_pattern.c — Digital Pattern Test Example
 *
 * Demonstrates a complete digital functional test using
 * walking-ones and walking-zeros patterns for stuck-at
 * fault detection on a digital IC.
 *
 * This models production testing of a simple digital
 * logic device (e.g., 74-series logic, or a GPIO bank
 * of an MCU used in consumer electronics — iPhone, etc.).
 *
 * Application (L7): Digital IC functional test in volume
 * manufacturing at suppliers like TSMC, ASE, Amkor.
 */
#include "ate_digital.h"
#include "ate_fault.h"
#include "ate_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(void) {
    printf("============================================\n");
    printf("  ATE Digital Pattern Test Example\n");
    printf("  8-bit GPIO Bank (Consumer MCU)\n");
    printf("============================================\n\n");

    uint32_t num_pins = 8;

    /* Step 1: Walking-Ones Pattern */
    printf("--- Step 1: Walking-Ones Pattern ---\n");
    AteDigitalPattern wo_pat = {0};
    if (!ate_digital_generate_walking_ones(&wo_pat, num_pins)) {
        printf("ERROR: Failed to generate walking-ones pattern\n");
        return 1;
    }

    printf("Pattern: %s\n", wo_pat.pattern_name);
    printf("Pins: %u, Vectors: %zu\n", wo_pat.pin_count, wo_pat.num_vectors);
    printf("Timing: cycle=%.1fns, drive_on=%.1fns, strobe=%.1fns\n",
           wo_pat.timing.t_cycle_ns,
           wo_pat.timing.t_drive_on_ns,
           wo_pat.timing.t_strobe_ns);

    printf("\nWalking-Ones vectors:\n");
    for (size_t v = 0; v < wo_pat.num_vectors; v++) {
        printf("  V[%zu]: data=0x%02X, mask=0x%02X\n",
               v, wo_pat.vectors[v].data_value,
               wo_pat.vectors[v].pin_mask);
    }

    /* Execute walking-ones */
    AteDigitalResult wo_result;
    ate_digital_execute(&wo_pat, &wo_result);
    printf("\nWalking-Ones Result: %s (failures=%u)\n",
           wo_result.pattern_passed ? "PASS" : "FAIL",
           wo_result.total_failures);

    /* Step 2: Walking-Zeros Pattern */
    printf("\n--- Step 2: Walking-Zeros Pattern ---\n");
    AteDigitalPattern wz_pat = {0};
    ate_digital_generate_walking_zeros(&wz_pat, num_pins);

    printf("Pattern: %s\n", wz_pat.pattern_name);
    printf("Walking-Zeros vectors:\n");
    for (size_t v = 0; v < wz_pat.num_vectors; v++) {
        printf("  V[%zu]: data=0x%02X, mask=0x%02X\n",
               v, wz_pat.vectors[v].data_value,
               wz_pat.vectors[v].pin_mask);
    }

    AteDigitalResult wz_result;
    ate_digital_execute(&wz_pat, &wz_result);
    printf("\nWalking-Zeros Result: %s (failures=%u)\n",
           wz_result.pattern_passed ? "PASS" : "FAIL",
           wz_result.total_failures);

    /* Step 3: Fault Coverage Analysis */
    printf("\n--- Step 3: Fault Coverage Analysis ---\n");

    AteFaultList faults = {0};
    faults.num_faults = 2 * num_pins; /* SA0 + SA1 per pin */
    faults.faults = (AteFault *)malloc(faults.num_faults * sizeof(AteFault));

    for (uint32_t p = 0; p < num_pins; p++) {
        /* Stuck-at-0 fault on pin p */
        faults.faults[2*p] = (AteFault){
            .gate_name = "GPIO_out",
            .pin_number = p,
            .type = ATE_FAULT_SA0,
            .stuck_value = 0
        };
        /* Stuck-at-1 fault on pin p */
        faults.faults[2*p+1] = (AteFault){
            .gate_name = "GPIO_out",
            .pin_number = p,
            .type = ATE_FAULT_SA1,
            .stuck_value = 1
        };
    }

    /* Collapse equivalent faults */
    AteFaultList collapsed = {0};
    size_t collapsed_count = ate_fault_collapse(&faults, &collapsed, 1);
    printf("Fault list: %zu original → %zu collapsed\n",
           faults.num_faults, collapsed_count);

    /* Compute coverage (walking-ones+zeros detect all SA0/SA1 faults) */
    AteFaultCoverage coverage;
    ate_fault_compute_coverage(faults.num_faults, 0, faults.num_faults, &coverage);
    printf("Fault coverage: %.1f%%, Efficiency: %.1f%%\n",
           coverage.coverage_pct, coverage.test_efficiency);

    /* Step 4: Dynamic PAT Limits (for IDD current test) */
    printf("\n--- Step 4: Dynamic PAT Limits ---\n");
    double mean = 0.0, var = 0.0;
    size_t count = 0;
    double lower, upper;

    /* Simulate 20 devices passing through IDD test */
    double idd_values[] = {45.2, 46.1, 44.8, 45.5, 45.0, 44.9,
                           46.2, 45.3, 44.7, 45.8, 45.1, 45.4,
                           44.6, 46.0, 45.7, 44.5, 45.9, 46.3,
                           45.6, 44.4};
    for (int i = 0; i < 20; i++) {
        ate_dynamic_pat_update(idd_values[i], 6.0, &mean, &var,
                               &count, &lower, &upper);
        int pass = (idd_values[i] >= lower && idd_values[i] <= upper) ? 1 : 0;
        printf("  Device %2d: IDD=%.1fmA  [%.1f, %.1f] → %s\n",
               i+1, idd_values[i], lower, upper, pass ? "PASS" : "FAIL");
    }
    printf("\nFinal PAT limits: [%.1f, %.1f] mA\n", lower, upper);

    /* Step 5: Eye Diagram Analysis */
    printf("\n--- Step 5: Eye Diagram Analysis ---\n");
    double data_rate_mbps = 100.0; /* 100 Mbps */
    double ui = ate_digital_cycle_time_from_rate(data_rate_mbps);
    double sigma_tj = 0.5; /* 0.5 ns RMS jitter */
    double eye = ate_digital_eye_opening(ui, sigma_tj, 1e-12);

    printf("Data rate: %.0f Mbps, UI: %.2f ns\n", data_rate_mbps, ui);
    printf("RMS jitter: %.2f ns\n", sigma_tj);
    printf("Eye opening: %.2f ns (%.1f%% of UI)\n",
           eye, eye / ui * 100.0);

    /* Cleanup */
    free(wo_pat.vectors);
    free(wz_pat.vectors);
    free(faults.faults);
    free(collapsed.faults);

    printf("\n============================================\n");
    printf("  Digital Pattern Test Complete\n");
    printf("============================================\n");
    return 0;
}
