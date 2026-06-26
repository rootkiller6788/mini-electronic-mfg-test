#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "package_types.h"
#include "mechanical_reliability.h"

/* === L4: Thermal Stress-Strain (Hooke Law + Thermal Expansion) === */
double thermal_stress_biaxial(double E, double nu, double da, double dT)
{ return E * da * 1e-6 * dT / (1.0 - nu); }

double thermal_stress_triaxial(double E, double nu, double da, double dT)
{ return E * da * 1e-6 * dT / (1.0 - 2.0 * nu); }

double thermal_strain_free(double alpha, double dT)
{ return alpha * 1e-6 * dT; }

/* === L3: Stress Tensor Invariants === */
double stress_von_mises(const StressTensor *s)
{
    if (!s) return 0.0;
    double s1 = s->sx - s->sy, s2 = s->sy - s->sz, s3 = s->sz - s->sx;
    return sqrt(0.5*(s1*s1 + s2*s2 + s3*s3 + 6*(s->txy*s->txy + s->tyz*s->tyz + s->txz*s->txz)));
}

double stress_max_shear(const StressTensor *s)
{
    if (!s) return 0.0;
    double s1, s2, s3; stress_to_principal(s, &s1, &s2, &s3);
    return (s1 - s3) / 2.0;
}

double stress_hydrostatic(const StressTensor *s)
{
    if (!s) return 0.0;
    return (s->sx + s->sy + s->sz) / 3.0;
}

double strain_energy_density(const StressTensor *s, const StrainTensor *e)
{
    if (!s || !e) return 0.0;
    return 0.5 * (s->sx*e->ex + s->sy*e->ey + s->sz*e->ez + s->txy*e->gxy + s->tyz*e->gyz + s->txz*e->gxz);
}

/* === L5: Fatigue Life Prediction Models === */

/* Coffin-Manson: N_f = (epsilon_f_prime / delta_epsilon_p)^(1/c) */
double coffin_manson_life(double d_ep, double efp, double c)
{
    if (d_ep <= 0.0 || efp <= 0.0 || c >= 0.0) return -1.0;
    return pow(efp / d_ep, 1.0 / (-c));
}

/* Total strain life: delta_eps/2 = sigma_f/E*(2N)^b + eps_f*(2N)^c */
double coffin_manson_total_life(double det, double sfp, double E, double b, double efp, double c)
{
    if (det <= 0.0 || sfp <= 0.0 || E <= 0.0 || efp <= 0.0) return -1.0;
    double Nf = 1e3;
    for (int iter = 0; iter < 100; iter++) {
        double eps_calc = sfp/E * pow(2*Nf, b) + efp * pow(2*Nf, c);
        double f_val = eps_calc - det/2.0;
        double df = sfp/E*b*pow(2*Nf,b-1)*2 + efp*c*pow(2*Nf,c-1)*2;
        if (fabs(df) < 1e-30) break;
        double dN = -f_val / df;
        double alpha_nr = 1.0;
        double N_new = Nf + alpha_nr * dN;
        if (N_new <= 0) N_new = Nf * 0.5;
        if (fabs(N_new - Nf) < 1e-6) break;
        Nf = N_new;
    }
    return Nf;
}

/* Morrow: mean stress correction */
double morrow_life(double det, double sfp, double sm, double E, double b, double efp, double c)
{
    if (det <= 0.0 || sfp <= 0.0 || E <= 0.0) return -1.0;
    double sfp_corr = sfp - sm;
    if (sfp_corr <= 0.0) sfp_corr = sfp * 0.1;
    return coffin_manson_total_life(det, sfp_corr, E, b, efp, c);
}

/* Smith-Watson-Topper: sigma_max * delta_eps * E = (sigma_f)^2*(2N)^(2b) + sigma_f*eps_f*E*(2N)^(b+c) */
double swt_life(double det, double sfp, double smax, double E, double b)
{
    if (det <= 0.0 || sfp <= 0.0 || E <= 0.0) return -1.0;
    double swt_param = smax * det * E;
    if (swt_param <= 0.0) return -1.0;
    return 0.5 * pow(swt_param / (sfp*sfp), 1.0/(2.0*b));
}

/* Basquin (high-cycle fatigue): sigma_a = sigma_f*(2N)^b */
double basquin_life(double sa, double sfp, double b)
{
    if (sa <= 0.0 || sfp <= 0.0 || b >= 0.0) return -1.0;
    return 0.5 * pow(sa / sfp, 1.0/b);
}

/* === L7: Solder Joint Fatigue (Application-Specific) === */

/* SAC305: Engelmaier model, fitted constants from IPC-9701 */
double solder_sac305_life(double d_ep)
{
    if (d_ep <= 0.0) return -1.0;
    return 0.5 * pow(0.325 / d_ep, 1.0/0.442);
}

/* Sn63Pb37: classic Coffin-Manson for eutectic SnPb */
double solder_sn63pb37_life(double shear_strain_range)
{
    if (shear_strain_range <= 0.0) return -1.0;
    return 0.5 * pow(0.65 / shear_strain_range, 1.0/0.49);
}

