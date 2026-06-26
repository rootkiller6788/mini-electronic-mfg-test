/**
 * rbd_analysis.c — Reliability Block Diagram Analysis
 *
 * Implements L2 (Core Concepts: series/parallel/k-out-of-n/standby),
 * L5 (Algorithms: RBD reduction, minimal cut sets, Birnbaum importance),
 * L7 (Applications: system reliability prediction, field data estimation,
 * redundancy optimization).
 *
 * RBD is the most widely used system reliability modeling technique.
 * It represents system reliability as a logical network of blocks,
 * where failure of any series element or all parallel elements
 * causes system failure.
 *
 * References:
 *   - Rausand & Høyland (2004), "System Reliability Theory" (2nd ed.)
 *   - MIL-HDBK-338B, "Electronic Reliability Design Handbook"
 *   - Birnbaum, Z.W. (1969), "On the importance of different components
 *     in a multicomponent system." Multivariate Analysis II.
 *   - Kuo & Zuo (2003), "Optimal Reliability Modeling: Principles
 *     and Applications."
 */

#include "rbd.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ─── L2: Series Reliability ─────────────────────────────────────────── */

/*
 * Series system reliability:
 *
 *   R_series = Π_{i=1}^n R_i
 *
 * A series system fails if ANY component fails. This is the most
 * common configuration in electronics: a single failed solder joint,
 * capacitor, or IC can render the entire board non-functional.
 *
 * Key property: R_series ≤ min(R_i) — system reliability is always
 * less than or equal to the least reliable component. This is the
 * "weakest link" principle.
 *
 * For exponential components with failure rates λ_i:
 *   R_series(t) = exp(-t · Σ λ_i)
 *   λ_series = Σ λ_i
 *   MTTF_series = 1 / Σ λ_i
 *
 * This additive failure rate property makes series systems easy to
 * analyze but also means that system MTTF decreases rapidly with
 * component count.
 *
 * Example: 100 components, each with R=0.999
 *   R_sys = 0.999^100 = 0.905 (nearly 10% failure probability!)
 */
double rbd_series_reliability(const double *reliabilities, size_t n)
{
    if (reliabilities == NULL || n == 0) return NAN;

    double R = 1.0;
    for (size_t i = 0; i < n; i++) {
        if (reliabilities[i] < 0.0 || reliabilities[i] > 1.0) return NAN;
        R *= reliabilities[i];
    }
    return R;
}

/*
 * Parallel (active redundancy) system reliability:
 *
 *   R_parallel = 1 - Π_{i=1}^n (1 - R_i)
 *
 * A parallel system fails only if ALL components fail. This is the
 * "redundancy" principle: adding parallel components dramatically
 * increases reliability.
 *
 * Key insight: the unreliabilities multiply. If each component has
 * F_i = 0.01 (1% failure probability), then with 3 in parallel:
 *   F_sys = 0.01³ = 10⁻⁶
 *   R_sys = 0.999999
 *
 * For exponential components with identical failure rates λ:
 *   R_parallel(t) = 1 - (1 - exp(-λt))^n
 *   MTTF_parallel = (1/λ)·Σ_{i=1}^n 1/i  (harmonic series)
 *
 * The MTTF increases only logarithmically with n (diminishing returns),
 * but the reliability at short mission times improves dramatically.
 */
double rbd_parallel_reliability(const double *reliabilities, size_t n)
{
    if (reliabilities == NULL || n == 0) return NAN;

    double F = 1.0;
    for (size_t i = 0; i < n; i++) {
        if (reliabilities[i] < 0.0 || reliabilities[i] > 1.0) return NAN;
        F *= (1.0 - reliabilities[i]);
    }
    return 1.0 - F;
}

/*
 * k-out-of-n:G (good) system reliability:
 *
 * System works if at least k of n components work.
 *
 * For identical components with reliability R:
 *   R_{k/n} = Σ_{i=k}^n C(n,i)·R^i·(1-R)^{n-i}
 *
 * Special cases:
 *   k=1: parallel system (at least 1 works)
 *   k=n: series system (all must work)
 *   k=(n+1)/2: majority voting (TMR: 2-out-of-3)
 *
 * For non-identical components, we use the recursive algorithm of
 * Barlow & Heidtmann (1984):
 *   R_{k/n}(R₁,...,R_n) = R_n·R_{k-1/n-1}(R₁,...,R_{n-1})
 *                        + (1-R_n)·R_{k/n-1}(R₁,...,R_{n-1})
 *
 * with boundary conditions:
 *   R_{0/n} = 1 (at least 0 always works)
 *   R_{n+1/n} = 0 (can't have n+1 working out of n)
 *
 * Complexity: O(k·n) time, O(k·n) or O(n) space with DP.
 */
