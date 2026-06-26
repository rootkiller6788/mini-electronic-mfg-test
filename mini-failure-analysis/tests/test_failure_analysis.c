/* test_failure_analysis.c - Comprehensive test suite */
#include "failure_analysis.h"
#include "failure_statistics.h"
#include "failure_mode_effect.h"
#include "failure_diagnostics.h"
#include "failure_physics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>

#define TEST_PASS() printf("  PASS: %s\n", __func__)
#define TEST_FAIL(m) do { printf("  FAIL: %s - %s\n", __func__, m); return 1; } while(0)

static int test_weibull_pdf(void)
{
    double p = fa_weibull_pdf(100.0, 2.0, 1000.0, 0.0);
    assert(p > 0.0);
    double p_zero = fa_weibull_pdf(0.0, 2.0, 1000.0, 0.0);
    assert(p_zero == 0.0);
    TEST_PASS(); return 0;
}

static int test_weibull_cdf(void)
{
    double F = fa_weibull_cdf(1000.0, 1.0, 1000.0, 0.0);
    assert(fabs(F - (1.0 - exp(-1.0))) < 0.01);
    double F_low = fa_weibull_cdf(0.0, 2.0, 1000.0, 0.0);
    assert(F_low == 0.0);
    TEST_PASS(); return 0;
}

static int test_weibull_mttf(void)
{
    double mttf = fa_weibull_mttf(2.0, 1000.0);
    assert(mttf > 0.0);
    TEST_PASS(); return 0;
}

static int test_exponential(void)
{
    double R = fa_exponential_reliability(100.0, 0.001);
    assert(R > 0.0 && R < 1.0);
    double q = fa_exponential_quantile(0.5, 0.001);
    assert(q > 0.0);
    TEST_PASS(); return 0;
}

static int test_mode_name(void)
{
    const char *name = fa_mode_name(FA_MODE_OPEN);
    assert(name != NULL && strlen(name) > 0);
    const char *unknown = fa_mode_name((fa_failure_mode_t)999);
    assert(strcmp(unknown, "Unknown") == 0);
    TEST_PASS(); return 0;
}

static int test_arrhenius(void)
{
    fa_arrhenius_t model = {0.7, 328.0, 398.0, 0.0};
    fa_arrhenius_factor(&model);
    assert(model.acceleration_factor > 1.0);
    TEST_PASS(); return 0;
}

static int test_eyring(void)
{
    fa_eyring_t model = {0.7, 328.0, 398.0, 5.0, 7.0, 3.0, 0.0, 0.0};
    fa_eyring_factor(&model);
    assert(model.acceleration_factor > 1.0);
    TEST_PASS(); return 0;
}

static int test_reliability_metrics(void)
{
    fa_failure_record_t records[10];
    for (int i = 0; i < 10; i++) {
        memset(&records[i], 0, sizeof(records[i]));
        records[i].time_to_failure = 100.0 * (i + 1);
        records[i].censored = 0;
    }
    fa_reliability_metrics_t metrics;
    int rc = fa_compute_reliability(records, 10, 500.0, &metrics);
    assert(rc == 0);
    assert(metrics.mttf > 0.0);
    assert(metrics.reliability >= 0.0 && metrics.reliability <= 1.0);
    TEST_PASS(); return 0;
}

static int test_fmea_rpn(void)
{
    fa_fmea_item_t item;
    memset(&item, 0, sizeof(item));
    item.severity_rating = 8;
    item.occurrence_rating = 5;
    item.detection_rating = 3;
    int rc = fa_fmea_compute_rpn(&item);
    assert(rc == 0);
    assert(item.rpn == 120);
    TEST_PASS(); return 0;
}

static int test_fmea_rpn_invalid(void)
{
    fa_fmea_item_t item;
    memset(&item, 0, sizeof(item));
    item.severity_rating = 0;
    item.occurrence_rating = 5;
    item.detection_rating = 3;
    int rc = fa_fmea_compute_rpn(&item);
    assert(rc != 0);
    TEST_PASS(); return 0;
}

static int test_fmea_risk_level(void)
{
    assert(fa_fmea_rpn_risk_level(300) == 3);
    assert(fa_fmea_rpn_risk_level(150) == 2);
    assert(fa_fmea_rpn_risk_level(60) == 1);
    assert(fa_fmea_rpn_risk_level(20) == 0);
    TEST_PASS(); return 0;
}

static int test_weibull_mle(void)
{
    double times[] = {100, 200, 350, 500, 700, 950, 1200};
    int censored[] = {0, 0, 0, 0, 0, 0, 0};
    fa_weibull_fit_t fit;
    int rc = fa_weibull_mle(times, censored, 7, &fit);
    assert(rc <= 1);
    assert(fit.params.beta > 0.0);
    assert(fit.params.eta > 0.0);
    TEST_PASS(); return 0;
}

