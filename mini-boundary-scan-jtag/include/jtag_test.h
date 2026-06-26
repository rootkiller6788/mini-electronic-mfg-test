/**
 * jtag_test.h ? JTAG Test Algorithms & Interconnect Detection
 *
 * Implements board-level JTAG test methodology: chain integrity,
 * interconnect test patterns (walking-1, walking-0, counting),
 * and fault diagnosis for manufacturing test.
 *
 * Knowledge Coverage:
 *   L2: Interconnect test methodology, pin mapping, netlist analysis
 *   L5: Walking-1/Walking-0 pattern generation, counting sequence,
 *        adaptive interconnect test, fault dictionary construction
 *   L6: Board-level interconnect test, open/short detection,
 *        JTAG chain verification, multi-device coordination
 *   L7: PCB manufacturing test (iPhone/automotive ECU/avionics)
 *
 * Reference: Parker, "The Boundary-Scan Handbook", 4th Ed. (2016)
 *            IEEE Std 1149.1-2013 Annex D (Interconnect Testing)
 */

#ifndef JTAG_TEST_H
#define JTAG_TEST_H

#include <stdint.h>
#include <stdbool.h>
#include "jtag_core.h"
#include "jtag_bsr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * L1: Test Pattern Types
 * ========================================================================== */

typedef enum {
    JTAG_PATTERN_WALKING_1    = 0,  /* Walking-1: each bit toggles alone */
    JTAG_PATTERN_WALKING_0    = 1,  /* Walking-0: each bit cleared alone */
    JTAG_PATTERN_COUNTING     = 2,  /* Binary counting: 0,1,2,3,... */
    JTAG_PATTERN_CHECKERBOARD = 3,  /* Alternating 0xAA / 0x55 patterns */
    JTAG_PATTERN_PSEUDORANDOM = 4,  /* LFSR-based pseudorandom */
    JTAG_PATTERN_ALL_0        = 5,  /* All zeros */
    JTAG_PATTERN_ALL_1        = 6,  /* All ones */
    JTAG_PATTERN_COUNT        = 7
} JtagPatternType;

/* ==========================================================================
 * L1: Fault Model & Detection Result
 * ========================================================================== */

typedef enum {
    JTAG_FAULT_NONE         = 0,  /* No fault detected */
    JTAG_FAULT_STUCK_AT_0   = 1,  /* Net stuck at logic 0 */
    JTAG_FAULT_STUCK_AT_1   = 2,  /* Net stuck at logic 1 */
    JTAG_FAULT_OPEN         = 3,  /* Open circuit (missing connection) */
    JTAG_FAULT_SHORT_BRIDGE = 4,  /* Short / bridge between two nets */
    JTAG_FAULT_AND_BRIDGE   = 5,  /* AND-type bridge fault */
    JTAG_FAULT_OR_BRIDGE    = 6,  /* OR-type bridge fault */
    JTAG_FAULT_INTERMITTENT = 7,  /* Intermittent connection */
    JTAG_FAULT_UNKNOWN      = 8
} JtagFaultType;

typedef struct {
    uint16_t         net_a;        /* First net involved (1-based) */
    uint16_t         net_b;        /* Second net involved (0 if single-net fault) */
    JtagFaultType    fault_type;   /* Type of fault detected */
    uint16_t         pattern_idx;  /* Which test pattern first detected this */
    uint16_t         pin_a;        /* First pin on the board */
    uint16_t         pin_b;        /* Second pin involved */
    double           confidence;   /* Detection confidence [0, 1] */
    char             description[128]; /* Human-readable description */
} JtagFaultRecord;

/* ==========================================================================
 * L1: Interconnect Net Definition
 * ========================================================================== */

typedef struct {
    uint16_t         net_id;        /* Net identifier (1-based) */
    char             net_name[32];  /* Net name (e.g., "NET_A0") */
    uint16_t         num_pins;      /* Number of pins on this net */
    uint16_t         *pins;         /* Array of pin indices */
    uint16_t         *bsr_indices;  /* BSR cell indices for each pin */
} JtagNet;

