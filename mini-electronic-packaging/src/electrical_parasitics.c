#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "electrical_parasitics.h"

/* Wire Bond Inductance: L = (mu0/2pi)*ln(2h/r) * len [H] */
double wirebond_inductance(double len_um, double d_um, double h_um)
{
    if (len_um <= 0.0 || d_um <= 0.0 || h_um <= 0.0) return -1.0;
    double r = d_um * 0.5e-6;
    double h = h_um * 1e-6;
    double L = 2e-7 * len_um * 1e-6 * log(2.0 * h / r);
    return L * 1e9;
}

/* Wire Bond Resistance: R = rho * L / A */
double wirebond_resistance(double len_um, double d_um, double rho_nOhm_m)
{
    if (len_um <= 0.0 || d_um <= 0.0 || rho_nOhm_m <= 0.0) return -1.0;
    double A = M_PI * d_um * d_um * 0.25e-12;
    return rho_nOhm_m * len_um * 1e-15 / A;
}

/* Wire Bond Mutual Inductance: M = (mu0/2pi)*L1*ln((D+sqrt(D^2+H^2))/D)*/
double wirebond_mutual_inductance(double L1, double L2, double D, double H)
{
    (void)L2;
    if (L1 <= 0.0 || D <= 0.0) return -1.0;
    double M = 2e-7 * L1 * 1e-6 * log((D + sqrt(D*D + H*H)) / D);
    return M * 1e9;
}

/* Wire Bond Capacitance to ground plane: C = 2*pi*eps0*epsr/ln(2h/r) */
double wirebond_capacitance(double len_um, double d_um, double h_um, double eps_r)
{
    if (len_um <= 0.0 || d_um <= 0.0 || h_um <= 0.0) return -1.0;
    const double eps0 = 8.8541878128e-12;
    double r = d_um * 0.5e-6;
    double C = 2.0 * M_PI * eps0 * eps_r * len_um * 1e-6 / log(2.0 * h_um * 1e-6 / r);
    return C * 1e12;
}

/* Leadframe Inductance: L = (mu0*mu_r/2pi)*ln(2h/(w+t)) */
double leadframe_inductance(double L, double W, double T, double H)
{
    if (L <= 0.0 || W <= 0.0 || H <= 0.0) return -1.0;
    double r_eq = (W + T) / (2.0 * M_PI);
    double L_val = 2e-7 * L * 1e-6 * log(2.0 * H * 1e-6 / (r_eq * 1e-6));
    return L_val * 1e9;
}

double leadframe_resistance(double L, double W, double T, double rho)
{
    if (L <= 0.0 || W <= 0.0 || T <= 0.0 || rho <= 0.0) return -1.0;
    return rho * L * 1e-6 / (W * T * 1e-12) * 1e-3;
}

double leadframe_capacitance(double L, double W, double H, double eps_r)
{
    if (L <= 0.0 || W <= 0.0 || H <= 0.0) return -1.0;
    const double eps0 = 8.8541878128e-12;
    return eps0 * eps_r * L * 1e-6 * W * 1e-6 / (H * 1e-6) * 1e12;
}

/* BGA Via Inductance: L = 5.08*h*(ln(4h/d)+1) [nH] */
double bga_via_inductance(double L, double D)
{
    if (L <= 0.0 || D <= 0.0) return -1.0;
    return 5.08 * (L/1000.0) * (log(4.0 * L / D) + 1.0);
}

/* BGA Via Capacitance: C = 1.41*eps_r*h*D_pad/(D_anti-D_pad) [pF] */
double bga_via_capacitance(double Dp, double Da, double L, double er)
{
    if (Da <= Dp || Dp <= 0.0 || L <= 0.0) return -1.0;
    return 1.41 * er * (L/1000.0) * (Dp/1000.0) / ((Da-Dp)/1000.0);
}

/* BGA Ball Inductance: L = mu0*h/(2*pi)*ln(4h/d) for h>>d */
double bga_ball_inductance(double D, double H)
{
    if (D <= 0.0 || H <= 0.0) return -1.0;
    return 2e-7 * H * 1e-6 * log(4.0*H / D) * 1e9;
}

double bga_ball_resistance(double D, double rho_nOhm_m)
{
    if (D <= 0.0 || rho_nOhm_m <= 0.0) return -1.0;
    double A = M_PI * D*D * 0.25e-12;
    return rho_nOhm_m * D * 1e-6 / A * 1e-3;
}

