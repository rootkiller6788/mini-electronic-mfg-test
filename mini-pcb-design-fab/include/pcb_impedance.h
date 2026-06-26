/**
 * pcb_impedance.h — PCB Transmission Line Impedance (L3 Math, L4 Laws)
 *
 * Characteristic impedance calculations for PCB transmission line structures:
 * microstrip, stripline, coplanar waveguide, and differential pairs.
 * All formulae follow IPC-2141 and Wadell's transmission line handbook.
 *
 * Reference: IPC-2141 Controlled Impedance Circuit Boards
 * Reference: Wadell, "Transmission Line Design Handbook" (1991)
 * Reference: Johnson & Graham, "High-Speed Digital Design" (Ch. 4-5)
 * Reference: Bogatin, "Signal and Power Integrity — Simplified" (Ch. 7-8)
 *
 * Knowledge Levels:
 *   L1: ImpedanceTarget, ImpedanceResult structs
 *   L2: Concept of characteristic impedance Z0
 *   L3: Mathematical structures (complex impedance, propagation constant)
 *   L4: Microstrip/stripline formulae (IPC-2141, Hammerstad-Jensen)
 *   L5: Impedance solver algorithm (iterative width finding)
 *   L6: Differential pair impedance design
 */

#ifndef PCB_IMPEDANCE_H
#define PCB_IMPEDANCE_H

#include <stdint.h>
#include <math.h>

/* ── L1: Impedance Specification ───────────────────────────────────────── */

/** Target impedance specification for a controlled-impedance trace. */
typedef struct {
    double target_z0;      /**< Target characteristic impedance in Ω (typically 50 or 100) */
    double tolerance_pct;  /**< Acceptable tolerance in % (typically ±10%) */
    int    is_differential; /**< 0 = single-ended, 1 = differential */
    double target_zdiff;   /**< For differential: target differential impedance */
    double target_zodd;    /**< For differential: target odd-mode impedance (≈ Zdiff/2) */
} ImpedanceTarget;

/** Calculated impedance result with detailed breakdown. */
typedef struct {
    double z0;             /**< Characteristic impedance in Ω */
    double zdiff;          /**< Differential impedance in Ω (0 if single-ended) */
    double zodd;           /**< Odd-mode impedance in Ω (0 if single-ended) */
    double zeven;          /**< Even-mode impedance in Ω (0 if single-ended) */
    double propagation_delay_ps_per_inch; /**< Tpd in ps/inch */
    double effective_dk;   /**< Effective dielectric constant εeff */
    double line_width_mils; /**< Required trace width in mils */
    double line_spacing_mils; /**< Trace-to-reference-plane spacing in mils */
    double copper_thickness_mils; /**< Copper thickness used in calculation */
    double loss_db_per_inch; /**< Conductor + dielectric loss at 1 GHz */
} ImpedanceResult;

/* ── L1: Transmission Line Geometry ────────────────────────────────────── */

/** Microstrip geometry: signal trace on top of dielectric, reference plane below. */
typedef struct {
    double w;              /**< Trace width in mils */
    double h;              /**< Dielectric height (trace to plane) in mils */
    double t;              /**< Copper thickness in mils */
    double dk;             /**< Dielectric constant εr of substrate */
    double df;             /**< Loss tangent tan δ */
    double roughness_um;   /**< Copper surface roughness Rq in μm (Hammerstad model) */
} MicrostripGeometry;

/** Embedded microstrip: signal trace inside dielectric, coated with solder mask. */
typedef struct {
    double w;              /**< Trace width in mils */
    double h;              /**< Height to reference plane in mils */
    double h1;             /**< Height of dielectric above trace in mils */
    double t;              /**< Copper thickness in mils */
    double dk;             /**< Bulk dielectric constant εr */
    double dk_coating;     /**< Coating (solder mask) dielectric constant */
    double df;             /**< Loss tangent */
    double roughness_um;   /**< Copper roughness Rq in μm */
} EmbeddedMicrostripGeometry;

/** Symmetric stripline: signal trace centered between two reference planes. */
typedef struct {
    double w;              /**< Trace width in mils */
    double b;              /**< Total spacing between reference planes in mils */
    double t;              /**< Copper thickness in mils */
    double dk;             /**< Dielectric constant εr */
    double df;             /**< Loss tangent */
    double roughness_um;   /**< Copper roughness Rq in μm */
} StriplineGeometry;

