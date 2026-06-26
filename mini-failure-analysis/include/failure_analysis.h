#ifndef FAILURE_ANALYSIS_H
#define FAILURE_ANALYSIS_H
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include "failure_statistics.h"
#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * L1: Core Definitions ? Failure Modes, Mechanisms, and Classifications
 * References: IEEE 1413, JEDEC JEP122, MIL-STD-883, IPC-SM-785
 * ========================================================================= */

/** Failure mode classification ? how the component/system fails */
typedef enum {
    FA_MODE_OPEN               = 0,
    FA_MODE_SHORT              = 1,
    FA_MODE_PARAMETER_DRIFT    = 2,
    FA_MODE_INTERMITTENT       = 3,
    FA_MODE_FUNCTIONAL_LOSS    = 4,
    FA_MODE_LEAKAGE_EXCESSIVE  = 5,
    FA_MODE_NOISE_EXCESSIVE    = 6,
    FA_MODE_TIMING_VIOLATION   = 7,
    FA_MODE_ESD_DAMAGE         = 8,
    FA_MODE_LATCHUP            = 9,
    FA_MODE_THERMAL_RUNAWAY    = 10,
    FA_MODE_CORROSION_OPEN     = 11,
    FA_MODE_MIGRATION_SHORT    = 12,
    FA_MODE_MECHANICAL_CRACK   = 13,
    FA_MODE_DELAMINATION       = 14,
    FA_MODE_WHISKER_SHORT      = 15,
    FA_MODE_COUNT              = 16
} fa_failure_mode_t;

/** Failure mechanism ? physical/chemical process causing the failure */
typedef enum {
    FA_MECH_ELECTROMIGRATION     = 0,
    FA_MECH_TDDB                 = 1,
    FA_MECH_HCI                  = 2,
    FA_MECH_NBTI                 = 3,
    FA_MECH_STRESS_MIGRATION     = 4,
    FA_MECH_CORROSION            = 5,
    FA_MECH_FATIGUE              = 6,
    FA_MECH_CREEP                = 7,
    FA_MECH_BOND_WIRE_LIFTOFF    = 8,
    FA_MECH_SOLDER_JOINT_FATIGUE = 9,
    FA_MECH_DIELECTRIC_WEAROUT   = 10,
    FA_MECH_RADIATION_DAMAGE     = 11,
    FA_MECH_SEU                  = 12,
    FA_MECH_CONDUCTIVE_FILAMENT  = 13,
    FA_MECH_WHISKER_GROWTH       = 14,
    FA_MECH_FRETTING             = 15,
    FA_MECH_COUNT                = 16
} fa_failure_mechanism_t;

/** Failure severity classification per MIL-STD-882 and ISO 26262 */
typedef enum {
    FA_SEVERITY_CATASTROPHIC = 0,
    FA_SEVERITY_CRITICAL     = 1,
    FA_SEVERITY_MARGINAL     = 2,
    FA_SEVERITY_NEGLIGIBLE   = 3,
    FA_SEVERITY_COUNT        = 4
} fa_severity_t;

/** Detection method classification */
typedef enum {
    FA_DETECT_ALWAYS     = 0,
    FA_DETECT_LIKELY     = 1,
    FA_DETECT_MODERATE   = 2,
    FA_DETECT_UNLIKELY   = 3,
    FA_DETECT_IMPOSSIBLE = 4,
    FA_DETECT_COUNT      = 5
} fa_detection_t;

/** Occurrence probability rating */
typedef enum {
    FA_OCCUR_REMOTE     = 0,
    FA_OCCUR_LOW        = 1,
    FA_OCCUR_MODERATE   = 2,
    FA_OCCUR_HIGH       = 3,
    FA_OCCUR_VERY_HIGH  = 4,
    FA_OCCUR_COUNT      = 5
} fa_occurrence_t;

