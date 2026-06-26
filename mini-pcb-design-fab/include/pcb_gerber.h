/**
 * pcb_gerber.h — Gerber File Format (L2 Concepts, L5 Algorithms)
 *
 * Gerber RS-274X and X2 (extended Gerber) format generation and parsing.
 * Gerber is the de facto standard vector format for PCB fabrication
 * (Ucamco specification, previously RS-274D/RS-274X).
 *
 * Reference: Ucamco Gerber Format Specification (Rev. 2021.11)
 * Reference: Gerber X2 specification (adds metadata/attributes)
 *
 * Also includes Excellon drill file format (NC drill).
 *
 * Knowledge Levels:
 *   L1: GerberAperture, GerberCommand definitions
 *   L2: Gerber format concept (apertures, flashes, draws, regions)
 *   L5: Gerber parsing and generation algorithms
 *   L6: Full PCB fabrication output generation
 */

#ifndef PCB_GERBER_H
#define PCB_GERBER_H

#include "pcb_geometry.h"
#include <stdio.h>
#include <stdint.h>

/* ── L1: Gerber Aperture Types ─────────────────────────────────────────── */

/** Gerber aperture shape enumeration. */
typedef enum {
    APERTURE_CIRCLE     = 'C',
    APERTURE_RECTANGLE  = 'R',
    APERTURE_OBLONG     = 'O',
    APERTURE_POLYGON    = 'P',
    APERTURE_MACRO      = 'M'   /**< Custom macro-defined shape */
} GerberApertureShape;

/** Gerber aperture definition (D-code).
 *  Apertures define the "pen" shape for drawing and flashing. */
typedef struct {
    int     d_code;           /**< Aperture number (D10-D999, D10+ are custom) */
    GerberApertureShape shape;
    double  width;            /**< X dimension in mils */
    double  height;           /**< Y dimension in mils (same as width for circle) */
    double  hole_width;       /**< Hole X dimension in mils (0 for solid) */
    double  hole_height;      /**< Hole Y dimension in mils */
    double  rotation;         /**< Rotation in degrees */
} GerberAperture;

/** Aperture macro — a compound aperture built from primitives.
 *  Macros are defined with AM (Aperture Macro) commands. */
typedef struct {
    char    name[32];
    char    definition[512];  /**< Raw macro definition string */
} GerberMacro;

/** Aperture wheel (list of all defined apertures). */
#define GERBER_MAX_APERTURES 256

typedef struct {
    GerberAperture apertures[GERBER_MAX_APERTURES];
    size_t         count;
} GerberApertureWheel;

/* ── L1: Gerber Function Codes ─────────────────────────────────────────── */

/** Gerber plot operation / function code.
 *  These are numerical codes used internally; the actual Gerber
 *  G-codes and D-codes are emitted as text. */
typedef enum {
    GFN_INTERPOLATE_LINEAR   = 1,   /**< G01: Linear interpolation */
    GFN_INTERPOLATE_CW       = 2,   /**< G02: Clockwise circular */
    GFN_INTERPOLATE_CCW      = 3,   /**< G03: Counter-clockwise circular */
    GFN_COMMENT              = 4,   /**< G04: Comment */
    GFN_REGION_START         = 5,   /**< G36: Begin region statement */
    GFN_REGION_END           = 6,   /**< G37: End region statement */
    GFN_SET_UNIT_INCH        = 7,   /**< G70: Inch units */
    GFN_SET_UNIT_MM          = 8,   /**< G71: mm units */
    GFN_SET_NOTATION_ABS     = 9,   /**< G90: Absolute notation */
    GFN_SET_NOTATION_INCR    = 10,  /**< G91: Incremental notation */
    GFN_OP_FLASH             = 20,  /**< D03: Flash aperture */
    GFN_OP_MOVE              = 21,  /**< D02: Move (shutter closed) */
    GFN_OP_DRAW              = 22   /**< D01: Draw (shutter open) */
} GerberFunctionCode;

/** A single Gerber command line. */
typedef struct {
    GerberFunctionCode fn_code;
    double  x;              /**< X coordinate in current units */
    double  y;              /**< Y coordinate */
    double  i;              /**< Arc center X offset (for G02/G03) */
    double  j;              /**< Arc center Y offset */
    int     d_code;         /**< D-code (D01-D03 are operations, D10+ are apertures) */
    char    raw_line[256];  /**< Original parsed line */
} GerberCommand;

/* ── L1: Gerber Layer Output ───────────────────────────────────────────── */

/** Image polarity for a Gerber layer. */
typedef enum {
    POLARITY_POSITIVE = 0,  /**< Dark = copper */
    POLARITY_NEGATIVE = 1   /**< Clear = copper (used for plane layers) */
} GerberPolarity;

/** Complete Gerber file representation. */
typedef struct {
    char             filename[256];   /**< Output filename */
    char             layer_name[32];  /**< Layer name in metadata */
    GerberApertureWheel wheel;        /**< Defined apertures */
    GerberCommand    *commands;       /**< Array of parsed commands */
    size_t           num_commands;
    GerberPolarity   polarity;        /**< Image polarity */
    int              is_x2;           /**< 1 if Gerber X2 format */
    double           format_leading;  /**< Coordinate format: integer digits */
    double           format_trailing; /**< Coordinate format: decimal digits */
    uint8_t          unit_is_mm;      /**< 1 = mm, 0 = inch */
} GerberFile;

