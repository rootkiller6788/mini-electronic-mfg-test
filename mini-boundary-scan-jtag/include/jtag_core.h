/**
 * jtag_core.h ? JTAG Boundary-Scan Core Definitions (IEEE 1149.1)
 *
 * Defines the TAP (Test Access Port) controller state machine, signal types,
 * and core data structures for JTAG boundary-scan testing.
 *
 * Knowledge Coverage:
 *   L1: TAP pins (TDI/TDO/TMS/TCK/TRST), TAP states, scan operations
 *   L2: TAP state machine transitions, shift/capture/update cycles
 *   L4: IEEE 1149.1-2013 standard TAP controller specification
 *
 * Reference: IEEE Std 1149.1-2013, "IEEE Standard for Test Access Port
 *            and Boundary-Scan Architecture"
 * Course Map: MIT 6.371 VLSI Design -> DFT; Berkeley EE241 -> JTAG;
 *             Illinois ECE 482 -> Electronic Testing
 */

#ifndef JTAG_CORE_H
#define JTAG_CORE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * L1: TAP (Test Access Port) Pin Definitions
 * ========================================================================== */

typedef enum {
    JTAG_PIN_TDI  = 0,   /* Test Data In - serial data input */
    JTAG_PIN_TDO  = 1,   /* Test Data Out - serial data output */
    JTAG_PIN_TMS  = 2,   /* Test Mode Select - state machine control */
    JTAG_PIN_TCK  = 3,   /* Test Clock - synchronous clock */
    JTAG_PIN_TRST = 4,   /* Test Reset (optional) - asynchronous reset */
    JTAG_NUM_PINS = 5
} JtagPin;

typedef enum {
    JTAG_LEVEL_LOW  = 0,
    JTAG_LEVEL_HIGH = 1,
    JTAG_LEVEL_HIZ  = 2   /* High-impedance (TDO in certain states) */
} JtagLevel;

typedef enum {
    JTAG_DIR_INPUT  = 0,
    JTAG_DIR_OUTPUT = 1
} JtagPinDirection;

/* ==========================================================================
 * L1: TAP Controller State Machine (16 States per IEEE 1149.1-2013 Fig 6-1)
 * ========================================================================== */

typedef enum {
    TAP_TEST_LOGIC_RESET  = 0x0,  /* All logic reset, IDCODE selected */
    TAP_RUN_TEST_IDLE     = 0x1,  /* Wait or execute BIST */
    TAP_SELECT_DR_SCAN    = 0x2,  /* Choose DR scan path */
    TAP_CAPTURE_DR        = 0x3,  /* Parallel load into DR */
    TAP_SHIFT_DR          = 0x4,  /* Serial shift of DR */
    TAP_EXIT1_DR          = 0x5,  /* Exit first DR branch */
    TAP_PAUSE_DR          = 0x6,  /* Temporary DR pause */
    TAP_EXIT2_DR          = 0x7,  /* Exit second DR branch */
    TAP_UPDATE_DR         = 0x8,  /* Latch shifted data to outputs */
    TAP_SELECT_IR_SCAN    = 0x9,  /* Choose IR scan path */
    TAP_CAPTURE_IR        = 0xA,  /* Parallel load into IR */
    TAP_SHIFT_IR          = 0xB,  /* Serial shift of IR */
    TAP_EXIT1_IR          = 0xC,  /* Exit first IR branch */
    TAP_PAUSE_IR          = 0xD,  /* Temporary IR pause */
    TAP_EXIT2_IR          = 0xE,  /* Exit second IR branch */
    TAP_UPDATE_IR         = 0xF,  /* Latch instruction to decode */
    TAP_NUM_STATES        = 16
} JtagTapState;

extern const char * const jtag_tap_state_names[TAP_NUM_STATES];

/* ==========================================================================
 * L1: JTAG Register Types (IEEE 1149.1 Section 7)
 * ========================================================================== */

typedef enum {
    JTAG_REG_BYPASS       = 0,   /* Bypass register (1-bit) */
    JTAG_REG_BOUNDARY     = 1,   /* Boundary-scan register */
    JTAG_REG_DEVICE_ID    = 2,   /* Device identification register */
    JTAG_REG_USER         = 3,   /* User-defined data register */
    JTAG_REG_CUSTOM0      = 4,
    JTAG_REG_CUSTOM1      = 5,
    JTAG_REG_CUSTOM2      = 6,
    JTAG_REG_CUSTOM3      = 7,
    JTAG_MAX_REGISTERS    = 8
} JtagRegType;

/* ==========================================================================
 * L1: Device Identification Register (IDCODE) - IEEE 1149.1 Section 9.4
 * ========================================================================== */

typedef struct {
    uint32_t version    : 4;   /* Die revision */
    uint32_t part_num   : 16;  /* Manufacturer-assigned part number */
    uint32_t mfr_id     : 11;  /* JEDEC manufacturer ID (JEP-106) */
    uint32_t lsb         : 1;  /* Always 1 per IEEE 1149.1 */
} JtagIdcode;

/* ==========================================================================
 * L1: JTAG Signal Snapshot & Error Codes
 * ========================================================================== */

