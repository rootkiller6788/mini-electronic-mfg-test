/**
 * ate_yield.c — Yield Analysis and Defect Modeling Implementation
 *
 * Implements semiconductor yield models (Poisson, Seeds, Murphy,
 * Negative Binomial), redundant memory yield, cumulative yield,
 * wafer map analysis (GDBN, edge detection, Moran's I),
 * Pareto analysis, yield ramp curve.
 *
 * Knowledge Coverage:
 *   L1: yield, defect density D0, critical area
 *   L2: yield models hierarchy, wafer map spatial analysis
 *   L3: Poisson statistics, Gamma distribution (NB model),
 *       Moran's I spatial autocorrelation statistic
 *   L4: Poisson yield law Y = exp(-D0*A),
 *       Williams-Brown defect-yield relation
 *   L5: GDBN outlier detection, Pareto failure analysis
 *   L7: automotive yield targets (AEC-Q100), foundry yield ramp
 */

#include "ate_yield.h"
#include <math.h>
#include <stdlib.h>

/* --- L4: Poisson Yield Model --- */

/**
 * Poisson model: assumes uniform random defect distribution.
 * Each defect is independent and kills the die if it falls
 * in the critical area.
 *
 * Y = exp(-D0 * A)
 *
 * P(k defects) = (λ^k * exp(-λ)) / k!
 * where λ = D0 * A (expected number of defects per die)
 *
 * Yield = P(0 defects) = exp(-D0 * A)
 *
 * The Poisson model is optimistic for large die area
 * because it ignores defect clustering.
 *
 * Reference: Wallmark, "Design of Integrated Circuits",
 *   IRE Trans., 1960 (early yield model)
 *
 * Complexity: O(1)
 */
double ate_yield_poisson(double defect_density, double critical_area_cm2)
{
    if (defect_density < 0.0) defect_density = 0.0;
    if (critical_area_cm2 < 0.0) critical_area_cm2 = 0.0;

    return exp(-defect_density * critical_area_cm2);
}

/* --- L4: Seeds Yield Model --- */

/**
 * Seeds model: exponential distribution of defect densities.
 * More pessimistic than Poisson. Assumes high variability
 * in defect density across wafers.
 *
 * Y = 1 / (1 + D0 * A)
 *
 * Derived from: Y = ∫ exp(-D*A) * (1/D0) * exp(-D/D0) dD
 * where D follows exp(D0) distribution.
 *
 * Reference: Seeds, "Yield, Economic, and Logistic Models
 *   for Complex Integrated Circuits", IEEE IEDM, 1967
 *
 * Complexity: O(1)
 */
double ate_yield_seeds(double defect_density, double critical_area_cm2)
{
    if (defect_density < 0.0) defect_density = 0.0;
    if (critical_area_cm2 < 0.0) critical_area_cm2 = 0.0;

    return 1.0 / (1.0 + defect_density * critical_area_cm2);
}

/* --- L4: Murphy Yield Model --- */

/**
 * Murphy model: uniform distribution of defect densities.
 * Y = ∫_0^∞ exp(-D*A) * (1/D0) dD for D∈[0, D0]
 *   = (1 - exp(-D0*A)) / (D0*A)
 *
 * Intermediate between Poisson and Seeds.
 *
 * Reference: Murphy, "Cost-Size Optima of Monolithic ICs",
 *   Proc. IEEE, 1964
 *
 * Complexity: O(1)
 */
double ate_yield_murphy(double defect_density, double critical_area_cm2)
{
    if (defect_density < 0.0) defect_density = 0.0;
    if (critical_area_cm2 < 0.0) critical_area_cm2 = 0.0;

    double lambda = defect_density * critical_area_cm2;
    if (lambda < 1e-10) return 1.0; /* limit as λ→0 */

    return (1.0 - exp(-lambda)) / lambda;
}

/* --- L4: Negative Binomial Yield --- */

/**
 * Negative binomial model: Gamma-distributed defect density.
 *
 * Y = (1 + D0*A/α)^{-α}
 *
 * where α is the clustering parameter:
 *   α → ∞: approaches Poisson
 *   α = 1: equivalent to Seeds model
 *   α < 1: strong clustering → higher yield than Poisson ? 
 *          Actually: for small α, Y → (D0*A/α)^{-α}
 *          which decreases toward 0 for fixed D0*A.
 *   Typical values: α = 1 to 5 for logic, α = 0.5 to 2 for memory
 *
 * The NB model is the industry standard for yield prediction
 * because it captures the clustering effect.
 *
 * Reference: Stapper, "Modeling of Defects in Integrated
 *   Circuit Photolithographic Patterns", IBM JRD, 1984
 *
 * Complexity: O(1)
 */
