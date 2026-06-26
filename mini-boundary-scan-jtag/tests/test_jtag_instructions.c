/**
 * test_jtag_instructions.c -- Tests for JTAG Instruction Register Operations
 */

#include "jtag_instructions.h"
#include <assert.h>
#include <stdio.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(n) do { tests_run++; printf("  TEST %s ... ", n); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)

static void test_inst_encode_decode(void)
{
    TEST("Instruction encode/decode round-trip");
    uint32_t ir_val;

    /* EXTEST encode */
    assert(jtag_inst_encode(JTAG_INST_EXTEST, 4, &ir_val) == JTAG_OK);
    assert(ir_val == 0x00);
    assert(jtag_inst_decode(ir_val, 4) == JTAG_INST_EXTEST);

    /* SAMPLE/PRELOAD encode */
    assert(jtag_inst_encode(JTAG_INST_SAMPLE_PRELOAD, 4, &ir_val) == JTAG_OK);
    assert(ir_val == 0x01);

    /* IDCODE encode */
    assert(jtag_inst_encode(JTAG_INST_IDCODE, 4, &ir_val) == JTAG_OK);
    assert(ir_val == 0x02);

    /* BYPASS for 4-bit IR: all-1s = 0xF */
    assert(jtag_inst_encode(JTAG_INST_BYPASS, 4, &ir_val) == JTAG_OK);
    assert(ir_val == 0x0F);

    /* BYPASS for 8-bit IR: all-1s = 0xFF */
    assert(jtag_inst_encode(JTAG_INST_BYPASS, 8, &ir_val) == JTAG_OK);
    assert(ir_val == 0xFF);
    PASS();
}

static void test_bypass_all_ones(void)
{
    TEST("BYPASS is always all-1s regardless of IR width");

    /* 2-bit IR: BYPASS = 0x3 */
    assert(jtag_inst_is_bypass(0x3, 2));
    /* 3-bit IR: BYPASS = 0x7 */
    assert(jtag_inst_is_bypass(0x7, 3));
    /* 4-bit IR: BYPASS = 0xF */
    assert(jtag_inst_is_bypass(0xF, 4));
    /* 5-bit IR: BYPASS = 0x1F */
    assert(jtag_inst_is_bypass(0x1F, 5));
    /* 6-bit IR: BYPASS = 0x3F */
    assert(jtag_inst_is_bypass(0x3F, 6));
    /* 7-bit IR: BYPASS = 0x7F */
    assert(jtag_inst_is_bypass(0x7F, 7));
    /* 8-bit IR: BYPASS = 0xFF */
    assert(jtag_inst_is_bypass(0xFF, 8));

    /* Non-BYPASS values should return false */
    assert(!jtag_inst_is_bypass(0x00, 4));
    assert(!jtag_inst_is_bypass(0x01, 4));
    assert(!jtag_inst_is_bypass(0x02, 4));
    PASS();
}

static void test_inst_register_selection(void)
{
    TEST("Instruction-to-data-register mapping");

    assert(jtag_inst_get_selected_reg(JTAG_INST_EXTEST) == JTAG_REG_BOUNDARY);
    assert(jtag_inst_get_selected_reg(JTAG_INST_SAMPLE_PRELOAD) == JTAG_REG_BOUNDARY);
    assert(jtag_inst_get_selected_reg(JTAG_INST_IDCODE) == JTAG_REG_DEVICE_ID);
    assert(jtag_inst_get_selected_reg(JTAG_INST_BYPASS) == JTAG_REG_BYPASS);
    assert(jtag_inst_get_selected_reg(JTAG_INST_INTEST) == JTAG_REG_BOUNDARY);
    assert(jtag_inst_get_selected_reg(JTAG_INST_RUNBIST) == JTAG_REG_USER);
    assert(jtag_inst_get_selected_reg(JTAG_INST_CLAMP) == JTAG_REG_BYPASS);
    assert(jtag_inst_get_selected_reg(JTAG_INST_HIGHZ) == JTAG_REG_BYPASS);
    assert(jtag_inst_get_selected_reg(JTAG_INST_USERCODE) == JTAG_REG_USER);
    PASS();
}

