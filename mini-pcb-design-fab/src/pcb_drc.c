/**
 * pcb_drc.c — Design Rule Checking Engine
 *
 * Implements DRC algorithms for PCB design verification against
 * IPC-2221 rules. Uses spatial search patterns for efficient checking.
 *
 * Knowledge Levels:
 *   L1: DRCRule, DRCViolation structure population
 *   L2: Clearance/creepage concept implementation
 *   L5: DRC check algorithms (trace width, pad spacing, annular ring, etc.)
 *   L6: Complete board DRC report generation
 */

#include "pcb_drc.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* ── L1: Rule Set Initialization ────────────────────────────────────────── */

void drc_init_ipc2221_rules(DRCRuleSet *rule_set, IPCClass board_class,
                             double max_voltage) {
    if (!rule_set) return;
    memset(rule_set, 0, sizeof(DRCRuleSet));
    rule_set->board_class = board_class;
    rule_set->max_voltage = max_voltage;
    rule_set->num_rules = 0;

    DRCRule r;

    /* Min trace width — depends on copper weight and class */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "min_trace_width");
    snprintf(r.description, sizeof(r.description),
             "Minimum trace width on any layer");
    r.min_value = (board_class >= IPC_CLASS_2) ? 6.0 : 8.0; /* mils */
    r.max_value = INFINITY;
    r.preferred_value = 8.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);

    /* Min spacing (trace-to-trace, pad-to-pad) */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "min_spacing");
    snprintf(r.description, sizeof(r.description),
             "Minimum conductor-to-conductor spacing");
    r.min_value = (board_class >= IPC_CLASS_3) ? 6.0 :
                  (board_class >= IPC_CLASS_2) ? 5.0 : 4.0;
    r.max_value = INFINITY;
    r.preferred_value = 8.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);

    /* Min drill diameter */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "min_drill_diameter");
    snprintf(r.description, sizeof(r.description),
             "Minimum finished hole diameter");
    r.min_value = 8.0;  /* 8 mil minimum for standard fab */
    r.max_value = INFINITY;
    r.preferred_value = 12.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);

    /* Min annular ring */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "min_annular_ring");
    snprintf(r.description, sizeof(r.description),
             "Minimum annular ring (pad - drill diameter)/2");
    r.min_value = (board_class >= IPC_CLASS_3) ? 4.0 :
                  (board_class >= IPC_CLASS_2) ? 2.0 : 1.0;
    r.max_value = INFINITY;
    r.preferred_value = 6.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);

    /* Drill-to-copper clearance */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "drill_to_copper");
    snprintf(r.description, sizeof(r.description),
             "Minimum distance from drilled hole edge to any copper");
    r.min_value = (board_class >= IPC_CLASS_3) ? 10.0 : 8.0;
    r.max_value = INFINITY;
    r.preferred_value = 12.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);

    /* Solder mask expansion */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "solder_mask_expansion");
    snprintf(r.description, sizeof(r.description),
             "Solder mask opening expansion beyond pad edge");
    r.min_value = 1.0;
    r.max_value = 6.0;
    r.preferred_value = 3.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 0;  /* Advisory */
    drc_set_rule(rule_set, &r);

    /* Max aspect ratio */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "max_aspect_ratio");
    snprintf(r.description, sizeof(r.description),
             "Maximum via aspect ratio (board thickness / drill diameter)");
    r.min_value = 0.0;
    r.max_value = (board_class >= IPC_CLASS_3) ? 8.0 : 10.0;
    r.preferred_value = 6.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);

    /* Silk-to-mask clearance */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "silk_to_mask");
    snprintf(r.description, sizeof(r.description),
             "Minimum silkscreen to solder mask opening clearance");
    r.min_value = 4.0;
    r.max_value = INFINITY;
    r.preferred_value = 6.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 0;
    drc_set_rule(rule_set, &r);

    /* Board edge clearance */
    memset(&r, 0, sizeof(r));
    snprintf(r.name, sizeof(r.name), "board_edge_clearance");
    snprintf(r.description, sizeof(r.description),
             "Minimum copper to board edge clearance");
    r.min_value = 15.0;
    r.max_value = INFINITY;
    r.preferred_value = 20.0;
    r.class_minimum = IPC_CLASS_1;
    r.is_mandatory = 1;
    drc_set_rule(rule_set, &r);
}

const DRCRule *drc_find_rule(const DRCRuleSet *rule_set, const char *name) {
    if (!rule_set || !name) return NULL;
    for (size_t i = 0; i < rule_set->num_rules; i++) {
        if (strcmp(rule_set->rules[i].name, name) == 0)
            return &rule_set->rules[i];
    }
    return NULL;
}

