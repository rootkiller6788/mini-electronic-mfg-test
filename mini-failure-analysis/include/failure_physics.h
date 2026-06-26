#ifndef FAILURE_PHYSICS_H
#define FAILURE_PHYSICS_H
#include <stddef.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * L2-L4: Physics of Failure (PoF) Models
 * Reference: JEDEC JEP122, JESD74, JESD91; MIL-HDBK-217
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * L4: Electromigration ? Black's Equation
 *
 * MTTF = (A / (J^n)) * exp(Ea / (k * T))
 *   where J = current density (A/cm^2)
 *         n = current density exponent (typically 2 for Al, 1 for Cu at low J)
 *         Ea = activation energy (eV)
 *         k  = Boltzmann constant (8.6173e-5 eV/K)
 *         T  = absolute temperature (K)
 *         A  = material/geometry constant
 *
 * Modern Cu damascene: n ? 1-1.2 under typical conditions
 * Al interconnects:    n ? 2
 * ------------------------------------------------------------------------- */
typedef struct {
    double   current_density;       /* J (A/cm^2) */
    double   temperature;           /* T (K) */
    double   activation_energy;     /* Ea (eV) */
    double   current_exponent;      /* n */
    double   material_constant;     /* A */
    double   mttf_estimated;        /* hours */
    double   acceleration_factor;   /* wrt reference conditions */
    int      is_copper_damascene;   /* 1=Cu, 0=Al */
} fa_electromigration_t;

/* -------------------------------------------------------------------------
 * L4: Time-Dependent Dielectric Breakdown (TDDB)
 *
 * For SiO2 gate oxides (E-model):
 *   ln(MTTF) = ln(A) - gamma * E_ox + Ea/(k*T)
 *
 * For high-K dielectrics (sqrt-E model or power-law):
 *   ln(MTTF) = ln(A) - gamma * sqrt(E_ox) + Ea/(k*T)
 *
 *   where E_ox = V_g / t_ox (oxide electric field)
 *         gamma = field acceleration factor
 * ------------------------------------------------------------------------- */
typedef enum {
    FA_TDDB_MODEL_E       = 0,    /* E-model (thermochemical) */
    FA_TDDB_MODEL_1_E     = 1,    /* 1/E model */
    FA_TDDB_MODEL_SQRT_E  = 2,    /* sqrt(E) model */
    FA_TDDB_MODEL_POWER   = 3     /* Power-law model */
} fa_tddb_model_t;

typedef struct {
    double          oxide_thickness;    /* t_ox (nm) */
    double          gate_voltage;        /* V_g (V) */
    double          temperature;         /* T (K) */
    double          activation_energy;   /* Ea (eV) */
    double          field_accel_factor;  /* gamma (cm/MV) */
    double          material_constant;   /* A */
    fa_tddb_model_t model_type;
    double          electric_field;      /* E_ox = V_g / t_ox (MV/cm) */
    double          mttf_estimated;      /* hours */
    double          breakdown_charge;    /* Q_BD (C/cm^2) */
} fa_tddb_t;

/* -------------------------------------------------------------------------
 * L4: Hot Carrier Injection (HCI)
 *
 * Hu model (IEEE TED, 1985):
 *   MTTF = C * (I_sub / W)^(-m) * exp(Ea/(k*T))
 *
 *   where I_sub = substrate/bulk current
 *         W     = channel width
 *         m     ? 2.9-3.5 for nMOS
 *         C     = technology-dependent constant
 * ------------------------------------------------------------------------- */
typedef struct {
    double   substrate_current;    /* I_sub (A) */
    double   channel_width;        /* W (um) */
    double   temperature;          /* T (K) */
    double   activation_energy;    /* Ea (eV) */
    double   current_exponent;     /* m */
    double   technology_constant;  /* C */
    double   normalized_current;   /* I_sub / W (A/um) */
    double   mttf_estimated;       /* hours */
    int      is_nmos;              /* 1=nMOS, 0=pMOS */
} fa_hci_t;

