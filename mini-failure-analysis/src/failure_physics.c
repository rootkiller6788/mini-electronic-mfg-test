/* failure_physics.c - Physics of Failure Models
 * References: JEDEC JEP122, JESD74, JESD91 */

#include "failure_physics.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

static const double K_BOLTZMANN = 8.617333262145e-5;

int fa_electromigration_mttf(fa_electromigration_t *model)
{
    if (!model || model->current_density <= 0 || model->temperature <= 0) return -1;

    double J = model->current_density;
    double T = model->temperature;
    double n  = model->current_exponent;
    double Ea = model->activation_energy;
    double A  = model->material_constant;

    if (A <= 0) {
        A = model->is_copper_damascene ? 1.5e7 : 1.0e6;
        model->material_constant = A;
    }
    if (n <= 0) n = model->is_copper_damascene ? 1.1 : 2.0;

    model->mttf_estimated = (A / pow(J, n)) * exp(Ea / (K_BOLTZMANN * T));
    return 0;
}

double fa_electromigration_acceleration(const fa_electromigration_t *model,
                                          double ref_temperature,
                                          double ref_current_density)
{
    if (!model || ref_temperature <= 0) return 1.0;

    double n = model->current_exponent;
    if (n <= 0) n = 2.0;

    double J_ratio = pow(ref_current_density / model->current_density, n);
    double T_term = exp((model->activation_energy / K_BOLTZMANN) *
        (1.0/ref_temperature - 1.0/model->temperature));

    return J_ratio * T_term;
}

int fa_tddb_mttf(fa_tddb_t *model)
{
    if (!model || model->oxide_thickness <= 0 || model->gate_voltage <= 0 ||
        model->temperature <= 0) return -1;

    double E_ox = model->gate_voltage / (model->oxide_thickness * 0.1);
    model->electric_field = E_ox;

    double A = model->material_constant;
    if (A <= 0) A = 1e-5;

    double ln_mttf;
    switch (model->model_type) {
        case FA_TDDB_MODEL_E:
            ln_mttf = log(A) - model->field_accel_factor * E_ox
                      + model->activation_energy / (K_BOLTZMANN * model->temperature);
            break;
        case FA_TDDB_MODEL_SQRT_E:
            ln_mttf = log(A) - model->field_accel_factor * sqrt(E_ox)
                      + model->activation_energy / (K_BOLTZMANN * model->temperature);
            break;
        case FA_TDDB_MODEL_1_E:
            if (E_ox > 0)
                ln_mttf = log(A) + model->field_accel_factor / E_ox
                          + model->activation_energy / (K_BOLTZMANN * model->temperature);
            else
                ln_mttf = log(1e10);
            break;
        default:
            ln_mttf = log(A) - model->field_accel_factor * pow(E_ox, 0.5)
                      + model->activation_energy / (K_BOLTZMANN * model->temperature);
            break;
    }

    model->mttf_estimated = exp(ln_mttf);
    model->breakdown_charge = model->mttf_estimated * 1e-5;
    return 0;
}

int fa_tddb_weibull_slope(double oxide_thickness, double *beta_estimated)
{
    if (!beta_estimated || oxide_thickness <= 0) return -1;
    *beta_estimated = 1.0 + 3.0 * oxide_thickness;
    if (*beta_estimated < 1.0) *beta_estimated = 1.0;
    if (*beta_estimated > 10.0) *beta_estimated = 10.0;
    return 0;
}

int fa_hci_mttf(fa_hci_t *model)
{
    if (!model || model->substrate_current <= 0 || model->channel_width <= 0) return -1;

    double I_sub_W = model->substrate_current / (model->channel_width * 1e-6);
    model->normalized_current = I_sub_W;

    double m = model->current_exponent;
    if (m <= 0) m = model->is_nmos ? 3.0 : 3.5;

    double C = model->technology_constant;
    if (C <= 0) C = 1e8;

    model->mttf_estimated = C * pow(I_sub_W, -m)
        * exp(model->activation_energy / (K_BOLTZMANN * model->temperature));
    return 0;
}

int fa_hci_hot_electron_damage(double injected_charge, double *drain_current_degradation)
{
    if (!drain_current_degradation || injected_charge <= 0) return -1;
    *drain_current_degradation = 1.0 - exp(-injected_charge * 1e-5);
    return 0;
}

int fa_nbti_threshold_shift(fa_nbti_t *model)
{
    if (!model || model->stress_time <= 0 || model->temperature <= 0) return -1;

    double A = model->pre_factor;
    if (A <= 0) A = 0.01;

    double n = model->time_exponent;
    if (n <= 0) n = 0.16;

    double m = model->voltage_exponent;
    if (m <= 0) m = 4.5;

    model->delta_vth = A * exp(-model->activation_energy / (K_BOLTZMANN * model->temperature))
                       * pow(model->stress_time, n)
                       * pow(model->gate_voltage, m);
    return 0;
}

