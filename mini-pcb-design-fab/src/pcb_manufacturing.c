/**
 * pcb_manufacturing.c — PCB Manufacturing Process, DFM & Cost
 *
 * Implements manufacturing tolerance models, DFM analysis,
 * cost estimation, and production metrics.
 *
 * Knowledge Levels:
 *   L1: MfgTolerances, SurfaceFinish, FabricationRecipe
 *   L2: PCB fabrication process steps
 *   L5: DFM analysis algorithms
 *   L6: PCB cost estimation model
 *   L7: Production yield and process capability (Cpk)
 */

#include "pcb_manufacturing.h"
#include "pcb_geometry.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── L1: Tolerance Initialization ───────────────────────────────────────── */

void mfg_tolerances_init(MfgTolerances *tol, ToleranceClass tclass) {
    if (!tol) return;
    memset(tol, 0, sizeof(MfgTolerances));

    switch (tclass) {
    case TOL_CLASS_STANDARD:
        tol->trace_width_tol_mils      = 1.5;
        tol->trace_spacing_tol_mils    = 1.5;
        tol->drill_diameter_tol_mils   = 3.0;
        tol->drill_position_tol_mils   = 4.0;
        tol->hole_registration_tol_mils = 5.0;
        tol->board_thickness_tol_pct   = 10.0;
        tol->board_dimension_tol_mils  = 10.0;
        tol->solder_mask_reg_tol_mils  = 3.0;
        tol->silkscreen_reg_tol_mils   = 5.0;
        tol->copper_plating_tol_pct    = 20.0;
        tol->impedance_tol_ohms        = 10.0;
        tol->min_annular_ring_mils     = 2.0;
        tol->surface_finish_flatness_um = 10.0;
        tol->warp_twist_max_pct        = 1.5;
        break;

    case TOL_CLASS_PRECISION:
        tol->trace_width_tol_mils      = 0.5;
        tol->trace_spacing_tol_mils    = 0.5;
        tol->drill_diameter_tol_mils   = 2.0;
        tol->drill_position_tol_mils   = 3.0;
        tol->hole_registration_tol_mils = 3.0;
        tol->board_thickness_tol_pct   = 7.0;
        tol->board_dimension_tol_mils  = 7.0;
        tol->solder_mask_reg_tol_mils  = 2.0;
        tol->silkscreen_reg_tol_mils   = 3.0;
        tol->copper_plating_tol_pct    = 15.0;
        tol->impedance_tol_ohms        = 5.0;
        tol->min_annular_ring_mils     = 4.0;
        tol->surface_finish_flatness_um = 5.0;
        tol->warp_twist_max_pct        = 0.75;
        break;

    case TOL_CLASS_HIGH_RELIAB:
        tol->trace_width_tol_mils      = 0.3;
        tol->trace_spacing_tol_mils    = 0.3;
        tol->drill_diameter_tol_mils   = 1.0;
        tol->drill_position_tol_mils   = 2.0;
        tol->hole_registration_tol_mils = 2.0;
        tol->board_thickness_tol_pct   = 5.0;
        tol->board_dimension_tol_mils  = 5.0;
        tol->solder_mask_reg_tol_mils  = 1.5;
        tol->silkscreen_reg_tol_mils   = 2.0;
        tol->copper_plating_tol_pct    = 10.0;
        tol->impedance_tol_ohms        = 3.0;
        tol->min_annular_ring_mils     = 5.0;
        tol->surface_finish_flatness_um = 3.0;
        tol->warp_twist_max_pct        = 0.5;
        break;

    case TOL_CLASS_RF_MICROWAVE:
        tol->trace_width_tol_mils      = 0.1;
        tol->trace_spacing_tol_mils    = 0.2;
        tol->drill_diameter_tol_mils   = 1.0;
        tol->drill_position_tol_mils   = 2.0;
        tol->hole_registration_tol_mils = 2.0;
        tol->board_thickness_tol_pct   = 5.0;
        tol->board_dimension_tol_mils  = 5.0;
        tol->solder_mask_reg_tol_mils  = 1.0;
        tol->silkscreen_reg_tol_mils   = 2.0;
        tol->copper_plating_tol_pct    = 10.0;
        tol->impedance_tol_ohms        = 2.0;
        tol->min_annular_ring_mils     = 5.0;
        tol->surface_finish_flatness_um = 1.0;
        tol->warp_twist_max_pct        = 0.3;
        break;
    }
}

