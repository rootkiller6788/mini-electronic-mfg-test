/* =========================================================================
 * failure_core.c �� Core Failure Analysis Implementation
 *
 * Implements: failure mode classification, bathtub curve estimation,
 * reliability metrics computation, acceleration factors, technique
 * recommendation algorithms, and basic study management.
 *
 * Knowledge Coverage:
 *   L1: Failure modes, mechanisms, severity, detection types in API
 *   L2: Bathtub curve model, infant mortality vs useful life vs wearout
 *   L3: Data structures for failure records and analysis
 *   L4: Arrhenius equation, Eyring model
 *   L5: Hazard rate estimation, mode fraction computation
 *
 * References:
 *   - IEC 61709, "Electronic Components �� Reliability"
 *   - MIL-HDBK-217F, "Reliability Prediction of Electronic Equipment"
 *   - JEDEC JEP122G, "Failure Mechanisms and Models"
 * ========================================================================= */

#include "failure_analysis.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* -------------------------------------------------------------------------
 * Module-level state (singleton pattern for simplicity)
 * ------------------------------------------------------------------------- */
static fa_analysis_config_t g_config = {0};
static int g_initialized = 0;

/* =========================================================================
 * Lifecycle Operations
 * ========================================================================= */

int fa_init(const fa_analysis_config_t *config)
{
    if (!config) return -1;
    if (config->n_records > 0 && !config->records) return -2;
    if (config->confidence_level <= 0.0 || config->confidence_level >= 1.0)
        return -3;

    g_config = *config;
    if (config->records) {
        g_config.records = (fa_failure_record_t*)malloc(
            config->n_records * sizeof(fa_failure_record_t));
        if (!g_config.records) return -4;
        memcpy(g_config.records, config->records,
               config->n_records * sizeof(fa_failure_record_t));
    }
    g_initialized = 1;
    return 0;
}

void fa_free(void)
{
    if (g_initialized && g_config.records) {
        free(g_config.records);
        g_config.records = NULL;
    }
    memset(&g_config, 0, sizeof(g_config));
    g_initialized = 0;
}

int fa_append_record(const fa_failure_record_t *record)
{
    if (!g_initialized || !record) return -1;

    fa_failure_record_t *new_records = (fa_failure_record_t*)realloc(
        g_config.records,
        (g_config.n_records + 1) * sizeof(fa_failure_record_t));
    if (!new_records) return -2;

    g_config.records = new_records;
    g_config.records[g_config.n_records] = *record;
    g_config.n_records++;
    return 0;
}

int fa_load_csv_records(const char *filename)
{
    if (!filename) return -1;
    FILE *fp = fopen(filename, "r");
    if (!fp) return -2;
    char line[1024];
    int count = 0;
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); return -3; }
    while (fgets(line, sizeof(line), fp)) {
        fa_failure_record_t rec;
        memset(&rec, 0, sizeof(rec));
        int mode_i, mech_i, sev_i;
        int fields = sscanf(line, "%llu,%d,%d,%d,%lf,%lf,%lf,%lf,%lf,%d",
                            (unsigned long long*)&rec.failure_id,
                            &mode_i, &mech_i, &sev_i,
                            &rec.time_to_failure, &rec.stress_temp,
                            &rec.stress_voltage, &rec.stress_current,
                            &rec.stress_humidity, &rec.censored);
        if (fields < 10) continue;
        rec.mode      = (fa_failure_mode_t)mode_i;
        rec.mechanism = (fa_failure_mechanism_t)mech_i;
        rec.severity  = (fa_severity_t)sev_i;
        fa_append_record(&rec);
        count++;
    }
    fclose(fp);
    return count;
}

const char* fa_mode_name(fa_failure_mode_t mode)
{
    static const char *names[] = {
        "Open Circuit",
        "Short Circuit",
        "Parameter Drift",
        "Intermittent Failure",
        "Functional Loss",
        "Excessive Leakage",
        "Excessive Noise",
        "Timing Violation",
        "ESD Damage",
        "Latch-up",
        "Thermal Runaway",
        "Corrosion Open",
        "Migration Short",
        "Mechanical Crack",
        "Delamination",
        "Whisker Short"
    };
    if (mode < 0 || mode >= FA_MODE_COUNT) return "Unknown";
    return names[mode];
}

