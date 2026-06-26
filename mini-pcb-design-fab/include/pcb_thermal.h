/**
 * pcb_thermal.h — PCB Thermal Management (L3 Math, L5-L6 Problems)
 *
 * Thermal analysis for PCB design: trace current capacity, via thermal
 * resistance, plane heat spreading, and junction temperature estimation.
 *
 * Reference: IPC-2152 Standard for Determining Current-Carrying Capacity
 *   in Printed Board Design (replaces IPC-2221 conductor sizing)
 * Reference: IPC-2221, §6.2 (Conductor Current-Carrying Capacity)
 * Reference: Guenin, "Thermal Calculations for Multi-Chip Modules" (2002)
 * Reference: Lee, "Thermal Design of Electronic Equipment" (Ch. 1-5)
 *
 * Knowledge Levels:
 *   L1: ThermalResistance, HeatSource definitions
 *   L2: Heat transfer modes (conduction, convection, radiation)
 *   L3: Fourier heat equation, thermal resistance network model
 *   L4: IPC-2152 trace current capacity
 *   L5: Via thermal resistance calculation
 *   L6: Junction temperature estimation for power devices
 */

#ifndef PCB_THERMAL_H
#define PCB_THERMAL_H

#include <stdint.h>
#include <math.h>

/* ── L2: Heat Transfer Fundamentals ─────────────────────────────────────── */

/**
 * Thermal resistance (θ or Rθ) in °C/W.
 * Analogous to electrical resistance: ΔT = P · θ.
 */
typedef struct {
    double theta_jc;  /**< Junction-to-case thermal resistance (°C/W) */
    double theta_cs;  /**< Case-to-sink (interface) thermal resistance */
    double theta_sa;  /**< Sink-to-ambient thermal resistance */
    double theta_ja;  /**< Junction-to-ambient (total) = θjc + θcs + θsa */
    double theta_jb;  /**< Junction-to-board thermal resistance */
} ThermalResistance;

/** Heat source definition — a component or trace segment generating heat. */
typedef struct {
    char    name[32];          /**< Component designation */
    double  power_w;           /**< Power dissipation in watts */
    double  junction_temp_max; /**< Max allowed junction temperature (°C) */
    double  area_inch2;        /**< Footprint/contact area in square inches */
    ThermalResistance theta;   /**< Thermal resistance path */
} HeatSource;

/** Thermal conductivity of common PCB materials (W/(m·K)). */
#define K_FR4             0.25   /**< FR-4 (standard): poor conductor */
#define K_FR4_HIGH_TG     0.35   /**< FR-4 high-Tg: slightly better */
#define K_COPPER          385.0  /**< Pure copper: excellent conductor */
#define K_ALUMINUM        205.0  /**< Aluminum (metal-core PCB) */
#define K_ROGERS_4350B    0.69   /**< Rogers 4350B (ceramic-filled) */
#define K_POLYIMIDE       0.12   /**< Polyimide (flex PCB) */
#define K_ALUMINA         24.0   /**< Alumina (Al2O3) substrate */
#define K_AIN             170.0  /**< Aluminum nitride (high-power LED) */
#define K_SOLDER_MASK     0.20   /**< LPI solder mask */
#define K_SILICON         124.0  /**< Silicon die */
#define K_AIR_STILL       0.026  /**< Still air (convection boundary) */
#define K_AIR_FORCED      0.05   /**< Forced air (fan-cooled boundary) */

/* ── L1: Board Thermal Profile ─────────────────────────────────────────── */

/** Thermal profile for a rectangular board region. */
typedef struct {
    double  board_length_inch;   /**< Board X dimension */
    double  board_width_inch;    /**< Board Y dimension */
    double  board_thickness_mils; /**< Board total thickness */
    double  ambient_temp_c;      /**< Ambient temperature (°C) */
    double  max_board_temp_c;    /**< Maximum allowed board temperature */
    int     num_copper_layers;   /**< Number of copper layers for spreading */
    double  copper_weight_oz;    /**< Average copper weight per layer */
    double  convection_coeff;    /**< Heat transfer coefficient (W/(m²·°C))
                                      Natural: 5-25, Forced: 25-250 */
} BoardThermalProfile;

/**
 * Estimate natural convection coefficient for a horizontal PCB.
 * Uses empirical correlation for flat plate.
 *
 * h ≈ 1.32 · (ΔT / L)^(1/4)  for upper surface (horizontal, heated side up)
 * h ≈ 0.59 · (ΔT / L)^(1/4)  for lower surface
 *
 * @param delta_t_c Temperature rise above ambient
 * @param length_m Characteristic length in meters
 * @param is_top 1 for top surface, 0 for bottom
 * @return Convection coefficient in W/(m²·°C)
 */
double natural_convection_h(double delta_t_c, double length_m, int is_top);

/* ── L4: IPC-2152 Trace Current Capacity ────────────────────────────────── */

/**
 * Calculate trace current-carrying capacity per IPC-2152.
 * IPC-2152 uses charts rather than the simple IPC-2221 formula,
 * providing more accurate results considering plane proximity.
 *
 * The relationship: I = f(A_cross_section, ΔT, layer_position)
 *
 * @param width_mils Trace width
 * @param copper_weight_oz Copper weight (1.0 = 1 oz/ft²)
 * @param temp_rise_c Allowed temperature rise (°C)
 * @param is_internal 1 for internal layer, 0 for external
 * @param plane_proximity_mils Distance to nearest plane (0 if none)
 * @return Current capacity in amperes
 */
double ipc2152_trace_current(double width_mils, double copper_weight_oz,
                              double temp_rise_c, int is_internal,
                              double plane_proximity_mils);

