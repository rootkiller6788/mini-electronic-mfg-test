/**
 * pcb_manufacturing.h — PCB Manufacturing Process & Tolerances (L1-L7)
 *
 * Manufacturing process parameters, tolerances, cost estimation,
 * and Design for Manufacturing (DFM) analysis.
 *
 * Reference: IPC-6012 Qualification and Performance Spec
 * Reference: IPC-A-600 Acceptability of Printed Boards
 * Reference: IPC-2221 Generic Standard, §4 (Materials), §5 (Mechanical)
 * Reference: Coombs, "Printed Circuits Handbook" (7th Ed, 2016)
 *
 * Knowledge Levels:
 *   L1: Manufacturing tolerance definitions
 *   L2: PCB fabrication process steps
 *   L5: DFM analysis algorithms
 *   L6: Cost estimation model
 *   L7: Application — prototype vs production comparison
 */

#ifndef PCB_MANUFACTURING_H
#define PCB_MANUFACTURING_H

#include "pcb_stackup.h"
#include "pcb_geometry.h"
#include <stdint.h>

/* ── L1: Manufacturing Tolerance Parameters ────────────────────────────── */

/** Comprehensive manufacturing tolerance specification.
 *  Values are typical for standard FR-4 fabrication (not advanced HDI). */
typedef struct {
    double trace_width_tol_mils;       /**< ± trace width tolerance (typical ±1 mil) */
    double trace_spacing_tol_mils;     /**< ± spacing tolerance */
    double drill_diameter_tol_mils;    /**< ± drill diameter tolerance */
    double drill_position_tol_mils;    /**< ± drill position accuracy */
    double hole_registration_tol_mils; /**< ± layer-to-layer registration */
    double board_thickness_tol_pct;    /**< ± thickness tolerance in % (typical ±10%) */
    double board_dimension_tol_mils;   /**< ± board outline tolerance */
    double solder_mask_reg_tol_mils;   /**< ± solder mask registration */
    double silkscreen_reg_tol_mils;    /**< ± silkscreen registration */
    double copper_plating_tol_pct;     /**< ± copper plating thickness tolerance */
    double impedance_tol_ohms;         /**< ± impedance tolerance (typ ±5Ω for 50Ω) */
    double min_annular_ring_mils;      /**< Minimum annular ring */
    double surface_finish_flatness_um;  /**< Surface finish flatness */
    double warp_twist_max_pct;         /**< Max warp & twist in % (typ 1.5%) */
} MfgTolerances;

/** Standard tolerance presets for different PCB classes. */
typedef enum {
    TOL_CLASS_STANDARD     = 0,  /**< Consumer/standard (lowest cost) */
    TOL_CLASS_PRECISION    = 1,  /**< Industrial precision */
    TOL_CLASS_HIGH_RELIAB  = 2,  /**< IPC Class 3 equivalent */
    TOL_CLASS_RF_MICROWAVE = 3   /**< Tightest tolerances for RF */
} ToleranceClass;

/**
 * Initialize manufacturing tolerances for a given class.
 */
void mfg_tolerances_init(MfgTolerances *tol, ToleranceClass tclass);

/* ── L1: Surface Finish Types ──────────────────────────────────────────── */

/** PCB surface finish types (plating on exposed copper). */
typedef enum {
    FINISH_HASL         = 0,  /**< Hot Air Solder Leveling (SnPb or Pb-free) */
    FINISH_ENIG         = 1,  /**< Electroless Nickel Immersion Gold */
    FINISH_ENEPIG       = 2,  /**< ENIG + Palladium (wire bonding capable) */
    FINISH_OSP          = 3,  /**< Organic Solderability Preservative */
    FINISH_IMMERSION_SN = 4,  /**< Immersion Tin (flat, Pb-free) */
    FINISH_IMMERSION_AG = 5,  /**< Immersion Silver */
    FINISH_HARD_GOLD    = 6,  /**< Electrolytic hard gold (edge connectors) */
    FINISH_SOFT_GOLD    = 7,  /**< Wire bonding gold (thin, pure) */
    FINISH_NONE         = 8   /**< Bare copper (prototype only, oxidizes) */
} SurfaceFinish;

/** Surface finish properties. */
typedef struct {
    SurfaceFinish type;
    char    name[32];
    double  thickness_uinch;     /**< Typical thickness in micro-inches */
    double  planarity_um;        /**< Flatness/planarity in μm */
    double  shelf_life_months;   /**< Solderability shelf life */
    int     is_pb_free;          /**< RoHS compliance */
    int     is_wire_bondable;    /**< Suitable for wire bonding */
    int     max_reflow_cycles;   /**< Number of reflow cycles before degradation */
    double  cost_factor;         /**< Relative cost (1.0 = HASL baseline) */
} SurfaceFinishSpec;