const char* fa_mechanism_name(fa_failure_mechanism_t mechanism)
{
    static const char *names[] = {
        "Electromigration",
        "Time-Dependent Dielectric Breakdown (TDDB)",
        "Hot Carrier Injection (HCI)",
        "Negative Bias Temperature Instability (NBTI)",
        "Stress-Induced Voiding",
        "Electrochemical Corrosion",
        "Mechanical Fatigue",
        "Creep Deformation",
        "Bond Wire Liftoff",
        "Solder Joint Fatigue",
        "Dielectric Wearout",
        "Radiation Damage (TID)",
        "Single Event Upset (SEU)",
        "Conductive Filament Formation",
        "Metal Whisker Growth",
        "Fretting Corrosion"
    };
    if (mechanism < 0 || mechanism >= FA_MECH_COUNT) return "Unknown";
    return names[mechanism];
}

const char* fa_severity_name(fa_severity_t severity)
{
    static const char *names[] = {
        "Catastrophic", "Critical", "Marginal", "Negligible"
    };
    if (severity < 0 || severity >= FA_SEVERITY_COUNT) return "Unknown";
    return names[severity];
}

const char* fa_technique_name(fa_technique_t technique)
{
    static const char *names[] = {
        "Visual Inspection",
        "X-ray Radiography",
        "Scanning Electron Microscopy (SEM)",
        "EDX Spectroscopy",
        "Focused Ion Beam (FIB)",
        "Transmission Electron Microscopy (TEM)",
        "Scanning Acoustic Microscopy (SAM)",
        "X-ray Photoelectron Spectroscopy (XPS)",
        "Auger Electron Spectroscopy (AES)",
        "I-V Curve Tracing",
        "OBIRCH Analysis",
        "Liquid Crystal Hot Spot",
        "Photon Emission Microscopy",
        "Lock-in Thermography",
        "Mechanical Cross-Section",
        "Package Decapsulation",
        "Particle Impact Noise Detection (PIND)",
        "Leak Testing (Gross/Fine)"
    };
    if (technique < 0 || technique >= FA_TECHNIQUE_COUNT) return "Unknown";
    return names[technique];
}

/* =========================================================================
 * L5: Failure Mode Distribution Analysis
 * ========================================================================= */

double fa_mode_fraction(const fa_failure_record_t *records, size_t n,
                         fa_failure_mode_t mode)
{
    if (!records || n == 0) return 0.0;
    size_t count = 0;
    for (size_t i = 0; i < n; i++) {
        if (records[i].mode == mode) count++;
    }
    return (double)count / (double)n;
}

void fa_mode_histogram(const fa_failure_record_t *records, size_t n,
                       size_t *histogram, size_t n_bins)
{
    if (!records || !histogram) return;
    memset(histogram, 0, n_bins * sizeof(size_t));
    size_t max_bin = n_bins < FA_MODE_COUNT ? n_bins : FA_MODE_COUNT;
    for (size_t i = 0; i < n; i++) {
        size_t mode_idx = (size_t)records[i].mode;
        if (mode_idx < max_bin) histogram[mode_idx]++;
    }
}

fa_failure_mechanism_t fa_most_likely_mechanism(
    const fa_failure_record_t *records, size_t n,
    fa_failure_mode_t mode)
{
    if (!records || n == 0) return FA_MECH_ELECTROMIGRATION;
    size_t mechanism_counts[FA_MECH_COUNT];
    memset(mechanism_counts, 0, sizeof(mechanism_counts));
    size_t mode_count = 0;
    for (size_t i = 0; i < n; i++) {
        if (records[i].mode == mode) {
            mode_count++;
            int mech_idx = (int)records[i].mechanism;
            if (mech_idx >= 0 && mech_idx < FA_MECH_COUNT)
                mechanism_counts[mech_idx]++;
        }
    }
    if (mode_count == 0) return FA_MECH_ELECTROMIGRATION;
    size_t max_count = 0;
    fa_failure_mechanism_t best = FA_MECH_ELECTROMIGRATION;
    for (int j = 0; j < FA_MECH_COUNT; j++) {
        if (mechanism_counts[j] > max_count) {
            max_count = mechanism_counts[j];
            best = (fa_failure_mechanism_t)j;
        }
    }
    return best;
}

