/**
 * pcb_impedance.c — PCB Transmission Line Impedance Calculations
 *
 * Implements IPC-2141 characteristic impedance formulae for microstrip,
 * stripline, coplanar waveguide, and differential pairs. Includes
 * iterative width-solving algorithm.
 *
 * Knowledge Levels:
 *   L3: Effective dielectric constant, propagation constant computations
 *   L4: IPC-2141 impedance formulae
 *   L5: Secant method iterative impedance solver
 *   L6: Differential pair routing impedance
 */

#include "pcb_impedance.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── L3: Effective Dielectric Constant ──────────────────────────────────── */

/**
 * Effective dielectric constant for surface microstrip (IPC-2141).
 *
 * εeff = (εr+1)/2 + (εr-1)/2 · (1 + 12·h/w)^(-1/2) - Δε
 *
 * where Δε = (εr-1)·t / (4.6·h·√(w/h))  — thickness correction.
 *
 * This formula models the quasi-TEM mode where fields partially
 * penetrate the substrate and partially exist in air (εr=1).
 *
 * Complexity: O(1)
 */
double microstrip_effective_dk_ipc2141(const MicrostripGeometry *geo) {
    if (!geo || geo->h <= 0.0 || geo->w <= 0.0) return -1.0;

    double er = geo->dk;
    double wh = geo->w / geo->h;

    /* Base effective Dk (Wheeler's formula) */
    double ee = (er + 1.0) / 2.0 + (er - 1.0) / 2.0 / sqrt(1.0 + 12.0 / wh);

    /* Copper thickness correction */
    if (geo->t > 0.0 && wh > 0.0) {
        double delta = (er - 1.0) * geo->t / (4.6 * geo->h * sqrt(wh));
        ee -= delta;
    }

    /* Clamp to physical bounds */
    if (ee < 1.0) ee = 1.0;
    if (ee > er) ee = er;

    return ee;
}

/* ── L4: IPC-2141 Microstrip Impedance ──────────────────────────────────── */

/**
 * Surface microstrip characteristic impedance.
 *
 * Two-region formula (IPC-2141):
 * For w/h ≤ 1 (narrow traces):
 *   Z0 = (87 / √(εr + 1.41)) · ln(5.98·h / (0.8·w + t))
 *
 * For w/h > 1 (wide traces):
 *   Z0 = (120π / √εeff) / [w/h + 1.393 + 0.667·ln(w/h + 1.444)]
 *
 * The factor 87/√(εr+1.41) is an empirical fit to Wheeler's exact solution.
 */
double microstrip_z0_ipc2141(const MicrostripGeometry *geo) {
    if (!geo || geo->h <= 0.0 || geo->w <= 0.0) return -1.0;

    double wh = geo->w / geo->h;
    double z0;

    if (wh <= 1.0) {
        /* Narrow trace formula */
        double denominator = 0.8 * geo->w + geo->t;
        if (denominator <= 0.0) return -1.0;
        z0 = (87.0 / sqrt(geo->dk + 1.41)) *
             log(5.98 * geo->h / denominator);
    } else {
        /* Wide trace formula */
        double ee = microstrip_effective_dk_ipc2141(geo);
        if (ee <= 0.0) return -1.0;
        z0 = (120.0 * M_PI / sqrt(ee)) /
             (wh + 1.393 + 0.667 * log(wh + 1.444));
    }

    return z0;
}

/**
 * Hammerstad-Jensen microstrip impedance model.
 *
 * More accurate than IPC-2141, especially for wider traces and
 * thick substrates. Includes frequency-dependent dispersion.
 *
 * The static (DC) impedance is:
 *   Z0s = (η0 / (2π·√(εeff))) · ln(f(u)/u + √(1 + (2/u)²))
 *
 * where u = w/h, and f(u) = 6 + (2π - 6)·exp(-(30.666/u)^0.7528).
 *
 * Frequency dispersion (εeff(f)) follows Getsinger's model:
 *   εeff(f) = εr - (εr - εeff(0)) / (1 + G·(f/fp)²)
 *
 * where G and fp are geometry-dependent parameters.
 *
 * Reference: Hammerstad & Jensen, "Accurate Models for Microstrip
 *   Computer-Aided Design", 1980 IEEE MTT-S.
 */