int drc_set_rule(DRCRuleSet *rule_set, const DRCRule *rule) {
    if (!rule_set || !rule) return -1;
    if (rule_set->num_rules >= DRC_MAX_RULES) return -1;

    /* Check if rule already exists — replace */
    for (size_t i = 0; i < rule_set->num_rules; i++) {
        if (strcmp(rule_set->rules[i].name, rule->name) == 0) {
            rule_set->rules[i] = *rule;
            return 0;
        }
    }

    rule_set->rules[rule_set->num_rules++] = *rule;
    return 0;
}

/* ── L2: IPC-2221 Clearance ─────────────────────────────────────────────── */

/**
 * IPC-2221 electrical clearance (Table 6-2).
 *
 * Clearance increases with:
 *   - Voltage (roughly linear with sqrt(V))
 *   - Altitude (Paschen's law — reduced air pressure lowers breakdown voltage)
 *   - External vs internal (external has lower breakdown)
 *   - Conformal coating (can tighten by 1.5-2x)
 *
 * Simplified formula based on IPC-2221 Table 6-2 data:
 *   Clearance(mils) = base + k_volt·√(V) + k_alt·altitude/10000
 */
double ipc2221_clearance(double voltage, int is_external, int is_coated,
                          double altitude_m) {
    if (voltage <= 0.0) return 0.0;

    /* Base clearance for B1 (external, uncoated, 0-15V): 3.9 mil */
    double base = is_external ? 3.9 : 2.0;
    if (is_coated) base *= 0.6;  /* Conformal coating allows tighter spacing */

    /* Voltage derating factor */
    double v_factor = 0.0;
    if (voltage <= 15.0) v_factor = 0.0;
    else if (voltage <= 30.0) v_factor = 1.0;
    else if (voltage <= 50.0) v_factor = 2.0;
    else if (voltage <= 100.0) v_factor = 4.0;
    else if (voltage <= 150.0) v_factor = 6.0;
    else if (voltage <= 250.0) v_factor = 10.0;
    else if (voltage <= 500.0) v_factor = 20.0;
    else v_factor = 0.05 * voltage;  /* Rough extrapolation */

    /* Altitude derating: +25% per 5000m above 3000m */
    double alt_factor = 1.0;
    if (altitude_m > 3000.0) {
        alt_factor += 0.25 * (altitude_m - 3000.0) / 5000.0;
    }

    return (base + v_factor) * alt_factor;
}

/**
 * Creepage distance per IEC 60664 (simplified).
 *
 * Creepage = f(voltage, pollution degree, CTI).
 *
 * CTI categories:
 *   I:   CTI ≥ 600  (ceramics, glass)
 *   II:  400 ≤ CTI < 600 (phenolic)
 *   IIIa: 175 ≤ CTI < 400 (FR-4 epoxy: ~175-250)
 *   IIIb: 100 ≤ CTI < 175
 *
 * For 230V RMS, Pollution Degree 2, CTI=200:
 *   Creepage ≈ 3.2 mm = 126 mil
 */
double creepage_distance(double voltage_rms, int pollution_degree, double cti) {
    if (voltage_rms <= 0.0) return 0.0;

    /* Base creepage in mm from IEC 60664 Table F.4 (simplified) */
    double base_mm;
    if (voltage_rms <= 50.0) base_mm = 0.5;
    else if (voltage_rms <= 100.0) base_mm = 0.8;
    else if (voltage_rms <= 150.0) base_mm = 1.5;
    else if (voltage_rms <= 250.0) base_mm = 3.0;
    else if (voltage_rms <= 400.0) base_mm = 5.5;
    else if (voltage_rms <= 600.0) base_mm = 8.0;
    else base_mm = 0.013 * voltage_rms;

    /* Pollution degree multiplier */
    double pd_mult = (pollution_degree == 1) ? 0.5 :
                     (pollution_degree == 2) ? 1.0 :
                     (pollution_degree == 3) ? 2.0 : 2.5;

    /* CTI factor (referenced to CTI=400) */
    double cti_factor = 1.0;
    if (cti > 0.0 && cti < 600.0) {
        cti_factor = 400.0 / cti;  /* Lower CTI → larger creepage needed */
    }

    /* Convert mm to mils (1 mm = 39.3701 mil) */
    return base_mm * pd_mult * cti_factor * 39.3701;
}

/* ── L5: DRC Check Implementations ──────────────────────────────────────── */