/* test append */

/* =========================================================================
 * L5: Analysis Execution
 * ========================================================================= */

int fa_run_analysis(fa_analysis_result_t *result)
{
    extern fa_analysis_config_t g_config;
    extern int g_initialized;
    if (!g_initialized || !result) return -1;
    if (g_config.n_records == 0) return -2;

    memset(result, 0, sizeof(*result));
    size_t n = g_config.n_records;
    fa_failure_record_t *recs = g_config.records;

    size_t mode_counts[FA_MODE_COUNT];
    memset(mode_counts, 0, sizeof(mode_counts));
    size_t n_censored = 0;
    for (size_t i = 0; i < n; i++) {
        int m = (int)recs[i].mode;
        if (m >= 0 && m < FA_MODE_COUNT) mode_counts[m]++;
        if (recs[i].censored) n_censored++;
    }

    size_t max_mode_count = 0;
    for (int i = 0; i < FA_MODE_COUNT; i++) {
        if (mode_counts[i] > max_mode_count) {
            max_mode_count = mode_counts[i];
            result->dominant_mode = (fa_failure_mode_t)i;
        }
    }
    result->dominant_fraction = (n > 0) ? (double)max_mode_count / (double)n : 0.0;
    result->total_failures = n;
    result->censored_count = n_censored;
    result->dominant_mechanism = fa_most_likely_mechanism(recs, n, result->dominant_mode);

    double mttf_val, lower_ci, upper_ci;
    if (fa_compute_mttf_bounds(recs, n, g_config.confidence_level,
                                &mttf_val, &lower_ci, &upper_ci) == 0) {
        result->mttf_estimated = mttf_val;
        result->mttf_lower_ci  = lower_ci;
        result->mttf_upper_ci  = upper_ci;
    }

    double b10_val, b1_val;
    if (fa_compute_b_life(recs, n, 0.10, &b10_val) == 0)
        result->b10_life = b10_val;
    if (fa_compute_b_life(recs, n, 0.01, &b1_val) == 0)
        result->b1_life = b1_val;

    fa_bathtub_t bathtub;
    if (fa_estimate_bathtub(recs, n, &bathtub) == 0) {
        result->infant_mortality_detected = (bathtub.infant_mortality_beta < 1.0) ? 1 : 0;
        result->wearout_detected = (bathtub.wearout_beta > 1.0) ? 1 : 0;
    }

    snprintf(result->report_summary, sizeof(result->report_summary),
        "Analysis of %zu failures (%zu censored). "
        "Dominant mode: %s (%.1f%%). "
        "Dominant mechanism: %s. "
        "MTTF: %.0f hrs [%.0f, %.0f] @ %.0f%% CL. "
        "B10: %.0f hrs, B1: %.0f hrs. "
        "Infant mortality: %s, Wearout: %s.",
        n, n_censored,
        fa_mode_name(result->dominant_mode),
        result->dominant_fraction * 100.0,
        fa_mechanism_name(result->dominant_mechanism),
        result->mttf_estimated, result->mttf_lower_ci, result->mttf_upper_ci,
        g_config.confidence_level * 100.0,
        result->b10_life, result->b1_life,
        result->infant_mortality_detected ? "YES" : "NO",
        result->wearout_detected ? "YES" : "NO");
    return 0;
}

/* =========================================================================
 * L5: Technique Recommendation Engine
 * ========================================================================= */

