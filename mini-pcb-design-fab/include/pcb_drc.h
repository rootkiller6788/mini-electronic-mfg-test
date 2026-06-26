/**
 * pcb_drc.h — Design Rule Checking (L5 Algorithms, L6 Canonical Problems)
 *
 * Implements PCB design rule checking algorithms: clearance, creepage,
 * annular ring, min trace width, drill-to-copper, and netlist integrity.
 * Rules are based on IPC-2221 (Generic Standard) and IPC-6012 (Performance).
 *
 * Reference: IPC-2221 Generic Standard on Printed Board Design
 * Reference: IPC-6012 Qualification and Performance Spec for Rigid PCBs
 * Reference: IPC-2222 Sectional Design Standard for Rigid Organic PCBs
 *
 * Knowledge Levels:
 *   L1: DRCRule, DRCViolation definitions
 *   L2: Clearance vs creepage concept
 *   L5: Spatial search algorithms for DRC
 *   L6: Full board DRC pass/fail analysis
 */

#ifndef PCB_DRC_H
#define PCB_DRC_H

#include "pcb_geometry.h"
#include <stdint.h>

/* ── L1: DRC Rule Types ────────────────────────────────────────────────── */

/** IPC performance class (affects acceptability criteria). */
typedef enum {
    IPC_CLASS_1 = 0,  /**< General electronic products (consumer) */
    IPC_CLASS_2 = 1,  /**< Dedicated service (industrial, telecom) */
    IPC_CLASS_3 = 2,  /**< High reliability (aerospace, medical, military) */
    IPC_CLASS_3A = 3  /**< Advanced high reliability (space, implantable) */
} IPCClass;

/** Voltage-based clearance categories per IPC-2221 Table 6-2. */
typedef enum {
    VOLTAGE_B0 = 0,   /**< 0-15 V: internal conductors */
    VOLTAGE_B1 = 1,   /**< 0-15 V: external conductors, uncoated */
    VOLTAGE_B2 = 2,   /**< 16-30 V */
    VOLTAGE_B3 = 3,   /**< 31-50 V */
    VOLTAGE_B4 = 4,   /**< 51-100 V */
    VOLTAGE_A5 = 5,   /**< 101-150 V */
    VOLTAGE_A6 = 6,   /**< 151-250 V */
    VOLTAGE_A7 = 7    /**< 251-500 V */
} VoltageCategory;

/** Single design rule definition. */
typedef struct {
    char     name[64];         /**< Rule name (e.g., "Min trace width") */
    char     description[256]; /**< Human-readable description */
    double   min_value;        /**< Minimum allowed value (mils) */
    double   max_value;        /**< Maximum allowed value (mils, INF for no max) */
    double   preferred_value;  /**< Preferred/nominal value */
    IPCClass class_minimum;    /**< Minimum IPC class for this rule to apply */
    int      is_mandatory;     /**< 1 = hard error, 0 = warning */
} DRCRule;

/** DRC rule database — all rules for one design. */
#define DRC_MAX_RULES 128

typedef struct {
    DRCRule rules[DRC_MAX_RULES];
    size_t  num_rules;
    IPCClass board_class;
    double   max_voltage;      /**< Maximum board operating voltage in V */
} DRCRuleSet;

/* ── L1: DRC Violation ─────────────────────────────────────────────────── */

/** Severity of a DRC violation. */
typedef enum {
    DRC_OK       = 0,  /**< No violation */
    DRC_WARNING  = 1,  /**< Advisory (may be acceptable) */
    DRC_ERROR    = 2,  /**< Must be fixed for acceptable yield */
    DRC_CRITICAL = 3   /**< Catastrophic (board will not function) */
} DRCSeverity;

/** A single DRC violation record. */
typedef struct {
    char        rule_name[64];     /**< Violated rule name */
    DRCSeverity severity;
    Point2D     location;          /**< Violation location in mils */
    int32_t     layer;             /**< Layer where violation occurs */
    double      measured_value;    /**< Actual measured value */
    double      required_min;      /**< Required minimum */
    double      required_max;      /**< Required maximum */
    char        description[256];  /**< Detailed violation message */
    int32_t     element1_id;       /**< First involved element (pad/via/trace ID) */
    int32_t     element2_id;       /**< Second involved element (-1 if single element) */
} DRCViolation;

/** DRC report containing all violations. */
#define DRC_MAX_VIOLATIONS 4096

typedef struct {
    DRCViolation violations[DRC_MAX_VIOLATIONS];
    size_t       num_violations;
    size_t       num_warnings;
    size_t       num_errors;
    size_t       num_critical;
    int          passed;  /**< 1 if no errors/critical, 0 otherwise */
} DRCReport;

/* ── L1: Pre-defined IPC-2221 Rules ─────────────────────────────────────── */

/**
 * Initialize a DRC rule set with IPC-2221 default rules for a given class.
 * Populates standard rules: min trace width, min spacing, min annular ring,
 * drill-to-copper clearance, solder mask expansion, etc.
 *
 * @param rule_set Output rule set
 * @param board_class IPC Class 1, 2, or 3
 * @param max_voltage Maximum operating voltage
 */
void drc_init_ipc2221_rules(DRCRuleSet *rule_set, IPCClass board_class,
                             double max_voltage);

/**
 * Look up a rule by name. Returns NULL if not found.
 */
