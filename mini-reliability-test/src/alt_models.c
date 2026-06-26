/**
 * alt_models.c — Accelerated Life Testing Models
 *
 * Implements L4 (Fundamental Laws: Arrhenius, Eyring, Coffin-Manson,
 * Peck, Black), L5 (ALT test planning), L7 (Applications: AEC-Q100,
 * JEDEC JESD22, HAST qualification).
 *
 * These physics-of-failure models translate elevated stress conditions
 * to acceleration factors, enabling life prediction from short-duration
 * accelerated tests.
 *
 * References:
 *   - Nelson, W. (1990). "Accelerated Testing: Statistical Models,
 *     Test Plans, and Data Analyses." Wiley.
 *   - JEDEC JESD91A, "Method for Developing Acceleration Models"
 *   - JEP122H, "Failure Mechanisms and Models for Semiconductor Devices"
 *   - McPherson, J.W. (2010). "Reliability Physics and Engineering."
 */

#include "alt.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>

/* Boltzmann constant in eV/K */
#define K_BOLTZMANN_EV 8.617333262145e-5

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ─── L4: Arrhenius Model ────────────────────────────────────────────── */

/*
 * Arrhenius acceleration factor:
 *
 *   AF = exp[(Ea/kB)·(1/T_use - 1/T_stress)]
 *
 * Svante Arrhenius (1889) discovered that the rate of many chemical
 * reactions follows k = A·exp(-Ea/(kB·T)). In reliability, this means
 * failure mechanisms governed by chemical/physical processes accelerate
 * exponentially with temperature.
 *
 * Key insight: AF depends on the TEMPERATURE DIFFERENCE in 1/T space,
 * not the absolute difference. A 10°C increase from 25°C gives a
 * different AF than from 125°C even though ΔT is the same.
 *
 * Example: Ea = 0.7 eV, T_use = 55°C (328.15 K), T_stress = 125°C (398.15 K)
 *   AF = exp[0.7/8.617e-5 · (1/328.15 - 1/398.15)]
 *     = exp[8121 · (0.003047 - 0.002512)]
 *     = exp[8121 · 0.000536] = exp(4.35) = 77.5
 *
 * So 1000 hours at 125°C ≈ 77,500 hours (~8.8 years) at 55°C.
 */
double arrhenius_af(double Ea, double T_use, double T_stress)
{
    if (Ea <= 0.0 || T_use <= 0.0 || T_stress <= T_use) return NAN;

    double factor = Ea / K_BOLTZMANN_EV;
    double inv_diff = 1.0 / T_use - 1.0 / T_stress;

    if (inv_diff <= 0.0) return NAN;

    return exp(factor * inv_diff);
}

/*
 * Project lifetime from accelerated test:
 *
 *   L_use = AF · L_stress
 *
 * This is the fundamental ALT equation. Given a measured failure time
 * at stress, we project the equivalent time at use conditions.
 *
 * Important caveat: this assumes the SAME failure mechanism operates
 * at both stress and use conditions. If the mechanism changes (e.g.,
 * a new failure mode activates at high temperature), the AF is invalid.
 * This is why ALT profiles must be designed to stay within the regime
 * where the acceleration model applies.
 */
double arrhenius_lifetime(double Ea, double T_use, double T_stress,
                           double stress_lifetime)
{
    double af = arrhenius_af(Ea, T_use, T_stress);
    if (isnan(af) || stress_lifetime <= 0.0) return NAN;
    return af * stress_lifetime;
}

/*
 * Required stress temperature to achieve target AF:
 *
 *   T_stress = [1/T_use - (kB/Ea)·ln(AF)]⁻¹
 *
 * This inverts the Arrhenius equation to determine the necessary
 * stress temperature. Useful for ALT test design when you have a
 * target acceleration factor (typically 50-500 for semiconductor ALT).
 *
 * For safety, T_stress must stay within the mechanism's valid range
 * (typically < 150°C for plastic packages, < 200°C for ceramic).
 */
double arrhenius_stress_temp(double Ea, double T_use, double target_af)
{
    if (Ea <= 0.0 || T_use <= 0.0 || target_af <= 1.0) return NAN;

    double inv_diff = (K_BOLTZMANN_EV / Ea) * log(target_af);
    double inv_T_stress = 1.0 / T_use - inv_diff;

    if (inv_T_stress <= 0.0) return NAN;  /* Target AF not achievable */

    return 1.0 / inv_T_stress;
}

/* ─── L4: Eyring Model ───────────────────────────────────────────────── */

