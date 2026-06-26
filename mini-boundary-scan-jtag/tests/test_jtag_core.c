/**
 * test_jtag_core.c -- Tests for JTAG TAP State Machine & Core Operations
 *
 * Tests: TAP transitions, device init, reset, IDCODE encode/decode,
 * state navigation, timing calculations.
 */

#include "jtag_core.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  TEST %s ... ", name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define FAIL(msg) do { printf("FAIL: %s\n", msg); } while(0)

/* ------------------------------------------------------------------ */

static void test_tap_next_state_all(void)
{
    TEST("TAP next state - all 32 transitions");
    /* Test key transitions from IEEE 1149.1 Figure 6-1 */
    assert(jtag_tap_next_state(TAP_TEST_LOGIC_RESET, 0) == TAP_RUN_TEST_IDLE);
    assert(jtag_tap_next_state(TAP_TEST_LOGIC_RESET, 1) == TAP_TEST_LOGIC_RESET);
    assert(jtag_tap_next_state(TAP_RUN_TEST_IDLE, 0) == TAP_RUN_TEST_IDLE);
    assert(jtag_tap_next_state(TAP_RUN_TEST_IDLE, 1) == TAP_SELECT_DR_SCAN);
    assert(jtag_tap_next_state(TAP_SELECT_DR_SCAN, 0) == TAP_CAPTURE_DR);
    assert(jtag_tap_next_state(TAP_SELECT_DR_SCAN, 1) == TAP_SELECT_IR_SCAN);
    assert(jtag_tap_next_state(TAP_CAPTURE_DR, 0) == TAP_SHIFT_DR);
    assert(jtag_tap_next_state(TAP_CAPTURE_DR, 1) == TAP_EXIT1_DR);
    assert(jtag_tap_next_state(TAP_SHIFT_DR, 0) == TAP_SHIFT_DR);
    assert(jtag_tap_next_state(TAP_SHIFT_DR, 1) == TAP_EXIT1_DR);
    assert(jtag_tap_next_state(TAP_EXIT1_DR, 0) == TAP_PAUSE_DR);
    assert(jtag_tap_next_state(TAP_EXIT1_DR, 1) == TAP_UPDATE_DR);
    assert(jtag_tap_next_state(TAP_PAUSE_DR, 0) == TAP_PAUSE_DR);
    assert(jtag_tap_next_state(TAP_PAUSE_DR, 1) == TAP_EXIT2_DR);
    assert(jtag_tap_next_state(TAP_EXIT2_DR, 0) == TAP_SHIFT_DR);
    assert(jtag_tap_next_state(TAP_EXIT2_DR, 1) == TAP_UPDATE_DR);
    assert(jtag_tap_next_state(TAP_UPDATE_DR, 0) == TAP_RUN_TEST_IDLE);
    assert(jtag_tap_next_state(TAP_UPDATE_DR, 1) == TAP_SELECT_DR_SCAN);
    assert(jtag_tap_next_state(TAP_SELECT_IR_SCAN, 0) == TAP_CAPTURE_IR);
    assert(jtag_tap_next_state(TAP_SELECT_IR_SCAN, 1) == TAP_TEST_LOGIC_RESET);
    assert(jtag_tap_next_state(TAP_CAPTURE_IR, 0) == TAP_SHIFT_IR);
    assert(jtag_tap_next_state(TAP_CAPTURE_IR, 1) == TAP_EXIT1_IR);
    assert(jtag_tap_next_state(TAP_SHIFT_IR, 0) == TAP_SHIFT_IR);
    assert(jtag_tap_next_state(TAP_SHIFT_IR, 1) == TAP_EXIT1_IR);
    assert(jtag_tap_next_state(TAP_EXIT1_IR, 0) == TAP_PAUSE_IR);
    assert(jtag_tap_next_state(TAP_EXIT1_IR, 1) == TAP_UPDATE_IR);
    assert(jtag_tap_next_state(TAP_PAUSE_IR, 0) == TAP_PAUSE_IR);
    assert(jtag_tap_next_state(TAP_PAUSE_IR, 1) == TAP_EXIT2_IR);
    assert(jtag_tap_next_state(TAP_EXIT2_IR, 0) == TAP_SHIFT_IR);
    assert(jtag_tap_next_state(TAP_EXIT2_IR, 1) == TAP_UPDATE_IR);
    assert(jtag_tap_next_state(TAP_UPDATE_IR, 0) == TAP_RUN_TEST_IDLE);
    assert(jtag_tap_next_state(TAP_UPDATE_IR, 1) == TAP_SELECT_DR_SCAN);
    PASS();
}

