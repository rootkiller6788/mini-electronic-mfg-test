/**
 * halt_hass.c — HALT / HASS Testing and Stress Screening
 *
 * Implements L2 (Core Concepts: HALT, HASS, stress margins),
 * L6 (Canonical Problems: HALT profile design, step stress analysis),
 * L7 (Applications: production screening, automotive qualification).
 *
 * HALT (Highly Accelerated Life Test) discovers design weaknesses by
 * applying stresses beyond specifications to force failures.
 * HASS (Highly Accelerated Stress Screen) screens production units
 * using stresses derived from HALT results.
 *
 * References:
 *   - Hobbs, G.K. (2000). "Accelerated Reliability Engineering:
 *     HALT and HASS." Wiley.
 *   - McLean, H.W. (2009). "HALT, HASS, and HASA Explained:
 *     Accelerated Reliability Techniques." ASQ Quality Press.
 *   - JEDEC JESD22-A105C, "Power and Temperature Cycling"
 *   - IPC-9592A, "Requirements for Power Conversion Devices"
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ─── HALT/HASS Data Structures ──────────────────────────────────────── */

/** Stress types used in HALT/HASS */
typedef enum {
    HALT_STRESS_COLD_STEP = 0,
    HALT_STRESS_HOT_STEP,
    HALT_STRESS_RAPID_THERMAL,
    HALT_STRESS_VIBRATION,
    HALT_STRESS_COMBINED,
    HALT_STRESS_COUNT
} halt_stress_t;

/** A single step in a HALT test */
typedef struct {
    halt_stress_t stress_type;
    double level;           /* Stress level (e.g., temperature in °C, Grms) */
    double duration;        /* Dwell time at this level [minutes] */
    int    failure_occurred; /* 1 if failure detected at this step */
    const char *failure_mode; /* e.g., "Solder joint crack" */
} halt_step_t;

/** HALT test profile */
typedef struct {
    halt_step_t *steps;      /* Array of test steps */
    size_t n_steps;          /* Number of steps */
    double cold_limit;       /* Cold operational limit [°C] */
    double hot_limit;        /* Hot operational limit [°C] */
    double cold_destruct;    /* Cold destruct limit [°C] */
    double hot_destruct;     /* Hot destruct limit [°C] */
    double vibration_limit;  /* Vibration operational limit [Grms] */
    double vibration_destruct; /* Vibration destruct limit [Grms] */
    double thermal_ramp_rate;/* Max thermal ramp rate [°C/min] */
} halt_profile_t;

/** HASS screening profile (derived from HALT) */
typedef struct {
    double cold_screen;      /* Cold screening temperature [°C] */
    double hot_screen;       /* Hot screening temperature [°C] */
    double vibration_screen; /* Screening vibration level [Grms] */
    double dwell_time_cold;  /* Cold dwell [minutes] */
    double dwell_time_hot;   /* Hot dwell [minutes] */
    int    n_cycles;         /* Number of thermal cycles */
    double ramp_rate;        /* Thermal ramp rate [°C/min] */
    double precipitation_screen; /* Fraction of precipice typically 0.6-0.8 */
    double detection_screen; /* Fraction of destruct typically 0.4-0.6 */
} hass_profile_t;

/* ========================================================================
 * L2: HALT — Highly Accelerated Life Test
 * ========================================================================
 *
 * HALT is a design verification process that applies step-stress
 * testing to find the operational and destruct limits of a product.
 * Unlike traditional ALT (which estimates life), HALT discovers
 * design weaknesses by stressing BEYOND specifications.
 *
 * Key principles:
 *   1. Step stress: gradually increase stress until failure
 *   2. Beyond spec: test far beyond the specification limits
 *   3. Combined environments: temperature + vibration simultaneously
 *   4. Root cause: every failure must be analyzed and fixed
 *
 * HALT delivers:
 *   - Operating limits (where the product stops meeting spec)
 *   - Destruct limits (where the product is physically destroyed)
 *   - Design margin = (destruct limit - operating limit)
 */

