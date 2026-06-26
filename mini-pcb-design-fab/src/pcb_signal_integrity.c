/**
 * pcb_signal_integrity.c — Signal Integrity Analysis
 *
 * Implements crosstalk modeling (NEXT/FEXT), reflection analysis,
 * eye diagram estimation, and transmission line loss calculations.
 *
 * Knowledge Levels:
 *   L3: Telegrapher's equations, propagation constant
 *   L4: NEXT/FEXT coupling models, crosstalk saturation
 *   L5: Eye diagram estimation algorithm
 *   L6: BER estimation, reflection lattice diagram
 */

#include "pcb_signal_integrity.h"
#include "pcb_stackup.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

/* ── L4: Crosstalk Calculation ──────────────────────────────────────────── */

/**
 * Full crosstalk analysis: NEXT, FEXT, saturation check.
 *
 * Model: lossless coupled transmission lines (weak coupling).
 *
 * NEXT coefficient: K_NEXT = (Lm/Ls + Cm/Cs) / 4
 * FEXT coefficient: K_FEXT = (Lm/Ls - Cm/Cs) / (2 · tpd)
 *
 * NEXT saturates when coupling length > tr / (2·tpd):
 *   NEXT_sat = K_NEXT · V_source
 *
 * For lengths < saturation:
 *   NEXT(actual) = NEXT_sat · actual_length / saturation_length
 *
 * FEXT is proportional to coupling length and rate of change:
 *   FEXT = K_FEXT · V_source · tr · coupling_length
 */
CrosstalkResult crosstalk_calculate(const CrosstalkParams *params) {
    CrosstalkResult result;
    memset(&result, 0, sizeof(result));

    if (!params || params->z0 <= 0.0 || params->tr_ps <= 0.0) return result;

    /* Per-unit-length parameters */
    double ls = params->lm_nh_per_inch;
    double lm = params->lm_nh_per_inch_mutual;
    double cs = params->cm_pf_per_inch;
    double cm = params->cm_pf_per_inch_mutual;

    /* Propagation delay per inch */
    double tpd = sqrt(ls * 1e-9 * cs * 1e-12) * 1e12;  /* ps/inch */
    if (tpd <= 0.0) tpd = 140.0;  /* ~140 ps/inch for FR-4 stripline */

    /* Saturation length */
    double l_sat = params->tr_ps / (2.0 * tpd);
    result.saturation_length_inch = l_sat;

    /* NEXT coefficient */
    double k_next = (lm/ls + cm/cs) / 4.0;

    /* NEXT peak voltage */
    if (params->coupling_length_inch >= l_sat) {
        result.is_saturation = 1;
        result.next_mv = k_next * params->v_source * 1000.0;
    } else {
        result.is_saturation = 0;
        result.next_mv = k_next * params->v_source *
                         (params->coupling_length_inch / l_sat) * 1000.0;
    }

    /* FEXT coefficient */
    double k_fext = (lm/ls - cm/cs) / (2.0 * tpd);

    /* FEXT peak */
    result.fext_mv = fabs(k_fext) * params->v_source / params->tr_ps *
                     params->coupling_length_inch * 1000.0;

    /* Percentage of signal swing */
    if (params->v_source > 0.0) {
        result.next_pct = result.next_mv / (params->v_source * 1000.0) * 100.0;
        result.fext_pct = result.fext_mv / (params->v_source * 1000.0) * 100.0;
    }

    return result;
}

double crosstalk_fext_peak(const CrosstalkParams *params, double length_inch) {
    if (!params || params->tr_ps <= 0.0) return 0.0;

    double ls = params->lm_nh_per_inch;
    double lm = params->lm_nh_per_inch_mutual;
    double cs = params->cm_pf_per_inch;
    double cm = params->cm_pf_per_inch_mutual;

    if (ls <= 0.0 || cs <= 0.0) return 0.0;

    double tpd = sqrt(ls * 1e-9 * cs * 1e-12) * 1e12;
    if (tpd <= 0.0) tpd = 140.0;

    double k_fext = (lm/ls - cm/cs) / (2.0 * tpd);
    return fabs(k_fext) * params->v_source / params->tr_ps * length_inch * 1000.0;
}

/* ── L4: Reflection Lattice Diagram ─────────────────────────────────────── */