/* -------------------------------------------------------------------------
 * L4: Negative Bias Temperature Instability (NBTI)
 *
 * Power-law model:
 *   ?V_th = A * exp(-Ea/(k*T)) * t^n * V_g^m
 *
 *   where t    = stress time
 *         V_g  = gate voltage (negative for pMOS)
 *         n    ? 0.16-0.25
 *         m    ? 4-6
 *         ?V_th = threshold voltage shift
 * ------------------------------------------------------------------------- */
typedef struct {
    double   stress_time;          /* t (seconds) */
    double   temperature;          /* T (K) */
    double   gate_voltage;         /* |V_g| magnitude (V) */
    double   activation_energy;    /* Ea (eV) */
    double   time_exponent;        /* n */
    double   voltage_exponent;     /* m */
    double   pre_factor;           /* A */
    double   delta_vth;            /* ?V_th (V) */
    double   lifetime_to_failure;  /* Time to reach ?V_th_crit (s) */
    double   critical_delta_vth;   /* Failure criterion (V) */
} fa_nbti_t;

/* -------------------------------------------------------------------------
 * L4: Stress Migration / Stress-Induced Voiding
 *
 * Korhonen model:
 *   MTTF = C * exp(Ea/(k*T)) * exp(-sigma * Omega / (k*T))
 *   where sigma = hydrostatic stress
 *         Omega = atomic volume
 * ------------------------------------------------------------------------- */
typedef struct {
    double   temperature;
    double   hydrostatic_stress;   /* sigma (MPa) */
    double   activation_energy;    /* Ea (eV) */
    double   atomic_volume;        /* Omega (m^3) */
    double   material_constant;
    double   mttf_estimated;
} fa_stress_migration_t;

/* -------------------------------------------------------------------------
 * L2: Solder Joint Fatigue (Engelmaier or Darveaux model)
 *
 * Engelmaier model:
 *   N_f(50%) = 0.5 * [??/(2*?_f)]^(1/c)
 *   where ?? = total shear strain range
 *         ?_f = fatigue ductility coefficient
 *         c   = fatigue ductility exponent
 *
 * Darveaux model (energy-based):
 *   N_f = K1 * ?W_avg^(K2) + a/damage_rate
 *   where ?W_avg = average viscoplastic strain energy density
 * ------------------------------------------------------------------------- */
typedef struct {
    double   delta_temperature;       /* ?T (K) */
    double   delta_shear_strain;      /* ?? */
    double   fatigue_ductility_coef;  /* ?_f */
    double   fatigue_ductility_exp;   /* c */
    double   cycle_time;             /* minutes */
    double   max_temperature;         /* T_max (?C) */
    double   min_temperature;         /* T_min (?C) */
    double   cycles_to_failure_50;    /* N_f(50%) */
    double   damage_per_cycle;        /* 1/N_f */
} fa_solder_fatigue_t;

/* -------------------------------------------------------------------------
 * L4: Generalized Miner's Rule ? Cumulative Damage
 *
 * D = ? (n_i / N_fi)
 *   where n_i     = cycles experienced at stress level i
 *         N_fi    = cycles to failure at stress level i
 *         failure occurs when D >= D_crit (typically 1.0)
 * ------------------------------------------------------------------------- */
typedef struct {
    size_t   n_stress_levels;
    double  *cycles_applied;     /* n_i at each level */
    double  *cycles_to_failure;  /* N_fi at each level */
    double   total_damage;       /* D = ?(n_i/N_fi) */
    double   damage_critical;    /* typically 1.0 */
    double   remaining_life_fraction;
    int      would_fail;          /* 1 if D >= D_crit */
} fa_miner_damage_t;

/* -------------------------------------------------------------------------
 * L4: Corrosion Models
 *
 * Arrhenius-based corrosion rate:
 *   Rate = A * exp(-Ea/(k*T)) * RH^n
 *
 * Peck's model for temperature-humidity:
 *   MTTF = A * exp(Ea/(k*T)) * RH^(-n)
 * ------------------------------------------------------------------------- */
