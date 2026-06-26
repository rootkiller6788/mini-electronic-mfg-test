/**
 * rbd.h — Reliability Block Diagrams (RBD)
 *
 * Covers L2 (Core Concepts: series/parallel/k-out-of-n reliability),
 * L5 (Algorithms: RBD reduction, minimal cut sets), L7 (Applications:
 * system reliability prediction per MIL-HDBK-217).
 *
 * An RBD models system reliability from component reliabilities
 * using logical (not physical) connections.
 *
 * References:
 *   - Rausand & Høyland, "System Reliability Theory" (2004)
 *   - MIL-HDBK-338B, "Electronic Reliability Design Handbook"
 *   - Kuo & Zuo, "Optimal Reliability Modeling" (2003)
 */

#ifndef RBD_H
#define RBD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ─── L2: RBD Configuration Types ───────────────────────────────────── */

/** RBD block configuration types */
typedef enum {
    RBD_SERIES = 0,        /* All must work: R_sys = Π R_i */
    RBD_PARALLEL,          /* At least one works: R_sys = 1 - Π (1-R_i) */
    RBD_K_OF_N,            /* At least k of n work */
    RBD_STANDBY,           /* Cold/warm standby redundancy */
    RBD_BRIDGE,            /* Bridge network (non-series-parallel) */
    RBD_CONFIG_COUNT
} rbd_config_t;

/** A single block in an RBD */
typedef struct {
    const char *name;          /* Component identifier */
    double reliability;         /* Component reliability R_i ∈ [0,1] */
    double failure_rate;        /* Component failure rate λ_i [failures/hour] */
    rbd_config_t sub_config;    /* Sub-configuration (RBD_CONFIG_COUNT if leaf) */
    size_t n_sub_blocks;        /* Number of sub-blocks (0 if leaf) */
    size_t k_required;          /* k for k-of-n (0 otherwise) */
} rbd_block_t;

/** Reliability block diagram system */
typedef struct {
    const char *system_name;   /* System identifier */
    rbd_config_t root_config;   /* Top-level configuration */
    rbd_block_t *blocks;        /* Array of blocks */
    size_t n_blocks;            /* Number of blocks */
    double computed_reliability;/* Overall system reliability */
    double computed_mttf;       /* Overall system MTTF [hours] */
} rbd_system_t;

/** Minimal cut set representation */
typedef struct {
    size_t *component_indices;  /* Indices of components in this cut set */
    size_t order;               /* Number of components in cut set */
    double probability;          /* Probability of cut set occurrence */
} minimal_cut_set_t;

/** RBD analysis results */
typedef struct {
    double system_reliability;           /* Overall R_sys */
    double system_unreliability;         /* F_sys = 1 - R_sys */
    double system_mttf;                  /* System MTTF (if components exponential) */
    minimal_cut_set_t *cut_sets;         /* Dominant minimal cut sets */
    size_t n_cut_sets;                   /* Number of cut sets found */
    size_t *importance_birnbaum;         /* Birnbaum importance (indices into blocks) */
    double *importance_values;           /* Birnbaum importance values */
    size_t n_importances;                /* Number of importance values */
} rbd_analysis_t;

/* ─── L5: RBD Analysis Functions ────────────────────────────────────── */

/**
 * Compute reliability of a series configuration.
 *
 * R_series = Π_{i=1}^n R_i
 *
 * System fails if ANY component fails.
 *
 * @param reliabilities  Array of component reliabilities R_i ∈ [0,1]
 * @param n              Number of components
 * @return               System reliability in [0,1]
 *
 * Complexity: O(n)
 */
double rbd_series_reliability(const double *reliabilities, size_t n);

/**
 * Compute reliability of a parallel (active redundancy) configuration.
 *
 * R_parallel = 1 - Π_{i=1}^n (1 - R_i)
 *
 * System fails only if ALL components fail.
 *
 * @param reliabilities  Array of component reliabilities
 * @param n              Number of components
 * @return               System reliability in [0,1]
 *
 * Complexity: O(n)
 */
double rbd_parallel_reliability(const double *reliabilities, size_t n);

/**
 * Compute reliability of a k-out-of-n:G configuration.
 *
 * System works if at least k of n components work.
 *
 * For identical components:
 *   R_{k/n} = Σ_{i=k}^n C(n,i) · R^i · (1-R)^{n-i}
 *
 * For non-identical components, uses recursive algorithm
 * (Barlow-Heidtmann).
 *
 * @param reliabilities  Array of component reliabilities
 * @param n              Total number of components
 * @param k              Minimum number required to work
 * @return               System reliability in [0,1]
 *
 * Reference: Barlow & Heidtmann (1984), "Computing k-out-of-n
 *            system reliability." IEEE Trans. Reliability.
 * Complexity: O(n²) worst case
 */
double rbd_k_of_n_reliability(const double *reliabilities, size_t n, size_t k);

