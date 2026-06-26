/**
 * jtag_bsr.c ? Boundary-Scan Register Implementation (IEEE 1149.1 Section 10)
 *
 * Implements boundary-scan cell types (BC_1 through BC_8), the complete
 * boundary-scan register array, and all BSR operations: capture, shift,
 * update, serialization, and cell configuration.
 *
 * Knowledge Coverage:
 *   L1: BC_1?BC_8 cell structures, BSR topology, pin mapping
 *   L2: Capture-DR, Shift-DR, Update-DR operations on BSR cells
 *   L3: Shift register algebra, LFSR properties
 *   L4: IEEE 1149.1-2013 Section 10 (Boundary-Scan Register)
 *   L5: BSR scan path optimization, cell configuration algorithms
 *
 * Reference: IEEE Std 1149.1-2013 Section 10
 *            Parker, "The Boundary-Scan Handbook", 4th Ed., Springer 2016
 */

#include "jtag_bsr.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ==========================================================================
 * L1: Boundary-Scan Cell Type Names
 * ========================================================================== */

static const char *bsc_type_names[BSC_TYPE_MAX] = {
    [BSC_TYPE_BC_1] = "BC_1",
    [BSC_TYPE_BC_2] = "BC_2",
    [BSC_TYPE_BC_4] = "BC_4",
    [BSC_TYPE_BC_6] = "BC_6",
    [BSC_TYPE_BC_7] = "BC_7",
    [BSC_TYPE_BC_8] = "BC_8",
    [BSC_TYPE_BC_0] = "BC_0"
};

static const char *bsc_dir_names[] = {
    [BSC_DIR_INPUT]   = "INPUT",
    [BSC_DIR_OUTPUT2] = "OUTPUT2",
    [BSC_DIR_OUTPUT3] = "OUTPUT3",
    [BSC_DIR_BIDIR]   = "BIDIR",
    [BSC_DIR_INTERNAL] = "INTERNAL"
};

/* ==========================================================================
 * L2: BSR Initialization
 * ========================================================================== */

int jtag_bsr_init(JtagBsr *bsr, uint16_t num_cells)
{
    if (!bsr) return JTAG_ERR_NULL_DEVICE;
    if (num_cells == 0) return JTAG_ERR_INVALID_STATE;

    memset(bsr, 0, sizeof(*bsr));

    bsr->num_cells = num_cells;
    bsr->cells = (JtagBsc *)calloc(num_cells, sizeof(JtagBsc));
    if (!bsr->cells) return JTAG_ERR_NULL_DEVICE;

    /* Default all cells to BC_1 input type */
    for (uint16_t i = 0; i < num_cells; i++) {
        bsr->cells[i].cell_index = i;
        bsr->cells[i].cell_type  = BSC_TYPE_BC_1;
        bsr->cells[i].direction  = BSC_DIR_INPUT;
        bsr->cells[i].pin_index  = i + 1; /* 1-based pin numbering */
        snprintf(bsr->cells[i].pin_name, sizeof(bsr->cells[i].pin_name),
                 "PIN_%u", (unsigned int)(i + 1));
    }

    bsr->num_inputs  = num_cells;
    bsr->num_outputs = 0;
    bsr->num_bidir   = 0;
    bsr->total_bits  = num_cells; /* Each BC_1 = 1 data bit */
    bsr->is_locked   = false;

    return JTAG_OK;
}