/*
 * Compute operational margin as a percentage:
 *
 *   Margin = (OpLimit - SpecLimit) / SpecLimit × 100%
 *
 * Positive margin means the product operates beyond its specification.
 * A margin of 50% means the product can handle stress 50% above spec.
 *
 * Design margin is the fundamental HALT metric. High margin (>50%)
 * indicates robust design; low margin (<20%) indicates a design
 * near its limits that is vulnerable to manufacturing variation.
 */
double halt_operational_margin(double op_limit, double spec_limit)
{
    if (spec_limit <= 0.0) return NAN;
    return 100.0 * (op_limit - spec_limit) / spec_limit;
}

/*
 * Compute destruct margin:
 *
 *   Margin = DestructLimit - OpLimit
 *
 * This is the "safety band" between where the product stops meeting
 * spec and where it is physically destroyed. Large destruct margin
 * allows aggressive HASS screening without damaging good units.
 *
 * For temperature: typically 20-40°C margin for well-designed electronics.
 * For vibration: typically 5-10 Grms margin.
 */
double halt_destruct_margin(double destruct_limit, double op_limit)
{
    return destruct_limit - op_limit;
}

/*
 * HASS precipitation screen level (from HALT results):
 *
 *   Screen = OpLimit - Precipitation · (OpLimit - SpecLimit)
 *
 * or equivalently:
 *   Screen = OpLimit + DestructMargin × (1 - PrecipitationFraction)
 *
 * The precipitation screen is the upper HASS level. It must be
 * high enough to precipitate latent defects but low enough to
 * not consume significant fatigue life of good units.
 *
 * Typical precipitation fraction: 0.6 to 0.8 of the distance
 * from operating limit to destruct limit.
 *
 * Hobbs (2000) recommends setting precipitation at 80% of the
 * destruct margin for temperature and 50% for vibration.
 */
double hass_precipitation_screen(double op_limit, double destruct_limit,
                                  double precipitation_fraction)
{
    if (precipitation_fraction < 0.0 || precipitation_fraction > 1.0)
        return NAN;
    double margin = destruct_limit - op_limit;
    return op_limit + margin * (1.0 - precipitation_fraction);
}

/*
 * HASS detection screen level:
 *
 *   Screen = OpLimit - DetectionFraction · (OpLimit - SpecLimit)
 *
 * The detection screen is the lower HASS level. During HASS cycling,
 * the product alternates between precipitation (upper) and detection
 * (lower) screens. The detection screen is set near (but typically
 * beyond) the specification limit so that failures manifest as
 * functional failures.
 *
 * Typical detection fraction: 0.4 to 0.6.
 */
double hass_detection_screen(double op_limit, double spec_limit,
                              double detection_fraction)
{
    if (detection_fraction < 0.0 || detection_fraction > 1.0)
        return NAN;
    double range = op_limit - spec_limit;
    return op_limit - detection_fraction * range;
}

/*
 * Fatigue damage accumulated during HASS screening (Miner's rule):
 *
 *   D = n_cycles / N_f(ΔT_screen)
 *
 * where N_f(ΔT) is the Coffin-Manson fatigue life at ΔT.
 *
 * The goal is D ≪ 1 for a good unit (negligible fatigue damage).
 * Typically, D < 0.01 is targeted (≤1% of fatigue life consumed).
 *
 * Using Coffin-Manson:
 *   N_f(ΔT) = N_f_ref · (ΔT_ref / ΔT)^m
 *
 * where m is the Coffin-Manson exponent (m ≈ 2.4 for SAC305 solder).
 *
 * If a product has N_f_ref = 2000 cycles at ΔT_ref = 100°C (typical
 * for automotive thermal cycling qualification), then at HASS with
 * ΔT = 80°C:
 *   N_f = 2000 · (100/80)^2.4 = 2000 · 1.71 = 3420 cycles
 *
 * With n = 10 HASS cycles: D = 10/3420 = 0.0029 (0.29% fatigue life).
 *
 * Reference: Miner, M.A. (1945), "Cumulative damage in fatigue."
 *            J. Appl. Mech.
 */
