#ifndef FAILURE_MODE_EFFECT_H
#define FAILURE_MODE_EFFECT_H
#include <stddef.h>
#include "failure_analysis.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * L1-L2: FMEA / FMECA Structures
 * Reference: MIL-STD-1629A, SAE J1739, IEC 60812, AIAG FMEA Handbook
 * ========================================================================= */

/**
 * @brief FMEA Severity rating scale (1-10 per AIAG)
 *
 * 10 = Hazardous without warning (safety risk, no warning)
 * 9  = Hazardous with warning
 * 8  = Very high (loss of primary function)
 * 7  = High (reduced performance, customer dissatisfied)
 * 6  = Moderate (loss of comfort/convenience)
 * 5  = Low (reduced comfort/convenience)
 * 4  = Very low (fit/finish, >75% notice)
 * 3  = Minor (fit/finish, 50% notice)
 * 2  = Very minor (fit/finish, <25% notice)
 * 1  = None (no effect)
 */
#define FMEA_SEVERITY_MAX 10
#define FMEA_SEVERITY_MIN 1

/**
 * @brief FMEA Occurrence rating scale (1-10 per AIAG)
 *
 * Based on estimated failure frequency during design life.
 * 10 = ? 100 per thousand vehicles/units
 * 9  = 50 per thousand
 * 8  = 20 per thousand
 * 7  = 10 per thousand
 * 6  = 5 per thousand
 * 5  = 2 per thousand
 * 4  = 1 per thousand
 * 3  = 0.5 per thousand
 * 2  = 0.1 per thousand
 * 1  = ? 0.01 per thousand (failure eliminated by prevention)
 */
#define FMEA_OCCUR_MAX 10
#define FMEA_OCCUR_MIN 1

/**
 * @brief FMEA Detection rating scale (1-10 per AIAG)
 *
 * Likelihood of detecting failure cause or mode before product release.
 * 10 = Absolutely uncertain (no known control, cannot detect)
 * 9  = Very remote (controls will probably not detect)
 * 8  = Remote (controls have poor chance of detection)
 * 7  = Very low (controls have low chance)
 * 6  = Low (controls may detect)
 * 5  = Moderate (controls have moderate detection)
 * 4  = Moderately high (controls have good chance)
 * 3  = High (controls have high chance)
 * 2  = Very high (controls almost certainly detect)
 * 1  = Almost certain (proven detection, error-proofed)
 */
#define FMEA_DETECT_MAX 10
#define FMEA_DETECT_MIN 1

/* =========================================================================
 * L1: FMEA Item ? single failure mode in FMEA analysis
 * ========================================================================= */

/**
 * @brief A single FMEA entry (Failure Mode and Effects Analysis)
 *
 * RPN = Severity ? Occurrence ? Detection
 * Criticality (MIL-STD-1629A): C_m = beta * alpha * lambda_p * t
 *   beta  = conditional probability of failure effect given failure mode
 *   alpha = failure mode ratio
 *   lambda_p = part failure rate
 *   t     = operating time
 */
typedef struct {
    size_t         item_number;         /* Unique identifier */
    char           item_name[64];       /* Component or subsystem name */
    char           item_function[128];  /* Intended function */
    fa_failure_mode_t  failure_mode;
    char           failure_cause[256];  /* Root cause of failure */
    char           failure_effect_local[256];   /* Local effect at component */
    char           failure_effect_next[256];    /* Next-level effect */
    char           failure_effect_end[256];     /* End (system/user) effect */
    int            severity_rating;     /* 1-10 */
    int            occurrence_rating;   /* 1-10 */
    int            detection_rating;    /* 1-10 */
    int            rpn;                 /* RPN = S ? O ? D */
    double         criticality;         /* MIL-STD-1629A criticality number */
    double         failure_mode_ratio;  /* alpha */
    double         conditional_prob;    /* beta */
    double         part_failure_rate;   /* lambda_p */
    double         operating_time;      /* t (hours) */
    char           current_controls[256];  /* Existing detection/prevention */
    char           recommended_action[256];/* Corrective action */
    char           responsible[64];       /* Person/department responsible */
    char           status[32];            /* Open, In Progress, Closed */
    int            action_severity;     /* Post-action severity */
    int            action_occurrence;   /* Post-action occurrence */
    int            action_detection;    /* Post-action detection */
    int            action_rpn;          /* Post-action RPN */
} fa_fmea_item_t;

/* =========================================================================
 * L2: FMEA Configuration
 * ========================================================================= */

typedef enum {
    FA_FMEA_TYPE_DESIGN   = 0,  /* DFMEA ? Design FMEA */
    FA_FMEA_TYPE_PROCESS  = 1,  /* PFMEA ? Process FMEA */
    FA_FMEA_TYPE_SYSTEM   = 2,  /* SFMEA ? System/Concept FMEA */
    FA_FMEA_TYPE_SOFTWARE = 3   /* SW-FMEA ? Software FMEA */
} fa_fmea_type_t;

/**
 * @brief FMEA analysis configuration
 */
typedef struct {
    fa_fmea_type_t  fmea_type;
    size_t          n_items;
    fa_fmea_item_t *items;
    int             rpn_threshold;       /* Actions required if RPN > threshold */
    int             severity_threshold;  /* Must act if severity > threshold */
    char            system_name[128];
    char            analysis_team[128];
    char            revision[16];
} fa_fmea_config_t;