/** Get surface finish specification. */
const SurfaceFinishSpec *surface_finish_spec(SurfaceFinish finish);

/* ── L2: PCB Fabrication Process ───────────────────────────────────────── */

/**
 * PCB fabrication process step enumeration.
 * Standard subtractive process for rigid FR-4 boards.
 */
typedef enum {
    STEP_INNER_LAYER_IMAGE   = 0,  /**< Photoresist apply, expose, develop */
    STEP_INNER_LAYER_ETCH    = 1,  /**< Etch away unwanted copper */
    STEP_INNER_LAYER_AOI     = 2,  /**< Automated Optical Inspection */
    STEP_OXIDE_TREATMENT     = 3,  /**< Brown/black oxide for adhesion */
    STEP_LAYUP               = 4,  /**< Stack layers with prepreg between */
    STEP_LAMINATION          = 5,  /**< Heat + pressure to bond layers */
    STEP_DRILL               = 6,  /**< CNC drill through-holes + vias */
    STEP_DESMEAR             = 7,  /**< Remove drill smear (plasma or permanganate) */
    STEP_ELECTROLESS_CU      = 8,  /**< Deposit thin copper in holes */
    STEP_PLATE               = 9,  /**< Electrolytic copper plating */
    STEP_OUTER_LAYER_IMAGE   = 10, /**< Pattern outer layers */
    STEP_OUTER_LAYER_ETCH    = 11, /**< Etch outer layers */
    STEP_SOLDER_MASK         = 12, /**< Apply LPI solder mask */
    STEP_SURFACE_FINISH      = 13, /**< HASL/ENIG/OSP etc. */
    STEP_SILKSCREEN          = 14, /**< Legend print */
    STEP_ROUT                = 15, /**< CNC rout board outline */
    STEP_ELECTRICAL_TEST     = 16, /**< Flying probe or bed-of-nails test */
    STEP_FINAL_INSPECTION    = 17, /**< Visual inspection + AOI */
    STEP_PACK_SHIP           = 18  /**< Vacuum seal packaging */
} FabricationStep;

/** Description of a fabrication step with typical time. */
typedef struct {
    FabricationStep step;
    char    description[128];
    double  typical_time_hours;  /**< Processing time per panel */
    int     is_optional;         /**< 0 = always required, 1 = optional */
} FabStepInfo;

/** Complete fabrication recipe. */
#define FAB_MAX_STEPS 32

typedef struct {
    FabStepInfo steps[FAB_MAX_STEPS];
    size_t      num_steps;
    char        recipe_name[64];
    int         is_flex;         /**< 1 for flex/rigid-flex process */
    int         is_hdi;          /**< 1 if HDI (laser microvias) */
} FabricationRecipe;

/**
 * Get standard FR-4 multilayer fabrication recipe.
 */
void fab_recipe_standard_ml(FabricationRecipe *recipe);

/**
 * Get HDI fabrication recipe (laser microvias, sequential lamination).
 */
void fab_recipe_hdi(FabricationRecipe *recipe);

/* ── L5: DFM (Design for Manufacturing) Analysis ───────────────────────── */

/** DFM issue severity mapping. */
typedef enum {
    DFM_PASS       = 0,
    DFM_ADVISORY   = 1,  /**< May work but not optimal */
    DFM_RISK       = 2,  /**< Reduced yield expected */
    DFM_REJECT     = 3   /**< Will be rejected by fab */
} DFMSeverity;

/** A single DFM check result. */
typedef struct {
    char        check_name[64];
    DFMSeverity severity;
    char        message[256];
    double      measured_value;
    double      acceptable_min;
    double      acceptable_max;
    double      yield_impact_pct;  /**< Estimated yield loss if not fixed */
} DFMIssue;

/** DFM analysis report. */
#define DFM_MAX_ISSUES 256

typedef struct {
    DFMIssue issues[DFM_MAX_ISSUES];
    size_t   num_issues;
    double   estimated_yield_pct;  /**< First-pass yield estimate */
    int      all_pass;            /**< 1 if no REJECT issues */
} DFMReport;

/**
 * Run DFM analysis on a PCB design.
 * Checks: trace width, spacing, annular ring, aspect ratio,
 * copper balance, solder mask slivers, acid traps, etc.
 *
 * @param stackup PCB stackup definition
 * @param tolerances Manufacturing tolerances
 * @param report Output DFM report
 */
void dfm_analyze(const PCBStackup *stackup,
                 const MfgTolerances *tolerances,
                 DFMReport *report);

/**
 * Check for acid traps (acute angles in copper that trap etchant).
 * Angles < 90° between traces/pads can cause over-etching.
 *
 * @param num_violations Output: count of acid trap angles found
 * @return 0 if clean, >0 if issues found
 */
int dfm_check_acid_traps(const TraceSegment *traces, size_t num_traces,
                          double min_angle_deg);

