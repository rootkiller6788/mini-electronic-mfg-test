/**
 * smt_core.h — Core SMT Assembly Definitions and Process Model
 *
 * Part of mini-smt-assembly (Surface Mount Technology)
 * Module 19: mini-electronic-mfg-test
 *
 * Knowledge Coverage:
 *   L1 Definitions: SMD component types (chip, MELF, SOIC, QFP, BGA, LGA, QFN),
 *                   solder paste types, IPC classification (Class 1/2/3),
 *                   DPMO, DPU, yield, first-pass yield, assembly process flow
 *   L2 Core Concepts: SMT process sequence, solder joint formation stages,
 *                   process window, process capability
 *   L4 Fundamental Laws: Poisson yield model, binomial defect probability
 *
 * References:
 *   - IPC-A-610H, "Acceptability of Electronic Assemblies" (2020)
 *   - IPC-J-STD-001H, "Requirements for Soldered Electrical and
 *     Electronic Assemblies" (2020)
 *   - IPC-7351B, "Generic Requirements for Surface Mount Design and
 *     Land Pattern Standard" (2010)
 *   - C. F. Coombs, "Printed Circuits Handbook" (7th ed, 2016)
 *   - R. Prasad, "Surface Mount Technology: Principles and Practice" (1997)
 */

#ifndef SMT_CORE_H
#define SMT_CORE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L1: SMD Component Type Classification ──────────────────────────── */

/** Standard SMD package families per IPC-7351B */
typedef enum {
    SMD_PKG_CHIP = 0,        /* Resistor/capacitor chip: 0201, 0402, 0603, 0805, 1206 */
    SMD_PKG_MELF,            /* Metal electrode leadless face (cylindrical) */
    SMD_PKG_SOT,             /* Small Outline Transistor: SOT-23, SOT-223 */
    SMD_PKG_SOIC,            /* Small Outline IC: SOIC-8, SOIC-14, SOIC-16 */
    SMD_PKG_QFP,             /* Quad Flat Pack: TQFP-32, LQFP-144 */
    SMD_PKG_QFN,             /* Quad Flat No-lead: QFN-16, QFN-48 */
    SMD_PKG_BGA,             /* Ball Grid Array: BGA-64, BGA-256 */
    SMD_PKG_LGA,             /* Land Grid Array */
    SMD_PKG_PLCC,            /* Plastic Leaded Chip Carrier */
    SMD_PKG_TSOP,            /* Thin Small Outline Package */
    SMD_PKG_SSOP,            /* Shrink Small Outline Package */
    SMD_PKG_SO,              /* Small Outline (generic) */
    SMD_PKG_CSP,             /* Chip Scale Package */
    SMD_PKG_WLP,             /* Wafer-Level Package */
    SMD_PKG_COUNT
} SmdPackageType;

/** SMD component size classification for chip components */
typedef enum {
    CHIP_SIZE_01005 = 0,  /* 0.4 × 0.2 mm, smallest mainstream */
    CHIP_SIZE_0201,        /* 0.6 × 0.3 mm */
    CHIP_SIZE_0402,        /* 1.0 × 0.5 mm */
    CHIP_SIZE_0603,        /* 1.6 × 0.8 mm */
    CHIP_SIZE_0805,        /* 2.0 × 1.2 mm */
    CHIP_SIZE_1206,        /* 3.2 × 1.6 mm */
    CHIP_SIZE_1210,        /* 3.2 × 2.5 mm */
    CHIP_SIZE_1812,        /* 4.5 × 3.2 mm */
    CHIP_SIZE_2010,        /* 5.0 × 2.5 mm */
    CHIP_SIZE_2512,        /* 6.3 × 3.2 mm */
    CHIP_SIZE_COUNT
} SmdChipSize;

/** IPC product classification (L1 Definition) */
typedef enum {
    IPC_CLASS_1 = 1,  /* General Electronic Products: consumer goods */
    IPC_CLASS_2 = 2,  /* Dedicated Service Electronic Products: industrial */
    IPC_CLASS_3 = 3   /* High Performance / Harsh Environment: aerospace, medical, automotive safety */
} IpcClass;

/** Solder alloy type (L1 Definition) */
typedef enum {
    ALLOY_SN63PB37 = 0,    /* Sn63Pb37 eutectic (T_m = 183°C), legacy */
    ALLOY_SAC305,           /* Sn96.5Ag3.0Cu0.5 (T_m ≈ 217°C), mainstream lead-free */
    ALLOY_SN100C,           /* Sn99.3Cu0.7Ni+Ge (T_m ≈ 227°C), low-cost Pb-free */
    ALLOY_SN42BI58,         /* Sn42Bi58 (T_m = 138°C), low-temp */
    ALLOY_SAC387,           /* Sn95.5Ag3.8Cu0.7 (T_m ≈ 217°C) */
    ALLOY_SN10PB90,         /* Sn10Pb90 (T_m ≈ 268-302°C), high-temp */
    ALLOY_SAC405,           /* Sn95.5Ag4.0Cu0.5 (T_m ≈ 217°C) */
    ALLOY_INNOLOT,          /* SnAg3.8Cu0.7Bi3.0Sb1.4Ni0.2, high-rel Pb-free */
    ALLOY_COUNT
} SolderAlloyType;