static void test_tap_state_classification(void)
{
    TEST("TAP state classification (DR/IR/stable)");

    /* DR path states */
    assert(jtag_tap_is_dr_state(TAP_SELECT_DR_SCAN));
    assert(jtag_tap_is_dr_state(TAP_CAPTURE_DR));
    assert(jtag_tap_is_dr_state(TAP_SHIFT_DR));
    assert(jtag_tap_is_dr_state(TAP_EXIT1_DR));
    assert(jtag_tap_is_dr_state(TAP_PAUSE_DR));
    assert(jtag_tap_is_dr_state(TAP_EXIT2_DR));
    assert(jtag_tap_is_dr_state(TAP_UPDATE_DR));

    /* Not DR path */
    assert(!jtag_tap_is_dr_state(TAP_TEST_LOGIC_RESET));
    assert(!jtag_tap_is_dr_state(TAP_RUN_TEST_IDLE));
    assert(!jtag_tap_is_dr_state(TAP_SELECT_IR_SCAN));

    /* IR path states */
    assert(jtag_tap_is_ir_state(TAP_SELECT_IR_SCAN));
    assert(jtag_tap_is_ir_state(TAP_CAPTURE_IR));
    assert(jtag_tap_is_ir_state(TAP_SHIFT_IR));
    assert(jtag_tap_is_ir_state(TAP_UPDATE_IR));

    /* Not IR path */
    assert(!jtag_tap_is_ir_state(TAP_TEST_LOGIC_RESET));
    assert(!jtag_tap_is_ir_state(TAP_RUN_TEST_IDLE));
    assert(!jtag_tap_is_ir_state(TAP_SHIFT_DR));

    /* Stable states */
    assert(jtag_tap_is_stable(TAP_TEST_LOGIC_RESET));
    assert(jtag_tap_is_stable(TAP_RUN_TEST_IDLE));
    assert(jtag_tap_is_stable(TAP_PAUSE_DR));
    assert(jtag_tap_is_stable(TAP_PAUSE_IR));

    /* Non-stable states */
    assert(!jtag_tap_is_stable(TAP_SELECT_DR_SCAN));
    assert(!jtag_tap_is_stable(TAP_SHIFT_DR));
    assert(!jtag_tap_is_stable(TAP_UPDATE_DR));
    PASS();
}

static void test_tap_tms_sequence(void)
{
    TEST("TMS sequence generation");
    int tms_seq[16];

    /* TLR to RTI */
    int len = jtag_tap_tms_sequence(TAP_TEST_LOGIC_RESET,
                                     TAP_RUN_TEST_IDLE, tms_seq, 16);
    assert(len == 1);
    assert(tms_seq[0] == 0);

    /* TLR to Shift-DR */
    len = jtag_tap_tms_sequence(TAP_TEST_LOGIC_RESET,
                                 TAP_SHIFT_DR, tms_seq, 16);
    assert(len == 4); /* TLR -> RTI -> Sel-DR -> Cap-DR -> Shift-DR */

    /* Same state -> 0 cycles */
    len = jtag_tap_tms_sequence(TAP_SHIFT_DR, TAP_SHIFT_DR, tms_seq, 16);
    assert(len == 0);
    PASS();
}