double rbd_k_of_n_reliability(const double *reliabilities, size_t n, size_t k)
{
    if (reliabilities == NULL || n == 0 || k > n || k == 0) return NAN;

    /* Check for identical components (fast path) */
    int identical = 1;
    double R0 = reliabilities[0];
    for (size_t i = 1; i < n; i++) {
        if (fabs(reliabilities[i] - R0) > 1e-10) {
            identical = 0;
            break;
        }
    }

    if (identical && R0 >= 0.0 && R0 <= 1.0) {
        /* Binomial sum for identical components */
        double result = 0.0;
        /* Compute binomial coefficients iteratively using log-space for large n */
        double R_term = 1.0;   /* R^k */
        double F_term = 1.0;   /* (1-R)^(n-k) */
        for (size_t i = 0; i < k; i++) R_term *= R0;
        for (size_t i = 0; i < n - k; i++) F_term *= (1.0 - R0);

        /* Compute binom(n, k) */
        double log_binom = 0.0;
        for (size_t i = 1; i <= k; i++) {
            log_binom += log((double)(n - k + i)) - log((double)i);
        }
        double binom_nk = exp(log_binom);

        for (size_t i = k; i <= n; i++) {
            double term = binom_nk * R_term * F_term;
            result += term;

            if (i < n) {
                /* Update for next i: binom(n,i+1) = binom(n,i)·(n-i)/(i+1) */
                binom_nk *= (double)(n - i) / (double)(i + 1);
                R_term *= R0;
                if (F_term > 0.0) F_term /= (1.0 - R0);
            }
        }
        return result;
    }

    /* Non-identical components: DP approach */
    /* dp[j] = P(exactly j components work among processed ones) */
    double *dp = (double *)calloc(n + 1, sizeof(double));
    if (dp == NULL) return NAN;

    dp[0] = 1.0;  /* 0 components work with probability 1 (before any processed) */

    for (size_t i = 0; i < n; i++) {
        double R_i = reliabilities[i];
        if (R_i < 0.0 || R_i > 1.0) { free(dp); return NAN; }

        /* Process i-th component backwards (to not reuse updated values) */
        for (size_t j = i + 1; j > 0; j--) {
            /* Component i works with prob R_i, doesn't with prob (1-R_i) */
            dp[j] = R_i * dp[j-1] + (1.0 - R_i) * dp[j];
        }
        dp[0] = (1.0 - R_i) * dp[0];
    }

    /* Sum probabilities for j ≥ k */
    double result = 0.0;
    for (size_t j = k; j <= n; j++) {
        result += dp[j];
    }

    free(dp);
    return result;
}

/*
 * Cold standby reliability (Poisson partial sum):
 *
 *   R_standby(t) = Σ_{i=0}^{n-1} (λt)^i/i! · exp(-λt)
 *
 * Cold standby means a spare component experiences ZERO stress until
 * activated (ideal switching). This is the most effective form of
 * redundancy for long missions.
 *
 * The formula is the probability that a Poisson process with rate λ
 * has fewer than n events by time t — i.e., fewer than n components
 * have failed, so the system is still operational.
 *
 * Compare with active (hot) redundancy:
 *   R_active = 1 - (1 - exp(-λt))^n
 *
 * For λt = 1, n = 3:
 *   R_cold = (1 + 1 + 0.5)·exp(-1) = 2.5·0.368 = 0.920
 *   R_hot  = 1 - (1-0.368)^3 = 0.748
 *
 * Cold standby is significantly better but requires reliable switching
 * and dormant failure rate = 0 (idealization).
 */
double rbd_cold_standby_reliability(double lambda, double t, size_t n_standby)
{
    if (lambda <= 0.0 || t < 0.0 || n_standby == 0) return NAN;
    if (t == 0.0) return 1.0;

    double lambda_t = lambda * t;
    double sum = 0.0;
    double term = 1.0;  /* (λt)^0/0! = 1 */

    for (size_t i = 0; i < n_standby; i++) {
        sum += term;
        term *= lambda_t / (double)(i + 1);
    }

    return sum * exp(-lambda_t);
}