void drc_check_trace_width(const TraceSegment *traces, size_t num_traces,
                            const DRCRuleSet *rule_set, DRCReport *report) {
    if (!traces || !rule_set || !report || num_traces == 0) return;

    const DRCRule *rule = drc_find_rule(rule_set, "min_trace_width");
    if (!rule) return;

    for (size_t i = 0; i < num_traces; i++) {
        if (traces[i].width < (int32_t)rule->min_value) {
            DRCViolation v;
            memset(&v, 0, sizeof(v));
            snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
            v.severity = rule->is_mandatory ? DRC_ERROR : DRC_WARNING;
            v.location = traces[i].start;
            v.layer = traces[i].layer;
            v.measured_value = (double)traces[i].width;
            v.required_min = rule->min_value;
            v.required_max = rule->max_value;
            v.element1_id = (int32_t)i;
            v.element2_id = -1;
            snprintf(v.description, sizeof(v.description),
                     "Trace %zu: width %.1f mil < %.1f mil minimum",
                     i, v.measured_value, rule->min_value);
            drc_report_add(report, &v);
        }
    }
}

void drc_check_pad_spacing(const Pad *pads, size_t num_pads,
                            const DRCRuleSet *rule_set, DRCReport *report) {
    if (!pads || !rule_set || !report || num_pads < 2) return;

    const DRCRule *rule = drc_find_rule(rule_set, "min_spacing");
    if (!rule) return;

    for (size_t i = 0; i < num_pads; i++) {
        for (size_t j = i + 1; j < num_pads; j++) {
            double clearance = pad_clearance(&pads[i], &pads[j]);
            if (clearance < rule->min_value) {
                DRCViolation v;
                memset(&v, 0, sizeof(v));
                snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
                v.severity = rule->is_mandatory ? DRC_ERROR : DRC_WARNING;
                v.location = pads[i].center;
                v.layer = 0;  /* All layers */
                v.measured_value = clearance;
                v.required_min = rule->min_value;
                v.required_max = rule->max_value;
                v.element1_id = pads[i].pad_id;
                v.element2_id = pads[j].pad_id;
                snprintf(v.description, sizeof(v.description),
                         "Pads %d-%d: spacing %.1f mil < %.1f mil minimum",
                         pads[i].pad_id, pads[j].pad_id,
                         clearance, rule->min_value);
                drc_report_add(report, &v);
            }
        }
    }
}

void drc_check_trace_spacing(const TraceSegment *traces, size_t num_traces,
                              const DRCRuleSet *rule_set, DRCReport *report) {
    if (!traces || !rule_set || !report || num_traces < 2) return;

    const DRCRule *rule = drc_find_rule(rule_set, "min_spacing");
    if (!rule) return;

    for (size_t i = 0; i < num_traces; i++) {
        for (size_t j = i + 1; j < num_traces; j++) {
            /* Only check same-layer traces */
            if (traces[i].layer != traces[j].layer) continue;

            /* Conservative check: endpoint distances */
            double d1 = point_distance(&traces[i].start, &traces[j].start);
            double d2 = point_distance(&traces[i].start, &traces[j].end);
            double d3 = point_distance(&traces[i].end, &traces[j].start);
            double d4 = point_distance(&traces[i].end, &traces[j].end);

            double min_dist = d1;
            if (d2 < min_dist) min_dist = d2;
            if (d3 < min_dist) min_dist = d3;
            if (d4 < min_dist) min_dist = d4;

            double half_sum = (traces[i].width + traces[j].width) / 2.0;
            double clearance = min_dist - half_sum;

            if (clearance < rule->min_value) {
                DRCViolation v;
                memset(&v, 0, sizeof(v));
                snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
                v.severity = rule->is_mandatory ? DRC_ERROR : DRC_WARNING;
                v.location = traces[i].start;
                v.layer = traces[i].layer;
                v.measured_value = clearance;
                v.required_min = rule->min_value;
                v.required_max = rule->max_value;
                v.element1_id = (int32_t)i;
                v.element2_id = (int32_t)j;
                snprintf(v.description, sizeof(v.description),
                         "Traces %zu-%zu on L%d: spacing %.1f mil < %.1f mil",
                         i, j, traces[i].layer, clearance, rule->min_value);
                drc_report_add(report, &v);
            }
        }
    }
}

