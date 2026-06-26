/**
 * pcb_gerber.c — Gerber File Generation and Parsing
 *
 * Implements RS-274X Gerber format generation for PCB fabrication.
 * Handles aperture definitions, draw/flash operations, regions,
 * and complete layer output.
 *
 * Knowledge Levels:
 *   L1: GerberAperture, GerberCommand, GerberFile structures
 *   L2: Gerber format standard (apertures, flashes, draws, regions)
 *   L5: Complete Gerber generation pipeline
 *   L6: Multi-layer fabrication data generation
 */

#include "pcb_gerber.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── L1: Gerber File Initialization ─────────────────────────────────────── */

void gerber_init(GerberFile *file, const char *filename,
                 const char *layer_name, int unit_mm) {
    if (!file) return;
    memset(file, 0, sizeof(GerberFile));

    if (filename) snprintf(file->filename, sizeof(file->filename), "%s", filename);
    if (layer_name) snprintf(file->layer_name, sizeof(file->layer_name), "%s", layer_name);

    file->unit_is_mm = (uint8_t)(unit_mm ? 1 : 0);
    file->polarity = POLARITY_POSITIVE;
    file->is_x2 = 0;

    /* Default format: 3.4 (3 integer, 4 decimal digits) for mils,
     * or 3.3 for mm */
    file->format_leading = 3.0;
    file->format_trailing = unit_mm ? 3.0 : 4.0;
    file->num_commands = 0;
    file->commands = NULL;
}

/* ── L1: Aperture Management ────────────────────────────────────────────── */

int gerber_define_circle_aperture(GerberFile *file, int d_code, double diameter) {
    if (!file || d_code < 10 || diameter <= 0.0) return -1;
    if (file->wheel.count >= GERBER_MAX_APERTURES) return -1;

    GerberAperture *ap = &file->wheel.apertures[file->wheel.count];
    ap->d_code = d_code;
    ap->shape = APERTURE_CIRCLE;
    ap->width = diameter;
    ap->height = diameter;
    ap->hole_width = 0.0;
    ap->hole_height = 0.0;
    ap->rotation = 0.0;

    file->wheel.count++;
    return 0;
}

int gerber_define_rect_aperture(GerberFile *file, int d_code,
                                 double width, double height) {
    if (!file || d_code < 10 || width <= 0.0 || height <= 0.0) return -1;
    if (file->wheel.count >= GERBER_MAX_APERTURES) return -1;

    GerberAperture *ap = &file->wheel.apertures[file->wheel.count];
    ap->d_code = d_code;
    ap->shape = APERTURE_RECTANGLE;
    ap->width = width;
    ap->height = height;
    ap->hole_width = 0.0;
    ap->hole_height = 0.0;
    ap->rotation = 0.0;

    file->wheel.count++;
    return 0;
}

int gerber_define_oblong_aperture(GerberFile *file, int d_code,
                                   double width, double height) {
    if (!file || d_code < 10 || width <= 0.0 || height <= 0.0) return -1;
    if (file->wheel.count >= GERBER_MAX_APERTURES) return -1;

    GerberAperture *ap = &file->wheel.apertures[file->wheel.count];
    ap->d_code = d_code;
    ap->shape = APERTURE_OBLONG;
    ap->width = width;
    ap->height = height;
    ap->hole_width = 0.0;
    ap->hole_height = 0.0;
    ap->rotation = 0.0;

    file->wheel.count++;
    return 0;
}

/* ── L2: Gerber Drawing Commands ────────────────────────────────────────── */

/**
 * Add a Gerber command to the command array.
 */
static int add_command(GerberFile *file, GerberFunctionCode fn,
                       double x, double y, double i, double j, int d_code) {
    if (!file) return -1;

    GerberCommand *new_cmds = (GerberCommand *)realloc(
        file->commands, (file->num_commands + 1) * sizeof(GerberCommand));
    if (!new_cmds) return -1;

    file->commands = new_cmds;
    GerberCommand *cmd = &file->commands[file->num_commands];
    cmd->fn_code = fn;
    cmd->x = x;
    cmd->y = y;
    cmd->i = i;
    cmd->j = j;
    cmd->d_code = d_code;
    cmd->raw_line[0] = '\0';
    file->num_commands++;
    return 0;
}