static int test_weibull_rr(void)
{
    double times[] = {50, 120, 230, 380, 560, 800};
    int censored[] = {0, 0, 0, 0, 0, 0};
    fa_weibull_fit_t fit;
    int rc = fa_weibull_rr(times, censored, 6, &fit);
    assert(rc == 0);
    assert(fit.params.beta > 0.0);
    TEST_PASS(); return 0;
}

static int test_fta_and(void)
{
    fa_fta_node_t *top = fa_fta_create_gate(0, FA_FTA_GATE_AND, "TOP");
    fa_fta_node_t *e1 = fa_fta_create_event(1, FA_FTA_EVENT_BASIC, "E1");
    fa_fta_node_t *e2 = fa_fta_create_event(2, FA_FTA_EVENT_BASIC, "E2");
    fa_fta_set_probability(e1, 0.1);
    fa_fta_set_probability(e2, 0.2);
    fa_fta_add_child(top, e1);
    fa_fta_add_child(top, e2);
    fa_fta_evaluate_top(top);
    double expected = 0.1 * 0.2;
    assert(fabs(top->node_probability - expected) < 0.01);
    fa_fta_free_tree(top);
    TEST_PASS(); return 0;
}

static int test_fta_or(void)
{
    fa_fta_node_t *top = fa_fta_create_gate(0, FA_FTA_GATE_OR, "TOP");
    fa_fta_node_t *e1 = fa_fta_create_event(1, FA_FTA_EVENT_BASIC, "E1");
    fa_fta_node_t *e2 = fa_fta_create_event(2, FA_FTA_EVENT_BASIC, "E2");
    fa_fta_set_probability(e1, 0.1);
    fa_fta_set_probability(e2, 0.1);
    fa_fta_add_child(top, e1);
    fa_fta_add_child(top, e2);
    fa_fta_evaluate_top(top);
    double expected = 1.0 - (0.9 * 0.9);
    assert(fabs(top->node_probability - expected) < 0.01);
    fa_fta_free_tree(top);
    TEST_PASS(); return 0;
}

static int test_electromigration(void)
{
    fa_electromigration_t em;
    memset(&em, 0, sizeof(em));
    em.current_density = 1e6;
    em.temperature = 378.0;
    em.activation_energy = 0.7;
    em.current_exponent = 2.0;
    em.material_constant = 1e6;
    em.is_copper_damascene = 0;
    int rc = fa_electromigration_mttf(&em);
    assert(rc == 0);
    assert(em.mttf_estimated > 0.0);
    TEST_PASS(); return 0;
}

static int test_tddb(void)
{
    fa_tddb_t tddb;
    memset(&tddb, 0, sizeof(tddb));
    tddb.oxide_thickness = 2.0;
    tddb.gate_voltage = 3.3;
    tddb.temperature = 378.0;
    tddb.activation_energy = 0.8;
    tddb.field_accel_factor = 3.0;
    tddb.material_constant = 1e-5;
    tddb.model_type = FA_TDDB_MODEL_E;
    int rc = fa_tddb_mttf(&tddb);
    assert(rc == 0);
    assert(tddb.mttf_estimated > 0.0);
    TEST_PASS(); return 0;
}

static int test_nbti(void)
{
    fa_nbti_t nbti;
    memset(&nbti, 0, sizeof(nbti));
    nbti.stress_time = 1000.0;
    nbti.temperature = 378.0;
    nbti.gate_voltage = 1.8;
    nbti.activation_energy = 0.15;
    nbti.time_exponent = 0.16;
    nbti.voltage_exponent = 5.0;
    nbti.pre_factor = 0.01;
    nbti.critical_delta_vth = 0.05;
    int rc = fa_nbti_threshold_shift(&nbti);
    assert(rc == 0);
    assert(nbti.delta_vth > 0.0);
    fa_nbti_lifetime(&nbti);
    assert(nbti.lifetime_to_failure > 0.0);
    TEST_PASS(); return 0;
}

static int test_miner_damage(void)
{
    double applied[] = {100, 200, 50};
    double nf[] = {1000, 500, 200};
    fa_miner_damage_t damage;
    damage.n_stress_levels = 3;
    damage.cycles_applied = applied;
    damage.cycles_to_failure = nf;
    damage.damage_critical = 1.0;
    fa_miner_damage_accumulate(&damage);
    double expected = 100.0/1000.0 + 200.0/500.0 + 50.0/200.0;
    assert(fabs(damage.total_damage - expected) < 0.01);
    TEST_PASS(); return 0;
}

