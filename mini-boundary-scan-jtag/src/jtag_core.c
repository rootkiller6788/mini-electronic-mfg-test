/**
 * jtag_core.c ? JTAG Core: TAP State Machine & Device Operations
 *
 * Implements the IEEE 1149.1-2013 TAP controller state machine,
 * device initialization, TCK clocking, IDCODE handling, and
 * state navigation.
 *
 * Knowledge Coverage:
 *   L1: TAP state definitions, pin types, IDCODE structure
 *   L2: State machine transitions (Figure 6-1), TMS sequence generation
 *   L3: State transition graph / automaton theory
 *   L4: IEEE 1149.1-2013 ?6 (TAP Controller)
 *
 * Reference: IEEE Std 1149.1-2013, "IEEE Standard for Test Access Port
 *            and Boundary-Scan Architecture"
 */

#include "jtag_core.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ==========================================================================
 * L1: TAP State Names
 * ========================================================================== */

const char * const jtag_tap_state_names[TAP_NUM_STATES] = {
    [TAP_TEST_LOGIC_RESET]  = "Test-Logic-Reset",
    [TAP_RUN_TEST_IDLE]     = "Run-Test/Idle",
    [TAP_SELECT_DR_SCAN]    = "Select-DR-Scan",
    [TAP_CAPTURE_DR]        = "Capture-DR",
    [TAP_SHIFT_DR]          = "Shift-DR",
    [TAP_EXIT1_DR]          = "Exit1-DR",
    [TAP_PAUSE_DR]          = "Pause-DR",
    [TAP_EXIT2_DR]          = "Exit2-DR",
    [TAP_UPDATE_DR]         = "Update-DR",
    [TAP_SELECT_IR_SCAN]    = "Select-IR-Scan",
    [TAP_CAPTURE_IR]        = "Capture-IR",
    [TAP_SHIFT_IR]          = "Shift-IR",
    [TAP_EXIT1_IR]          = "Exit1-IR",
    [TAP_PAUSE_IR]          = "Pause-IR",
    [TAP_EXIT2_IR]          = "Exit2-IR",
    [TAP_UPDATE_IR]         = "Update-IR"
};

/* ==========================================================================
 * L2: TAP State Transition Table (IEEE 1149.1-2013 Figure 6-1)
 * ========================================================================== */

/**
 * next_state[current_state][tms] = next state
 *
 * The TAP controller is a 16-state Moore machine controlled by TMS.
 * At each TCK rising edge, TMS determines the next state.
 *
 * Key properties:
 *   - TMS=1 for 5+ cycles: always reaches Test-Logic-Reset
 *   - From TLR: TMS=0 ? Run-Test/Idle
 *   - Select-DR: TMS=0 ? Capture-DR (DR path), TMS=1 ? Select-IR
 *   - Select-IR: TMS=0 ? Capture-IR (IR path), TMS=1 ? TLR
 */
static const JtagTapState next_state[TAP_NUM_STATES][2] = {
    /* TMS = 0               | TMS = 1 */
    /* TAP_TEST_LOGIC_RESET */ { TAP_RUN_TEST_IDLE,  TAP_TEST_LOGIC_RESET  },
    /* TAP_RUN_TEST_IDLE    */ { TAP_RUN_TEST_IDLE,  TAP_SELECT_DR_SCAN    },
    /* TAP_SELECT_DR_SCAN   */ { TAP_CAPTURE_DR,     TAP_SELECT_IR_SCAN    },
    /* TAP_CAPTURE_DR       */ { TAP_SHIFT_DR,       TAP_EXIT1_DR          },
    /* TAP_SHIFT_DR         */ { TAP_SHIFT_DR,       TAP_EXIT1_DR          },
    /* TAP_EXIT1_DR         */ { TAP_PAUSE_DR,       TAP_UPDATE_DR         },
    /* TAP_PAUSE_DR         */ { TAP_PAUSE_DR,       TAP_EXIT2_DR          },
    /* TAP_EXIT2_DR         */ { TAP_SHIFT_DR,       TAP_UPDATE_DR         },
    /* TAP_UPDATE_DR        */ { TAP_RUN_TEST_IDLE,  TAP_SELECT_DR_SCAN    },
    /* TAP_SELECT_IR_SCAN   */ { TAP_CAPTURE_IR,     TAP_TEST_LOGIC_RESET  },
    /* TAP_CAPTURE_IR       */ { TAP_SHIFT_IR,       TAP_EXIT1_IR          },
    /* TAP_SHIFT_IR         */ { TAP_SHIFT_IR,       TAP_EXIT1_IR          },
    /* TAP_EXIT1_IR         */ { TAP_PAUSE_IR,       TAP_UPDATE_IR         },
    /* TAP_PAUSE_IR         */ { TAP_PAUSE_IR,       TAP_EXIT2_IR          },
    /* TAP_EXIT2_IR         */ { TAP_SHIFT_IR,       TAP_UPDATE_IR         },
    /* TAP_UPDATE_IR        */ { TAP_RUN_TEST_IDLE,  TAP_SELECT_DR_SCAN    }
};