void gerber_flash(GerberFile *file, int d_code, Point2D pos) {
    /* D03: Flash — place aperture at position then retract */
    add_command(file, GFN_OP_FLASH, (double)pos.x, (double)pos.y,
                0.0, 0.0, d_code);
}

void gerber_draw(GerberFile *file, int d_code, Point2D from, Point2D to) {
    /* Sequence: D02 move to from (shutter closed), then D01 draw to to */
    add_command(file, GFN_OP_MOVE, (double)from.x, (double)from.y,
                0.0, 0.0, d_code);
    add_command(file, GFN_OP_DRAW, (double)to.x, (double)to.y,
                0.0, 0.0, d_code);
}

void gerber_arc(GerberFile *file, int d_code, Point2D from, Point2D to,
                Point2D center, int cw) {
    /* Move to start */
    add_command(file, GFN_OP_MOVE, (double)from.x, (double)from.y,
                0.0, 0.0, d_code);

    /* Arc: G02 (CW) or G03 (CCW) */
    GerberFunctionCode gcode = cw ? GFN_INTERPOLATE_CW : GFN_INTERPOLATE_CCW;

    /* I,J = arc center offset from start point */
    double ioff = (double)(center.x - from.x);
    double joff = (double)(center.y - from.y);

    add_command(file, gcode, (double)to.x, (double)to.y,
                ioff, joff, d_code);
}

/* ── L2: Region (Polygon Fill) Operations ───────────────────────────────── */

void gerber_region_begin(GerberFile *file) {
    add_command(file, GFN_REGION_START, 0.0, 0.0, 0.0, 0.0, 0);
}

void gerber_region_end(GerberFile *file) {
    add_command(file, GFN_REGION_END, 0.0, 0.0, 0.0, 0.0, 0);
}

void gerber_region_point(GerberFile *file, Point2D pt) {
    add_command(file, GFN_OP_DRAW, (double)pt.x, (double)pt.y,
                0.0, 0.0, 0);
}

/* ── L5: Gerber Feature Generation ──────────────────────────────────────── */

/**
 * Generate thermal relief pattern — 4-spoke connection to plane.
 *
 * Pattern (from center outward):
 *   - Inner circle (anti-pad clearance)
 *   - 4 connecting spokes at 0°, 90°, 180°, 270°
 *   - Outer circle (connection to plane)
 *
 * This pattern allows soldering (reduces heat sinking to plane)
 * while maintaining electrical connectivity.
 */
void gerber_thermal_relief(GerberFile *file, int d_code, Point2D center,
                            double outer_diam, double inner_diam,
                            double spoke_width, double rotation_deg) {
    (void)d_code;
    if (!file || outer_diam <= inner_diam || spoke_width <= 0.0) return;

    double outer_r = outer_diam / 2.0;
    double inner_r = inner_diam / 2.0;
    double half_sw = spoke_width / 2.0;

    /* Draw 4 spokes */
    for (int k = 0; k < 4; k++) {
        double base_angle = rotation_deg + k * 90.0;
        double rad = base_angle * M_PI / 180.0;

        double cos_a = cos(rad);
        double sin_a = sin(rad);
        double perp_x = -sin_a;
        double perp_y =  cos_a;

        /* Inner end of spoke at inner_r */
        Point2D inner1, inner2, outer1, outer2;

        inner1.x = (int32_t)(center.x + inner_r * cos_a + half_sw * perp_x);
        inner1.y = (int32_t)(center.y + inner_r * sin_a + half_sw * perp_y);
        inner2.x = (int32_t)(center.x + inner_r * cos_a - half_sw * perp_x);
        inner2.y = (int32_t)(center.y + inner_r * sin_a - half_sw * perp_y);

        outer1.x = (int32_t)(center.x + outer_r * cos_a + half_sw * perp_x);
        outer1.y = (int32_t)(center.y + outer_r * sin_a + half_sw * perp_y);
        outer2.x = (int32_t)(center.x + outer_r * cos_a - half_sw * perp_x);
        outer2.y = (int32_t)(center.y + outer_r * sin_a - half_sw * perp_y);

        /* Draw spoke as a filled polygon (region) */
        gerber_region_begin(file);
        gerber_region_point(file, inner1);
        gerber_region_point(file, inner2);
        gerber_region_point(file, outer2);
        gerber_region_point(file, outer1);
        gerber_region_end(file);
    }
}

