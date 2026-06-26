#ifndef MECHANICAL_RELIABILITY_H
#define MECHANICAL_RELIABILITY_H
#include "package_types.h"
#include <stdbool.h>

typedef struct {
    double sx, sy, sz;
    double txy, tyz, txz;
} StressTensor;

typedef struct {
    double ex, ey, ez;
    double gxy, gyz, gxz;
} StrainTensor;

typedef struct {
    double d_ep;
    double d_ee;
    double d_etot;
    double sig_max;
    double sig_mean;
    double T_range;
    double strain_rate;
} FatigueCycle;

typedef enum {
    FATIGUE_COFFIN_MANSON = 0,
    FATIGUE_MORROW        = 1,
    FATIGUE_SWT           = 2,
    FATIGUE_BASQUIN       = 3
} FatigueModel;

typedef struct {
    double shape_parameter;
    double scale_parameter;
    double location_parameter;
} WeibullDistribution;

typedef struct {
    double max_displacement;
    double curvature_x;
    double curvature_y;
    double twist;
    double max_stress;
} WarpageResult;

/* L4: Thermo-mechanical Stress-Strain (Hooke's Law + Thermal Expansion) */
double thermal_stress_biaxial(double E, double nu,
    double delta_alpha, double delta_T);
double thermal_stress_triaxial(double E, double nu,
    double delta_alpha, double delta_T);
double thermal_strain_free(double alpha, double delta_T);

/* L3: Stress Tensor Invariants */
double stress_von_mises(const StressTensor *s);
double stress_max_shear(const StressTensor *s);
double stress_hydrostatic(const StressTensor *s);
double strain_energy_density(const StressTensor *s, const StrainTensor *e);

/* L5: Fatigue Life Prediction Models */
double coffin_manson_life(double d_ep, double ef_prime, double c);
double coffin_manson_total_life(double d_etot,
    double sf_prime, double E, double b,
    double ef_prime, double c);
double morrow_life(double d_etot,
    double sf_prime, double sig_mean, double E,
    double b, double ef_prime, double c);
double swt_life(double d_etot,
    double sf_prime, double sig_max, double E, double b);
double basquin_life(double sigma_a, double sf_prime, double b);

/* L7: Solder Joint Reliability (Application-Specific) */
double solder_sac305_life(double d_ep);
double solder_sn63pb37_life(double shear_strain_range);
double solder_darveaux_life(double Ld, double da,
    double dT, double h, double a);
double solder_engelmaier_life(double dD, double F,
    double Ld, double h, double da, double dT);
double solder_shear_strain(double Ld, double da,
    double dT, double h);

/* L5: Weibull Reliability Statistics */
double weibull_pdf(double x, double beta, double eta, double gamma);
double weibull_cdf(double x, double beta, double eta, double gamma);
double weibull_reliability(double x, double beta, double eta, double gamma);
double weibull_failure_rate(double x, double beta, double eta, double gamma);
double weibull_n50(double beta, double eta, double gamma);
double weibull_b10(double beta, double eta, double gamma);
void weibull_fit_ls(double *data, unsigned n,
    double *beta, double *eta);

/* L6: Package Warpage (Classic Bimaterial Problem) */
double package_warpage_max(double E, double da,
    double dT, double L, double t_sub, double t_mold);
double package_warpage_curvature(double E_sub, double E_mold,
    double t_sub, double t_mold, double da, double dT);
double bimaterial_curvature(double E1, double E2,
    double t1, double t2, double a1, double a2, double dT);

/* L6: Delamination & Fracture */
double delamination_energy_release_rate(double Gc, double sigma,
    double a, double E);
double interfacial_stress_singularity(double E1, double E2,
    double nu1, double nu2, double alpha, double beta);

/* L6: Die Crack Analysis */
double die_crack_K(double sigma, double a, double Y);
double die_strength_weibull(double area_ratio, double sigma_0, double m);
double wirebond_pull_strength(double F, double d_wire, double UTS);
double wirebond_shear_strength(double F, double d_ball, double tau);
double ball_shear_force(double d_ball_um, double tau_MPa);

/* Stress-Strain Tensor Operations */
void stress_to_principal(const StressTensor *s,
    double *s1, double *s2, double *s3);
void stress_to_strain(const StressTensor *s, double E, double nu,
    StrainTensor *e);
void strain_to_stress(const StrainTensor *e, double E, double nu,
    StressTensor *s);
double effective_stress_plane(double sx, double sy, double txy);

#endif
