#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "thermal_package.h"

void thermal_network_init(ThermalResistanceNetwork *net, unsigned nodes)
{
    if (!net) return;
    memset(net, 0, sizeof(*net));
    net->node_count = nodes;
    unsigned me = nodes * (nodes - 1) / 2;
    net->edge_src = calloc(me, sizeof(unsigned));
    net->edge_dst = calloc(me, sizeof(unsigned));
    net->edge_conductance = calloc(me, sizeof(double));
    net->node_power = calloc(nodes, sizeof(double));
    net->node_temp = calloc(nodes, sizeof(double));
}

void thermal_network_free(ThermalResistanceNetwork *net)
{
    if (!net) return;
    free(net->edge_src); free(net->edge_dst);
    free(net->edge_conductance);
    free(net->node_power); free(net->node_temp);
    memset(net, 0, sizeof(*net));
}

void thermal_network_add_edge(ThermalResistanceNetwork *net,
    unsigned src, unsigned dst, double r_th)
{
    if (!net || src >= net->node_count || dst >= net->node_count) return;
    if (r_th <= 0.0) return;
    unsigned me = net->node_count * (net->node_count - 1) / 2;
    if (net->edge_count >= me) return;
    unsigned e = net->edge_count++;
    net->edge_src[e] = src;
    net->edge_dst[e] = dst;
    net->edge_conductance[e] = 1.0 / r_th;
}

/* Direct solver: Build conductance matrix G, solve G*T = Q via Gaussian elimination */
int thermal_network_solve_direct(ThermalResistanceNetwork *net, double *sol)
{
    if (!net || !sol || net->node_count == 0 || net->node_count > 256) return -1;
    unsigned n = net->node_count;
    double *A = calloc(n * n, sizeof(double));
    double *b = calloc(n, sizeof(double));
    if (!A || !b) { free(A); free(b); return -3; }
    for (unsigned e = 0; e < net->edge_count; e++) {
        unsigned i = net->edge_src[e], j = net->edge_dst[e];
        double g = net->edge_conductance[e];
        A[i * n + i] += g; A[j * n + j] += g;
        A[i * n + j] -= g; A[j * n + i] -= g;
    }
    A[0] = 1.0; for (unsigned j = 1; j < n; j++) A[j] = 0.0; b[0] = 0.0;
    for (unsigned i = 1; i < n; i++) b[i] = net->node_power[i];
    for (unsigned k = 0; k < n; k++) {
        unsigned mr = k; double mv = fabs(A[k * n + k]);
        for (unsigned i = k + 1; i < n; i++)
            if (fabs(A[i * n + k]) > mv) { mv = fabs(A[i * n + k]); mr = i; }
        if (mv < 1e-15) { free(A); free(b); return -4; }
        if (mr != k) {
            for (unsigned j = 0; j < n; j++) {
                double t = A[k * n + j]; A[k * n + j] = A[mr * n + j]; A[mr * n + j] = t; }
            double t = b[k]; b[k] = b[mr]; b[mr] = t; }
        for (unsigned i = k + 1; i < n; i++) {
            double f = A[i * n + k] / A[k * n + k];
            for (unsigned j = k; j < n; j++) A[i * n + j] -= f * A[k * n + j];
            b[i] -= f * b[k]; }
    }
    for (int i = n - 1; i >= 0; i--) {
        double s = b[i];
        for (unsigned j = i + 1; j < n; j++) s -= A[i * n + j] * sol[j];
        sol[i] = s / A[i * n + i]; }
    free(A); free(b); return 0;
}