/* ── L1: Surface Finish Specifications ──────────────────────────────────── */

/** Database of surface finish specifications. */
static const SurfaceFinishSpec finish_database[] = {
    { FINISH_HASL,         "HASL (Pb-free)",  100, 15.0, 12, 1, 0, 2, 1.00 },
    { FINISH_ENIG,         "ENIG",             3,   4.0, 12, 1, 1, 3, 1.80 },
    { FINISH_ENEPIG,       "ENEPIG",           6,   3.0, 12, 1, 1, 4, 2.50 },
    { FINISH_OSP,          "OSP",              0.3, 1.0,  6, 1, 0, 2, 0.70 },
    { FINISH_IMMERSION_SN, "Immersion Tin",   40,   5.0,  6, 1, 0, 3, 1.20 },
    { FINISH_IMMERSION_AG, "Immersion Silver", 8,   4.0,  6, 1, 1, 3, 1.30 },
    { FINISH_HARD_GOLD,    "Hard Gold",       30,   5.0, 24, 1, 1, 5, 3.00 },
    { FINISH_SOFT_GOLD,    "Soft Gold (WB)",   2,   2.0, 12, 1, 1, 2, 4.00 },
    { FINISH_NONE,         "Bare Copper",      0,   0.0,  0, 1, 0, 1, 0.50 },
};

const SurfaceFinishSpec *surface_finish_spec(SurfaceFinish finish) {
    if (finish > FINISH_NONE) finish = FINISH_NONE;
    return &finish_database[finish];
}

/* ── L2: Fabrication Recipe ─────────────────────────────────────────────── */

void fab_recipe_standard_ml(FabricationRecipe *recipe) {
    if (!recipe) return;
    memset(recipe, 0, sizeof(FabricationRecipe));
    snprintf(recipe->recipe_name, sizeof(recipe->recipe_name),
             "Standard Multilayer FR-4");

    FabStepInfo steps[] = {
        { STEP_INNER_LAYER_IMAGE,  "Inner layer photoresist & expose", 0.5, 0 },
        { STEP_INNER_LAYER_ETCH,   "Etch inner layer copper",          0.3, 0 },
        { STEP_INNER_LAYER_AOI,    "AOI inner layers",                 0.2, 0 },
        { STEP_OXIDE_TREATMENT,    "Brown oxide coating",              0.1, 0 },
        { STEP_LAYUP,              "Stackup layup with prepreg",       0.3, 0 },
        { STEP_LAMINATION,         "Press lamination (heat+pressure)", 1.5, 0 },
        { STEP_DRILL,              "CNC drilling (through holes)",     1.0, 0 },
        { STEP_DESMEAR,            "Plasma desmear",                   0.3, 0 },
        { STEP_ELECTROLESS_CU,     "Electroless copper deposition",    0.5, 0 },
        { STEP_PLATE,              "Electrolytic copper plating",      0.8, 0 },
        { STEP_OUTER_LAYER_IMAGE,  "Outer layer pattern",              0.5, 0 },
        { STEP_OUTER_LAYER_ETCH,   "Outer layer etch",                 0.3, 0 },
        { STEP_SOLDER_MASK,        "LPI solder mask apply & cure",     0.5, 0 },
        { STEP_SURFACE_FINISH,     "ENIG surface finish",              0.8, 0 },
        { STEP_SILKSCREEN,         "Legend print",                     0.2, 0 },
        { STEP_ROUT,               "CNC rout board outline",           0.3, 0 },
        { STEP_ELECTRICAL_TEST,    "Flying probe electrical test",     0.5, 0 },
        { STEP_FINAL_INSPECTION,   "Final visual + AOI inspection",    0.3, 0 },
        { STEP_PACK_SHIP,          "Vacuum seal + ship",               0.2, 0 },
    };

    recipe->num_steps = sizeof(steps) / sizeof(steps[0]);
    for (size_t i = 0; i < recipe->num_steps; i++) {
        recipe->steps[i] = steps[i];
    }
    recipe->is_flex = 0;
    recipe->is_hdi = 0;
}