double solder_bump_resistance(double D, double rho)
{
    if (D <= 0.0 || rho <= 0.0) return -1.0;
    double A = M_PI * D*D * 0.25e-12;
    return rho * D * 1e-15 / A;
}

double solder_bump_inductance(double D, double H)
{
    if (D <= 0.0 || H <= 0.0) return -1.0;
    return 2e-7 * H * 1e-6 * log(4.0*H/D) * 1e9;
}

/* TSV Parasitics - 3D IC Interconnect */
double tsv_resistance(double D, double L, double rho)
{
    if (D <= 0.0 || L <= 0.0 || rho <= 0.0) return -1.0;
    double A = M_PI * D*D * 0.25e-12;
    return rho * L * 1e-15 / A;
}

double tsv_inductance(double D, double L)
{
    if (D <= 0.0 || L <= 0.0) return -1.0;
    return 2e-7 * L * 1e-6 * log(4.0*L/D) * 1e9;
}

/* TSV Capacitance: Cylindrical capacitor C = 2*pi*eps0*epsr*L/ln(b/a) */
double tsv_capacitance(double D, double tox, double L, double er)
{
    if (D <= 0.0 || tox <= 0.0 || L <= 0.0) return -1.0;
    const double eps0 = 8.8541878128e-12;
    double a = D/2.0, b = a + tox;
    return 2.0 * M_PI * eps0 * er * L * 1e-6 / log(b/a) * 1e12;
}

/* TSV Depletion Capacitance for Si substrate (MOS effect) */
double tsv_depletion_capacitance(double D, double tox, double L, double Na, double Vbias, double esi)
{
    if (D <= 0.0 || tox <= 0.0 || L <= 0.0) return -1.0;
    const double eps0 = 8.8541878128e-12;
    const double q = 1.602176634e-19;
    double phi_f = 0.0259 * log(Na / 1.5e16);
    double W_dep = sqrt(2.0 * eps0 * esi * (2.0*phi_f + fabs(Vbias)) / (q * Na));
    double a = D/2.0 + tox, b = a + W_dep;
    return 2.0 * M_PI * eps0 * esi * L * 1e-6 / log(b/a) * 1e12;
}

/* Microstrip Impedance (Hammerstad-Jensen) */
double microstrip_impedance(double w, double h, double t, double er)
{
    if (w <= 0.0 || h <= 0.0 || er < 1.0) return -1.0;
    double w_eff = w + t/M_PI * log(4.0*M_E / sqrt(t*t/(h*h) + 1e-12));
    double eta = 376.730313668;
    if (w_eff/h < 1.0) {
        double ee = (er+1)/2 + (er-1)/2*(1/sqrt(1+12*h/w_eff) + 0.04*(1-w_eff/h)*(1-w_eff/h));
        return eta/(2*M_PI*sqrt(ee)) * log(8*h/w_eff + w_eff/(4*h));
    } else {
        double ee = (er+1)/2 + (er-1)/2*(1/sqrt(1+12*h/w_eff));
        return eta/(sqrt(ee)) * 1/(w_eff/h + 1.393 + 0.667*log(w_eff/h+1.444));
    }
}

/* Stripline Impedance */
double stripline_impedance(double w, double b, double t, double er)
{
    if (w <= 0.0 || b <= 0.0 || er < 1.0) return -1.0;
    double x = t/b;
    double w_eff = w - (x < 0.25 ? 0 : b*x*(0.35-x)*(0.35-x));
    return 60.0/sqrt(er) * log(4.0*b/(0.67*M_PI*w_eff*(0.8+t/w_eff)));
}

/* Coplanar Waveguide Impedance */
double coplanar_waveguide_impedance(double w, double s, double h, double er)
{
    (void)h;
    if (w <= 0.0 || s <= 0.0) return -1.0;
    double k = w / (w + 2.0*s);
    double ee = (er + 1.0)/2.0;
    return 30.0*M_PI/sqrt(ee) * log(2.0*(1+sqrt(k))/(1-sqrt(k)))/M_PI;
}