/* Jacobi iterative solver for larger networks */
int thermal_network_solve_iterative(ThermalResistanceNetwork *net, double *sol, double tol, unsigned max_iter)
{
    if (!net || !sol || net->node_count == 0) return -1;
    unsigned n = net->node_count;
    double *To = calloc(n, sizeof(double));
    double *Tn = calloc(n, sizeof(double));
    if (!To || !Tn) { free(To); free(Tn); return -3; }
    for (unsigned iter = 0; iter < max_iter; iter++) {
        Tn[0] = 0.0;
        for (unsigned i = 1; i < n; i++) {
            double gs = 0.0, gts = 0.0;
            for (unsigned e = 0; e < net->edge_count; e++) {
                if (net->edge_src[e] == i) { gs += net->edge_conductance[e]; gts += net->edge_conductance[e] * To[net->edge_dst[e]]; }
                else if (net->edge_dst[e] == i) { gs += net->edge_conductance[e]; gts += net->edge_conductance[e] * To[net->edge_src[e]]; }
            }
            Tn[i] = (net->node_power[i] + gts) / (gs + 1e-12);
        }
        double err = 0.0;
        for (unsigned i = 0; i < n; i++) { double d = fabs(Tn[i] - To[i]); if (d > err) err = d; }
        memcpy(To, Tn, n * sizeof(double));
        if (err < tol) break;
    }
    memcpy(sol, Tn, n * sizeof(double));
    free(To); free(Tn); return 0;
}

double thermal_network_max_temp(const ThermalResistanceNetwork *net)
{
    if (!net || net->node_count == 0) return 0.0;
    double Tm = net->node_temp[0];
    for (unsigned i = 1; i < net->node_count; i++) if (net->node_temp[i] > Tm) Tm = net->node_temp[i];
    return Tm;
}

double thermal_network_junction_temp(const ThermalResistanceNetwork *net, unsigned jn, double Ta)
{
    if (!net || jn >= net->node_count) return Ta;
    return net->node_temp[jn];
}

void compact_thermal_model_from_measurement(CompactThermalModel *ctm,
    double P, double Tj, double Tc, double Tb, double Ta)
{
    if (!ctm || P <= 0.0) return;
    ctm->theta_ja = (Tj - Ta) / P;
    ctm->theta_jc = (Tj - Tc) / P;
    ctm->theta_jb = (Tj - Tb) / P;
    ctm->theta_ca = (Tc - Ta) / P;
    ctm->psi_jt = (Tj - Tc) / P;
    ctm->psi_jb = (Tj - Tb) / P;
}

double compact_thermal_junction_temp(const CompactThermalModel *ctm, double P, double Ta)
{
    if (!ctm) return Ta;
    return Ta + P * ctm->theta_ja;
}

double compact_thermal_case_temp(const CompactThermalModel *ctm, double P, double Ta)
{
    if (!ctm) return Ta;
    return Ta + P * (ctm->theta_ja - ctm->theta_jc);
}

/* Thermal FDM Grid - 3D finite difference heat equation solver */
void thermal_fdm_init(ThermalFDMGrid *g, unsigned nx, unsigned ny, unsigned nz, double lx, double ly, double lz)
{
    if (!g || nx < 1 || ny < 1 || nz < 1) return;
    memset(g, 0, sizeof(*g));
    g->nx = nx; g->ny = ny; g->nz = nz;
    g->dx = lx / nx; g->dy = ly / ny; g->dz = lz / nz;
    unsigned N = nx * ny * nz;
    g->temperature = calloc(N, sizeof(double));
    g->thermal_conductivity = calloc(N, sizeof(double));
    g->heat_generation = calloc(N, sizeof(double));
    g->dt = 0.001; g->ambient_temp = 25.0;
    g->htc_top = 10.0; g->htc_bottom = 10.0; g->htc_side = 10.0;
}

void thermal_fdm_free(ThermalFDMGrid *g)
{
    if (!g) return;
    free(g->temperature); free(g->thermal_conductivity);
    free(g->heat_generation); memset(g, 0, sizeof(*g));
}

void thermal_fdm_set_uniform_k(ThermalFDMGrid *g, double k)
{
    if (!g) return;
    unsigned N = g->nx * g->ny * g->nz;
    for (unsigned i = 0; i < N; i++) g->thermal_conductivity[i] = k;
}