double microstrip_z0_hammerstad(const MicrostripGeometry *geo, double freq_ghz) {
    if (!geo || geo->h <= 0.0 || geo->w <= 0.0 || freq_ghz < 0.0) return -1.0;

    double u = geo->w / geo->h;
    double er = geo->dk;
    double eta0 = 376.730313668;  /* Free-space wave impedance in Ω */

    /* Static effective Dk (Wheeler's formula) */
    double a = 1.0 + 1.0/49.0 * log((u*u*u*u + (u/52.0)*(u/52.0)) /
                                      (u*u*u*u + 0.432)) +
               1.0/18.7 * log(1.0 + pow(u/18.1, 3.0));
    double ee0 = (er + 1.0) / 2.0 + (er - 1.0) / 2.0 / sqrt(1.0 + 10.0/u);
    /* Use a more robust formula */
    ee0 = (er + 1.0)/2.0 + (er - 1.0)/2.0 * pow(1.0 + 10.0/u, -a);

    double f_u = 6.0 + (2.0*M_PI - 6.0) * exp(-pow(30.666/u, 0.7528));
    double z0s = eta0 / (2.0 * M_PI * sqrt(ee0)) * log(f_u/u + sqrt(1.0 + 4.0/(u*u)));

    /* Frequency dispersion (Getsinger model) */
    if (freq_ghz > 0.01) {
        double h_cm = geo->h * 0.00254;  /* mils → cm */
        double fp = 0.397746 / (h_cm * sqrt(er - 1.0));  /* Cutoff freq in GHz */
        double G_fac = 0.6 + 0.009 * z0s;  /* Empirical factor */

        double ee_f = er - (er - ee0) / (1.0 + G_fac * pow(freq_ghz/fp, 2.0));
        /* Z0 at frequency: Z0(f) = Z0(0) · √(εeff(0)/εeff(f)) */
        if (ee_f > 0.0 && ee0 > 0.0) {
            z0s *= sqrt(ee0 / ee_f);
        }
    }

    return z0s;
}

/* ── L4: Stripline Impedance ────────────────────────────────────────────── */

/**
 * Symmetric stripline impedance (IPC-2141).
 *
 * For w/b < 0.35:  Z0 = (60/√εr) · ln(1.9·b/(0.8·w + t))
 * For w/b ≥ 0.35:  Z0 = (60/√εr) · ln(4·b/(0.67·π·w·(0.8 + t/w)))
 *
 * These are empirical fits to Cohn's exact conformal mapping solution.
 *
 * Reference: Cohn, "Shielded Coupled-Strip Transmission Line"
 *   IRE Trans. MTT, 1955.
 */
double stripline_z0_ipc2141(const StriplineGeometry *geo) {
    if (!geo || geo->b <= 0.0 || geo->w <= 0.0 || geo->dk <= 0.0) return -1.0;

    double wb = geo->w / geo->b;
    double z0;

    if (wb < 0.35) {
        double denom = 0.8 * geo->w + geo->t;
        if (denom <= 0.0) return -1.0;
        z0 = (60.0 / sqrt(geo->dk)) * log(1.9 * geo->b / denom);
    } else {
        z0 = (60.0 / sqrt(geo->dk)) *
             log(4.0 * geo->b / (0.67 * M_PI * geo->w * (0.8 + geo->t/geo->w)));
    }

    return z0;
}

/**
 * Asymmetric stripline impedance (IPC-2141).
 *
 * When trace is offset from center:
 *   Z0 = (80/√εr) · ln(1.9·(2h1+t)/(0.8w+t)) · [1 - h1/(4·(h1+h2+t))]
 *
 * where h1 ≤ h2 (h1 is distance to NEARER plane).
 */
double asymmetric_stripline_z0_ipc2141(const AsymmetricStriplineGeometry *geo) {
    if (!geo || geo->h1 <= 0.0 || geo->h2 <= 0.0 || geo->w <= 0.0) return -1.0;

    /* Ensure h1 is the nearer plane */
    double h_near = (geo->h1 < geo->h2) ? geo->h1 : geo->h2;
    double h_far  = (geo->h1 > geo->h2) ? geo->h1 : geo->h2;

    double denom = 0.8 * geo->w + geo->t;
    if (denom <= 0.0) return -1.0;

    double z0 = (80.0 / sqrt(geo->dk)) *
                log(1.9 * (2.0 * h_near + geo->t) / denom) *
                (1.0 - h_near / (4.0 * (h_near + h_far + geo->t)));

    return z0;
}