typedef struct {
    double   temperature;        /* K */
    double   relative_humidity;  /* 0-100% */
    double   activation_energy;  /* Ea (eV) */
    double   humidity_exponent;  /* n (typically 2-4) */
    double   material_constant;  /* A */
    double   corrosion_rate;     /* arbitrary units */
    double   mttf_estimated;     /* hours */
} fa_corrosion_t;

/* =========================================================================
 * L3: Degradation path model structure
 * ========================================================================= */

/**
 * @brief Degradation path (stochastic process)
 *
 * Wiener process:      Y(t) = mu*t + sigma*W(t)
 * Gamma process:       increments ~ Gamma(shape, scale)
 * Threshold crossing:  T_f = inf{t: Y(t) >= D_f}
 */
typedef struct {
    size_t   n_measurements;
    double  *times;
    double  *degradation_values;
    double   failure_threshold;    /* D_f */
    double   drift_mu;            /* Mean degradation rate */
    double   diffusion_sigma;     /* Stochastic variance */
    double   mttf_estimated;      /* E[T_f] = D_f / mu */
    double   first_passage_var;   /* Var[T_f] */
    int      model_type;          /* 0=Wiener, 1=Gamma */
} fa_degradation_path_t;

/* =========================================================================
 * API: Physics of Failure Models
 * ========================================================================= */

/* Electromigration (Black's equation) */
int  fa_electromigration_mttf(fa_electromigration_t *model);
double fa_electromigration_acceleration(const fa_electromigration_t *model,
                                          double ref_temperature, double ref_current_density);

/* TDDB */
int  fa_tddb_mttf(fa_tddb_t *model);
int  fa_tddb_weibull_slope(double oxide_thickness, double *beta_estimated);

/* HCI */
int  fa_hci_mttf(fa_hci_t *model);
int  fa_hci_hot_electron_damage(double injected_charge, double *drain_current_degradation);

/* NBTI */
int  fa_nbti_threshold_shift(fa_nbti_t *model);
int  fa_nbti_lifetime(fa_nbti_t *model);

/* Stress migration */
int  fa_stress_migration_mttf(fa_stress_migration_t *model);

/* Solder fatigue */
int  fa_solder_fatigue_cycles(fa_solder_fatigue_t *model);
int  fa_solder_fatigue_engelmaier(fa_solder_fatigue_t *model);
int  fa_solder_fatigue_darveaux(double avg_energy_density,
                                 double *cycles_to_failure);

/* Cumulative damage (Miner's rule) */
int  fa_miner_damage_accumulate(fa_miner_damage_t *damage);
int  fa_miner_damage_from_spectrum(const double *stress_amplitudes,
                                     const double *cycles_at_level,
                                     const double *n_f_at_level,
                                     size_t n_levels,
                                     double *total_damage);

/* Corrosion modeling */
int  fa_corrosion_mttf(fa_corrosion_t *model);
int  fa_corrosion_pecks_model(double temperature, double relative_humidity,
                                double ea, double n, double A,
                                double *mttf);

/* Multiple mechanism interaction */
int  fa_competing_risk_mttf(const double *mttf_individual,
                              size_t n_mechanisms,
                              double *combined_mttf);

/* Degradation path analysis */
int  fa_degradation_path_analyze(fa_degradation_path_t *path);
int  fa_degradation_path_simulate(const fa_degradation_path_t *path,
                                    size_t n_paths, size_t n_steps,
                                    double dt, double **simulated_paths);

/* PoF-based reliability prediction */
int  fa_pof_reliability_prediction(const void **mechanism_models,
                                     size_t n_mechanisms,
                                     double time, double *reliability);

/* Environmental profile analysis */
int  fa_environmental_profile_analyze(const double *temperatures,
                                        const double *humidities,
                                        const double *durations,
                                        size_t n_conditions,
                                        double *effective_temp,
                                        double *effective_humidity);

#ifdef __cplusplus
}
#endif

#endif /* FAILURE_PHYSICS_H */