void fab_recipe_hdi(FabricationRecipe *recipe) {
    if (!recipe) return;
    memset(recipe, 0, sizeof(FabricationRecipe));
    snprintf(recipe->recipe_name, sizeof(recipe->recipe_name),
             "HDI with Laser Microvias");

    /* HDI uses sequential lamination: core → sub-laminate → final laminate */
    FabStepInfo steps[] = {
        { STEP_INNER_LAYER_IMAGE,  "Core layer photoresist",   0.5, 0 },
        { STEP_INNER_LAYER_ETCH,   "Core layer etch",          0.3, 0 },
        { STEP_INNER_LAYER_AOI,    "AOI core layers",          0.2, 0 },
        { STEP_LAYUP,              "Sub-laminate build-up",    0.3, 0 },
        { STEP_LAMINATION,         "First press lamination",   1.5, 0 },
        { STEP_DRILL,              "Laser drill microvias",    0.6, 0 },
        { STEP_DESMEAR,            "Desmear microvias",        0.4, 0 },
        { STEP_ELECTROLESS_CU,     "Electroless Cu in μvias",  0.5, 0 },
        { STEP_PLATE,              "Cu plate & fill μvias",    0.8, 0 },
        { STEP_OUTER_LAYER_IMAGE,  "Outer layer pattern",      0.5, 0 },
        { STEP_OUTER_LAYER_ETCH,   "Outer layer etch",         0.3, 0 },
        { STEP_SOLDER_MASK,        "Solder mask",              0.5, 0 },
        { STEP_SURFACE_FINISH,     "ENIG finish",              0.8, 0 },
        { STEP_SILKSCREEN,         "Silkscreen",               0.2, 0 },
        { STEP_ROUT,               "Rout outline",             0.3, 0 },
        { STEP_ELECTRICAL_TEST,    "E-test (4-wire Kelvin)",   0.8, 0 },
        { STEP_FINAL_INSPECTION,   "Final inspection",         0.3, 0 },
        { STEP_PACK_SHIP,          "Pack & ship",              0.2, 0 },
    };

    recipe->num_steps = sizeof(steps) / sizeof(steps[0]);
    for (size_t i = 0; i < recipe->num_steps; i++) {
        recipe->steps[i] = steps[i];
    }
    recipe->is_flex = 0;
    recipe->is_hdi = 1;
}

/* ── L5: DFM Analysis ───────────────────────────────────────────────────── */