/* Darveaux model for BGA solder joint fatigue */
double solder_darveaux_life(double Ld, double da, double dT, double h, double a)
{
    if (Ld <= 0.0 || h <= 0.0) return -1.0;
    double gamma = Ld * da * 1e-6 * dT / h;
    double Wp = a * gamma * h;
    if (Wp <= 0.0) return 1e9;
    return 0.5 * pow(0.0015 / Wp, 1.0/0.6) + 0.5 * pow(0.02 / Wp, 1.0/0.3);
}

/* Engelmaier model: Nf = 0.5*(delta_D/(2*eps_f))^(1/c) */
double solder_engelmaier_life(double dD, double F, double Ld, double h, double da, double dT)
{
    (void)dD;
    if (Ld <= 0.0 || h <= 0.0) return -1.0;
    double gamma = F * Ld * da * 1e-6 * dT / h;
    double c = -0.442 - 6e-4 * (dT - 20.0) + 1.74e-2 * log(1.0 + F);
    if (c >= 0.0) c = -0.1;
    return 0.5 * pow(gamma / 0.65, 1.0/c);
}

double solder_shear_strain(double Ld, double da, double dT, double h)
{
    if (h <= 0.0) return -1.0;
    return Ld * da * 1e-6 * dT / h;
}

/* === L5: Weibull Reliability Statistics === */

double weibull_pdf(double x, double beta, double eta, double gamma)
{
    if (x <= gamma || eta <= 0.0 || beta <= 0.0) return 0.0;
    double t = (x - gamma) / eta;
    return (beta/eta) * pow(t, beta-1.0) * exp(-pow(t, beta));
}

double weibull_cdf(double x, double beta, double eta, double gamma)
{
    if (x <= gamma) return 0.0;
    if (eta <= 0.0 || beta <= 0.0) return 0.0;
    return 1.0 - exp(-pow((x - gamma)/eta, beta));
}

double weibull_reliability(double x, double beta, double eta, double gamma)
{
    return 1.0 - weibull_cdf(x, beta, eta, gamma);
}

double weibull_failure_rate(double x, double beta, double eta, double gamma)
{
    if (x <= gamma || eta <= 0.0 || beta <= 0.0) return 0.0;
    double t = (x - gamma) / eta;
    return (beta / eta) * pow(t, beta - 1.0);
}

double weibull_n50(double beta, double eta, double gamma)
{
    if (eta <= 0.0 || beta <= 0.0) return -1.0;
    return gamma + eta * pow(-log(0.5), 1.0/beta);
}

double weibull_b10(double beta, double eta, double gamma)
{
    if (eta <= 0.0 || beta <= 0.0) return -1.0;
    return gamma + eta * pow(-log(0.9), 1.0/beta);
}

/* Weibull parameter fitting via least squares on ln(-ln(1-F)) vs ln(x-gamma) */
void weibull_fit_ls(double *data, unsigned n, double *beta, double *eta)
{
    if (!data || n < 3 || !beta || !eta) return;
    double sum_x = 0, sum_y = 0, sum_xy = 0, sum_x2 = 0;
    for (unsigned i = 0; i < n; i++) {
        double F = ((double)i + 0.3) / ((double)n + 0.4);
        double xi = log(data[i]);
        double yi = log(-log(1.0 - F));
        sum_x += xi; sum_y += yi; sum_xy += xi*yi; sum_x2 += xi*xi;
    }
    double b = (n*sum_xy - sum_x*sum_y) / (n*sum_x2 - sum_x*sum_x);
    double a = (sum_y - b*sum_x) / n;
    if (b <= 0.0) b = 1.0;
    *beta = b;
    *eta = exp(-a / b);
}

/* === L6: Package Warpage (Bimaterial Thermo-Mechanics) === */

/* Timoshenko bimaterial strip curvature */
double bimaterial_curvature(double E1, double E2, double t1, double t2, double a1, double a2, double dT)
{
    if (E1 <= 0 || E2 <= 0 || t1 <= 0 || t2 <= 0) return 0.0;
    double da = (a2 - a1) * 1e-6;
    double m = t2 / t1;
    double n = E2 / E1;
    double num = 6.0 * da * dT * (1.0 + m) * (1.0 + m);
    double den = t1 * (3.0*(1.0+m)*(1.0+m) + (1.0+m*n)*(m*m + 1.0/(m*n)));
    if (fabs(den) < 1e-15) return 0.0;
    return num / den;
}

double package_warpage_curvature(double Es, double Em, double ts, double tm, double da, double dT)
{
    return bimaterial_curvature(Es, Em, ts, tm, 0, da, dT);
}

/* Max warpage displacement: w_max = kappa * L^2 / 8 (simply supported) */
double package_warpage_max(double E, double da, double dT, double L, double ts, double tm)
{
    double kappa = package_warpage_curvature(E, E, ts, tm, da, dT);
    return fabs(kappa) * L * L / 8.0;
}

/* === L6: Delamination & Fracture === */