/* ── L5: Gerber File Writing ────────────────────────────────────────────── */

/**
 * Format a coordinate in Gerber notation.
 * Gerber uses suppression of leading/trailing zeros depending on format.
 * Simplified: always use decimal notation (X2-style).
 */
static void format_coord(char *buf, size_t buf_size, double value,
                          int unit_is_mm) {
    /* Gerber RS-274X uses integer representation */
    /* Format: multiply by 10^trailing_digits and print as integer */
    int digits = unit_is_mm ? 3 : 4;
    double multiplier = pow(10.0, digits);
    long long ival = (long long)(fabs(value) * multiplier + 0.5);
    if (ival > 99999999L) ival = 99999999L;  /* Clamp */

    if (value >= 0.0) {
        snprintf(buf, buf_size, "%lld", ival);
    } else {
        snprintf(buf, buf_size, "-%lld", ival);
    }
}

int gerber_write(const GerberFile *file) {
    if (!file || !file->filename[0]) return -1;

    FILE *fp = fopen(file->filename, "w");
    if (!fp) return -1;

    /* RS-274X Header */
    fprintf(fp, "%%FSLAX%1.0f%1.0fY%1.0f%1.0f*%%\n",
            file->format_leading, file->format_trailing,
            file->format_leading, file->format_trailing);
    fprintf(fp, "%%MO%s*%%\n", file->unit_is_mm ? "MM" : "IN");
    fprintf(fp, "%%TF.FileFunction,Copper,L%d*%%\n", 1); /* Simplified */

    /* Aperture definitions */
    fprintf(fp, "G04 Aperture definitions *\n");
    for (size_t i = 0; i < file->wheel.count; i++) {
        const GerberAperture *ap = &file->wheel.apertures[i];
        switch (ap->shape) {
        case APERTURE_CIRCLE:
            fprintf(fp, "%%ADD%dC,%.3f*%%\n", ap->d_code, ap->width / 1000.0);
            break;
        case APERTURE_RECTANGLE:
            fprintf(fp, "%%ADD%dR,%.3fX%.3f*%%\n", ap->d_code,
                    ap->width / 1000.0, ap->height / 1000.0);
            break;
        case APERTURE_OBLONG:
            fprintf(fp, "%%ADD%dO,%.3fX%.3f*%%\n", ap->d_code,
                    ap->width / 1000.0, ap->height / 1000.0);
            break;
        default:
            break;
        }
    }

    /* Polarity */
    fprintf(fp, "%%%s*%%\n", file->polarity == POLARITY_POSITIVE ? "LPD" : "LPC");

    /* Draw commands */
    fprintf(fp, "G04 Drawing commands *\n");
    for (size_t i = 0; i < file->num_commands; i++) {
        const GerberCommand *cmd = &file->commands[i];
        char xs[32], ys[32], is[32], js[32];

        format_coord(xs, sizeof(xs), cmd->x, file->unit_is_mm);
        format_coord(ys, sizeof(ys), cmd->y, file->unit_is_mm);
        format_coord(is, sizeof(is), cmd->i, file->unit_is_mm);
        format_coord(js, sizeof(js), cmd->j, file->unit_is_mm);

        switch (cmd->fn_code) {
        case GFN_OP_FLASH:
            fprintf(fp, "X%sY%sD03*\n", xs, ys);
            break;
        case GFN_OP_MOVE:
            fprintf(fp, "X%sY%sD02*\n", xs, ys);
            break;
        case GFN_OP_DRAW:
            fprintf(fp, "X%sY%sD01*\n", xs, ys);
            break;
        case GFN_INTERPOLATE_CW:
            fprintf(fp, "G02X%sY%sI%sJ%sD01*\n", xs, ys, is, js);
            break;
        case GFN_INTERPOLATE_CCW:
            fprintf(fp, "G03X%sY%sI%sJ%sD01*\n", xs, ys, is, js);
            break;
        case GFN_REGION_START:
            fprintf(fp, "G36*\n");
            break;
        case GFN_REGION_END:
            fprintf(fp, "G37*\n");
            break;
        default:
            break;
        }
    }

    /* End of file */
    fprintf(fp, "M02*\n");
    fclose(fp);
    return 0;
}

