/**
 * jtag_bsr.h ? Boundary-Scan Register & Cell Definitions (IEEE 1149.1)
 *
 * Defines boundary-scan cell types, the boundary-scan register structure,
 * and operations for manipulating BSR cells per IEEE 1149.1-2013.
 *
 * Knowledge Coverage:
 *   L1: BC_1, BC_2, BC_4, BC_6 cell types, BSR topology
 *   L2: Capture/Shift/Update operations on BSR cells
 *   L3: Boolean matrix representation of interconnect topology
 *   L4: IEEE 1149.1 Section 10 (Boundary-Scan Register)
 *
 * Reference: IEEE Std 1149.1-2013 Section 10
 *            Parker, "The Boundary-Scan Handbook", 4th Ed. (2016)
 */

#ifndef JTAG_BSR_H
#define JTAG_BSR_H

#include <stdint.h>
#include <stdbool.h>
#include "jtag_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * L1: Boundary-Scan Cell Types (IEEE 1149.1-2013 Section 10.3)
 * ========================================================================== */

typedef enum {
    BSC_TYPE_BC_1  = 0,  /* Basic cell: input or output, 1 capture FF */
    BSC_TYPE_BC_2  = 1,  /* Bidirectional cell: input + output + control */
    BSC_TYPE_BC_4  = 2,  /* Input cell with obs-only register */
    BSC_TYPE_BC_6  = 3,  /* Bidirectional cell with input obs register */
    BSC_TYPE_BC_7  = 4,  /* Output cell with 2-state driver */
    BSC_TYPE_BC_8  = 5,  /* Bidirectional with 2-state driver */
    BSC_TYPE_BC_0  = 6,  /* Internal cell (no I/O pin, for internal scan) */
    BSC_TYPE_MAX   = 7
} JtagBscType;

/** Direction of the I/O pin associated with a BSC */
typedef enum {
    BSC_DIR_INPUT      = 0,  /* Observes an input pin */
    BSC_DIR_OUTPUT2    = 1,  /* Drives a 2-state output */
    BSC_DIR_OUTPUT3    = 2,  /* Drives a 3-state output */
    BSC_DIR_BIDIR      = 3,  /* Bidirectional (tri-state control) */
    BSC_DIR_INTERNAL   = 4   /* Internal node (no external pin) */
} JtagBscDirection;

/* ==========================================================================
 * L1: Boundary-Scan Cell Structure
 * ========================================================================== */

/**
 * Single boundary-scan cell (BSC).
 *
 * Per IEEE 1149.1 Section 10, each BSC contains:
 *   - A capture flip-flop (latches pin state in Capture-DR)
 *   - An update flip-flop (latches shifted data in Update-DR)
 *   - A multiplexer selecting between pin data and previous cell's shift out
 *
 * BC_1: One capture FF, one update FF (simplest)
 * BC_2: Adds control cell for bidirectional pins
 * BC_4: Adds observation-only register for input
 * BC_6: Full bidirectional with observation
 * BC_7: Output cell, 2-state driver only
 * BC_8: Bidirectional with 2-state driver
 */
typedef struct {
    uint16_t         cell_index;    /* Position in BSR chain (0 = closest to TDO) */
    JtagBscType      cell_type;     /* BC_1, BC_2, BC_4, BC_6, BC_7, BC_8, BC_0 */
    JtagBscDirection  direction;     /* Input, Output2, Output3, Bidir, Internal */
    uint16_t         pin_index;     /* Associated physical pin number (1-based) */
    char             pin_name[16];  /* Pin name (e.g., "GPIO_PA3") */

    /* Cell register bits */
    uint32_t         capture_val;   /* Value loaded in Capture-DR */
    uint32_t         shift_val;     /* Value during Shift-DR */
    uint32_t         update_val;    /* Value latched in Update-DR */
    uint32_t         safe_val;      /* Safe value (driven during EXTEST) */

    /* Multi-bit cell support (for BC_2/BC_6 with separate control) */
    bool             has_control;   /* Cell has a separate control sub-cell */
    uint32_t         ctrl_capture;  /* Control cell capture value */
    uint32_t         ctrl_update;   /* Control cell update value */

    /* Cell state flags */
    bool             is_oe_active;  /* Output enable is active */
    bool             captured;      /* Capture has occurred this cycle */
} JtagBsc;

/* ==========================================================================
 * L1: Boundary-Scan Register
 * ========================================================================== */

/**
 * The complete boundary-scan register (BSR).
 * An ordered list of boundary-scan cells forming a shift register.
 *
 * BSR bit order (IEEE 1149.1 convention):
 *   Cell closest to TDO is shifted out first (LSB of scan).
 *   Cell closest to TDI is shifted out last (MSB of scan).
 */
typedef struct {
    JtagBsc    *cells;          /* Array of boundary-scan cells */
    uint16_t    num_cells;      /* Number of cells in the BSR */
    uint16_t    num_inputs;     /* Count of input-only cells */
    uint16_t    num_outputs;    /* Count of output cells */
    uint16_t    num_bidir;      /* Count of bidirectional cells */

    /* Total bit count considering multi-bit cells */
    uint16_t    total_bits;

    /* Scan path identification */
    uint32_t    bsr_id;         /* BSR instance identifier */
    bool        is_locked;      /* Lock flag for security */
} JtagBsr;

