/**
 * ex_continuity_test.c — End-to-End Continuity & Parametric Test Example
 *
 * Demonstrates a complete continuity and parametric test flow
 * for a semiconductor device on an ATE system.
 *
 * This example models testing an automotive SoC (e.g., an engine
 * control unit MCU) with the test flow:
 *   1. Contact/continuity check on all pins
 *   2. Input leakage (IIH/IIL) test
 *   3. Output drive (VOH/VOL) test
 *   4. Supply current (IDD) test
 *   5. Final bin classification
 *
 * Application (L7): Automotive IC test per AEC-Q100 standards.
 * Automakers like Toyota, Ford, and suppliers like Bosch require
 * 100% testing with near-zero DPM targets.
 */
#include "ate_core.h"
#include "ate_pmu.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("============================================\n");
    printf("  ATE Continuity & Parametric Test Example\n");
    printf("  Automotive SoC (AEC-Q100 Grade 1)\n");
    printf("============================================\n\n");

    /* System configuration */
    AteSystem sys = {
        .tester_model = "Teradyne UltraFLEX",
        .handler_model = "Multitest MT9928",
        .num_pin_electronics_channels = 256,
        .num_pmu_channels = 8,
        .num_rf_ports = 4,
        .system_noise_floor = 1e-4,
        .max_sample_rate = 200e6,
        .num_sites = 4,
        .ambient_temp_c = 25.0,
        .humidity_pct = 45.0
    };

    /* DUT identification: Engine Control MCU */
    AteDutId dut = {
        .device_name = "RH850/P1M",
        .lot_id = "LOT-2026-KW25",
        .wafer_id = "WF-12-34567",
        .die_x = 150, .die_y = 200,
        .package_type = "QFP-144",
        .date_code = "2525"
    };

    printf("DUT: %s  Package: %s  Lot: %s\n",
           dut.device_name, dut.package_type, dut.lot_id);
    printf("Tester: %s  Sites: %u\n\n",
           sys.tester_model, sys.num_sites);

    /* Test limits with guard bands */
    AteTestLimits voh_limits, vol_limits, idd_limits, leak_limits;

    ate_compute_guard_band(4.5, 5.5, 0.02, 3.0, &voh_limits);   /* VOH */
    ate_compute_guard_band(0.0, 0.4,  0.02, 3.0, &vol_limits);   /* VOL */
    ate_compute_guard_band(0.0, 80.0, 0.5,  3.0, &idd_limits);   /* IDD mA */
    ate_compute_guard_band(0.0, 500.0, 5.0, 3.0, &leak_limits);  /* nA */

    /* Array of test results for bin resolution */
    AteResult results[8];
    const char *step_names[8] = {
        "cont_pin1", "cont_pin2", "leak_IIH", "leak_IIL",
        "VOH_VDD", "VOL_GND", "IDD_static", "IDD_dynamic"
    };

    /* Simulate test step results */
    results[0] = ATE_RESULT_PASS; /* continuity pin 1 OK */
    results[1] = ATE_RESULT_PASS; /* continuity pin 2 OK */
    results[2] = ATE_RESULT_PASS; /* IIH leakage OK */
    results[3] = ATE_RESULT_PASS; /* IIL leakage OK */
    results[4] = ATE_RESULT_MARGINAL; /* VOH marginal (in guard band) */
    results[5] = ATE_RESULT_PASS; /* VOL OK */
    results[6] = ATE_RESULT_PASS; /* IDD static OK */
    results[7] = ATE_RESULT_PASS; /* IDD dynamic OK */

    printf("Test Results:\n");
    const char *res_str[] = {"PASS", "FAIL", "MARGINAL", "NT", "ABORT"};
    for (int i = 0; i < 8; i++) {
        printf("  [%d] %-15s → %s\n", i, step_names[i],
               res_str[results[i]]);
    }

    /* Final bin resolution */
    AteBin final_bin = ate_resolve_final_bin(results, step_names, 8);
    const char *bin_str[] = {"GOOD", "OPEN", "SHORT", "PARAM_FAIL",
                              "FUNC_FAIL", "SPEED_FAIL", "IDD_FAIL",
                              "TIMING_FAIL", "ANALOG_FAIL", "RF_FAIL",
                              "RETEST", "QUALITY_HOLD"};
    printf("\nFinal Bin: %s\n\n", bin_str[final_bin]);

    /* In production: marginal → quality hold for investigation */
    if (final_bin == ATE_BIN_QUALITY_HOLD) {
        printf("ACTION: Device placed in quality hold bin.\n");
        printf("        Engineering to review VOH marginality.\n");
        printf("        Guard band: %.3fV (k=3, σ=0.02V)\n\n",
               voh_limits.guard_band_low);
    }

    /* Yield and DPM computation for a lot of 10000 devices */
    uint32_t bin_counts[] = {9870, 0, 0, 30, 20, 15, 5, 10, 20, 0, 30, 0};
    double yield = ate_compute_yield(bin_counts, 12);
    double dpm = ate_compute_ppm(10000 - 9870, 10000);

    printf("Lot Statistics:\n");
    printf("  Total tested: 10000\n");
    printf("  Good devices: 9870\n");
    printf("  Yield: %.2f%%\n", yield * 100.0);
    printf("  DPM:   %.0f\n", dpm);

    /* Estimate test time */
    double step_times[] = {0.001, 0.001, 0.002, 0.002, 0.001, 0.001, 0.003, 0.003};
    double t_total = ate_estimate_test_time(step_times, 8, 0.5);
    printf("  Test time per DUT: %.3f s\n", t_total);

    /* Multi-site throughput */
    double tp = ate_multisite_throughput(sys.num_sites, 0.15);
    printf("  Multi-site throughput: %.1f devices/handler-cycle\n", tp);
    printf("  Effective UPH: ~%.0f devices/hour\n",
           3600.0 / t_total * tp);

    printf("\n============================================\n");
    printf("  Test Complete\n");
    printf("============================================\n");

    return 0;
}