/*
 * Eyring model for combined temperature + voltage stress:
 *
 *   AF = (T_stress/T_use)^n · exp[(Ea/kB)·(1/T_use - 1/T_stress)]
 *        · exp[B·(V_stress - V_use)]
 *
 * Henry Eyring (1935) generalized Arrhenius to include quantum
 * mechanical effects and non-thermal stress. The pre-factor
 * (T_stress/T_use)^n accounts for entropy effects; the exponential
 * term in V models voltage acceleration (e.g., for TDDB).
 *
 * For semiconductor gate oxide:
 *   n ≈ -1 to 0 (often negligible)
 *   B ≈ γ·(1/tox) where tox is oxide thickness
 *   Ea ≈ 0.6-0.9 eV for TDDB
 *
 * Reference: McPherson, J.W. (2010), "Reliability Physics and
 *            Engineering," Ch. 6.
 */
double eyring_af(double Ea, double T_use, double T_stress,
                  double S_use, double S_stress, double n, double B)
{
    if (Ea <= 0.0 || T_use <= 0.0 || T_stress <= T_use) return NAN;

    double af_temp = arrhenius_af(Ea, T_use, T_stress);
    if (isnan(af_temp)) return NAN;

    double af_nonthermal = 1.0;

    /* Temperature pre-factor */
    if (fabs(n) > 0.0 && T_stress > 0.0 && T_use > 0.0) {
        af_nonthermal *= pow(T_stress / T_use, n);
    }

    /* Non-thermal stress factor */
    if (fabs(B) > 0.0) {
        af_nonthermal *= exp(B * (S_stress - S_use));
    }

    return af_temp * af_nonthermal;
}

/* ─── L4: Coffin-Manson Model ────────────────────────────────────────── */

/*
 * Coffin-Manson thermal cycling AF:
 *
 *   AF = (ΔT_stress / ΔT_use)^m
 *
 * Named after L.F. Coffin (1954) and S.S. Manson (1954), who
 * independently discovered that fatigue life N_f ∝ (Δε_p)^(-1/c)
 * where Δε_p is the plastic strain range.
 *
 * In electronics reliability, the Coffin-Manson model applies to:
 *   - Solder joint fatigue (m ≈ 1.9 for SnPb, 2.4 for SAC305)
 *   - Wire bond fatigue (m ≈ 4-6)
 *   - Via/plated through-hole fatigue (m ≈ 2-4)
 *
 * The model assumes that each thermal cycle causes proportional damage,
 * and damage accumulates linearly (Palmgren-Miner rule).
 *
 * Example: ΔT_stress = 100°C, ΔT_use = 20°C, m = 2.4 (SAC305 solder)
 *   AF = (100/20)^2.4 = 5^2.4 = 47.6
 */
double coffin_manson_af(double delta_T_stress, double delta_T_use, double m)
{
    if (delta_T_stress <= 0.0 || delta_T_use <= 0.0 || m <= 0.0)
        return NAN;
    if (delta_T_stress < delta_T_use) return 1.0;

    return pow(delta_T_stress / delta_T_use, m);
}

/*
 * Enhanced Coffin-Manson with frequency correction:
 *
 *   AF = (ΔT_stress/ΔT_use)^m · (f_use/f_stress)^n
 *
 * The frequency correction accounts for the fact that slower cycling
 * (lower frequency) causes more damage per cycle because:
 *   - Creep processes have more time to develop
 *   - Stress relaxation in solder is more complete
 *   - Intermetallic growth proceeds further
 *
 * For SAC305 solder:
 *   m ≈ 2.4, n ≈ 0.1-0.3
 *
 * Reference: Norris & Landzberg (1969), IBM J. Res. Dev.
 */
double coffin_manson_freq_af(double delta_T_stress, double delta_T_use, double m,
                              double f_stress, double f_use, double n)
{
    double af_thermal = coffin_manson_af(delta_T_stress, delta_T_use, m);
    if (isnan(af_thermal)) return NAN;

    if (f_stress <= 0.0 || f_use <= 0.0) return NAN;

    double af_freq = 1.0;
    if (fabs(n) > 0.0) {
        af_freq = pow(f_use / f_stress, n);
    }

    return af_thermal * af_freq;
}

/* ─── L4: Peck Model (Temperature-Humidity) ──────────────────────────── */