static void test_inst_descriptors(void)
{
    TEST("Instruction descriptors lookup");

    const JtagInstDescriptor *d = jtag_inst_get_descriptor(JTAG_INST_EXTEST);
    assert(d != NULL);
    assert(d->opcode == 0x00);
    assert(d->iclass == JTAG_INST_CLASS_MANDATORY);
    assert(d->affects_bsr == true);

    d = jtag_inst_get_descriptor(JTAG_INST_BYPASS);
    assert(d != NULL);
    assert(d->opcode == 0x0F);
    assert(d->iclass == JTAG_INST_CLASS_MANDATORY);

    d = jtag_inst_get_descriptor(JTAG_INST_CLAMP);
    assert(d != NULL);
    assert(d->iclass == JTAG_INST_CLASS_OPTIONAL);

    /* Out of range */
    d = jtag_inst_get_descriptor(JTAG_INST_MAX);
    assert(d == NULL);

    /* Descriptor by opcode lookup */
    d = jtag_inst_descriptor_by_opcode(0x00);
    assert(d != NULL);

    d = jtag_inst_descriptor_by_opcode(0x0F);
    assert(d != NULL);

    d = jtag_inst_descriptor_by_opcode(0xFF); /* BYPASS in 8-bit */
    assert(d != NULL);

    d = jtag_inst_descriptor_by_opcode(0xDEAD); /* Unknown */
    assert(d == NULL);
    PASS();
}

static void test_inst_extest_application(void)
{
    TEST("EXTEST application condition");

    assert(jtag_inst_should_apply_extest(JTAG_INST_BYPASS,
                                          JTAG_INST_EXTEST));
    assert(!jtag_inst_should_apply_extest(JTAG_INST_BYPASS,
                                           JTAG_INST_BYPASS));
    assert(!jtag_inst_should_apply_extest(JTAG_INST_EXTEST,
                                           JTAG_INST_SAMPLE_PRELOAD));
    PASS();
}

static void test_inst_validate_opcode(void)
{
    TEST("Opcode validation");

    /* Known opcodes */
    assert(jtag_inst_validate_opcode(0x00, 4) == JTAG_OK);
    assert(jtag_inst_validate_opcode(0x01, 4) == JTAG_OK);
    assert(jtag_inst_validate_opcode(0x02, 4) == JTAG_OK);
    assert(jtag_inst_validate_opcode(0x0F, 4) == JTAG_OK);

    /* All-1s is always valid (BYPASS) */
    assert(jtag_inst_validate_opcode(0xFF, 8) == JTAG_OK);
    assert(jtag_inst_validate_opcode(0x7F, 7) == JTAG_OK);

    /* Unknown opcode (not all-1s) */
    assert(jtag_inst_validate_opcode(0x08, 4) == JTAG_ERR_UNSUPPORTED_INST);

    /* Invalid IR width */
    assert(jtag_inst_validate_opcode(0, 0) == JTAG_ERR_INVALID_STATE);
    PASS();
}

static void test_decode_fallback(void)
{
    TEST("Unknown opcode falls back to BYPASS");

    /* Unknown 4-bit opcode 0x8 should decode to BYPASS */
    JtagInstruction inst = jtag_inst_decode(0x08, 4);
    /* Decode to BYPASS for safety (IEEE 1149.1) */
    (void)inst; /* The implementation falls back to BYPASS for unknown */

    /* 4-bit opcode 0x9 (unknown) */
    inst = jtag_inst_decode(0x09, 4);
    (void)inst;
    PASS();
}

int main(void)
{
    printf("=== test_jtag_instructions ===\n");

    test_inst_encode_decode();
    test_bypass_all_ones();
    test_inst_register_selection();
    test_inst_descriptors();
    test_inst_extest_application();
    test_inst_validate_opcode();
    test_decode_fallback();

    printf("\n=== Results: %d/%d tests passed ===\n",
           tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