double ate_yield_negative_binomial(double defect_density,
                                    double critical_area_cm2,
                                    double clustering_alpha)
{
    if (defect_density < 0.0) defect_density = 0.0;
    if (critical_area_cm2 < 0.0) critical_area_cm2 = 0.0;
    if (clustering_alpha <= 0.0) clustering_alpha = 0.1; /* min alpha */

    double lambda = defect_density * critical_area_cm2;
    return pow(1.0 + lambda / clustering_alpha, -clustering_alpha);
}

/* --- L5: Effective Defect Density --- */

/**
 * Reverse yield calculation: from observed yield to D0.
 * Y = exp(-D0_eff * A) → D0_eff = -ln(Y) / A
 *
 * This gives the "effective" defect density if we assume
 * a Poisson process. The effective D0 is lower than the
 * true D0 if defects are clustered.
 *
 * Complexity: O(1)
 */
double ate_yield_effective_d0(double observed_yield,
                               double critical_area_cm2)
{
    if (observed_yield <= 0.0) return INFINITY;
    if (observed_yield >= 1.0) return 0.0;
    if (critical_area_cm2 <= 0.0) return INFINITY;

    return -log(observed_yield) / critical_area_cm2;
}

/* --- L5: Redundant Memory Yield --- */

/**
 * Memory with M+N spare elements can repair up to M+N defects.
 *
 * Y_repairable = Σ_{k=0}^{M+N} P(k defects)
 *              = Σ_{k=0}^{M+N} λ^k * exp(-λ) / k!
 *
 * This is the cumulative Poisson probability up to M+N defects.
 * It assumes:
 *   1. Defects are independent (Poisson)
 *   2. Each spare can fix exactly one defect
 *   3. No limitations on which spares can fix which cells
 *
 * For large M+N, the sum can be computed iteratively:
 *   P(0) = exp(-λ)
 *   P(k) = P(k-1) * λ / k
 *
 * Reference: Koren & Koren, "Defect Tolerance in VLSI Circuits",
 *   Proc. IEEE, 1998
 *
 * Complexity: O(M+N)
 */
double ate_yield_redundant_repair(double expected_faults,
                                   uint32_t redundant_elements)
{
    if (expected_faults < 0.0) expected_faults = 0.0;

    double yield = 0.0;
    double poisson_term = exp(-expected_faults); /* P(0) */

    for (uint32_t k = 0; k <= redundant_elements; k++) {
        yield += poisson_term;
        /* Update for next k */
        /* P(k+1) = P(k) * λ / (k+1) */
        if (k < redundant_elements) {
            poisson_term *= expected_faults / (double)(k + 1);
        }
    }

    if (yield > 1.0) yield = 1.0;
    return yield;
}

/* --- L2: Cumulative Yield --- */

double ate_yield_cumulative(const double *step_yields, size_t n_steps)
{
    if (!step_yields || n_steps == 0) return 0.0;

    double total = 1.0;
    for (size_t i = 0; i < n_steps; i++) {
        if (step_yields[i] < 0.0 || step_yields[i] > 1.0) continue;
        total *= step_yields[i];
    }
    return total;
}

/* --- L5: GDBN (Good-Die-in-Bad-Neighborhood) --- */

/**
 * Spatial outlier detection: a good die surrounded by failing
 * dice is suspicious and may be a latent defect.
 *
 * For die at position (x, y), compute the fraction of its
 * 8 Moore neighbors that are bad.
 *
 * GDBN score > 0.5 → high probability of latent defect.
 * Automotive (AEC-Q100) typically rejects dice with
 * GDBN score above a threshold (e.g., 3 of 8 neighbors bad).
 *
 * Reference: ITRS Yield Enhancement, 2011 Edition
 *
 * Complexity: O(1) — constant 8 neighbors
 */
double ate_yield_gdbn_score(const int *die_result_grid,
                             uint32_t rows, uint32_t cols,
                             uint32_t die_x, uint32_t die_y)
{
    if (!die_result_grid || rows == 0 || cols == 0) return 0.0;
    if (die_x >= cols || die_y >= rows) return 0.0;

    int bad_neighbors = 0;
    int total_neighbors = 0;

    /* Moore neighborhood (8-connectivity) */
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            int nx = (int)die_x + dx;
            int ny = (int)die_y + dy;
            if (nx >= 0 && nx < (int)cols &&
                ny >= 0 && ny < (int)rows) {
                total_neighbors++;
                if (die_result_grid[ny * cols + nx] == 0)
                    bad_neighbors++;
            }
        }
    }

    if (total_neighbors == 0) return 0.0;
    return (double)bad_neighbors / (double)total_neighbors;
}