/*
 * Peck model for humidity acceleration:
 *
 *   AF = (RH_stress / RH_use)^n · exp[(Ea/kB)·(1/T_use - 1/T_stress)]
 *
 * D. Stewart Peck (1986) at AT&T Bell Labs developed this model from
 * extensive THB (Temperature-Humidity-Bias) testing data. It is the
 * basis for JEDEC JESD22-A110 HAST (Highly Accelerated Stress Test).
 *
 * The power-law in RH reflects the physics:
 *   - n ≈ 2: moisture diffusion-limited corrosion (Fick's law)
 *   - n ≈ 3: electrochemical migration (dendrite growth)
 *
 * Typical Ea for humidity-driven failures: 0.7-0.9 eV.
 *
 * HAST test conditions (JESD22-A110):
 *   130°C / 85% RH — acceleration of ~100-200× over 85°C/85% RH
 *
 * Reference: Peck, D.S. (1986), "Comprehensive model for humidity
 *            testing correlation." IEEE IRPS, pp. 44-50.
 */
double peck_af(double Ea, double T_use, double T_stress,
                double RH_use, double RH_stress, double n)
{
    if (Ea <= 0.0 || T_use <= 0.0 || T_stress <= T_use) return NAN;
    if (RH_use <= 0.0 || RH_stress <= 0.0) return NAN;
    if (RH_use > 100.0 || RH_stress > 100.0) return NAN;

    double af_temp = arrhenius_af(Ea, T_use, T_stress);
    if (isnan(af_temp)) return NAN;

    double af_rh = pow(RH_stress / RH_use, n);

    return af_temp * af_rh;
}

/* ─── L4: Black's Electromigration Equation ──────────────────────────── */

/*
 * Black's equation for electromigration MTTF:
 *
 *   MTTF = A · J⁻ⁿ · exp(Ea/(kB·T))
 *
 * James R. Black (1969) at Motorola discovered that the MTTF of
 * aluminum interconnects follows this relationship. The equation
 * captures two key dependencies:
 *
 * 1. Current density J: Electrons transfer momentum to metal atoms
 *    via the "electron wind" force. n ≈ 1-2 depending on whether
 *    the process is nucleation-dominated (n=1) or growth-dominated (n=2).
 *    For copper interconnects, n ≈ 1.1 (void nucleation dominant).
 *
 * 2. Temperature T: Atomic diffusion follows Arrhenius kinetics with
 *    Ea ≈ 0.7-0.9 eV for Al, 0.9-1.2 eV for Cu (higher for Cu because
 *    of better grain boundary diffusion resistance).
 *
 * Black's equation is used to set J_max design rules:
 *   J_max such that MTTF(J_max, T_junction) > 10 years
 *
 * Reference: Black, J.R. (1969), "Electromigration — A brief survey
 *            and some recent results." IEEE Trans. ED, 16(4), pp. 338-347.
 */
double black_electromigration_mttf(double A, double J, double n,
                                    double Ea, double T)
{
    if (A <= 0.0 || J <= 0.0 || n <= 0.0 || Ea <= 0.0 || T <= 0.0)
        return NAN;

    return A * pow(J, -n) * exp(Ea / (K_BOLTZMANN_EV * T));
}

/* ─── L5: ALT Test Planning ──────────────────────────────────────────── */

/*
 * Sample size for reliability demonstration (binomial success testing):
 *
 *   n = ln(1 - C) / ln(R_target)
 *
 * This is the "zero-failure" test plan: n units are tested for the
 * equivalent mission duration. If zero failures occur, we demonstrate
 * with confidence C that reliability is at least R_target.
 *
 * Derivation: If reliability is exactly R_target, the probability of
 * zero failures in n independent tests is (R_target)^n. For this to
 * be ≤ (1-C) under the null hypothesis:
 *   (R_target)^n ≤ 1-C
 *   n·ln(R_target) ≤ ln(1-C)
 *   n ≥ ln(1-C)/ln(R_target)
 *
 * Example: C = 0.90, R_target = 0.99
 *   n = ln(0.10)/ln(0.99) = -2.303/(-0.01005) = 229 units
 *
 * Reference: Lipson & Sheth (1973).
 */
size_t alt_sample_size_success_testing(double target_reliability,
                                         double confidence)
{
    if (target_reliability <= 0.0 || target_reliability >= 1.0)
        return 0;
    if (confidence <= 0.0 || confidence >= 1.0) return 0;

    double n_float = log(1.0 - confidence) / log(target_reliability);
    size_t n = (size_t)ceil(n_float);
    return (n < 1) ? 1 : n;
}

/*
 * Required ALT test duration (χ² method):
 *
 *   T_test = (MTTF_target / 2) · χ²(C, 2r+2) / AF
 *
 * This ensures that if the true MTTF equals MTTF_target, the probability
 * of seeing r or fewer failures is ≤ 1-C (i.e., we demonstrate with
 * confidence C that MTTF ≥ MTTF_target).
 *
 * For zero-failure testing (r=0): T_test = MTTF_target · ln(1/(1-C)) / AF
 * which matches the binomial result.
 *
 * The χ² approach generalizes the binomial to allow r > 0,
 * reducing required test time at the cost of accepting some failures.
 */
