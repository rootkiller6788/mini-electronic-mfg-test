/**
 * ex2_impedance_design.c — Example: Controlled Impedance Design
 *
 * Demonstrates characteristic impedance calculation for various
 * transmission line structures and solving for target impedances.
 * L6 canonical problem: 50Ω microstrip trace width design.
 */

#include "pcb_impedance.h"
#include <stdio.h>
#include <math.h>

int main(void) {
    printf("=== Example 2: Controlled Impedance Design ===\n\n");

    /* ── Surface Microstrip ────────────────────────── */
    printf("Surface Microstrip (FR-4, εr=4.2, h=8 mil):\n");
    printf("  Width (mil) | Z0 (Ω) | εeff\n");
    printf("  ------------+--------+------\n");

    double widths[] = {5.0, 8.0, 12.0, 16.0, 20.0, 30.0};
    for (int i = 0; i < 6; i++) {
        MicrostripGeometry geo = {
            .w = widths[i], .h = 8.0, .t = 1.37, .dk = 4.2
        };
        double z0 = microstrip_z0_ipc2141(&geo);
        double ee = microstrip_effective_dk_ipc2141(&geo);
        printf("  %-11.0f | %-6.1f | %.2f\n", widths[i], z0, ee);
    }

    /* ── Solve for 50Ω trace width ────────────────── */
    printf("\nSolving for 50Ω microstrip width:\n");
    MicrostripGeometry geo50 = {
        .w = 15.0, .h = 8.0, .t = 1.37, .dk = 4.2
    };
    double solved_w = microstrip_solve_width(&geo50, 50.0, 0.1, 50);
    printf("  Target Z0: 50 Ω\n");
    printf("  Solved width: %.1f mil\n", solved_w);

    geo50.w = solved_w;
    double z0_check = microstrip_z0_ipc2141(&geo50);
    printf("  Actual Z0: %.1f Ω (error: %.2f Ω)\n", z0_check, fabs(z0_check - 50.0));

    /* ── Stripline ────────────────────────────────── */
    printf("\nSymmetric Stripline (εr=4.2, b=24 mil):\n");
    printf("  Width (mil) | Z0 (Ω)\n");
    printf("  ------------+--------\n");

    double swidths[] = {4.0, 6.0, 8.0, 10.0};
    for (int i = 0; i < 4; i++) {
        StriplineGeometry geo = {
            .w = swidths[i], .b = 24.0, .t = 0.685, .dk = 4.2
        };
        double z0 = stripline_z0_ipc2141(&geo);
        printf("  %-11.0f | %-6.1f\n", swidths[i], z0);
    }

    /* ── Differential Pair ────────────────────────── */
    printf("\nDifferential Microstrip (w=8mil, h=8mil, εr=4.2):\n");
    printf("  Spacing (mil) | Zdiff (Ω) | Zodd (Ω) | Zeven (Ω)\n");
    printf("  --------------+-----------+----------+----------\n");

    double spacings[] = {5.0, 8.0, 12.0, 20.0};
    for (int i = 0; i < 4; i++) {
        DiffPairMicrostripGeometry geo = {
            .w = 8.0, .s = spacings[i], .h = 8.0, .t = 1.37, .dk = 4.2
        };
        ImpedanceResult r = diffpair_microstrip_z0(&geo);
        printf("  %-14.0f | %-9.1f | %-8.1f | %-8.1f\n",
               spacings[i], r.zdiff, r.zodd, r.zeven);
    }

    /* Propagation delay */
    printf("\nPropagation Delay (εeff=3.5): %.1f ps/inch\n",
           propagation_delay_ps_per_inch(3.5));
    printf("Critical length @ 2.4 GHz: %.3f inches\n",
           critical_length_inches(2.4, 3.5));

    printf("\n=== Impedance Design Complete ===\n");
    return 0;
}