/* --- L2: Wafer Edge Detection --- */

/**
 * Detects dice at the wafer edge, which have incomplete
 * lithography patterns and are typically discarded.
 *
 * A die is at the edge if its center distance from the
 * wafer center exceeds (wafer_radius - die_diagonal/2).
 *
 * For a circular wafer: r^2 = (x - cx)^2 + (y - cy)^2
 * Edge if: r > wafer_radius * edge_fraction (e.g., 0.95)
 *
 * Complexity: O(1)
 */
bool ate_yield_is_edge_die(uint32_t die_x, uint32_t die_y,
                            double center_x, double center_y,
                            double wafer_radius)
{
    double dx = (double)die_x - center_x;
    double dy = (double)die_y - center_y;
    double dist = sqrt(dx * dx + dy * dy);

    /* Edge if distance > 95% of wafer radius
       (5% margin for partial dice at edge) */
    return (dist > wafer_radius * 0.95);
}

/* --- L3: Moran's I — Spatial Autocorrelation --- */

/**
 * Moran's I measures spatial autocorrelation of wafer failures.
 *
 * I = (N/W) * (Σ_i Σ_j w_ij (x_i - x̄)(x_j - x̄)) / (Σ_i (x_i - x̄)²)
 *
 * where N = number of dice,
 *       W = Σ Σ w_ij (sum of all weights),
 *       w_ij = adjacency weight (1 if neighbors, 0 otherwise),
 *       x_i = die result (1=pass, 0=fail),
 *       x̄ = mean of x_i.
 *
 * Interpretation:
 *   I > 0: positive correlation (failures cluster → systematic issue)
 *   I ≈ 0: random (random defects)
 *   I < 0: negative correlation (checkerboard pattern → rare)
 *
 * E[I] under null hypothesis (no correlation): -1/(N-1)
 *
 * Reference: Moran, "Notes on Continuous Stochastic Phenomena",
 *   Biometrika, 1950
 *
 * Complexity: O(N^2) due to double sum over adjacency
 */
double ate_yield_morans_i(const double *values,
                           const double *adj_matrix,
                           size_t n)
{
    if (!values || !adj_matrix || n < 3) return 0.0;

    /* Compute mean */
    double sum = 0.0;
    for (size_t i = 0; i < n; i++)
        sum += values[i];
    double mean = sum / (double)n;

    /* Compute denominator: Σ (x_i - x̄)² */
    double denom = 0.0;
    for (size_t i = 0; i < n; i++) {
        double diff = values[i] - mean;
        denom += diff * diff;
    }
    if (denom < 1e-15) return 0.0; /* all values identical */

    /* Compute numerator: Σ_i Σ_j w_ij (x_i - x̄)(x_j - x̄)
       and weight sum W */
    double numer = 0.0;
    double W = 0.0;

    for (size_t i = 0; i < n; i++) {
        double diff_i = values[i] - mean;
        for (size_t j = 0; j < n; j++) {
            double w = adj_matrix[i * n + j];
            if (w > 0.0) {
                W += w;
                numer += w * diff_i * (values[j] - mean);
            }
        }
    }

    if (W < 1e-15) return 0.0;

    return ((double)n / W) * (numer / denom);
}

/* --- L5: Pareto Analysis of Failure Causes --- */

/**
 * Pareto principle: 80% of failures come from 20% of causes.
 * Sorts failure categories by count, returns top contributors.
 *
 * Method:
 *   1. Sort categories by count (descending)
 *   2. Compute cumulative percentage
 *   3. Find minimum set that accounts for top_pct%
 *
 * Used in yield management to focus engineering effort
 * on the most impactful failure mechanisms.
 *
 * Reference: Juran's Quality Handbook, Chapter 5
 *
 * Complexity: O(n_categories * log(n_categories)) for sorting
 */
