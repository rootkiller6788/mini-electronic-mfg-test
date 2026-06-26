/**
 * pcb_geometry.c — PCB Geometric Operations
 *
 * Implements geometric primitives and IPC-2221 trace width calculations.
 *
 * Knowledge Levels:
 *   L1: Point2D, LineSegment, Via, Pad, TraceSegment implementations
 *   L2: Clearance, annular ring, aspect ratio operations
 *   L3: Distance computations (Euclidean, Manhattan, segment-to-point)
 *   L4: IPC-2221 trace width formula implementation
 */

#include "pcb_geometry.h"
#include "pcb_stackup.h"
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── L3: Advanced Distance Calculations ─────────────────────────────────── */

/**
 * Minimum distance from a point to a line segment.
 *
 * Projects point onto infinite line, then clamps to segment endpoints.
 * Uses vector projection: t = dot(AP, AB) / |AB|², clamped to [0,1].
 *
 * Reference: Ericson, "Real-Time Collision Detection" (Ch. 5.1)
 *
 * Complexity: O(1)
 *
 * @param p Test point
 * @param seg Line segment
 * @return Distance in mils
 */
double point_to_segment_distance(const Point2D *p, const LineSegment *seg) {
    double ax = (double)(seg->end.x - seg->start.x);
    double ay = (double)(seg->end.y - seg->start.y);
    double px = (double)(p->x - seg->start.x);
    double py = (double)(p->y - seg->start.y);

    double ab_sq = ax * ax + ay * ay;
    if (ab_sq < 1e-12) {
        /* Segment degenerates to a point */
        return sqrt(px * px + py * py);
    }

    /* Projection parameter t in [0,1] */
    double t = (px * ax + py * ay) / ab_sq;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    /* Closest point on segment */
    double cx = seg->start.x + t * ax;
    double cy = seg->start.y + t * ay;

    double dx = p->x - cx;
    double dy = p->y - cy;
    return sqrt(dx * dx + dy * dy);
}

/**
 * Manhattan distance between two points (for quick bounding box checks).
 * Complexity: O(1)
 */
double point_manhattan_distance(const Point2D *a, const Point2D *b) {
    double dx = (a->x > b->x) ? (double)(a->x - b->x) : (double)(b->x - a->x);
    double dy = (a->y > b->y) ? (double)(a->y - b->y) : (double)(b->y - a->y);
    return dx + dy;
}

/**
 * Check if two line segments intersect (2D).
 * Uses cross product orientation test (no division, robust).
 *
 * Two segments AB and CD intersect iff:
 *   orient(A,B,C) × orient(A,B,D) < 0  AND
 *   orient(C,D,A) × orient(C,D,B) < 0
 *
 * Reference: Cormen, Leiserson, Rivest, Stein "Introduction to Algorithms"
 *   §33.1 (Computational Geometry)
 *
 * Complexity: O(1)
 *
 * @return 1 if segments intersect, 0 otherwise
 */
int segments_intersect(const LineSegment *a, const LineSegment *b) {
    /* Cross product orientation: (p,q,r) → (q-p) × (r-p) */
    #define ORIENT2D(p, q, r) \
        ((double)((q)->x - (p)->x) * (double)((r)->y - (p)->y) - \
         (double)((q)->y - (p)->y) * (double)((r)->x - (p)->x))

    double o1 = ORIENT2D(&a->start, &a->end, &b->start);
    double o2 = ORIENT2D(&a->start, &a->end, &b->end);
    double o3 = ORIENT2D(&b->start, &b->end, &a->start);
    double o4 = ORIENT2D(&b->start, &b->end, &a->end);

    /* General case: orientations have opposite signs */
    if (o1 * o2 < 0.0 && o3 * o4 < 0.0) return 1;

    /* Collinear edge cases: check if a point lies on the other segment */
    #define ON_SEGMENT(p, a, b) \
        ((p)->x >= ((a)->x < (b)->x ? (a)->x : (b)->x) && \
         (p)->x <= ((a)->x > (b)->x ? (a)->x : (b)->x) && \
         (p)->y >= ((a)->y < (b)->y ? (a)->y : (b)->y) && \
         (p)->y <= ((a)->y > (b)->y ? (a)->y : (b)->y))

    if (fabs(o1) < 1e-12 && ON_SEGMENT(&b->start, &a->start, &a->end)) return 1;
    if (fabs(o2) < 1e-12 && ON_SEGMENT(&b->end, &a->start, &a->end)) return 1;
    if (fabs(o3) < 1e-12 && ON_SEGMENT(&a->start, &b->start, &b->end)) return 1;
    if (fabs(o4) < 1e-12 && ON_SEGMENT(&a->end, &b->start, &b->end)) return 1;

    #undef ORIENT2D
    #undef ON_SEGMENT
    return 0;
}

