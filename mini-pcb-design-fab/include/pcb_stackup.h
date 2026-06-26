/**
 * pcb_stackup.h — PCB Layer Stackup Design (L1 Definitions, L2 Concepts)
 *
 * Defines the multi-layer PCB stackup: dielectric materials, copper layers,
 * prepreg, core, solder mask, and silkscreen. The stackup is the physical
 * blueprint of the board cross-section.
 *
 * Reference: IPC-4101 Specification for Base Materials
 * Reference: IPC-4562 Metal Foil for Printed Board Applications
 * Reference: Johnson & Graham, "High-Speed Digital Design" (Ch. 5)
 *
 * Knowledge Levels:
 *   L1: Core definitions (LayerType, DielectricMaterial, CopperFoil, Stackup Layer)
 *   L2: Core concepts (impedance control, reference planes, coupling)
 *   L3: Mathematical structures (layer thickness summation, effective Dk)
 *   L4: Microstrip/Stripline impedance formulae (see pcb_impedance.h)
 */

#ifndef PCB_STACKUP_H
#define PCB_STACKUP_H

#include <stdint.h>
#include <stddef.h>

/* ── L1: Layer Type Classification ─────────────────────────────────────── */

/** PCB layer functional type.
 *  A stackup is a vertical sequence of these layers, symmetric about center
 *  for mechanical stability (warpage prevention). */
typedef enum {
    LAYER_SIGNAL         = 0,  /**< Signal routing (top/bottom/internal) */
    LAYER_POWER_PLANE    = 1,  /**< Dedicated power distribution plane */
    LAYER_GROUND_PLANE   = 2,  /**< Dedicated ground reference plane */
    LAYER_MIXED          = 3,  /**< Split plane (power + ground regions) */
    LAYER_DIELECTRIC     = 4,  /**< Insulating layer (core or prepreg) */
    LAYER_SOLDER_MASK    = 5,  /**< Solder mask coating (LPI or dry film) */
    LAYER_SILKSCREEN     = 6,  /**< Legend/component marking */
    LAYER_SURFACE_FINISH = 7,  /**< HASL/ENIG/OSP/Immersion Sn/Ag */
    LAYER_STIFFENER      = 8,  /**< Mechanical stiffener (polyimide/FR-4) */
    LAYER_ADHESIVE       = 9,  /**< Bonding film for flex/rigid-flex */
    LAYER_EMI_SHIELD     = 10  /**< Conductive shielding layer */
} LayerType;

/* ── L1: Dielectric Material Properties ────────────────────────────────── */

/** Dielectric material properties crucial for impedance and loss.
 *  Dk (relative permittivity εr) and Df (loss tangent tan δ) are
 *  frequency-dependent; values here are at 1 GHz unless noted. */
typedef struct {
    char    name[32];       /**< Material designation (e.g., "FR-4", "Rogers 4350B") */
    double  dk_1ghz;        /**< Relative permittivity εr at 1 GHz */
    double  dk_10ghz;       /**< Relative permittivity εr at 10 GHz */
    double  df_1ghz;        /**< Loss tangent tan δ at 1 GHz */
    double  df_10ghz;       /**< Loss tangent tan δ at 10 GHz */
    double  tg;             /**< Glass transition temperature in °C */
    double  td;             /**< Decomposition temperature in °C */
    double  ct_z;           /**< Z-axis CTE in ppm/°C (pre-Tg) */
    double  ct_xy;          /**< XY CTE in ppm/°C */
    double  thermal_cond;   /**< Thermal conductivity in W/(m·K) */
    double  dielectric_strength; /**< kV/mm */
    double  water_absorption;    /**< % weight gain after 24h immersion */
    int     is_halogen_free;     /**< RoHS compliance flag */
} DielectricMaterial;

/** Library of common PCB dielectric materials.
 *  Each entry contains documented values from manufacturer datasheets. */
typedef struct {
    DielectricMaterial *materials;
    size_t              count;
} DielectricLibrary;

/* ── L1: Copper Foil Properties ────────────────────────────────────────── */

/** Copper foil type (IPC-4562 classification).
 *  Electrodeposited (ED) vs Rolled-Annealed (RA) — RA preferred for flex. */
typedef enum {
    CU_FOIL_STD_ED       = 0,  /**< Standard electrodeposited, 1 oz */
    CU_FOIL_HTE_ED       = 1,  /**< High-temperature elongation ED */
    CU_FOIL_RTF          = 2,  /**< Reverse-treated foil (low profile) */
    CU_FOIL_RA           = 3,  /**< Rolled-annealed (flex apps) */
    CU_FOIL_VLP          = 4,  /**< Very low profile (< 2 μm roughness) */
    CU_FOIL_ULP          = 5,  /**< Ultra-low profile (high-speed digital) */
    CU_FOIL_HEAVY        = 6   /**< Heavy copper (≥ 3 oz, power electronics) */
} CopperFoilType;

/** Copper foil layer definition. */
typedef struct {
    CopperFoilType type;
    double weight_oz;      /**< Copper weight in oz/ft² (0.5, 1.0, 2.0, ...) */
    double thickness_mils; /**< Nominal thickness in mils (1 oz ≈ 1.37 mil) */
    double rms_roughness_um; /**< Surface roughness Rq in μm (affects loss) */
    double resistivity_uohm_cm; /**< Resistivity in μΩ·cm (1.7 for pure Cu) */
} CopperFoil;

