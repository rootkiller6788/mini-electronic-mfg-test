/* failure_diagnostics.c - Root Cause Analysis & Bayesian Diagnostics */
#include "failure_diagnostics.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

fa_rca_node_t* fa_rca_create_node(size_t id, const char *question,
                                    const char *yes_action, const char *no_action)
{
    fa_rca_node_t *node = (fa_rca_node_t*)calloc(1, sizeof(fa_rca_node_t));
    if (!node) return NULL;
    node->node_id = id;
    if (question) strncpy(node->question, question, sizeof(node->question) - 1);
    if (yes_action) strncpy(node->yes_action, yes_action, sizeof(node->yes_action) - 1);
    if (no_action) strncpy(node->no_action, no_action, sizeof(node->no_action) - 1);
    return node;
}

int fa_rca_add_branches(fa_rca_node_t *parent,
                          fa_rca_node_t *yes_child, fa_rca_node_t *no_child)
{
    if (!parent) return -1;
    parent->yes_child = yes_child;
    parent->no_child = no_child;
    return 0;
}

int fa_rca_set_leaf_diagnosis(fa_rca_node_t *leaf, fa_failure_mechanism_t mechanism,
                                double confidence, const char *recommendation)
{
    if (!leaf) return -1;
    leaf->is_leaf = 1;
    leaf->confirmed_mechanism = mechanism;
    leaf->confidence = confidence;
    if (recommendation)
        strncpy(leaf->recommendation, recommendation, sizeof(leaf->recommendation) - 1);
    return 0;
}

fa_failure_mechanism_t fa_rca_diagnose(const fa_rca_node_t *root,
                                         const int *observations, size_t n_observations,
                                         double *confidence_out)
{
    if (!root || !observations || !confidence_out) return FA_MECH_ELECTROMIGRATION;

    const fa_rca_node_t *current = root;
    size_t obs_idx = 0;

    while (current && !current->is_leaf && obs_idx < n_observations) {
        if (observations[obs_idx]) {
            current = current->yes_child;
        } else {
            current = current->no_child;
        }
        obs_idx++;
    }

    if (current) {
        *confidence_out = current->confidence;
        return current->confirmed_mechanism;
    }

    *confidence_out = 0.0;
    return FA_MECH_ELECTROMIGRATION;
}

void fa_rca_free(fa_rca_node_t *root)
{
    if (!root) return;
    fa_rca_free(root->yes_child);
    fa_rca_free(root->no_child);
    free(root);
}

int fa_five_why_analysis(fa_failure_mechanism_t mechanism,
                          const char *observed_failure,
                          char *why_chain[5], size_t *n_levels)
{
    if (!observed_failure || !why_chain || !n_levels) return -1;

    *n_levels = 0;

    static const char *templates[][5] = {
        {"Why did the component fail?",
         "Why was the stress excessive?",
         "Why was the protection inadequate?",
         "Why was the design margin insufficient?",
         "Why was the requirement not validated?"},
        {"Why did the dielectric break down?",
         "Why was the electric field too high?",
         "Why was the oxide too thin?",
         "Why was the process control insufficient?",
         "Why was the incoming inspection inadequate?"},
        {"Why did the solder joint crack?",
         "Why was the thermal cycling severe?",
         "Why was the CTE mismatch large?",
         "Why was the underfill inadequate?",
         "Why was the reliability test insufficient?"},
        {"Why did corrosion occur?",
         "Why was moisture present?",
         "Why was the sealing inadequate?",
         "Why was the conformal coating missing?",
         "Why was the environmental spec wrong?"}
    };

    int template_idx = 0;
    switch (mechanism) {
        case FA_MECH_TDDB: template_idx = 1; break;
        case FA_MECH_SOLDER_JOINT_FATIGUE: template_idx = 2; break;
        case FA_MECH_CORROSION: template_idx = 3; break;
        default: template_idx = 0; break;
    }

    for (int i = 0; i < 5; i++) {
        size_t len = strlen(templates[template_idx][i]);
        why_chain[i] = (char*)malloc(len + 1);
        if (why_chain[i]) strcpy(why_chain[i], templates[template_idx][i]);
    }
    *n_levels = 5;
    return 0;
}

int fa_bayesian_diagnosis(const fa_failure_record_t *records, size_t n_records,
                            const int *observed_symptoms, size_t n_symptoms,
                            fa_failure_mechanism_t *top_mechanism,
                            double *top_probability, double *all_probabilities)
{
    if (!records || n_records == 0 || !top_mechanism || !top_probability)
        return -1;

    double prior[FA_MECH_COUNT];
    double likelihood[FA_MECH_COUNT];
    double posterior[FA_MECH_COUNT];
    memset(prior, 0, sizeof(prior));
    memset(likelihood, 0, sizeof(likelihood));
    memset(posterior, 0, sizeof(posterior));

    for (size_t i = 0; i < n_records; i++) {
        int m = (int)records[i].mechanism;
        if (m >= 0 && m < FA_MECH_COUNT)
            prior[m] += 1.0;
    }

    double total = 0;
    for (int m = 0; m < FA_MECH_COUNT; m++) total += prior[m];
    if (total > 0) {
        for (int m = 0; m < FA_MECH_COUNT; m++) prior[m] /= total;
    }

    for (int m = 0; m < FA_MECH_COUNT; m++) {
        likelihood[m] = 1.0;
        /* Simplified: each symptom independently updates likelihood */
        for (size_t s = 0; s < n_symptoms; s++) {
            if (observed_symptoms[s])
                likelihood[m] *= 0.7;
            else
                likelihood[m] *= 0.3;
        }
    }

    double sum_post = 0;
    for (int m = 0; m < FA_MECH_COUNT; m++) {
        posterior[m] = prior[m] * likelihood[m];
        sum_post += posterior[m];
    }

    if (sum_post > 0) {
        for (int m = 0; m < FA_MECH_COUNT; m++)
            posterior[m] /= sum_post;
    }

    double max_prob = 0;
    fa_failure_mechanism_t best = FA_MECH_ELECTROMIGRATION;
    for (int m = 0; m < FA_MECH_COUNT; m++) {
        if (posterior[m] > max_prob) {
            max_prob = posterior[m];
            best = (fa_failure_mechanism_t)m;
        }
    }

    *top_mechanism = best;
    *top_probability = max_prob;
    if (all_probabilities) {
        memcpy(all_probabilities, posterior, FA_MECH_COUNT * sizeof(double));
    }

    return 0;
}