/* ── L2: Clearance Between PCB Elements ─────────────────────────────────── */

/**
 * Edge-to-edge clearance between two rectangular pads.
 *
 * For axis-aligned rectangles, clearance = max(0, |cx| - (w1+w2)/2,
 *                                                |cy| - (h1+h2)/2)
 * in each dimension, then combine.
 *
 * Complexity: O(1)
 */
double pad_clearance(const Pad *a, const Pad *b) {
    double dx = fabs((double)(a->center.x - b->center.x));
    double dy = fabs((double)(a->center.y - b->center.y));

    double half_w = (double)(a->width + b->width) / 2.0;
    double half_h = (double)(a->height + b->height) / 2.0;

    double cx = dx - half_w;
    double cy = dy - half_h;

    if (cx <= 0.0 && cy <= 0.0) {
        /* Overlapping */
        return 0.0;
    }
    if (cx <= 0.0) return cy;
    if (cy <= 0.0) return cx;

    /* Diagonal clearance */
    return sqrt(cx * cx + cy * cy);
}

/**
 * Edge-to-edge clearance between a pad and a trace segment.
 *
 * Simplification: treat trace as a line segment with half-width.
 * Clearance = point_to_segment_distance(pad_center, trace) - pad_half_width - trace_half_width
 *
 * Complexity: O(1)
 */
double pad_trace_clearance(const Pad *pad, const TraceSegment *trace) {
    LineSegment seg;
    seg.start = trace->start;
    seg.end   = trace->end;

    double dist = point_to_segment_distance(&pad->center, &seg);

    /* Approximate pad as a circle with effective radius */
    double pad_radius = (pad->width + pad->height) / 4.0;  /* effective radius */
    double trace_half = (double)trace->width / 2.0;

    double clearance = dist - pad_radius - trace_half;
    return (clearance > 0.0) ? clearance : 0.0;
}

/**
 * Edge-to-edge clearance between two vias (simplified as circles).
 *
 * Clearance = center_distance - (rp1 + rp2)  where rp = pad_diameter/2.
 *
 * Complexity: O(1)
 */
double via_via_clearance(const Via *a, const Via *b) {
    double cd = point_distance(&a->location, &b->location);
    double radii = (double)(a->pad_diameter + b->pad_diameter) / 2.0;
    double clearance = cd - radii;
    return (clearance > 0.0) ? clearance : 0.0;
}

/* ── L4: IPC-2221 Trace Width (External Layer) ────────────────────────── */

/**
 * IPC-2221 external trace width formula.
 *
 * The formula from IPC-2221 §6.2 for external conductors:
 *
 *   I = k · ΔT^(b1) · A^(b2)
 *
 * where:
 *   k   = 0.048 (external), 0.024 (internal)
 *   b1  = 0.44
 *   b2  = 0.725
 *   A   = cross-sectional area in square mils = width_mils × thickness_mils
 *   ΔT  = temperature rise in °C
 *
 * Solving for width:
 *   A = (I / (k · ΔT^b1))^(1/b2)
 *   width_mils = A / thickness_mils
 *
 * Thickness per IPC-4562: 1 oz = 1.37 mil (after plating for external).
 *
 * Complexity: O(1)
 *
 * @param current Current in amperes (> 0)
 * @param temp_rise Allowed temperature rise in °C
 * @param copper_weight Copper weight in oz/ft²
 * @return Required trace width in mils
 */
double ipc2221_trace_width_external(double current, double temp_rise,
                                     double copper_weight) {
    if (current <= 0.0 || temp_rise <= 0.0 || copper_weight <= 0.0)
        return 0.0;

    double k   = 0.048;   /* External layer constant */
    double b1  = 0.44;
    double b2  = 0.725;

    double area_sq_mils = pow(current / (k * pow(temp_rise, b1)), 1.0 / b2);
    double thickness_mils = copper_oz_to_mils(copper_weight);

    if (thickness_mils <= 0.0) return 0.0;
    return area_sq_mils / thickness_mils;
}

/**
 * IPC-2221 internal trace width formula.
 *
 * k = 0.024 for internal layers (half the heat dissipation capacity).
 */
double ipc2221_trace_width_internal(double current, double temp_rise,
                                     double copper_weight) {
    if (current <= 0.0 || temp_rise <= 0.0 || copper_weight <= 0.0)
        return 0.0;

    double k   = 0.024;   /* Internal layer constant */
    double b1  = 0.44;
    double b2  = 0.725;

    double area_sq_mils = pow(current / (k * pow(temp_rise, b1)), 1.0 / b2);
    double thickness_mils = copper_oz_to_mils(copper_weight);

    if (thickness_mils <= 0.0) return 0.0;
    return area_sq_mils / thickness_mils;
}