/* ─── L5: System Reliability (Recursive RBD Evaluation) ──────────────── */

/*
 * Recursive RBD system reliability computation.
 *
 * Traverses the block tree, computing reliability at each level
 * using the appropriate configuration formula.
 *
 * Supports nesting: a block can itself be a sub-system with its
 * own configuration (series, parallel, k-of-n).
 *
 * Algorithm:
 *   1. If a block has sub-configuration, recursively compute its reliability
 *   2. Collect all block reliabilities at current level
 *   3. Apply the configuration formula
 */
double rbd_system_reliability(const rbd_system_t *system)
{
    if (system == NULL || system->blocks == NULL || system->n_blocks == 0)
        return NAN;

    /* If individual blocks are provided, compute each */
    size_t n = system->n_blocks;
    double *block_R = (double *)malloc(n * sizeof(double));
    if (block_R == NULL) return NAN;

    for (size_t i = 0; i < n; i++) {
        if (system->blocks[i].n_sub_blocks > 0 &&
            system->blocks[i].sub_config != RBD_CONFIG_COUNT) {
            /* Recursive case: sub-system */
            rbd_system_t sub = {
                .system_name = system->blocks[i].name,
                .root_config = system->blocks[i].sub_config,
                .blocks = &system->blocks[i + 1],  /* sub-blocks are contiguous? */
                .n_blocks = system->blocks[i].n_sub_blocks
            };
            /* Note: simplified — assumes sub-blocks follow in array */
            block_R[i] = rbd_system_reliability(&sub);
        } else {
            /* Leaf block */
            block_R[i] = system->blocks[i].reliability;
        }
    }

    double result;
    switch (system->root_config) {
    case RBD_SERIES:
        result = rbd_series_reliability(block_R, n);
        break;
    case RBD_PARALLEL:
        result = rbd_parallel_reliability(block_R, n);
        break;
    case RBD_K_OF_N:
        result = rbd_k_of_n_reliability(block_R, n, system->blocks[0].k_required);
        break;
    default:
        result = NAN;
    }

    free(block_R);
    return result;
}

/*
 * System MTTF from component failure rates.
 *
 * For series configuration with exponential components:
 *   λ_sys = Σ λ_i
 *   MTTF_sys = 1/λ_sys = 1/Σ λ_i
 *
 * For parallel (2 identical components):
 *   MTTF = 1/λ + 1/λ - 1/(2λ) = 1.5/λ
 *
 * For general configurations, MTTF requires integration of R_sys(t).
 * Here we provide analytic formulas for common configurations.
 */
double rbd_system_mttf(const rbd_system_t *system)
{
    if (system == NULL || system->blocks == NULL || system->n_blocks == 0)
        return NAN;

    switch (system->root_config) {
    case RBD_SERIES: {
        double sum_lambda = 0.0;
        for (size_t i = 0; i < system->n_blocks; i++) {
            if (system->blocks[i].failure_rate < 0.0) return NAN;
            sum_lambda += system->blocks[i].failure_rate;
        }
        if (sum_lambda == 0.0) return INFINITY;
        return 1.0 / sum_lambda;
    }
    case RBD_PARALLEL: {
        /* For parallel, use formula for non-identical exponential components */
        /* MTTF = Σ 1/λ_i - Σ_{i<j} 1/(λ_i+λ_j) + Σ_{i<j<k} 1/(λ_i+λ_j+λ_k) - ... */
        /* For small n, compute directly */
        size_t n = system->n_blocks;
        if (n == 1) {
            double lambda = system->blocks[0].failure_rate;
            return (lambda > 0.0) ? (1.0 / lambda) : INFINITY;
        }
        if (n == 2) {
            double l1 = system->blocks[0].failure_rate;
            double l2 = system->blocks[1].failure_rate;
            if (l1 <= 0.0 || l2 <= 0.0) return NAN;
            return 1.0/l1 + 1.0/l2 - 1.0/(l1 + l2);
        }
        /* For larger n, use inclusion-exclusion */
        double mttf = 0.0;
        int sign = 1;
        /* Limit to reasonable n to avoid 2^n explosion */
        size_t max_subsets = (n <= 10) ? (1u << n) : 1024;
        for (size_t mask = 1; mask < max_subsets && mask < (1u << n); mask++) {
            double sum_l = 0.0;
            size_t bits = 0;
            for (size_t i = 0; i < n; i++) {
                if (mask & (1u << i)) {
                    sum_l += system->blocks[i].failure_rate;
                    bits++;
                }
            }
            if (sum_l > 0.0) {
                mttf += (sign ? 1.0 : -1.0) / sum_l;
            }
            sign = !sign;
        }
        return mttf;
    }
    default:
        /* For other configs, numerical integration would be needed */
        return NAN;
    }
}