void thermal_fdm_set_region_k(ThermalFDMGrid *g, unsigned x0, unsigned x1, unsigned y0, unsigned y1, unsigned z0, unsigned z1, double k)
{
    if (!g) return;
    if (x1 > g->nx) x1 = g->nx;
    if (y1 > g->ny) y1 = g->ny;
    if (z1 > g->nz) z1 = g->nz;
    for (unsigned iz = z0; iz < z1; iz++) for (unsigned iy = y0; iy < y1; iy++) for (unsigned ix = x0; ix < x1; ix++)
        g->thermal_conductivity[(iz * g->ny + iy) * g->nx + ix] = k;
}

void thermal_fdm_set_heat_source(ThermalFDMGrid *g, unsigned x0, unsigned x1, unsigned y0, unsigned y1, unsigned z0, unsigned z1, double q)
{
    if (!g) return;
    if (x1 > g->nx) x1 = g->nx;
    if (y1 > g->ny) y1 = g->ny;
    if (z1 > g->nz) z1 = g->nz;
    for (unsigned iz = z0; iz < z1; iz++) for (unsigned iy = y0; iy < y1; iy++) for (unsigned ix = x0; ix < x1; ix++)
        g->heat_generation[(iz * g->ny + iy) * g->nx + ix] = q;
}

int thermal_fdm_step(ThermalFDMGrid *g)
{
    if (!g || g->nx < 2 || g->ny < 2 || g->nz < 2) return -1;
    unsigned nx = g->nx, ny = g->ny, nz = g->nz;
    double idx2 = 1.0/(g->dx*g->dx), idy2 = 1.0/(g->dy*g->dy), idz2 = 1.0/(g->dz*g->dz);
    unsigned N = nx * ny * nz;
    double *T = g->temperature, *k = g->thermal_conductivity, *q = g->heat_generation;
    double *Tnew = calloc(N, sizeof(double));
    if (!Tnew) return -3;
    for (unsigned iz = 1; iz < nz - 1; iz++) {
        for (unsigned iy = 1; iy < ny - 1; iy++) {
            for (unsigned ix = 1; ix < nx - 1; ix++) {
                unsigned idx = (iz * ny + iy) * nx + ix;
                double ke = (k[idx] + k[(iz*ny+iy)*nx+ix+1]) * 0.5;
                double kw = (k[idx] + k[(iz*ny+iy)*nx+ix-1]) * 0.5;
                double kn = (k[idx] + k[(iz*ny+iy+1)*nx+ix]) * 0.5;
                double ks = (k[idx] + k[(iz*ny+iy-1)*nx+ix]) * 0.5;
                double kt = (k[idx] + k[((iz+1)*ny+iy)*nx+ix]) * 0.5;
                double kb = (k[idx] + k[((iz-1)*ny+iy)*nx+ix]) * 0.5;
                double d2x = (ke*(T[(iz*ny+iy)*nx+ix+1]-T[idx])-kw*(T[idx]-T[(iz*ny+iy)*nx+ix-1]))*idx2;
                double d2y = (kn*(T[(iz*ny+iy+1)*nx+ix]-T[idx])-ks*(T[idx]-T[(iz*ny+iy-1)*nx+ix]))*idy2;
                double d2z = (kt*(T[((iz+1)*ny+iy)*nx+ix]-T[idx])-kb*(T[idx]-T[((iz-1)*ny+iy)*nx+ix]))*idz2;
                Tnew[idx] = T[idx] + g->dt * (d2x + d2y + d2z + q[idx]) / 1000.0;
            }}}
    double Ta = g->ambient_temp;
    for (unsigned iy = 0; iy < ny; iy++) for (unsigned ix = 0; ix < nx; ix++) {
        unsigned it = ((nz-1)*ny+iy)*nx+ix, ib = (0*ny+iy)*nx+ix;
        Tnew[it] = T[it] - g->dt * g->htc_top * (T[it] - Ta) / (g->dz * 1000.0);
        Tnew[ib] = T[ib] - g->dt * g->htc_bottom * (T[ib] - Ta) / (g->dz * 1000.0);
    }
    memcpy(g->temperature, Tnew, N * sizeof(double));
    free(Tnew); return 0;
}