/** Solder paste classification per J-STD-005 (L1 Definition) */
typedef enum {
    PASTE_TYPE_RO = 0,      /* Rosin-based, low activity */
    PASTE_TYPE_RMA,          /* Rosin Mildly Activated */
    PASTE_TYPE_RA,           /* Rosin Activated */
    PASTE_TYPE_NO_CLEAN,     /* No-clean flux */
    PASTE_TYPE_WATER_SOL,    /* Water-soluble / aqueous clean */
    PASTE_TYPE_COUNT
} SolderPasteType;

/** Solder paste powder size (IPC J-STD-005) */
typedef enum {
    POWDER_TYPE_1 = 0,  /* 150-75 µm, obsolete for SMT */
    POWDER_TYPE_2,       /* 75-45 µm */
    POWDER_TYPE_3,       /* 45-25 µm, most common for SMT */
    POWDER_TYPE_4,       /* 38-20 µm, fine-pitch */
    POWDER_TYPE_5,       /* 25-15 µm, ultra-fine pitch / 01005 */
    POWDER_TYPE_6,       /* 15-5 µm, advanced */
    POWDER_TYPE_COUNT
} SolderPowderType;

/* ─── L1: SMT Process Definitions ─────────────────────────────────── */

/** Assembly process flow stage (L2 Core Concept) */
typedef enum {
    SMT_STAGE_STENCIL_PRINT = 0,  /* Solder paste deposition */
    SMT_STAGE_SPI,                 /* Solder Paste Inspection */
    SMT_STAGE_PLACEMENT,           /* Component placement (pick-and-place) */
    SMT_STAGE_PRE_AOI,             /* Pre-reflow automated optical inspection */
    SMT_STAGE_REFLOW,             /* Reflow soldering */
    SMT_STAGE_POST_AOI,            /* Post-reflow AOI */
    SMT_STAGE_XRAY,                /* X-ray inspection (BGA/QFN) */
    SMT_STAGE_ICT,                 /* In-Circuit Test */
    SMT_STAGE_FCT,                 /* Functional Test */
    SMT_STAGE_CONFORMAL_COAT,      /* Protective coating */
    SMT_STAGE_COUNT
} SmtProcessStage;

/** SMT assembly line configuration */
typedef struct {
    char line_name[64];
    SmdChipSize min_chip_size;        /* Minimum chip size supported */
    SmdChipSize max_chip_size;
    uint32_t placement_speed_cph;     /* Components per hour */
    uint32_t feeder_capacity;         /* Number of 8mm feeder slots */
    uint32_t num_placement_heads;
    double placement_accuracy_um;     /* XY placement accuracy in µm (3-sigma) */
    double max_pcb_width_mm;
    double max_pcb_length_mm;
    double min_pcb_thickness_mm;
    double max_pcb_thickness_mm;
    bool supports_bga;
    bool supports_qfn;
    bool supports_01005;
    bool supports_dual_side;
} SmtLineConfig;

/** Single printed circuit board assembly record */
typedef struct {
    char board_pn[64];               /* Board part number */
    char board_rev[8];               /* Revision */
    uint32_t num_components;          /* Total component count */
    uint32_t num_unique_pns;          /* Unique part numbers */
    uint32_t num_solder_joints;       /* Total solder joint count */
    IpcClass ipc_class;
    double pcb_width_mm;
    double pcb_length_mm;
    double pcb_thickness_mm;
    uint32_t num_layers;
    bool double_sided;
    double copper_weight_oz;          /* Outer layer copper weight */
    char surface_finish[32];          /* e.g., "ENIG", "HASL", "OSP", "ImAg" */
} SmtBoardSpec;

/** SMT process run statistics (L1) */
typedef struct {
    uint32_t boards_processed;
    uint32_t boards_passed;
    uint32_t boards_failed;
    uint32_t total_components_placed;
    uint32_t total_defects;
    double first_pass_yield;          /* FPY = boards_passed / boards_processed */
    double dpmo;                       /* Defects Per Million Opportunities */
    double dpu;                        /* Defects Per Unit */
    double throughput_cph;             /* Actual throughput in components/hour */
    double line_uptime_pct;            /* Percentage of time line was running */
} SmtRunStats;

/** Defect opportunity counter (L1) */
typedef struct {
    uint32_t solder_joint_opportunities;
    uint32_t paste_print_opportunities;
    uint32_t placement_opportunities;
    uint32_t reflow_opportunities;
} SmtDefectOpportunities;

/* ─── L2: Process Window ───────────────────────────────────────────── */

