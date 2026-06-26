/**
 * jtag_instructions.c ? JTAG Instruction Register Operations
 *
 * Implements instruction encoding/decoding, standard instruction
 * descriptors, data register selection, and instruction validation
 * per IEEE 1149.1-2013 Section 8.
 *
 * Knowledge Coverage:
 *   L1: BYPASS, EXTEST, SAMPLE/PRELOAD, IDCODE, INTEST, RUNBIST, CLAMP, HIGHZ
 *   L2: IR encoding/decoding, DR selection, instruction lifecycle
 *   L4: IEEE 1149.1 ?8 (Instruction Register)
 */

#include "jtag_instructions.h"
#include <string.h>

/* ==========================================================================
 * L1: Standard Instruction Descriptors
 * ========================================================================== */

const JtagInstDescriptor jtag_inst_descriptors[] = {
    {
        .opcode       = 0x00,
        .opcode_len   = 0,  /* Determined by IR length at encode time */
        .selected_reg = JTAG_REG_BOUNDARY,
        .iclass       = JTAG_INST_CLASS_MANDATORY,
        .name         = "EXTEST",
        .description  = "External test: drive BSR values to output pins, "
                        "capture input pin values. Boundary-scan register "
                        "is connected between TDI and TDO.",
        .affects_bsr  = true,
        .affects_sys  = true
    },
    {
        .opcode       = 0x01,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_BOUNDARY,
        .iclass       = JTAG_INST_CLASS_MANDATORY,
        .name         = "SAMPLE/PRELOAD",
        .description  = "Sample: capture pin values into BSR without "
                        "interfering with normal operation. Preload: load "
                        "initial values into BSR update latches.",
        .affects_bsr  = true,
        .affects_sys  = false
    },
    {
        .opcode       = 0x0F, /* All-1s for 4-bit IR minimum */
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_BYPASS,
        .iclass       = JTAG_INST_CLASS_MANDATORY,
        .name         = "BYPASS",
        .description  = "Bypass: connect 1-bit bypass register between "
                        "TDI and TDO, bypassing the BSR for faster access "
                        "to downstream devices.",
        .affects_bsr  = false,
        .affects_sys  = false
    },
    {
        .opcode       = 0x02,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_DEVICE_ID,
        .iclass       = JTAG_INST_CLASS_OPTIONAL,
        .name         = "IDCODE",
        .description  = "Identification: connect 32-bit Device Identification "
                        "Register between TDI and TDO. Read manufacturer, "
                        "part number, and version.",
        .affects_bsr  = false,
        .affects_sys  = false
    },
    {
        .opcode       = 0x03,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_BOUNDARY,
        .iclass       = JTAG_INST_CLASS_OPTIONAL,
        .name         = "INTEST",
        .description  = "Internal test: apply test vectors to device core "
                        "logic via boundary-scan cells while isolating "
                        "external pins.",
        .affects_bsr  = true,
        .affects_sys  = true
    },
    {
        .opcode       = 0x04,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_USER,
        .iclass       = JTAG_INST_CLASS_OPTIONAL,
        .name         = "RUNBIST",
        .description  = "Run Built-In Self-Test: initiate internal BIST "
                        "operation. Results captured in user-defined register.",
        .affects_bsr  = false,
        .affects_sys  = true
    },
    {
        .opcode       = 0x05,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_BYPASS,
        .iclass       = JTAG_INST_CLASS_OPTIONAL,
        .name         = "CLAMP",
        .description  = "Clamp: drive BSR update values to output pins while "
                        "selecting BYPASS register. Allows static output "
                        "control with minimal scan overhead.",
        .affects_bsr  = true,
        .affects_sys  = true
    },
    {
        .opcode       = 0x06,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_BYPASS,
        .iclass       = JTAG_INST_CLASS_OPTIONAL,
        .name         = "HIGHZ",
        .description  = "High-Z: place all output pins in high-impedance "
                        "state while selecting BYPASS register. Used for "
                        "safe board-level interconnect testing.",
        .affects_bsr  = true,
        .affects_sys  = true
    },
    {
        .opcode       = 0x07,
        .opcode_len   = 0,
        .selected_reg = JTAG_REG_USER,
        .iclass       = JTAG_INST_CLASS_OPTIONAL,
        .name         = "USERCODE",
        .description  = "User Code: select user-programmable identification "
                        "register. Contains user-defined 32-bit code.",
        .affects_bsr  = false,
        .affects_sys  = false
    }
};

const size_t jtag_inst_descriptors_count =
    sizeof(jtag_inst_descriptors) / sizeof(jtag_inst_descriptors[0]);

/* ==========================================================================
 * L2: Instruction Encoding / Decoding
 * ========================================================================== */