typedef struct {
    JtagLevel    tdi;
    JtagLevel    tms;
    JtagLevel    tdo;
    JtagLevel    tck;
    JtagLevel    trst;
    JtagTapState state;
    uint64_t     tck_count;
} JtagTapSnapshot;

typedef enum {
    JTAG_OK                   =  0,
    JTAG_ERR_NULL_DEVICE      = -1,
    JTAG_ERR_INVALID_STATE    = -2,
    JTAG_ERR_TDO_MISMATCH     = -3,
    JTAG_ERR_CHAIN_BROKEN     = -4,
    JTAG_ERR_INST_NOT_FOUND   = -5,
    JTAG_ERR_REG_OVERFLOW     = -6,
    JTAG_ERR_TIMEOUT          = -7,
    JTAG_ERR_BSR_BOUNDS       = -8,
    JTAG_ERR_UNSUPPORTED_INST = -9
} JtagError;

/* ==========================================================================
 * L1: Per-Device JTAG Controller Instance
 * ========================================================================== */

typedef struct JtagDevice {
    JtagIdcode   idcode;
    uint16_t     ir_length;
    uint16_t     bsr_length;
    uint16_t     num_user_regs;

    JtagTapState current_state;
    uint64_t     tck_counter;

    uint32_t     ir_value;
    uint32_t     bypass_value;
    uint32_t     *bsr_cells;
    uint32_t     *user_regs;
    uint32_t     *user_reg_lens;

    uint8_t      tms_path_len[TAP_NUM_STATES];
    bool         in_reset;
    bool         ir_updated;
} JtagDevice;

/* ==========================================================================
 * L2: TAP State Machine Transitions (Algorithmic & Lookup)
 * ========================================================================== */

/** Compute next TAP state from current state and TMS value.
 *  Implements IEEE 1149.1-2013 Figure 6-1 state transition graph.
 *  Complexity: O(1) table lookup. */
JtagTapState jtag_tap_next_state(JtagTapState state, int tms);

/** Compute TMS sequence to navigate from current to target state.
 *  Uses precomputed breadth-first paths for optimal TCK count.
 *  Returns number of TCK cycles needed; -1 on error.
 *  Complexity: O(1) using precomputed paths. */
int jtag_tap_tms_sequence(JtagTapState from, JtagTapState to,
                          int *tms_seq, size_t max_len);

/** True if state belongs to Data Register scan path. */
bool jtag_tap_is_dr_state(JtagTapState state);

/** True if state belongs to Instruction Register scan path. */
bool jtag_tap_is_ir_state(JtagTapState state);

/** True if state is stable (pause-safe): TLR, RTI, Pause-DR, Pause-IR. */
bool jtag_tap_is_stable(JtagTapState state);

/* ==========================================================================
 * L2: JTAG Device Operations
 * ========================================================================== */

/** Initialize a JTAG device with given IDCODE and register dimensions.
 *  Allocates BSR and user register arrays.
 *  Complexity: O(bsr_length + num_user_regs). */
void jtag_device_init(JtagDevice *dev, uint32_t idcode,
                      uint16_t ir_length, uint16_t bsr_length,
                      uint16_t num_user_regs);

/** Reset device to Test-Logic-Reset.
 *  IEEE 1149.1 Sect 6.1.1: 5 TCK with TMS=1 guarantees TLR. */
void jtag_device_reset(JtagDevice *dev);

/** Free all resources allocated by jtag_device_init. */
void jtag_device_destroy(JtagDevice *dev);

/** Single TCK cycle: apply TMS and TDI, capture TDO, advance TAP state.
 *  Returns TDO value after the clock edge. */
int jtag_device_clock(JtagDevice *dev, int tms, int tdi);

/** Hold in Run-Test/Idle for N TCK cycles (TMS=0 throughout).
 *  Useful for BIST execution or wait states. */
void jtag_device_run_idle(JtagDevice *dev, uint32_t cycles);

/** Navigate TAP from current state to target, driving TMS sequence.
 *  Returns number of TCK cycles consumed. */
int jtag_device_goto_state(JtagDevice *dev, JtagTapState target);

/** Capture TAP snapshot for debugging/logging. */
void jtag_tap_snapshot(const JtagDevice *dev, JtagTapSnapshot *snap);

/** Decode raw 32-bit IDCODE into structured bit-fields. */
void jtag_idcode_decode(uint32_t raw_idcode, JtagIdcode *idcode);

/** Encode structured IDCODE into raw 32-bit value. */
uint32_t jtag_idcode_encode(const JtagIdcode *idcode);

/* ==========================================================================
 * L2: JTAG Timing Analysis
 * ========================================================================== */

/** Compute minimum TCK period given setup/hold/propagation constraints. */
int jtag_compute_min_tck_period(double t_tdo_prop, double t_tdi_setup,
                                double t_tms_setup, double t_hold,
                                double *result);

/** Compute maximum JTAG TCK frequency from minimum period (ps). */
double jtag_compute_max_tck_freq(double t_min_ps);

/** Compute JTAG chain latency for multi-device shift. */
double jtag_compute_chain_latency(uint16_t num_devices,
                                  double tck_period_ns,
                                  uint16_t avg_dr_bits);

#ifdef __cplusplus
}
#endif

#endif /* JTAG_CORE_H */