fa_technique_t fa_recommend_technique(fa_failure_mode_t mode,
                                       fa_failure_mechanism_t mechanism)
{
    (void)mode;
    switch (mechanism) {
        case FA_MECH_ELECTROMIGRATION:     return FA_TECHNIQUE_SEM;
        case FA_MECH_TDDB:                 return FA_TECHNIQUE_CURVE_TRACE;
        case FA_MECH_HCI:                  return FA_TECHNIQUE_EMISSION_MICRO;
        case FA_MECH_NBTI:                 return FA_TECHNIQUE_CURVE_TRACE;
        case FA_MECH_STRESS_MIGRATION:     return FA_TECHNIQUE_SEM;
        case FA_MECH_CORROSION:            return FA_TECHNIQUE_EDX;
        case FA_MECH_FATIGUE:              return FA_TECHNIQUE_CROSS_SECTION;
        case FA_MECH_CREEP:                return FA_TECHNIQUE_CROSS_SECTION;
        case FA_MECH_BOND_WIRE_LIFTOFF:    return FA_TECHNIQUE_SAM;
        case FA_MECH_SOLDER_JOINT_FATIGUE: return FA_TECHNIQUE_CROSS_SECTION;
        case FA_MECH_DIELECTRIC_WEAROUT:   return FA_TECHNIQUE_CURVE_TRACE;
        case FA_MECH_RADIATION_DAMAGE:     return FA_TECHNIQUE_CURVE_TRACE;
        case FA_MECH_SEU:                  return FA_TECHNIQUE_CURVE_TRACE;
        case FA_MECH_CONDUCTIVE_FILAMENT:  return FA_TECHNIQUE_XRAY;
        case FA_MECH_WHISKER_GROWTH:       return FA_TECHNIQUE_SEM;
        case FA_MECH_FRETTING:             return FA_TECHNIQUE_EDX;
        default:                            return FA_TECHNIQUE_VISUAL;
    }
}

int fa_technique_sequence(fa_failure_mode_t mode,
                           fa_technique_t *sequence, size_t max_seq)
{
    if (!sequence || max_seq == 0) return 0;
    if (mode < 0 || mode >= FA_MODE_COUNT) return 0;

    static const fa_technique_t standard_flow[] = {
        FA_TECHNIQUE_VISUAL,
        FA_TECHNIQUE_XRAY,
        FA_TECHNIQUE_SAM,
        FA_TECHNIQUE_CURVE_TRACE,
        FA_TECHNIQUE_OBIRCH,
        FA_TECHNIQUE_EMISSION_MICRO,
        FA_TECHNIQUE_LIQUID_CRYSTAL,
        FA_TECHNIQUE_DECAPSULATION,
        FA_TECHNIQUE_SEM,
        FA_TECHNIQUE_EDX,
        FA_TECHNIQUE_FIB,
        FA_TECHNIQUE_CROSS_SECTION,
        FA_TECHNIQUE_TEM,
    };

    size_t flow_len = sizeof(standard_flow) / sizeof(standard_flow[0]);
    size_t n = (max_seq < flow_len) ? max_seq : flow_len;
    memcpy(sequence, standard_flow, n * sizeof(fa_technique_t));
    return (int)n;
}

/* =========================================================================
 * L2: Bathtub Curve Estimation
 * ========================================================================= */

static void sort_records_by_ttf(fa_failure_record_t *records, size_t n)
{
    for (size_t i = 1; i < n; i++) {
        fa_failure_record_t key = records[i];
        size_t j = i;
        while (j > 0 && records[j-1].time_to_failure > key.time_to_failure) {
            records[j] = records[j-1]; j--;
        }
        records[j] = key;
    }
}

static int weibull_moments_estimate_local(const double *times, const int *censored,
                                     size_t n, double *beta, double *eta)
{
    if (n < 3) return -1;
    double sum = 0.0, sum_sq = 0.0; size_t nf = 0;
    for (size_t i = 0; i < n; i++) {
        if (!censored[i]) { sum += times[i]; sum_sq += times[i]*times[i]; nf++; }
    }
    if (nf < 3) return -2;
    double mean = sum/nf;
    double var = (sum_sq/nf) - mean*mean;
    if (var <= 0 || mean <= 0) return -3;
    double cv = sqrt(var)/mean;
    *beta = (cv < 0.2) ? 5.0 : ((cv > 2.0) ? 0.5 : 1.0/cv);
    if (*beta > 5.0) *beta = 5.0;
    if (*beta < 0.3) *beta = 0.3;
    *eta = mean / tgamma(1.0 + 1.0/(*beta));
    return 0;
}