const DRCRule *drc_find_rule(const DRCRuleSet *rule_set, const char *name);

/**
 * Add or override a rule.
 */
int drc_set_rule(DRCRuleSet *rule_set, const DRCRule *rule);

/* ── L2: Clearance and Creepage ────────────────────────────────────────── */

/**
 * Required electrical clearance per IPC-2221 Table 6-2.
 *
 * For B1 (external, uncoated, 0-15V): 0.1 mm = 3.9 mil minimum.
 * Clearance increases with voltage and altitude.
 *
 * @param voltage Peak working voltage in V
 * @param is_external 1 for external conductors, 0 for internal
 * @param is_coated 1 for conformal coated, 0 for bare
 * @param altitude_m Altitude above sea level (0 = sea level)
 * @return Minimum clearance in mils
 */
double ipc2221_clearance(double voltage, int is_external, int is_coated,
                          double altitude_m);

/**
 * Required creepage distance (along surface) per IEC 60664.
 * Longer than clearance because tracking occurs along insulator surface.
 *
 * Creepage depends on Comparative Tracking Index (CTI) of the material.
 *
 * @param voltage_rms RMS working voltage
 * @param pollution_degree 1 (clean), 2 (normal), 3 (conductive dust)
 * @param cti Comparative Tracking Index (FR-4 ≈ 175-250)
 * @return Minimum creepage in mils
 */
double creepage_distance(double voltage_rms, int pollution_degree, double cti);

/* ── L5: DRC Check Algorithms ──────────────────────────────────────────── */

/**
 * Check minimum trace width across all trace segments.
 * Compares each segment's width against the minimum width rule.
 *
 * @param traces Array of trace segments
 * @param num_traces Number of traces
 * @param rule_set Rules to check against
 * @param report Output violation report (appends violations)
 */
void drc_check_trace_width(const TraceSegment *traces, size_t num_traces,
                            const DRCRuleSet *rule_set, DRCReport *report);

/**
 * Check pad-to-pad spacing (clearance between adjacent pads).
 * Uses sweep-line algorithm for O(n log n) performance.
 *
 * @param pads Array of pads
 * @param num_pads Number of pads
 * @param rule_set Rules
 * @param report Output report
 */
void drc_check_pad_spacing(const Pad *pads, size_t num_pads,
                            const DRCRuleSet *rule_set, DRCReport *report);

/**
 * Check trace-to-trace spacing.
 * Uses bounding box pre-filter, then exact distance calculation.
 *
 * @param traces Array of traces
 * @param num_traces Number of traces
 * @param rule_set Rules
 * @param report Output report
 */
void drc_check_trace_spacing(const TraceSegment *traces, size_t num_traces,
                              const DRCRuleSet *rule_set, DRCReport *report);

/**
 * Check via annular ring minimum requirement.
 * For Class 2: min 2 mil annular ring (pad - drill >= 4 mil diam).
 * For Class 3: min 4 mil annular ring.
 *
 * @param vias Array of vias
 * @param num_vias Number of vias
 * @param rule_set Rules
 * @param report Output report
 */
void drc_check_annular_ring(const Via *vias, size_t num_vias,
                             const DRCRuleSet *rule_set, DRCReport *report);

/**
 * Check drill-to-copper clearance (via to adjacent trace/pad).
 * Minimum depends on layer count and IPC class.
 *
 * @param vias Array of vias
 * @param num_vias Number of vias
 * @param traces Array of traces
 * @param num_traces Number of traces
 * @param pads Array of pads
 * @param num_pads Number of pads
 * @param rule_set Rules
 * @param report Output report
 */
void drc_check_drill_to_copper(const Via *vias, size_t num_vias,
                                const TraceSegment *traces, size_t num_traces,
                                const Pad *pads, size_t num_pads,
                                const DRCRuleSet *rule_set, DRCReport *report);

/**
 * Check that all nets in the netlist have at least two connected pads
 * (no floating stubs). Also detects single-pin nets.
 *
 * @param traces Traces segments
 * @param num_traces Number of traces
 * @param pads Pads
 * @param num_pads Number of pads
 * @param report Output report
 */
void drc_check_netlist_integrity(const TraceSegment *traces, size_t num_traces,
                                  const Pad *pads, size_t num_pads,
                                  DRCReport *report);

/**
 * Check solder mask expansion (mask opening vs pad size).
 * Standard: 2-4 mil expansion (mask opening larger than pad).
 *
 * @param pads Pads
 * @param num_pads Number of pads
 * @param mask_expansion_mils Expansion in mils
 * @param rule_set Rules
 * @param report Output report
 */
void drc_check_solder_mask(const Pad *pads, size_t num_pads,
                            double mask_expansion_mils,
                            const DRCRuleSet *rule_set, DRCReport *report);

/* ── L5: DRC Report Utilities ──────────────────────────────────────────── */

/** Initialize an empty DRC report. */
void drc_report_init(DRCReport *report);

/** Add a violation to the report if it exceeds thresholds. */
void drc_report_add(DRCReport *report, const DRCViolation *violation);

/** Print a human-readable DRC report summary. */
void drc_report_print(const DRCReport *report);

/** Sort violations by severity (critical first), then by layer. */
void drc_report_sort(DRCReport *report);

/** Count violations by rule name. Returns count. */
size_t drc_report_count_by_rule(const DRCReport *report, const char *rule_name);

#endif /* PCB_DRC_H */