void ate_yield_pareto_analysis(const uint32_t *category_counts,
                                const char **category_names,
                                size_t n_categories,
                                double top_pct,
                                size_t *n_top)
{
    (void)category_names; /* names retained for caller reference */
    if (!category_counts || !n_top || n_categories == 0) {
        if (n_top) *n_top = 0;
        return;
    }

    /* Create index array for sorting */
    size_t *indices = (size_t *)malloc(n_categories * sizeof(size_t));
    for (size_t i = 0; i < n_categories; i++)
        indices[i] = i;

    /* Simple selection-sort by count descending */
    for (size_t i = 0; i < n_categories - 1; i++) {
        size_t max_idx = i;
        for (size_t j = i + 1; j < n_categories; j++) {
            if (category_counts[indices[j]] > category_counts[indices[max_idx]])
                max_idx = j;
        }
        size_t tmp = indices[i];
        indices[i] = indices[max_idx];
        indices[max_idx] = tmp;
    }

    /* Compute total failures */
    uint32_t total_fail = 0;
    for (size_t i = 0; i < n_categories; i++)
        total_fail += category_counts[i];

    /* Find how many categories needed */
    size_t count = 0;
    uint32_t cumulative = 0;
    for (size_t i = 0; i < n_categories; i++) {
        cumulative += category_counts[indices[i]];
        count++;
        if (total_fail > 0 &&
            (double)cumulative / (double)total_fail * 100.0 >= top_pct)
            break;
    }

    *n_top = count;
    free(indices);
}

/* --- L1: DPPM to Yield --- */

double ate_yield_dppm_to_yield(double dppm)
{
    return 1.0 - dppm / 1e6;
}

/* --- L5: Yield Ramp (Wright's Learning Curve) --- */

/**
 * Manufacturing yield improvement over time follows
 * an exponential learning curve.
 *
 * Y(t) = Y_infinity - (Y_infinity - Y_initial) * exp(-t/τ)
 *
 * τ is the learning time constant (days to reach ~63% of improvement).
 *
 * Typical τ values:
 *   New technology node: τ ≈ 60-90 days
 *   Mature technology: τ ≈ 30 days
 *   Advanced packaging: τ ≈ 120 days
 *
 * Reference: Wright, "Factors Affecting the Cost of Airplanes",
 *   Journal of Aeronautical Sciences, 1936 (learning curve)
 *
 * Complexity: O(1)
 */
double ate_yield_ramp_curve(double t_days, double y_initial,
                             double y_mature, double tau_days)
{
    if (tau_days <= 0.0) return y_mature;
    if (y_initial < 0.0) y_initial = 0.0;
    if (y_mature > 1.0) y_mature = 1.0;
    if (y_initial > y_mature) return y_mature;

    double gap = y_mature - y_initial;
    return y_mature - gap * exp(-t_days / tau_days);
}

/* --- Statistical Bin Limit (SBL) --- */

/**
 * Statistical Bin Limits (SBL) per AEC-Q001:
 * For each test parameter, compute limits from the surrounding
 * "good" population using robust statistics.
 *
 * Robust mean: median of values
 * Robust sigma: MAD (Median Absolute Deviation) * 1.4826
 *
 * SBL_lower = median - k_sbl * robust_sigma
 * SBL_upper = median + k_sbl * robust_sigma
 *
 * MAD = median(|x_i - median(x)|)
 * Scale factor 1.4826 makes MAD consistent with sigma for normal distrib.
 *
 * Reference: AEC-Q001 Rev-D, Appendix A (Statistical Principles)
 *
 * Complexity: O(n log n) for median computation (sorting)
 */
static int compare_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

void ate_yield_sbl_limits(const double *values, size_t n,
                           double k_sbl,
                           double *lower, double *upper,
                           double *median_out, double *sigma_out)
{
    if (!values || n < 5 || !lower || !upper) {
        if (lower) *lower = 0.0;
        if (upper) *upper = 0.0;
        return;
    }

    /* Make a copy for sorting */
    double *sorted = (double *)malloc(n * sizeof(double));
    for (size_t i = 0; i < n; i++) sorted[i] = values[i];
    qsort(sorted, n, sizeof(double), compare_double);

    /* Median */
    double median;
    if (n % 2 == 0)
        median = (sorted[n/2 - 1] + sorted[n/2]) / 2.0;
    else
        median = sorted[n/2];

    if (median_out) *median_out = median;

    /* MAD: median of absolute deviations */
    double *abs_dev = (double *)malloc(n * sizeof(double));
    for (size_t i = 0; i < n; i++)
        abs_dev[i] = fabs(values[i] - median);
    qsort(abs_dev, n, sizeof(double), compare_double);

    double mad;
    if (n % 2 == 0)
        mad = (abs_dev[n/2 - 1] + abs_dev[n/2]) / 2.0;
    else
        mad = abs_dev[n/2];

    double robust_sigma = mad * 1.4826;
    if (sigma_out) *sigma_out = robust_sigma;

    double spread = k_sbl * robust_sigma;
    *lower = median - spread;
    *upper = median + spread;

    free(sorted);
    free(abs_dev);
}
