#ifndef MANUFACTURING_PROCESS_H
#define MANUFACTURING_PROCESS_H
#include "package_types.h"
#include <stdbool.h>

typedef enum {
    BOND_WEDGE = 0,
    BOND_BALL = 1,
    BOND_RIBBON = 2,
    BOND_COMPLIANT = 3
} WireBondType;

typedef enum {
    FC_SOLDER_BUMP = 0,
    FC_COPPER_PILLAR = 1,
    FC_TCB = 2,
    FC_MASS_REFLOW = 3
} FlipChipType;

typedef enum {
    REFLOW_CONVECTION = 0,
    REFLOW_VAPOR_PHASE = 1,
    REFLOW_IR = 2,
    REFLOW_LASER = 3
} ReflowType;

typedef struct {
    double preheat_ramp;
    double soak_temp, soak_time;
    double peak_temp, time_above_liquidus;
    double cooling_rate;
} ReflowProfile;

typedef struct {
    double velocity, force, temperature, time, us_power;
} WireBondParams;

typedef struct {
    double placement_force, placement_accuracy;
    double placement_speed, theta_accuracy;
} PickAndPlaceParams;

typedef struct {
    double transfer_pressure, transfer_speed;
    double mold_temp, cure_time, clamp_force;
} TransferMoldingParams;

typedef struct {
    double pressure, temp, time, ramp_rate;
} LaminationParams;

typedef enum {
    PROCESS_WIRE_BOND = 0,
    PROCESS_FLIP_CHIP = 1,
    PROCESS_DIE_ATTACH = 2,
    PROCESS_MOLDING = 3,
    PROCESS_BALL_ATTACH = 4,
    PROCESS_SINGULATION = 5,
    PROCESS_UNDERFILL = 6,
    PROCESS_MARKING = 7,
    PROCESS_TEST = 8
} ProcessStep;

typedef struct {
    ProcessStep step;
    double duration;
    double cost_per_unit;
    double yield;
    double defect_rate_ppm;
    bool in_situ;
} ProcessStepInfo;

typedef struct {
    const char *name;
    ProcessStepInfo *steps;
    unsigned n_steps;
    double total_cost;
    double cumulative_yield;
    double total_time;
} ProcessFlow;

/* Process Flow API */
void process_flow_init(ProcessFlow *flow, const char *name, unsigned n);
void process_flow_free(ProcessFlow *flow);
void process_flow_set_step(ProcessFlow *flow, unsigned idx,
    ProcessStep step, double duration, double cost, double yield);
double process_flow_cumulative_yield(const ProcessFlow *flow);
double process_flow_total_cost(const ProcessFlow *flow);
double process_flow_total_time(const ProcessFlow *flow);
double process_flow_throughput(const ProcessFlow *flow,
    double batch_size);

/* Reflow Soldering (L6) */
void reflow_profile_default(ReflowProfile *rp, ReflowType type);
bool reflow_profile_validate(const ReflowProfile *rp);
double reflow_time_above_liquidus(const ReflowProfile *rp);
double reflow_peak_duration(const ReflowProfile *rp, double T_thresh);

/* Wire Bonding (L6) */
double wirebond_strength_eval(const WireBondParams *wb,
    double d_wire, double UTS);
double wirebond_tail_pull(double d_wire, double UTS);
double wirebond_loop_height(double span, double loop_factor);
double wirebond_min_pitch(double d_wire, double pad_size, double margin);

/* Flip-Chip Assembly (L6) */
double flipchip_standoff(double D_bump, double H_pre, double V_solder);
double flipchip_ufill_flow_time(double gap, double L,
    double visc, double angle);
double flipchip_tcb_force(unsigned N_bumps, double F_per_bump);

/* Transfer Molding (L6) */
double molding_clamp_force(double P_cav, double A_proj);
double molding_fill_time(double V_cav, double A_gate,
    double P_inj, double visc);
double molding_cure_degree(double t, double T, double Ea, double A);
double molding_warpage(double da, double dT, double L, double t, double E);

/* Singulation / Dicing */
double singulation_kerf_width(double t_blade, double runout,
    double deflection);
double singulation_feed_rate(double rpm, double D_blade, double kerf);
int singulation_chips_per_wafer(double D_wafer, double dx,
    double dy, double kerf);

/* Assembly Economics */
double assembly_cost_per_pin(PackageType type);
double assembly_yield(double defect_ppm, unsigned n_pins);
double assembly_time_per_component(PackageType type);

#endif