void drc_check_annular_ring(const Via *vias, size_t num_vias,
                             const DRCRuleSet *rule_set, DRCReport *report) {
    if (!vias || !rule_set || !report || num_vias == 0) return;

    const DRCRule *rule = drc_find_rule(rule_set, "min_annular_ring");
    if (!rule) return;

    for (size_t i = 0; i < num_vias; i++) {
        double ring = annular_ring(&vias[i]);
        if (ring < 0.0 || ring < rule->min_value) {
            DRCViolation v;
            memset(&v, 0, sizeof(v));
            snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
            v.severity = rule->is_mandatory ? DRC_ERROR : DRC_WARNING;
            v.location = vias[i].location;
            v.layer = vias[i].start_layer;
            v.measured_value = (ring < 0.0) ? 0.0 : ring;
            v.required_min = rule->min_value;
            v.required_max = rule->max_value;
            v.element1_id = (int32_t)i;
            v.element2_id = -1;
            snprintf(v.description, sizeof(v.description),
                     "Via %zu: annular ring %.1f mil < %.1f mil minimum "
                     "(pad=%.0f drill=%.0f)",
                     i, v.measured_value, rule->min_value,
                     (double)vias[i].pad_diameter, (double)vias[i].drill_diameter);
            drc_report_add(report, &v);
        }
    }
}

void drc_check_drill_to_copper(const Via *vias, size_t num_vias,
                                const TraceSegment *traces, size_t num_traces,
                                const Pad *pads, size_t num_pads,
                                const DRCRuleSet *rule_set, DRCReport *report) {
    if (!vias || !rule_set || !report || num_vias == 0) return;

    const DRCRule *rule = drc_find_rule(rule_set, "drill_to_copper");
    if (!rule) return;

    for (size_t i = 0; i < num_vias; i++) {
        double drill_radius = vias[i].drill_diameter / 2.0;

        /* Check against traces */
        for (size_t j = 0; j < num_traces; j++) {
            if (vias[i].start_layer != traces[j].layer &&
                vias[i].end_layer != traces[j].layer) continue;

            LineSegment seg = {traces[j].start, traces[j].end};
            double dist = point_to_segment_distance(&vias[i].location, &seg);
            double clearance = dist - drill_radius - traces[j].width/2.0;

            if (clearance < rule->min_value) {
                DRCViolation v;
                memset(&v, 0, sizeof(v));
                snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
                v.severity = rule->is_mandatory ? DRC_ERROR : DRC_WARNING;
                v.location = vias[i].location;
                v.layer = traces[j].layer;
                v.measured_value = clearance;
                v.required_min = rule->min_value;
                v.required_max = rule->max_value;
                v.element1_id = (int32_t)i;
                v.element2_id = (int32_t)j;
                snprintf(v.description, sizeof(v.description),
                         "Via %zu to trace %zu: clearance %.1f mil < %.1f mil",
                         i, j, clearance, rule->min_value);
                drc_report_add(report, &v);
            }
        }

        /* Check against pads */
        for (size_t j = 0; j < num_pads; j++) {
            double dist = point_distance(&vias[i].location, &pads[j].center);
            double pad_radius = (pads[j].width + pads[j].height) / 4.0;
            double clearance = dist - drill_radius - pad_radius;

            if (clearance < rule->min_value) {
                DRCViolation v;
                memset(&v, 0, sizeof(v));
                snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
                v.severity = rule->is_mandatory ? DRC_ERROR : DRC_WARNING;
                v.location = vias[i].location;
                v.layer = 0;
                v.measured_value = clearance;
                v.required_min = rule->min_value;
                v.required_max = rule->max_value;
                v.element1_id = (int32_t)i;
                v.element2_id = (int32_t)j;
                snprintf(v.description, sizeof(v.description),
                         "Via %zu to pad %d: clearance %.1f mil < %.1f mil",
                         i, pads[j].pad_id, clearance, rule->min_value);
                drc_report_add(report, &v);
            }
        }
    }
}

void drc_check_netlist_integrity(const TraceSegment *traces, size_t num_traces,
                                  const Pad *pads, size_t num_pads,
                                  DRCReport *report) {
    if (!report) return;

    /* Build net connectivity map: count pads per net */
    #define MAX_NETS 256
    int net_pad_count[MAX_NETS] = {0};
    int net_trace_count[MAX_NETS] = {0};

    for (size_t i = 0; i < num_pads; i++) {
        int net_id = pads[i].pad_id;
        if (net_id >= 0 && net_id < MAX_NETS) {
            net_pad_count[net_id]++;
        }
    }

    for (size_t i = 0; i < num_traces; i++) {
        int net_id = traces[i].net_id;
        if (net_id >= 0 && net_id < MAX_NETS) {
            net_trace_count[net_id]++;
        }
    }

    /* Check single-pin nets (no connections) */
    for (int net = 0; net < MAX_NETS; net++) {
        if (net_pad_count[net] == 1 && net_trace_count[net] == 0) {
            DRCViolation v;
            memset(&v, 0, sizeof(v));
            snprintf(v.rule_name, sizeof(v.rule_name), "single_pin_net");
            v.severity = DRC_WARNING;
            v.location.x = v.location.y = 0;
            v.layer = 0;
            v.measured_value = (double)net;
            v.required_min = 2.0;
            v.required_max = INFINITY;
            v.element1_id = net;
            v.element2_id = -1;
            snprintf(v.description, sizeof(v.description),
                     "Net %d has only 1 pin and no traces — floating stub", net);
            drc_report_add(report, &v);
        }
    }

    #undef MAX_NETS
}