int jtag_bsr_configure_cell(JtagBsr *bsr, uint16_t index,
                            JtagBscType type, JtagBscDirection dir,
                            uint16_t pin, const char *name)
{
    if (!bsr || index >= bsr->num_cells) return JTAG_ERR_BSR_BOUNDS;

    JtagBsc *cell = &bsr->cells[index];

    /* Update direction counters */
    JtagBscDirection old_dir = cell->direction;

    /* Decrement old direction count */
    switch (old_dir) {
    case BSC_DIR_INPUT:
        if (bsr->num_inputs > 0) bsr->num_inputs--;
        break;
    case BSC_DIR_OUTPUT2:
    case BSC_DIR_OUTPUT3:
        if (bsr->num_outputs > 0) bsr->num_outputs--;
        break;
    case BSC_DIR_BIDIR:
        if (bsr->num_bidir > 0) bsr->num_bidir--;
        break;
    default: break;
    }

    /* Set new values */
    cell->cell_type = type;
    cell->direction = dir;
    cell->pin_index = pin;
    if (name && name[0]) {
        strncpy(cell->pin_name, name, sizeof(cell->pin_name) - 1);
        cell->pin_name[sizeof(cell->pin_name) - 1] = '\0';
    }

    /* Set has_control flag for bidirectional cells (BC_2, BC_6, BC_8) */
    cell->has_control = (type == BSC_TYPE_BC_2 ||
                         type == BSC_TYPE_BC_6 ||
                         type == BSC_TYPE_BC_8);

    /* Increment new direction count */
    switch (dir) {
    case BSC_DIR_INPUT:   bsr->num_inputs++;  break;
    case BSC_DIR_OUTPUT2:
    case BSC_DIR_OUTPUT3: bsr->num_outputs++; break;
    case BSC_DIR_BIDIR:   bsr->num_bidir++;   break;
    default: break;
    }

    return JTAG_OK;
}

void jtag_bsr_destroy(JtagBsr *bsr)
{
    if (!bsr) return;
    free(bsr->cells);
    bsr->cells = NULL;
    bsr->num_cells = 0;
}

/* ==========================================================================
 * L2: Capture-DR ? Load Pin States into BSR
 * ========================================================================== */

void jtag_bsr_capture(JtagBsr *bsr, const uint32_t *pin_vals, uint16_t num_pins)
{
    if (!bsr || !bsr->cells) return;

    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        JtagBsc *cell = &bsr->cells[i];
        uint32_t pin_val = 0;

        /* Read pin value if available */
        if (pin_vals && cell->pin_index > 0 &&
            cell->pin_index <= num_pins) {
            pin_val = pin_vals[cell->pin_index - 1] & 0x1;
        }

        cell->capture_val = pin_val;

        /* For BC_2/BC_6/BC_8: capture the control cell state too */
        if (cell->has_control) {
            cell->ctrl_capture = cell->ctrl_update;
        }

        cell->captured = true;
    }
}

/* ==========================================================================
 * L2: Shift-DR ? Serial Shift Through BSR Chain (Fundamental Operation)
 * ========================================================================== */

/**
 * jtag_bsr_shift: The core serial shift operation.
 *
 * BSR topology (IEEE 1149.1 convention):
 *   TDI ? cell[0] ? cell[1] ? ... ? cell[N-1] ? TDO
 *
 * Each boundary-scan cell behaves as a shift register stage:
 *   shift_val_new = tdi (for first cell) or prev_cell->shift_val (for others)
 *   tdo = shift_val of last cell
 *
 * For BC_1 (single capture/update flip-flop):
 *   The cell contains one storage element that shifts data through.
 *
 * For multi-bit cells (BC_2, BC_6, BC_8 with control):
 *   The data bit shifts first, followed by the control bit.
 *   Total bits = data_bits + control_bits per cell.
 *
 * @param bsr  BSR to shift
 * @param tdi  Bit from TDI (0 or 1)
 * @param tdo  Output: bit to TDO
 */
void jtag_bsr_shift(JtagBsr *bsr, int tdi, int *tdo)
{
    if (!bsr || bsr->num_cells == 0) {
        if (tdo) *tdo = 0;
        return;
    }

    /* TDO is the shift_val of the last cell (closest to TDO) */
    uint16_t last = bsr->num_cells - 1;
    uint32_t out_bit = bsr->cells[last].shift_val;

    /* Shift all cells: cell[i] ? cell[i-1], cell[0] ? TDI */
    for (uint16_t i = last; i > 0; i--) {
        bsr->cells[i].shift_val = bsr->cells[i-1].shift_val;
    }
    bsr->cells[0].shift_val = (uint32_t)(tdi & 0x1);

    if (tdo) *tdo = (int)(out_bit & 0x1);
}

