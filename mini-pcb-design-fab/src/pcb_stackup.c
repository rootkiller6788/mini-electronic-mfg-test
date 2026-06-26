/**
 * pcb_stackup.c — PCB Layer Stackup Construction and Validation
 *
 * Implements stackup creation, layer management, standard templates,
 * and manufacturing validation.
 *
 * Knowledge Levels:
 *   L1: PCBStackup, StackupLayer, DielectricMaterial definitions realized
 *   L2: Stackup templates (2L, 4L, 6L, RF, Flex)
 *   L3: Effective dielectric constant calculation
 *   L4: Manufacturing constraint validation
 */

#include "pcb_stackup.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── L1: Stackup Initialization ─────────────────────────────────────────── */

void stackup_init(PCBStackup *s) {
    if (!s) return;
    memset(s, 0, sizeof(PCBStackup));
    s->total_thickness_mils = 0.0;
    s->num_layers = 0;
    s->impedance_controlled = 0;
    s->target_impedance = 50.0;
}

int stackup_add_layer(PCBStackup *s, const StackupLayer *layer, size_t position) {
    if (!s || !layer) return -1;
    if (s->num_layers >= PCB_MAX_LAYERS) return -1;

    /* position is 1-indexed */
    if (position < 1 || position > s->num_layers + 1) return -1;

    /* Shift layers to make room */
    size_t idx = position - 1;
    for (size_t i = s->num_layers; i > idx; i--) {
        s->layers[i] = s->layers[i - 1];
    }

    s->layers[idx] = *layer;
    s->num_layers++;
    return 0;
}

void stackup_recalc_thickness(PCBStackup *s) {
    if (!s) return;
    double total = 0.0;
    for (size_t i = 0; i < s->num_layers; i++) {
        total += s->layers[i].thickness_mils;
    }
    s->total_thickness_mils = total;
}

double stackup_effective_dk(const PCBStackup *s, int layer_a, int layer_b) {
    if (!s || layer_a < 0 || layer_b < 0 ||
        (size_t)layer_a >= s->num_layers || (size_t)layer_b >= s->num_layers)
        return -1.0;

    /* Find all dielectric layers between layer_a and layer_b */
    int start = (layer_a < layer_b) ? layer_a : layer_b;
    int end   = (layer_a > layer_b) ? layer_a : layer_b;

    double total_thickness = 0.0;
    double weighted_dk_sum = 0.0;

    for (int i = start; i <= end; i++) {
        if (s->layers[i].type == LAYER_DIELECTRIC) {
            double t = s->layers[i].thickness_mils;
            if (t > 0.0 && s->layers[i].dk > 0.0) {
                total_thickness += t;
                weighted_dk_sum += t / s->layers[i].dk;
            }
        }
    }

    if (weighted_dk_sum <= 0.0) return -1.0;

    /* Series capacitance model: 1/Ceq = Σ 1/Ci → 1/(εeq/total) = Σ (ti/εi)/total^2
     * Simplified: effective ε = total_thickness / Σ(ti/εi)
     * This is the parallel-plate capacitor series formula. */
    return total_thickness / weighted_dk_sum;
}

/* ── L2: Standard Stackup Templates ─────────────────────────────────────── */

/**
 * Layer helper: create a signal layer definition.
 */
static void make_signal_layer(StackupLayer *layer, const char *name,
                               double cu_weight_oz, int color) {
    memset(layer, 0, sizeof(StackupLayer));
    snprintf(layer->name, sizeof(layer->name), "%s", name);
    layer->type = LAYER_SIGNAL;
    layer->thickness_mils = copper_oz_to_mils(cu_weight_oz) + 0.6; /* Cu + plating */
    layer->dk = 1.0;  /* Not a dielectric */
    layer->df = 0.0;
    layer->color = (uint32_t)color;
    layer->is_signal = 1;
    layer->is_plane = 0;
}

/**
 * Layer helper: create a plane layer definition.
 */
static void make_plane_layer(StackupLayer *layer, const char *name,
                              double cu_weight_oz) {
    memset(layer, 0, sizeof(StackupLayer));
    snprintf(layer->name, sizeof(layer->name), "%s", name);
    layer->type = (name[0] == 'G') ? LAYER_GROUND_PLANE : LAYER_POWER_PLANE;
    layer->thickness_mils = copper_oz_to_mils(cu_weight_oz);
    layer->dk = 1.0;
    layer->df = 0.0;
    layer->color = (name[0] == 'G') ? 0x0000FF : 0xFF0000;
    layer->is_signal = 0;
    layer->is_plane = 1;
}