/**
 * Build a reflection lattice (bounce) diagram.
 *
 * Given source impedance Zs, line Z0, load Zl, and one-way delay tpd:
 *
 * Step 1: Initial voltage at line input:
 *   V_in(0) = V_source · Z0 / (Zs + Z0)
 *
 * Step 2: Reflection coefficients:
 *   Γs = (Zs - Z0) / (Zs + Z0)    (source reflection)
 *   Γl = (Zl - Z0) / (Zl + Z0)    (load reflection)
 *
 * Step 3: Each bounce adds:
 *   V_load(t) = V_load(t-) + V_incident(t-2·k·tpd) · (1+Γl) · (Γs·Γl)^k
 *
 * The lattice diagram tracks voltage at the load over multiple reflections.
 */
void reflection_lattice_diagram(double z0, double zs, double zl,
                                 double tpd_oneway, double v_initial,
                                 int num_reflections,
                                 double *times, double *voltages) {
    if (!times || !voltages || num_reflections < 1) return;

    double gamma_s = (zs + z0 != 0.0) ? (zs - z0) / (zs + z0) : 0.0;
    double gamma_l = (zl + z0 != 0.0) ? (zl - z0) / (zl + z0) : 0.0;

    /* Initial incident wave amplitude at line input */
    double v_inc0 = (z0 + zs != 0.0) ? v_initial * z0 / (z0 + zs) : 0.0;

    /* Transmission coefficient at load: T_l = 1 + Γ_l */
    double t_l = 1.0 + gamma_l;

    double v_load = 0.0;

    /* t=0: no signal at load yet */
    times[0] = 0.0;
    voltages[0] = 0.0;

    /* Each round trip = 2 * tpd */
    for (int k = 0; k < num_reflections; k++) {
        /* Incident wave arrives at load at t = (2k+1) * tpd */
        double arrival_time = (2.0 * k + 1.0) * tpd_oneway;
        times[k + 1] = arrival_time;

        /* Amplitude after k round trips */
        double v_inc = v_inc0 * pow(gamma_s * gamma_l, k) * t_l;

        v_load += v_inc;
        voltages[k + 1] = v_load;
    }

    /* Set initial */
    times[0] = 0.0;
    voltages[0] = 0.0;
}

/**
 * Thévenin termination: two-resistor divider to Vdd.
 *
 * Constraints:
 *   R1 || R2 = Z0  (match for reflections)
 *   R2/(R1+R2) · Vdd = Vref  (termination voltage)
 *
 * Solving:
 *   R1 = Z0 · Vdd / Vref
 *   R2 = Z0 · Vdd / (Vdd - Vref)
 *
 *   Then scale both until R1||R2 ≈ Z0.
 *   Actually: R1 = Z0 / k, R2 = Z0 / (1-k) where k = Vref/Vdd
 *   Wait — that's not right either.
 *
 * Exact solution:
 *   Let k = Vref/Vdd (termination ratio).
 *   R1 = Z0 / k,  R2 = Z0 / (1-k), then R1||R2 = Z0.
 *   But V_thevenin = R2/(R1+R2) · Vdd = Z0/(1-k) / (Z0/k + Z0/(1-k)) · Vdd
 *                    = 1/(1-k) / (1/k + 1/(1-k)) · Vdd = k · Vdd ✓
 */
void thevenin_termination(double z0, double vdd, double vref,
                           double *r1_to_vdd, double *r2_to_gnd) {
    if (vdd <= 0.0 || vref < 0.0 || vref > vdd) {
        if (r1_to_vdd) *r1_to_vdd = 0.0;
        if (r2_to_gnd) *r2_to_gnd = 0.0;
        return;
    }

    double k = vref / vdd;
    if (k <= 0.0 || k >= 1.0) {
        if (r1_to_vdd) *r1_to_vdd = z0;
        if (r2_to_gnd) *r2_to_gnd = z0;
        return;
    }

    *r1_to_vdd = z0 / k;
    *r2_to_gnd = z0 / (1.0 - k);
}

/* ── L5: Eye Diagram Estimation ─────────────────────────────────────────── */