/** Convert copper weight (oz/ft²) to thickness in mils.
 *  IPC-4562: 1 oz/ft² = 1.37 mil nominal thickness. */
static inline double copper_oz_to_mils(double weight_oz) {
    return weight_oz * 1.37;
}

/** Convert copper weight to thickness in microns. */
static inline double copper_oz_to_um(double weight_oz) {
    return weight_oz * 34.79;
}

/* ── L1: Single Stackup Layer ──────────────────────────────────────────── */

/** One layer in the PCB stackup.
 *  Layers are numbered from 1 (top) to N (bottom).
 *  Thickness includes copper plating for signal/plane layers. */
typedef struct {
    char      name[32];        /**< Layer name (e.g., "TOP", "GND1", "PWR2") */
    LayerType type;            /**< Functional layer type */
    double    thickness_mils;  /**< Physical thickness in mils */
    double    dk;              /**< Effective dielectric constant (for dielectrics) */
    double    df;              /**< Loss tangent (for dielectrics) */
    uint32_t  color;           /**< Gerber display color (RGB 24-bit) */
    int       is_signal;       /**< 1 if signals can be routed on this layer */
    int       is_plane;        /**< 1 if this is a power/ground plane */
} StackupLayer;

/* ── L2: Complete Stackup Definition ───────────────────────────────────── */

/** Maximum stackup layers supported by this library. */
#define PCB_MAX_LAYERS 64

/** Complete PCB stackup definition.
 *  The stackup is symmetric about the center for warpage control.
 *  Total thickness = sum of all layer thicknesses. */
typedef struct {
    StackupLayer layers[PCB_MAX_LAYERS];
    size_t       num_layers;           /**< Total number of layers (2-64) */
    char         description[128];     /**< Human-readable description */
    double       total_thickness_mils; /**< Calculated total thickness */
    int          impedance_controlled; /**< Is impedance specified? */
    double       target_impedance;     /**< Target characteristic impedance in Ω */
} PCBStackup;

/* ── L2: Stackup Construction ──────────────────────────────────────────── */

/** Initialize a new empty stackup. */
void stackup_init(PCBStackup *s);

/** Add a layer to the stackup at the specified position (1-indexed).
 *  Returns 0 on success, -1 if stackup is full or position invalid. */
int  stackup_add_layer(PCBStackup *s, const StackupLayer *layer, size_t position);

/** Recalculate total thickness after layer modifications.
 *  Must be called after every add/remove/change. */
void stackup_recalc_thickness(PCBStackup *s);

/** Get the effective dielectric constant between two signal layers
 *  separated by a power/ground plane sandwich.
 *  Uses series capacitance model for multiple dielectrics. */
double stackup_effective_dk(const PCBStackup *s, int layer_a, int layer_b);

/* ── L2: Standard Stackup Templates ────────────────────────────────────── */

/** Create a standard 2-layer stackup (no impedance control).
 *  Typical thickness: 62 mil (1.6 mm). Material: FR-4. */
int stackup_create_2layer(PCBStackup *s);

/** Create a standard 4-layer stackup (SIG/GND/PWR/SIG).
 *  Target: 62 mil total, impedance control on outer layers.
 *  Core: 40 mil FR-4, prepreg: 8 mil 2116 between L1-L2 and L3-L4. */
int stackup_create_4layer_standard(PCBStackup *s);

/** Create a 6-layer stackup (SIG/GND/SIG/PWR/GND/SIG).
 *  Good for dense mixed-signal designs.
 *  Target: 62 mil total. */
int stackup_create_6layer(PCBStackup *s);

/** Create a 4-layer controlled-impedance stackup for RF/high-speed.
 *  Thin dielectric between L1-L2 for narrow 50Ω traces.
 *  Typical: L1(1.4mil Cu)/8mil Rogers 4350B/L2(GND)/40mil FR-4/L3(PWR)/8mil FR-4/L4 */
int stackup_create_4layer_rf(PCBStackup *s);

/** Create 4-layer flex PCB stackup.
 *  Polyimide base, RA copper, coverlay instead of solder mask. */
int stackup_create_flex_4layer(PCBStackup *s);

/** Validate stackup against manufacturing constraints:
 *  - Symmetry check (warpage)
 *  - Minimum dielectric thickness per IPC-4101
 *  - Copper-to-dielectric ratio balance
 *  Returns number of warnings (0 = clean). */
int stackup_validate(const PCBStackup *s, char warnings[][128], size_t max_warnings);

/* ── L3: Dielectric Material Database ──────────────────────────────────── */

/** Initialize the dielectric material library with common materials. */
void dielectric_library_init(DielectricLibrary *lib);

/** Look up a material by name. Returns NULL if not found. */
const DielectricMaterial *dielectric_lookup(const DielectricLibrary *lib,
                                             const char *name);

/** Add a custom material to the library. Returns 0 on success. */
int dielectric_add(DielectricLibrary *lib, const DielectricMaterial *mat);

/** Free the dielectric library memory. */
void dielectric_library_free(DielectricLibrary *lib);

#endif /* PCB_STACKUP_H */
