/**
 * pcb_thermal.c — PCB Thermal Analysis
 *
 * Implements thermal calculations for PCB design: trace current capacity,
 * via thermal resistance, plane heat spreading, and junction temperature.
 *
 * Knowledge Levels:
 *   L3: Fourier heat equation, thermal resistance network
 *   L4: IPC-2152 trace current capacity (chart-based model)
 *   L5: Via thermal resistance, plane spreading resistance
 *   L6: Junction temperature estimation
 */

#include "pcb_thermal.h"
#include "pcb_stackup.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── L3: Natural Convection ─────────────────────────────────────────────── */

/**
 * Natural convection coefficient for a horizontal flat plate.
 *
 * Uses Churchill & Chu correlation for laminar natural convection:
 *
 * Nu_L = 0.54 · Ra_L^(1/4)  for 10^4 < Ra < 10^7 (top surface)
 * Nu_L = 0.27 · Ra_L^(1/4)  for bottom surface
 *
 * Where:
 *   Ra_L = g·β·ΔT·L³ / (ν·α)  (Rayleigh number)
 *   Nu_L = h·L / k             (Nusselt number)
 *   h    = Nu · k / L          (Convection coefficient)
 *
 * Simplified for air at ~25°C:
 *   h_top ≈ 1.32 · (ΔT/L)^(1/4)  W/(m²·°C)
 *   h_bot ≈ 0.59 · (ΔT/L)^(1/4)  W/(m²·°C)
 *
 * Reference: Incropera & DeWitt, "Fundamentals of Heat and Mass Transfer"
 */
double natural_convection_h(double delta_t_c, double length_m, int is_top) {
    if (delta_t_c <= 0.0 || length_m <= 0.0) return 0.0;

    /* Air properties at ~30°C film temperature */
    double k_air = 0.026;     /* W/(m·K) */
    double nu_air = 1.6e-5;   /* Kinematic viscosity (m²/s) */
    double alpha_air = 2.2e-5; /* Thermal diffusivity (m²/s) */
    double g = 9.81;          /* Gravity */
    double beta = 1.0 / 300.0; /* Thermal expansion coefficient (~1/T) */

    /* Rayleigh number */
    double ra = g * beta * delta_t_c * pow(length_m, 3.0) / (nu_air * alpha_air);

    /* Nusselt number */
    double nu;
    if (ra > 1e7) {
        /* Turbulent regime */
        double ra_pow = pow(ra, 1.0/3.0);
        nu = is_top ? 0.14 * ra_pow : 0.07 * ra_pow;
    } else if (ra > 1e4) {
        /* Laminar regime */
        double ra_pow = pow(ra, 0.25);
        nu = is_top ? 0.54 * ra_pow : 0.27 * ra_pow;
    } else {
        /* Conduction-dominated */
        nu = 2.0;
    }

    return nu * k_air / length_m;
}

/* ── L4: IPC-2152 Trace Current ─────────────────────────────────────────── */

/**
 * IPC-2152 trace current capacity.
 *
 * IPC-2152 replaces the simple IPC-2221 formula with chart-based data
 * that accounts for:
 *   - Cross-sectional area
 *   - Temperature rise
 *   - Internal vs external
 *   - Plane proximity (heat spreading into adjacent planes)
 *
 * The model uses a curve fit to IPC-2152 data:
 *
 * For external traces without plane proximity:
 *   I_ext = 0.048 · ΔT^0.44 · A^0.725    (same as IPC-2221 external)
 *
 * With plane proximity adjustment (for internal or plane-adjacent):
 *   Multiplier factor based on distance to plane.
 *   Closer plane → better heat spreading → higher current capacity.
 */
double ipc2152_trace_current(double width_mils, double copper_weight_oz,
                              double temp_rise_c, int is_internal,
                              double plane_proximity_mils) {
    if (width_mils <= 0.0 || copper_weight_oz <= 0.0 || temp_rise_c <= 0.0)
        return 0.0;

    double area = width_mils * copper_oz_to_mils(copper_weight_oz);
    double k = is_internal ? 0.024 : 0.048;

    double current = k * pow(temp_rise_c, 0.44) * pow(area, 0.725);

    /* Plane proximity adjustment (IPC-2152 data fit) */
    if (plane_proximity_mils > 0.0 && plane_proximity_mils < 500.0) {
        /* Closer plane = better cooling; up to 1.5x current for <10 mil spacing */
        double proximity_factor = 1.0 + 0.5 * exp(-plane_proximity_mils / 20.0);
        current *= proximity_factor;
    }

    return current;
}

/**
 * IPC-2152: required trace width for given current.
 *
 * Iterative Newton's method to invert ipc2152_trace_current.
 * Since the function is monotonic in width, convergence is fast.
 */