static void test_device_init_reset(void)
{
    TEST("JTAG device init and reset");
    JtagDevice dev;

    /* Texas Instruments MSP430F5529 IDCODE example:
     * Version=3, Part=0xF449, Mfr=0x017 (TI JEDEC) */
    uint32_t raw_idcode = (3u << 28) | (0xF449u << 12) | (0x017u << 1) | 1u;

    jtag_device_init(&dev, raw_idcode, 4, 32, 2);
    assert(dev.idcode.version  == 3);
    assert(dev.idcode.part_num == 0xF449);
    assert(dev.idcode.mfr_id   == 0x017);
    assert(dev.idcode.lsb      == 1);
    assert(dev.ir_length       == 4);
    assert(dev.bsr_length      == 32);
    assert(dev.num_user_regs   == 2);
    assert(dev.current_state   == TAP_TEST_LOGIC_RESET);
    assert(dev.in_reset        == true);
    assert(dev.bsr_cells != NULL);

    jtag_device_reset(&dev);
    assert(dev.current_state == TAP_TEST_LOGIC_RESET);

    jtag_device_destroy(&dev);
    assert(dev.bsr_cells     == NULL);
    assert(dev.user_regs      == NULL);
    assert(dev.user_reg_lens  == NULL);
    PASS();
}

static void test_device_clock(void)
{
    TEST("JTAG device TCK clocking");
    JtagDevice dev;

    /* Init a simple device */
    jtag_device_init(&dev, 0x00000001, 4, 8, 0);
    jtag_device_reset(&dev);
    assert(dev.current_state == TAP_TEST_LOGIC_RESET);

    uint64_t tck_before = dev.tck_counter; /* Reset adds 5 cycles */

    /* TMS=0: TLR -> RTI */
    int tdo = jtag_device_clock(&dev, 0, 0);
    assert(dev.current_state == TAP_RUN_TEST_IDLE);
    assert(dev.tck_counter == tck_before + 1);
    (void)tdo;

    /* TMS=1: RTI -> Select-DR */
    jtag_device_clock(&dev, 1, 0);
    assert(dev.current_state == TAP_SELECT_DR_SCAN);

    /* TMS=0: Select-DR -> Capture-DR */
    jtag_device_clock(&dev, 0, 0);
    assert(dev.current_state == TAP_CAPTURE_DR);

    /* TMS=0: Capture-DR -> Shift-DR */
    jtag_device_clock(&dev, 0, 0);
    assert(dev.current_state == TAP_SHIFT_DR);

    /* TMS=0: Stay in Shift-DR (self-loop) */
    jtag_device_clock(&dev, 0, 0);
    assert(dev.current_state == TAP_SHIFT_DR);

    jtag_device_destroy(&dev);
    PASS();
}

static void test_device_goto_state(void)
{
    TEST("JTAG device state navigation");
    JtagDevice dev;
    jtag_device_init(&dev, 0x00000001, 4, 8, 0);

    /* From TLR, go to Shift-IR */
    int cycles = jtag_device_goto_state(&dev, TAP_SHIFT_IR);
    assert(cycles > 0);
    assert(dev.current_state == TAP_SHIFT_IR);

    /* From Shift-IR, go to Pause-IR */
    cycles = jtag_device_goto_state(&dev, TAP_PAUSE_IR);
    assert(cycles > 0);
    assert(dev.current_state == TAP_PAUSE_IR);

    /* From Pause-IR, go back to TLR */
    cycles = jtag_device_goto_state(&dev, TAP_TEST_LOGIC_RESET);
    assert(cycles > 0);
    assert(dev.current_state == TAP_TEST_LOGIC_RESET);

    jtag_device_destroy(&dev);
    PASS();
}