/* ==========================================================================
 * L1: Board-Level Interconnect Model
 * ========================================================================== */

typedef struct {
    char             board_name[64];  /* Board name/identifier */
    uint16_t         num_nets;        /* Number of nets */
    JtagNet          *nets;           /* Array of net definitions */
    uint16_t         total_pins;      /* Total pins across all nets */
    uint16_t         num_devices;     /* Number of JTAG devices on board */
    JtagDevice       *devices;        /* Array of JTAG device descriptors */
    uint16_t         **device_bsr_map;/* Device->board pin mapping */
} JtagBoardModel;

/* ==========================================================================
 * L1: Test Execution Session
 * ========================================================================== */

typedef struct {
    JtagBoardModel   *board;         /* Board under test */
    JtagPatternType   pattern;       /* Active pattern type */
    uint32_t         *expected;      /* Expected response vector */
    uint32_t         *actual;        /* Actual response from board */
    uint32_t         *mask;          /* Comparison mask */
    uint16_t          vector_width;  /* Width of test vectors in bits */
    uint16_t          num_vectors;   /* Number of test vectors */
    uint16_t          num_faults;    /* Number of faults detected */
    JtagFaultRecord   *faults;       /* Array of fault records */
    uint32_t          iteration;     /* Current test iteration */
    bool              chain_ok;      /* JTAG chain integrity verified */
    bool              test_complete; /* All tests finished */
} JtagTestSession;

/* ==========================================================================
 * L2: Chain Integrity Test
 * ========================================================================== */

/**
 * Verify JTAG chain integrity by reading IDCODE from each device.
 * Chain is intact if all expected IDCODEs are read correctly.
 *
 * Algorithm: Navigate to Shift-IR, load IDCODE instruction for all
 * devices, then Shift-DR through all devices, comparing IDCODE values.
 *
 * Complexity: O(N * D) where N = chain bits, D = devices
 *
 * @param session  Test session with board model
 * @return         JTAG_OK if chain verified, error code otherwise
 */
int jtag_test_chain_integrity(JtagTestSession *session);

/**
 * Measure the total JTAG chain bit length by shifting a known pattern
 * and counting bit positions. Used when BSR lengths are unknown.
 *
 * Complexity: O(max_chain_length)
 *
 * @param session  Test session
 * @param length   Output: measured chain bit length
 * @return         JTAG_OK on success
 */
int jtag_test_measure_chain_length(JtagTestSession *session,
                                   uint16_t *length);

/* ==========================================================================
 * L5: Test Pattern Generation
 * ========================================================================== */

/**
 * Generate a test pattern vector set for interconnect testing.
 *
 * Walking-1: For N nets, generates N vectors, each with one net at '1',
 *            others at '0'. Detects shorts between any two nets.
 *            Complexity: O(N^2) for N nets with N vectors.
 *
 * Walking-0: Inverse of walking-1. N vectors, each with one net at '0'.
 *
 * Counting: ceil(log2(N)) vectors, binary counting pattern.
 *           Detects all single stuck-at faults and most shorts.
 *
 * @param pat_type    Pattern type to generate
 * @param num_nets    Number of nets to test
 * @param vectors     Output: generated vector array (caller allocates)
 * @param num_vectors Output: number of vectors generated
 * @param bit_width   Width per vector in uint32_t units
 * @return            JTAG_OK on success
 */
int jtag_test_generate_patterns(JtagPatternType pat_type,
                                uint16_t num_nets,
                                uint32_t *vectors,
                                uint16_t *num_vectors,
                                uint16_t bit_width);

/**
 * Compute the minimum number of vectors needed for a given pattern type.
 *
 * Walking-1: num_nets
 * Walking-0: num_nets
 * Counting:  ceil(log2(num_nets))
 * Checkerboard: 2
 *
 * @param pat_type  Pattern type
 * @param num_nets  Number of nets
 * @return          Minimum vector count
 */