/**
 * Check copper balance on each layer.
 * Copper density should be 30-70% per layer to prevent warpage.
 *
 * @param layer_copper_pct Output array of copper % per layer
 * @param num_layers Number of layers
 * @return 1 if all layers balanced, 0 otherwise
 */
int dfm_check_copper_balance(const double *layer_copper_pct,
                              size_t num_layers);

/**
 * Check for solder mask slivers (mask bridges too narrow).
 * Slivers < 4 mil can peel off during reflow.
 */
int dfm_check_mask_slivers(const Pad *pads, size_t num_pads,
                            double min_mask_bridge_mils);

/* ── L6: PCB Cost Estimation ───────────────────────────────────────────── */

/** Cost estimation parameters. */
typedef struct {
    double  board_area_inch2;        /**< Finished board area */
    int     num_layers;               /**< Layer count */
    double  copper_weight_oz;         /**< Outer layer copper weight */
    double  inner_copper_weight_oz;   /**< Inner layer copper weight */
    int     min_trace_space_mils;     /**< Minimum trace/space (determines technology) */
    double  min_drill_mils;           /**< Minimum drill diameter */
    int     num_different_drills;     /**< Number of different drill sizes */
    int     has_blind_buried_vias;    /**< 1 if HDI features present */
    int     has_impedance_control;    /**< 1 if controlled impedance */
    SurfaceFinish finish;             /**< Surface finish type */
    int     solder_mask_color;        /**< 0=green, 1=red, 2=blue, 3=black, 4=white */
    int     silkscreen_color;         /**< 0=white, 1=black, 2=yellow */
    int     quantity;                 /**< Order quantity */
    int     lead_time_days;           /**< Required lead time */
    int     is_prototype;             /**< 1 for quick-turn proto, 0 for production */
} PCBQuoteParams;

/** Cost breakdown estimate. */
typedef struct {
    double  tooling_nre;          /**< One-time tooling/setup cost */
    double  material_cost;        /**< Raw material (laminate, copper, chemicals) */
    double  labor_cost;           /**< Direct labor */
    double  surface_finish_cost;  /**< Finish-specific cost adder */
    double  electrical_test_cost; /**< E-test cost */
    double  expedite_fee;         /**< Rush fee */
    double  shipping_cost;        /**< Shipping estimate */
    double  total_cost;           /**< Total order cost */
    double  unit_cost;            /**< Per-board cost */
    double  setup_to_unit_ratio;  /**< NRE / (Qty × Unit) ratio */
} PCBCostEstimate;

/**
 * Estimate PCB fabrication cost using industry cost model.
 * Based on typical Chinese/Taiwan PCB fab pricing (2024 baseline).
 *
 * @param params Board specifications
 * @param estimate Output cost estimate
 * @return 0 on success, -1 on parameter error
 */
int pcb_cost_estimate(const PCBQuoteParams *params, PCBCostEstimate *estimate);

/**
 * Estimate lead time based on technology complexity.
 *
 * @param params Board spec
 * @return Lead time in business days
 */
int pcb_lead_time_estimate(const PCBQuoteParams *params);

/* ── L7: Production Metrics ────────────────────────────────────────────── */

/** Production run statistics. */
typedef struct {
    int     quantity_ordered;
    int     quantity_shipped;
    int     quantity_rejected;
    double  first_pass_yield_pct;
    double  final_yield_pct;
    double  dpmo;              /**< Defects per million opportunities */
    double  cpk_trace_width;   /**< Process capability Cpk for trace width */
    double  cpk_drill;         /**< Process capability Cpk for drill diameter */
    double  cpk_registration;  /**< Process capability Cpk for layer registration */
    double  cpk_impedance;     /**< Process capability Cpk for impedance */
} ProductionMetrics;

/**
 * Calculate process capability index Cpk.
 *
 * Cpk = min((USL - μ) / (3σ), (μ - LSL) / (3σ))
 *
 * Cpk ≥ 1.33 = capable, ≥ 1.67 = excellent (6σ).
 *
 * @param measurements Array of measurements
 * @param n Number of measurements
 * @param usl Upper specification limit
 * @param lsl Lower specification limit
 * @param mean Output: computed mean
 * @param stddev Output: computed standard deviation
 * @return Process capability index Cpk
 */
double process_capability_cpk(const double *measurements, size_t n,
                               double usl, double lsl,
                               double *mean, double *stddev);

/**
 * First-pass yield estimate from DPMO and number of opportunities.
 *
 * FPY = e^(-DPO)  where DPO = DPMO / 1,000,000
 *
 * @param dpmo Defects per million opportunities
 * @param num_opportunities Number of defect opportunities per board
 * @return First-pass yield as fraction (0.0-1.0)
 */
double first_pass_yield_from_dpmo(double dpmo, int num_opportunities);

#endif /* PCB_MANUFACTURING_H */
