/**
 * ex_chain_test.c -- Multi-Device JTAG Chain Discovery & Verification
 *
 * Demonstrates chain discovery, IDCODE reading from all devices, and
 * BYPASS optimization for efficient access to individual devices.
 *
 * Simulates: Qualcomm Snapdragon 888 multi-die chain (AP + Modem + PMIC)
 */

#include "jtag_core.h"
#include "jtag_chain.h"
#include "jtag_instructions.h"
#include "jtag_bsr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_device_info(const JtagDevice *dev, uint16_t pos)
{
    printf("  Device[%u]: Part=0x%04X  Mfr=0x%03X  Ver=%u  "
           "IR=%u bits  BSR=%u cells\n",
           pos,
           dev->idcode.part_num,
           dev->idcode.mfr_id,
           dev->idcode.version,
           dev->ir_length,
           dev->bsr_length);
}

int main(void)
{
    printf("=== Multi-Device JTAG Chain Discovery ===\n");
    printf("Simulation: Qualcomm Snapdragon 888 multi-die\n\n");

    /* --- Step 1: Create chain --- */
    printf("[1] Initializing JTAG chain: Snapdragon_888_Chain\n");
    JtagChain chain;
    jtag_chain_init(&chain, 4, "Snapdragon_888_Chain");

    /* --- Step 2: Add devices representing the SoC chain --- */
    /* Kryo 680 Prime Core (ARM Cortex-X1) */
    JtagDevice ap_core;
    jtag_device_init(&ap_core,
        (3u<<28)|(0x0680u<<12)|(0x070u<<1)|1, 4, 256, 4);

    /* Adreno 660 GPU */
    JtagDevice gpu;
    jtag_device_init(&gpu,
        (2u<<28)|(0x0660u<<12)|(0x070u<<1)|1, 5, 128, 2);

    /* X60 5G Modem */
    JtagDevice modem;
    jtag_device_init(&modem,
        (1u<<28)|(0x0600u<<12)|(0x070u<<1)|1, 4, 64, 2);

    /* PM8150 Power Management */
    JtagDevice pmic;
    jtag_device_init(&pmic,
        (2u<<28)|(0x8150u<<12)|(0x017u<<1)|1, 4, 32, 1);

    jtag_chain_add_device(&chain, &ap_core, 0);
    jtag_chain_add_device(&chain, &gpu, 1);
    jtag_chain_add_device(&chain, &modem, 2);
    jtag_chain_add_device(&chain, &pmic, 3);

    /* --- Step 3: Verify chain layout --- */
    printf("[2] Chain layout (TDI -> TDO):\n");
    for (uint16_t i = 0; i < chain.num_devices; i++) {
        print_device_info(&chain.devices[i], i);
    }

    jtag_chain_compute_bit_lengths(&chain);
    printf("\n    Total IR bits: %u\n", chain.total_ir_bits);
    printf("    Total DR bits: %u (all active)\n\n", chain.total_dr_bits);

    /* --- Step 4: Optimize chain order --- */
    printf("[3] Optimizing chain order (largest BSR first)...\n");
    jtag_chain_optimize_order(&chain);
    printf("    Optimized layout:\n");
    for (uint16_t i = 0; i < chain.num_devices; i++) {
        print_device_info(&chain.devices[i], i);
    }

    /* --- Step 5: Demonstrate BYPASS optimization --- */
    printf("\n[4] Accessing device[2] (X60 Modem) with BYPASS:\n");
    jtag_chain_bypass_all_except(&chain, 2);
    uint32_t bits = jtag_chain_bits_for_target(&chain, 2);
    printf("    Full chain: %u DR bits\n", chain.total_dr_bits);
    printf("    With BYPASS: %u DR bits (%.1f%% reduction)\n",
           bits,
           100.0 * (1.0 - (double)bits / chain.total_dr_bits));

    /* --- Step 6: Reset chain --- */
    printf("\n[5] Chain reset (5 TCK with TMS=1)...\n");
    jtag_chain_reset(&chain);
    printf("    All devices in Test-Logic-Reset\n");

    printf("\n=== Chain Test: Complete ===\n");

    /* Cleanup */
    jtag_device_destroy(&ap_core);
    jtag_device_destroy(&gpu);
    jtag_device_destroy(&modem);
    jtag_device_destroy(&pmic);
    jtag_chain_destroy(&chain);

    return 0;
}