/* ── L5: Gerber Generation ─────────────────────────────────────────────── */

/**
 * Initialize a Gerber file with standard RS-274X header.
 *
 * @param file Output Gerber file structure
 * @param filename Output filename (e.g., "board.GTL")
 * @param layer_name Layer name for metadata
 * @param unit_mm 1 for mm, 0 for inch
 */
void gerber_init(GerberFile *file, const char *filename,
                 const char *layer_name, int unit_mm);

/**
 * Define a standard circular aperture (e.g., D10 = 10 mil round).
 */
int gerber_define_circle_aperture(GerberFile *file, int d_code, double diameter);

/**
 * Define a rectangular aperture.
 */
int gerber_define_rect_aperture(GerberFile *file, int d_code,
                                 double width, double height);

/**
 * Define an oblong (rounded rectangle) aperture.
 */
int gerber_define_oblong_aperture(GerberFile *file, int d_code,
                                   double width, double height);

/**
 * Add a flash command (place aperture at point).
 */
void gerber_flash(GerberFile *file, int d_code, Point2D pos);

/**
 * Add a draw command (trace line from current position to new position).
 * Current position tracked internally.
 */
void gerber_draw(GerberFile *file, int d_code, Point2D from, Point2D to);

/**
 * Add a circular arc draw (G02/G03).
 *
 * @param cw 1 for clockwise (G02), 0 for counter-clockwise (G03)
 */
void gerber_arc(GerberFile *file, int d_code, Point2D from, Point2D to,
                Point2D center, int cw);

/**
 * Start a region (polygon fill) definition.
 */
void gerber_region_begin(GerberFile *file);

/**
 * End a region definition.
 */
void gerber_region_end(GerberFile *file);

/**
 * Add a region outline point.
 */
void gerber_region_point(GerberFile *file, Point2D pt);

/**
 * Generate a thermal relief pad pattern (spoked connection to plane).
 * Standard 4-spoke pattern, spoke width typically 10-20 mils.
 *
 * @param file Gerber file
 * @param d_code Aperture for drawing spokes
 * @param center Pad center
 * @param outer_diam Outer diameter of thermal relief
 * @param inner_diam Inner diameter (drill/pad)
 * @param spoke_width Width of each spoke
 * @param rotation_deg Rotation of spoke pattern
 */
void gerber_thermal_relief(GerberFile *file, int d_code, Point2D center,
                            double outer_diam, double inner_diam,
                            double spoke_width, double rotation_deg);

/**
 * Write the complete Gerber file to disk.
 * Includes header, apertures, all commands, and M02 end marker.
 *
 * @return 0 on success, -1 on file error
 */
int gerber_write(const GerberFile *file);

/**
 * Generate Gerber output for a complete PCB signal layer.
 *
 * @param file Output Gerber file (pre-initialized)
 * @param traces Array of trace segments
 * @param num_traces Count
 * @param pads Array of pads
 * @param num_pads Count
 * @param vias Array of vias (for pad generation)
 * @param num_vias Count
 * @return 0 on success
 */
int gerber_generate_signal_layer(GerberFile *file,
                                  const TraceSegment *traces, size_t num_traces,
                                  const Pad *pads, size_t num_pads,
                                  const Via *vias, size_t num_vias);

/**
 * Generate a negative plane layer (copper pour with anti-pads).
 */
int gerber_generate_plane_layer(GerberFile *file,
                                 const BoardOutline *outline,
                                 const Via *vias, size_t num_vias,
                                 const Pad *th_pads, size_t num_th_pads);

/**
 * Generate solder mask layer (positive polarity: mask = dark).
 * Standard expansion: pads opened by +4 mil from copper pad edge.
 */
int gerber_generate_solder_mask(GerberFile *file,
                                 const Pad *pads, size_t num_pads,
                                 const Via *vias, size_t num_vias,
                                 double mask_expansion_mils);

/**
 * Generate silkscreen layer with component outlines and reference designators.
 */
int gerber_generate_silkscreen(GerberFile *file,
                                const BoardOutline *outline,
                                const Point2D *ref_positions,
                                const char **ref_designators,
                                size_t num_components);

/**
 * Free Gerber file resources.
 */
void gerber_free(GerberFile *file);

/* ── L1: Excellon Drill Format ─────────────────────────────────────────── */

/** A single drill hit. */
typedef struct {
    Point2D position;      /**< Drill position */
    int32_t tool_number;   /**< Tool (drill bit) number */
    int32_t diameter_mils; /**< Finished hole diameter in mils */
    int     is_plated;     /**< 1 = PTH, 0 = NPTH */
} DrillHit;

/** Excellon drill file representation. */
typedef struct {
    char      filename[256];
    DrillHit *hits;
    size_t    num_hits;
    int       unit_is_mm;   /**< 1 = mm, 0 = inch */
} DrillFile;

/** Initialize a drill file. */
void drill_init(DrillFile *df, const char *filename, int unit_mm);

/** Add a drill hit. */
void drill_add_hit(DrillFile *df, Point2D pos, int tool_num,
                    int diameter_mils, int is_plated);

/** Write Excellon drill file (M48 header, tool definitions, hits, M30 end). */
int drill_write(const DrillFile *df);

/** Free drill file resources. */
void drill_free(DrillFile *df);

#endif /* PCB_GERBER_H */