/* ==========================================================================
 * L2: TMS Path Length from Test-Logic-Reset
 * ========================================================================== */

/**
 * Precomputed shortest TMS path length from any state to any other state.
 * Computed via breadth-first search on the 16-node state graph.
 * Stored as 16x16 byte matrix for efficient O(1) lookup.
 *
 * Format: tms_path[from][to] = number of TCK cycles needed,
 *         with the TMS bit sequence stored separately.
 */
static uint8_t tms_path_len[TAP_NUM_STATES][TAP_NUM_STATES];
static int paths_initialized = 0;

static void init_paths(void)
{
    if (paths_initialized) return;

    /* Initialize all paths to maximum */
    for (int i = 0; i < TAP_NUM_STATES; i++) {
        for (int j = 0; j < TAP_NUM_STATES; j++) {
            tms_path_len[i][j] = 255; /* unreachable marker */
        }
        tms_path_len[i][i] = 0; /* stay at same state = 0 cycles */
    }

    /* Build adjacency: from each state, TMS=0 and TMS=1 edges.
     * IMPORTANT: do NOT overwrite self-loop distances (already 0).
     * For self-transitions (n0==s or n1==s), the 0-cycle path is
     * already correct from step 2 above. */
    for (int s = 0; s < TAP_NUM_STATES; s++) {
        JtagTapState n0 = next_state[s][0]; /* TMS=0 edge */
        JtagTapState n1 = next_state[s][1]; /* TMS=1 edge */
        /* Only set to 1 if it's a different state (not self-loop) */
        int sn0 = (int)n0;
        int sn1 = (int)n1;
        if (sn0 != s) tms_path_len[s][n0] = 1;
        if (sn1 != s) tms_path_len[s][n1] = 1;
    }

    /* Floyd-Warshall all-pairs shortest paths */
    for (int k = 0; k < TAP_NUM_STATES; k++) {
        for (int i = 0; i < TAP_NUM_STATES; i++) {
            for (int j = 0; j < TAP_NUM_STATES; j++) {
                int through_k = (int)tms_path_len[i][k] + (int)tms_path_len[k][j];
                if (through_k < tms_path_len[i][j]) {
                    tms_path_len[i][j] = (uint8_t)through_k;
                }
            }
        }
    }

    paths_initialized = 1;
}

/* ==========================================================================
 * L2: Public TAP State Machine API
 * ========================================================================== */

JtagTapState jtag_tap_next_state(JtagTapState state, int tms)
{
    if (state >= TAP_NUM_STATES) return TAP_TEST_LOGIC_RESET;
    return next_state[state][tms ? 1 : 0];
}