double ipc2152_trace_width_for_current(double current_a, double copper_weight_oz,
                                        double temp_rise_c, int is_internal,
                                        double plane_proximity_mils) {
    if (current_a <= 0.0 || copper_weight_oz <= 0.0 || temp_rise_c <= 0.0)
        return 0.0;

    double thickness = copper_oz_to_mils(copper_weight_oz);
    double k = is_internal ? 0.024 : 0.048;

    /* Analytical inverse (neglecting plane proximity for initial guess) */
    double area_needed = pow(current_a / (k * pow(temp_rise_c, 0.44)), 1.0/0.725);
    double width_guess = area_needed / thickness;

    /* Refine with Newton iterations if plane proximity is significant */
    if (plane_proximity_mils > 0.0 && plane_proximity_mils < 500.0) {
        for (int iter = 0; iter < 10; iter++) {
            double f = ipc2152_trace_current(width_guess, copper_weight_oz,
                                              temp_rise_c, is_internal,
                                              plane_proximity_mils) - current_a;
            if (fabs(f) < 0.001) break;

            /* Finite difference derivative */
            double dw = width_guess * 0.01 + 0.1;
            double f2 = ipc2152_trace_current(width_guess + dw, copper_weight_oz,
                                               temp_rise_c, is_internal,
                                               plane_proximity_mils) - current_a;
            double dfdw = (f2 - f) / dw;
            if (fabs(dfdw) < 1e-12) break;

            width_guess -= f / dfdw;
            if (width_guess < 1.0) width_guess = 1.0;
        }
    }

    return width_guess;
}

/* ── L5: Via Thermal Resistance ─────────────────────────────────────────── */

/**
 * Thermal resistance of a single plated via.
 *
 * Model: heat flows axially through the copper barrel.
 *
 * Rθ = t_board / (k_Cu · A_wall)
 *
 * Where:
 *   A_wall = π · d · t_wall  (cross-sectional area of plated wall)
 *   t_wall = plating thickness (typically 1.0 mil = 0.0254 mm)
 *   k_Cu = 385 W/(m·K)
 *
 * For a 10 mil drill via in 62 mil board with 1 mil plating:
 *   A_wall = π · 0.254mm · 0.0254mm = 0.0203 mm²
 *   Rθ = 1.57mm / (385 W/m·K · 2.03e-8 m²) = 201 °C/W
 */
double via_thermal_resistance(double drill_diameter_mils,
                               double plating_thickness_mils,
                               double board_thickness_mils) {
    if (drill_diameter_mils <= 0.0 || plating_thickness_mils <= 0.0 ||
        board_thickness_mils <= 0.0) return INFINITY;

    /* Convert to meters */
    double d_m = drill_diameter_mils * 2.54e-5;   /* mils → m */
    double tw_m = plating_thickness_mils * 2.54e-5;
    double t_m = board_thickness_mils * 2.54e-5;

    /* Cross-sectional area of via barrel wall */
    double a_wall = M_PI * d_m * tw_m;

    if (a_wall <= 0.0) return INFINITY;

    return t_m / (K_COPPER * a_wall);
}

/**
 * Effective thermal resistance of via array.
 *
 * Parallel combination with mutual heating correction:
 *
 * 1/Rθ_array = Σ(1/Rθ_i) · f_utilization
 *
 * f_utilization = 1 / (1 + 0.035 · log10(pitch/diameter))
 *   (Empirical mutual heating factor)
 */
double via_array_thermal_resistance(int num_vias, double via_pitch_mils,
                                     double single_via_rtheta) {
    if (num_vias <= 0 || single_via_rtheta <= 0.0 || via_pitch_mils <= 0.0)
        return single_via_rtheta;

    /* Ideal parallel: 1/n */
    double r_parallel = single_via_rtheta / (double)num_vias;

    /* Mutual heating correction */
    double utilization = 1.0 / (1.0 + 0.035 * log10(via_pitch_mils / 10.0));
    if (utilization > 1.0) utilization = 1.0;
    if (utilization < 0.5) utilization = 0.5;

    return r_parallel / utilization;
}

/**
 * Heat spreading area through PCB thickness.
 *
 * A_spread = (√A_source + 2·t·tan(θ))²   (for square source)
 *
 * For 45° spreading angle: tan(45°) = 1.
 */
double heat_spreading_area(double source_area_inch2, double thickness_mils,
                            double spreading_angle_deg) {
    if (source_area_inch2 <= 0.0 || thickness_mils <= 0.0) return source_area_inch2;

    double source_side = sqrt(source_area_inch2);
    double t_inch = thickness_mils / 1000.0;
    double tan_theta = tan(spreading_angle_deg * M_PI / 180.0);

    double spread_side = source_side + 2.0 * t_inch * tan_theta;
    return spread_side * spread_side;
}