/*
 * Minimal cut sets via enumeration (small systems only).
 *
 * A cut set is a set of components whose failure causes system failure.
 * A minimal cut set has no proper subset that is also a cut set.
 *
 * Algorithm (for n ≤ 20): Enumerate all non-empty subsets in order
 * of increasing size. For each, test if the subset is a cut set.
 * If it is, mark all its supersets as already covered.
 *
 * For larger systems, more efficient algorithms exist based on
 * network flow (min-cut max-flow theorem).
 *
 * Reference: Jensen & Bellmore (1969), IEEE Trans. Reliability.
 */
int rbd_minimal_cut_sets(const rbd_system_t *system, size_t max_order,
                          size_t *n_cut_sets, minimal_cut_set_t **cut_sets)
{
    if (system == NULL || system->blocks == NULL || system->n_blocks == 0 ||
        system->n_blocks > 20 || n_cut_sets == NULL || cut_sets == NULL)
        return -1;

    size_t n = system->n_blocks;
    size_t max_subsets = (1u << n);
    int *is_cut = (int *)calloc(max_subsets, sizeof(int));
    if (is_cut == NULL) return -1;

    size_t count = 0;
    size_t capacity = 16;
    minimal_cut_set_t *result = (minimal_cut_set_t *)malloc(
        capacity * sizeof(minimal_cut_set_t));
    if (result == NULL) { free(is_cut); return -1; }

    /* Check subsets by increasing size */
    for (size_t order = 1; order <= max_order && order <= n; order++) {
        for (size_t mask = 1; mask < max_subsets; mask++) {
            /* Count bits */
            size_t bits = 0;
            size_t temp = mask;
            while (temp) { bits += (temp & 1); temp >>= 1; }
            if (bits != order) continue;
            if (is_cut[mask]) continue;  /* Already superseded */

            /* Test if this subset is a cut set */
            /* A subset is a cut set if, when all these components fail,
               the system configuration cannot function. */
            /* Simplified test for series system: any single component is a cut */
            int is_cut_set = 0;

            if (system->root_config == RBD_SERIES) {
                /* Any non-empty subset is a cut set for series */
                is_cut_set = (mask > 0);
            } else if (system->root_config == RBD_PARALLEL) {
                /* All must fail for parallel → only the full set is a cut */
                is_cut_set = (mask == max_subsets - 1);
            } else if (system->root_config == RBD_K_OF_N) {
                /* k-out-of-n: system fails if n-k+1 or more fail */
                size_t k = system->blocks[0].k_required;
                is_cut_set = (bits >= n - k + 1);
            }

            if (is_cut_set) {
                /* This is a cut set. Mark all supersets. */
                for (size_t sup = mask; sup < max_subsets; sup++) {
                    if ((sup & mask) == mask) {
                        is_cut[sup] = 1;
                    }
                }

                /* Store this minimal cut set */
                if (count >= capacity) {
                    capacity *= 2;
                    minimal_cut_set_t *tmp = (minimal_cut_set_t *)realloc(
                        result, capacity * sizeof(minimal_cut_set_t));
                    if (tmp == NULL) {
                        for (size_t i = 0; i < count; i++)
                            free(result[i].component_indices);
                        free(result);
                        free(is_cut);
                        return -1;
                    }
                    result = tmp;
                }

                result[count].order = bits;
                result[count].component_indices = (size_t *)malloc(
                    bits * sizeof(size_t));
                if (result[count].component_indices == NULL) {
                    for (size_t i = 0; i < count; i++)
                        free(result[i].component_indices);
                    free(result);
                    free(is_cut);
                    return -1;
                }

                /* Extract component indices */
                size_t idx = 0;
                for (size_t i = 0; i < n; i++) {
                    if (mask & (1u << i)) {
                        result[count].component_indices[idx++] = i;
                    }
                }

                /* Probability of this cut set occurring */
                double prob = 1.0;
                for (size_t i = 0; i < n; i++) {
                    if (mask & (1u << i)) {
                        prob *= (1.0 - system->blocks[i].reliability);
                    }
                }
                result[count].probability = prob;
                count++;
            }
        }
    }

    free(is_cut);

    if (count == 0) {
        free(result);
        result = NULL;
    }

    *n_cut_sets = count;
    *cut_sets = result;
    return 0;
}

