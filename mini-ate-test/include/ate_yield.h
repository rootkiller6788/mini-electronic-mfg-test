/**
 * ate_yield.h — Yield Analysis and Semiconductor Defect Modeling
 *
 * Knowledge Coverage:
 *   L1 Definitions: yield, defect density, critical area,
 *                   defect-limited yield, parametric yield,
 *                   wafer sort yield, package yield
 *   L2 Core Concepts: Murphy/Seeds/Stapper yield models,
 *                   redundant memory yield, killer defect,
 *                   window analysis (wafer map patterns)
 *   L3 Math Structures: Poisson statistics, negative binomial,
 *                   clustering factor alpha, gamma distribution
 *   L4 Fundamental Laws: Poisson yield model Y = exp(-D0 * A),
 *                   Murphy's yield integral,
 *                   Negative binomial yield Y = (1 + D0*A/alpha)^{-alpha}
 *   L5 Algorithms: wafer map cluster detection, spatial outlier
 *                   (good die in bad neighborhood, GDBN),
 *                   yield regression analysis
 *   L7 Applications: foundry yield ramp, automotive quality
 *
 * References:
 *   - Stapper, "Modeling of Defects in Integrated Circuits",
 *     IBM J. Res. Dev., 1983
 *   - Cunningham, "The Use and Evaluation of Yield Models in
 *     Integrated Circuit Manufacturing", IEEE TSM, 1990
 *   - de Gyvez & Pradhan, "Integrated Circuit Manufacturability", 1999
 *   - AEC-Q100, "Failure Mechanism Based Stress Test Qualification
 *     for Integrated Circuits"
 */

#ifndef ATE_YIELD_H
#define ATE_YIELD_H

#include "ate_core.h"

/**
 * Yield model types.
 */
typedef enum {
    ATE_YIELD_MODEL_POISSON = 0,
    ATE_YIELD_MODEL_MURPHY  = 1,
    ATE_YIELD_MODEL_SEEDS   = 2,
    ATE_YIELD_MODEL_NEG_BINOMIAL = 3
} AteYieldModel;

/**
 * Wafer map summary statistics.
 */
typedef struct {
    uint32_t total_dice;          /* Total dice on wafer */
    uint32_t good_dice;           /* Fully functional dice */
    uint32_t param_fail;          /* Parametric failures */
    uint32_t func_fail;           /* Functional failures */
    uint32_t speed_fail;          /* Speed bin fails */
    uint32_t open_short_fail;     /* Continuity/short failures */
    uint32_t unused_partial;      /* Partial dice at edge */
    double   gross_yield;         /* (total - edge_loss) / total */
    double   probe_yield;         /* good / (total - unused_partial) */
    double   defect_density_per_cm2; /* Effective D0 */
} AteWaferSummary;

/**
 * Poisson yield model.
 * Y_poisson = exp(-D0 * A)
 * where D0 = average defect density (#/cm²),
 *       A  = critical area (cm²).
 * Assumes uniform random defect distribution (no clustering).
 *
 * @param defect_density   D0 in defects per cm²
 * @param critical_area_cm2 A in cm²
 * @return                 Yield probability [0, 1]
 */
double ate_yield_poisson(double defect_density, double critical_area_cm2);

/**
 * Seeds yield model (exponential distribution of defect densities).
 * Y_seeds = 1 / (1 + D0*A)
 * More pessimistic than Poisson — assumes high-variance defect distribution.
 *
 * @param defect_density   D0 in defects per cm²
 * @param critical_area_cm2 A in cm²
 * @return                 Yield probability [0, 1]
 */
double ate_yield_seeds(double defect_density, double critical_area_cm2);

/**
 * Murphy yield model (uniform distribution of defect densities).
 * Y_murphy = (1 - exp(-D0*A)) / (D0*A)
 * Intermediate between Poisson and Seeds.
 *
 * @param defect_density   D0 in defects per cm²
 * @param critical_area_cm2 A in cm²
 * @return                 Yield probability [0, 1]
 */
double ate_yield_murphy(double defect_density, double critical_area_cm2);

/**
 * Negative binomial yield model (Gamma-distributed defect density).
 * Y_nb = (1 + D0*A/alpha)^{-alpha}
 * where alpha = clustering parameter (smaller = more clustering).
 * For alpha → ∞, this converges to Poisson.
 * For alpha = 1, equivalent to Seeds.
 *
 * @param defect_density   D0 in defects per cm²
 * @param critical_area_cm2 A in cm²
 * @param clustering_alpha Clustering parameter (> 0)
 * @return                 Yield probability [0, 1]
 */
double ate_yield_negative_binomial(double defect_density,
                                    double critical_area_cm2,
                                    double clustering_alpha);

/**
 * Compute effective defect density from observed yield.
 * Reverse of the Poisson model: D0_eff = -ln(Y_observed) / A
 *
 * @param observed_yield   Measured yield (0-1)
 * @param critical_area_cm2 Critical area
 * @return                 Effective defect density per cm²
 */