/* ── L5: Board Temperature ──────────────────────────────────────────────── */

/**
 * Lumped thermal model: estimate board temperature.
 *
 * Thermal resistance network: sources → board → ambient.
 *
 * Board-to-ambient: Rθ_ba = 1 / (h · A · 2)  (both sides)
 * Board conduction: Rθ_cond = L / (k · A_copper · n_layers)
 *
 * ΔT = ΣP_i · (Rθ_ba || Rθ_cond)
 */
double board_temperature_estimate(const BoardThermalProfile *profile,
                                   const HeatSource *sources,
                                   size_t num_sources) {
    if (!profile || !sources || num_sources == 0)
        return profile ? profile->ambient_temp_c : 25.0;

    double total_power = 0.0;
    for (size_t i = 0; i < num_sources; i++) {
        total_power += sources[i].power_w;
    }

    /* Board area in m² */
    double area_m2 = profile->board_length_inch * profile->board_width_inch *
                     0.0254 * 0.0254;
    if (area_m2 <= 0.0) return profile->ambient_temp_c;

    /* Convection thermal resistance */
    double h = profile->convection_coeff;
    if (h <= 0.0) h = 10.0;  /* Default natural convection */
    double r_conv = 1.0 / (h * area_m2 * 2.0);  /* Both sides */

    /* Board conduction resistance (in-plane) */
    double total_cu_thickness = profile->board_thickness_mils *
                                 profile->copper_weight_oz *
                                 profile->num_copper_layers / 40.0;
    double r_cond = (profile->board_length_inch * 0.0254) /
                    (K_COPPER * profile->board_width_inch * 0.0254 *
                     total_cu_thickness * 2.54e-5 + 1e-10);

    /* Parallel combination */
    double r_total = (r_conv * r_cond) / (r_conv + r_cond);

    double delta_t = total_power * r_total;
    return profile->ambient_temp_c + delta_t;
}

/* ── L5: Plane Spreading Resistance ─────────────────────────────────────── */

/**
 * Radial spreading resistance in a copper plane.
 *
 * Rθ = ln(r2/r1) / (2π · k · t)
 *
 * where:
 *   r1 = equivalent radius of heat source
 *   r2 = effective radius of plane (limited by board size or adjacent sources)
 *   k  = thermal conductivity of copper (385 W/(m·K))
 *   t  = plane thickness
 *
 * Reference: Guenin, "The 45° Heat Spreading Angle"
 */
double plane_spreading_resistance(double heat_source_radius_inch,
                                   double plane_radius_inch,
                                   double plane_thickness_mils) {
    if (heat_source_radius_inch <= 0.0 || plane_radius_inch <= 0.0 ||
        plane_thickness_mils <= 0.0) return 0.0;

    if (plane_radius_inch <= heat_source_radius_inch) return 0.0;

    double t_m = plane_thickness_mils * 2.54e-5;  /* mils → m */

    return log(plane_radius_inch / heat_source_radius_inch) /
           (2.0 * M_PI * K_COPPER * t_m);
}

/* ── L6: Junction Temperature ───────────────────────────────────────────── */

/**
 * Junction temperature estimation.
 *
 * Tj = Ta + P · θja_effective
 *
 * θja_effective is inversely proportional to copper area connected
 * to the device thermal pad (JEDEC EIA/JESD51 standard).
 */
double junction_temperature(double ambient_temp_c, double power_w,
                             double theta_ja_standard,
                             double copper_area_inch2,
                             double reference_area_inch2) {
    if (reference_area_inch2 <= 0.0) reference_area_inch2 = 1.0;
    if (copper_area_inch2 <= 0.0) copper_area_inch2 = 0.01;

    double theta_eff = effective_theta_ja(theta_ja_standard,
                                           reference_area_inch2,
                                           copper_area_inch2, 0.35);
    return ambient_temp_c + power_w * theta_eff;
}

/**
 * Effective θja from copper area.
 *
 * θja_eff = θja_ref · (A_ref / A_actual)^k
 *
 * k ≈ 0.3-0.5 depending on board construction.
 * k = 0.35 for standard 4-layer FR-4 (2S2P per JEDEC).
 */
double effective_theta_ja(double theta_ja_ref, double ref_area,
                           double actual_area, double exponent) {
    if (ref_area <= 0.0 || actual_area <= 0.0) return theta_ja_ref;
    if (exponent <= 0.0) exponent = 0.35;

    return theta_ja_ref * pow(ref_area / actual_area, exponent);
}