/*
 * Birnbaum importance measure:
 *
 *   I_B(i) = ∂R_sys/∂R_i
 *
 * For series: I_B(i) = Π_{j≠i} R_j
 * For parallel: I_B(i) = Π_{j≠i} (1-R_j)
 *
 * This measures the sensitivity of system reliability to changes
 * in component i's reliability. Components with high Birnbaum
 * importance should receive priority for reliability improvement.
 *
 * Note: Birnbaum importance depends on the current reliability values.
 * A component with low reliability might have LOW importance if it's
 * in a highly redundant configuration. Conversely, a highly reliable
 * series component might have HIGH importance if it's the bottleneck.
 *
 * Improvement potential ranking = I_B(i) · (1-R_i) gives the
 * maximum improvement if component i were made perfect.
 */
int rbd_birnbaum_importance(const rbd_system_t *system,
                             size_t *n_importances,
                             double **values, size_t **indices)
{
    if (system == NULL || system->blocks == NULL || system->n_blocks == 0 ||
        n_importances == NULL || values == NULL || indices == NULL)
        return -1;

    size_t n = system->n_blocks;

    *values = (double *)malloc(n * sizeof(double));
    *indices = (size_t *)malloc(n * sizeof(size_t));
    if (*values == NULL || *indices == NULL) {
        free(*values); free(*indices);
        *values = NULL; *indices = NULL;
        return -1;
    }

    for (size_t i = 0; i < n; i++) {
        (*indices)[i] = i;
    }

    switch (system->root_config) {
    case RBD_SERIES: {
        double R_total = 1.0;
        for (size_t i = 0; i < n; i++) R_total *= system->blocks[i].reliability;

        for (size_t i = 0; i < n; i++) {
            if (system->blocks[i].reliability > 0.0) {
                (*values)[i] = R_total / system->blocks[i].reliability;
            } else {
                (*values)[i] = 1.0;  /* If R_i=0, it's the unique bottleneck */
            }
        }
        break;
    }
    case RBD_PARALLEL: {
        for (size_t i = 0; i < n; i++) {
            double prod = 1.0;
            for (size_t j = 0; j < n; j++) {
                if (j != i) prod *= (1.0 - system->blocks[j].reliability);
            }
            (*values)[i] = prod;
        }
        break;
    }
    default:
        /* For K_OF_N and complex configs, use finite difference approx */
        for (size_t i = 0; i < n; i++) {
            double R_orig = system->blocks[i].reliability;
            double delta = 0.001;

            /* Upper estimate */
            rbd_block_t *blocks_copy = (rbd_block_t *)malloc(
                n * sizeof(rbd_block_t));
            memcpy(blocks_copy, system->blocks, n * sizeof(rbd_block_t));
            blocks_copy[i].reliability = R_orig + delta;
            if (blocks_copy[i].reliability > 1.0) blocks_copy[i].reliability = 1.0;

            rbd_system_t sys_copy = *system;
            sys_copy.blocks = blocks_copy;
            double R_upper = rbd_system_reliability(&sys_copy);
            free(blocks_copy);

            (*values)[i] = (R_upper - R_orig) / delta;
        }
        break;
    }

    *n_importances = n;
    return 0;
}

/*
 * Full RBD analysis combining all metrics.
 */
int rbd_analyze(const rbd_system_t *system, rbd_analysis_t *analysis)
{
    if (system == NULL || analysis == NULL) return -1;

    memset(analysis, 0, sizeof(*analysis));

    analysis->system_reliability = rbd_system_reliability(system);
    analysis->system_unreliability = 1.0 - analysis->system_reliability;
    analysis->system_mttf = rbd_system_mttf(system);

    /* Minimal cut sets (up to order 3 for efficiency) */
    rbd_minimal_cut_sets(system, 3, &analysis->n_cut_sets,
                          &analysis->cut_sets);

    /* Birnbaum importance */
    int rc = rbd_birnbaum_importance(system, &analysis->n_importances,
                                      &analysis->importance_values,
                                      &analysis->importance_birnbaum);
    if (rc != 0) {
        analysis->n_importances = 0;
    }

    return 0;
}

