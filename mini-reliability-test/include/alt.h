/**
 * alt.h — Accelerated Life Testing (ALT) Models
 *
 * Covers L2 (Core Concepts), L4 (Fundamental Laws: Arrhenius, Eyring,
 * Coffin-Manson), L7 (Applications: AEC-Q100, JEDEC stress tests)
 *
 * ALT accelerates failure mechanisms by applying elevated stress levels,
 * then extrapolates to use conditions via physics-of-failure models.
 *
 * References:
 *   - Nelson, W. (1990). "Accelerated Testing: Statistical Models,
 *     Test Plans, and Data Analyses"
 *   - JEDEC JESD91A, "Method for Developing Acceleration Models"
 *   - AEC-Q100 Rev-H, "Failure Mechanism Based Stress Test Qualification
 *     for Integrated Circuits"
 *   - JEP122H, "Failure Mechanisms and Models for Semiconductor Devices"
 */

#ifndef ALT_H
#define ALT_H

#include <stddef.h>
#include "reliability.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L2: Stress Types ───────────────────────────────────────────────── */

/** Common accelerated stress types in electronics reliability testing */
typedef enum {
    ALT_STRESS_TEMPERATURE = 0,     /* High-temperature operating life (HTOL) */
    ALT_STRESS_VOLTAGE,             /* Voltage/temperature stress */
    ALT_STRESS_HUMIDITY,            /* Temp-humidity-bias (THB/HAST) */
    ALT_STRESS_TEMPERATURE_CYCLE,   /* Thermal cycling (TMCL) */
    ALT_STRESS_VIBRATION,           /* Random/sine vibration */
    ALT_STRESS_CURRENT_DENSITY,     /* Electromigration (EM) */
    ALT_STRESS_TEMPERATURE_HUMIDITY,/* Combined temp + humidity */
    ALT_STRESS_COUNT
} alt_stress_type_t;

/**
 * Acceleration Factor (AF): ratio of life at use to life at stress.
 *
 * AF = L_use / L_stress
 *
 * AF > 1 means the stress condition accelerates failure.
 */
typedef struct {
    alt_stress_type_t stress_type;
    double acceleration_factor;  /* AF value */
    double use_lifetime;         /* Projected lifetime at use [hours] */
    double stress_lifetime;      /* Observed lifetime at stress [hours] */
} alt_result_t;

/* ─── L4: Acceleration Models ────────────────────────────────────────── */

/**
 * Arrhenius model for temperature acceleration.
 *
 * AF = exp[(Ea/k)·(1/T_use - 1/T_stress)]
 *
 * where:
 *   Ea     = activation energy [eV]
 *   k      = Boltzmann constant = 8.617333262145×10⁻⁵ eV/K
 *   T_use  = use temperature [K]
 *   T_stress = stress temperature [K]
 *
 * This is the most widely used model in semiconductor reliability.
 * Typical Ea values:
 *   0.3-0.5 eV : oxide defects, contamination
 *   0.6-0.8 eV : TDDB (time-dependent dielectric breakdown)
 *   0.8-1.0 eV : NBTI (negative bias temperature instability)
 *   1.0-1.4 eV : electromigration
 *
 * @param Ea          Activation energy [eV]
 * @param T_use       Use temperature [K] (must be > 0)
 * @param T_stress    Stress temperature [K] (must be > T_use)
 * @return            Acceleration factor AF (≥ 1)
 *
 * Theorem: Arrhenius (1889), extended by Eyring, applied to
 *          semiconductor reliability by Peck (1986).
 * Complexity: O(1)
 */
double arrhenius_af(double Ea, double T_use, double T_stress);

/**
 * Arrhenius model: project lifetime from accelerated test.
 *
 * L_use = AF · L_stress
 *
 * @param Ea             Activation energy [eV]
 * @param T_use          Use temperature [K]
 * @param T_stress       Stress temperature [K]
 * @param stress_lifetime Time to failure at stress [hours]
 * @return               Projected lifetime at use [hours]
 *
 * Complexity: O(1)
 */
