#ifndef FAILURE_DIAGNOSTICS_H
#define FAILURE_DIAGNOSTICS_H
#include <stddef.h>
#include "failure_analysis.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * L2-L5: Fault Tree Analysis (FTA) and Root Cause Diagnostics
 * Reference: NUREG-0492, IEC 61025, NASA Fault Tree Handbook (Vesely et al.)
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * FTA Gate Types
 * ------------------------------------------------------------------------- */

/** Logic gate types in a fault tree */
typedef enum {
    FA_FTA_GATE_AND             = 0,  /* All inputs must occur */
    FA_FTA_GATE_OR              = 1,  /* Any input triggers */
    FA_FTA_GATE_VOTING_KOFN     = 2,  /* K out of N inputs must occur */
    FA_FTA_GATE_INHIBIT         = 3,  /* Input + condition must hold */
    FA_FTA_GATE_PRIORITY_AND    = 4,  /* Inputs in specified sequence */
    FA_FTA_GATE_XOR             = 5,  /* Exactly one input */
    FA_FTA_GATE_NOT             = 6   /* Negation (rare in FTA) */
} fa_fta_gate_type_t;

/** Event types in a fault tree */
typedef enum {
    FA_FTA_EVENT_TOP            = 0,  /* TOP event (system failure) */
    FA_FTA_EVENT_INTERMEDIATE   = 1,  /* Intermediate event */
    FA_FTA_EVENT_BASIC          = 2,  /* Basic event (leaf, has probability) */
    FA_FTA_EVENT_UNDEVELOPED    = 3,  /* Not developed further */
    FA_FTA_EVENT_EXTERNAL       = 4,  /* External/house event */
    FA_FTA_EVENT_CONDITIONING   = 5   /* Conditioning event (INHIBIT gate) */
} fa_fta_event_type_t;

/* =========================================================================
 * FTA Structures
 * ========================================================================= */

/**
 * @brief A node in the fault tree
 *
 * Fault tree is a directed acyclic graph where:
 * - Internal nodes are logic gates
 * - Leaf nodes are basic events with associated probabilities
 * - The root is the TOP event
 */
typedef struct fa_fta_node_t {
    size_t                 node_id;
    char                   label[128];          /* Event description */
    fa_fta_event_type_t    event_type;
    double                 probability;          /* For basic events: P(failure) */
    double                 unavailability;       /* For basic events: Q(t) */
    double                 failure_rate;         /* Lambda for basic events */
    fa_fta_gate_type_t     gate_type;           /* For intermediate nodes */
    size_t                 k_value;              /* k for k-out-of-n gate */
    size_t                 n_children;
    struct fa_fta_node_t **children;
    /* Computed attributes after evaluation */
    double                 node_probability;     /* Computed P(node) */
    int                    is_minimal_cut;       /* 1 if in MCS */
} fa_fta_node_t;

/**
 * @brief A minimal cut set (MCS)
 *
 * A minimal cut set is the smallest combination of basic events
 * whose simultaneous occurrence causes the TOP event.
 */
typedef struct {
    size_t   cut_set_id;
    size_t   n_events;
    size_t  *event_node_ids;      /* IDs of basic events in this cut set */
    double   mcs_probability;     /* Product of probabilities (rare event approx) */
    int      order;               /* Number of events in MCS = cut set order */
} fa_mcs_t;

/**
 * @brief FTA result with importance measures
 */
typedef struct {
    fa_fta_node_t *top_event;    /* Root of fault tree */
    size_t          n_basic_events;
    size_t          n_minimal_cut_sets;
    fa_mcs_t       *cut_sets;    /* Array of minimal cut sets */
    double          top_probability;       /* Exact TOP event probability */
    double          top_prob_rare;         /* Rare event approximation */
    double          top_unavailability;    /* TOP unavailability Q(t) */
    /* Importance measures for each basic event */
    double         *birnbaum_importance;   /* I_B = dP_TOP/dp_i */
    double         *criticality_importance;/* I_C = I_B * p_i / P_TOP */
    double         *fussell_vesely;        /* FV = P(MCS with i) / P_TOP */
    double         *risk_achievement;      /* RAW = P_TOP(p_i=1) / P_TOP */
    double         *risk_reduction;        /* RRW = P_TOP / P_TOP(p_i=0) */
} fa_fta_result_t;

/* =========================================================================
 * L5: Event Tree Analysis (ETA)
 * ========================================================================= */

/**
 * @brief Event tree node ? a branching point
 */
typedef struct fa_eta_node_t {
    size_t              node_id;
    char                label[128];
    double              success_probability;
    double              failure_probability;
    struct fa_eta_node_t *success_branch;
    struct fa_eta_node_t *failure_branch;
    int                 is_terminal;
    char                consequence[256];    /* Final outcome description */
    double              path_probability;    /* Product along path */
} fa_eta_node_t;

/**
 * @brief Event tree analysis result
 */
typedef struct {
    fa_eta_node_t *root;
    size_t         n_paths;
    size_t         n_terminal_outcomes;
    double        *outcome_probabilities;
    char          **outcome_descriptions;
} fa_eta_result_t;

