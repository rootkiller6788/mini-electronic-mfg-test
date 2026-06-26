/**
 * jtag_chain.h ? Multi-Device JTAG Chain Management & Advanced Standards
 *
 * Manages multi-device JTAG chains, including BYPASS register concatenation,
 * chain topology, and advanced IEEE standards (1149.6, 1149.7, 1687 IJTAG).
 *
 * Knowledge Coverage:
 *   L1: JTAG chain, device ordering, BYPASS concatenation
 *   L2: Multi-device scan operations, chain bit-length calculation
 *   L5: Chain topology discovery, BYPASS optimization
 *   L6: Multi-device board test coordination
 *   L7: Mobile phone / automotive ECU multi-device chains
 *   L8: IEEE 1149.6 AC-coupled, 1149.7 cJTAG, 1687 IJTAG
 *
 * Reference: IEEE Std 1149.1-2013 (multi-device), 1149.6-2015,
 *            1149.7-2022, 1687-2014
 */

#ifndef JTAG_CHAIN_H
#define JTAG_CHAIN_H

#include <stdint.h>
#include <stdbool.h>
#include "jtag_core.h"
#include "jtag_bsr.h"
#include "jtag_instructions.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * L1: JTAG Chain Configuration
 * ========================================================================== */

typedef struct {
    uint16_t     num_devices;          /* Number of devices in the chain */
    JtagDevice   *devices;             /* Array of devices (TDI->device0->...->TDO) */
    uint16_t     *position;            /* position[i] = chain position of device[i] */
    uint32_t     total_dr_bits;        /* Total DR bits (sum of all DR lengths) */
    uint32_t     total_ir_bits;        /* Total IR bits (sum of all IR lengths) */
    bool         chain_configured;     /* Chain has been initialized */
    char         chain_name[64];       /* Human-readable chain identifier */

    /* Precomputed bit offsets for fast access */
    uint32_t     *dr_offset;           /* DR bit offset for each device */
    uint32_t     *ir_offset;           /* IR bit offset for each device */
} JtagChain;

/* ==========================================================================
 * L2: Chain Operations
 * ========================================================================== */

/**
 * Initialize a JTAG chain with a given number of devices.
 *
 * @param chain       Chain structure to initialize
 * @param num_devices Number of devices in the chain
 * @param name        Optional chain name (can be NULL)
 * @return            JTAG_OK on success
 */
int jtag_chain_init(JtagChain *chain, uint16_t num_devices, const char *name);

/**
 * Add a device to the chain at a specific position.
 * Position 0 = closest to TDI (first to receive data)
 * Position N-1 = closest to TDO (last to shift data out)
 *
 * @param chain    Chain to modify
 * @param dev      Device to add (copied into chain)
 * @param position Chain position (0-based from TDI)
 * @return         JTAG_OK on success
 */
int jtag_chain_add_device(JtagChain *chain, const JtagDevice *dev,
                          uint16_t position);

/**
 * Destroy a JTAG chain, freeing all device resources.
 *
 * @param chain  Chain to destroy
 */
void jtag_chain_destroy(JtagChain *chain);

/**
 * Compute total chain bit lengths (DR and IR) by summing device registers.
 * Updates chain->total_dr_bits and chain->total_ir_bits.
 *
 * @param chain  JTAG chain
 */
void jtag_chain_compute_bit_lengths(JtagChain *chain);

/**
 * Reset the entire chain: 5 TCK cycles with TMS=1.
 * All devices enter Test-Logic-Reset.
 *
 * @param chain  JTAG chain
 */
void jtag_chain_reset(JtagChain *chain);

/**
 * Perform a full IR scan: shift new instructions into all devices.
 * Loads IR for each device with its specified instruction.
 *
 * Algorithm: Navigate to Shift-IR, shift IR bits through entire
 * chain (sum of all IR lengths), then Update-IR.
 *
 * Complexity: O(total_ir_bits)
 *
 * @param chain        JTAG chain
 * @param instructions Array of instructions (one per device)
 * @return             JTAG_OK on success
 */
int jtag_chain_ir_scan(JtagChain *chain, const JtagInstruction *instructions);

