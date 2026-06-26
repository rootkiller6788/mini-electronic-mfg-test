/**
 * pcb_geometry.h — PCB Geometric Primitives (L1 Definitions)
 *
 * Defines the fundamental geometric entities used throughout PCB design:
 * points, segments, arcs, pads, traces, vias, and board outlines.
 *
 * Reference: IPC-2221 Generic Standard on Printed Board Design
 * Reference: IPC-7351 Land Pattern Standard
 *
 * Knowledge Levels:
 *   L1: Core definitions (Point2D, TraceSegment, Via, Pad, BoardOutline)
 *   L2: Core concepts (clearance, annular ring, aspect ratio)
 *   L3: Mathematical structures (2D geometry, distance calculations)
 */

#ifndef PCB_GEOMETRY_H
#define PCB_GEOMETRY_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>

/* ── L1: Fundamental Geometric Types ───────────────────────────────────── */

/** Point in 2D PCB space (units: mils = 0.001 inch, industry standard).
 *  All coordinates stored in integer mils for exact representation;
 *  PCB fabrication tolerances are typically ±2 mil for standard processes. */
typedef struct {
    int32_t x;  /**< X-coordinate in mils (0.001 inch) */
    int32_t y;  /**< Y-coordinate in mils (0.001 inch) */
} Point2D;

/** Line segment defined by two endpoints. */
typedef struct {
    Point2D start;
    Point2D end;
} LineSegment;

/** Circular arc (part of a pad or routing feature).
 *  Defined by center, radius, start angle, and sweep angle in degrees.
 *  Angles follow right-hand rule: 0° = +X axis, 90° = +Y axis. */
typedef struct {
    Point2D center;
    int32_t radius;      /**< Radius in mils */
    double   start_angle; /**< Start angle in degrees (0-360) */
    double   sweep_angle; /**< Sweep angle in degrees (-360 to +360) */
} CircularArc;

/** Rectangular bounding box, axis-aligned. */
typedef struct {
    Point2D lower_left;
    Point2D upper_right;
} BoundingBox;

/* ── L1: Board Level Geometry ──────────────────────────────────────────── */

/** Board shape outline, defined as a closed polygon.
 *  Vertices must be listed in counter-clockwise order (Gerber standard). */
typedef struct {
    Point2D *vertices;   /**< Array of vertices */
    size_t   num_vertices; /**< Number of vertices (≥ 3) */
} BoardOutline;

/** Placement outline — keeps components within board bounds with clearance. */
typedef struct {
    BoardOutline outer;      /**< Board periphery */
    BoardOutline cutouts[8]; /**< Internal cutouts/slots (e.g., for connectors) */
    size_t       num_cutouts;
} BoardShape;

/* ── L1: Pad Types (IPC-7351 land patterns) ────────────────────────────── */

/** Pad shape enumeration for surface-mount and through-hole pads. */
typedef enum {
    PAD_SHAPE_RECTANGLE   = 0,
    PAD_SHAPE_ROUND       = 1,
    PAD_SHAPE_OBLONG      = 2,  /**< Rounded rectangle */
    PAD_SHAPE_OCTAGON     = 3,
    PAD_SHAPE_CUSTOM      = 4   /**< Polygon defined by vertices */
} PadShape;

/** Copper pad definition.
 *  All dimensions follow IPC-7351: width/height include solder fillet allowance. */
typedef struct {
    Point2D  center;      /**< Pad center in mils */
    int32_t  width;       /**< Pad width in mils (X dimension) */
    int32_t  height;      /**< Pad height in mils (Y dimension) */
    PadShape shape;
    double   rotation;    /**< Rotation angle in degrees about center */
    int32_t  drill_diameter; /**< 0 for SMD, >0 for PTH pad drill size in mils */
    int32_t  pad_id;      /**< Netlist pad identifier */
} Pad;

/* ── L1: Via Types ─────────────────────────────────────────────────────── */

/** Via type classification.
 *  The aspect ratio (board_thickness / drill_diameter) must satisfy
 *  fabrication limits (typically ≤ 10:1 for standard, ≤ 15:1 for advanced). */
typedef enum {
    VIA_THROUGH     = 0,  /**< Plated through-hole via, all layers */
    VIA_BLIND       = 1,  /**< Connects outer layer to inner layer(s) */
    VIA_BURIED      = 2,  /**< Connects inner layers only, invisible externally */
    VIA_MICROVIA    = 3,  /**< Laser-drilled, typically ≤ 6 mil diameter, 1-2 layer span */
    VIA_STACKED     = 4,  /**< Multiple microvias stacked vertically */
    VIA_STAGGERED   = 5,  /**< Microvias offset on adjacent layers */
    VIA_TENTED      = 6,  /**< Through via covered by solder mask */
    VIA_PLUGGED     = 7   /**< Via filled with non-conductive epoxy (via-in-pad) */
} ViaType;

/** Via structure — vertical interconnect between layers. */
typedef struct {
    Point2D  location;       /**< Via center in mils */
    int32_t  drill_diameter; /**< Finished hole diameter in mils */
    int32_t  pad_diameter;   /**< Capture pad diameter in mils (top/bottom) */
    int32_t  antipad_diameter; /**< Antipad (clearance) diameter on inner planes */
    int32_t  start_layer;    /**< First connected layer index */
    int32_t  end_layer;      /**< Last connected layer index */
    ViaType  type;
    uint8_t  is_tented:1;    /**< Whether solder mask covers the via */
    uint8_t  is_filled:1;    /**< Whether via is filled (epoxy/copper) */
} Via;

/* ── L1: Trace Geometry ────────────────────────────────────────────────── */

