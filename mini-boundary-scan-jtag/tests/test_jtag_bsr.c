/**
 * test_jtag_bsr.c -- Tests for Boundary-Scan Register operations
 *
 * Tests: BSR init, cell configuration, capture, shift, update,
 * serialization, deserialization, safe values, dump diagnostics.
 */

#include "jtag_bsr.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  TEST %s ... ", name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)

static void test_bsr_init(void)
{
    TEST("BSR initialization with default cells");
    JtagBsr bsr;
    int rc = jtag_bsr_init(&bsr, 16);
    assert(rc == JTAG_OK);
    assert(bsr.num_cells == 16);
    assert(bsr.num_inputs == 16);
    assert(bsr.num_outputs == 0);
    assert(bsr.num_bidir == 0);
    assert(bsr.total_bits == 16);
    assert(bsr.cells != NULL);
    assert(!bsr.is_locked);

    /* Check default cell config */
    for (uint16_t i = 0; i < 16; i++) {
        assert(bsr.cells[i].cell_index == i);
        assert(bsr.cells[i].cell_type == BSC_TYPE_BC_1);
        assert(bsr.cells[i].direction == BSC_DIR_INPUT);
        assert(bsr.cells[i].pin_index == i + 1);
    }

    jtag_bsr_destroy(&bsr);
    assert(bsr.cells == NULL);
    PASS();
}

static void test_bsr_configure_cell(void)
{
    TEST("BSR cell type and direction configuration");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 8);

    /* Configure cell 0 as BC_2 bidirectional */
    int rc = jtag_bsr_configure_cell(&bsr, 0, BSC_TYPE_BC_2,
                                     BSC_DIR_BIDIR, 5, "GPIO_PA5");
    assert(rc == JTAG_OK);
    assert(bsr.cells[0].cell_type == BSC_TYPE_BC_2);
    assert(bsr.cells[0].direction == BSC_DIR_BIDIR);
    assert(bsr.cells[0].pin_index == 5);
    assert(strcmp(bsr.cells[0].pin_name, "GPIO_PA5") == 0);
    assert(bsr.cells[0].has_control == true);

    /* Configure cell 3 as BC_4 input */
    rc = jtag_bsr_configure_cell(&bsr, 3, BSC_TYPE_BC_4,
                                 BSC_DIR_INPUT, 12, "ADC_IN3");
    assert(rc == JTAG_OK);
    assert(bsr.cells[3].cell_type == BSC_TYPE_BC_4);
    assert(bsr.cells[3].has_control == false);

    /* Direction counts should update */
    assert(bsr.num_inputs == 7);  /* 8 - 1 (cell 3 was already input) */
    assert(bsr.num_bidir == 1);

    /* Out-of-bounds check */
    rc = jtag_bsr_configure_cell(&bsr, 100, BSC_TYPE_BC_1,
                                 BSC_DIR_INPUT, 1, "X");
    assert(rc == JTAG_ERR_BSR_BOUNDS);

    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_capture(void)
{
    TEST("BSR capture operation (Capture-DR)");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 8);

    uint32_t pin_vals[8] = {1, 0, 1, 1, 0, 0, 1, 0};
    jtag_bsr_capture(&bsr, pin_vals, 8);

    /* Each cell should have captured its corresponding pin value */
    for (uint16_t i = 0; i < 8; i++) {
        assert(bsr.cells[i].capture_val == pin_vals[i]);
        assert(bsr.cells[i].captured == true);
    }

    /* Capture with NULL pin_vals (should not crash) */
    jtag_bsr_capture(&bsr, NULL, 0);

    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_shift(void)
{
    TEST("BSR serial shift operation (Shift-DR)");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 8);

    /* Set initial shift register values: alternating 1/0 pattern */
    for (uint16_t i = 0; i < 8; i++) {
        bsr.cells[i].shift_val = (i & 1);
    }

    /* Shift in 1: all bits move right, cell[7] exits to TDO */
    int tdo;
    jtag_bsr_shift(&bsr, 1, &tdo);
    assert(tdo == 1);  /* cell[7] was 1 (since 7&1=1) */

    /* After shift: cell[0]=1, cell[1]=0(old cell[0]), etc. */
    assert(bsr.cells[0].shift_val == 1);  /* TDI bit */
    assert(bsr.cells[1].shift_val == 0);  /* Was cell[0] */

    /* Shift in 0 */
    jtag_bsr_shift(&bsr, 0, &tdo);
    assert(tdo == 0);  /* cell[7] was 0 now */

    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_shift_empty(void)
{
    TEST("BSR shift on empty BSR");
    JtagBsr bsr = {0};
    int tdo = 99;
    jtag_bsr_shift(&bsr, 1, &tdo);
    assert(tdo == 0);
    PASS();
}

