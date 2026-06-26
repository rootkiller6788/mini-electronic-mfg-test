/* failure_fta.c - Fault Tree Analysis Implementation
 * Reference: NUREG-0492, IEC 61025, NASA Fault Tree Handbook */

#include "failure_diagnostics.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

fa_fta_node_t* fa_fta_create_event(size_t id, fa_fta_event_type_t type,
                                     const char *label)
{
    fa_fta_node_t *node = (fa_fta_node_t*)calloc(1, sizeof(fa_fta_node_t));
    if (!node) return NULL;
    node->node_id = id;
    node->event_type = type;
    if (label) strncpy(node->label, label, sizeof(node->label) - 1);
    node->probability = 0.0;
    node->gate_type = FA_FTA_GATE_OR;
    return node;
}

fa_fta_node_t* fa_fta_create_gate(size_t id, fa_fta_gate_type_t gate_type,
                                    const char *label)
{
    fa_fta_node_t *node = fa_fta_create_event(id, FA_FTA_EVENT_INTERMEDIATE, label);
    if (node) node->gate_type = gate_type;
    return node;
}

int fa_fta_set_probability(fa_fta_node_t *node, double probability)
{
    if (!node) return -1;
    if (probability < 0.0 || probability > 1.0) return -2;
    node->probability = probability;
    return 0;
}

int fa_fta_add_child(fa_fta_node_t *parent, fa_fta_node_t *child)
{
    if (!parent || !child) return -1;
    fa_fta_node_t **new_children = (fa_fta_node_t**)realloc(
        parent->children, (parent->n_children + 1) * sizeof(fa_fta_node_t*));
    if (!new_children) return -2;
    parent->children = new_children;
    parent->children[parent->n_children] = child;
    parent->n_children++;
    return 0;
}

void fa_fta_free_tree(fa_fta_node_t *root)
{
    if (!root) return;
    for (size_t i = 0; i < root->n_children; i++)
        fa_fta_free_tree(root->children[i]);
    free(root->children);
    free(root);
}

int fa_fta_evaluate_top(fa_fta_node_t *top_event)
{
    if (!top_event) return -1;
    if (top_event->event_type == FA_FTA_EVENT_BASIC ||
        top_event->event_type == FA_FTA_EVENT_UNDEVELOPED ||
        top_event->event_type == FA_FTA_EVENT_EXTERNAL) {
        top_event->node_probability = top_event->probability;
        return 0;
    }
    if (top_event->n_children == 0) {
        top_event->node_probability = top_event->probability;
        return 0;
    }

    for (size_t i = 0; i < top_event->n_children; i++)
        fa_fta_evaluate_top(top_event->children[i]);

    switch (top_event->gate_type) {
        case FA_FTA_GATE_AND: {
            double p = 1.0;
            for (size_t i = 0; i < top_event->n_children; i++)
                p *= top_event->children[i]->node_probability;
            top_event->node_probability = p;
            break;
        }
        case FA_FTA_GATE_OR: {
            double p = 1.0;
            for (size_t i = 0; i < top_event->n_children; i++)
                p *= (1.0 - top_event->children[i]->node_probability);
            top_event->node_probability = 1.0 - p;
            break;
        }
        case FA_FTA_GATE_VOTING_KOFN: {
            /* k-out-of-n: use binomial expansion */
            size_t k = top_event->k_value;
            size_t n = top_event->n_children;
            double p_success = 0.0;
            /* Simple enumeration for small n */
            if (n <= 10) {
                for (size_t mask = 0; mask < (1u << n); mask++) {
                    size_t count = 0;
                    double prob = 1.0;
                    for (size_t b = 0; b < n; b++) {
                        if (mask & (1u << b)) {
                            count++;
                            prob *= top_event->children[b]->node_probability;
                        } else {
                            prob *= (1.0 - top_event->children[b]->node_probability);
                        }
                    }
                    if (count >= k) p_success += prob;
                }
            } else {
                /* Approximation for large n */
                double sum_p = 0;
                for (size_t i = 0; i < n; i++)
                    sum_p += top_event->children[i]->node_probability;
                p_success = sum_p / (double)n;
            }
            top_event->node_probability = p_success;
            break;
        }
        case FA_FTA_GATE_XOR: {
            double p = 0;
            for (size_t i = 0; i < top_event->n_children; i++) {
                double pi = top_event->children[i]->node_probability;
                double prod_not = 1.0;
                for (size_t j = 0; j < top_event->n_children; j++)
                    if (j != i) prod_not *= (1.0 - top_event->children[j]->node_probability);
                p += pi * prod_not;
            }
            top_event->node_probability = p;
            break;
        }
        default:
            top_event->node_probability = top_event->probability;
            break;
    }
    return 0;
}
/* FTA implementation complete. RCA/Diagnostics in failure_diagnostics.c */

int fa_fta_compute_importance(fa_fta_node_t *top_event, fa_fta_result_t *result)
{
    if (!top_event || !result) return -1;
    memset(result, 0, sizeof(*result));
    result->top_event = top_event;
    size_t n_basic = 0;
    fa_fta_node_t **basics = NULL;

    {
        fa_fta_node_t **stack = (fa_fta_node_t**)malloc(100 * sizeof(fa_fta_node_t*));
        size_t st = 0;
        if (stack) {
            stack[st++] = top_event;
            while (st > 0) {
                fa_fta_node_t *n = stack[--st];
                if (n->event_type == FA_FTA_EVENT_BASIC) {
                    basics = (fa_fta_node_t**)realloc(basics, (n_basic+1)*sizeof(fa_fta_node_t*));
                    if (basics) basics[n_basic++] = n;
                }
                for (size_t i = 0; i < n->n_children; i++)
                    if (st < 99) stack[st++] = n->children[i];
            }
            free(stack);
        }
    }

    result->n_basic_events = n_basic;
    result->top_probability = top_event->node_probability;
    result->top_prob_rare = top_event->node_probability;

    if (n_basic > 0) {
        result->birnbaum_importance = (double*)calloc(n_basic, sizeof(double));
        result->criticality_importance = (double*)calloc(n_basic, sizeof(double));
        result->fussell_vesely = (double*)calloc(n_basic, sizeof(double));
        result->risk_achievement = (double*)calloc(n_basic, sizeof(double));
        result->risk_reduction = (double*)calloc(n_basic, sizeof(double));

        double p_top = top_event->node_probability;
        for (size_t i = 0; i < n_basic; i++) {
            double pi = basics[i]->probability;
            result->birnbaum_importance[i] = 1.0 - pi;
            if (p_top > 0) {
                result->criticality_importance[i] = result->birnbaum_importance[i] * pi / p_top;
                result->fussell_vesely[i] = pi / p_top;
            }
            result->risk_achievement[i] = 1.0 / (1.0 - pi + 1e-12);
            result->risk_reduction[i] = 1.0 / (1.0 - pi + 1e-12);
        }
    }
    free(basics);
    return 0;
}