/** Trace segment: a straight copper connection between two points. */
typedef struct {
    Point2D start;
    Point2D end;
    int32_t width;        /**< Trace width in mils (parallel to start-end) */
    int32_t layer;        /**< Layer index (0 = top, counting down) */
    int32_t net_id;       /**< Net identifier */
} TraceSegment;

/** Teardrop reinforcement at pad-to-trace junction.
 *  Reduces stress concentration and improves reliability under thermal cycling. */
typedef struct {
    Point2D pad_center;
    int32_t pad_radius;
    int32_t trace_width;
    double   angle;       /**< Angle of trace approach in degrees */
    int32_t extension;    /**< Teardrop extension length in mils */
} Teardrop;

/* ── L2: Core Geometric Operations ─────────────────────────────────────── */

/**
 * Compute Euclidean distance between two points.
 * Complexity: O(1).
 *
 * @return distance in mils (double for precision in sqrt)
 */
static inline double point_distance(const Point2D *a, const Point2D *b) {
    double dx = (double)(b->x - a->x);
    double dy = (double)(b->y - a->y);
    return sqrt(dx * dx + dy * dy);
}

/**
 * Check if point p lies within bounding box b.
 * Complexity: O(1).
 */
static inline int point_in_bbox(const Point2D *p, const BoundingBox *b) {
    return (p->x >= b->lower_left.x && p->x <= b->upper_right.x &&
            p->y >= b->lower_left.y && p->y <= b->upper_right.y);
}

/**
 * Minimum edge-to-edge distance between two rectangular pads.
 * This is the clearance distance used in DRC checks.
 * Complexity: O(1).
 */
double pad_clearance(const Pad *a, const Pad *b);

/**
 * Compute annular ring width: (pad_diameter - drill_diameter) / 2.
 * IPC-2221 requires ≥ 2 mil minimum annular ring for Class 2.
 *
 * @return annular ring in mils, or -1 if invalid (drill > pad)
 */
static inline double annular_ring(const Via *v) {
    if (v->drill_diameter >= v->pad_diameter) return -1.0;
    return (double)(v->pad_diameter - v->drill_diameter) / 2.0;
}

/**
 * Via aspect ratio = total board thickness / drill diameter.
 * Standard fabrication: ≤ 10:1; advanced (microvia): ≤ 1:1 per layer.
 *
 * @param board_thickness Total board thickness in mils
 * @param drill_diameter Drill diameter in mils
 * @return aspect ratio, or INFINITY if drill is zero
 */
static inline double via_aspect_ratio(int32_t board_thickness,
                                       int32_t drill_diameter) {
    if (drill_diameter <= 0) return INFINITY;
    return (double)board_thickness / (double)drill_diameter;
}

/**
 * IPC-2221 trace width for given current (external layer, 1 oz copper).
 *
 * I = k * ΔT^b1 * A^b2   where A is cross-sectional area.
 * For external traces: k=0.048, b1=0.44, b2=0.725 (IPC-2221).
 *
 * @param current Current in amperes
 * @param temp_rise Allowed temperature rise in °C (typically 10°C)
 * @param copper_weight Copper weight in oz/ft² (1.0 = standard)
 * @return Required trace width in mils
 */
double ipc2221_trace_width_external(double current, double temp_rise,
                                     double copper_weight);

/**
 * IPC-2221 trace width for internal layers.
 * For internal traces: k=0.024, b1=0.44, b2=0.725.
 */
double ipc2221_trace_width_internal(double current, double temp_rise,
                                     double copper_weight);

/**
 * Current-carrying capacity given trace geometry (inverse of width formula).
 * I = k · ΔT^b1 · (width × thickness)^b2
 */
double ipc2221_trace_current_capacity(double width_mils, double copper_weight,
                                       double temp_rise, int is_internal);

/**
 * Minimum distance from a point to a line segment.
 * Used in DRC drill-to-copper clearance checks.
 */
double point_to_segment_distance(const Point2D *p, const LineSegment *seg);

/**
 * Manhattan distance between two points (for quick bounding box checks).
 */
double point_manhattan_distance(const Point2D *a, const Point2D *b);

/**
 * Check if two line segments intersect in 2D.
 * Uses cross product orientation test.
 * @return 1 if segments intersect, 0 otherwise
 */
int segments_intersect(const LineSegment *a, const LineSegment *b);

/**
 * Clearance between pad edge and trace edge.
 */
double pad_trace_clearance(const Pad *pad, const TraceSegment *trace);

/**
 * Clearance between two via pad edges.
 */
double via_via_clearance(const Via *a, const Via *b);

/**
 * Compute bounding box of an array of points.
 */
void points_bounding_box(const Point2D *points, size_t n, BoundingBox *bbox);

/**
 * Compute polygon area using the Shoelace formula.
 * @return Area in square mils
 */
double polygon_area(const Point2D *vertices, size_t n);

/**
 * Test if a point lies inside a polygon (ray-casting algorithm).
 * @return 1 if inside, 0 if outside or on boundary
 */
int point_in_polygon(const Point2D *point, const Point2D *vertices, size_t n);

/**
 * Compute convex hull using Graham scan algorithm.
 * @return Number of hull vertices
 */
size_t convex_hull(const Point2D *points, size_t n, Point2D *hull);

/**
 * Compute teardrop polygon vertices at a pad-to-trace junction.
 */
void teardrop_vertices(Point2D pad_center, int32_t pad_radius,
                        int32_t trace_width, double approach_angle_deg,
                        int32_t extension_mils, Point2D *out_vertices);

#endif /* PCB_GEOMETRY_H */
