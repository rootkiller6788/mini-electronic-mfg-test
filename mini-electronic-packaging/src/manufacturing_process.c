#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "package_types.h"
#include "manufacturing_process.h"

/* === Process Flow Management === */
void process_flow_init(ProcessFlow *flow, const char *name, unsigned n)
{
    if (!flow || n == 0) return;
    memset(flow, 0, sizeof(*flow));
    flow->name = name;
    flow->n_steps = n;
    flow->steps = calloc(n, sizeof(ProcessStepInfo));
}

void process_flow_free(ProcessFlow *flow)
{
    if (!flow) return;
    free(flow->steps);
    memset(flow, 0, sizeof(*flow));
}

void process_flow_set_step(ProcessFlow *flow, unsigned idx, ProcessStep step, double dur, double cost, double yield)
{
    if (!flow || idx >= flow->n_steps) return;
    flow->steps[idx].step = step;
    flow->steps[idx].duration = dur;
    flow->steps[idx].cost_per_unit = cost;
    flow->steps[idx].yield = yield;
    flow->steps[idx].defect_rate_ppm = (1.0 - yield) * 1e6;
}

double process_flow_cumulative_yield(const ProcessFlow *flow)
{
    if (!flow) return 0.0;
    double y = 1.0;
    for (unsigned i = 0; i < flow->n_steps; i++)
        y *= flow->steps[i].yield;
    return y;
}

double process_flow_total_cost(const ProcessFlow *flow)
{
    if (!flow) return 0.0;
    double c = 0.0;
    for (unsigned i = 0; i < flow->n_steps; i++)
        c += flow->steps[i].cost_per_unit;
    return c / process_flow_cumulative_yield(flow);
}

double process_flow_total_time(const ProcessFlow *flow)
{
    if (!flow) return 0.0;
    double t = 0.0;
    for (unsigned i = 0; i < flow->n_steps; i++)
        t += flow->steps[i].duration;
    return t;
}

double process_flow_throughput(const ProcessFlow *flow, double batch)
{
    if (!flow || batch <= 0.0) return 0.0;
    return batch / process_flow_total_time(flow) * 3600.0;
}

/* === Reflow Soldering === */
void reflow_profile_default(ReflowProfile *rp, ReflowType type)
{
    if (!rp) return;
    memset(rp, 0, sizeof(*rp));
    switch (type) {
    case REFLOW_CONVECTION:
        rp->preheat_ramp = 2.0; rp->soak_temp = 160.0;
        rp->soak_time = 90.0; rp->peak_temp = 245.0;
        rp->time_above_liquidus = 60.0; rp->cooling_rate = -3.0;
        break;
    case REFLOW_VAPOR_PHASE:
        rp->preheat_ramp = 3.0; rp->soak_temp = 200.0;
        rp->soak_time = 60.0; rp->peak_temp = 230.0;
        rp->time_above_liquidus = 45.0; rp->cooling_rate = -4.0;
        break;
    case REFLOW_IR:
        rp->preheat_ramp = 2.5; rp->soak_temp = 170.0;
        rp->soak_time = 80.0; rp->peak_temp = 250.0;
        rp->time_above_liquidus = 55.0; rp->cooling_rate = -2.5;
        break;
    case REFLOW_LASER:
        rp->preheat_ramp = 0.0; rp->soak_temp = 25.0;
        rp->soak_time = 0.0; rp->peak_temp = 280.0;
        rp->time_above_liquidus = 5.0; rp->cooling_rate = -100.0;
        break;
    }
}

bool reflow_profile_validate(const ReflowProfile *rp)
{
    if (!rp) return false;
    if (rp->peak_temp < 183.0 || rp->peak_temp > 300.0) return false;
    if (rp->time_above_liquidus < 10.0 || rp->time_above_liquidus > 180.0) return false;
    if (rp->cooling_rate > 0.0 || rp->cooling_rate < -10.0) return false;
    return true;
}

double reflow_time_above_liquidus(const ReflowProfile *rp)
{ return rp ? rp->time_above_liquidus : 0.0; }

double reflow_peak_duration(const ReflowProfile *rp, double Tth)
{
    if (!rp || rp->cooling_rate >= 0.0) return 0.0;
    return 2.0 * (rp->peak_temp - Tth) / fabs(rp->cooling_rate);
}