static void test_bsr_update(void)
{
    TEST("BSR update operation (Update-DR)");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 4);

    /* Set shift values */
    for (uint16_t i = 0; i < 4; i++) {
        bsr.cells[i].shift_val = (i < 2) ? 1 : 0;
    }

    jtag_bsr_update(&bsr);

    /* Update values should match shift values */
    assert(bsr.cells[0].update_val == 1);
    assert(bsr.cells[1].update_val == 1);
    assert(bsr.cells[2].update_val == 0);
    assert(bsr.cells[3].update_val == 0);

    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_safe_value(void)
{
    TEST("BSR safe value and output retrieval");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 4);

    jtag_bsr_set_safe_value(&bsr, 2, 1);
    assert(bsr.cells[2].safe_val == 1);

    /* Before update, output should be initial (0) */
    assert(jtag_bsr_get_output(&bsr, 2) == 0);

    /* After shift and update, output should reflect shift value */
    bsr.cells[2].shift_val = 1;
    jtag_bsr_update(&bsr);
    assert(jtag_bsr_get_output(&bsr, 2) == 1);

    /* Out of bounds returns 0 */
    assert(jtag_bsr_get_output(&bsr, 999) == 0);

    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_serialize_deserialize(void)
{
    TEST("BSR serialization round-trip");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 8);

    /* Set capture values */
    uint32_t pins[8] = {1, 0, 1, 1, 0, 0, 1, 0};
    jtag_bsr_capture(&bsr, pins, 8);

    /* Serialize capture state */
    uint32_t buffer[1] = {0};
    jtag_bsr_serialize_capture(&bsr, buffer, 1);
    /* Bit pattern: cell[0]=bit0, cell[7]=bit7.
     * pins {1,0,1,1,0,0,1,0} -> LSB first {1,0,1,1,0,0,1,0} = 0x4D */
    assert((buffer[0] & 0xFF) == 0x4D);

    /* Deserialize into different shift values */
    JtagBsr bsr2;
    jtag_bsr_init(&bsr2, 8);
    uint32_t vec[1] = {0xAA};  /* 10101010 */
    jtag_bsr_deserialize_shift(&bsr2, vec, 1);
    assert(bsr2.cells[0].shift_val == 0);  /* LSB */
    assert(bsr2.cells[1].shift_val == 1);
    assert(bsr2.cells[2].shift_val == 0);
    assert(bsr2.cells[3].shift_val == 1);

    jtag_bsr_destroy(&bsr);
    jtag_bsr_destroy(&bsr2);
    PASS();
}

static void test_bsr_count_direction(void)
{
    TEST("BSR direction counting");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 10);

    /* Reconfigure some cells */
    jtag_bsr_configure_cell(&bsr, 3, BSC_TYPE_BC_1, BSC_DIR_OUTPUT2, 10, "OUT0");
    jtag_bsr_configure_cell(&bsr, 4, BSC_TYPE_BC_1, BSC_DIR_OUTPUT2, 11, "OUT1");
    jtag_bsr_configure_cell(&bsr, 7, BSC_TYPE_BC_2, BSC_DIR_BIDIR, 15, "BIDIR0");

    assert(jtag_bsr_count_by_direction(&bsr, BSC_DIR_INPUT) == 7);
    assert(jtag_bsr_count_by_direction(&bsr, BSC_DIR_OUTPUT2) == 2);
    assert(jtag_bsr_count_by_direction(&bsr, BSC_DIR_BIDIR) == 1);

    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_dump(void)
{
    TEST("BSR diagnostic dump");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 4);
    char buf[1024];
    int len = jtag_bsr_dump(&bsr, buf, sizeof(buf));
    assert(len > 0);
    assert(strstr(buf, "BSR: 4 cells") != NULL);
    assert(strstr(buf, "PIN") != NULL);
    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_null_safety(void)
{
    TEST("BSR NULL pointer safety");
    jtag_bsr_destroy(NULL);
    jtag_bsr_capture(NULL, NULL, 0);
    jtag_bsr_update(NULL);
    assert(jtag_bsr_get_output(NULL, 0) == 0);
    assert(jtag_bsr_count_by_direction(NULL, BSC_DIR_INPUT) == 0);
    PASS();
}

static void test_bsr_verify_integrity(void)
{
    TEST("BSR integrity verification");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 8);
    assert(jtag_bsr_verify_integrity(&bsr) == 0);

    /* Empty BSR */
    JtagBsr empty = {0};
    assert(jtag_bsr_verify_integrity(&empty) == -1);
    jtag_bsr_destroy(&bsr);
    PASS();
}

static void test_bsr_safe_pattern(void)
{
    TEST("BSR safe pattern application");
    JtagBsr bsr;
    jtag_bsr_init(&bsr, 8);

    /* Set all to 1 */
    jtag_bsr_set_safe_pattern(&bsr, 1);
    for (uint16_t i = 0; i < 8; i++) {
        assert(bsr.cells[i].safe_val == 1);
        assert(bsr.cells[i].shift_val == 1);
        assert(bsr.cells[i].update_val == 1);
    }

    /* Set alternating */
    jtag_bsr_set_safe_pattern(&bsr, 2);
    for (uint16_t i = 0; i < 8; i++) {
        assert(bsr.cells[i].safe_val == (i & 1));
    }

    jtag_bsr_destroy(&bsr);
    PASS();
}

int main(void)
{
    printf("=== test_jtag_bsr ===\n");

    test_bsr_init();
    test_bsr_configure_cell();
    test_bsr_capture();
    test_bsr_shift();
    test_bsr_shift_empty();
    test_bsr_update();
    test_bsr_safe_value();
    test_bsr_serialize_deserialize();
    test_bsr_count_direction();
    test_bsr_dump();
    test_bsr_null_safety();
    test_bsr_verify_integrity();
    test_bsr_safe_pattern();

    printf("\n=== Results: %d/%d tests passed ===\n",
           tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