static void test_idcode_encode_decode(void)
{
    TEST("IDCODE encode/decode round-trip");
    JtagIdcode orig = { .version = 3, .part_num = 0x1234,
                        .mfr_id = 0x045, .lsb = 1 };
    uint32_t raw = jtag_idcode_encode(&orig);

    /* Verify bit layout */
    assert((raw & 0x1) == 1);          /* LSB */
    assert(((raw >> 1) & 0x7FF) == 0x045);  /* Mfr ID */
    assert(((raw >> 12) & 0xFFFF) == 0x1234); /* Part num */
    assert(((raw >> 28) & 0xF) == 3);         /* Version */

    /* Round-trip */
    JtagIdcode decoded;
    jtag_idcode_decode(raw, &decoded);
    assert(decoded.version  == orig.version);
    assert(decoded.part_num == orig.part_num);
    assert(decoded.mfr_id   == orig.mfr_id);
    assert(decoded.lsb      == orig.lsb);
    PASS();
}

static void test_idcode_decode_boundary(void)
{
    TEST("IDCODE decode edge cases");

    /* All-1s IDCODE */
    JtagIdcode id;
    jtag_idcode_decode(0xFFFFFFFF, &id);
    assert(id.version  == 0xF);
    assert(id.part_num == 0xFFFF);
    assert(id.mfr_id   == 0x7FF);
    assert(id.lsb      == 1);

    /* All-0s IDCODE (invalid LSB) */
    jtag_idcode_decode(0x00000000, &id);
    assert(id.lsb      == 0);
    assert(id.version  == 0);
    assert(id.part_num == 0);
    assert(id.mfr_id   == 0);
    PASS();
}

static void test_timing_calculation(void)
{
    TEST("JTAG timing analysis");
    double t_min;

    /* Typical JTAG timing: 20ns prop, 10ns setup, 5ns hold */
    int rc = jtag_compute_min_tck_period(20.0, 10.0, 10.0, 5.0, &t_min);
    assert(rc == 0);
    /* Expected: max(20+10, 10) + 5 = 35ns => 35000ps + 5% */
    assert(t_min > 36000.0 && t_min < 38000.0);

    /* Compute max frequency */
    double f_max = jtag_compute_max_tck_freq(t_min);
    assert(f_max > 0.0);
    /* Should be roughly 1 / (35ns * 1.05) ? 27 MHz */

    /* Chain latency: 3 devices, 20ns TCK, avg 32 DR bits */
    double lat = jtag_compute_chain_latency(3, 20.0, 32);
    assert(lat > 0.0);
    PASS();
}

static void test_device_null_safety(void)
{
    TEST("NULL pointer safety checks");

    /* jtag_device_init with NULL */
    jtag_device_init(NULL, 0, 0, 0, 0);

    /* jtag_device_reset with NULL */
    jtag_device_reset(NULL);

    /* jtag_device_destroy with NULL */
    jtag_device_destroy(NULL);

    /* jtag_device_clock with NULL */
    assert(jtag_device_clock(NULL, 0, 0) == 0);

    /* jtag_device_goto_state with NULL */
    assert(jtag_device_goto_state(NULL, TAP_SHIFT_DR) == -1);

    /* jtag_tap_next_state with out-of-range */
    assert(jtag_tap_next_state(TAP_NUM_STATES, 0) == TAP_TEST_LOGIC_RESET);

    /* jtag_idcode_decode with NULL */
    jtag_idcode_decode(0, NULL);

    /* jtag_idcode_encode with NULL */
    assert(jtag_idcode_encode(NULL) == 0);
    PASS();
}

static void test_tap_state_names(void)
{
    TEST("TAP state name strings exist");
    for (int i = 0; i < TAP_NUM_STATES; i++) {
        assert(jtag_tap_state_names[i] != NULL);
        assert(jtag_tap_state_names[i][0] != '\0');
    }
    PASS();
}

int main(void)
{
    printf("=== test_jtag_core ===\n");

    test_tap_next_state_all();
    test_tap_state_classification();
    test_tap_tms_sequence();
    test_device_init_reset();
    test_device_clock();
    test_device_goto_state();
    test_idcode_encode_decode();
    test_idcode_decode_boundary();
    test_timing_calculation();
    test_device_null_safety();
    test_tap_state_names();

    printf("\n=== Results: %d/%d tests passed ===\n",
           tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