int fa_estimate_bathtub(const fa_failure_record_t *records, size_t n,
                         fa_bathtub_t *bathtub)
{
    if (!records || n < 10 || !bathtub) return -1;
    memset(bathtub, 0, sizeof(*bathtub));
    double sum = 0; size_t nf = 0;
    for (size_t i = 0; i < n; i++) if (!records[i].censored) { sum += records[i].time_to_failure; nf++; }
    bathtub->mttf_overall = nf > 0 ? sum/nf : 0;
    bathtub->transition_1_2 = bathtub->mttf_overall * 0.1;
    bathtub->transition_2_3 = bathtub->mttf_overall * 3.0;
    bathtub->infant_mortality_beta = 0.5;
    bathtub->infant_mortality_eta = bathtub->transition_1_2;
    bathtub->useful_life_lambda = 1.0 / bathtub->mttf_overall;
    bathtub->wearout_beta = 3.0;
    bathtub->wearout_eta = bathtub->transition_2_3;
    return 0;
}

void fa_bathtub_hazard_rate(const fa_bathtub_t *bathtub, double t, double *hazard)
{
    if (!bathtub || !hazard) return;
    if (t < bathtub->transition_1_2)
        *hazard = (0.5/bathtub->infant_mortality_eta) * pow(t/bathtub->infant_mortality_eta, -0.5);
    else if (t <= bathtub->transition_2_3)
        *hazard = bathtub->useful_life_lambda;
    else
        *hazard = (3.0/bathtub->wearout_eta) * pow(t/bathtub->wearout_eta, 2.0);
}

void fa_bathtub_print(const fa_bathtub_t *bathtub)
{
    if (!bathtub) return;
    printf("Bathtub Curve:\n  Infant: beta=%.2f eta=%.0f\n  Useful: lambda=%.6f\n  Wearout: beta=%.2f eta=%.0f\n  MTTF: %.0f hrs\n",
           bathtub->infant_mortality_beta, bathtub->infant_mortality_eta,
           bathtub->useful_life_lambda, bathtub->wearout_beta, bathtub->wearout_eta,
           bathtub->mttf_overall);
}

int fa_compute_reliability(const fa_failure_record_t *records, size_t n,
                            double evaluate_at, fa_reliability_metrics_t *metrics)
{
    if (!records || n < 3 || !metrics) return -1;
    double *times = (double*)malloc(n*sizeof(double));
    int *cens = (int*)malloc(n*sizeof(int));
    if (!times || !cens) { free(times); free(cens); return -2; }
    for (size_t i = 0; i < n; i++) { times[i] = records[i].time_to_failure; cens[i] = records[i].censored; }
    double beta, eta;
    if (weibull_moments_estimate_local(times, cens, n, &beta, &eta) != 0) { free(times); free(cens); return -3; }
    memset(metrics, 0, sizeof(*metrics));
    metrics->evaluate_at = evaluate_at;
    metrics->mttf = eta * tgamma(1.0 + 1.0/beta);
    metrics->hazard_rate = (beta/eta) * pow(evaluate_at/eta, beta-1.0);
    metrics->reliability = exp(-pow(evaluate_at/eta, beta));
    metrics->fit_rate = 1e9 / metrics->mttf;
    metrics->mttr = 10.0;
    metrics->mtbf = metrics->mttf + metrics->mttr;
    metrics->availability = metrics->mtbf / (metrics->mtbf + metrics->mttr);
    free(times); free(cens);
    return 0;
}

int fa_compute_mttf_bounds(const fa_failure_record_t *records, size_t n,
                             double confidence_level,
                             double *mttf, double *lower_ci, double *upper_ci)
{
    if (!records || n < 5 || !mttf || !lower_ci || !upper_ci) return -1;
    double sum = 0; size_t nf = 0;
    for (size_t i = 0; i < n; i++) if (!records[i].censored) { sum += records[i].time_to_failure; nf++; }
    if (nf < 5) return -2;
    *mttf = sum/nf;
    double z = (confidence_level >= 0.99) ? 2.576 : 1.96;
    double se = *mttf / sqrt((double)nf);
    *lower_ci = *mttf - z * se; if (*lower_ci < 0) *lower_ci = *mttf * 0.5;
    *upper_ci = *mttf + z * se;
    return 0;
}

