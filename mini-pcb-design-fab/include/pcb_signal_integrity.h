/**
 * pcb_signal_integrity.h — Signal Integrity Analysis (L3 Math, L4-L6 Problems)
 *
 * Signal integrity analysis for PCB design: crosstalk, reflection, ringing,
 * eye diagrams, ISI, and timing analysis. Based on transmission line theory
 * and electromagnetic coupling models.
 *
 * Reference: Johnson & Graham, "High-Speed Digital Design" (1993)
 * Reference: Bogatin, "Signal and Power Integrity — Simplified" (Ch. 8-13)
 * Reference: Hall & Heck, "Advanced Signal Integrity for High-Speed Digital
 *   Designs" (2009)
 * Reference: Stephen Hall, "High-Speed Digital System Design" (2000)
 *
 * Knowledge Levels:
 *   L1: SIRiseTime, CrosstalkParams, EyeDiagram definitions
 *   L2: Crosstalk mechanisms (capacitive + inductive coupling)
 *   L3: Coupled transmission line equations (telegrapher's equations)
 *   L4: Crosstalk saturation length, critical length rules
 *   L5: FEXT/NEXT calculation algorithms
 *   L6: Eye diagram margin analysis
 */

#ifndef PCB_SIGNAL_INTEGRITY_H
#define PCB_SIGNAL_INTEGRITY_H

#include <stdint.h>
#include <math.h>

/* ── L1: Rise/Fall Time ────────────────────────────────────────────────── */

/** Signal edge rate characterization.
 *  Rise time tr is typically 10%-90% of signal swing.
 *  For a given bandwidth BW, tr ≈ 0.35 / BW (for single-pole RC response). */
typedef struct {
    double tr_ps;         /**< Rise time (10-90%) in picoseconds */
    double tf_ps;         /**< Fall time (90-10%) in picoseconds */
    double voltage_swing; /**< Peak-to-peak voltage swing in V */
    double v_high;        /**< Logic high voltage */
    double v_low;         /**< Logic low voltage */
} SIRiseTime;

/**
 * Bandwidth to rise time conversion (single-pole approximation).
 *
 * BW(GHz) ≈ 0.35 / tr(ns)
 *
 * @param tr_ps Rise time in picoseconds
 * @return Bandwidth in GHz
 */
static inline double risetime_to_bandwidth_ghz(double tr_ps) {
    if (tr_ps <= 0.0) return INFINITY;
    return 0.35 / (tr_ps / 1000.0);
}

/**
 * Rise time to bandwidth conversion.
 *
 * tr(ns) ≈ 0.35 / BW(GHz)
 *
 * @param bw_ghz Bandwidth in GHz
 * @return Rise time in picoseconds
 */
static inline double bandwidth_to_risetime_ps(double bw_ghz) {
    if (bw_ghz <= 0.0) return INFINITY;
    return 0.35 / bw_ghz * 1000.0;
}

/* ── L1: Crosstalk Parameters ──────────────────────────────────────────── */

/** Coupled transmission line parameters for crosstalk analysis. */
typedef struct {
    double lm_nh_per_inch;  /**< Self-inductance per unit length (nH/inch) */
    double lm_nh_per_inch_mutual; /**< Mutual inductance per unit length */
    double cm_pf_per_inch;  /**< Self-capacitance per unit length (pF/inch) */
    double cm_pf_per_inch_mutual; /**< Mutual capacitance per unit length */
    double coupling_length_inch;  /**< Length of parallel run */
    double tr_ps;            /**< Source rise time */
    double z0;               /**< Characteristic impedance of each line */
    double v_source;         /**< Source voltage swing */
} CrosstalkParams;

/** Crosstalk result: FEXT (far-end) and NEXT (near-end) magnitudes. */
typedef struct {
    double fext_mv;        /**< Far-end crosstalk peak voltage in mV */
    double next_mv;        /**< Near-end crosstalk peak voltage in mV */
    double fext_pct;       /**< FEXT as % of signal swing */
    double next_pct;       /**< NEXT as % of signal swing */
    double saturation_length_inch; /**< Length where NEXT saturates */
    int    is_saturation;  /**< 1 if coupling length > saturation length */
} CrosstalkResult;