/** Asymmetric stripline: signal trace offset from center between planes. */
typedef struct {
    double w;              /**< Trace width in mils */
    double h1;             /**< Distance to nearer reference plane in mils */
    double h2;             /**< Distance to farther reference plane in mils */
    double t;              /**< Copper thickness in mils */
    double dk;             /**< Dielectric constant εr */
    double df;             /**< Loss tangent */
    double roughness_um;   /**< Copper roughness Rq in μm */
} AsymmetricStriplineGeometry;

/** Differential microstrip pair: two coupled surface traces. */
typedef struct {
    double w;              /**< Trace width in mils (each trace) */
    double s;              /**< Edge-to-edge spacing in mils */
    double h;              /**< Dielectric height to reference plane in mils */
    double t;              /**< Copper thickness in mils */
    double dk;             /**< Dielectric constant εr */
    double df;             /**< Loss tangent */
    double roughness_um;   /**< Copper roughness Rq in μm */
} DiffPairMicrostripGeometry;

/** Differential stripline pair: two coupled buried traces. */
typedef struct {
    double w;              /**< Trace width in mils (each) */
    double s;              /**< Edge-to-edge spacing in mils */
    double b;              /**< Total spacing between planes in mils */
    double t;              /**< Copper thickness in mils */
    double dk;             /**< Dielectric constant εr */
    double df;             /**< Loss tangent */
    double roughness_um;   /**< Copper roughness Rq in μm */
} DiffPairStriplineGeometry;

/* ── L4: IPC-2141 Characteristic Impedance Formulae ────────────────────── */

/**
 * Surface microstrip impedance (IPC-2141, §5.2).
 *
 * For w/h ≤ 1:
 *   Z0 = (87 / √(εr + 1.41)) · ln(5.98h / (0.8w + t))
 * For w/h > 1:
 *   Z0 = (120π / √εeff) / [w/h + 1.393 + 0.667·ln(w/h + 1.444)]
 *
 * where εeff = (εr+1)/2 + (εr-1)/2 · (1 + 12h/w)^(-1/2) - (εr-1)·t/(4.6·h·√(w/h))
 *
 * @return Z0 in Ω, or -1 on invalid input
 */
double microstrip_z0_ipc2141(const MicrostripGeometry *geo);

/**
 * Effective dielectric constant for microstrip (IPC-2141).
 * This is the quasi-TEM effective permittivity, accounting for
 * the fact that fields are partially in air and partially in substrate.
 *
 * @return εeff (dimensionless, between 1 and εr)
 */
double microstrip_effective_dk_ipc2141(const MicrostripGeometry *geo);

/**
 * Surface microstrip impedance — Hammerstad-Jensen improved model.
 * More accurate for wider traces and thicker substrates.
 * Accounts for frequency dispersion (εeff vs frequency).
 *
 * Reference: Hammerstad & Jensen, "Accurate Models for Microstrip
 *   Computer-Aided Design", 1980 IEEE MTT-S Digest.
 *
 * @param freq_ghz Frequency for dispersion calculation
 * @return Z0 in Ω
 */
double microstrip_z0_hammerstad(const MicrostripGeometry *geo, double freq_ghz);

/**
 * Symmetric stripline impedance (IPC-2141, §5.3).
 *
 * Z0 = (60 / √εr) · ln(4b / (0.67π·w·(0.8 + t/w)))
 *
 * For w/b < 0.35 (narrow trace approximation):
 * Z0 = (60 / √εr) · ln(1.9b / (0.8w + t))
 *
 * @return Z0 in Ω, or -1 on invalid input
 */
double stripline_z0_ipc2141(const StriplineGeometry *geo);

/**
 * Asymmetric stripline impedance (IPC-2141, §5.4).
 *
 * Z0 = (80 / √εr) · ln(1.9(2h1+t) / (0.8w+t)) · (1 - h1/(4(h1+h2+t)))
 *
 * @return Z0 in Ω
 */
double asymmetric_stripline_z0_ipc2141(const AsymmetricStriplineGeometry *geo);

/**
 * Embedded microstrip impedance — with solder mask coating.
 * Reduces Z0 by 2-5 Ω vs uncovered microstrip.
 *
 * @return Z0 in Ω
 */
double embedded_microstrip_z0(const EmbeddedMicrostripGeometry *geo);

/* ── L4: Differential Impedance ────────────────────────────────────────── */

/**
 * Differential microstrip impedance (IPC-2141, §5.5).
 *
 * Zdifferential = 2·Z0·(1 - 0.48·exp(-0.96·s/h))
 * Zodd = Z0·(1 - 0.48·exp(-0.96·s/h))
 * Zeven = Z0·(1 + 0.48·exp(-0.96·s/h))
 *
 * where Z0 is the single-ended microstrip impedance of one trace.
 *
 * @return ImpedanceResult with Zdiff, Zodd, Zeven filled in
 */