double alt_test_duration(double target_mttf, double af,
                          size_t allowed_failures, double confidence)
{
    if (target_mttf <= 0.0 || af <= 1.0 || confidence <= 0.0 ||
        confidence >= 1.0)
        return NAN;

    /* χ² quantile approximation (Wilson-Hilferty) */
    double df = 2.0 * (double)(allowed_failures + 1);

    /* Normal quantile corresponding to confidence C */
    double p = confidence;
    if (p > 0.9999) p = 0.9999;
    if (p < 0.0001) p = 0.0001;
    double t_val = sqrt(log(1.0 / ((1.0 - p) * (1.0 - p))));
    double c0 = 2.515517, c1 = 0.802853, c2 = 0.010328;
    double d1 = 1.432788, d2 = 0.189269, d3 = 0.001308;
    double num = c0 + c1 * t_val + c2 * t_val * t_val;
    double den = 1.0 + d1 * t_val + d2 * t_val * t_val + d3 * t_val * t_val * t_val;
    double z = t_val - num / den;

    /* χ² quantile via Wilson-Hilferty */
    double term = 2.0 / (9.0 * df);
    double chi_sq = df * pow(1.0 - term + z * sqrt(term), 3.0);

    return target_mttf * chi_sq / (2.0 * af);
}

/*
 * Combined acceleration factor for multi-stress ALT profile.
 *
 * Multiplicative model:
 *   AF_total = AF_temperature · AF_cycle · AF_humidity
 *
 * This assumes the failure mechanisms are independent and
 * acceleration factors multiply. While physically approximate
 * (mechanisms may interact), it is the standard industry approach
 * per JEDEC JESD91A.
 */
double alt_profile_combined_af(const alt_profile_t *profile)
{
    if (profile == NULL) return NAN;

    double af_total = 1.0;
    double af_component;

    /* Temperature (Arrhenius) */
    if (profile->stress_type == ALT_STRESS_TEMPERATURE ||
        profile->stress_type == ALT_STRESS_TEMPERATURE_HUMIDITY ||
        profile->stress_type == ALT_STRESS_VOLTAGE) {
        if (profile->T_stress > 0.0 && profile->T_use > 0.0 &&
            profile->Ea > 0.0) {
            af_component = arrhenius_af(profile->Ea, profile->T_use,
                                        profile->T_stress);
            if (!isnan(af_component)) af_total *= af_component;
        }
    }

    /* Thermal cycling (Coffin-Manson) */
    if (profile->stress_type == ALT_STRESS_TEMPERATURE_CYCLE) {
        if (profile->delta_T > 0.0) {
            double delta_T_use = 30.0;  /* Assume 30K use swing if not specified */
            /* Industrial default: m=2.4 for SAC305 solder */
            af_component = coffin_manson_af(profile->delta_T, delta_T_use, 2.4);
            if (!isnan(af_component)) af_total *= af_component;
        }
    }

    /* Humidity (Peck) */
    if (profile->stress_type == ALT_STRESS_HUMIDITY ||
        profile->stress_type == ALT_STRESS_TEMPERATURE_HUMIDITY) {
        if (profile->RH_stress > 0.0 && profile->RH_use > 0.0 &&
            profile->T_stress > 0.0 && profile->T_use > 0.0 &&
            profile->Ea > 0.0) {
            af_component = peck_af(profile->Ea, profile->T_use,
                                   profile->T_stress,
                                   profile->RH_use, profile->RH_stress, 2.7);
            if (!isnan(af_component)) af_total *= af_component;
        }
    }

    return af_total;
}

/*
 * Evaluate ALT profile against target lifetime requirement.
 *
 * Checks: is AF · T_test ≥ T_target?
 *
 * Returns 1 if the profile can demonstrate the required lifetime,
 * 0 otherwise.
 */
int alt_profile_evaluate(const alt_profile_t *profile,
                          double target_lifetime, alt_result_t *result)
{
    if (profile == NULL || target_lifetime <= 0.0 || result == NULL)
        return 0;

    memset(result, 0, sizeof(*result));
    result->stress_type = profile->stress_type;
    result->stress_lifetime = profile->duration;

    double af = alt_profile_combined_af(profile);
    result->acceleration_factor = af;

    if (isnan(af) || af <= 1.0) {
        result->use_lifetime = profile->duration;  /* No acceleration */
        return 0;
    }

    result->use_lifetime = af * profile->duration;
    return (result->use_lifetime >= target_lifetime) ? 1 : 0;
}