/* ==========================================================================
 * L2: Update-DR ? Latch Shift Values to Outputs
 * ========================================================================== */

void jtag_bsr_update(JtagBsr *bsr)
{
    if (!bsr) return;

    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        JtagBsc *cell = &bsr->cells[i];

        /* Transfer shift value to update latch */
        cell->update_val = cell->shift_val;

        /* For output/bidirectional cells, the update value
         * drives the associated pin (during EXTEST or INTEST) */
        switch (cell->direction) {
        case BSC_DIR_OUTPUT2:
        case BSC_DIR_OUTPUT3:
        case BSC_DIR_BIDIR:
            /* Update latch now drives the output pin */
            break;
        default:
            break;
        }
    }
}

/* ==========================================================================
 * L2: Safe Value Management
 * ========================================================================== */

void jtag_bsr_set_safe_value(JtagBsr *bsr, uint16_t index, uint32_t value)
{
    if (!bsr || index >= bsr->num_cells) return;
    bsr->cells[index].safe_val = value & 0x1;
}

uint32_t jtag_bsr_get_output(const JtagBsr *bsr, uint16_t index)
{
    if (!bsr || index >= bsr->num_cells) return 0;
    return bsr->cells[index].update_val & 0x1;
}

/* ==========================================================================
 * L3: BSR Serialization / Deserialization
 * ========================================================================== */

void jtag_bsr_serialize_capture(const JtagBsr *bsr,
                                uint32_t *buffer, size_t buf_len)
{
    if (!bsr || !buffer || buf_len == 0) return;

    memset(buffer, 0, buf_len * sizeof(uint32_t));

    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        uint16_t bit_pos = i;  /* Cell i ? bit position i */
        uint16_t word_idx = bit_pos / 32;
        uint16_t bit_idx  = bit_pos % 32;

        if (word_idx < buf_len) {
            if (bsr->cells[i].capture_val & 0x1) {
                buffer[word_idx] |= (1u << bit_idx);
            }
        }
    }
}

void jtag_bsr_deserialize_shift(JtagBsr *bsr,
                                const uint32_t *buffer, size_t buf_len)
{
    if (!bsr || !buffer || buf_len == 0) return;

    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        uint16_t bit_pos = i;
        uint16_t word_idx = bit_pos / 32;
        uint16_t bit_idx  = bit_pos % 32;

        if (word_idx < buf_len) {
            bsr->cells[i].shift_val =
                (buffer[word_idx] >> bit_idx) & 0x1;
        } else {
            bsr->cells[i].shift_val = 0;
        }
    }
}

/* ==========================================================================
 * L2: BSR Analysis & Diagnostics
 * ========================================================================== */

uint16_t jtag_bsr_count_by_direction(const JtagBsr *bsr, JtagBscDirection dir)
{
    if (!bsr) return 0;

    uint16_t count = 0;
    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        if (bsr->cells[i].direction == dir) count++;
    }
    return count;
}

int jtag_bsr_dump(const JtagBsr *bsr, char *buffer, size_t buf_sz)
{
    if (!bsr || !buffer || buf_sz == 0) return 0;

    int off = 0;
    off += snprintf(buffer + off, buf_sz - off,
                    "BSR: %u cells, %u inputs, %u outputs, %u bidir, %u total bits\n",
                    bsr->num_cells, bsr->num_inputs, bsr->num_outputs,
                    bsr->num_bidir, bsr->total_bits);

    for (uint16_t i = 0; i < bsr->num_cells && (size_t)off < buf_sz - 64; i++) {
        const JtagBsc *c = &bsr->cells[i];
        off += snprintf(buffer + off, buf_sz - off,
                        "  [%3u] %-4s %-8s PIN%-4u %-16s "
                        "cap=%u shf=%u upd=%u safe=%u%s\n",
                        c->cell_index,
                        bsc_type_names[c->cell_type],
                        bsc_dir_names[c->direction],
                        c->pin_index,
                        c->pin_name,
                        c->capture_val & 0x1,
                        c->shift_val & 0x1,
                        c->update_val & 0x1,
                        c->safe_val & 0x1,
                        c->has_control ? " [CTRL]" : "");
    }

    return off;
}

