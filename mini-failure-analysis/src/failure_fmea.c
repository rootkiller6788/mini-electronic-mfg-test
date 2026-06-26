/* failure_fmea.c - FMEA/FMECA Implementation */
#include "failure_mode_effect.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

int fa_fmea_init(fa_fmea_config_t *config, fa_fmea_type_t type, const char *system_name)
{
    if (!config || !system_name) return -1;
    memset(config, 0, sizeof(*config));
    config->fmea_type = type;
    config->rpn_threshold = 100;
    config->severity_threshold = 8;
    strncpy(config->system_name, system_name, sizeof(config->system_name) - 1);
    return 0;
}

void fa_fmea_free(fa_fmea_config_t *config)
{
    if (!config) return;
    free(config->items);
    memset(config, 0, sizeof(*config));
}

int fa_fmea_add_item(fa_fmea_config_t *config, const fa_fmea_item_t *item)
{
    if (!config || !item) return -1;
    fa_fmea_item_t *new_items = (fa_fmea_item_t*)realloc(
        config->items, (config->n_items + 1) * sizeof(fa_fmea_item_t));
    if (!new_items) return -2;
    config->items = new_items;
    config->items[config->n_items] = *item;
    config->items[config->n_items].item_number = config->n_items + 1;
    fa_fmea_compute_rpn(&config->items[config->n_items]);
    config->n_items++;
    return 0;
}

int fa_fmea_remove_item(fa_fmea_config_t *config, size_t item_number)
{
    if (!config || item_number == 0 || item_number > config->n_items) return -1;
    for (size_t i = item_number; i < config->n_items; i++)
        config->items[i-1] = config->items[i];
    config->n_items--;
    return 0;
}

int fa_fmea_compute_rpn(fa_fmea_item_t *item)
{
    if (!item) return -1;
    if (item->severity_rating < FMEA_SEVERITY_MIN || item->severity_rating > FMEA_SEVERITY_MAX)
        return -2;
    if (item->occurrence_rating < FMEA_OCCUR_MIN || item->occurrence_rating > FMEA_OCCUR_MAX)
        return -3;
    if (item->detection_rating < FMEA_DETECT_MIN || item->detection_rating > FMEA_DETECT_MAX)
        return -4;
    item->rpn = item->severity_rating * item->occurrence_rating * item->detection_rating;
    return 0;
}

void fa_fmea_compute_all_rpn(fa_fmea_config_t *config)
{
    if (!config || !config->items) return;
    for (size_t i = 0; i < config->n_items; i++)
        fa_fmea_compute_rpn(&config->items[i]);
}

int fa_fmea_rpn_validate(fa_fmea_item_t *item)
{
    if (!item) return 0;
    if (item->severity_rating < 1 || item->severity_rating > 10) return 0;
    if (item->occurrence_rating < 1 || item->occurrence_rating > 10) return 0;
    if (item->detection_rating < 1 || item->detection_rating > 10) return 0;
    return 1;
}

double fa_fmea_mode_criticality(const fa_fmea_item_t *item)
{
    if (!item) return 0.0;
    return item->conditional_prob * item->failure_mode_ratio *
           item->part_failure_rate * item->operating_time;
}

int fa_fmea_rank_by_rpn(const fa_fmea_config_t *config, size_t *ranked_indices)
{
    if (!config || !ranked_indices || config->n_items == 0) return -1;
    for (size_t i = 0; i < config->n_items; i++) ranked_indices[i] = i;
    for (size_t i = 0; i < config->n_items; i++) {
        for (size_t j = i + 1; j < config->n_items; j++) {
            if (config->items[ranked_indices[j]].rpn >
                config->items[ranked_indices[i]].rpn) {
                size_t tmp = ranked_indices[i];
                ranked_indices[i] = ranked_indices[j];
                ranked_indices[j] = tmp;
            }
        }
    }
    return 0;
}

int fa_fmea_criticality_analysis(const fa_fmea_config_t *config,
                                   fa_criticality_type_t type,
                                   fa_fmeca_result_t *result)
{
    if (!config || !result) return -1;
    memset(result, 0, sizeof(*result));
    result->analysis_type = type;
    strcpy(result->risk_matrix_label, "MIL-STD-882");
    for (size_t i = 0; i < config->n_items; i++) {
        fa_fmea_item_t *item = &config->items[i];
        item->criticality = fa_fmea_mode_criticality(item);
        int rpn = item->rpn;
        if (rpn > config->rpn_threshold || item->severity_rating >= config->severity_threshold)
            result->n_high_risk_items++;
        else if (rpn > config->rpn_threshold / 2)
            result->n_medium_risk_items++;
        else
            result->n_low_risk_items++;
        result->total_system_criticality += item->criticality;
    }
    snprintf(result->summary, sizeof(result->summary),
        "FMECA: %zu items. High:%zu Med:%zu Low:%zu. Total Cr: %.4e",
        config->n_items, result->n_high_risk_items,
        result->n_medium_risk_items, result->n_low_risk_items,
        result->total_system_criticality);
    return 0;
}

void fa_fmeca_free(fa_fmeca_result_t *result)
{
    if (!result) return;
    free(result->cells);
    memset(result, 0, sizeof(*result));
}