/**
 * IPC-2221 current capacity given a trace geometry (inverse of width formula).
 *
 * I = k · ΔT^b1 · (width × thickness)^b2
 *
 * Complexity: O(1)
 *
 * @return Current capacity in amperes
 */
double ipc2221_trace_current_capacity(double width_mils, double copper_weight,
                                       double temp_rise, int is_internal) {
    if (width_mils <= 0.0 || copper_weight <= 0.0 || temp_rise <= 0.0)
        return 0.0;

    double k = is_internal ? 0.024 : 0.048;
    double area = width_mils * copper_oz_to_mils(copper_weight);

    return k * pow(temp_rise, 0.44) * pow(area, 0.725);
}

/* ── L2: Geometric Utilities ────────────────────────────────────────────── */

/**
 * Compute bounding box of a set of points.
 *
 * Complexity: O(n)
 *
 * @param points Array of points
 * @param n Number of points
 * @param bbox Output bounding box (must be non-NULL)
 */
void points_bounding_box(const Point2D *points, size_t n, BoundingBox *bbox) {
    if (n == 0 || points == NULL || bbox == NULL) {
        if (bbox) {
            bbox->lower_left.x = bbox->lower_left.y = 0;
            bbox->upper_right.x = bbox->upper_right.y = 0;
        }
        return;
    }

    bbox->lower_left = points[0];
    bbox->upper_right = points[0];

    for (size_t i = 1; i < n; i++) {
        if (points[i].x < bbox->lower_left.x) bbox->lower_left.x = points[i].x;
        if (points[i].y < bbox->lower_left.y) bbox->lower_left.y = points[i].y;
        if (points[i].x > bbox->upper_right.x) bbox->upper_right.x = points[i].x;
        if (points[i].y > bbox->upper_right.y) bbox->upper_right.y = points[i].y;
    }
}

/**
 * Compute the area of a simple polygon using the Shoelace formula.
 *
 * A = 0.5 · |Σ(x_i · y_{i+1} - x_{i+1} · y_i)|
 *
 * Reference: Braden, "The Surveyor's Area Formula" (1986)
 *
 * Complexity: O(n)
 *
 * @param vertices Polygon vertices in order (CW or CCW)
 * @param n Number of vertices (≥ 3)
 * @return Area in square mils
 */
double polygon_area(const Point2D *vertices, size_t n) {
    if (n < 3) return 0.0;

    double area = 0.0;
    for (size_t i = 0; i < n; i++) {
        size_t j = (i + 1) % n;
        area += (double)vertices[i].x * (double)vertices[j].y;
        area -= (double)vertices[j].x * (double)vertices[i].y;
    }
    return fabs(area) / 2.0;
}

/**
 * Check if a point lies inside a polygon using ray-casting (even-odd rule).
 *
 * Cast a horizontal ray to the right and count crossings.
 * If crossings is odd → point is inside.
 *
 * Reference: Haines, "Point in Polygon Strategies" (Graphics Gems IV)
 *
 * Complexity: O(n)
 *
 * @return 1 if inside, 0 if outside or on boundary
 */
int point_in_polygon(const Point2D *point, const Point2D *vertices, size_t n) {
    if (n < 3) return 0;

    int inside = 0;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        double xi = (double)vertices[i].x;
        double yi = (double)vertices[i].y;
        double xj = (double)vertices[j].x;
        double yj = (double)vertices[j].y;
        double px = (double)point->x;
        double py = (double)point->y;

        /* Check if edge straddles the ray at point's y */
        if (((yi > py) != (yj > py)) &&
            (px < (xj - xi) * (py - yi) / (yj - yi) + xi)) {
            inside = !inside;
        }
    }
    return inside;
}

/**
 * Compute the convex hull of a set of points using Graham scan.
 *
 * Reference: Graham, "An Efficient Algorithm for Determining the Convex
 *   Hull of a Finite Planar Set", Info. Proc. Lett. (1972)
 *
 * Complexity: O(n log n)
 *
 * @param points Input points
 * @param n Number of input points
 * @param hull Output hull vertices (must be size n)
 * @return Number of hull vertices
 */
static int orientation(const Point2D *p, const Point2D *q, const Point2D *r);

/* Point reference for sorting (avoid global) */
static Point2D hull_pivot;