/** Process window definition */
typedef struct {
    double target;          /* Nominal target value */
    double lower_limit;     /* Lower spec or control limit */
    double upper_limit;     /* Upper spec or control limit */
    double estimated_sigma; /* Process standard deviation */
} SmtProcessWindow;

/* ─── API Declarations ──────────────────────────────────────────────── */

/**
 * Compute Defects Per Million Opportunities (DPMO).
 * DPMO = (num_defects / num_opportunities) * 1,000,000
 * Reference: Six Sigma methodology (Motorola, 1986).
 *
 * Complexity: O(1)
 */
double smt_compute_dpmo(uint32_t num_defects, uint32_t num_opportunities);

/**
 * Compute Defects Per Unit (DPU).
 * DPU = total_defects / total_units
 * Reference: Six Sigma / Lean Manufacturing.
 *
 * Complexity: O(1)
 */
double smt_compute_dpu(uint32_t total_defects, uint32_t total_units);

/**
 * Compute First Pass Yield (FPY).
 * FPY = units_passed / units_processed (excludes rework)
 * Reference: IPC-7912, "DPMO and Manufacturing Yield" (2004).
 *
 * Complexity: O(1)
 */
double smt_compute_fpy(uint32_t units_passed, uint32_t units_processed);

/**
 * Convert DPMO to Sigma level (assuming 1.5-sigma shift).
 * Uses inverse normal CDF via rational approximation.
 * Reference: Pyzdek & Keller, "The Six Sigma Handbook" (5th ed, 2018).
 *
 * Formula: Sigma_level = Φ⁻¹(1 - DPMO/1e6) + 1.5
 * where Φ⁻¹ is the standard normal quantile.
 *
 * Complexity: O(1) with iterative refinement.
 */
double smt_dpmo_to_sigma(double dpmo);

/**
 * Estimate solder joint count from board and component data.
 * Joints = sum(leads_per_component_i) across all components.
 * Estimates pad count from package type when exact count unavailable.
 * Reference: IPC-7351B land pattern guidelines.
 *
 * Complexity: O(1) for estimate, O(n) for exact count.
 */
uint32_t smt_estimate_joint_count(const SmdPackageType *pkg_types,
                                  const uint32_t *pkg_counts,
                                  size_t num_pkg_types);

/**
 * Calculate the SMT process yield using the Poisson model.
 * Y = exp(-DPU) where DPU = total_defects / total_units.
 * Clopper-Pearson exact binomial for low DPMO.
 * Reference: W. J. McClean, "SMT Assembly Defect Analysis" (2000).
 *
 * Complexity: O(1)
 */
double smt_poisson_yield(double dpu);

/**
 * Compute roll throughput yield for an N-stage SMT process.
 * RTY = ∏_i Y_i where Y_i is yield at stage i.
 * Reference: Six Sigma, "Rolled Throughput Yield" definition.
 *
 * Complexity: O(n) where n = number of stages.
 */
double smt_roll_throughput_yield(const double *stage_yields, size_t num_stages);

/**
 * Compute process capability index Cp.
 * Cp = (USL - LSL) / (6 * σ) where σ is short-term std dev.
 * Reference: Kane (1986), "Process Capability Indices".
 *
 * Complexity: O(1)
 */
double smt_process_cp(const SmtProcessWindow *window);

/**
 * Compute process capability index Cpk.
 * Cpk = min((USL - μ)/(3σ), (μ - LSL)/(3σ))
 * Reference: Kane (1986); Pearn & Kotz (2006).
 *
 * Complexity: O(1)
 */
double smt_process_cpk(const SmtProcessWindow *window, double process_mean);

/**
 * Compute minimum sample size for process capability study.
 * n = (Z_α/2 * σ / E)^2 where E is the desired margin of error.
 * Minimum 30 per conventional SPC practice.
 * Reference: Montgomery, "Introduction to Statistical Quality
 * Control" (8th ed, 2020).
 *
 * Complexity: O(1)
 */
size_t smt_capability_sample_size(double sigma, double margin,
                                   double confidence);

/**
 * Estimate raw board cost given board specs (PCB fab + assembly).
 * Uses IPC-2221-based area cost model for fabrication and
 * component-cost-per-lead model for assembly.
 * Reference: C. F. Coombs, "Printed Circuits Handbook" §28.
 *
 * Complexity: O(1)
 */
double smt_estimate_board_cost(const SmtBoardSpec *board,
                                uint32_t num_components);

/**
 * Compute solder joint reliability factor per IPC-9701.
 * Accounts for CTE mismatch, temperature cycling range, and alloy.
 * Reference: IPC-9701A, "Performance Test Methods for Solder Attachments".
 *
 * Complexity: O(1)
 */
double smt_joint_reliability_factor(double cte_pcb, double cte_component,
                                     double delta_temp, SolderAlloyType alloy);

#endif /* SMT_CORE_H */