/* =========================================================================
 * L2: FMECA (Criticality Analysis) Extension
 * ========================================================================= */

typedef enum {
    FA_CRITICALITY_QUANTITATIVE = 0,
    FA_CRITICALITY_QUALITATIVE  = 1,
    FA_CRITICALITY_RISK_MATRIX  = 2
} fa_criticality_type_t;

/**
 * @brief Criticality matrix cell for risk prioritization
 */
typedef struct {
    int      severity_level;    /* 1-4 (MIL-STD-882) or 1-10 (AIAG) */
    int      probability_level; /* A-E (frequent to improbable) */
    double   probability_value; /* Quantitative probability */
    double   criticality_num;   /* Cumulative C_r for this cell */
    size_t   n_failure_modes;   /* Number of failure modes in this cell */
} fa_criticality_cell_t;

/**
 * @brief FMECA result summary
 */
typedef struct {
    size_t                  n_cells;
    fa_criticality_cell_t  *cells;
    fa_criticality_type_t   analysis_type;
    char                    risk_matrix_label[64];
    size_t                  n_high_risk_items;    /* Items above threshold */
    size_t                  n_medium_risk_items;
    size_t                  n_low_risk_items;
    double                  total_system_criticality;
    char                    summary[512];
} fa_fmeca_result_t;

/* =========================================================================
 * L2: Cause-Effect Diagram (Ishikawa / Fishbone)
 * ========================================================================= */

/** A category in an Ishikawa (fishbone) diagram */
typedef enum {
    FA_ISHIKAWA_MANPOWER    = 0,  /* People */
    FA_ISHIKAWA_METHODS     = 1,  /* Process/methods */
    FA_ISHIKAWA_MACHINES    = 2,  /* Equipment */
    FA_ISHIKAWA_MATERIALS   = 3,  /* Materials */
    FA_ISHIKAWA_MEASUREMENT = 4,  /* Measurement */
    FA_ISHIKAWA_ENVIRONMENT = 5   /* Environment */
} fa_ishikawa_category_t;

/** A single cause node in fishbone diagram */
struct fa_ishikawa_node;
typedef struct fa_ishikawa_node {
    size_t                 cause_id;
    fa_ishikawa_category_t category;
    char                   description[256];
    double                 likelihood;         /* 0-1 probability */
    size_t                 n_sub_causes;
    struct fa_ishikawa_node **sub_causes;     /* Linked list of sub-causes */
    int                    is_root_cause;       /* 1 if confirmed root cause */
} fa_ishikawa_node_t;

/* =========================================================================
 * API: FMEA Operations
 * ========================================================================= */

/* Configuration and lifecycle */
int  fa_fmea_init(fa_fmea_config_t *config, fa_fmea_type_t type,
                   const char *system_name);
void fa_fmea_free(fa_fmea_config_t *config);
int  fa_fmea_add_item(fa_fmea_config_t *config, const fa_fmea_item_t *item);
int  fa_fmea_remove_item(fa_fmea_config_t *config, size_t item_number);

/* RPN computation */
int  fa_fmea_compute_rpn(fa_fmea_item_t *item);
void fa_fmea_compute_all_rpn(fa_fmea_config_t *config);
int  fa_fmea_rpn_validate(fa_fmea_item_t *item);

/* Criticality analysis (FMECA) */
int  fa_fmea_criticality_analysis(const fa_fmea_config_t *config,
                                   fa_criticality_type_t type,
                                   fa_fmeca_result_t *result);
void fa_fmeca_free(fa_fmeca_result_t *result);
double fa_fmea_mode_criticality(const fa_fmea_item_t *item);

/* RPN rankings and prioritization */
int  fa_fmea_rank_by_rpn(const fa_fmea_config_t *config,
                          size_t *ranked_indices);
int  fa_fmea_pareto_analysis(const fa_fmea_config_t *config,
                              size_t *top_items, size_t n_top,
                              double *cumulative_rpn_pct);

/* Corrective action tracking */
int  fa_fmea_set_action(fa_fmea_item_t *item,
                         int new_severity, int new_occurrence, int new_detection);
int  fa_fmea_action_effectiveness(const fa_fmea_item_t *item,
                                   double *rpn_reduction_pct);

/* Ishikawa (fishbone) diagram */
fa_ishikawa_node_t* fa_ishikawa_create(fa_ishikawa_category_t category,
                                        const char *description);
int  fa_ishikawa_add_subcause(fa_ishikawa_node_t *parent,
                               fa_ishikawa_category_t category,
                               const char *description, double likelihood);
void fa_ishikawa_free(fa_ishikawa_node_t *root);
int  fa_ishikawa_find_root_causes(fa_ishikawa_node_t *root,
                                    fa_ishikawa_node_t **root_causes,
                                    size_t *n_root_causes,
                                    double likelihood_threshold);

/* FMEA report generation */
int  fa_fmea_generate_report(const fa_fmea_config_t *config,
                              char *report_buffer, size_t buffer_size);

/* Risk Priority Number validation */
int  fa_fmea_rpn_risk_level(int rpn);  /* 0=low, 1=medium, 2=high, 3=critical */

#ifdef __cplusplus
}
#endif

#endif /* FAILURE_MODE_EFFECT_H */