void dfm_analyze(const PCBStackup *stackup,
                 const MfgTolerances *tolerances,
                 DFMReport *report) {
    if (!stackup || !tolerances || !report) return;
    memset(report, 0, sizeof(DFMReport));
    report->estimated_yield_pct = 100.0;
    report->all_pass = 1;

    /* Check minimum trace width vs fab capability */
    double min_trace = tolerances->trace_width_tol_mils * 3.0; /* 3σ rule */
    if (min_trace < 3.0) {
        DFMIssue *iss = &report->issues[report->num_issues];
        snprintf(iss->check_name, sizeof(iss->check_name), "min_trace_vs_fab");
        iss->severity = (min_trace < 2.0) ? DFM_REJECT : DFM_RISK;
        snprintf(iss->message, sizeof(iss->message),
                 "Minimum trace capability %.1f mil is below fab standard; "
                 "specify wider traces or use precision fab.",
                 min_trace);
        iss->measured_value = min_trace;
        iss->acceptable_min = 3.0;
        iss->acceptable_max = INFINITY;
        iss->yield_impact_pct = (min_trace < 2.0) ? 8.0 : 3.0;
        report->num_issues++;
        if (iss->severity == DFM_REJECT) report->all_pass = 0;
    }

    /* Check annular ring */
    if (tolerances->min_annular_ring_mils < 1.0) {
        DFMIssue *iss = &report->issues[report->num_issues];
        snprintf(iss->check_name, sizeof(iss->check_name), "annular_ring");
        iss->severity = DFM_RISK;
        snprintf(iss->message, sizeof(iss->message),
                 "Annular ring %.1f mil is very small; risk of breakout.",
                 tolerances->min_annular_ring_mils);
        iss->measured_value = tolerances->min_annular_ring_mils;
        iss->acceptable_min = 2.0;
        iss->acceptable_max = INFINITY;
        iss->yield_impact_pct = 2.0;
        report->num_issues++;
    }

    /* Update yield estimate */
    double yield = 100.0;
    for (size_t i = 0; i < report->num_issues; i++) {
        yield *= (1.0 - report->issues[i].yield_impact_pct / 100.0);
    }
    report->estimated_yield_pct = yield;
}

int dfm_check_acid_traps(const TraceSegment *traces, size_t num_traces,
                          double min_angle_deg) {
    if (!traces || num_traces < 2) return 0;

    int violations = 0;
    for (size_t i = 0; i < num_traces; i++) {
        for (size_t j = i + 1; j < num_traces; j++) {
            if (traces[i].layer != traces[j].layer) continue;

            /* Check if traces meet at a sharp angle */
            /* If one endpoint of i matches one endpoint of j, check angle */
            if ((traces[i].end.x == traces[j].start.x &&
                 traces[i].end.y == traces[j].start.y)) {
                /* Angle between vector i and vector j */
                double dx1 = (double)(traces[i].end.x - traces[i].start.x);
                double dy1 = (double)(traces[i].end.y - traces[i].start.y);
                double dx2 = (double)(traces[j].end.x - traces[j].start.x);
                double dy2 = (double)(traces[j].end.y - traces[j].start.y);

                double len1 = sqrt(dx1*dx1 + dy1*dy1);
                double len2 = sqrt(dx2*dx2 + dy2*dy2);

                if (len1 > 0.0 && len2 > 0.0) {
                    double cos_angle = (dx1*dx2 + dy1*dy2) / (len1 * len2);
                    /* Clamp to [-1, 1] for numerical stability */
                    if (cos_angle > 1.0) cos_angle = 1.0;
                    if (cos_angle < -1.0) cos_angle = -1.0;
                    double angle = acos(cos_angle) * 180.0 / M_PI;

                    if (angle < min_angle_deg) {
                        violations++;
                    }
                }
            }
        }
    }

    return violations;
}

int dfm_check_copper_balance(const double *layer_copper_pct,
                              size_t num_layers) {
    if (!layer_copper_pct || num_layers == 0) return 1;  /* Trivially balanced */

    for (size_t i = 0; i < num_layers; i++) {
        if (layer_copper_pct[i] < 30.0 || layer_copper_pct[i] > 70.0) {
            return 0;  /* Unbalanced */
        }
    }
    return 1;
}

int dfm_check_mask_slivers(const Pad *pads, size_t num_pads,
                            double min_mask_bridge_mils) {
    if (!pads || num_pads < 2) return 0;

    int sliver_count = 0;
    for (size_t i = 0; i < num_pads; i++) {
        for (size_t j = i + 1; j < num_pads; j++) {
            double clearance = pad_clearance(&pads[i], &pads[j]);
            /* Mask sliver: pads very close together, mask bridge too thin */
            if (clearance > 0.0 && clearance < min_mask_bridge_mils) {
                sliver_count++;
            }
        }
    }

    return sliver_count;
}

/* ── L6: PCB Cost Estimation ────────────────────────────────────────────── */