/* ── L4: Crosstalk Calculation ─────────────────────────────────────────── */

/**
 * Near-End Crosstalk (NEXT) calculation.
 *
 * NEXT = (1/4) · (Lm/Ls + Cm/Cs) · V_source
 *
 * NEXT saturates when coupling length > tr / (2 · tpd).
 * Saturation NEXT = (1/4) · (Lm/Ls + Cm/Cs) · V_source · (1 - exp(-2·α·l_sat))
 *
 * where α is the attenuation constant and l_sat is the saturation length.
 *
 * @param params Coupled line parameters
 * @return CrosstalkResult with all fields populated
 */
CrosstalkResult crosstalk_calculate(const CrosstalkParams *params);

/**
 * Far-End Crosstalk (FEXT) calculation.
 *
 * FEXT = -(1/2) · (tr / (sqrt(LC))) · (Lm/Ls - Cm/Cs) · V_source / tr · length
 *
 * In homogeneous media (stripline), Lm/Ls = Cm/Cs, so FEXT ≈ 0.
 * In inhomogeneous media (microstrip), they differ → non-zero FEXT.
 *
 * @param params Coupled line parameters
 * @param length_inch Coupling length
 * @return FEXT peak voltage in mV
 */
double crosstalk_fext_peak(const CrosstalkParams *params, double length_inch);

/**
 * Crosstalk saturation length: the length beyond which NEXT amplitude
 * no longer increases because the coupled pulse fully propagates.
 *
 * l_sat = tr / (2 · tpd)   where tpd is the propagation delay per unit length.
 *
 * @param tr_ps Rise time in ps
 * @param effective_dk Effective dielectric constant
 * @return Saturation length in inches
 */
static inline double crosstalk_saturation_length(double tr_ps,
                                                   double effective_dk) {
    double tpd = 84.725 * sqrt(effective_dk);  /* ps/inch */
    if (tpd <= 0.0) return INFINITY;
    return tr_ps / (2.0 * tpd);
}

/* ── L2: Reflection and Termination ────────────────────────────────────── */

/**
 * Reflection diagram (lattice diagram) analysis.
 * Tracks multiple reflections at source and load for a lossless line.
 *
 * @param z0 Line characteristic impedance in Ω
 * @param zs Source impedance in Ω
 * @param zl Load impedance in Ω
 * @param tpd_oneway One-way propagation delay in ps
 * @param v_initial Initial step voltage
 * @param num_reflections Number of bounces to track
 * @param times Output array of event times (must be sized num_reflections+1)
 * @param voltages Output array of load voltages at each time step
 */
void reflection_lattice_diagram(double z0, double zs, double zl,
                                 double tpd_oneway, double v_initial,
                                 int num_reflections,
                                 double *times, double *voltages);

/**
 * Calculate source series termination resistor value.
 * Rs = Z0 - Rout   (for matching at source)
 *
 * @param z0 Line impedance in Ω
 * @param driver_rout Driver output resistance in Ω
 * @return Recommended series termination resistor in Ω
 */
static inline double series_termination_r(double z0, double driver_rout) {
    double r = z0 - driver_rout;
    return (r > 0.0) ? r : 0.0;
}

/**
 * Calculate parallel termination resistor value.
 * Typically Rt = Z0 (placed at load, to Vtt = Vdd/2 for SSTL, or to Vdd for
 * pull-up only).
 *
 * For Thévenin termination: two resistors R1 (to Vdd) and R2 (to GND)
 * such that R1||R2 = Z0 and (R2/(R1+R2))*Vdd = Vref.
 */
void thevenin_termination(double z0, double vdd, double vref,
                           double *r1_to_vdd, double *r2_to_gnd);

/* ── L6: Eye Diagram Analysis ──────────────────────────────────────────── */