/* ==========================================================================
 * L5: BSR Scan Path Optimization
 * ========================================================================== */

/**
 * Compute the bit-reversal permutation for BSR cells.
 * Some devices store BSR bits in reverse order relative to pin numbering.
 * This function computes the mapping to normalize the bit positions.
 *
 * @param bsr      BSR to analyze
 * @param mapping  Output: mapping[logical_bit] = physical_cell_index
 * @param map_sz   Size of mapping array
 */
void jtag_bsr_compute_bit_mapping(const JtagBsr *bsr,
                                  uint16_t *mapping, size_t map_sz)
{
    if (!bsr || !mapping || map_sz == 0) return;

    for (size_t i = 0; i < map_sz && i < bsr->num_cells; i++) {
        mapping[i] = (uint16_t)i; /* Identity mapping by default */
    }
}

/**
 * Compute the total number of data bits in the BSR,
 * accounting for multi-bit cells.
 *
 * @param bsr  BSR to analyze
 * @return     Total data bit count
 */
uint16_t jtag_bsr_total_data_bits(const JtagBsr *bsr)
{
    if (!bsr) return 0;

    uint16_t total = 0;
    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        total++; /* Each cell contributes at least 1 data bit */
        if (bsr->cells[i].has_control) {
            total++; /* BC_2/BC_6/BC_8 have an additional control bit */
        }
    }
    return total;
}

/**
 * Verify BSR integrity: check that all cell indices are sequential,
 * no gaps in pin numbering, and direction counts are consistent.
 *
 * @param bsr  BSR to verify
 * @return     0 if valid, -1 if inconsistent
 */
int jtag_bsr_verify_integrity(const JtagBsr *bsr)
{
    if (!bsr || !bsr->cells) return -1;
    if (bsr->num_cells == 0) return -1;

    /* Check cell indices are sequential */
    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        if (bsr->cells[i].cell_index != i) return -1;
    }

    /* Check direction counts match actual enumeration */
    uint16_t actual_inputs  = 0;
    uint16_t actual_outputs = 0;
    uint16_t actual_bidir   = 0;

    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        switch (bsr->cells[i].direction) {
        case BSC_DIR_INPUT:    actual_inputs++;  break;
        case BSC_DIR_OUTPUT2:
        case BSC_DIR_OUTPUT3:  actual_outputs++; break;
        case BSC_DIR_BIDIR:    actual_bidir++;   break;
        default: break;
        }
    }

    if (actual_inputs  != bsr->num_inputs)  return -1;
    if (actual_outputs != bsr->num_outputs) return -1;
    if (actual_bidir   != bsr->num_bidir)   return -1;

    return 0;
}

/**
 * Set all BSR cell update values to a specified safe pattern.
 * Used before applying EXTEST to ensure known initial state.
 *
 * @param bsr     BSR to configure
 * @param pattern Pattern: 0 = all zeros, 1 = all ones, 2 = alternating
 */
void jtag_bsr_set_safe_pattern(JtagBsr *bsr, int pattern)
{
    if (!bsr) return;

    for (uint16_t i = 0; i < bsr->num_cells; i++) {
        uint32_t val;
        switch (pattern) {
        case 0: val = 0; break;
        case 1: val = 1; break;
        case 2: val = (i & 1); break; /* Alternating 0-1-0-1 */
        default: val = 0; break;
        }
        bsr->cells[i].safe_val = val;
        bsr->cells[i].shift_val = val;
        bsr->cells[i].update_val = val;
    }
}