/** Failure analysis technique taxonomy */
typedef enum {
    FA_TECHNIQUE_VISUAL            = 0,
    FA_TECHNIQUE_XRAY              = 1,
    FA_TECHNIQUE_SEM               = 2,
    FA_TECHNIQUE_EDX               = 3,
    FA_TECHNIQUE_FIB               = 4,
    FA_TECHNIQUE_TEM               = 5,
    FA_TECHNIQUE_SAM               = 6,
    FA_TECHNIQUE_XPS               = 7,
    FA_TECHNIQUE_AES               = 8,
    FA_TECHNIQUE_CURVE_TRACE       = 9,
    FA_TECHNIQUE_OBIRCH            = 10,
    FA_TECHNIQUE_LIQUID_CRYSTAL    = 11,
    FA_TECHNIQUE_EMISSION_MICRO    = 12,
    FA_TECHNIQUE_LOCK_IN_THERMO    = 13,
    FA_TECHNIQUE_CROSS_SECTION     = 14,
    FA_TECHNIQUE_DECAPSULATION     = 15,
    FA_TECHNIQUE_PIND_TEST         = 16,
    FA_TECHNIQUE_LEAK_TEST         = 17,
    FA_TECHNIQUE_COUNT             = 18
} fa_technique_t;

/** Life cycle phase when failure is most relevant */
typedef enum {
    FA_PHASE_INFANT_MORTALITY = 0,
    FA_PHASE_USEFUL_LIFE      = 1,
    FA_PHASE_WEAROUT          = 2
} fa_life_phase_t;

/* =========================================================================
 * L1: Failure Record ? the fundamental data type for a single failure event
 * ========================================================================= */

typedef struct {
    uint64_t               failure_id;
    fa_failure_mode_t      mode;
    fa_failure_mechanism_t mechanism;
    fa_severity_t          severity;
    fa_detection_t         detection;
    fa_occurrence_t        occurrence;
    double                 time_to_failure;
    double                 stress_temp;
    double                 stress_voltage;
    double                 stress_current;
    double                 stress_humidity;
    int                    censored;
    char                   component_id[64];
    char                   lot_code[32];
    char                   description[256];
} fa_failure_record_t;

/* =========================================================================
 * L1: Bathtub Curve and Reliability Metrics Structures
 * ========================================================================= */

typedef struct {
    double   infant_mortality_beta;
    double   infant_mortality_eta;
    double   useful_life_lambda;
    double   wearout_beta;
    double   wearout_eta;
    double   transition_1_2;
    double   transition_2_3;
    double   mttf_overall;
} fa_bathtub_t;

typedef struct {
    double   mttf;
    double   mtbf;
    double   mttr;
    double   fit_rate;
    double   reliability;
    double   hazard_rate;
    double   availability;
    double   evaluate_at;
} fa_reliability_metrics_t;

typedef struct {
    size_t                 n_records;
    fa_failure_record_t   *records;
    double                 confidence_level;
    int                    use_median_ranks;
    int                    bias_correction;
    size_t                 max_iterations;
    double                 convergence_tol;
    char                   study_name[128];
} fa_analysis_config_t;

typedef struct {
    fa_failure_mode_t      dominant_mode;
    fa_failure_mechanism_t dominant_mechanism;
    double                 dominant_fraction;
    size_t                 total_failures;
    size_t                 censored_count;
    double                 mttf_estimated;
    double                 mttf_lower_ci;
    double                 mttf_upper_ci;
    double                 b10_life;
    double                 b1_life;
    int                    infant_mortality_detected;
    int                    wearout_detected;
    char                   report_summary[512];
} fa_analysis_result_t;

/* =========================================================================
 * L2: Acceleration Factor Structures
 * ========================================================================= */

typedef struct {
    double   activation_energy;
    double   use_temperature;
    double   stress_temperature;
    double   acceleration_factor;
} fa_arrhenius_t;

typedef struct {
    double   activation_energy;
    double   use_temperature;
    double   stress_temperature;
    double   use_voltage;
    double   stress_voltage;
    double   gamma;
    double   exponent_m;
    double   acceleration_factor;
} fa_eyring_t;

