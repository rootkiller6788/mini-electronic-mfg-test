/**
 * jtag_instructions.h ? JTAG Instruction Register & Opcode Definitions (IEEE 1149.1)
 *
 * Defines all public and private JTAG instructions, IR encoding/decoding,
 * and the data register selection logic per the IEEE 1149.1-2013 standard.
 *
 * Knowledge Coverage:
 *   L1: BYPASS, EXTEST, SAMPLE/PRELOAD, IDCODE, INTEST, RUNBIST, CLAMP, HIGHZ
 *   L2: IR encoding, instruction decode, DR selection multiplexer
 *   L4: IEEE 1149.1-2013 Section 8 (Instruction Register)
 *
 * Reference: IEEE Std 1149.1-2013 Section 8
 */

#ifndef JTAG_INSTRUCTIONS_H
#define JTAG_INSTRUCTIONS_H

#include <stdint.h>
#include <stdbool.h>
#include "jtag_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * L1: Standard JTAG Instructions (IEEE 1149.1-2013 Section 8)
 * ========================================================================== */

typedef enum {
    JTAG_INST_EXTEST          = 0x00,  /* Mandatory: external test */
    JTAG_INST_SAMPLE_PRELOAD  = 0x01,  /* Mandatory: sample or preload */
    JTAG_INST_BYPASS          = 0x0F,  /* Mandatory: bypass (all-1s) */
    JTAG_INST_IDCODE          = 0x02,  /* Optional: read device ID */
    JTAG_INST_INTEST          = 0x03,  /* Optional: internal test */
    JTAG_INST_RUNBIST         = 0x04,  /* Optional: run built-in self-test */
    JTAG_INST_CLAMP           = 0x05,  /* Optional: clamp outputs with BSR */
    JTAG_INST_HIGHZ           = 0x06,  /* Optional: high-impedance all outputs */
    JTAG_INST_USERCODE        = 0x07,  /* Optional: read user code */
    JTAG_INST_PRIVATE_BASE    = 0x10,  /* Private instruction space start */
    JTAG_INST_MAX             = 0x1F   /* Max 5-bit IR (32 instructions) */
} JtagInstruction;

/** Instruction type classification */
typedef enum {
    JTAG_INST_CLASS_MANDATORY = 0,  /* Required by IEEE 1149.1 */
    JTAG_INST_CLASS_OPTIONAL  = 1,  /* Recommended/common extensions */
    JTAG_INST_CLASS_PRIVATE   = 2,  /* Vendor-specific */
    JTAG_INST_CLASS_RESERVED  = 3   /* Reserved for future use */
} JtagInstClass;

/* ==========================================================================
 * L1: Instruction Descriptor (metadata for each opcode)
 * ========================================================================== */

typedef struct {
    uint32_t         opcode;       /* Instruction binary encoding */
    uint8_t          opcode_len;   /* Opcode bit width (typically IR length) */
    JtagRegType      selected_reg; /* Which DR this instruction selects */
    JtagInstClass    iclass;       /* Mandatory/Optional/Private/Reserved */
    const char       *name;        /* Human-readable name */
    const char       *description; /* Brief function description */
    bool             affects_bsr;  /* Whether BSR cells are driven/read */
    bool             affects_sys;  /* Whether system logic is affected */
} JtagInstDescriptor;

/* ==========================================================================
 * L1: Standard instruction descriptors (extern for shared access)
 * ========================================================================== */

/** Predefined descriptors for the mandatory and common optional instructions */
extern const JtagInstDescriptor jtag_inst_descriptors[];
extern const size_t             jtag_inst_descriptors_count;

/* ==========================================================================
 * L2: Instruction Register Operations
 * ========================================================================== */

/**
 * Encode a JTAG instruction opcode into its IR bit pattern.
 * The opcode is right-aligned in the IR_width-bit field.
 *
 * @param inst      Instruction enum value
 * @param ir_width  Instruction register bit width (typically 4-8)
 * @param ir_value  Output: IR shift value (LSB-first per JTAG convention)
 * @return          JTAG_OK on success, error code otherwise
 */
int jtag_inst_encode(JtagInstruction inst, uint8_t ir_width, uint32_t *ir_value);

/**
 * Decode an IR bit pattern back to instruction enum.
 *
 * @param ir_value  Raw IR value (right-aligned)
 * @param ir_width  IR width in bits
 * @return          JtagInstruction enum, or JTAG_INST_BYPASS on unknown
 */
JtagInstruction jtag_inst_decode(uint32_t ir_value, uint8_t ir_width);

/**
 * Map an instruction to the data register it selects.
 *
 * @param inst  Instruction enum
 * @return      Selected data register type
 */
JtagRegType jtag_inst_get_selected_reg(JtagInstruction inst);

/**
 * Look up the descriptor for a given instruction.
 *
 * @param inst  Instruction enum
 * @return      Pointer to descriptor, or NULL if out of range
 */
const JtagInstDescriptor *jtag_inst_get_descriptor(JtagInstruction inst);

/**
 * Get the descriptor for a given opcode (search by opcode value).
 *
 * @param opcode  Instruction opcode value
 * @return        Descriptor pointer, or NULL if not found
 */
const JtagInstDescriptor *jtag_inst_descriptor_by_opcode(uint32_t opcode);

/**
 * Check if a given opcode encodes the BYPASS instruction.
 * Per IEEE 1149.1, all-1s opcode must decode to BYPASS.
 *
 * @param ir_value  IR value
 * @param ir_width  IR width
 * @return          true if opcode is BYPASS (all-1s)
 */
bool jtag_inst_is_bypass(uint32_t ir_value, uint8_t ir_width);

/**
 * Check if EXTEST instruction data should be applied now.
 * EXTEST drives BSR cells to external pins during Update-DR.
 *
 * @param prev_inst  Previous instruction
 * @param cur_inst   Current instruction
 * @return           true if EXTEST data should be applied
 */
bool jtag_inst_should_apply_extest(JtagInstruction prev_inst,
                                   JtagInstruction cur_inst);

/**
 * Validate that an opcode is legal for the given IR width.
 * Checks: opcode fits in ir_width, and matches a known instruction.
 *
 * @param opcode    Instruction opcode
 * @param ir_width  IR bit width
 * @return          JTAG_OK if valid, error code otherwise
 */
int jtag_inst_validate_opcode(uint32_t opcode, uint8_t ir_width);

/* ==========================================================================
 * L2: Instruction Helper Functions
 * ========================================================================== */

/** Compute IR capture value per IEEE 1149.1 Section 8.1.1 (LSBs = 01) */
uint32_t jtag_ir_capture_value(uint8_t ir_width);

/** Get the mnemonic string for a JTAG instruction */
const char *jtag_inst_mnemonic(JtagInstruction inst);

/** Check if an instruction is mandatory (EXTEST, SAMPLE/PRELOAD, BYPASS) */
bool jtag_inst_is_mandatory(JtagInstruction inst);

/** Get the data register bit length for a given instruction */
uint16_t jtag_inst_dr_bit_length(JtagInstruction inst,
                                 uint16_t bsr_length,
                                 uint16_t ir_length);

#ifdef __cplusplus
}
#endif

#endif /* JTAG_INSTRUCTIONS_H */