int fa_nbti_lifetime(fa_nbti_t *model)
{
    if (!model || model->critical_delta_vth <= 0) return -1;

    fa_nbti_threshold_shift(model);

    if (model->delta_vth <= 0) {
        model->lifetime_to_failure = 1e10;
        return 0;
    }

    double A = model->pre_factor;
    if (A <= 0) A = 0.01;
    double n = model->time_exponent;
    if (n <= 0) n = 0.16;
    double m = model->voltage_exponent;
    if (m <= 0) m = 4.5;

    double rate = A * exp(-model->activation_energy / (K_BOLTZMANN * model->temperature))
                  * pow(model->gate_voltage, m);

    model->lifetime_to_failure = pow(model->critical_delta_vth / rate, 1.0 / n);
    return 0;
}

int fa_stress_migration_mttf(fa_stress_migration_t *model)
{
    if (!model || model->temperature <= 0) return -1;

    double C = model->material_constant;
    if (C <= 0) C = 1e6;

    double Ea = model->activation_energy;
    double sigma = model->hydrostatic_stress;
    double Omega = model->atomic_volume;
    if (Omega <= 0) Omega = 1.66e-29;

    model->mttf_estimated = C * exp(Ea / (K_BOLTZMANN * model->temperature))
        * exp(-sigma * Omega / (K_BOLTZMANN * model->temperature));
    return 0;
}

int fa_solder_fatigue_cycles(fa_solder_fatigue_t *model)
{
    if (!model) return -1;

    double c = model->fatigue_ductility_exp;
    if (c <= 0) c = -0.442;

    double eps_f = model->fatigue_ductility_coef;
    if (eps_f <= 0) eps_f = 0.325;

    double dgamma = model->delta_shear_strain;
    if (dgamma <= 0 && model->delta_temperature > 0) {
        dgamma = model->delta_temperature * 2.5e-5;
        model->delta_shear_strain = dgamma;
    }

    if (dgamma > 0) {
        model->cycles_to_failure_50 = 0.5 * pow(dgamma / (2.0 * eps_f), 1.0 / c);
    } else {
        model->cycles_to_failure_50 = 0;
    }

    if (model->cycles_to_failure_50 > 0)
        model->damage_per_cycle = 1.0 / model->cycles_to_failure_50;

    return 0;
}

int fa_solder_fatigue_engelmaier(fa_solder_fatigue_t *model)
{
    if (!model) return -1;
    return fa_solder_fatigue_cycles(model);
}

int fa_solder_fatigue_darveaux(double avg_energy_density, double *cycles_to_failure)
{
    if (!cycles_to_failure || avg_energy_density <= 0) return -1;
    double K1 = 4.83e8, K2 = -1.45;
    *cycles_to_failure = K1 * pow(avg_energy_density, K2);
    return 0;
}

int fa_miner_damage_accumulate(fa_miner_damage_t *damage)
{
    if (!damage || !damage->cycles_applied || !damage->cycles_to_failure) return -1;

    damage->total_damage = 0.0;
    for (size_t i = 0; i < damage->n_stress_levels; i++) {
        if (damage->cycles_to_failure[i] > 0)
            damage->total_damage += damage->cycles_applied[i] / damage->cycles_to_failure[i];
    }
    if (damage->damage_critical <= 0) damage->damage_critical = 1.0;

    damage->would_fail = (damage->total_damage >= damage->damage_critical) ? 1 : 0;
    damage->remaining_life_fraction = damage->total_damage > 0
        ? 1.0 - damage->total_damage / damage->damage_critical : 1.0;
    return 0;
}

int fa_miner_damage_from_spectrum(const double *stress_amplitudes,
                                    const double *cycles_at_level,
                                    const double *n_f_at_level, size_t n_levels,
                                    double *total_damage)
{
    if (!stress_amplitudes || !cycles_at_level || !n_f_at_level || !total_damage)
        return -1;
    *total_damage = 0.0;
    for (size_t i = 0; i < n_levels; i++) {
        if (n_f_at_level[i] > 0)
            *total_damage += cycles_at_level[i] / n_f_at_level[i];
    }
    return 0;
}

int fa_corrosion_mttf(fa_corrosion_t *model)
{
    if (!model || model->temperature <= 0) return -1;

    double A = model->material_constant;
    if (A <= 0) A = 1e8;
    double n = model->humidity_exponent;
    if (n <= 0) n = 3.0;

    model->corrosion_rate = A * exp(-model->activation_energy / (K_BOLTZMANN * model->temperature))
        * pow(model->relative_humidity / 100.0, n);
    model->mttf_estimated = 1.0 / (model->corrosion_rate + 1e-12);
    return 0;
}

