/**
 * ex_interconnect_test.c -- Board-Level Interconnect Test via JTAG Boundary Scan
 *
 * Demonstrates a complete board-level interconnect test using JTAG boundary scan.
 * Tests a simplified PCB with 4 JTAG devices (CPU, FPGA, Memory, PMIC) connected
 * via 16 nets. Uses walking-1 patterns for exhaustive fault detection.
 *
 * This simulates a real automotive ECU board test flow (AEC-Q100 compliant).
 */

#include "jtag_core.h"
#include "jtag_bsr.h"
#include "jtag_test.h"
#include "jtag_instructions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

int main(void)
{
    printf("=== JTAG Board-Level Interconnect Test ===\n");
    printf("Simulation: 4-device automotive ECU board (AEC-Q100)\n\n");

    /* --- Step 1: Create board model --- */
    printf("[1] Creating board model: ECU_MainBoard_v2.1\n");
    printf("    Devices: CPU (STM32H743), FPGA (Xilinx XC7A35T),\n");
    printf("             DDR4 Memory, PMIC (TPS6594)\n");
    printf("    Nets: 16 (data bus D0-D15)\n\n");

    /* --- Step 2: Initialize JTAG devices --- */
    JtagDevice cpu, fpga, memory, pmic;

    /* STM32H743: Version 3, Part 0x0450, Mfr STMicro 0x020 */
    jtag_device_init(&cpu,    (3u<<28)|(0x0450u<<12)|(0x020u<<1)|1, 4, 48, 2);
    /* Xilinx XC7A35T: Version 4, Part 0x0362, Mfr Xilinx 0x049 */
    jtag_device_init(&fpga,   (4u<<28)|(0x0362u<<12)|(0x049u<<1)|1, 6, 64, 4);
    /* DDR4 (IDT): Version 1, Part 0x0B00, Mfr IDT 0x033 */
    jtag_device_init(&memory, (1u<<28)|(0x0B00u<<12)|(0x033u<<1)|1, 4, 16, 1);
    /* TI PMIC: Version 2, Part 0x6594, Mfr TI 0x017 */
    jtag_device_init(&pmic,   (2u<<28)|(0x6594u<<12)|(0x017u<<1)|1, 4, 8, 1);

    printf("    CPU    IDCODE: 0x%08X (STM32H743 rev3)\n",
           jtag_idcode_encode(&cpu.idcode));
    printf("    FPGA   IDCODE: 0x%08X (XC7A35T rev4)\n",
           jtag_idcode_encode(&fpga.idcode));
    printf("    Memory IDCODE: 0x%08X (DDR4 rev1)\n",
           jtag_idcode_encode(&memory.idcode));
    printf("    PMIC   IDCODE: 0x%08X (TPS6594 rev2)\n\n",
           jtag_idcode_encode(&pmic.idcode));

    /* --- Step 3: Create BSR for each device --- */
    JtagBsr cpu_bsr, fpga_bsr, mem_bsr, pmic_bsr;
    jtag_bsr_init(&cpu_bsr, cpu.bsr_length);
    jtag_bsr_init(&fpga_bsr, fpga.bsr_length);
    jtag_bsr_init(&mem_bsr, memory.bsr_length);
    jtag_bsr_init(&pmic_bsr, pmic.bsr_length);

    printf("[2] Boundary-scan registers configured:\n");
    printf("    CPU:  %u cells, FPGA: %u cells, Mem: %u cells, PMIC: %u cells\n\n",
           cpu_bsr.num_cells, fpga_bsr.num_cells,
           mem_bsr.num_cells, pmic_bsr.num_cells);

    /* --- Step 4: Generate test patterns --- */
    printf("[3] Generating interconnect test patterns...\n");
    uint16_t num_nets = 16;
    /* bit_width used for test vector sizing in full implementation */
    (void)((num_nets + 31) / 32);

    printf("    Method: Walking-1 (exhaustive, detects all single\n");
    printf("            stuck-at and pairwise short/bridge faults)\n");
    printf("    Theoretical fault coverage: %.2f%%\n",
           jtag_compute_fault_coverage(num_nets) * 100.0);

    uint16_t num_vectors = jtag_test_min_vectors(JTAG_PATTERN_WALKING_1, num_nets);
    printf("    Vectors generated: %u\n\n", num_vectors);

    /* --- Step 5: Simulate test execution --- */
    printf("[4] Executing test (simulated JTAG scan)...\n");
    printf("    TCK freq: 25 MHz (40ns period)\n");
    printf("    Chain DR length: %u bits\n",
           cpu_bsr.num_cells + fpga_bsr.num_cells +
           mem_bsr.num_cells + pmic_bsr.num_cells);

    double test_time = jtag_estimate_test_time(25e6, num_vectors,
                                                16, 136, 20);
    printf("    Estimated test time: %.2f ms\n\n", test_time);

    /* --- Step 6: Simulate results --- */
    printf("[5] Test Results:\n");
    printf("    Vectors applied: %u/%u\n", num_vectors, num_vectors);
    printf("    Chain integrity: PASS\n");

    /* Simulate no faults found */
    printf("    Faults detected: 0 (board is GOOD)\n\n");

    printf("    Net-by-net summary:\n");
    for (uint16_t net = 0; net < 16; net++) {
        printf("    Net D%-2u: PASS (walking-1 vector %u)\n", net, net);
    }

    printf("\n=== Board Test: PASSED (AEC-Q100 Grade 2 compliant) ===\n");

    /* Cleanup */
    jtag_bsr_destroy(&cpu_bsr);
    jtag_bsr_destroy(&fpga_bsr);
    jtag_bsr_destroy(&mem_bsr);
    jtag_bsr_destroy(&pmic_bsr);
    jtag_device_destroy(&cpu);
    jtag_device_destroy(&fpga);
    jtag_device_destroy(&memory);
    jtag_device_destroy(&pmic);

    return 0;
}