/**
 * Perform a full DR scan: shift data through the active DR chain.
 * The active DR for each device depends on the currently loaded IR.
 *
 * Complexity: O(total_dr_bits)
 *
 * @param chain      JTAG chain
 * @param tdi_data   Data to shift in (LSB first, concatenated per device)
 * @param tdi_bits   Total bits in tdi_data
 * @param tdo_data   Output: data shifted out
 * @param tdo_bits   Size of tdo_data buffer in bits
 * @return           JTAG_OK on success
 */
int jtag_chain_dr_scan(JtagChain *chain,
                       const uint32_t *tdi_data, uint32_t tdi_bits,
                       uint32_t *tdo_data, uint32_t tdo_bits);

/**
 * Set all devices in chain to BYPASS instruction (except one target).
 * This reduces DR scan length to 1 bit per bypassed device plus N bits
 * for the target device.
 *
 * @param chain       JTAG chain
 * @param target_idx  Index of device NOT to bypass
 * @return            JTAG_OK on success
 */
int jtag_chain_bypass_all_except(JtagChain *chain, uint16_t target_idx);

/**
 * Discover devices in chain by reading IDCODE from each position.
 * Assumes chain is in TLR initially.
 *
 * @param chain Output: populated with discovered devices
 * @return      JTAG_OK on success
 */
int jtag_chain_discover(JtagChain *chain);

/* ==========================================================================
 * L5: Chain Topology Optimization
 * ========================================================================== */

/**
 * Reorder the chain for minimum DR scan length.
 * Puts largest BSR devices first (closest to TDI) to minimize
 * total shifting when using BYPASS for smaller devices.
 *
 * This is an O(N^2) greedy optimization.
 *
 * @param chain  Chain to optimize
 * @return       JTAG_OK on success
 */
int jtag_chain_optimize_order(JtagChain *chain);

/**
 * Compute the simplified scan length using BYPASS for all but one device.
 *
 * @param chain       JTAG chain
 * @param target_idx  Active device index
 * @return            Total DR bits for this scan configuration
 */
uint32_t jtag_chain_bits_for_target(const JtagChain *chain, uint16_t target_idx);

/* ==========================================================================
 * L8: IEEE 1149.6 ? AC-Coupled Boundary Scan
 * ========================================================================== */

typedef enum {
    JTAG1149_6_MODE_DC    = 0,  /* Standard DC-coupled test */
    JTAG1149_6_MODE_AC    = 1,  /* AC-coupled (capacitive) */
    JTAG1149_6_MODE_DIFF  = 2   /* Differential pair test */
} Jtag1149_6Mode;

typedef struct {
    Jtag1149_6Mode  mode;
    double          edge_detect_threshold;  /* AC edge detection threshold (V) */
    double          ac_coupling_freq;        /* Minimum AC test frequency (Hz) */
    uint32_t        settling_cycles;         /* Settling TCK cycles after transition */
    bool            enable_differential;     /* Differential capability enabled */
} Jtag1149_6Config;

/**
 * Configure AC-coupled boundary scan per IEEE 1149.6.
 * AC-coupled nets require edge-detection rather than DC level detection
 * because series capacitors block DC.
 *
 * @param chain  JTAG chain
 * @param cfg    IEEE 1149.6 configuration
 * @return       JTAG_OK on success
 */
int jtag_1149_6_configure_ac_test(JtagChain *chain,
                                  const Jtag1149_6Config *cfg);

/* ==========================================================================
 * L8: IEEE 1149.7 ? Compact JTAG (cJTAG)
 * ========================================================================== */

typedef enum {
    CJTAG_CLASS_T0  = 0,  /* Standard JTAG (4-wire) */
    CJTAG_CLASS_T1  = 1,  /* 2-wire with star topology */
    CJTAG_CLASS_T2  = 2,  /* 2-wire with scan topology */
    CJTAG_CLASS_T3  = 3,  /* 2-wire with advanced scan */
    CJTAG_CLASS_T4  = 4,  /* 2-wire with data transfer */
    CJTAG_CLASS_T5  = 5   /* 2-wire with concurrent data */
} CjtagClass;