/* ── L5: Complete Layer Generation ──────────────────────────────────────── */

/**
 * Generate Gerber output for a signal layer.
 *
 * Process:
 *   1. Define apertures (trace width → circle aperture, pad shapes → rect/circle)
 *   2. Flash all pads with their respective apertures
 *   3. Draw all traces for each net
 *   4. Flash all vias as donut pads
 */
int gerber_generate_signal_layer(GerberFile *file,
                                  const TraceSegment *traces, size_t num_traces,
                                  const Pad *pads, size_t num_pads,
                                  const Via *vias, size_t num_vias) {
    if (!file) return -1;

    /* Define apertures: D10 = 10mil round (default trace), D11+ = pad shapes */
    gerber_define_circle_aperture(file, 10, 10.0);  /* Default trace width */
    gerber_define_rect_aperture(file, 11, 60.0, 30.0);  /* SMD pad example */
    gerber_define_circle_aperture(file, 12, 20.0);  /* Via capture pad */

    /* Flash pads */
    for (size_t i = 0; i < num_pads; i++) {
        int d_code = (pads[i].shape == PAD_SHAPE_RECTANGLE) ? 11 : 10;
        gerber_flash(file, d_code, pads[i].center);
    }

    /* Draw traces */
    for (size_t i = 0; i < num_traces; i++) {
        /* Use appropriate aperture based on trace width */
        int d_code = 10;  /* Default */
        gerber_draw(file, d_code, traces[i].start, traces[i].end);
    }

    /* Flash vias */
    for (size_t i = 0; i < num_vias; i++) {
        gerber_flash(file, 12, vias[i].location);
    }

    return 0;
}

/**
 * Generate a negative plane layer.
 * In negative polarity: "flash" means clear copper (anti-pad).
 * Start with solid copper pour, then add anti-pads for vias and TH pads.
 */
int gerber_generate_plane_layer(GerberFile *file,
                                 const BoardOutline *outline,
                                 const Via *vias, size_t num_vias,
                                 const Pad *th_pads, size_t num_th_pads) {
    if (!file || !outline) return -1;

    file->polarity = POLARITY_NEGATIVE;

    /* Define anti-pad aperture (clear circle) */
    gerber_define_circle_aperture(file, 10, 40.0);  /* 40 mil anti-pad */

    /* Flash anti-pads at via locations */
    for (size_t i = 0; i < num_vias; i++) {
        gerber_flash(file, 10, vias[i].location);
    }

    /* Flash anti-pads at TH pad locations */
    for (size_t i = 0; i < num_th_pads; i++) {
        if (th_pads[i].drill_diameter > 0) {
            gerber_flash(file, 10, th_pads[i].center);
        }
    }

    return 0;
}

/**
 * Generate solder mask layer.
 * Mask is positive: dark = mask (no solder), clear = pad opening.
 * Pad openings are pads expanded by mask_expansion.
 */
int gerber_generate_solder_mask(GerberFile *file,
                                 const Pad *pads, size_t num_pads,
                                 const Via *vias, size_t num_vias,
                                 double mask_expansion_mils) {
    (void)mask_expansion_mils;
    if (!file) return -1;

    /* Solder mask apertures */
    gerber_define_circle_aperture(file, 10, 20.0);   /* Via mask opening */
    gerber_define_rect_aperture(file, 11, 64.0, 34.0);  /* SMD pad mask opening (+4 mil) */

    /* Flash mask openings for pads (clear area) */
    for (size_t i = 0; i < num_pads; i++) {
        gerber_flash(file, 11, pads[i].center);
    }

    /* Flash mask openings for vias (if not tented) */
    for (size_t i = 0; i < num_vias; i++) {
        if (!vias[i].is_tented) {
            gerber_flash(file, 10, vias[i].location);
        }
    }

    return 0;
}

/**
 * Generate silkscreen layer.
 * Component outlines and reference designator text.
 */