/* === Wire Bonding === */
double wirebond_strength_eval(const WireBondParams *wb, double dw, double UTS)
{
    if (!wb || dw <= 0.0) return 0.0;
    double A = M_PI * dw*dw * 0.25e-6;
    double Fmax = UTS * A;
    return (wb->force > Fmax) ? -1.0 : wb->force / Fmax;
}

double wirebond_tail_pull(double dw, double UTS)
{
    if (dw <= 0.0) return 0.0;
    return UTS * M_PI * dw*dw * 0.25;
}

double wirebond_loop_height(double span, double loop_factor)
{
    if (span <= 0.0 || loop_factor <= 0.0) return 0.0;
    return span * loop_factor;
}

double wirebond_min_pitch(double dw, double pad, double margin)
{ return dw + pad + margin; }

/* === Flip-Chip Assembly === */
double flipchip_standoff(double Db, double Hp, double Vs)
{
    if (Db <= 0.0 || Hp <= 0.0) return 0.0;
    double Vb = M_PI * Db*Db * Hp / 4.0;
    double Vtot = Vb + Vs;
    if (Vtot <= 0.0) return 0.0;
    return Hp * Vtot / Vb;
}

double flipchip_ufill_flow_time(double gap, double L, double visc, double angle)
{
    if (gap <= 0.0 || visc <= 0.0) return -1.0;
    double gamma = cos(angle);
    if (gamma <= 0.0) return 1e9;
    return 6.0 * visc * L*L / (gap*gap * gamma * 0.072);
}

double flipchip_tcb_force(unsigned Nb, double Fp)
{ return (double)Nb * Fp; }

/* === Transfer Molding === */
double molding_clamp_force(double Pc, double Ap)
{ return Pc * Ap; }

double molding_fill_time(double Vc, double Ag, double Pi, double visc)
{
    if (Ag <= 0.0 || Pi <= 0.0 || visc <= 0.0) return -1.0;
    return 8.0 * visc * Vc / (M_PI * Ag*Ag * Pi);
}

double molding_cure_degree(double t, double T, double Ea, double A)
{
    double R = 8.314;
    double k = A * exp(-Ea / (R * (T + 273.15)));
    return 1.0 - exp(-k * t);
}

double molding_warpage(double da, double dT, double L, double t, double E)
{
    (void)E;
    if (t <= 0.0) return 0.0;
    double kappa = 6.0 * da * 1e-6 * dT / t;
    return kappa * L*L / 8.0;
}

/* === Singulation / Dicing === */
double singulation_kerf_width(double tb, double runout, double defl)
{ return tb + runout + defl; }

double singulation_feed_rate(double rpm, double Db, double kerf)
{
    (void)kerf;
    if (Db <= 0.0) return 0.0;
    return M_PI * Db * rpm / 60.0 * 0.001;
}

int singulation_chips_per_wafer(double Dw, double dx, double dy, double kerf)
{
    if (Dw <= 0.0 || dx <= 0.0 || dy <= 0.0) return 0;
    double r = Dw / 2.0;
    int nx = (int)(Dw / (dx + kerf));
    int ny = (int)(Dw / (dy + kerf));
    int n = 0;
    for (int iy = 0; iy < ny; iy++) {
        for (int ix = 0; ix < nx; ix++) {
            double x = (ix + 0.5) * (dx + kerf) - r;
            double y = (iy + 0.5) * (dy + kerf) - r;
            if (x*x + y*y <= r*r) n++;
        }
    }
    return n;
}

/* === Assembly Economics === */
double assembly_cost_per_pin(PackageType type)
{
    switch (type) {
    case PKG_DIP: return 0.02;
    case PKG_QFP: return 0.015;
    case PKG_BGA: return 0.01;
    case PKG_QFN: return 0.008;
    case PKG_WLP: return 0.005;
    case PKG_CSP: return 0.006;
    case PKG_3D_TSV: return 0.10;
    default: return 0.02;
    }
}

double assembly_yield(double defect_ppm, unsigned n_pins)
{
    double p = 1.0 - defect_ppm * 1e-6;
    return pow(p, (double)n_pins);
}

double assembly_time_per_component(PackageType type)
{
    switch (type) {
    case PKG_DIP: return 5.0;
    case PKG_SOP: return 3.0;
    case PKG_QFP: return 2.5;
    case PKG_BGA: return 1.5;
    case PKG_QFN: return 1.0;
    case PKG_WLP: return 0.5;
    case PKG_3D_TSV: return 8.0;
    default: return 3.0;
    }
}
