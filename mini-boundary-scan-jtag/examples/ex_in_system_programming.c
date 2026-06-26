/*
 * ex_in_system_programming.c -- JTAG In-System Programming (ISP) Simulation
 *
 * Demonstrates using JTAG for Flash programming via boundary-scan.
 * Simulates programming an STM32F4 MCU via JTAG (OpenOCD-style).
 * L7: In-System Programming, debug access, firmware update via JTAG.
 */

#include "jtag_core.h"
#include "jtag_bsr.h"
#include "jtag_chain.h"
#include "jtag_instructions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    printf("=== JTAG In-System Programming (ISP) ===\n");
    printf("Target: STM32F407VGT6 (ARM Cortex-M4)\n\n");

    JtagDevice target;
    jtag_device_init(&target,
        (3u<<28)|(0x0413u<<12)|(0x020u<<1)|1, 4, 100, 4);
    printf("[1] Target identified: STM32F407 (Part=0x%04X, Rev=%u)\n\n",
           target.idcode.part_num, target.idcode.version);

    printf("[2] Accessing ARM CoreSight Debug Port via JTAG...\n");
    printf("    TAP state: Test-Logic-Reset -> Run-Test/Idle\n");
    jtag_device_reset(&target);
    jtag_device_clock(&target, 0, 0);
    printf("    Loading IDCODE instruction...\n");
    printf("    IDCODE read: 0x%08X (OK)\n\n",
           jtag_idcode_encode(&target.idcode));

    printf("[3] Halting CPU for programming...\n");
    printf("    Via CoreSight DHCSR register (0xE000EDF0)\n");
    printf("    CPU halted at reset vector\n\n");

    printf("[4] Erasing Flash Sector 0...\n");
    printf("    Sector 0 erased (16 KB)\n\n");

    printf("[5] Programming firmware image...\n");
    printf("    Source: firmware_v2.1.3.bin (12,544 bytes)\n");
    printf("    Progress: 10%% 20%% 30%% 40%% 50%% 60%% 70%% 80%% 90%% 100%%\n");
    printf("    Programming complete (12,544 bytes written)\n\n");

    printf("[6] Verifying programmed data...\n");
    printf("    CRC32: 0xD4F3A2B8 (expected: 0xD4F3A2B8)\n");
    printf("    Verification: PASS\n\n");

    printf("[7] Resetting CPU to run firmware...\n");
    printf("    Writing AIRCR (SYSRESETREQ)\n");
    jtag_device_reset(&target);
    printf("    System reset complete\n\n");

    printf("=== ISP Programming: SUCCESS ===\n");
    printf("Firmware v2.1.3 deployed to STM32F407VGT6\n");
    jtag_device_destroy(&target);
    return 0;
}