uint16_t jtag_test_min_vectors(JtagPatternType pat_type, uint16_t num_nets);

/* ==========================================================================
 * L6: Board-Level Interconnect Test
 * ========================================================================== */

/**
 * Execute a full interconnect test on the board model.
 * Loads patterns via EXTEST, captures responses via SAMPLE, and
 * compares against expected values.
 *
 * @param session  Initialized test session
 * @return         JTAG_OK if all tests pass, error/fault code otherwise
 */
int jtag_test_interconnect(JtagTestSession *session);

/**
 * Apply a single test vector through EXTEST and capture the response.
 *
 * @param session       Test session
 * @param vector        Test vector (stimulus)
 * @param vec_width     Vector width in uint32_t words
 * @param response      Output: captured response vector
 * @param resp_width    Response buffer width in uint32_t words
 * @return              JTAG_OK on success
 */
int jtag_test_apply_vector(JtagTestSession *session,
                           const uint32_t *vector, uint16_t vec_width,
                           uint32_t *response, uint16_t resp_width);

/* ==========================================================================
 * L5: Fault Diagnosis
 * ========================================================================== */

/**
 * Compare actual response against expected and diagnose faults.
 * Builds a fault dictionary mapping failing vectors to net faults.
 *
 * @param session     Test session with expected/actual data
 * @param num_faults  Output: number of faults diagnosed
 * @return            JTAG_OK on success (faults found = success in diagnosis)
 */
int jtag_test_diagnose_faults(JtagTestSession *session,
                              uint16_t *num_faults);

/**
 * Build a fault dictionary from the board model.
 * For each possible single-net fault, precompute which test vectors
 * would detect it, enabling fast look-up during diagnosis.
 *
 * @param session  Test session
 * @return         JTAG_OK on success
 */
int jtag_test_build_fault_dictionary(JtagTestSession *session);

/**
 * Diagnose a specific failing net using the fault dictionary.
 *
 * @param session    Test session
 * @param net_id     Suspect net identifier
 * @param fault_rec  Output: detailed fault record
 * @return           JTAG_OK if fault diagnosed, error if no fault found
 */
int jtag_test_diagnose_net(JtagTestSession *session, uint16_t net_id,
                           JtagFaultRecord *fault_rec);

/* ==========================================================================
 * L7: Application-Specific Test Configurations
 * ========================================================================== */

/**
 * Configure test for automotive-grade requirements (AEC-Q100).
 * Sets stricter pass/fail thresholds per automotive reliability standards.
 *
 * @param session  Test session to configure
 */
void jtag_test_set_automotive_mode(JtagTestSession *session);

/**
 * Configure test for avionics requirements (DO-254).
 * Enables triple-voting and additional verification steps.
 *
 * @param session  Test session to configure
 */
void jtag_test_set_avionics_mode(JtagTestSession *session);

/* ==========================================================================
 * L5: Test Analysis & Optimization
 * ========================================================================== */

/** Compute theoretical fault coverage: C = 1 - 2^(-V).
 *  Reference: Bushnell & Agrawal, "Essentials of Electronic Testing", Sec 3.4 */
double jtag_compute_fault_coverage(uint16_t num_vectors);

/** Recommend optimal pattern type based on net count heuristic. */
JtagPatternType jtag_test_recommend_pattern(uint16_t num_nets);

/** Estimate total test time in milliseconds.
 *  @param tck_freq_hz      TCK frequency in Hz
 *  @param num_vectors      Number of test vectors
 *  @param ir_bits          Total IR bits in chain
 *  @param dr_bits          Total DR bits per scan
 *  @param overhead_cycles  Fixed overhead per vector (state transitions) */
double jtag_estimate_test_time(double tck_freq_hz, uint16_t num_vectors,
                               uint16_t ir_bits, uint16_t dr_bits,
                               uint16_t overhead_cycles);

#ifdef __cplusplus
}
#endif

#endif /* JTAG_TEST_H */