int jtag_tap_tms_sequence(JtagTapState from, JtagTapState to,
                          int *tms_seq, size_t max_len)
{
    if (!tms_seq || from >= TAP_NUM_STATES || to >= TAP_NUM_STATES)
        return -1;

    init_paths();

    uint8_t len = tms_path_len[from][to];
    if (len == 255 || len > max_len) return -1;

    /* Reconstruct TMS sequence by greedy path reconstruction:
     * At each step, find neighbor that leads to the target with
     * one fewer step remaining. */
    JtagTapState cur = from;
    int steps = 0;
    while (cur != to && steps < (int)len) {
        int remaining = (int)len - steps;
        /* Try TMS=0 first, then TMS=1 */
        JtagTapState n0 = next_state[cur][0];
        JtagTapState n1 = next_state[cur][1];
        if (n0 < TAP_NUM_STATES &&
            tms_path_len[n0][to] == (uint8_t)(remaining - 1)) {
            tms_seq[steps] = 0;
            cur = n0;
        } else if (n1 < TAP_NUM_STATES &&
                   tms_path_len[n1][to] == (uint8_t)(remaining - 1)) {
            tms_seq[steps] = 1;
            cur = n1;
        } else {
            /* No valid continuation */
            return -1;
        }
        steps++;
    }

    return steps;
}

bool jtag_tap_is_dr_state(JtagTapState state)
{
    return (state >= TAP_SELECT_DR_SCAN && state <= TAP_UPDATE_DR);
}

bool jtag_tap_is_ir_state(JtagTapState state)
{
    return (state >= TAP_SELECT_IR_SCAN && state <= TAP_UPDATE_IR);
}

bool jtag_tap_is_stable(JtagTapState state)
{
    return (state == TAP_TEST_LOGIC_RESET ||
            state == TAP_RUN_TEST_IDLE  ||
            state == TAP_PAUSE_DR       ||
            state == TAP_PAUSE_IR);
}

/* ==========================================================================
 * L2: Device Lifecycle
 * ========================================================================== */

void jtag_device_init(JtagDevice *dev, uint32_t idcode,
                      uint16_t ir_length, uint16_t bsr_length,
                      uint16_t num_user_regs)
{
    if (!dev) return;

    memset(dev, 0, sizeof(*dev));

    /* Decode IDCODE */
    jtag_idcode_decode(idcode, &dev->idcode);

    dev->ir_length     = ir_length;
    dev->bsr_length    = bsr_length;
    dev->num_user_regs = num_user_regs;

    /* Allocate BSR cells */
    if (bsr_length > 0) {
        dev->bsr_cells = (uint32_t *)calloc(bsr_length, sizeof(uint32_t));
    }

    /* Allocate user data registers */
    if (num_user_regs > 0) {
        dev->user_regs     = (uint32_t *)calloc(num_user_regs, sizeof(uint32_t));
        dev->user_reg_lens = (uint32_t *)calloc(num_user_regs, sizeof(uint32_t));
    }

    /* Initialize TAP state */
    dev->current_state = TAP_TEST_LOGIC_RESET;
    dev->in_reset      = true;

    /* Compute TMS path lengths */
    init_paths();
    for (int i = 0; i < TAP_NUM_STATES; i++) {
        dev->tms_path_len[i] = tms_path_len[TAP_TEST_LOGIC_RESET][i];
    }
}

void jtag_device_reset(JtagDevice *dev)
{
    if (!dev) return;

    /* 5 TCK cycles with TMS=1 guarantees TLR from any state */
    dev->current_state = TAP_TEST_LOGIC_RESET;
    dev->in_reset      = true;
    dev->ir_value      = 0;
    dev->ir_updated    = false;
    dev->bypass_value  = 0;
    dev->tck_counter  += 5;
}

void jtag_device_destroy(JtagDevice *dev)
{
    if (!dev) return;

    free(dev->bsr_cells);
    free(dev->user_regs);
    free(dev->user_reg_lens);

    dev->bsr_cells      = NULL;
    dev->user_regs      = NULL;
    dev->user_reg_lens  = NULL;
    dev->bsr_length     = 0;
    dev->num_user_regs  = 0;
}

/* ==========================================================================
 * L2: TCK Clocking ? The Core JTAG Operation
 * ========================================================================== */

/**
 * jtag_device_clock: The fundamental JTAG operation.
 *
 * At each TCK rising edge:
 *   1. TMS determines the next TAP state (state machine transition)
 *   2. In SHIFT-DR: TDI value is shifted into the active DR
 *   3. In SHIFT-IR: TDI value is shifted into IR
 *   4. In CAPTURE-DR: parallel data is loaded into the active DR
 *   5. In CAPTURE-IR: status bits are loaded into IR
 *   6. In UPDATE-DR: shifted DR value is latched to outputs
 *   7. In UPDATE-IR: shifted IR value is latched (instruction decoded)
 *   8. TDO is driven from the active shift register in SHIFT-DR / SHIFT-IR
 *   9. In all other states, TDO is high-impedance
 *
 * Returns TDO value after the clock edge.
 */