int jtag_inst_encode(JtagInstruction inst, uint8_t ir_width, uint32_t *ir_value)
{
    if (!ir_value) return JTAG_ERR_NULL_DEVICE;
    if (ir_width == 0 || ir_width > 32) return JTAG_ERR_INVALID_STATE;

    uint32_t opcode;

    switch (inst) {
    case JTAG_INST_EXTEST:         opcode = 0x00; break;
    case JTAG_INST_SAMPLE_PRELOAD:  opcode = 0x01; break;
    case JTAG_INST_IDCODE:         opcode = 0x02; break;
    case JTAG_INST_INTEST:         opcode = 0x03; break;
    case JTAG_INST_RUNBIST:        opcode = 0x04; break;
    case JTAG_INST_CLAMP:          opcode = 0x05; break;
    case JTAG_INST_HIGHZ:          opcode = 0x06; break;
    case JTAG_INST_USERCODE:       opcode = 0x07; break;
    case JTAG_INST_BYPASS:
        /* BYPASS must be all-1s regardless of IR width */
        opcode = (ir_width < 32) ? ((1u << ir_width) - 1) : 0xFFFFFFFF;
        break;
    default:
        if (inst >= JTAG_INST_PRIVATE_BASE && inst <= JTAG_INST_MAX) {
            opcode = (uint32_t)inst;
        } else {
            return JTAG_ERR_UNSUPPORTED_INST;
        }
    }

    /* For non-BYPASS, ensure opcode fits in ir_width bits */
    if (inst != JTAG_INST_BYPASS) {
        uint32_t mask = (ir_width < 32) ? ((1u << ir_width) - 1) : 0xFFFFFFFF;
        if ((opcode & ~mask) != 0) {
            return JTAG_ERR_REG_OVERFLOW;
        }
    }

    *ir_value = opcode;
    return JTAG_OK;
}

JtagInstruction jtag_inst_decode(uint32_t ir_value, uint8_t ir_width)
{
    uint32_t mask = (ir_width < 32) ? ((1u << ir_width) - 1) : 0xFFFFFFFF;
    uint32_t opcode = ir_value & mask;

    /* Per IEEE 1149.1: all-1s opcode = BYPASS */
    if (opcode == mask) {
        return JTAG_INST_BYPASS;
    }

    switch (opcode) {
    case 0x00: return JTAG_INST_EXTEST;
    case 0x01: return JTAG_INST_SAMPLE_PRELOAD;
    case 0x02: return JTAG_INST_IDCODE;
    case 0x03: return JTAG_INST_INTEST;
    case 0x04: return JTAG_INST_RUNBIST;
    case 0x05: return JTAG_INST_CLAMP;
    case 0x06: return JTAG_INST_HIGHZ;
    case 0x07: return JTAG_INST_USERCODE;
    default:
        if (opcode >= (uint32_t)JTAG_INST_PRIVATE_BASE &&
            opcode <= (uint32_t)JTAG_INST_MAX) {
            return (JtagInstruction)opcode;
        }
        /* Unknown opcode: fallback to BYPASS (IEEE 1149.1 safety) */
        return JTAG_INST_BYPASS;
    }
}

JtagRegType jtag_inst_get_selected_reg(JtagInstruction inst)
{
    switch (inst) {
    case JTAG_INST_EXTEST:         return JTAG_REG_BOUNDARY;
    case JTAG_INST_SAMPLE_PRELOAD:  return JTAG_REG_BOUNDARY;
    case JTAG_INST_BYPASS:         return JTAG_REG_BYPASS;
    case JTAG_INST_IDCODE:         return JTAG_REG_DEVICE_ID;
    case JTAG_INST_INTEST:         return JTAG_REG_BOUNDARY;
    case JTAG_INST_RUNBIST:        return JTAG_REG_USER;
    case JTAG_INST_CLAMP:          return JTAG_REG_BYPASS;
    case JTAG_INST_HIGHZ:          return JTAG_REG_BYPASS;
    case JTAG_INST_USERCODE:       return JTAG_REG_USER;
    default:                       return JTAG_REG_BYPASS;
    }
}

/* ==========================================================================
 * L2: Instruction Descriptor Lookup
 * ========================================================================== */

const JtagInstDescriptor *jtag_inst_get_descriptor(JtagInstruction inst)
{
    for (size_t i = 0; i < jtag_inst_descriptors_count; i++) {
        if (jtag_inst_descriptors[i].opcode == (uint32_t)inst) {
            return &jtag_inst_descriptors[i];
        }
    }
    return NULL;
}

const JtagInstDescriptor *jtag_inst_descriptor_by_opcode(uint32_t opcode)
{
    /* For BYPASS, recognize by all-1s property */
    if (opcode == 0x0F || opcode == 0xFF || opcode == 0xFFFF) {
        for (size_t i = 0; i < jtag_inst_descriptors_count; i++) {
            if (jtag_inst_descriptors[i].opcode == 0x0F) {
                return &jtag_inst_descriptors[i];
            }
        }
    }

    for (size_t i = 0; i < jtag_inst_descriptors_count; i++) {
        if (jtag_inst_descriptors[i].opcode == opcode) {
            return &jtag_inst_descriptors[i];
        }
    }
    return NULL;
}