double hass_fatigue_damage(int n_hass_cycles, double delta_T_hass,
                            double delta_T_ref, double N_f_ref,
                            double coffin_manson_m)
{
    if (n_hass_cycles <= 0 || delta_T_hass <= 0.0 ||
        delta_T_ref <= 0.0 || N_f_ref <= 0.0 || coffin_manson_m <= 0.0)
        return NAN;

    /* N_f at HASS conditions using Coffin-Manson */
    double N_f_hass = N_f_ref * pow(delta_T_ref / delta_T_hass,
                                     coffin_manson_m);

    return (double)n_hass_cycles / N_f_hass;
}

/*
 * Proof of screen (POS) effectiveness:
 *
 * POS = (PrecipitationScreen - SpecMax) / (OpLimit - SpecMax)
 *
 * POS measures how much beyond specification the screen extends.
 * POS = 1.0 means the screen is at the operating limit (aggressive).
 * POS = 0.5 means the screen is halfway between spec and op limit.
 *
 * Higher POS → more effective defect precipitation but more
 * fatigue damage to good units. A POS of 0.6-0.8 is typical.
 */
double hass_proof_of_screen(double precipitation_screen,
                              double op_limit, double spec_max)
{
    if (op_limit <= spec_max) return NAN;
    return (precipitation_screen - spec_max) / (op_limit - spec_max);
}

/*
 * Step-stress analysis: determine the stress level at which
 * failures begin (the "knee" in the failure rate vs stress curve).
 *
 * This identifies the transition from the "specification region"
 * (no failures expected) to the "operating margin region" (some
 * failures may occur in weak units) to the "destruct region"
 * (failures in all units).
 *
 * Algorithm: fit a piecewise linear model to failure count vs
 * stress level, identify the stress where slope changes
 * significantly (change-point detection).
 *
 * Returns the stress level of the detected knee point.
 */
double halt_knee_detection(const double *stress_levels,
                            const int *failure_counts,
                            size_t n_levels)
{
    if (stress_levels == NULL || failure_counts == NULL || n_levels < 3)
        return NAN;

    /* Find the level with maximum second difference in failure count */
    /* This approximates the change-point in the failure rate curve */
    double max_second_diff = 0.0;
    size_t knee_idx = 0;

    for (size_t i = 1; i < n_levels - 1; i++) {
        double first_forward = (double)(failure_counts[i+1] - failure_counts[i]) /
                                (stress_levels[i+1] - stress_levels[i]);
        double first_backward = (double)(failure_counts[i] - failure_counts[i-1]) /
                                 (stress_levels[i] - stress_levels[i-1]);
        double second_diff = fabs(first_forward - first_backward);

        if (second_diff > max_second_diff) {
            max_second_diff = second_diff;
            knee_idx = i;
        }
    }

    /* If no clear knee is found, use the level where failures first exceed 0 */
    if (fabs(max_second_diff) < 1e-10) {
        for (size_t i = 0; i < n_levels; i++) {
            if (failure_counts[i] > 0) {
                return stress_levels[i];
            }
        }
        return stress_levels[n_levels - 1];  /* No knee found, return max */
    }

    return stress_levels[knee_idx];
}

/*
 * HALT test duration estimation:
 *
 * T_total = T_setup + N_levels × (T_dwell + T_transition)
 *
 * where T_setup is initial soak, T_dwell is dwell at each stress level,
 * T_transition is time to ramp to next level.
 *
 * Typical HALT schedule for temperature:
 *   -40°C to +140°C in 10°C steps
 *   20 min dwell per step, 5 min ramp between steps
 *   2 × 20 steps × (20+5) min = 1000 min ≈ 16.7 hours
 *
 * Adding vibration steps: ~8-12 additional hours
 * Combined temp+vibration: ~6 hours
 * Total HALT: ~30-35 hours of chamber time
 */
double halt_test_duration(size_t n_levels, double dwell_per_level,
                           double transition_time, double setup_time)
{
    if (dwell_per_level < 0.0 || transition_time < 0.0 || setup_time < 0.0)
        return NAN;

    return setup_time + (double)n_levels * (dwell_per_level + transition_time);
}