/**
 * PCB cost estimation based on industry pricing model (2024 baseline).
 *
 * Cost = NRE + (unit_cost × quantity)
 *
 * Unit cost drivers:
 *   - Area (main driver)
 *   - Layer count (laminations, registration)
 *   - Min trace/space (technology level)
 *   - Surface finish
 *   - Impedance control (TDR testing)
 *   - Lead time (expedite multiplier)
 */
int pcb_cost_estimate(const PCBQuoteParams *params, PCBCostEstimate *estimate) {
    if (!params || !estimate) return -1;
    if (params->board_area_inch2 <= 0.0 || params->num_layers < 1) return -1;

    memset(estimate, 0, sizeof(PCBCostEstimate));

    double area = params->board_area_inch2;

    /* Base unit cost per in² (2-layer, standard) */
    double base_cost_per_in2 = 0.15;  /* USD per in² for 2-layer */

    /* Layer multiplier: each additional layer pair adds ~40% */
    int layer_pairs = (params->num_layers + 1) / 2;
    double layer_mult = 1.0 + 0.4 * (layer_pairs - 1);

    /* Technology multiplier (based on min trace/space) */
    double tech_mult = 1.0;
    if (params->min_trace_space_mils <= 3)      tech_mult = 2.0;  /* HDI */
    else if (params->min_trace_space_mils <= 5)  tech_mult = 1.5;  /* Fine pitch */
    else if (params->min_trace_space_mils <= 8)  tech_mult = 1.1;  /* Standard+ */

    /* Quantity discount */
    double qty_mult;
    if (params->quantity >= 10000)       qty_mult = 0.35;
    else if (params->quantity >= 1000)   qty_mult = 0.50;
    else if (params->quantity >= 100)    qty_mult = 0.70;
    else if (params->quantity >= 10)     qty_mult = 0.85;
    else                                 qty_mult = 1.00;

    /* Unit material + labor cost */
    double unit_mat_labor = area * base_cost_per_in2 * layer_mult *
                            tech_mult * qty_mult;

    /* Surface finish cost adder */
    const SurfaceFinishSpec *fin = surface_finish_spec(params->finish);
    estimate->surface_finish_cost = area * 0.02 * fin->cost_factor *
                                      (double)params->quantity;
    if (params->finish == FINISH_HARD_GOLD) {
        /* Hard gold: nickel + gold plating, only on edge contacts */
        estimate->surface_finish_cost *= 5.0;
    }

    /* Tooling/NRE cost */
    estimate->tooling_nre = 50.0 + params->num_layers * 25.0;  /* Base tooling */

    /* Controlled impedance: TDR testing adds cost */
    if (params->has_impedance_control) {
        estimate->tooling_nre += 100.0;
        unit_mat_labor *= 1.15;  /* Tighter process control */
    }

    /* Blind/buried vias: sequential lamination */
    if (params->has_blind_buried_vias) {
        estimate->tooling_nre += 200.0;
        unit_mat_labor *= 1.50;
    }

    /* Prototype surcharge */
    if (params->is_prototype && params->quantity <= 10) {
        estimate->tooling_nre += 30.0;
        unit_mat_labor *= 1.3;
    }

    /* Electrical test */
    if (params->quantity <= 100) {
        estimate->electrical_test_cost = 25.0;  /* Flying probe, flat fee */
    } else {
        estimate->electrical_test_cost = params->quantity * 0.50;  /* Bed of nails */
    }

    /* Material base cost */
    estimate->material_cost = unit_mat_labor * 0.5 * (double)params->quantity;
    estimate->labor_cost = unit_mat_labor * 0.5 * (double)params->quantity;

    /* Expedite fee */
    if (params->lead_time_days < 5) {
        estimate->expedite_fee = 100.0;  /* Rush surcharge */
    } else if (params->lead_time_days < 10) {
        estimate->expedite_fee = 30.0;
    }

    /* Shipping */
    estimate->shipping_cost = (params->quantity > 10) ? 25.0 : 15.0;

    /* Total */
    estimate->total_cost = estimate->tooling_nre +
                           estimate->material_cost +
                           estimate->labor_cost +
                           estimate->surface_finish_cost +
                           estimate->electrical_test_cost +
                           estimate->expedite_fee +
                           estimate->shipping_cost;

    if (params->quantity > 0) {
        estimate->unit_cost = estimate->total_cost / (double)params->quantity;
    }

    if (estimate->unit_cost > 0.0) {
        estimate->setup_to_unit_ratio = estimate->tooling_nre /
            ((estimate->total_cost - estimate->tooling_nre) * params->quantity);
    }

    return 0;
}