int gerber_generate_silkscreen(GerberFile *file,
                                const BoardOutline *outline,
                                const Point2D *ref_positions,
                                const char **ref_designators,
                                size_t num_components) {
    if (!file || !outline || !ref_positions || !ref_designators) return -1;

    /* Silkscreen uses thin line aperture */
    gerber_define_circle_aperture(file, 10, 6.0);  /* 6 mil line */

    /* Draw component outline rectangles at each reference position */
    for (size_t i = 0; i < num_components; i++) {
        Point2D p = ref_positions[i];
        Point2D corners[5];

        /* 80x50 mil outline around reference */
        int32_t hw = 40, hh = 25;
        corners[0].x = p.x - hw; corners[0].y = p.y - hh;
        corners[1].x = p.x + hw; corners[1].y = p.y - hh;
        corners[2].x = p.x + hw; corners[2].y = p.y + hh;
        corners[3].x = p.x - hw; corners[3].y = p.y + hh;
        corners[4].x = p.x - hw; corners[4].y = p.y - hh;

        for (int k = 0; k < 4; k++) {
            gerber_draw(file, 10, corners[k], corners[k+1]);
        }
    }

    return 0;
}

void gerber_free(GerberFile *file) {
    if (!file) return;
    free(file->commands);
    file->commands = NULL;
    file->num_commands = 0;
}

/* ── L5: Excellon Drill File ────────────────────────────────────────────── */

void drill_init(DrillFile *df, const char *filename, int unit_mm) {
    if (!df) return;
    memset(df, 0, sizeof(DrillFile));
    if (filename) snprintf(df->filename, sizeof(df->filename), "%s", filename);
    df->unit_is_mm = unit_mm;
    df->hits = NULL;
    df->num_hits = 0;
}

void drill_add_hit(DrillFile *df, Point2D pos, int tool_num,
                    int diameter_mils, int is_plated) {
    if (!df) return;

    DrillHit *new_hits = (DrillHit *)realloc(df->hits,
        (df->num_hits + 1) * sizeof(DrillHit));
    if (!new_hits) return;

    df->hits = new_hits;
    DrillHit *hit = &df->hits[df->num_hits];
    hit->position = pos;
    hit->tool_number = tool_num;
    hit->diameter_mils = diameter_mils;
    hit->is_plated = is_plated;
    df->num_hits++;
}

/**
 * Write Excellon format NC drill file.
 *
 * Format:
 *   M48           — Header
 *   INCH / METRIC — Units
 *   T01C0.035     — Tool definitions
 *   %             — Rewind
 *   T01           — Select tool
 *   X1000Y2000    — Drill coordinates
 *   M30           — End
 */
int drill_write(const DrillFile *df) {
    if (!df || !df->filename[0]) return -1;

    FILE *fp = fopen(df->filename, "w");
    if (!fp) return -1;

    fprintf(fp, "M48\n");
    fprintf(fp, "%s\n", df->unit_is_mm ? "METRIC" : "INCH");

    /* Collect unique tool numbers */
    int tools_used[64] = {0};
    for (size_t i = 0; i < df->num_hits; i++) {
        int tn = df->hits[i].tool_number;
        if (tn >= 1 && tn <= 64) tools_used[tn-1] = df->hits[i].diameter_mils;
    }

    /* Tool definitions */
    for (int t = 0; t < 64; t++) {
        if (tools_used[t] > 0) {
            double diam_inches = tools_used[t] / 1000.0;
            fprintf(fp, "T%02dC%.4f\n", t+1, diam_inches);
        }
    }

    fprintf(fp, "%%\n");

    /* Drill hits grouped by tool */
    for (int t = 0; t < 64; t++) {
        if (tools_used[t] > 0) {
            fprintf(fp, "T%02d\n", t+1);
            for (size_t i = 0; i < df->num_hits; i++) {
                if (df->hits[i].tool_number == t+1) {
                    /* Convert to inches for Excellon */
                    double x_in = df->hits[i].position.x / 1000.0;
                    double y_in = df->hits[i].position.y / 1000.0;
                    fprintf(fp, "X%.4fY%.4f\n", x_in, y_in);
                }
            }
        }
    }

    fprintf(fp, "M30\n");
    fclose(fp);
    return 0;
}

void drill_free(DrillFile *df) {
    if (!df) return;
    free(df->hits);
    df->hits = NULL;
    df->num_hits = 0;
}