/**
 * Embedded microstrip — trace buried under solder mask.
 * The solder mask increases εeff, reducing Z0 by 2-5 Ω.
 *
 * Effective εr_stack = (εr_h · t_h + εr_mask · t_mask) / (t_h + t_mask)
 * Then use standard microstrip formula with effective Dk.
 */
double embedded_microstrip_z0(const EmbeddedMicrostripGeometry *geo) {
    if (!geo || geo->h <= 0.0 || geo->w <= 0.0) return -1.0;

    /* Weighted average of Dk values */
    double total_h = geo->h + geo->h1;
    if (total_h <= 0.0) return -1.0;

    double effective_dk = (geo->dk * geo->h + geo->dk_coating * geo->h1) / total_h;

    /* Use standard microstrip formula with effective Dk */
    MicrostripGeometry ms_geo = {
        .w = geo->w,
        .h = geo->h + geo->h1,  /* Total height to plane */
        .t = geo->t,
        .dk = effective_dk,
        .df = geo->df,
        .roughness_um = geo->roughness_um
    };
    return microstrip_z0_ipc2141(&ms_geo);
}

/* ── L5: Impedance Solver (Secant Method) ───────────────────────────────── */

/**
 * Solve for trace width that yields a target impedance.
 * Uses the secant method (finite-difference Newton's method).
 *
 * The secant method iterates:
 *   x_{n+1} = x_n - f(x_n) · (x_n - x_{n-1}) / (f(x_n) - f(x_{n-1}))
 *
 * where f(x) = microstrip_z0_ipc2141(geo with width=x) - target.
 *
 * Convergence: Superlinear (~1.618 order). Typically 5-10 iterations.
 *
 * @param geo Template geometry (h, t, dk; w is initial guess)
 * @param target Target Z0 in Ω
 * @param tolerance Convergence tolerance in Ω
 * @param max_iter Maximum iterations
 * @return Required width in mils, or -1 on failure
 */
double microstrip_solve_width(const MicrostripGeometry *geo, double target,
                               double tolerance, int max_iter) {
    if (!geo || target <= 0.0 || tolerance <= 0.0 || max_iter < 2) return -1.0;

    /* Two initial guesses */
    double x0 = geo->w * 0.5;
    double x1 = geo->w * 2.0;
    if (x0 < 0.5) x0 = 0.5;  /* Minimum practical width */
    if (x1 > 1000.0) x1 = 1000.0;

    MicrostripGeometry g = *geo;

    /* Evaluate f(x0) */
    g.w = x0;
    double f0 = microstrip_z0_ipc2141(&g) - target;

    /* Evaluate f(x1) */
    g.w = x1;
    double f1 = microstrip_z0_ipc2141(&g) - target;

    for (int i = 0; i < max_iter; i++) {
        if (fabs(f1 - f0) < 1e-15) break;  /* Avoid division by zero */

        /* Secant step */
        double x2 = x1 - f1 * (x1 - x0) / (f1 - f0);

        /* Clamp to physical range */
        if (x2 < 0.1) x2 = 0.1;
        if (x2 > 2000.0) x2 = 2000.0;

        /* Evaluate */
        g.w = x2;
        double f2 = microstrip_z0_ipc2141(&g) - target;

        if (fabs(f2) < tolerance) {
            return x2;
        }

        /* Shift */
        x0 = x1; f0 = f1;
        x1 = x2; f1 = f2;
    }

    /* Return best estimate */
    return (fabs(f1) < tolerance) ? x1 : -1.0;
}

/**
 * Solve for differential pair spacing given target differential impedance.
 * Uses secant method with diffpair_microstrip_z0 as the evaluation function.
 */