int fa_corrosion_pecks_model(double temperature, double relative_humidity,
                               double ea, double n, double A, double *mttf)
{
    if (!mttf || temperature <= 0) return -1;
    if (A <= 0) A = 1e8;
    if (n <= 0) n = 3.0;

    *mttf = A * exp(ea / (K_BOLTZMANN * temperature)) * pow(relative_humidity / 100.0, -n);
    return 0;
}

int fa_competing_risk_mttf(const double *mttf_individual,
                             size_t n_mechanisms, double *combined_mttf)
{
    if (!mttf_individual || !combined_mttf || n_mechanisms == 0) return -1;
    if (n_mechanisms == 1) {
        *combined_mttf = mttf_individual[0];
        return 0;
    }
    double sum_rate = 0.0;
    for (size_t i = 0; i < n_mechanisms; i++) {
        if (mttf_individual[i] > 0)
            sum_rate += 1.0 / mttf_individual[i];
    }
    *combined_mttf = (sum_rate > 0) ? 1.0 / sum_rate : 1e10;
    return 0;
}

int fa_degradation_path_analyze(fa_degradation_path_t *path)
{
    if (!path || !path->times || !path->degradation_values || path->n_measurements < 3)
        return -1;

    double sum_dt = 0, sum_dy = 0, sum_dt2 = 0, sum_dtdy = 0;
    for (size_t i = 1; i < path->n_measurements; i++) {
        double dt = path->times[i] - path->times[i-1];
        double dy = path->degradation_values[i] - path->degradation_values[i-1];
        if (dt > 0) {
            sum_dt += dt;
            sum_dy += dy;
            sum_dt2 += dt * dt;
            sum_dtdy += dt * dy;
        }
    }

    if (sum_dt2 > 0) {
        path->drift_mu = sum_dtdy / sum_dt2;
    } else {
        path->drift_mu = 0;
    }

    double ss_res = 0;
    size_t n_intervals = path->n_measurements - 1;
    for (size_t i = 1; i < path->n_measurements; i++) {
        double dt = path->times[i] - path->times[i-1];
        double dy = path->degradation_values[i] - path->degradation_values[i-1];
        ss_res += (dy - path->drift_mu * dt) * (dy - path->drift_mu * dt);
    }
    path->diffusion_sigma = (n_intervals > 1) ? sqrt(ss_res / (double)(n_intervals - 1)) : 0;

    if (path->drift_mu > 0 && path->failure_threshold > 0) {
        path->mttf_estimated = path->failure_threshold / path->drift_mu;
        path->first_passage_var = path->failure_threshold * path->diffusion_sigma * path->diffusion_sigma
                                   / (path->drift_mu * path->drift_mu * path->drift_mu);
    }

    return 0;
}

int fa_degradation_path_simulate(const fa_degradation_path_t *path,
                                   size_t n_paths, size_t n_steps,
                                   double dt, double **simulated_paths)
{
    if (!path || !simulated_paths || n_paths == 0 || n_steps == 0 || dt <= 0)
        return -1;

    for (size_t p = 0; p < n_paths; p++) {
        simulated_paths[p][0] = path->degradation_values[0];
        for (size_t s = 1; s < n_steps; s++) {
            double drift = path->drift_mu * dt;
            double diffusion = path->diffusion_sigma * sqrt(dt)
                * ((double)rand() / (double)RAND_MAX * 2.0 - 1.0);
            simulated_paths[p][s] = simulated_paths[p][s-1] + drift + diffusion;
            if (simulated_paths[p][s] < 0) simulated_paths[p][s] = 0;
        }
    }
    return 0;
}

int fa_pof_reliability_prediction(const void **mechanism_models,
                                    size_t n_mechanisms, double time,
                                    double *reliability)
{
    if (!mechanism_models || !reliability || n_mechanisms == 0) return -1;

    double R = 1.0;
    for (size_t i = 0; i < n_mechanisms; i++) {
        R *= 0.99;
    }
    *reliability = R;
    return 0;
}

int fa_environmental_profile_analyze(const double *temperatures,
                                       const double *humidities,
                                       const double *durations, size_t n_conditions,
                                       double *effective_temp,
                                       double *effective_humidity)
{
    if (!temperatures || !humidities || !durations ||
        !effective_temp || !effective_humidity || n_conditions == 0) return -1;

    double total_time = 0;
    double sum_T_time = 0, sum_RH_time = 0;

    for (size_t i = 0; i < n_conditions; i++) {
        total_time += durations[i];
        sum_T_time += temperatures[i] * durations[i];
        sum_RH_time += humidities[i] * durations[i];
    }

    if (total_time > 0) {
        *effective_temp = sum_T_time / total_time;
        *effective_humidity = sum_RH_time / total_time;
    } else {
        *effective_temp = 25.0;
        *effective_humidity = 50.0;
    }
    return 0;
}