/**
 * Calculate required trace width for a given current, per IPC-2152.
 * Iterative inverse of ipc2152_trace_current.
 *
 * @param current_a Required current in amperes
 * @param copper_weight_oz Copper weight
 * @param temp_rise_c Allowed temperature rise
 * @param is_internal 1 for internal layer
 * @param plane_proximity_mils Distance to nearest plane
 * @return Required trace width in mils
 */
double ipc2152_trace_width_for_current(double current_a, double copper_weight_oz,
                                        double temp_rise_c, int is_internal,
                                        double plane_proximity_mils);

/* ── L5: Via Thermal ───────────────────────────────────────────────────── */

/**
 * Thermal resistance of a single plated through-hole via.
 *
 * Rθ_via = (t_board) / (k_copper · A_wall)
 *
 * where A_wall = π · d_drill · t_wall (plating wall cross-section).
 *
 * @param drill_diameter_mils Drill diameter
 * @param plating_thickness_mils Plating thickness (typically 1 mil)
 * @param board_thickness_mils Board thickness
 * @return Thermal resistance in °C/W
 */
double via_thermal_resistance(double drill_diameter_mils,
                               double plating_thickness_mils,
                               double board_thickness_mils);

/**
 * Effective thermal resistance of an array of parallel thermal vias.
 *
 * Rθ_array = Rθ_single / N · f(N)  where f(N) accounts for mutual heating.
 *
 * @param num_vias Number of vias in array
 * @param via_pitch_mils Center-to-center via spacing
 * @param single_via_rtheta Thermal resistance of one via
 * @return Effective array thermal resistance in °C/W
 */
double via_array_thermal_resistance(int num_vias, double via_pitch_mils,
                                     double single_via_rtheta);

/**
 * Heat spreading angle through PCB thickness.
 * For FR-4: ~45° spreading angle from heat source.
 * Effective heat spread area at opposite side:
 *   A_spread = (source_side + 2·t·tan(θ))²
 *
 * @param source_area_inch2 Heat source area
 * @param thickness_mils Board thickness
 * @param spreading_angle_deg Spreading angle (typically 45°)
 * @return Effective heat spreading area in inch²
 */
double heat_spreading_area(double source_area_inch2, double thickness_mils,
                            double spreading_angle_deg);

/* ── L5: Board-Level Thermal Analysis ──────────────────────────────────── */

/**
 * Estimate board temperature rise above ambient using lumped thermal model.
 *
 * ΔT = Σ(P_i) · (θ_board_convection || θ_board_conduction)
 *
 * @param profile Board thermal profile
 * @param sources Array of heat sources
 * @param num_sources Number of sources
 * @return Estimated board temperature in °C
 */
double board_temperature_estimate(const BoardThermalProfile *profile,
                                   const HeatSource *sources,
                                   size_t num_sources);

/**
 * Plane spreading resistance: the radial thermal resistance of a copper
 * plane from a point heat source.
 *
 * R_spread = ln(r2/r1) / (2π · k · t)
 *
 * where r1 = heat source radius, r2 = effective thermal radius,
 * k = copper thermal conductivity, t = plane thickness.
 *
 * @param heat_source_radius_inch Heat source equivalent radius
 * @param plane_radius_inch Effective plane radius
 * @param plane_thickness_mils Copper plane thickness
 * @return Spreading resistance in °C/W
 */
double plane_spreading_resistance(double heat_source_radius_inch,
                                   double plane_radius_inch,
                                   double plane_thickness_mils);

/* ── L6: Junction Temperature ──────────────────────────────────────────── */

/**
 * Calculate semiconductor junction temperature.
 *
 * Tj = Ta + Σ(P_i) · θ_ja_effective
 *
 * Where θ_ja_effective accounts for PCB copper area (JEDEC standard test
 * boards use specific copper areas; the effective θja decreases with
 * increasing copper area connected to the thermal pad).
 *
 * @param ambient_temp_c Ambient temperature (°C)
 * @param power_w Total power dissipation (W)
 * @param theta_ja_standard Standard θja from datasheet (e.g., on JEDEC 2S2P board)
 * @param copper_area_inch2 Actual copper area connected to thermal pad
 * @param reference_area_inch2 JEDEC reference board area (typically 1.0 in²)
 * @return Junction temperature in °C
 */
double junction_temperature(double ambient_temp_c, double power_w,
                             double theta_ja_standard,
                             double copper_area_inch2,
                             double reference_area_inch2);

/**
 * Estimate θja improvement from additional copper area.
 *
 * θja_effective = θja_ref · (A_ref / A_actual)^k    where k ≈ 0.3-0.5
 *
 * @param theta_ja_ref Reference θja from datasheet
 * @param ref_area Reference copper area
 * @param actual_area Actual copper area
 * @param exponent Empirical exponent (0.35 is typical for FR-4)
 * @return Effective θja
 */
double effective_theta_ja(double theta_ja_ref, double ref_area,
                           double actual_area, double exponent);

/**
 * Maximum allowed power dissipation for a semiconductor at given conditions.
 *
 * Pmax = (Tj_max - Ta) / θja_effective
 *
 * @param tj_max_c Maximum junction temperature (°C)
 * @param ambient_c Ambient temperature
 * @param theta_ja_effective Effective θja
 * @return Maximum power dissipation in W
 */
static inline double max_power_dissipation(double tj_max_c, double ambient_c,
                                            double theta_ja_effective) {
    if (theta_ja_effective <= 0.0) return INFINITY;
    return (tj_max_c - ambient_c) / theta_ja_effective;
}

#endif /* PCB_THERMAL_H */