/* Energy release rate for edge delamination: G = sigma^2 * a / E */
double delamination_energy_release_rate(double Gc, double sigma, double a, double E)
{
    if (E <= 0.0) return 0.0;
    double G = sigma * sigma * a / E;
    return G / Gc;
}

/* Interfacial stress singularity exponent (Dundurs parameters) */
double interfacial_stress_singularity(double E1, double E2, double nu1, double nu2, double alpha, double beta)
{
    (void)alpha; (void)beta;
    double mu1 = E1/(2*(1+nu1)), mu2 = E2/(2*(1+nu2));
    double kappa1 = 3-4*nu1, kappa2 = 3-4*nu2;
    double eps = 1/(2*M_PI) * log((mu2*kappa1+mu1)/(mu1*kappa2+mu2));
    return eps;
}

/* === L6: Die Crack Analysis === */
double die_crack_K(double sigma, double a, double Y)
{
    if (a <= 0.0) return 0.0;
    return Y * sigma * sqrt(M_PI * a);
}

/* Die strength follows Weibull statistics due to flaw distribution */
double die_strength_weibull(double ar, double s0, double m)
{
    if (ar <= 0.0 || s0 <= 0.0 || m <= 0.0) return -1.0;
    return s0 * pow(ar, -1.0/m);
}

/* Wire bond pull test: F = UTS * A_wire */
double wirebond_pull_strength(double F, double dw, double UTS)
{
    if (dw <= 0.0) return 0.0;
    double A = M_PI * dw * dw * 0.25e-12;
    return F / (A * 1e6) / UTS;
}

/* Ball shear test: F = tau * A_ball */
double wirebond_shear_strength(double F, double db, double tau)
{
    if (db <= 0.0 || tau <= 0.0) return 0.0;
    double A = M_PI * db * db * 0.25e-12;
    return F / (A * 1e6) / tau;
}

double ball_shear_force(double db_um, double tau_MPa)
{
    if (db_um <= 0.0) return 0.0;
    double A = M_PI * db_um * db_um * 0.25;
    return tau_MPa * A * 1e-3;
}

/* === Stress-Strain Tensor Operations === */

/* Compute principal stresses via eigenvalue of 3x3 symmetric matrix */
void stress_to_principal(const StressTensor *s, double *s1, double *s2, double *s3)
{
    if (!s || !s1 || !s2 || !s3) return;
    double I1 = s->sx + s->sy + s->sz;
    double I2 = s->sx*s->sy + s->sy*s->sz + s->sz*s->sx - s->txy*s->txy - s->tyz*s->tyz - s->txz*s->txz;
    double I3 = s->sx*s->sy*s->sz + 2*s->txy*s->tyz*s->txz - s->sx*s->tyz*s->tyz - s->sy*s->txz*s->txz - s->sz*s->txy*s->txy;
    double p = I1 / 3.0;
    double q = I2 - 3.0*p*p;
    double r = I3 - p*I2 + 2.0*p*p*p;
    double R = sqrt(fmax(0.0, -q*q*q/27.0));
    double phi = acos(package_clamp(0.5*r/R, -1.0, 1.0)) / 3.0;
    double fac = 2.0 * sqrt(fmax(0.0, -q/3.0));
    *s1 = p + fac * cos(phi);
    *s2 = p + fac * cos(phi + 2.0*M_PI/3.0);
    *s3 = p + fac * cos(phi - 2.0*M_PI/3.0);
}

/* Generalized Hooke Law: strain = C^-1 * stress */
void stress_to_strain(const StressTensor *s, double E, double nu, StrainTensor *e)
{
    if (!s || !e || E <= 0.0) return;
    double G = E / (2.0 * (1.0 + nu));
    e->ex = (s->sx - nu*(s->sy + s->sz)) / E;
    e->ey = (s->sy - nu*(s->sx + s->sz)) / E;
    e->ez = (s->sz - nu*(s->sx + s->sy)) / E;
    e->gxy = s->txy / G;
    e->gyz = s->tyz / G;
    e->gxz = s->txz / G;
}

void strain_to_stress(const StrainTensor *e, double E, double nu, StressTensor *s)
{
    if (!e || !s || E <= 0.0) return;
    double G = E / (2.0 * (1.0 + nu));
    double lam = E * nu / ((1.0 + nu) * (1.0 - 2.0*nu));
    double mu = G;
    double ev = e->ex + e->ey + e->ez;
    s->sx = lam * ev + 2.0 * mu * e->ex;
    s->sy = lam * ev + 2.0 * mu * e->ey;
    s->sz = lam * ev + 2.0 * mu * e->ez;
    s->txy = mu * e->gxy;
    s->tyz = mu * e->gyz;
    s->txz = mu * e->gxz;
}

/* Plane stress von Mises: sqrt(sx^2 - sx*sy + sy^2 + 3*txy^2) */
double effective_stress_plane(double sx, double sy, double txy)
{
    return sqrt(sx*sx - sx*sy + sy*sy + 3.0*txy*txy);
}