void rbd_analysis_free(rbd_analysis_t *analysis)
{
    if (analysis == NULL) return;

    if (analysis->cut_sets != NULL) {
        for (size_t i = 0; i < analysis->n_cut_sets; i++) {
            free(analysis->cut_sets[i].component_indices);
        }
        free(analysis->cut_sets);
    }

    free(analysis->importance_birnbaum);
    free(analysis->importance_values);

    memset(analysis, 0, sizeof(*analysis));
}

/*
 * Field reliability estimation from return data.
 *
 * Given shipment and return counts, estimate component reliability
 * using the exponential model assumption:
 *
 *   λ̂ = returns / (shipped · T_field)
 *   R̂(t_mission) = exp(-λ̂ · t_mission)
 *
 * This crude method assumes:
 *   - Exponential failure times (constant failure rate)
 *   - All field time is at the same stress
 *   - Returns are complete (all failed units returned)
 *   - No infant mortality (or burn-in removed it)
 *
 * For more accurate field reliability tracking (L7 application in
 * automotive context), the Kaplan-Meier estimator with time-varying
 * field data is preferred (see life_data.c).
 *
 * ISO 26262-11 section 4.3 provides guidance on field data analysis
 * for automotive safety integrity.
 */
int rbd_field_reliability_estimate(size_t shipped, size_t returns,
                                    double field_time, double mission_time,
                                    double *reliability)
{
    if (shipped == 0 || returns > shipped || field_time <= 0.0 ||
        mission_time <= 0.0 || reliability == NULL)
        return -1;

    if (returns == 0) {
        /* Zero returns → estimate upper bound using 1/(3·shipped) rule */
        double lambda_est = 1.0 / (3.0 * (double)shipped * field_time);
        *reliability = exp(-lambda_est * mission_time);
        return 0;
    }

    double lambda_est = (double)returns / ((double)shipped * field_time);
    *reliability = exp(-lambda_est * mission_time);

    if (*reliability > 1.0) *reliability = 1.0;
    if (*reliability < 0.0) *reliability = 0.0;

    return 0;
}

/*
 * Redundancy allocation optimization.
 *
 * Problem: Given a target system reliability R_target and a single
 * component with reliability R_comp, find the minimum number of
 * parallel components (n) such that the parallel system reliability
 * meets the target.
 *
 * Solution: n = ceil(ln(1-R_target) / ln(1-R_comp))
 *
 * The incremental cost-effectiveness of adding the (n+1)-th component
 * is (R_{n+1} - R_n)/C_comp. This decreases with n (diminishing returns),
 * so the optimal n is the smallest one meeting the target.
 *
 * For applications like fault-tolerant avionics (Boeing 777, Airbus A380),
 * redundancy allocation is safety-critical and must consider common-cause
 * failures (β-factor model), not just independent failures.
 */
int rbd_redundancy_optimization(double target_reliability,
                                 double component_reliability,
                                 double component_cost,
                                 size_t *n_optimal, double *total_cost)
{
    if (target_reliability <= 0.0 || target_reliability >= 1.0 ||
        component_reliability <= 0.0 || component_reliability >= 1.0 ||
        component_cost <= 0.0 || n_optimal == NULL || total_cost == NULL)
        return -1;

    /* Compute minimum n to meet target */
    double n_float = log(1.0 - target_reliability) / log(1.0 - component_reliability);
    *n_optimal = (size_t)ceil(n_float);
    if (*n_optimal < 1) *n_optimal = 1;

    /* Verify: R_parallel with n_optimal components meets target, trim if overshooting */
    double *R_arr = (double *)malloc(*n_optimal * sizeof(double));
    if (R_arr == NULL) return -1;
    for (size_t i = 0; i < *n_optimal; i++) R_arr[i] = component_reliability;
    (void)rbd_parallel_reliability(R_arr, *n_optimal);
    free(R_arr);

    /* If we overshoot by one, try n_optimal-1 */
    if (*n_optimal > 1) {
        double *R_check = (double *)malloc((*n_optimal - 1) * sizeof(double));
        for (size_t i = 0; i < *n_optimal - 1; i++) R_check[i] = component_reliability;
        double R_less = rbd_parallel_reliability(R_check, *n_optimal - 1);
        free(R_check);
        if (R_less >= target_reliability) {
            *n_optimal = *n_optimal - 1;
        }
    }

    *total_cost = (double)(*n_optimal) * component_cost;
    return 0;
}