double arrhenius_lifetime(double Ea, double T_use, double T_stress,
                           double stress_lifetime);

/**
 * Arrhenius model: required stress temperature for desired AF.
 *
 * T_stress = [1/T_use - (k/Ea)·ln(AF)]⁻¹
 *
 * @param Ea       Activation energy [eV]
 * @param T_use    Use temperature [K]
 * @param target_af Desired acceleration factor
 * @return         Required stress temperature [K]
 *
 * Complexity: O(1)
 */
double arrhenius_stress_temp(double Ea, double T_use, double target_af);

/**
 * Eyring model for combined temperature and another stress.
 *
 * AF = (T_stress/T_use)^n · exp[(Ea/k)·(1/T_use - 1/T_stress)] · exp[B·(S_stress - S_use)]
 *
 * where S is the non-thermal stress (e.g., voltage, humidity).
 *
 * @param Ea          Activation energy [eV]
 * @param T_use       Use temperature [K]
 * @param T_stress    Stress temperature [K]
 * @param S_use       Use stress level (e.g., voltage)
 * @param S_stress    Stress level
 * @param n           Temperature exponent (often -1 to 2)
 * @param B           Stress coefficient
 * @return            Acceleration factor AF
 *
 * Reference: Eyring (1935), generalized by McPherson (2010).
 * Complexity: O(1)
 */
double eyring_af(double Ea, double T_use, double T_stress,
                  double S_use, double S_stress, double n, double B);

/**
 * Coffin-Manson model for thermal cycling fatigue.
 *
 * AF = (ΔT_stress / ΔT_use)^m
 *
 * where:
 *   ΔT = temperature swing
 *   m  = Coffin-Manson exponent (typically 2-4 for solder, 4-6 for wire bonds)
 *
 * @param delta_T_stress  Temperature swing under stress [K]
 * @param delta_T_use     Temperature swing under use [K]
 * @param m               Coffin-Manson exponent
 * @return                Acceleration factor AF
 *
 * Reference: Coffin (1954), Manson (1954).
 * Complexity: O(1)
 */
double coffin_manson_af(double delta_T_stress, double delta_T_use, double m);

/**
 * Enhanced Coffin-Manson with frequency correction:
 *
 * AF = (ΔT_stress/ΔT_use)^m · (f_use/f_stress)^n
 *
 * where f is the cycling frequency.
 *
 * @param delta_T_stress  Stress temperature swing [K]
 * @param delta_T_use     Use temperature swing [K]
 * @param m               Coffin-Manson exponent
 * @param f_stress        Stress cycling frequency [cycles/hour]
 * @param f_use           Use cycling frequency [cycles/hour]
 * @param n               Frequency exponent (typically 0.1-0.3)
 * @return                Acceleration factor AF
 */
double coffin_manson_freq_af(double delta_T_stress, double delta_T_use, double m,
                              double f_stress, double f_use, double n);

/**
 * Peck model for temperature-humidity acceleration.
 *
 * AF = (RH_stress / RH_use)^n · exp[(Ea/k)·(1/T_use - 1/T_stress)]
 *
 * where RH is relative humidity and n is typically 2.5-3.0.
 *
 * Used for HAST/THB qualification (JEDEC JESD22-A110).
 *
 * @param Ea          Activation energy [eV]
 * @param T_use       Use temperature [K]
 * @param T_stress    Stress temperature [K]
 * @param RH_use      Use relative humidity [%] (0-100)
 * @param RH_stress   Stress relative humidity [%] (0-100)
 * @param n           Humidity exponent (typically 2.5-3.0)
 * @return            Acceleration factor AF
 *
 * Reference: Peck, D.S. (1986), "Comprehensive model for humidity
 *            testing correlation." IEEE IRPS.
 * Complexity: O(1)
 */
double peck_af(double Ea, double T_use, double T_stress,
                double RH_use, double RH_stress, double n);