ImpedanceResult diffpair_microstrip_z0(const DiffPairMicrostripGeometry *geo);

/**
 * Differential stripline impedance (broadside-coupled, IPC-2141).
 *
 * Zdifferential = 2·Z0·(1 - 0.374·exp(-2.9·s/b))
 *
 * @return ImpedanceResult
 */
ImpedanceResult diffpair_stripline_z0(const DiffPairStriplineGeometry *geo);

/* ── L5: Impedance Solver ──────────────────────────────────────────────── */

/**
 * Solve for trace width given target impedance using iterative search.
 * Uses the secant method (quasi-Newton) for fast convergence.
 *
 * @param geo Base geometry (h, t, dk must be set; w is initial guess)
 * @param target Target Z0 in Ω
 * @param tolerance Convergence tolerance in Ω (e.g., 0.1)
 * @param max_iter Maximum iterations (e.g., 50)
 * @return Required trace width in mils, or -1 if no convergence
 */
double microstrip_solve_width(const MicrostripGeometry *geo, double target,
                               double tolerance, int max_iter);

/**
 * Solve for differential pair spacing given target Zdiff.
 *
 * @param geo Base geometry with fixed w, h, t, dk; s is initial guess
 * @param target_zdiff Target differential impedance
 * @return Required spacing in mils, or -1 if no convergence
 */
double diffpair_solve_spacing(const DiffPairMicrostripGeometry *geo,
                               double target_zdiff, double tolerance, int max_iter);

/* ── L3: Transmission Line Theory ──────────────────────────────────────── */

/**
 * Propagation delay per unit length for a given effective dielectric constant.
 *
 * tpd = √(εeff) / c   where c = 11.8 in/ns (speed of light in vacuum)
 *
 * @param effective_dk Effective dielectric constant εeff
 * @return Propagation delay in ps/inch
 */
static inline double propagation_delay_ps_per_inch(double effective_dk) {
    /* Speed of light: 11.80285 in/ns → 1/c = 84.725 ps/inch in vacuum */
    return 84.725 * sqrt(effective_dk);
}

/**
 * Wavelength in dielectric at given frequency.
 *
 * λ = c / (f · √εeff)
 *
 * @param freq_ghz Frequency in GHz
 * @param effective_dk Effective dielectric constant
 * @return Wavelength in inches
 */
static inline double wavelength_inches(double freq_ghz, double effective_dk) {
    if (freq_ghz <= 0.0 || effective_dk <= 0.0) return -1.0;
    return 11.80285 / (freq_ghz * sqrt(effective_dk));
}

/**
 * Critical length rule: trace is "electrically long" when length > λ/10.
 * Beyond this, transmission line effects become significant.
 *
 * @param freq_ghz Maximum frequency component in GHz
 * @param effective_dk Effective dielectric constant
 * @return Critical length in inches
 */
static inline double critical_length_inches(double freq_ghz, double effective_dk) {
    return wavelength_inches(freq_ghz, effective_dk) / 10.0;
}

/**
 * Reflection coefficient at an impedance discontinuity.
 *
 * Γ = (ZL - Z0) / (ZL + Z0)
 *
 * @param z0 Source/line impedance in Ω
 * @param zl Load impedance in Ω
 * @return Reflection coefficient (magnitude ≤ 1 for passive loads)
 */
static inline double reflection_coefficient(double z0, double zl) {
    if (z0 + zl == 0.0) return 0.0;
    return (zl - z0) / (zl + z0);
}

/**
 * Return loss in dB: RL = -20·log10(|Γ|).
 *
 * @param gamma Reflection coefficient
 * @return Return loss in dB, INFINITY for perfect match
 */
static inline double return_loss_db(double gamma) {
    double abs_gamma = (gamma < 0.0) ? -gamma : gamma;
    if (abs_gamma < 1e-15) return INFINITY;
    return -20.0 * log10(abs_gamma);
}

/**
 * VSWR (Voltage Standing Wave Ratio) from reflection coefficient.
 *
 * VSWR = (1 + |Γ|) / (1 - |Γ|)
 */
static inline double vswr_from_gamma(double gamma) {
    double abs_gamma = (gamma < 0.0) ? -gamma : gamma;
    if (abs_gamma >= 1.0) return INFINITY;
    return (1.0 + abs_gamma) / (1.0 - abs_gamma);
}

#endif /* PCB_IMPEDANCE_H */
