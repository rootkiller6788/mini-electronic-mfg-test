/**
 * test_geometry.c — Tests for PCB geometry and core calculations
 *
 * Tests: point_distance, pad_clearance, polygon_area, point_in_polygon,
 *        segments_intersect, convex_hull, IPC-2221 trace width,
 *        via aspect ratio, annular ring
 */

#include "pcb_geometry.h"
#include "pcb_stackup.h"
#include "pcb_impedance.h"
#include "pcb_signal_integrity.h"
#include <stdio.h>
#include <assert.h>
#include <math.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  %-50s", name); } while(0)
#define PASS() do { tests_passed++; printf("PASS\n"); } while(0)
#define FAIL(msg) do { printf("FAIL: %s\n", msg); } while(0)
#define CHECK(cond, msg) do { if (cond) PASS(); else FAIL(msg); } while(0)
#define CHECK_FEQ(a, b, tol) CHECK(fabs((a)-(b)) < (tol), "value mismatch")

int main(void) {
    printf("=== Test: PCB Geometry & Core Calculations ===\n");

    /* ── Point distance ──────────────────────────────────────── */
    TEST("Point distance (3-4-5 triangle)");
    {
        Point2D a = {0, 0}, b = {3, 4};
        CHECK_FEQ(point_distance(&a, &b), 5.0, 0.001);
    }

    TEST("Point distance (same point)");
    {
        Point2D a = {100, 200}, b = {100, 200};
        CHECK_FEQ(point_distance(&a, &b), 0.0, 0.001);
    }

    /* ── Point in bounding box ───────────────────────────────── */
    TEST("Point inside bounding box");
    {
        BoundingBox bbox = {{0, 0}, {100, 100}};
        Point2D p = {50, 50};
        CHECK(point_in_bbox(&p, &bbox) == 1, "point should be inside");
    }

    TEST("Point outside bounding box");
    {
        BoundingBox bbox = {{0, 0}, {100, 100}};
        Point2D p = {150, 50};
        CHECK(point_in_bbox(&p, &bbox) == 0, "point should be outside");
    }

    /* ── Pad clearance ───────────────────────────────────────── */
    TEST("Pad clearance (separated pads)");
    {
        Pad p1 = {.center = {0, 0}, .width = 10, .height = 10};
        Pad p2 = {.center = {20, 0}, .width = 10, .height = 10};
        double cl = pad_clearance(&p1, &p2);
        CHECK_FEQ(cl, 10.0, 0.01);
    }

    TEST("Pad clearance (overlapping pads)");
    {
        Pad p1 = {.center = {0, 0}, .width = 20, .height = 20};
        Pad p2 = {.center = {5, 0}, .width = 10, .height = 10};
        double cl = pad_clearance(&p1, &p2);
        CHECK(cl <= 0.0, "overlapping pads should have zero clearance");
    }

    /* ── Via annular ring ────────────────────────────────────── */
    TEST("Via annular ring (valid)");
    {
        Via v = {.drill_diameter = 10, .pad_diameter = 20};
        CHECK_FEQ(annular_ring(&v), 5.0, 0.01);
    }

    TEST("Via annular ring (invalid: drill > pad)");
    {
        Via v = {.drill_diameter = 20, .pad_diameter = 10};
        CHECK(annular_ring(&v) < 0.0, "should return -1 for invalid via");
    }

    /* ── Via aspect ratio ────────────────────────────────────── */
    TEST("Via aspect ratio (standard)");
    {
        double ar = via_aspect_ratio(62, 10);
        CHECK_FEQ(ar, 6.2, 0.01);
    }

    TEST("Via aspect ratio (zero drill)");
    {
        double ar = via_aspect_ratio(62, 0);
        CHECK(isinf(ar), "should return INFINITY for zero drill");
    }

    /* ── IPC-2221 trace width ────────────────────────────────── */
    TEST("IPC-2221 external trace width (1A, 10°C)");
    {
        double w = ipc2221_trace_width_external(1.0, 10.0, 1.0);
        /* Expected: ~12 mil for 1A, 10°C rise, 1oz external */
        CHECK(w > 8.0 && w < 20.0, "trace width out of expected range");
    }

    TEST("IPC-2221 internal trace width (same conditions)");
    {
        double w_ext = ipc2221_trace_width_external(1.0, 10.0, 1.0);
        double w_int = ipc2221_trace_width_internal(1.0, 10.0, 1.0);
        CHECK(w_int > w_ext, "internal trace should be wider than external");
    }

    TEST("IPC-2221 trace width (zero current)");
    {
        double w = ipc2221_trace_width_external(0.0, 10.0, 1.0);
        CHECK(w <= 0.0, "should return 0 for zero current");
    }

    /* ── Polygon area (Shoelace formula) ─────────────────────── */
    TEST("Polygon area (10x10 square)");
    {
        Point2D sq[] = {{0,0}, {10,0}, {10,10}, {0,10}};
        CHECK_FEQ(polygon_area(sq, 4), 100.0, 0.01);
    }

    TEST("Polygon area (triangle)");
    {
        Point2D tri[] = {{0,0}, {10,0}, {0,10}};
        CHECK_FEQ(polygon_area(tri, 3), 50.0, 0.01);
    }

    TEST("Polygon area (< 3 vertices)");
    {
        Point2D p[] = {{0,0}};
        CHECK_FEQ(polygon_area(p, 1), 0.0, 0.01);
    }

    /* ── Point in polygon ────────────────────────────────────── */
    TEST("Point in polygon (inside square)");
    {
        Point2D sq[] = {{0,0}, {10,0}, {10,10}, {0,10}};
        Point2D pt = {5, 5};
        CHECK(point_in_polygon(&pt, sq, 4) == 1, "point should be inside");
    }

    TEST("Point in polygon (outside square)");
    {
        Point2D sq[] = {{0,0}, {10,0}, {10,10}, {0,10}};
        Point2D pt = {15, 5};
        CHECK(point_in_polygon(&pt, sq, 4) == 0, "point should be outside");
    }

    /* ── Copper conversion ───────────────────────────────────── */
    TEST("Copper oz to mils (1 oz)");
    {
        CHECK_FEQ(copper_oz_to_mils(1.0), 1.37, 0.01);
    }

    TEST("Copper oz to microns (1 oz)");
    {
        CHECK_FEQ(copper_oz_to_um(1.0), 34.79, 0.01);
    }

    /* ── Segments intersect ──────────────────────────────────── */
    TEST("Segments intersect (crossing)");
    {
        LineSegment a = {{0, 0}, {10, 10}};
        LineSegment b = {{0, 10}, {10, 0}};
        CHECK(segments_intersect(&a, &b) == 1, "should intersect");
    }

    TEST("Segments intersect (parallel)");
    {
        LineSegment a = {{0, 0}, {10, 0}};
        LineSegment b = {{0, 5}, {10, 5}};
        CHECK(segments_intersect(&a, &b) == 0, "should not intersect");
    }

    /* ── Convex hull ─────────────────────────────────────────── */
    TEST("Convex hull (square)");
    {
        Point2D pts[] = {{0,0}, {10,0}, {10,10}, {0,10}, {5,5}};
        Point2D hull[5];
        size_t h = convex_hull(pts, 5, hull);
        CHECK(h == 4, "convex hull of square should have 4 vertices");
    }

    /* ── Stackup ─────────────────────────────────────────────── */
    TEST("Stackup 2-layer creation");
    {
        PCBStackup s;
        int rc = stackup_create_2layer(&s);
        CHECK(rc == 0 && s.num_layers > 2, "2-layer stackup creation failed");
    }

    TEST("Stackup 4-layer standard creation");
    {
        PCBStackup s;
        int rc = stackup_create_4layer_standard(&s);
        CHECK(rc == 0 && s.impedance_controlled == 1,
              "4-layer with impedance control failed");
    }

    TEST("Stackup thickness recalculation");
    {
        PCBStackup s;
        stackup_create_2layer(&s);
        CHECK(s.total_thickness_mils > 50.0, "total thickness too small");
    }

    TEST("Stackup validation (clean 4-layer)");
    {
        PCBStackup s;
        stackup_create_4layer_standard(&s);
        char warnings[8][128];
        int n = stackup_validate(&s, warnings, 8);
        CHECK(n == 0, "clean stackup should have no warnings");
    }

    /* ── Microstrip Impedance ────────────────────────────────── */
    TEST("Microstrip Z0 (IPC-2141, 50Ω typical)");
    {
        MicrostripGeometry geo = {.w = 15.0, .h = 8.0, .t = 1.37, .dk = 4.2};
        double z0 = microstrip_z0_ipc2141(&geo);
        /* 15 mil on 8 mil FR-4: ~50 Ω */
        CHECK(z0 > 35.0 && z0 < 65.0, "microstrip Z0 out of expected range");
    }

    TEST("Microstrip Z0 (narrow trace, higher Z)");
    {
        MicrostripGeometry geo = {.w = 5.0, .h = 8.0, .t = 1.37, .dk = 4.2};
        double z0 = microstrip_z0_ipc2141(&geo);
        CHECK(z0 > 60.0, "narrow trace should have higher impedance");
    }

    TEST("Microstrip Z0 (invalid input)");
    {
        MicrostripGeometry geo = {.w = 0.0, .h = 8.0, .t = 1.37, .dk = 4.2};
        double z0 = microstrip_z0_ipc2141(&geo);
        CHECK(z0 < 0.0, "zero width should return error");
    }

    TEST("Stripline Z0 (IPC-2141)");
    {
        StriplineGeometry geo = {.w = 6.0, .b = 20.0, .t = 0.685, .dk = 4.2};
        double z0 = stripline_z0_ipc2141(&geo);
        /* 6 mil on 20 mil stripline: ~50 Ω */
        CHECK(z0 > 30.0 && z0 < 70.0, "stripline Z0 out of expected range");
    }

    TEST("Asymmetric stripline Z0");
    {
        AsymmetricStriplineGeometry geo = {
            .w = 6.0, .h1 = 8.0, .h2 = 12.0, .t = 0.685, .dk = 4.2
        };
        double z0 = asymmetric_stripline_z0_ipc2141(&geo);
        CHECK(z0 > 30.0 && z0 < 80.0, "asymmetric stripline out of range");
    }

    /* ── Differential pair ───────────────────────────────────── */
    TEST("Differential microstrip (loose coupling)");
    {
        DiffPairMicrostripGeometry geo = {
            .w = 10.0, .s = 20.0, .h = 8.0, .t = 1.37, .dk = 4.2
        };
        ImpedanceResult r = diffpair_microstrip_z0(&geo);
        /* Loose coupling: Zdiff ≈ 2×Zodd, ~ 100Ω */
        CHECK(r.zdiff > 70.0 && r.zdiff < 130.0, "differential Z out of range");
    }

    TEST("Differential microstrip (tight coupling)");
    {
        DiffPairMicrostripGeometry geo = {
            .w = 10.0, .s = 5.0, .h = 8.0, .t = 1.37, .dk = 4.2
        };
        ImpedanceResult r = diffpair_microstrip_z0(&geo);
        CHECK(r.zodd < r.zeven, "odd mode should be lower than even mode");
        CHECK(r.zdiff < r.z0 * 2.0, "differential Z should be < 2×Z0");
    }

    TEST("Differential stripline");
    {
        DiffPairStriplineGeometry geo = {
            .w = 5.0, .s = 10.0, .b = 20.0, .t = 0.685, .dk = 4.2
        };
        ImpedanceResult r = diffpair_stripline_z0(&geo);
        CHECK(r.zdiff > 50.0, "stripline differential Z too low");
    }

    /* ── Impedance solver ────────────────────────────────────── */
    TEST("Microstrip solve width (50Ω target)");
    {
        MicrostripGeometry geo = {.w = 15.0, .h = 8.0, .t = 1.37, .dk = 4.2};
        double w = microstrip_solve_width(&geo, 50.0, 0.1, 50);
        CHECK(w > 5.0 && w < 40.0, "solved width out of range");
    }

    /* ── Reflection coefficient ──────────────────────────────── */
    TEST("Reflection coefficient (matched)");
    {
        CHECK_FEQ(reflection_coefficient(50.0, 50.0), 0.0, 0.0001);
    }

    TEST("Reflection coefficient (open)");
    {
        double gamma = reflection_coefficient(50.0, 1e9);
        CHECK_FEQ(gamma, 1.0, 0.001);
    }

    TEST("Reflection coefficient (short)");
    {
        double gamma = reflection_coefficient(50.0, 0.0);
        CHECK_FEQ(gamma, -1.0, 0.001);
    }

    /* ── Return loss ─────────────────────────────────────────── */
    TEST("Return loss (perfect match)");
    {
        double rl = return_loss_db(0.0);
        CHECK(isinf(rl), "return loss for γ=0 should be INFINITY");
    }

    TEST("Return loss (3:1 VSWR)");
    {
        double gamma = 0.5;
        double rl = return_loss_db(gamma);
        CHECK_FEQ(rl, 6.02, 0.1);
    }

    /* ── Propagation delay ───────────────────────────────────── */
    TEST("Propagation delay (εeff=4.0)");
    {
        double tpd = propagation_delay_ps_per_inch(4.0);
        CHECK_FEQ(tpd, 169.45, 1.0);
    }

    TEST("Critical length (1 GHz, εeff=4)");
    {
        double l = critical_length_inches(1.0, 4.0);
        CHECK(l > 0.5 && l < 1.0, "critical length out of range");
    }

    /* ── Rise time / bandwidth ───────────────────────────────── */
    TEST("Rise time to bandwidth (100 ps → 3.5 GHz)");
    {
        double bw = risetime_to_bandwidth_ghz(100.0);
        CHECK_FEQ(bw, 3.5, 0.05);
    }

    TEST("Bandwidth to rise time (3.5 GHz → 100 ps)");
    {
        double tr = bandwidth_to_risetime_ps(3.5);
        CHECK_FEQ(tr, 100.0, 1.0);
    }

    printf("\n=== Results: %d/%d assertions passed ===\n", tests_passed, tests_run);
    return (tests_passed >= tests_run) ? 0 : 1;
}