int fa_fmea_pareto_analysis(const fa_fmea_config_t *config,
                              size_t *top_items, size_t n_top,
                              double *cumulative_rpn_pct)
{
    if (!config || !top_items || config->n_items == 0) return -1;
    size_t *ranked = (size_t*)malloc(config->n_items * sizeof(size_t));
    if (!ranked) return -2;
    fa_fmea_rank_by_rpn(config, ranked);
    int total_rpn = 0;
    for (size_t i = 0; i < config->n_items; i++) total_rpn += config->items[i].rpn;
    if (total_rpn == 0) { free(ranked); return -3; }
    int cum = 0;
    size_t n = (n_top < config->n_items) ? n_top : config->n_items;
    for (size_t i = 0; i < n; i++) {
        top_items[i] = ranked[i];
        cum += config->items[ranked[i]].rpn;
        cumulative_rpn_pct[i] = 100.0 * (double)cum / (double)total_rpn;
    }
    free(ranked);
    return 0;
}

int fa_fmea_set_action(fa_fmea_item_t *item, int new_severity,
                        int new_occurrence, int new_detection)
{
    if (!item) return -1;
    item->action_severity = new_severity;
    item->action_occurrence = new_occurrence;
    item->action_detection = new_detection;
    item->action_rpn = new_severity * new_occurrence * new_detection;
    return 0;
}

int fa_fmea_action_effectiveness(const fa_fmea_item_t *item, double *rpn_reduction_pct)
{
    if (!item || !rpn_reduction_pct) return -1;
    if (item->rpn == 0) { *rpn_reduction_pct = 0.0; return 0; }
    *rpn_reduction_pct = 100.0 * (1.0 - (double)item->action_rpn / (double)item->rpn);
    return 0;
}

int fa_fmea_rpn_risk_level(int rpn)
{
    if (rpn >= 200) return 3;
    if (rpn >= 100) return 2;
    if (rpn >= 40)  return 1;
    return 0;
}

int fa_fmea_generate_report(const fa_fmea_config_t *config,
                              char *report_buffer, size_t buffer_size)
{
    if (!config || !report_buffer || buffer_size == 0) return -1;
    int pos = snprintf(report_buffer, buffer_size,
        "FMEA Report: %s\nType: %d, Items: %zu\n",
        config->system_name, (int)config->fmea_type, config->n_items);
    pos += snprintf(report_buffer + pos, buffer_size - pos,
        "RPN Threshold: %d, Severity Threshold: %d\n\n",
        config->rpn_threshold, config->severity_threshold);
    for (size_t i = 0; i < config->n_items && (size_t)pos < buffer_size - 120; i++) {
        fa_fmea_item_t *item = &config->items[i];
        pos += snprintf(report_buffer + pos, buffer_size - pos,
            "Item %zu: %s | RPN: %d (S:%d O:%d D:%d)\n",
            item->item_number, item->item_name, item->rpn,
            item->severity_rating, item->occurrence_rating, item->detection_rating);
    }
    return pos;
}

fa_ishikawa_node_t* fa_ishikawa_create(fa_ishikawa_category_t category, const char *desc)
{
    fa_ishikawa_node_t *n = (fa_ishikawa_node_t*)calloc(1, sizeof(fa_ishikawa_node_t));
    if (!n) return NULL;
    n->category = category;
    if (desc) strncpy(n->description, desc, sizeof(n->description) - 1);
    n->sub_causes = NULL;
    n->n_sub_causes = 0;
    return n;
}

int fa_ishikawa_add_subcause(fa_ishikawa_node_t *parent, fa_ishikawa_category_t cat,
                              const char *desc, double likelihood)
{
    if (!parent || !desc) return -1;
    fa_ishikawa_node_t *child = fa_ishikawa_create(cat, desc);
    if (!child) return -2;
    child->likelihood = likelihood;
    struct fa_ishikawa_node **ns = (struct fa_ishikawa_node**)realloc(
        parent->sub_causes, (parent->n_sub_causes + 1) * sizeof(struct fa_ishikawa_node*));
    if (!ns) { free(child); return -3; }
    parent->sub_causes = ns;
    parent->sub_causes[parent->n_sub_causes] = child;
    parent->n_sub_causes++;
    return 0;
}

void fa_ishikawa_free(fa_ishikawa_node_t *root)
{
    if (!root) return;
    for (size_t i = 0; i < root->n_sub_causes; i++)
        fa_ishikawa_free(root->sub_causes[i]);
    free(root->sub_causes);
    free(root);
}

int fa_ishikawa_find_root_causes(fa_ishikawa_node_t *root,
    fa_ishikawa_node_t **root_causes, size_t *n_rc, double threshold)
{
    if (!root || !root_causes || !n_rc) return -1;
    *n_rc = 0;
    if (root->n_sub_causes == 0 && root->likelihood >= threshold) {
        root_causes[0] = root;
        *n_rc = 1;
        root->is_root_cause = 1;
    }
    for (size_t i = 0; i < root->n_sub_causes; i++) {
        size_t sn = 0;
        fa_ishikawa_find_root_causes(root->sub_causes[i],
            root_causes + *n_rc, &sn, threshold);
        *n_rc += sn;
    }
    return 0;
}