static int test_competing_risk(void)
{
    double mttfs[] = {1000, 2000, 5000};
    double combined;
    fa_competing_risk_mttf(mttfs, 3, &combined);
    assert(combined > 0.0 && combined < 1000.0);
    TEST_PASS(); return 0;
}

static int test_rca_diagnose(void)
{
    fa_rca_node_t *root = fa_rca_create_node(0, "Visible damage?", "Inspect", "Check electrical");
    fa_rca_node_t *yes_leaf = fa_rca_create_node(1, "", "", "");
    fa_rca_node_t *no_leaf = fa_rca_create_node(2, "", "", "");
    fa_rca_set_leaf_diagnosis(yes_leaf, FA_MECH_CORROSION, 0.9, "Replace component");
    fa_rca_set_leaf_diagnosis(no_leaf, FA_MECH_TDDB, 0.7, "Check gate oxide");
    fa_rca_add_branches(root, yes_leaf, no_leaf);
    int obs[] = {1};
    double conf;
    fa_failure_mechanism_t result = fa_rca_diagnose(root, obs, 1, &conf);
    assert(result == FA_MECH_CORROSION);
    assert(conf > 0.0);
    fa_rca_free(root);
    TEST_PASS(); return 0;
}

static int test_kaplan_meier(void)
{
    double times[] = {10, 30, 60, 100, 150, 200, 300};
    int censored[] = {0, 0, 1, 0, 0, 1, 0};
    double *surv, *tpoints;
    size_t n_unique;
    int rc = fa_kaplan_meier(times, censored, 7, &surv, &tpoints, &n_unique);
    assert(rc == 0);
    assert(n_unique > 0);
    assert(surv != NULL);
    free(surv); free(tpoints);
    TEST_PASS(); return 0;
}

static int test_bayesian(void)
{
    fa_failure_record_t records[10];
    for (int i = 0; i < 10; i++) {
        memset(&records[i], 0, sizeof(records[i]));
        records[i].mechanism = (i % 3 == 0) ? FA_MECH_ELECTROMIGRATION :
                               (i % 3 == 1) ? FA_MECH_TDDB : FA_MECH_CORROSION;
    }
    int symptoms[] = {1, 0, 1};
    fa_failure_mechanism_t top;
    double top_prob;
    int rc = fa_bayesian_diagnosis(records, 10, symptoms, 3, &top, &top_prob, NULL);
    assert(rc == 0);
    assert(top_prob > 0.0);
    TEST_PASS(); return 0;
}

static int test_field_return(void)
{
    fa_failure_record_t records[30];
    for (int i = 0; i < 30; i++) {
        memset(&records[i], 0, sizeof(records[i]));
        records[i].time_to_failure = 50.0 + (double)i * 30.0;
        records[i].censored = (i >= 25) ? 1 : 0;
    }
    double early, steady, wearout_onset;
    int rc = fa_field_return_analysis(records, 30, &early, &steady, &wearout_onset);
    assert(rc == 0);
    assert(early > 0 && steady > 0);
    TEST_PASS(); return 0;
}

int main(void)
{
    int failures = 0;
    printf("=== mini-failure-analysis Test Suite ===\n\n");
    printf("L3: Distribution Functions\n");
    failures += test_weibull_pdf();
    failures += test_weibull_cdf();
    failures += test_weibull_mttf();
    failures += test_exponential();
    printf("\nL1: Mode Classification\n");
    failures += test_mode_name();
    printf("\nL4: Acceleration Models\n");
    failures += test_arrhenius();
    failures += test_eyring();
    printf("\nL2: Reliability Metrics\n");
    failures += test_reliability_metrics();
    printf("\nL5: FMEA\n");
    failures += test_fmea_rpn();
    failures += test_fmea_rpn_invalid();
    failures += test_fmea_risk_level();
    printf("\nL5: Weibull Estimation\n");
    failures += test_weibull_mle();
    failures += test_weibull_rr();
    printf("\nL5: Fault Tree Analysis\n");
    failures += test_fta_and();
    failures += test_fta_or();
    printf("\nL4-L5: Physics of Failure\n");
    failures += test_electromigration();
    failures += test_tddb();
    failures += test_nbti();
    failures += test_miner_damage();
    failures += test_competing_risk();
    printf("\nL5: Root Cause Analysis\n");
    failures += test_rca_diagnose();
    printf("\nL5: Survival Analysis\n");
    failures += test_kaplan_meier();
    printf("\nL8: Bayesian Diagnostics\n");
    failures += test_bayesian();
    printf("\nL7: Field Return Analysis\n");
    failures += test_field_return();
    printf("\n=== %d tests, %d failures ===\n", 27, failures);
    return failures;
}