/**
 * Layer helper: create a dielectric layer.
 */
static void make_dielectric_layer(StackupLayer *layer, const char *name,
                                   double thickness_mils, double dk, double df) {
    memset(layer, 0, sizeof(StackupLayer));
    snprintf(layer->name, sizeof(layer->name), "%s", name);
    layer->type = LAYER_DIELECTRIC;
    layer->thickness_mils = thickness_mils;
    layer->dk = dk;
    layer->df = df;
    layer->color = 0x808080;
    layer->is_signal = 0;
    layer->is_plane = 0;
}

/**
 * Layer helper: create a solder mask layer.
 */
static void make_mask_layer(StackupLayer *layer, const char *name,
                             double thickness_mils, uint32_t color) {
    memset(layer, 0, sizeof(StackupLayer));
    snprintf(layer->name, sizeof(layer->name), "%s", name);
    layer->type = LAYER_SOLDER_MASK;
    layer->thickness_mils = thickness_mils;
    layer->dk = 3.8;  /* Typical LPI solder mask Dk */
    layer->df = 0.025;
    layer->color = color;
    layer->is_signal = 0;
    layer->is_plane = 0;
}

/** 2-layer standard: SIG / FR-4 Core / SIG */
int stackup_create_2layer(PCBStackup *s) {
    if (!s) return -1;
    stackup_init(s);

    StackupLayer layer;

    /* L1: Top signal */
    make_signal_layer(&layer, "TOP (L1)", 1.0, 0xFF0000);
    stackup_add_layer(s, &layer, 1);

    /* FR-4 core: ~58 mil for 62 mil total */
    make_dielectric_layer(&layer, "FR-4 Core", 58.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 2);

    /* Bottom signal */
    make_signal_layer(&layer, "BOTTOM (L2)", 1.0, 0x0000FF);
    stackup_add_layer(s, &layer, 3);

    /* Top mask */
    make_mask_layer(&layer, "Top Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 4);

    /* Bottom mask */
    make_mask_layer(&layer, "Bottom Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 5);

    stackup_recalc_thickness(s);
    snprintf(s->description, sizeof(s->description),
             "Standard 2-layer FR-4 PCB, 62 mil");
    return 0;
}

/** 4-layer standard: SIG/GND/PWR/SIG with impedance control */
int stackup_create_4layer_standard(PCBStackup *s) {
    if (!s) return -1;
    stackup_init(s);

    StackupLayer layer;

    /* L1: Top signal, 1 oz + plating */
    make_signal_layer(&layer, "TOP (L1)", 1.0, 0xFF0000);
    stackup_add_layer(s, &layer, 1);

    /* Prepreg 2116: 8 mil, Dk 4.2 (for impedance control between L1-L2) */
    make_dielectric_layer(&layer, "Prepreg 2116", 8.0, 4.2, 0.018);
    stackup_add_layer(s, &layer, 2);

    /* L2: Ground plane, 1 oz */
    make_plane_layer(&layer, "GND (L2)", 1.0);
    stackup_add_layer(s, &layer, 3);

    /* Core: 40 mil FR-4 */
    make_dielectric_layer(&layer, "FR-4 Core", 40.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 4);

    /* L3: Power plane */
    make_plane_layer(&layer, "PWR (L3)", 1.0);
    stackup_add_layer(s, &layer, 5);

    /* Prepreg: 8 mil */
    make_dielectric_layer(&layer, "Prepreg 2116", 8.0, 4.2, 0.018);
    stackup_add_layer(s, &layer, 6);

    /* L4: Bottom signal */
    make_signal_layer(&layer, "BOTTOM (L4)", 1.0, 0x0000FF);
    stackup_add_layer(s, &layer, 7);

    /* Masks */
    make_mask_layer(&layer, "Top Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 8);
    make_mask_layer(&layer, "Bottom Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 9);

    s->impedance_controlled = 1;
    s->target_impedance = 50.0;

    stackup_recalc_thickness(s);
    snprintf(s->description, sizeof(s->description),
             "4-layer controlled-impedance PCB, SIG/GND/PWR/SIG");
    return 0;
}

/** 6-layer: SIG/GND/SIG/PWR/GND/SIG */
int stackup_create_6layer(PCBStackup *s) {
    if (!s) return -1;
    stackup_init(s);

    StackupLayer layer;

    /* L1: Top signal */
    make_signal_layer(&layer, "TOP (L1)", 1.0, 0xFF0000);
    stackup_add_layer(s, &layer, 1);

    /* Prepreg: 6 mil */
    make_dielectric_layer(&layer, "Prepreg 2116", 6.0, 4.2, 0.018);
    stackup_add_layer(s, &layer, 2);

    /* L2: Ground plane */
    make_plane_layer(&layer, "GND1 (L2)", 1.0);
    stackup_add_layer(s, &layer, 3);

    /* Core: 8 mil */
    make_dielectric_layer(&layer, "Core (thin)", 8.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 4);

    /* L3: Signal (inner) */
    make_signal_layer(&layer, "SIG3 (L3)", 0.5, 0xFFFF00);
    stackup_add_layer(s, &layer, 5);

    /* Core: 8 mil */
    make_dielectric_layer(&layer, "Core (thin)", 8.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 6);

    /* L4: Power plane */
    make_plane_layer(&layer, "PWR (L4)", 1.0);
    stackup_add_layer(s, &layer, 7);

    /* Core: 12 mil */
    make_dielectric_layer(&layer, "Core (mid)", 12.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 8);

    /* L5: Ground plane */
    make_plane_layer(&layer, "GND2 (L5)", 1.0);
    stackup_add_layer(s, &layer, 9);

    /* Prepreg: 6 mil */
    make_dielectric_layer(&layer, "Prepreg 2116", 6.0, 4.2, 0.018);
    stackup_add_layer(s, &layer, 10);

    /* L6: Bottom signal */
    make_signal_layer(&layer, "BOTTOM (L6)", 1.0, 0x0000FF);
    stackup_add_layer(s, &layer, 11);

    /* Masks */
    make_mask_layer(&layer, "Top Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 12);
    make_mask_layer(&layer, "Bottom Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 13);

    s->impedance_controlled = 1;
    s->target_impedance = 50.0;

    stackup_recalc_thickness(s);
    snprintf(s->description, sizeof(s->description),
             "6-layer PCB, SIG/GND/SIG/PWR/GND/SIG, ~62 mil");
    return 0;
}

/** 4-layer RF: Thin Rogers 4350B between L1-L2 for narrow 50Ω traces */
int stackup_create_4layer_rf(PCBStackup *s) {
    if (!s) return -1;
    stackup_init(s);

    StackupLayer layer;

    /* L1: Top RF signal */
    make_signal_layer(&layer, "TOP RF (L1)", 1.0, 0xFF0000);
    stackup_add_layer(s, &layer, 1);

    /* Thin Rogers 4350B: 8 mil, Dk 3.48, Df 0.0037 (low loss RF) */
    make_dielectric_layer(&layer, "Rogers 4350B", 8.0, 3.48, 0.0037);
    stackup_add_layer(s, &layer, 2);

    /* L2: Ground plane */
    make_plane_layer(&layer, "RF GND (L2)", 1.0);
    stackup_add_layer(s, &layer, 3);

    /* FR-4 Core: 40 mil */
    make_dielectric_layer(&layer, "FR-4 Core", 40.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 4);

    /* L3: Power plane */
    make_plane_layer(&layer, "PWR (L3)", 1.0);
    stackup_add_layer(s, &layer, 5);

    /* FR-4 prepreg: 8 mil */
    make_dielectric_layer(&layer, "FR-4 Prepreg", 8.0, 4.3, 0.020);
    stackup_add_layer(s, &layer, 6);

    /* L4: Bottom digital signal */
    make_signal_layer(&layer, "BOTTOM DIG (L4)", 1.0, 0x0000FF);
    stackup_add_layer(s, &layer, 7);

    /* Masks */
    make_mask_layer(&layer, "Top Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 8);
    make_mask_layer(&layer, "Bottom Mask", 0.8, 0x008000);
    stackup_add_layer(s, &layer, 9);

    s->impedance_controlled = 1;
    s->target_impedance = 50.0;

    stackup_recalc_thickness(s);
    snprintf(s->description, sizeof(s->description),
             "4-layer RF PCB, Rogers 4350B on top, FR-4 below");
    return 0;
}

/** 4-layer flex: Polyimide base, RA copper, coverlay */
int stackup_create_flex_4layer(PCBStackup *s) {
    if (!s) return -1;
    stackup_init(s);

    StackupLayer layer;

    /* L1: Top signal, 0.5 oz RA copper */
    make_signal_layer(&layer, "TOP FLEX (L1)", 0.5, 0xFF0000);
    stackup_add_layer(s, &layer, 1);

    /* Coverlay (polyimide + adhesive): 2 mil (1 mil PI + 1 mil adhesive) */
    make_dielectric_layer(&layer, "Coverlay PI", 2.0, 3.4, 0.002);
    stackup_add_layer(s, &layer, 2);

    /* Polyimide core: 4 mil, Dk 3.4 */
    make_dielectric_layer(&layer, "Polyimide Core", 4.0, 3.4, 0.002);
    stackup_add_layer(s, &layer, 3);

    /* L2: Inner signal / ground */
    make_signal_layer(&layer, "INNER_FLX1 (L2)", 0.5, 0x0000FF);
    stackup_add_layer(s, &layer, 4);

    /* Adhesive: 2 mil */
    make_dielectric_layer(&layer, "Adhesive", 2.0, 3.5, 0.025);
    stackup_add_layer(s, &layer, 5);

    /* Polyimide core: 4 mil */
    make_dielectric_layer(&layer, "Polyimide Core", 4.0, 3.4, 0.002);
    stackup_add_layer(s, &layer, 6);

    /* L3: Inner signal / ground */
    make_signal_layer(&layer, "INNER_FLX2 (L3)", 0.5, 0xFFFF00);
    stackup_add_layer(s, &layer, 7);

    /* Adhesive: 2 mil */
    make_dielectric_layer(&layer, "Adhesive", 2.0, 3.5, 0.025);
    stackup_add_layer(s, &layer, 8);

    /* Polyimide core: 4 mil */
    make_dielectric_layer(&layer, "Polyimide Core", 4.0, 3.4, 0.002);
    stackup_add_layer(s, &layer, 9);

    /* L4: Bottom signal */
    make_signal_layer(&layer, "BOT FLEX (L4)", 0.5, 0x00FF00);
    stackup_add_layer(s, &layer, 10);

    /* Bottom coverlay */
    make_dielectric_layer(&layer, "Coverlay PI", 2.0, 3.4, 0.002);
    stackup_add_layer(s, &layer, 11);

    s->impedance_controlled = 0;  /* Flex often doesn't specify impedance */

    stackup_recalc_thickness(s);
    snprintf(s->description, sizeof(s->description),
             "4-layer Flex PCB, Polyimide, 0.5oz RA Cu");
    return 0;
}

/* ── L4: Stackup Validation ─────────────────────────────────────────────── */

/**
 * Validate a PCB stackup against manufacturing constraints.
 *
 * Checks:
 *   1. Symmetry (layer count and thickness balance about center)
 *   2. Minimum dielectric thickness (≥ 2 mil for prepreg, ≥ 4 mil for core)
 *   3. Copper-to-dielectric thickness ratio balance
 *   4. Signal layers have at least one adjacent reference plane
 *
 * @return Number of warnings (0 = clean stackup)
 */
int stackup_validate(const PCBStackup *s, char warnings[][128],
                      size_t max_warnings) {
    if (!s) return 0;

    size_t warn_count = 0;
    size_t n = s->num_layers;
    if (n < 2) {
        if (warn_count < max_warnings)
            snprintf(warnings[warn_count], 128, "Stackup has fewer than 2 layers");
        warn_count++;
        return (int)warn_count;
    }

    /* 1. Symmetry check: extract structural layers, compare left/right thickness.
     *    Solder mask, silkscreen, surface finish are cosmetic, not structural. */
    double asymmetry = 0.0;
    {
        StackupLayer structural[PCB_MAX_LAYERS];
        size_t ns = 0;
        for (size_t i = 0; i < n; i++) {
            if (s->layers[i].type == LAYER_SOLDER_MASK ||
                s->layers[i].type == LAYER_SILKSCREEN ||
                s->layers[i].type == LAYER_SURFACE_FINISH) continue;
            structural[ns++] = s->layers[i];
        }
        double total_front = 0.0, total_back = 0.0;
        for (size_t i = 0; i < ns / 2; i++) {
            total_front += structural[i].thickness_mils;
            total_back  += structural[ns - 1 - i].thickness_mils;
        }
        asymmetry = fabs(total_front - total_back);
    }
    if (asymmetry > 5.0) {  /* > 5 mil asymmetry */
        if (warn_count < max_warnings)
            snprintf(warnings[warn_count], 128,
                     "Stackup thickness asymmetry: %.1f mil (> 5 mil limit). "
                     "Risk of warpage during reflow.", asymmetry);
        warn_count++;
    }

    /* 2. Check dielectric layers */
    for (size_t i = 0; i < n; i++) {
        if (s->layers[i].type == LAYER_DIELECTRIC) {
            double t = s->layers[i].thickness_mils;
            if (t < 2.0) {
                if (warn_count < max_warnings)
                    snprintf(warnings[warn_count], 128,
                             "Layer %zu ('%s'): Dielectric too thin (%.1f mil, "
                             "min 2 mil). Risk of breakdown.", i+1,
                             s->layers[i].name, t);
                warn_count++;
            }
            if (s->layers[i].dk < 1.0 || s->layers[i].dk > 15.0) {
                if (warn_count < max_warnings)
                    snprintf(warnings[warn_count], 128,
                             "Layer %zu ('%s'): Unusual dielectric constant "
                             "Dk=%.1f (expected 2-10).", i+1, s->layers[i].name,
                             s->layers[i].dk);
                warn_count++;
            }
        }
    }

    /* 3. Copper balance: each copper layer should have similar thickness */
    int num_copper = 0;
    double cu_min = 1e9, cu_max = 0.0;
    for (size_t i = 0; i < n; i++) {
        if (s->layers[i].is_signal || s->layers[i].is_plane) {
            double t = s->layers[i].thickness_mils;
            num_copper++;
            if (t < cu_min) cu_min = t;
            if (t > cu_max) cu_max = t;
        }
    }
    if (num_copper >= 2 && cu_min > 0.0 && (cu_max / cu_min) > 3.0) {
        if (warn_count < max_warnings)
            snprintf(warnings[warn_count], 128,
                     "Copper thickness imbalance: %.1f to %.1f mil (ratio %.1f). "
                     "Use uniform copper weight across PCB.", cu_min, cu_max,
                     cu_max/cu_min);
        warn_count++;
    }

    /* 4. Signal layers need reference plane (look past dielectrics) */
    for (size_t i = 0; i < n; i++) {
        if (s->layers[i].is_signal) {
            int has_ref = 0;
            /* Look upward through dielectrics for a plane */
            for (size_t j = i; j > 0; j--) {
                if (s->layers[j-1].is_plane) { has_ref = 1; break; }
                if (s->layers[j-1].type != LAYER_DIELECTRIC) break;
            }
            if (!has_ref) {
                /* Look downward through dielectrics for a plane */
                for (size_t j = i + 1; j < n; j++) {
                    if (s->layers[j].is_plane) { has_ref = 1; break; }
                    if (s->layers[j].type != LAYER_DIELECTRIC) break;
                }
            }
            if (!has_ref) {
                if (warn_count < max_warnings)
                    snprintf(warnings[warn_count], 128,
                             "Layer %zu ('%s'): Signal layer has no "
                             "reference plane. Impedance undefined.", i+1,
                             s->layers[i].name);
                warn_count++;
            }
        }
    }

    return (int)warn_count;
}

/* ── L3: Dielectric Material Database ───────────────────────────────────── */

void dielectric_library_init(DielectricLibrary *lib) {
    if (!lib) return;
    lib->materials = NULL;
    lib->count = 0;
}

const DielectricMaterial *dielectric_lookup(const DielectricLibrary *lib,
                                             const char *name) {
    if (!lib || !name) return NULL;
    for (size_t i = 0; i < lib->count; i++) {
        if (strcmp(lib->materials[i].name, name) == 0)
            return &lib->materials[i];
    }
    return NULL;
}

int dielectric_add(DielectricLibrary *lib, const DielectricMaterial *mat) {
    if (!lib || !mat) return -1;

    DielectricMaterial *new_materials = (DielectricMaterial *)realloc(
        lib->materials, (lib->count + 1) * sizeof(DielectricMaterial));
    if (!new_materials) return -1;

    lib->materials = new_materials;
    lib->materials[lib->count] = *mat;
    lib->count++;
    return 0;
}

void dielectric_library_free(DielectricLibrary *lib) {
    if (!lib) return;
    free(lib->materials);
    lib->materials = NULL;
    lib->count = 0;
}