double ate_yield_effective_d0(double observed_yield,
                               double critical_area_cm2);

/**
 * Redundant memory yield (row/column redundancy).
 * For M redundant rows and N redundant columns:
 * Y_repair ≈ sum_{i=0}^{M+N} ( (lambda)^i * exp(-lambda) / i! )
 * where lambda = number of expected faults in repairable area.
 *
 * @param expected_faults  Lambda = D0 * A_repairable
 * @param redundant_elements Total spare elements (M + N)
 * @return                 Post-repair yield probability
 */
double ate_yield_redundant_repair(double expected_faults,
                                   uint32_t redundant_elements);

/**
 * Compute total yield including all manufacturing steps.
 * Y_total = Y_wafer * Y_assembly * Y_package * Y_burn_in * Y_final
 *
 * @param step_yields   Array of per-step yields
 * @param n_steps       Number of manufacturing steps
 * @return              Cumulative yield
 */
double ate_yield_cumulative(const double *step_yields, size_t n_steps);

/**
 * Good-Die-in-Bad-Neighborhood (GDBN) outlier detection.
 * A good die surrounded by bad dice has higher probability
 * of being a latent defect. Computes the local fail rate
 * in the Moore neighborhood (8-connectivity).
 *
 * @param die_result_grid    2D grid: 1 = pass, 0 = fail
 * @param rows              Grid rows
 * @param cols              Grid columns
 * @param die_x             Target die X coordinate
 * @param die_y             Target die Y coordinate
 * @return                  Fraction of failing neighbors [0, 1]
 */
double ate_yield_gdbn_score(const int *die_result_grid,
                             uint32_t rows, uint32_t cols,
                             uint32_t die_x, uint32_t die_y);

/**
 * Wafer edge die detection.
 * Dice at wafer edge have partial pattern and are often
 * discarded. Detects edge based on distance from center.
 *
 * @param die_x, die_y     Die coordinates
 * @param center_x, y      Wafer center in die units
 * @param wafer_radius     Wafer radius in die units
 * @return                 true if die is at/near wafer edge
 */
bool ate_yield_is_edge_die(uint32_t die_x, uint32_t die_y,
                            double center_x, double center_y,
                            double wafer_radius);

/**
 * Spatial autocorrelation of wafer failures (Moran's I).
 * Detects systematic spatial patterns (clustering, rings, streaks).
 * I = (N/W) * sum_i sum_j w_ij (x_i - x̄)(x_j - x̄) / sum_i (x_i - x̄)²
 *
 * @param values          Array of die results (1=pass, 0=fail)
 * @param adj_matrix      Adjacency matrix flatten (row-major)
 * @param n               Number of dice
 * @return                Moran's I statistic (-1 to 1)
 */
double ate_yield_morans_i(const double *values,
                           const double *adj_matrix,
                           size_t n);

/**
 * Pareto analysis of failure causes.
 * Sorts failure categories by count, computes cumulative percentage.
 * Returns the categories that account for top_pct of failures.
 *
 * @param category_counts  Array of failure counts per category
 * @param category_names   Array of category name strings
 * @param n_categories     Number of categories
 * @param top_pct          Cumulative percentage threshold (e.g., 80.0)
 * @param n_top            Output: number of top contributors
 */
void ate_yield_pareto_analysis(const uint32_t *category_counts,
                                const char **category_names,
                                size_t n_categories,
                                double top_pct,
                                size_t *n_top);

/**
 * DPPM (Defective Parts Per Million) to yield conversion.
 * Y = 1 - DPPM/1e6
 *
 * @param dppm  Defective parts per million
 * @return      Equivalent yield
 */
double ate_yield_dppm_to_yield(double dppm);

/**
 * Yield ramp learning curve (Wright's model).
 * Y(t) = Y_inf - (Y_inf - Y_0) * exp(-t/tau)
 * where Y_inf = asymptotic mature yield,
 *       Y_0   = initial yield,
 *       tau   = learning time constant.
 *
 * @param t_days         Days since production start
 * @param y_initial      Initial yield (t=0)
 * @param y_mature       Asymptotic mature yield
 * @param tau_days       Learning time constant
 * @return               Expected yield at time t
 */
double ate_yield_ramp_curve(double t_days, double y_initial,
                             double y_mature, double tau_days);

/**
 * Statistical Bin Limits (SBL) per AEC-Q001.
 * Uses robust statistics (median + MAD) for outlier detection.
 *
 * @param values     Array of measurements
 * @param n          Number of measurements
 * @param k_sbl      Sigma multiplier (typically 6)
 * @param lower      Output: lower SBL
 * @param upper      Output: upper SBL
 * @param median_out Output: robust median
 * @param sigma_out  Output: robust sigma (MAD*1.4826)
 */
void ate_yield_sbl_limits(const double *values, size_t n,
                           double k_sbl,
                           double *lower, double *upper,
                           double *median_out, double *sigma_out);

#endif /* ATE_YIELD_H */