/* S-parameter computation from RLGC parameters */
void rlgc_to_s_params(const RLGC_Parameter *r, double len, double f, double Z0,
    double *s11m, double *s11p, double *s21m, double *s21p)
{
    if (!r) return;
    double w = 2.0 * M_PI * f;
    double R = r->resistance, L = r->inductance, C = r->capacitance, G = r->conductance;
    double Zc_real = sqrt((sqrt((R*R+w*w*L*L)*(G*G+w*w*C*C)) + R*G - w*w*L*C)/(2*(G*G+w*w*C*C)));
    double gamma_real = sqrt(0.5*(R*G - w*w*L*C + sqrt((R*R+w*w*L*L)*(G*G+w*w*C*C))));
    double gamma_imag = sqrt(0.5*(-R*G + w*w*L*C + sqrt((R*R+w*w*L*L)*(G*G+w*w*C*C))));
    double Zc = fabs(Zc_real);
    if (Zc < 1e-12) Zc = Z0;
    double rho_mag = fabs((Zc - Z0)/(Zc + Z0));
    double e_gl = exp(-gamma_real * len);
    if (s11m) *s11m = rho_mag * (1.0 - e_gl*e_gl) / (1.0 - rho_mag*rho_mag*e_gl*e_gl);
    if (s11p) *s11p = atan2(0.0, 1.0);
    if (s21m) *s21m = (1.0 - rho_mag*rho_mag) * e_gl / (1.0 - rho_mag*rho_mag*e_gl*e_gl);
    if (s21p) *s21p = -gamma_imag * len;
}

double insertion_loss_db(double R, double L, double C, double G, double len, double f, double Z0)
{
    (void)f; (void)Z0;
    if (len <= 0.0) return 0.0;
    double alpha = 0.5 * (R*sqrt(C/L) + G*sqrt(L/C));
    return -20.0 * log10(exp(-alpha * len));
}

double return_loss_db(double R, double L, double C, double G, double len, double f, double Z0)
{
    if (len <= 0.0 || Z0 <= 0.0) return -100.0;
    double w = 2.0 * M_PI * f;
    double Zc = sqrt((R + w*L*1e-100)/(G + w*C*1e-100));
    double Gamma = (Zc - Z0)/(Zc + Z0);
    return -20.0 * log10(fabs(Gamma));
}

/* Crosstalk coefficient between two lines */
double crosstalk_coefficient(double M, double Ls, double Cm, double Cs)
{
    if (Ls <= 0.0 || Cs <= 0.0) return 0.0;
    double K_L = M / Ls;
    double K_C = Cm / Cs;
    return 0.25 * (K_L + K_C);
}

/* Simultaneous Switching Noise (SSN/SSO) */
double simultaneous_switching_noise(double Leff, double Ctot, double didt, unsigned N)
{
    (void)Ctot;
    if (Leff <= 0.0 || didt <= 0.0 || N == 0) return 0.0;
    return Leff * (double)N * didt;
}

/* Power Plane Impedance at resonance */
double power_plane_impedance(double Lp, double Cp, double Resr, double f)
{
    double w = 2.0 * M_PI * f;
    double Z = sqrt(Resr*Resr + (w*Lp - 1.0/(w*Cp+1e-15))*(w*Lp - 1.0/(w*Cp+1e-15)));
    return Z;
}

/* Multi-wire parasitic extraction */
void multi_wire_parasitics_init(MultiWireParasitics *mw, unsigned n)
{
    if (!mw || n == 0) return;
    memset(mw, 0, sizeof(*mw));
    mw->n_wires = n;
    mw->x_positions = calloc(n, sizeof(double));
    mw->y_positions = calloc(n, sizeof(double));
    mw->widths = calloc(n, sizeof(double));
    mw->heights = calloc(n, sizeof(double));
    mw->self_L = calloc(n, sizeof(double));
    mw->self_C = calloc(n, sizeof(double));
    mw->mutual_L = calloc(n, sizeof(double*));
    mw->mutual_C = calloc(n, sizeof(double*));
    for (unsigned i = 0; i < n; i++) {
        mw->mutual_L[i] = calloc(n, sizeof(double));
        mw->mutual_C[i] = calloc(n, sizeof(double));
    }
}

void multi_wire_parasitics_free(MultiWireParasitics *mw)
{
    if (!mw) return;
    free(mw->x_positions); free(mw->y_positions);
    free(mw->widths); free(mw->heights);
    free(mw->self_L); free(mw->self_C);
    for (unsigned i = 0; i < mw->n_wires; i++) {
        free(mw->mutual_L[i]); free(mw->mutual_C[i]);
    }
    free(mw->mutual_L); free(mw->mutual_C);
    memset(mw, 0, sizeof(*mw));
}