typedef struct {
    double   delta_temperature;
    double   delta_epsilon;
    double   coffin_manson_c;
    double   coffin_manson_m;
    double   frequency;
    double   dwell_time;
    double   cycles_to_failure;
} fa_coffin_manson_t;

/* =========================================================================
 * Core API Declarations ? Lifecycle and Basic Operations
 * ========================================================================= */

int  fa_init(const fa_analysis_config_t *config);
void fa_free(void);
int  fa_append_record(const fa_failure_record_t *record);
int  fa_load_csv_records(const char *filename);

const char* fa_mode_name(fa_failure_mode_t mode);
const char* fa_mechanism_name(fa_failure_mechanism_t mechanism);
const char* fa_severity_name(fa_severity_t severity);
double      fa_mode_fraction(const fa_failure_record_t *records, size_t n,
                              fa_failure_mode_t mode);
void        fa_mode_histogram(const fa_failure_record_t *records, size_t n,
                              size_t *histogram, size_t n_bins);
fa_failure_mechanism_t fa_most_likely_mechanism(
                              const fa_failure_record_t *records, size_t n,
                              fa_failure_mode_t mode);

int  fa_estimate_bathtub(const fa_failure_record_t *records, size_t n,
                          fa_bathtub_t *bathtub);
void fa_bathtub_hazard_rate(const fa_bathtub_t *bathtub, double t,
                             double *hazard);
void fa_bathtub_print(const fa_bathtub_t *bathtub);

int  fa_compute_reliability(const fa_failure_record_t *records, size_t n,
                             double evaluate_at, fa_reliability_metrics_t *metrics);
int  fa_compute_mttf_bounds(const fa_failure_record_t *records, size_t n,
                             double confidence_level,
                             double *mttf, double *lower_ci, double *upper_ci);
int  fa_compute_b_life(const fa_failure_record_t *records, size_t n,
                        double fraction, double *b_life);

void fa_arrhenius_factor(fa_arrhenius_t *model);
void fa_eyring_factor(fa_eyring_t *model);
void fa_coffin_manson_cycles(fa_coffin_manson_t *model);
int  fa_accelerated_mttf(const fa_failure_record_t *records, size_t n,
                          const fa_arrhenius_t *accel,
                          double *mttf_use_condition);
double fa_activation_energy_estimate(const double *ttf_stress,
                                      const double *temp_stress, size_t n,
                                      double use_temp,
                                      double *ea_out, double *r_squared);

int  fa_run_analysis(fa_analysis_result_t *result);

fa_technique_t fa_recommend_technique(fa_failure_mode_t mode,
                                       fa_failure_mechanism_t mechanism);
const char*    fa_technique_name(fa_technique_t technique);
int             fa_technique_sequence(fa_failure_mode_t mode,
                                       fa_technique_t *sequence, size_t max_seq);

/* Life data analysis functions (defined in failure_life_data.c) */
int  fa_field_return_analysis(const fa_failure_record_t *records, size_t n,
                               double *early_failure_rate,
                               double *steady_state_rate,
                               double *wearout_onset_time);
int  fa_demonstration_test_design(double mttf_goal, double confidence,
                                   double test_time, double accel_factor,
                                   size_t *n_units, size_t *max_failures);
int  fa_sudden_death_test_design(size_t n_units, size_t n_subsystems,
                                  size_t *n_groups, size_t *units_per_group);
int  fa_step_stress_analysis(const double *step_times, const double *step_stresses,
                              size_t n_steps, const double *failure_times,
                              const int *failure_step, size_t n_failures,
                              double *cumulative_damage, double *mttf_estimate);
int  fa_warranty_analysis(const double *failure_times, size_t n,
                           double warranty_period,
                           double *warranty_return_rate,
                           double *expected_warranty_cost,
                           double unit_cost, double repair_cost);
int  fa_maintenance_schedule_optimize(const fa_weibull_fit_t *life_fit,
                                       double preventive_cost,
                                       double corrective_cost,
                                       double *optimal_interval,
                                       double *cost_per_hour);

#ifdef __cplusplus
}
#endif

#endif /* FAILURE_ANALYSIS_H */