/*
 * Compute HASS profile from HALT results.
 *
 * Standard method (Hobbs 2000):
 *   1. Precipitation screen = OpLimit + 0.8 × DestructMargin (with 0.2 safety)
 *   2. Detection screen = SpecLimit + 0.5 × (OpLimit - SpecLimit)
 *   3. Number of screening cycles: 6-10 for moderate screening
 *   4. Dwell times: 10-30 minutes for temperature, 5-15 min for vibration
 *
 * This is the standard HASS derivation used in industry.
 * The manufacturer must validate that the screen does not damage
 * good units by running at least 20 HASS cycles on a "golden sample."
 */
int hass_profile_from_halt(const halt_profile_t *halt,
                            hass_profile_t *hass)
{
    if (halt == NULL || hass == NULL) return -1;

    memset(hass, 0, sizeof(*hass));

    /* Derive screening temperatures using Hobbs' 80% rule */
    double temp_margin = halt_destruct_margin(halt->hot_destruct,
                                               halt->hot_limit);

    /* Note: cold destruct is MORE negative than cold limit */
    double cold_destruct_margin = halt->cold_limit - halt->cold_destruct;

    hass->precipitation_screen = 0.80;
    hass->detection_screen = 0.50;

    /* Hot screen = hot limit + 80% of (hot_destruct - hot_limit) */
    hass->hot_screen = halt->hot_limit + 0.80 * temp_margin;

    /* Cold screen = cold limit - 80% of (cold_limit - cold_destruct) */
    hass->cold_screen = halt->cold_limit - 0.80 * cold_destruct_margin;

    /* Vibration screen */
    double vib_margin = halt->vibration_destruct - halt->vibration_limit;
    hass->vibration_screen = halt->vibration_limit + 0.50 * vib_margin;

    /* Default screening parameters */
    hass->dwell_time_cold = 15.0;    /* 15 minutes */
    hass->dwell_time_hot  = 15.0;
    hass->n_cycles = 6;              /* Conservative default */
    hass->ramp_rate = halt->thermal_ramp_rate * 0.75; /* 75% of HALT ramp */

    return 0;
}

/*
 * HALT report summary: compute all key metrics from HALT data.
 *
 * Outputs operational margins, destruct margins, and screening
 * recommendations for each stress type.
 */
void halt_summary_report(const halt_profile_t *halt,
                          double temp_spec_min, double temp_spec_max,
                          double vib_spec_max,
                          double *cold_op_margin,
                          double *hot_op_margin,
                          double *cold_destruct_margin,
                          double *hot_destruct_margin,
                          double *vib_op_margin)
{
    if (halt == NULL) return;

    /* Cold operational margin: how far below spec min the product operates */
    /* cold_limit < spec_min means margin exists */
    if (cold_op_margin) {
        *cold_op_margin = halt_operational_margin(
            fabs(halt->cold_limit), fabs(temp_spec_min));
    }

    /* Hot operational margin */
    if (hot_op_margin) {
        *hot_op_margin = halt_operational_margin(
            halt->hot_limit, temp_spec_max);
    }

    /* Destruct margins */
    if (cold_destruct_margin) {
        *cold_destruct_margin = halt_destruct_margin(
            halt->cold_limit, halt->cold_destruct);
    }
    if (hot_destruct_margin) {
        *hot_destruct_margin = halt_destruct_margin(
            halt->hot_destruct, halt->hot_limit);
    }

    /* Vibration margin */
    if (vib_op_margin) {
        *vib_op_margin = halt_operational_margin(
            halt->vibration_limit, vib_spec_max);
    }
}

/*
 * Detect latent defects via stress screening effectiveness analysis.
 *
 * The screening strength SS is defined as the probability that a
 * latent defect is precipitated during screening. For a Weibull
 * defect population with shape β_d and screening duration t_screen:
 *
 *   SS = 1 - exp(-(t_screen/η_d)^β_d)
 *
 * where η_d is the characteristic life of the defect subpopulation.
 *
 * Effective screening requires SS > 0.90 (90% of defects removed).
 *
 * This differs from the reliability of good units because defects
 * have much lower η (they fail quickly under stress).
 */
double screening_strength(double t_screen, double eta_defect,
                           double beta_defect)
{
    if (t_screen <= 0.0 || eta_defect <= 0.0 || beta_defect <= 0.0)
        return NAN;

    return 1.0 - exp(-pow(t_screen / eta_defect, beta_defect));
}