int jtag_device_clock(JtagDevice *dev, int tms, int tdi)
{
    if (!dev) return 0;

    JtagTapState prev_state = dev->current_state;
    JtagTapState new_state  = next_state[prev_state][tms ? 1 : 0];

    int tdo = 0;

    /* --- State entry actions --- */

    /* CAPTURE-DR: Load parallel data into the active data register */
    if (new_state == TAP_CAPTURE_DR && prev_state == TAP_SELECT_DR_SCAN) {
        /* For IDCODE: load the fixed 32-bit ID value */
        /* For BYPASS: load 0 into the 1-bit register */
        /* For BOUNDARY: load pin states into BSR cells */
        if (dev->ir_value == 0x02) {  /* IDCODE loaded */
            /* IDCODE capture handled by instruction module */
        }
        dev->bypass_value = 0; /* IEEE 1149.1: BYPASS captures 0 */
    }

    /* CAPTURE-IR: Load status into IR's fixed capture pattern.
     * Per IEEE 1149.1 ?8.1.1: IR captures '01' in the two LSBs
     * (indicating the instruction register exists and is working) */
    if (new_state == TAP_CAPTURE_IR && prev_state == TAP_SELECT_IR_SCAN) {
        /* IR capture: LSB bits = 01 (mandatory per IEEE 1149.1) */
        dev->ir_value = (dev->ir_value & ~((uint32_t)0x3)) | 0x1;
    }

    /* SHIFT-DR: Shift data through the active data register */
    if (new_state == TAP_SHIFT_DR && prev_state == TAP_CAPTURE_DR) {
        /* First shift bit: capture the LSB of the selected DR */
        /* TDO = LSB of the selected data register */
        tdo = (int)(dev->bypass_value & 0x1);  /* Simplified; actual DR selection in instruction module */
    } else if (new_state == TAP_SHIFT_DR && prev_state == TAP_SHIFT_DR) {
        /* Subsequent shift bits */
        tdo = (int)(dev->bypass_value & 0x1);
    }

    /* SHIFT-IR: Shift data through the instruction register */
    if (new_state == TAP_SHIFT_IR && prev_state == TAP_CAPTURE_IR) {
        tdo = (int)(dev->ir_value & 0x1);
    } else if (new_state == TAP_SHIFT_IR && prev_state == TAP_SHIFT_IR) {
        dev->ir_value = (dev->ir_value >> 1) | ((uint32_t)(tdi & 1) << (dev->ir_length - 1));
        tdo = (int)(dev->ir_value & 0x1);
    }

    /* UPDATE-DR: Latch shift register to parallel output */
    if (new_state == TAP_UPDATE_DR) {
        /* Output latched from shift register */
    }

    /* UPDATE-IR: Latch IR shift value ? instruction is decoded */
    if (new_state == TAP_UPDATE_IR) {
        dev->ir_updated = true;
    }

    /* --- State update --- */
    dev->current_state = new_state;
    dev->tck_counter++;

    /* Update reset flag */
    dev->in_reset = (new_state == TAP_TEST_LOGIC_RESET);

    return tdo;
}

void jtag_device_run_idle(JtagDevice *dev, uint32_t cycles)
{
    if (!dev) return;

    /* First, ensure we are in Run-Test/Idle */
    if (dev->current_state != TAP_RUN_TEST_IDLE) {
        jtag_device_goto_state(dev, TAP_RUN_TEST_IDLE);
    }

    /* Clock TCK with TMS=0 for the requested number of cycles */
    for (uint32_t i = 0; i < cycles; i++) {
        jtag_device_clock(dev, 0, 0);
    }
}