/**
 * Lead time estimate based on technology complexity.
 */
int pcb_lead_time_estimate(const PCBQuoteParams *params) {
    if (!params) return 21;  /* Default: 3 weeks */

    int base_days;

    if (params->is_prototype && params->quantity <= 10) {
        base_days = 3;  /* Quick-turn prototype */
    } else {
        base_days = 10;  /* Standard production */
    }

    /* Add complexity days */
    if (params->num_layers > 4) base_days += (params->num_layers - 4) * 2;
    if (params->has_blind_buried_vias) base_days += 5;
    if (params->has_impedance_control) base_days += 3;
    if (params->min_trace_space_mils <= 4) base_days += 5;
    if (params->finish == FINISH_HARD_GOLD) base_days += 5;

    /* Volume adds time */
    if (params->quantity > 1000) base_days += 5;
    else if (params->quantity > 100) base_days += 2;

    return base_days;
}

/* ── L7: Production Metrics ─────────────────────────────────────────────── */

/**
 * Process capability index Cpk.
 *
 * Cpk = min(Cpku, Cpkl)
 * Cpku = (USL - μ) / (3σ)
 * Cpkl = (μ - LSL) / (3σ)
 *
 * Requires at least 2 measurements.
 * Cpk ≥ 1.0: marginal
 * Cpk ≥ 1.33: capable (4σ)
 * Cpk ≥ 1.67: excellent (5σ)
 * Cpk ≥ 2.0: world-class (6σ)
 */
double process_capability_cpk(const double *measurements, size_t n,
                               double usl, double lsl,
                               double *mean, double *stddev) {
    if (!measurements || n < 2) {
        if (mean) *mean = 0.0;
        if (stddev) *stddev = 0.0;
        return 0.0;
    }

    /* Compute mean */
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += measurements[i];
    }
    double mu = sum / (double)n;

    /* Compute sample standard deviation (n-1) */
    double variance = 0.0;
    for (size_t i = 0; i < n; i++) {
        double d = measurements[i] - mu;
        variance += d * d;
    }
    variance /= (double)(n - 1);
    double sigma = sqrt(variance);

    if (mean) *mean = mu;
    if (stddev) *stddev = sigma;

    if (sigma < 1e-15) {
        /* Zero variance → perfect process, but Cpk is limited by range */
        return (mu >= lsl && mu <= usl) ? 10.0 : 0.0;
    }

    double cpku = (usl - mu) / (3.0 * sigma);
    double cpkl = (mu - lsl) / (3.0 * sigma);

    return (cpku < cpkl) ? cpku : cpkl;
}

/**
 * First pass yield from DPMO.
 *
 * FPY = exp(-DPO)
 * DPO = DPMO / 1,000,000
 *
 * For n_opportunities on a board:
 * DPO = defects / (units × opportunities)
 */
double first_pass_yield_from_dpmo(double dpmo, int num_opportunities) {
    if (num_opportunities <= 0) return 0.0;
    if (dpmo <= 0.0) return 1.0;

    double dpo = dpmo / 1000000.0;
    /* DPO is per opportunity; total DPO = 1 - (1-DPO)^n */
    double total_dpo = 1.0 - pow(1.0 - dpo, (double)num_opportunities);

    return exp(-total_dpo);
}