/**
 * Estimate eye diagram parameters using worst-case analysis.
 *
 * Eye height loss = IL(dB) + crosstalk + ISI margin
 * Eye width reduction = jitter from ISI + crosstalk + noise
 *
 * Simplified model:
 *   eye_height = V_swing · 10^(-IL/20) - 2·crosstalk - 6·noise_rms
 *   eye_width  = UI · (1 - tr_ps/(2·UI_ps))
 *   jitter_rms = sqrt(tr_ps²/12 + noise²/(dV/dt)²)
 */
EyeDiagram eye_diagram_estimate(double data_rate_gbps, double tr_ps,
                                 double channel_loss_db, double crosstalk_mv,
                                 double noise_rms_mv, double voltage_swing,
                                 double sampling_point_ui) {
    (void)sampling_point_ui;
    EyeDiagram eye;
    memset(&eye, 0, sizeof(eye));

    if (data_rate_gbps <= 0.0 || voltage_swing <= 0.0) return eye;

    double ui_ps = 1000.0 / data_rate_gbps;  /* Unit interval in ps */

    /* Voltage loss from channel attenuation */
    double v_attenuated = voltage_swing * pow(10.0, -channel_loss_db / 20.0);

    /* Subtract crosstalk and noise margins */
    double crosstalk_v = crosstalk_mv / 1000.0;
    double noise_v = noise_rms_mv / 1000.0;

    eye.eye_height_v = v_attenuated - 2.0 * crosstalk_v - 6.0 * noise_v;
    if (eye.eye_height_v < 0.0) eye.eye_height_v = 0.0;

    /* Eye width: UI minus jitter effects */
    double jitter_deterministic = tr_ps * 0.1;  /* Rough DJ from ISI */
    double jitter_random = noise_v / (v_attenuated / tr_ps);  /* RJ from noise */
    eye.jitter_rms_ps = sqrt(jitter_deterministic*jitter_deterministic +
                              jitter_random*jitter_random);
    eye.jitter_pp_ps = eye.jitter_rms_ps * 14.0;  /* ~14σ for BER 1e-12 */

    eye.eye_width_ps = ui_ps - eye.jitter_pp_ps - tr_ps * 0.3;
    if (eye.eye_width_ps < 0.0) eye.eye_width_ps = 0.0;

    eye.eye_width_ui = eye.eye_width_ps / ui_ps;

    /* SNR at decision point */
    if (noise_v > 0.0) {
        eye.snr_db = 20.0 * log10(eye.eye_height_v / 2.0 / noise_v);
    } else {
        eye.snr_db = 99.0;
    }

    /* BER estimate from eye height */
    eye.ber_estimate = ber_from_eye_height(eye.eye_height_v, noise_v);

    eye.is_open = (eye.eye_height_v > 0.05 * voltage_swing &&
                   eye.eye_width_ps > 0.1 * ui_ps) ? 1 : 0;

    return eye;
}

/* ── L5: BER from Eye Height ────────────────────────────────────────────── */

/**
 * BER from Q-factor using the complementary error function.
 *
 * BER = 0.5 · erfc(Q / √2) ≈ exp(-Q²/2) / (Q · √(2π))  for Q > 3.
 *
 * For symmetric eye with RMS noise σ:
 * Q = (μ1 - μ0) / (σ1 + σ0) ≈ eye_height / (2 · σ)
 */
double ber_from_eye_height(double eye_height_v, double noise_rms_v) {
    if (noise_rms_v <= 0.0) {
        return (eye_height_v > 0.0) ? 1e-20 : 0.5;
    }
    double q = eye_height_v / (2.0 * noise_rms_v);
    return ber_from_q_factor(q);
}

/**
 * BER from Q-factor.
 *
 * Uses the C99 erfc() function directly.
 *
 * BER = 0.5 * erfc(Q / sqrt(2))
 */
double ber_from_q_factor(double q) {
    if (q <= 0.0) return 0.5;
    if (q > 20.0) return 0.0;  /* Effectively zero for measurable BER */

    return 0.5 * erfc(q / M_SQRT2);
}

/* ── L3: Propagation Constant for PCB Trace ─────────────────────────────── */

/**
 * Calculate α (attenuation) and β (phase) for a PCB trace.
 *
 * Conductor loss (skin effect):
 *   αc = R_ac / (2 · Z0)  [Np/m]
 *   For f > f_skin: R_ac ≈ √(π·f·μ0·ρ) / w   [Ω/m]
 *
 * Dielectric loss:
 *   αd = π · f · √(εeff) · tan δ / c  [Np/m]
 *
 * Convert Np/m → dB/inch: multiply by 8.6858896 / 39.37
 */