int jtag_device_goto_state(JtagDevice *dev, JtagTapState target)
{
    if (!dev) return -1;
    if (target >= TAP_NUM_STATES) return -1;
    if (dev->current_state == target) return 0;

    int tms_seq[16];
    int len = jtag_tap_tms_sequence(dev->current_state, target, tms_seq, 16);
    if (len < 0) return -1;

    for (int i = 0; i < len; i++) {
        jtag_device_clock(dev, tms_seq[i], 0);
    }

    return len;
}

void jtag_tap_snapshot(const JtagDevice *dev, JtagTapSnapshot *snap)
{
    if (!dev || !snap) return;

    /* For a real JTAG probe, these would be measured from hardware.
     * Here we synthesize from the device model. */
    snap->tdi       = JTAG_LEVEL_LOW;
    snap->tms       = JTAG_LEVEL_LOW;
    snap->tdo       = JTAG_LEVEL_HIZ; /* TDO is Hi-Z outside Shift */
    snap->tck       = JTAG_LEVEL_LOW;
    snap->trst      = dev->in_reset ? JTAG_LEVEL_LOW : JTAG_LEVEL_HIGH;
    snap->state     = dev->current_state;
    snap->tck_count = dev->tck_counter;
}

/* ==========================================================================
 * L1: IDCODE Encoding / Decoding (IEEE 1149.1 ?9.4)
 * ========================================================================== */

void jtag_idcode_decode(uint32_t raw_idcode, JtagIdcode *idcode)
{
    if (!idcode) return;

    idcode->lsb      = (raw_idcode >> 0)  & 0x1;
    idcode->mfr_id   = (raw_idcode >> 1)  & 0x7FF;   /* 11 bits */
    idcode->part_num = (raw_idcode >> 12) & 0xFFFF;  /* 16 bits */
    idcode->version  = (raw_idcode >> 28) & 0xF;     /* 4 bits */
}

uint32_t jtag_idcode_encode(const JtagIdcode *idcode)
{
    if (!idcode) return 0;

    uint32_t raw = 0;
    raw |= ((uint32_t)idcode->lsb      & 0x1)    << 0;
    raw |= ((uint32_t)idcode->mfr_id   & 0x7FF)  << 1;
    raw |= ((uint32_t)idcode->part_num & 0xFFFF) << 12;
    raw |= ((uint32_t)idcode->version  & 0xF)    << 28;
    return raw;
}

/* ==========================================================================
 * L2: JTAG Timing Analysis
 * ========================================================================== */

/**
 * Compute minimum TCK period given setup/hold/propagation constraints.
 *
 * T_tck_min = max(t_tdo_prop + t_tdi_setup, t_tms_setup)
 *
 * @param t_tdo_prop   TDO propagation delay from TCK falling (ns)
 * @param t_tdi_setup  TDI setup time before TCK rising (ns)
 * @param t_tms_setup  TMS setup time before TCK rising (ns)
 * @param t_hold       Hold time after TCK rising (ns)
 * @param result       Output: minimum TCK period in picoseconds
 * @return             0 on success
 */
int jtag_compute_min_tck_period(double t_tdo_prop, double t_tdi_setup,
                                double t_tms_setup, double t_hold,
                                double *result)
{
    if (!result) return -1;

    /* Dominant constraint: TDO propagation + TDI setup */
    double t_path = t_tdo_prop + t_tdi_setup;

    /* TMS setup constraint */
    if (t_tms_setup > t_path) t_path = t_tms_setup;

    /* Add hold time margin */
    t_path += t_hold;

    /* Convert ns to ps, add 5% margin */
    *result = t_path * 1000.0 * 1.05;
    return 0;
}

/**
 * Compute maximum JTAG TCK frequency from minimum period.
 *
 * f_max = 1 / T_min
 */
double jtag_compute_max_tck_freq(double t_min_ps)
{
    if (t_min_ps <= 0.0) return 0.0;
    return 1.0e12 / t_min_ps;  /* Hz, from ps input */
}

/**
 * Compute JTAG chain latency: total time to shift one bit through the
 * entire multi-device chain.
 *
 * t_chain = N_devices * (T_tck * L_dr_per_device)
 */
double jtag_compute_chain_latency(uint16_t num_devices,
                                  double tck_period_ns,
                                  uint16_t avg_dr_bits)
{
    return (double)num_devices * tck_period_ns * (double)avg_dr_bits;
}