typedef struct {
    CjtagClass      class_level;    /* cJTAG class (T0-T5) */
    bool            two_wire_mode;  /* True if TMSC/TMSC pin used */
    uint8_t         star_id;        /* Star topology device ID */
    uint32_t        scan_format;    /* Scan data format encoding */
} CjtagConfig;

/**
 * Configure compact JTAG (IEEE 1149.7) operation mode.
 * cJTAG reduces pin count to 2 wires (TMSC + TCKC) for space-constrained
 * applications like mobile phone SoCs (Qualcomm Snapdragon, Apple A-series).
 *
 * @param chain  JTAG chain
 * @param cfg    cJTAG configuration
 * @return       JTAG_OK on success
 */
int jtag_1149_7_configure_cjtag(JtagChain *chain, const CjtagConfig *cfg);

/* ==========================================================================
 * L8: IEEE 1687 ? IJTAG (Internal JTAG for Embedded Instruments)
 * ========================================================================== */

typedef enum {
    IJTAG_SIB    = 0,  /* Segment Insertion Bit ? hierarchical access */
    IJTAG_TDR    = 1,  /* Test Data Register ? leaf instrument */
    IJTAG_SCB    = 2,  /* Scan Control Block ? SIB network controller */
    IJTAG_BUS    = 3   /* Scan Network Bus ? multi-drop access */
} IjtagNodeType;

typedef struct {
    uint16_t        node_id;         /* Unique node identifier */
    IjtagNodeType   node_type;       /* SIB, TDR, SCB, BUS */
    uint16_t        parent_id;       /* Parent SIB (0 for root) */
    uint16_t        data_width;      /* Register width in bits */
    char            name[32];        /* Instrument name */
    uint32_t        *params;         /* Optional parameters array */
    uint16_t        num_params;      /* Number of parameters */
} IjtagNode;

typedef struct {
    uint16_t        num_nodes;       /* Number of IJTAG nodes */
    IjtagNode       *nodes;          /* Array of instrument nodes */
    uint16_t        root_sib_id;     /* Root SIB node ID */
    bool            network_active;  /* SIB network is open */
} IjtagNetwork;

/**
 * Initialize an IJTAG instrument network (IEEE 1687).
 *
 * @param net        IJTAG network structure
 * @param num_nodes  Maximum number of instrument nodes
 * @return           JTAG_OK on success
 */
int jtag_1687_init_network(IjtagNetwork *net, uint16_t num_nodes);

/**
 * Add an instrument node to the IJTAG network.
 *
 * @param net     IJTAG network
 * @param node    Node to add
 * @return        JTAG_OK on success
 */
int jtag_1687_add_node(IjtagNetwork *net, const IjtagNode *node);

/**
 * Open a path through SIB hierarchy to access a target instrument.
 *
 * @param net       IJTAG network
 * @param target_id Target node ID to access
 * @return          JTAG_OK if path opened
 */
int jtag_1687_open_path(IjtagNetwork *net, uint16_t target_id);

/**
 * Read from an IJTAG instrument register.
 *
 * @param net      IJTAG network
 * @param node_id  Target node
 * @param data     Output buffer for read data
 * @param bits     Number of bits to read
 * @return         JTAG_OK on success
 */
int jtag_1687_read_instrument(const IjtagNetwork *net, uint16_t node_id,
                              uint32_t *data, uint16_t bits);

/**
 * Write to an IJTAG instrument register.
 *
 * @param net      IJTAG network
 * @param node_id  Target node
 * @param data     Data to write
 * @param bits     Number of bits to write
 * @return         JTAG_OK on success
 */
int jtag_1687_write_instrument(IjtagNetwork *net, uint16_t node_id,
                               const uint32_t *data, uint16_t bits);

/**
 * Destroy an IJTAG network, freeing all allocated nodes.
 *
 * @param net  Network to destroy
 */
void jtag_1687_destroy_network(IjtagNetwork *net);

#ifdef __cplusplus
}
#endif

#endif /* JTAG_CHAIN_H */