/**
 * Compute reliability of a cold standby configuration.
 *
 * With n identical components, one active, n-1 cold standby,
 * and perfect switching:
 *
 *   R_standby = Σ_{i=0}^{n-1} (λt)^i/i! · exp(-λt)
 *
 * This is the Poisson partial sum representing the probability
 * that fewer than n failures occur in time t.
 *
 * @param lambda       Component failure rate [failures/hour]
 * @param t            Mission time [hours]
 * @param n_standby    Total number of components (1 active + n-1 standby)
 * @return             System reliability in [0,1]
 *
 * Complexity: O(n)
 */
double rbd_cold_standby_reliability(double lambda, double t, size_t n_standby);

/**
 * Compute full RBD system reliability recursively.
 *
 * Handles nested configurations: series, parallel, k-of-n.
 *
 * @param system  RBD system description
 * @return        System reliability in [0,1]
 *
 * Complexity: O(N·depth) where N is total component count
 */
double rbd_system_reliability(const rbd_system_t *system);

/**
 * Compute system MTTF from component exponential failure rates.
 *
 * For series: MTTF_sys = 1 / Σ λ_i
 * For parallel (2 comp.): MTTF_sys = 1/λ₁ + 1/λ₂ - 1/(λ₁+λ₂)
 *
 * @param system  RBD system with component failure rates
 * @return        System MTTF [hours]
 *
 * Complexity: O(n) for series, O(2ⁿ) worst case for complex
 */
double rbd_system_mttf(const rbd_system_t *system);

/**
 * Find minimal cut sets using the algorithm of Jensen & Bellmore.
 *
 * A cut set is a set of components whose failure causes system failure.
 * A minimal cut set is a cut set with no proper subset that is also a cut set.
 *
 * Results are ordered by increasing probability.
 *
 * @param system      RBD system
 * @param max_order   Maximum cut set order to search for
 * @param n_cut_sets  [out] Number of minimal cut sets found
 * @param cut_sets    [out] Array of minimal cut sets (caller frees)
 * @return            0 on success, -1 on memory error
 *
 * Reference: Jensen & Bellmore (1969), "An algorithm to determine
 *            the reliability of a complex system."
 * Complexity: O(2^m) worst case where m is number of components
 */
int rbd_minimal_cut_sets(const rbd_system_t *system, size_t max_order,
                          size_t *n_cut_sets, minimal_cut_set_t **cut_sets);

/**
 * Compute Birnbaum importance for each component.
 *
 * I_B(i) = ∂R_sys/∂R_i
 *
 * This measures how much system reliability changes with component i's
 * reliability. Used to prioritize reliability improvement efforts.
 *
 * For series: I_B(i) = Π_{j≠i} R_j
 * For parallel: I_B(i) = Π_{j≠i} (1-R_j)
 *
 * @param system        RBD system
 * @param n_importances [out] Number of importances computed
 * @param values        [out] Array of Birnbaum importance values (caller frees)
 * @param indices       [out] Component indices corresponding to values (caller frees)
 * @return              0 on success
 *
 * Reference: Birnbaum (1969), "On the importance of different
 *            components in a multicomponent system."
 * Complexity: O(n) per configuration
 */
int rbd_birnbaum_importance(const rbd_system_t *system,
                             size_t *n_importances,
                             double **values, size_t **indices);

/**
 * Run complete RBD analysis.
 *
 * Computes system reliability, MTTF, minimal cut sets, and
 * Birnbaum importance measures in one call.
 *
 * @param system    RBD system with component data
 * @param analysis  [out] Complete analysis results
 * @return          0 on success, -1 on error
 */
int rbd_analyze(const rbd_system_t *system, rbd_analysis_t *analysis);

/**
 * Free resources allocated by rbd_analysis_t.
 *
 * @param analysis  Analysis to free
 */
void rbd_analysis_free(rbd_analysis_t *analysis);

/* ─── L7: Application Helpers ────────────────────────────────────────── */

/**
 * Compute component reliability from field return data.
 *
 * R_i(t) = 1 - (returns_i / shipped_i) corrected for time t.
 *
 * Uses exponential assumption for time correction.
 *
 * @param shipped      Number of units shipped
 * @param returns      Number of field returns
 * @param field_time   Average field operating time [hours]
 * @param mission_time Target mission time [hours]
 * @param reliability  [out] Estimated component reliability
 * @return             0 on success
 *
 * Application: Automotive ECU field reliability tracking (ISO 26262 context).
 */
int rbd_field_reliability_estimate(size_t shipped, size_t returns,
                                    double field_time, double mission_time,
                                    double *reliability);

/**
 * Compute redundancy allocation: find optimal number of parallel components
 * given reliability target and component cost.
 *
 * Uses incremental reliability-per-cost heuristic.
 *
 * @param target_reliability  Required system reliability
 * @param component_reliability Single component reliability
 * @param component_cost      Cost per component
 * @param n_optimal           [out] Optimal number of parallel components
 * @param total_cost          [out] Total cost
 * @return                    0 on success
 */
int rbd_redundancy_optimization(double target_reliability,
                                 double component_reliability,
                                 double component_cost,
                                 size_t *n_optimal, double *total_cost);

#ifdef __cplusplus
}
#endif

#endif /* RBD_H */