/* =========================================================================
 * L2-L5: Root Cause Analysis (RCA) Structures
 * ========================================================================= */

/** A node in the root cause decision / diagnostic tree */
struct fa_rca_node;
typedef struct fa_rca_node {
    size_t              node_id;
    char                question[256];       /* Diagnostic question or observation */
    char                yes_action[128];     /* Action if answer is yes */
    char                no_action[128];      /* Action if answer is no */
    fa_failure_mechanism_t confirmed_mechanism; /* Final diagnosis if leaf */
    double              confidence;           /* Diagnostic confidence (0-1) */
    struct fa_rca_node *yes_child;
    struct fa_rca_node *no_child;
    int                 is_leaf;
    char                recommendation[256];  /* Corrective action if leaf */
} fa_rca_node_t;

/* =========================================================================
 * API: Fault Tree Analysis
 * ========================================================================= */

/* Tree construction and lifecycle */
fa_fta_node_t* fa_fta_create_event(size_t id, fa_fta_event_type_t type,
                                     const char *label);
fa_fta_node_t* fa_fta_create_gate(size_t id, fa_fta_gate_type_t gate_type,
                                    const char *label);
int  fa_fta_set_probability(fa_fta_node_t *node, double probability);
int  fa_fta_add_child(fa_fta_node_t *parent, fa_fta_node_t *child);
void fa_fta_free_tree(fa_fta_node_t *root);

/* Tree evaluation */
int  fa_fta_evaluate_top(fa_fta_node_t *top_event);
int  fa_fta_find_minimal_cut_sets(fa_fta_node_t *top_event,
                                    fa_mcs_t **cut_sets, size_t *n_cut_sets);
int  fa_fta_cut_set_probability(fa_mcs_t *mcs, const fa_fta_node_t *top_event);
void fa_fta_free_cut_sets(fa_mcs_t *cut_sets, size_t n_cut_sets);

/* Importance measures */
int  fa_fta_compute_importance(fa_fta_node_t *top_event,
                                 fa_fta_result_t *result);
int  fa_fta_birnbaum_importance(fa_fta_node_t *top_event,
                                  fa_fta_node_t *basic_event,
                                  double *importance);
int  fa_fta_criticality_importance(fa_fta_node_t *top_event,
                                     fa_fta_node_t *basic_event,
                                     double *importance);

/* Boolean reduction (by Shannon decomposition or BDD) */
int  fa_fta_boolean_reduction(fa_fta_node_t **top_event);

/* FTA report */
int  fa_fta_generate_report(const fa_fta_node_t *top_event,
                              const fa_mcs_t *cut_sets, size_t n_cut_sets,
                              char *report_buffer, size_t buffer_size);

/* =========================================================================
 * API: Event Tree Analysis
 * ========================================================================= */

fa_eta_node_t* fa_eta_create_node(size_t id, const char *label,
                                    double success_prob);
int  fa_eta_add_branches(fa_eta_node_t *parent,
                           fa_eta_node_t *success_child,
                           fa_eta_node_t *failure_child);
int  fa_eta_evaluate(fa_eta_node_t *root, fa_eta_result_t *result);
void fa_eta_free(fa_eta_node_t *root);
void fa_eta_free_result(fa_eta_result_t *result);
double fa_eta_expected_consequence(const fa_eta_result_t *result,
                                     const double *consequence_weights);

/* =========================================================================
 * API: Root Cause Analysis
 * ========================================================================= */

/* Diagnostic tree */
fa_rca_node_t* fa_rca_create_node(size_t id, const char *question,
                                    const char *yes_action, const char *no_action);
int  fa_rca_add_branches(fa_rca_node_t *parent,
                           fa_rca_node_t *yes_child, fa_rca_node_t *no_child);
int  fa_rca_set_leaf_diagnosis(fa_rca_node_t *leaf,
                                 fa_failure_mechanism_t mechanism,
                                 double confidence,
                                 const char *recommendation);
fa_failure_mechanism_t fa_rca_diagnose(const fa_rca_node_t *root,
                                         const int *observations,
                                         size_t n_observations,
                                         double *confidence_out);
void fa_rca_free(fa_rca_node_t *root);

/* 5-Why analysis */
int  fa_five_why_analysis(fa_failure_mechanism_t mechanism,
                           const char *observed_failure,
                           char *why_chain[5], size_t *n_levels);

/* =========================================================================
 * API: Bayesian Failure Diagnostic Network (L8 advanced)
 * ========================================================================= */

/**
 * @brief Naive Bayes diagnostic classifier for failure mechanism
 * Given observed symptoms (failure modes, test results), estimate
 * posterior probability of each potential mechanism.
 */
int  fa_bayesian_diagnosis(const fa_failure_record_t *records, size_t n_records,
                             const int *observed_symptoms, size_t n_symptoms,
                             fa_failure_mechanism_t *top_mechanism,
                             double *top_probability,
                             double *all_probabilities);

#ifdef __cplusplus
}
#endif

#endif /* FAILURE_DIAGNOSTICS_H */