/** Comparator for sorting points by polar angle around pivot. */
static int cmp_polar_angle(const void *a, const void *b) {
    const Point2D *pa = (const Point2D *)a;
    const Point2D *pb = (const Point2D *)b;

    if (pa->x == hull_pivot.x && pa->y == hull_pivot.y) return -1;
    if (pb->x == hull_pivot.x && pb->y == hull_pivot.y) return 1;

    int o = orientation(&hull_pivot, pa, pb);
    if (o == 0) {
        /* Collinear: closer point first */
        double da = point_distance(&hull_pivot, pa);
        double db = point_distance(&hull_pivot, pb);
        return (da < db) ? -1 : ((da > db) ? 1 : 0);
    }
    return (o > 0) ? -1 : 1;  /* CCW before CW */
}

size_t convex_hull(const Point2D *points, size_t n, Point2D *hull) {
    if (n < 3 || points == NULL || hull == NULL) {
        if (n > 0 && hull && points) {
            memcpy(hull, points, n * sizeof(Point2D));
        }
        return n;
    }

    /* Find lowest point (and leftmost if tie) */
    size_t min_idx = 0;
    for (size_t i = 1; i < n; i++) {
        if (points[i].y < points[min_idx].y ||
            (points[i].y == points[min_idx].y && points[i].x < points[min_idx].x)) {
            min_idx = i;
        }
    }

    /* Copy points to work array with pivot at position 0 */
    Point2D *work = (Point2D *)malloc(n * sizeof(Point2D));
    if (!work) return 0;
    memcpy(work, points, n * sizeof(Point2D));

    Point2D tmp = work[0];
    work[0] = work[min_idx];
    work[min_idx] = tmp;

    hull_pivot = work[0];

    /* Sort points[1..n-1] by polar angle around pivot */
    qsort(work + 1, n - 1, sizeof(Point2D), cmp_polar_angle);

    /* Graham scan */
    size_t h = 0;
    for (size_t i = 0; i < n; i++) {
        while (h >= 2 && orientation(&hull[h-2], &hull[h-1], &work[i]) <= 0) {
            h--;
        }
        hull[h++] = work[i];
    }

    free(work);
    return h;
}

/** Cross product orientation: > 0 = CCW, < 0 = CW, 0 = collinear */
static int orientation(const Point2D *p, const Point2D *q, const Point2D *r) {
    double val = (double)(q->x - p->x) * (double)(r->y - p->y) -
                 (double)(q->y - p->y) * (double)(r->x - p->x);
    if (val > 1e-12) return 1;
    if (val < -1e-12) return -1;
    return 0;
}

/* ── L2: Teardrop Geometry ──────────────────────────────────────────────── */

/**
 * Compute teardrop polygon vertices.
 *
 * A teardrop is formed by extending the trace width at the pad junction
 * with a smooth fillet that reduces stress concentration.
 *
 * The teardrop adds a triangular or curved extension connecting the
 * trace edge to the pad circumference.
 *
 * @param pad_center Pad center point
 * @param pad_radius Pad radius in mils
 * @param trace_width Trace width in mils
 * @param approach_angle_deg Angle of trace approach (0 = from +X, 90 = from +Y)
 * @param extension_mils Extension beyond pad edge
 * @param out_vertices Output: 4 vertices of teardrop polygon
 */
void teardrop_vertices(Point2D pad_center, int32_t pad_radius,
                        int32_t trace_width, double approach_angle_deg,
                        int32_t extension_mils, Point2D *out_vertices) {
    double rad = approach_angle_deg * M_PI / 180.0;
    double cos_a = cos(rad);
    double sin_a = sin(rad);

    double r = (double)pad_radius;
    double w = (double)trace_width / 2.0;
    double ext = (double)extension_mils;

    /* Perpendicular vector to approach direction */
    double perp_x = -sin_a;
    double perp_y =  cos_a;

    /* Start points at pad edge, ±half width from centerline */
    out_vertices[0].x = (int32_t)(pad_center.x + r * cos_a + w * perp_x);
    out_vertices[0].y = (int32_t)(pad_center.y + r * sin_a + w * perp_y);

    out_vertices[1].x = (int32_t)(pad_center.x + r * cos_a - w * perp_x);
    out_vertices[1].y = (int32_t)(pad_center.y + r * sin_a - w * perp_y);

    /* End points extended outward */
    out_vertices[2].x = (int32_t)(pad_center.x + (r + ext) * cos_a - w * 0.3 * perp_x);
    out_vertices[2].y = (int32_t)(pad_center.y + (r + ext) * sin_a - w * 0.3 * perp_y);

    out_vertices[3].x = (int32_t)(pad_center.x + (r + ext) * cos_a + w * 0.3 * perp_x);
    out_vertices[3].y = (int32_t)(pad_center.y + (r + ext) * sin_a + w * 0.3 * perp_y);
}