/** Eye diagram measurement result. */
typedef struct {
    double eye_height_v;       /**< Vertical eye opening in V */
    double eye_width_ps;       /**< Horizontal eye opening in ps */
    double eye_width_ui;       /**< Horizontal eye opening in unit intervals */
    double jitter_rms_ps;      /**< RMS jitter in ps */
    double jitter_pp_ps;       /**< Peak-to-peak jitter in ps */
    double snr_db;             /**< Signal-to-noise ratio at decision point */
    double ber_estimate;       /**< Estimated bit error rate (Q-factor method) */
    int    is_open;            /**< 1 if eye is open (positive height and width) */
} EyeDiagram;

/**
 * Estimate eye diagram parameters from transmission line and driver/receiver
 * characteristics. Simplified worst-case analysis.
 *
 * @param data_rate_gbps Data rate in Gbps
 * @param tr_ps Rise time in ps
 * @param channel_loss_db Channel insertion loss at Nyquist frequency
 * @param crosstalk_mv Total crosstalk amplitude at receiver in mV
 * @param noise_rms_mv RMS noise at receiver in mV
 * @param voltage_swing Transmitter swing in V
 * @param sampling_point_ui Sampling point as fraction of UI (0.0-1.0)
 * @return EyeDiagram estimate
 */
EyeDiagram eye_diagram_estimate(double data_rate_gbps, double tr_ps,
                                 double channel_loss_db, double crosstalk_mv,
                                 double noise_rms_mv, double voltage_swing,
                                 double sampling_point_ui);

/**
 * Estimate BER from eye height and RMS noise using Q-factor method.
 *
 * Q = (V1 - V0) / (σ1 + σ0)
 * BER = 0.5 · erfc(Q / √2)
 *
 * For symmetric eyes: Q ≈ eye_height / (2 · noise_rms)
 *
 * @param eye_height_v Vertical eye opening in V
 * @param noise_rms_v RMS noise voltage
 * @return Estimated BER
 */
double ber_from_eye_height(double eye_height_v, double noise_rms_v);

/**
 * Q-factor to BER conversion using complementary error function.
 *
 * BER = 0.5 * erfc(Q / sqrt(2))
 *
 * @param q Q-factor
 * @return BER estimate
 */
double ber_from_q_factor(double q);

/* ── L3: Telegrapher's Equations (Frequency Domain) ────────────────────── */

/**
 * Propagation constant γ = α + jβ for a PCB trace at given frequency.
 *
 * α = α_condutor + α_dielectric  (total attenuation constant in Np/m)
 * β = 2π f √(εeff) / c           (phase constant in rad/m)
 *
 * Conductor loss: αc = R / (2·Z0)  where R is AC resistance with skin effect
 * Dielectric loss: αd = π f √(εeff) tan δ / c
 *
 * @param z0 Characteristic impedance in Ω
 * @param trace_width_mils Trace width
 * @param copper_weight_oz Copper weight
 * @param dk Dielectric constant
 * @param df Loss tangent
 * @param freq_hz Frequency in Hz
 * @param alpha_db_per_inch Output: attenuation in dB/inch
 * @param beta_rad_per_inch Output: phase constant in rad/inch
 */
void propagation_constant_trace(double z0, double trace_width_mils,
                                 double copper_weight_oz, double dk, double df,
                                 double freq_hz,
                                 double *alpha_db_per_inch,
                                 double *beta_rad_per_inch);

/**
 * Skin depth in copper at given frequency.
 *
 * δ = √(ρ / (π · f · μ0))
 *
 * where ρ = 1.72e-8 Ω·m (copper resistivity),
 * μ0 = 4πe-7 H/m.
 *
 * @param freq_hz Frequency in Hz
 * @return Skin depth in meters (converted to μm for practical use)
 */
double skin_depth_um(double freq_hz);

/**
 * AC resistance of a trace including skin effect.
 *
 * Rac = Rdc · (t / δ) for δ < t (skin effect dominant)
 * Rac = Rdc for δ ≥ t (DC regime)
 *
 * @param trace_width_mils Trace width
 * @param trace_length_inch Trace length
 * @param copper_weight_oz Copper weight
 * @param freq_hz Frequency
 * @return AC resistance in Ω
 */
double trace_ac_resistance(double trace_width_mils, double trace_length_inch,
                            double copper_weight_oz, double freq_hz);

#endif /* PCB_SIGNAL_INTEGRITY_H */