bool jtag_inst_is_bypass(uint32_t ir_value, uint8_t ir_width)
{
    uint32_t mask = (ir_width < 32) ? ((1u << ir_width) - 1) : 0xFFFFFFFF;
    return (ir_value & mask) == mask;
}

bool jtag_inst_should_apply_extest(JtagInstruction prev_inst,
                                   JtagInstruction cur_inst)
{
    /* EXTEST data is applied when Update-DR occurs after loading EXTEST.
     * It stays applied while EXTEST remains the active instruction. */
    (void)prev_inst;  /* Included for future enhancement */
    return (cur_inst == JTAG_INST_EXTEST);
}

int jtag_inst_validate_opcode(uint32_t opcode, uint8_t ir_width)
{
    if (ir_width == 0 || ir_width > 32) {
        return JTAG_ERR_INVALID_STATE;
    }

    uint32_t mask = (ir_width < 32) ? ((1u << ir_width) - 1) : 0xFFFFFFFF;

    /* All-1s is always valid (BYPASS) */
    if ((opcode & mask) == mask) {
        return JTAG_OK;
    }

    /* Check known opcodes */
    JtagInstruction inst = jtag_inst_decode(opcode, ir_width);
    if (inst == JTAG_INST_BYPASS && (opcode & mask) != mask) {
        /* Decoded to BYPASS but not all-1s: unknown opcode */
        return JTAG_ERR_UNSUPPORTED_INST;
    }

    return JTAG_OK;
}

/* ==========================================================================
 * L2: IR Scan Helper
 * ========================================================================== */

/**
 * Compute the IR capture value for a device.
 * Per IEEE 1149.1 ?8.1.1: the two LSBs of the captured IR
 * value must be "01" ? this allows the test system to verify
 * that the instruction register is present and functional.
 *
 * The upper bits are implementation-defined but typically fixed.
 *
 * @param ir_width  Instruction register bit width
 * @return          Capture-IR initial value
 */
uint32_t jtag_ir_capture_value(uint8_t ir_width)
{
    if (ir_width == 0) return 0;
    /* LSB = 1, next bit = 0 (IEEE 1149.1 mandated pattern) */
    /* Upper bits: optional implementation-defined */
    uint32_t val = 0x1;  /* LSB = 1 */
    if (ir_width >= 2) {
        /* Bit 1 = 0 (already 0 from initialization) */
        /* Bits 2+ = implementation-defined, default to 0 */
    }
    return val & ((1u << ir_width) - 1);
}

/**
 * Convert instruction enum to its standard mnemonic string.
 *
 * @param inst  Instruction enum value
 * @return      String mnemonic (e.g., "EXTEST", "BYPASS")
 */
const char *jtag_inst_mnemonic(JtagInstruction inst)
{
    switch (inst) {
    case JTAG_INST_EXTEST:          return "EXTEST";
    case JTAG_INST_SAMPLE_PRELOAD:   return "SAMPLE/PRELOAD";
    case JTAG_INST_BYPASS:          return "BYPASS";
    case JTAG_INST_IDCODE:          return "IDCODE";
    case JTAG_INST_INTEST:          return "INTEST";
    case JTAG_INST_RUNBIST:         return "RUNBIST";
    case JTAG_INST_CLAMP:           return "CLAMP";
    case JTAG_INST_HIGHZ:           return "HIGHZ";
    case JTAG_INST_USERCODE:        return "USERCODE";
    default:                        return "UNKNOWN";
    }
}

/**
 * Check if an instruction is mandatory per IEEE 114.1.
 */
bool jtag_inst_is_mandatory(JtagInstruction inst)
{
    return (inst == JTAG_INST_EXTEST ||
            inst == JTAG_INST_SAMPLE_PRELOAD ||
            inst == JTAG_INST_BYPASS);
}

/**
 * Get the data register bit length for a given instruction.
 */
uint16_t jtag_inst_dr_bit_length(JtagInstruction inst,
                                 uint16_t bsr_length,
                                 uint16_t ir_length)
{
    (void)ir_length;  /* Not needed for standard DR lengths */

    switch (inst) {
    case JTAG_INST_BYPASS:
    case JTAG_INST_CLAMP:
    case JTAG_INST_HIGHZ:
        return 1;  /* Bypass register = 1 bit */

    case JTAG_INST_IDCODE:
    case JTAG_INST_USERCODE:
        return 32; /* 32-bit identification registers */

    case JTAG_INST_EXTEST:
    case JTAG_INST_INTEST:
    case JTAG_INST_SAMPLE_PRELOAD:
        return bsr_length; /* Full BSR length */

    case JTAG_INST_RUNBIST:
        return 1; /* Minimal; results in user register */

    default:
        return 1; /* Unknown: fallback to 1-bit bypass */
    }
}