/* Compute self and mutual inductance using partial inductance formulas */
void multi_wire_parasitics_compute_L(MultiWireParasitics *mw)
{
    if (!mw) return;
    for (unsigned i = 0; i < mw->n_wires; i++) {
        double h = mw->height_over_plane;
        mw->self_L[i] = 2e-7 * log(2.0*h/(mw->widths[i]*0.5e-6)) * 1e9;
        for (unsigned j = 0; j < mw->n_wires; j++) {
            if (i == j) { mw->mutual_L[i][j] = mw->self_L[i]; continue; }
            double dx = mw->x_positions[i] - mw->x_positions[j];
            double dy = mw->y_positions[i] - mw->y_positions[j];
            double D = sqrt(dx*dx + dy*dy);
            mw->mutual_L[i][j] = 2e-7 * log(2.0*h/D) * 1e9;
        }}}

void multi_wire_parasitics_compute_C(MultiWireParasitics *mw)
{
    if (!mw) return;
    const double eps0 = 8.854e-12;
    for (unsigned i = 0; i < mw->n_wires; i++) {
        double h = mw->height_over_plane;
        mw->self_C[i] = 2.0*M_PI*eps0/log(2.0*h/(mw->widths[i]*0.5e-6)) * 1e12;
        for (unsigned j = 0; j < mw->n_wires; j++) {
            if (i == j) { mw->mutual_C[i][j] = mw->self_C[i]; continue; }
            double dx = mw->x_positions[i] - mw->x_positions[j];
            double dy = mw->y_positions[i] - mw->y_positions[j];
            double D = sqrt(dx*dx + dy*dy);
            mw->mutual_C[i][j] = M_PI*eps0/log(D/(mw->widths[i]*0.5e-6)) * 1e12;
        }}}

double multi_wire_effective_inductance(const MultiWireParasitics *mw, unsigned i)
{
    if (!mw || i >= mw->n_wires) return 0.0;
    double Leff = mw->self_L[i];
    for (unsigned j = 0; j < mw->n_wires; j++)
        if (j != i) Leff += mw->mutual_L[i][j];
    return Leff;
}

double multi_wire_loop_inductance(const MultiWireParasitics *mw, unsigned i, unsigned j)
{
    if (!mw || i >= mw->n_wires || j >= mw->n_wires) return 0.0;
    return mw->self_L[i] + mw->self_L[j] - 2.0 * mw->mutual_L[i][j];
}

/* S-parameter matrix operations */
void sparams_init(SParameterMatrix *sp, unsigned n, double z0)
{
    if (!sp || n == 0) return;
    memset(sp, 0, sizeof(*sp));
    sp->n_ports = n; sp->z0 = z0;
    sp->s_params_real = calloc(n, sizeof(double*));
    sp->s_params_imag = calloc(n, sizeof(double*));
    for (unsigned i = 0; i < n; i++) {
        sp->s_params_real[i] = calloc(n, sizeof(double));
        sp->s_params_imag[i] = calloc(n, sizeof(double));
    }
}

void sparams_free(SParameterMatrix *sp)
{
    if (!sp) return;
    for (unsigned i = 0; i < sp->n_ports; i++) {
        free(sp->s_params_real[i]); free(sp->s_params_imag[i]);
    }
    free(sp->s_params_real); free(sp->s_params_imag);
    memset(sp, 0, sizeof(*sp));
}

double sparams_insertion_loss(const SParameterMatrix *sp, unsigned in, unsigned out)
{
    if (!sp || in >= sp->n_ports || out >= sp->n_ports) return -100.0;
    double mag = sqrt(sp->s_params_real[out][in]*sp->s_params_real[out][in] + sp->s_params_imag[out][in]*sp->s_params_imag[out][in]);
    if (mag < 1e-15) return -100.0;
    return 20.0 * log10(mag);
}

double sparams_return_loss(const SParameterMatrix *sp, unsigned port)
{
    return sparams_insertion_loss(sp, port, port);
}

double sparams_isolation(const SParameterMatrix *sp, unsigned p1, unsigned p2)
{
    return sparams_insertion_loss(sp, p1, p2);
}