void drc_check_solder_mask(const Pad *pads, size_t num_pads,
                            double mask_expansion_mils,
                            const DRCRuleSet *rule_set, DRCReport *report) {
    if (!pads || !rule_set || !report || num_pads == 0) return;

    const DRCRule *rule = drc_find_rule(rule_set, "solder_mask_expansion");
    if (!rule) return;

    if (mask_expansion_mils < rule->min_value || mask_expansion_mils > rule->max_value) {
        DRCViolation v;
        memset(&v, 0, sizeof(v));
        snprintf(v.rule_name, sizeof(v.rule_name), "%s", rule->name);
        v.severity = DRC_WARNING;
        v.location.x = v.location.y = 0;
        v.layer = 0;
        v.measured_value = mask_expansion_mils;
        v.required_min = rule->min_value;
        v.required_max = rule->max_value;
        v.element1_id = -1;
        v.element2_id = -1;
        snprintf(v.description, sizeof(v.description),
                 "Solder mask expansion %.1f mil outside [%.1f, %.1f] mil range",
                 mask_expansion_mils, rule->min_value, rule->max_value);
        drc_report_add(report, &v);
    }
}

/* ── L5: DRC Report Management ──────────────────────────────────────────── */

void drc_report_init(DRCReport *report) {
    if (!report) return;
    memset(report, 0, sizeof(DRCReport));
    report->passed = 1;
}

void drc_report_add(DRCReport *report, const DRCViolation *violation) {
    if (!report || !violation) return;
    if (report->num_violations >= DRC_MAX_VIOLATIONS) return;

    report->violations[report->num_violations++] = *violation;

    switch (violation->severity) {
    case DRC_WARNING:  report->num_warnings++; break;
    case DRC_ERROR:    report->num_errors++; report->passed = 0; break;
    case DRC_CRITICAL: report->num_critical++; report->passed = 0; break;
    default: break;
    }
}

void drc_report_print(const DRCReport *report) {
    if (!report) return;

    printf("══════════════════ DRC Report ══════════════════\n");
    printf("Result: %s\n", report->passed ? "PASS ✅" : "FAIL ❌");
    printf("  Violations: %zu total\n", report->num_violations);
    printf("    Critical: %zu\n", report->num_critical);
    printf("    Errors:   %zu\n", report->num_errors);
    printf("    Warnings: %zu\n", report->num_warnings);

    if (report->num_violations > 0) {
        printf("────────────────────────────────────────────────\n");
        for (size_t i = 0; i < report->num_violations; i++) {
            const DRCViolation *v = &report->violations[i];
            const char *sev_str =
                (v->severity == DRC_CRITICAL) ? "CRITICAL" :
                (v->severity == DRC_ERROR)    ? "ERROR"    :
                (v->severity == DRC_WARNING)  ? "WARNING"  : "OK";
            printf("[%s] %s\n", sev_str, v->description);
            printf("       Rule: %s | Measured: %.1f | Required: %.1f-%.1f\n",
                   v->rule_name, v->measured_value, v->required_min, v->required_max);
        }
    }
    printf("════════════════════════════════════════════════\n");
}

static int compare_violations(const void *a, const void *b) {
    const DRCViolation *va = (const DRCViolation *)a;
    const DRCViolation *vb = (const DRCViolation *)b;
    /* Severity descending (critical first) */
    if (va->severity != vb->severity)
        return (int)vb->severity - (int)va->severity;
    /* Then layer ascending */
    return va->layer - vb->layer;
}

void drc_report_sort(DRCReport *report) {
    if (!report || report->num_violations < 2) return;
    qsort(report->violations, report->num_violations,
          sizeof(DRCViolation), compare_violations);
}

size_t drc_report_count_by_rule(const DRCReport *report, const char *rule_name) {
    if (!report || !rule_name) return 0;
    size_t count = 0;
    for (size_t i = 0; i < report->num_violations; i++) {
        if (strcmp(report->violations[i].rule_name, rule_name) == 0)
            count++;
    }
    return count;
}