int thermal_fdm_solve_steady(ThermalFDMGrid *g, double tol, unsigned max_iter)
{
    if (!g) return -1;
    unsigned N = g->nx * g->ny * g->nz;
    for (unsigned iter = 0; iter < max_iter; iter++) {
        double *Told = calloc(N, sizeof(double));
        memcpy(Told, g->temperature, N * sizeof(double));
        if (thermal_fdm_step(g) != 0) { free(Told); return -2; }
        double err = 0.0;
        for (unsigned i = 0; i < N; i++) { double d = fabs(g->temperature[i] - Told[i]); if (d > err) err = d; }
        free(Told);
        if (err < tol) break;
    }
    return 0;
}

double thermal_fdm_max_temp(const ThermalFDMGrid *g)
{
    if (!g) return 0.0;
    unsigned N = g->nx * g->ny * g->nz;
    double Tm = g->temperature[0];
    for (unsigned i = 1; i < N; i++) if (g->temperature[i] > Tm) Tm = g->temperature[i];
    return Tm;
}

double thermal_fdm_temp_at(const ThermalFDMGrid *g, unsigned ix, unsigned iy, unsigned iz)
{
    if (!g || ix >= g->nx || iy >= g->ny || iz >= g->nz) return 0.0;
    return g->temperature[(iz * g->ny + iy) * g->nx + ix];
}

/* Engineering formulas: spreading, via, TIM, heatsink, convection, radiation */
double thermal_spreading_resistance(double As, double Ap, double t, double k)
{
    if (As <= 0.0 || Ap <= 0.0 || k <= 0.0 || As > Ap) return -1.0;
    double a = sqrt(As / M_PI), b = sqrt(Ap / M_PI), eps = a / b;
    if (eps >= 1.0) return t / (k * As);
    double psi = 1.0 - 1.4098*eps + 0.3441*eps*eps*eps + 0.0435*eps*eps*eps*eps*eps;
    return psi / (M_PI * k * a);
}

double thermal_via_resistance(double D, double L, double k, unsigned N)
{
    if (D <= 0.0 || L <= 0.0 || k <= 0.0 || N == 0) return -1.0;
    return L / (k * M_PI * D * D / 4.0 * (double)N);
}

double thermal_tim_resistance(double k, double area, double blt)
{
    if (k <= 0.0 || area <= 0.0 || blt < 0.0) return -1.0;
    return blt / (k * area);
}

double heatsink_thermal_resistance(double L, double W, double Hf, unsigned Nf, double tb, double k, double h)
{
    if (L <= 0.0 || W <= 0.0 || k <= 0.0 || h <= 0.0) return -1.0;
    double R_base = tb / (k * L * W);
    double tf = W / (2.0 * (double)Nf);
    if (tf <= 0.0) return R_base;
    double m = sqrt(2.0 * h / (k * tf));
    double eta = tanh(m * Hf) / (m * Hf);
    double R_fin = 1.0 / (h * 2.0 * (L + tf) * Hf * eta * (double)Nf);
    return R_base + R_fin;
}

double forced_convection_htc(double v, double Lc)
{
    if (Lc <= 0.0) return -1.0;
    if (v < 0.1) return 5.0 / Lc;
    return (10.45 - v + 10.0 * sqrt(v)) / Lc;
}

double natural_convection_htc(double dT, double Lc)
{
    if (Lc <= 0.0) return -1.0;
    if (dT < 0.0) dT = 0.0;
    return 1.32 * pow(dT / Lc, 0.25);
}

double radiation_htc(double eps, double Ts, double Ta)
{
    const double sigma = 5.670374419e-8;
    double Tsk = Ts + 273.15, Tak = Ta + 273.15;
    return eps * sigma * (Tsk*Tsk + Tak*Tak) * (Tsk + Tak);
}