double diffpair_solve_spacing(const DiffPairMicrostripGeometry *geo,
                               double target_zdiff, double tolerance,
                               int max_iter) {
    if (!geo || target_zdiff <= 0.0 || geo->w <= 0.0 || geo->h <= 0.0)
        return -1.0;

    /* Initial guesses for spacing */
    double s0 = geo->w * 0.5;  /* Tight coupling */
    double s1 = geo->w * 3.0;  /* Loose coupling */

    DiffPairMicrostripGeometry g = *geo;

    g.s = s0;
    ImpedanceResult r0 = diffpair_microstrip_z0(&g);
    double f0 = r0.zdiff - target_zdiff;

    g.s = s1;
    ImpedanceResult r1 = diffpair_microstrip_z0(&g);
    double f1 = r1.zdiff - target_zdiff;

    for (int i = 0; i < max_iter; i++) {
        if (fabs(f1 - f0) < 1e-15) break;

        double s2 = s1 - f1 * (s1 - s0) / (f1 - f0);
        if (s2 < 0.5) s2 = 0.5;
        if (s2 > 500.0) s2 = 500.0;

        g.s = s2;
        ImpedanceResult r2 = diffpair_microstrip_z0(&g);
        double f2 = r2.zdiff - target_zdiff;

        if (fabs(f2) < tolerance) return s2;

        s0 = s1; f0 = f1;
        s1 = s2; f1 = f2;
    }

    return (fabs(f1) < tolerance) ? s1 : -1.0;
}

/* ── L6: Differential Pair Impedance ────────────────────────────────────── */

/**
 * Differential microstrip impedance.
 *
 * Zdiff = 2 · Z0_se · (1 - 0.48 · exp(-0.96 · s/h))
 * Zodd  = Z0_se · (1 - 0.48 · exp(-0.96 · s/h))
 * Zeven = Z0_se · (1 + 0.48 · exp(-0.96 · s/h))
 *
 * where Z0_se is the single-ended microstrip impedance of one trace
 * (with the other trace present but not driven — this differs slightly
 * from the isolated trace Z0).
 *
 * Reference: IPC-2141, §5.5
 */
ImpedanceResult diffpair_microstrip_z0(const DiffPairMicrostripGeometry *geo) {
    ImpedanceResult result;
    memset(&result, 0, sizeof(result));

    if (!geo || geo->w <= 0.0 || geo->h <= 0.0 || geo->s < 0.0)
        return result;

    /* Single-ended Z0 of isolated trace */
    MicrostripGeometry se = {
        .w = geo->w, .h = geo->h, .t = geo->t,
        .dk = geo->dk, .df = geo->df, .roughness_um = geo->roughness_um
    };
    double z0_se = microstrip_z0_ipc2141(&se);

    /* Coupling factor */
    double coupling = 0.48 * exp(-0.96 * geo->s / geo->h);

    result.z0    = z0_se;
    result.zodd  = z0_se * (1.0 - coupling);
    result.zeven = z0_se * (1.0 + coupling);
    result.zdiff = 2.0 * result.zodd;

    /* Effective Dk and propagation delay */
    double ee = microstrip_effective_dk_ipc2141(&se);
    result.effective_dk = ee;
    result.propagation_delay_ps_per_inch = propagation_delay_ps_per_inch(ee);

    result.line_width_mils = geo->w;
    result.line_spacing_mils = geo->s;
    result.copper_thickness_mils = geo->t;

    return result;
}

/**
 * Differential stripline (edge-coupled, symmetric).
 *
 * Zdiff = 2 · Z0_se · (1 - 0.374 · exp(-2.9 · s/b))
 *
 * where Z0_se is the single-ended stripline impedance.
 * In homogeneous stripline: odd mode velocity = even mode velocity = c/√εr.
 * Therefore FEXT ≈ 0 (critical advantage for high-speed design).
 */
ImpedanceResult diffpair_stripline_z0(const DiffPairStriplineGeometry *geo) {
    ImpedanceResult result;
    memset(&result, 0, sizeof(result));

    if (!geo || geo->w <= 0.0 || geo->b <= 0.0 || geo->s < 0.0)
        return result;

    StriplineGeometry se = {
        .w = geo->w, .b = geo->b, .t = geo->t,
        .dk = geo->dk, .df = geo->df, .roughness_um = geo->roughness_um
    };
    double z0_se = stripline_z0_ipc2141(&se);

    double coupling = 0.374 * exp(-2.9 * geo->s / geo->b);

    result.z0    = z0_se;
    result.zodd  = z0_se * (1.0 - coupling);
    result.zeven = z0_se * (1.0 + coupling);
    result.zdiff = 2.0 * result.zodd;

    /* Effective Dk for stripline = bulk Dk (no air) */
    result.effective_dk = geo->dk;
    result.propagation_delay_ps_per_inch =
        propagation_delay_ps_per_inch(geo->dk);

    result.line_width_mils = geo->w;
    result.line_spacing_mils = geo->s;
    result.copper_thickness_mils = geo->t;

    return result;
}