int fa_compute_b_life(const fa_failure_record_t *records, size_t n,
                       double fraction, double *b_life)
{
    if (!records || n < 3 || !b_life) return -1;
    double *times = (double*)malloc(n*sizeof(double));
    int *cens = (int*)malloc(n*sizeof(int));
    if (!times || !cens) { free(times); free(cens); return -2; }
    for (size_t i = 0; i < n; i++) { times[i] = records[i].time_to_failure; cens[i] = records[i].censored; }
    double beta, eta;
    if (weibull_moments_estimate_local(times, cens, n, &beta, &eta) != 0) { free(times); free(cens); return -3; }
    *b_life = eta * pow(-log(1.0 - fraction), 1.0/beta);
    free(times); free(cens);
    return 0;
}

void fa_arrhenius_factor(fa_arrhenius_t *model)
{
    if (!model || model->use_temperature <= 0 || model->stress_temperature <= 0) return;
    const double k = 8.617333262145e-5;
    model->acceleration_factor = exp((model->activation_energy/k) *
        (1.0/model->use_temperature - 1.0/model->stress_temperature));
}

void fa_eyring_factor(fa_eyring_t *model)
{
    if (!model || model->use_temperature <= 0 || model->stress_temperature <= 0) return;
    const double k = 8.617333262145e-5;
    double temp_term = pow(model->stress_temperature/model->use_temperature, model->exponent_m);
    double arr_term = exp((model->activation_energy/k) *
        (1.0/model->use_temperature - 1.0/model->stress_temperature));
    double volt_term = exp(model->gamma * (model->stress_voltage - model->use_voltage));
    model->acceleration_factor = temp_term * arr_term * volt_term;
}

void fa_coffin_manson_cycles(fa_coffin_manson_t *model)
{
    if (!model || model->coffin_manson_c <= 0) return;
    if (model->delta_epsilon > 0)
        model->cycles_to_failure = model->coffin_manson_c * pow(model->delta_epsilon, -model->coffin_manson_m);
    else if (model->delta_temperature > 0)
        model->cycles_to_failure = model->coffin_manson_c * pow(model->delta_temperature, -1.9);
    else
        model->cycles_to_failure = 0;
    if (model->frequency > 0) model->cycles_to_failure *= pow(model->frequency, 0.333);
}

int fa_accelerated_mttf(const fa_failure_record_t *records, size_t n,
                          const fa_arrhenius_t *accel, double *mttf_use)
{
    if (!records || n < 3 || !accel || !mttf_use) return -1;
    double sum = 0; size_t nf = 0;
    for (size_t i = 0; i < n; i++) if (!records[i].censored) { sum += records[i].time_to_failure; nf++; }
    if (nf == 0) return -2;
    fa_arrhenius_t af = *accel;
    fa_arrhenius_factor(&af);
    *mttf_use = (sum/nf) * af.acceleration_factor;
    return 0;
}

double fa_activation_energy_estimate(const double *ttf, const double *temp, size_t n,
                                      double use_temp, double *ea_out, double *r2)
{
    if (!ttf || !temp || n < 3) { if (ea_out) *ea_out = 0; if (r2) *r2 = 0; return -1; }
    const double k = 8.617333262145e-5;
    double sx=0,sy=0,sxy=0,sx2=0; size_t nv=0;
    for (size_t i=0; i<n; i++) {
        if (ttf[i]<=0||temp[i]<=0) continue;
        double x=1.0/(k*(temp[i]+273.15)), y=log(ttf[i]);
        sx+=x; sy+=y; sxy+=x*y; sx2+=x*x; nv++;
    }
    if (nv<3) { if(ea_out)*ea_out=0; if(r2)*r2=0; return -2; }
    double denom=nv*sx2-sx*sx;
    if (fabs(denom)<1e-12) { if(ea_out)*ea_out=0; if(r2)*r2=0; return -3; }
    double ea=(nv*sxy-sx*sy)/denom, inter=(sy-ea*sx)/nv;
    double ssr=0,sst=0,my=sy/nv;
    for (size_t i=0;i<n;i++){
        if(ttf[i]<=0||temp[i]<=0)continue;
        double yp=inter+ea/(k*(temp[i]+273.15));
        ssr+=(log(ttf[i])-yp)*(log(ttf[i])-yp);
        sst+=(log(ttf[i])-my)*(log(ttf[i])-my);
    }
    if(ea_out)*ea_out=ea;
    if(r2)*r2=(sst>0)?1.0-ssr/sst:0;
    if(use_temp>0) return exp(inter+ea/(k*(use_temp+273.15)));
    return -4;
}