/**
 * Black's equation for electromigration MTTF.
 *
 * MTTF = A·J⁻ⁿ·exp(Ea/(k·T))
 *
 * where:
 *   A = process-dependent constant
 *   J = current density [A/cm²]
 *   n = current density exponent (typically 1-2)
 *
 * @param A            Process constant
 * @param J            Current density [A/cm²]
 * @param n            Current density exponent
 * @param Ea           Activation energy [eV]
 * @param T            Temperature [K]
 * @return             MTTF [hours]
 *
 * Reference: Black, J.R. (1969), "Electromigration — A brief survey
 *            and some recent results." IEEE Trans. ED.
 * Complexity: O(1)
 */
double black_electromigration_mttf(double A, double J, double n,
                                    double Ea, double T);

/* ─── L5: ALT Test Planning ─────────────────────────────────────────── */

/**
 * ALT test plan: determine required sample size for given confidence.
 *
 * Using binomial success-testing theorem:
 *   n = ln(1 - C) / ln(R_target)
 *
 * where C = confidence and R_target = target reliability.
 *
 * @param target_reliability  R_target in [0,1]
 * @param confidence          Confidence level in [0,1] (e.g., 0.90)
 * @return                    Required sample size (≥ 1)
 *
 * Reference: Lipson & Sheth (1973), "Statistical Design and Analysis
 *            of Engineering Experiments."
 * Complexity: O(1)
 */
size_t alt_sample_size_success_testing(double target_reliability,
                                         double confidence);

/**
 * Determine ALT test duration to demonstrate a target MTTF.
 *
 * Uses the χ² approach:
 *   T_test = (MTTF_target / 2) · χ²(confidence, 2r+2) / AF
 *
 * where r is the allowed number of failures.
 *
 * @param target_mttf      Target MTTF to demonstrate [hours]
 * @param af               Acceleration factor
 * @param allowed_failures Allowed number of failures
 * @param confidence       Confidence level
 * @return                 Required test duration [hours]
 *
 * Complexity: O(1) using χ² approximation
 */
double alt_test_duration(double target_mttf, double af,
                          size_t allowed_failures, double confidence);

/**
 * ALT profile: multi-stress test definition.
 */
typedef struct {
    alt_stress_type_t stress_type;
    double T_stress;       /* Stress temperature [K] */
    double T_use;          /* Use temperature [K] */
    double delta_T;        /* Temperature swing [K] (for cycling) */
    double frequency;      /* Cycling frequency [cycles/hour] */
    double RH_stress;      /* Relative humidity [%] */
    double RH_use;         /* Use RH [%] */
    double V_stress;       /* Stress voltage [V] */
    double V_use;          /* Use voltage [V] */
    double Ea;             /* Activation energy [eV] */
    double duration;       /* Test duration [hours] */
    size_t sample_size;    /* Number of samples */
} alt_profile_t;

/**
 * Compute overall acceleration factor for a multi-stress profile.
 *
 * Computes the combined AF from temperature (Arrhenius), temperature
 * cycling (Coffin-Manson), and humidity (Peck) components.
 *
 * AF_total = AF_temp · AF_cycle · AF_humidity
 *
 * @param profile  ALT test profile
 * @return         Combined acceleration factor
 *
 * Complexity: O(1)
 */
double alt_profile_combined_af(const alt_profile_t *profile);

/**
 * Evaluate ALT test profile against target requirements.
 *
 * Checks whether the planned ALT can demonstrate the required
 * lifetime within the test duration.
 *
 * @param profile          Planned ALT profile
 * @param target_lifetime  Required lifetime at use [hours]
 * @param result           [out] ALT result with projected lifetime
 * @return                 1 if profile meets requirements, 0 otherwise
 */
int alt_profile_evaluate(const alt_profile_t *profile,
                          double target_lifetime, alt_result_t *result);

#ifdef __cplusplus
}
#endif

#endif /* ALT_H */