/* ==========================================================================
 * L2: BSR Operations
 * ========================================================================== */

/**
 * Initialize a boundary-scan register with a given number of cells.
 * All cells default to BC_1 input type.
 *
 * @param bsr        BSR structure to initialize
 * @param num_cells  Number of boundary-scan cells
 * @return           JTAG_OK on success
 */
int jtag_bsr_init(JtagBsr *bsr, uint16_t num_cells);

/**
 * Configure a single boundary-scan cell's type and pin association.
 *
 * @param bsr       BSR containing the cell
 * @param index     Cell index (0-based)
 * @param type      BSC type (BC_1 .. BC_8)
 * @param dir       Pin direction
 * @param pin       Physical pin number
 * @param name      Pin name string
 * @return          JTAG_OK on success
 */
int jtag_bsr_configure_cell(JtagBsr *bsr, uint16_t index,
                            JtagBscType type, JtagBscDirection dir,
                            uint16_t pin, const char *name);

/**
 * Destroy a BSR, freeing all allocated cells.
 *
 * @param bsr  BSR to destroy
 */
void jtag_bsr_destroy(JtagBsr *bsr);

/**
 * Execute Capture-DR on all BSR cells.
 * Loads pin states into capture flip-flops.
 *
 * Applied during TAP_CAPTURE_DR state.
 *
 * @param bsr       BSR to operate on
 * @param pin_vals  Array of pin values (indexed by pin_index-1)
 * @param num_pins  Number of pins in pin_vals array
 */
void jtag_bsr_capture(JtagBsr *bsr, const uint32_t *pin_vals, uint16_t num_pins);

/**
 * Serial-shift one bit through the BSR.
 * Shift-DR: data from TDI enters cell[0], each cell shifts to cell[i+1],
 *           cell[num_cells-1] shifts out to TDO.
 *
 * @param bsr   BSR to shift
 * @param tdi   Bit coming from TDI (0 or 1)
 * @param tdo   Output: bit shifted out to TDO
 */
void jtag_bsr_shift(JtagBsr *bsr, int tdi, int *tdo);

/**
 * Execute Update-DR on all BSR cells.
 * Transfers shift values to update flip-flops (parallel latch).
 *
 * Applied during TAP_UPDATE_DR state.
 */
void jtag_bsr_update(JtagBsr *bsr);

/**
 * Set the safe value for a BSC (driven during EXTEST).
 *
 * @param bsr    BSR containing the cell
 * @param index  Cell index
 * @param value  Safe value (0 or 1 per data bit)
 */
void jtag_bsr_set_safe_value(JtagBsr *bsr, uint16_t index, uint32_t value);

/**
 * Get the current output value from a BSC update register.
 *
 * @param bsr    BSR to read
 * @param index  Cell index
 * @return       Update register value
 */
uint32_t jtag_bsr_get_output(const JtagBsr *bsr, uint16_t index);

/**
 * Serialize the entire BSR capture state into a bit array.
 * Useful for inspecting the captured boundary-scan snapshot.
 *
 * @param bsr     BSR to serialize
 * @param buffer  Output buffer (must hold >= total_bits bits)
 * @param buf_len  Buffer length in uint32_t words (bits/32 rounded up)
 */
void jtag_bsr_serialize_capture(const JtagBsr *bsr,
                                uint32_t *buffer, size_t buf_len);

/**
 * Deserialize a bit array back into BSR shift values.
 *
 * @param bsr     BSR to load
 * @param buffer  Input bit array
 * @param buf_len  Buffer length in uint32_t words
 */
void jtag_bsr_deserialize_shift(JtagBsr *bsr,
                                const uint32_t *buffer, size_t buf_len);

/**
 * Count the number of cells of a given direction.
 *
 * @param bsr  BSR to analyze
 * @param dir  Direction to count
 * @return     Count of cells with the specified direction
 */
uint16_t jtag_bsr_count_by_direction(const JtagBsr *bsr, JtagBscDirection dir);

/**
 * Dump the BSR configuration for diagnostic purposes.
 *
 * @param bsr     BSR to dump
 * @param buffer  Output string buffer
 * @param buf_sz  Buffer size
 * @return        Number of characters written (excluding null)
 */
int jtag_bsr_dump(const JtagBsr *bsr, char *buffer, size_t buf_sz);

/* ==========================================================================
 * L5: BSR Analysis & Verification
 * ========================================================================== */

/** Compute total data bits in BSR accounting for multi-bit cells. */
uint16_t jtag_bsr_total_data_bits(const JtagBsr *bsr);

/** Verify BSR integrity: sequential indices, consistent direction counts. */
int jtag_bsr_verify_integrity(const JtagBsr *bsr);

/** Set all BSR cell update values to a specified safe pattern.
 *  pattern: 0 = all zeros, 1 = all ones, 2 = alternating. */
void jtag_bsr_set_safe_pattern(JtagBsr *bsr, int pattern);

/** Compute bit-reversal mapping for BSR cells. */
void jtag_bsr_compute_bit_mapping(const JtagBsr *bsr,
                                  uint16_t *mapping, size_t map_sz);

#ifdef __cplusplus
}
#endif

#endif /* JTAG_BSR_H */