void propagation_constant_trace(double z0, double trace_width_mils,
                                 double copper_weight_oz, double dk, double df,
                                 double freq_hz,
                                 double *alpha_db_per_inch,
                                 double *beta_rad_per_inch) {
    if (freq_hz <= 0.0 || z0 <= 0.0 || trace_width_mils <= 0.0) {
        if (alpha_db_per_inch) *alpha_db_per_inch = 0.0;
        if (beta_rad_per_inch) *beta_rad_per_inch = 0.0;
        return;
    }

    /* Conductor loss: skin effect */
    double skin_m = skin_depth_um(freq_hz) * 1e-6;  /* meters */
    double width_m = trace_width_mils * 0.0000254;  /* mils → meters */
    double thickness_m = copper_oz_to_um(copper_weight_oz) * 1e-6;

    /* AC resistance per meter */
    double rho = 1.72e-8;  /* Ω·m (copper) */
    double rac_per_m;
    if (skin_m < thickness_m) {
        /* Skin effect: current flows in skin depth on periphery */
        rac_per_m = rho / (width_m * skin_m);
    } else {
        /* DC regime: uniform current */
        rac_per_m = rho / (width_m * thickness_m);
    }

    double alpha_c_np_per_m = rac_per_m / (2.0 * z0);

    /* Dielectric loss */
    double c0 = 299792458.0;  /* m/s */
    double alpha_d_np_per_m = M_PI * freq_hz * sqrt(dk) * df / c0;

    /* Total attenuation */
    double alpha_np_per_m = alpha_c_np_per_m + alpha_d_np_per_m;

    /* Convert to dB/inch: 1 Np/m = 8.6858896 dB/m, 1 m = 39.3701 inch */
    double alpha_db_per_m = alpha_np_per_m * 8.6858896;
    *alpha_db_per_inch = alpha_db_per_m / 39.3701;

    /* Phase constant: β = 2π·f·√(εeff)/c */
    *beta_rad_per_inch = (2.0 * M_PI * freq_hz * sqrt(dk)) /
                         (c0 * 39.3701);
}

/**
 * Skin depth in copper.
 *
 * δ = √(ρ / (π · f · μ0))
 *
 * ρ_Cu = 1.72e-8 Ω·m
 * μ0 = 4πe-7 H/m
 *
 * At 1 GHz: δ ≈ 2.09 μm
 * At 10 MHz: δ ≈ 20.9 μm
 */
double skin_depth_um(double freq_hz) {
    if (freq_hz <= 0.0) return INFINITY;

    double rho = 1.72e-8;   /* Ω·m */
    double mu0 = 4.0 * M_PI * 1e-7;

    return sqrt(rho / (M_PI * freq_hz * mu0)) * 1e6;  /* meters → μm */
}

/**
 * AC resistance of a trace including skin effect.
 *
 * Rdc = ρ · L / (w · t)
 *
 * For δ < t/2 (full skin effect):
 *   Rac = ρ · L / (w · δ)
 *
 * For intermediate regime:
 *   Rac = Rdc · √(1 + (t/δ)^4 / 48)   (approximate transition)
 */
double trace_ac_resistance(double trace_width_mils, double trace_length_inch,
                            double copper_weight_oz, double freq_hz) {
    if (trace_width_mils <= 0.0 || trace_length_inch <= 0.0 || freq_hz < 0.0)
        return 0.0;

    /* Convert to metric */
    double w = trace_width_mils * 0.0000254;       /* m */
    double L = trace_length_inch * 0.0254;          /* m */
    double t = copper_oz_to_um(copper_weight_oz) * 1e-6;  /* m */

    double rho = 1.72e-8;
    double rdc = rho * L / (w * t);

    if (freq_hz <= 0.0) return rdc;

    double skin = skin_depth_um(freq_hz) * 1e-6;

    if (skin >= t) {
        /* DC/low frequency: uniform current */
        return rdc;
    }

    /* Skin effect: Rac ≈ ρ·L/(w·δ) for δ << t */
    double rac = rdc * sqrt(1.0 + pow(t/skin, 4.0) / 48.0);

    return rac;
}
