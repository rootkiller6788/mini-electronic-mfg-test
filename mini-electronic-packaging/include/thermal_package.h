#ifndef THERMAL_PACKAGE_H
#define THERMAL_PACKAGE_H
#include "package_types.h"

typedef struct {
    unsigned node_count;
    unsigned edge_count;
    unsigned *edge_src;
    unsigned *edge_dst;
    double *edge_conductance;
    double *node_power;
    double *node_temp;
} ThermalResistanceNetwork;

typedef enum {
    THERMAL_MODEL_SINGLE_RESISTOR = 0,
    THERMAL_MODEL_TWO_RESISTOR    = 1,
    THERMAL_MODEL_DELPHI          = 2,
    THERMAL_MODEL_DETAILED_3D     = 3
} ThermalModelType;

typedef struct {
    ThermalModelType model_type;
    double theta_ja;
    double theta_jc;
    double theta_jb;
    double theta_ca;
    double psi_jt;
    double psi_jb;
} CompactThermalModel;

typedef struct {
    unsigned nx, ny, nz;
    double dx, dy, dz;
    double *temperature;
    double *thermal_conductivity;
    double *heat_generation;
    double dt;
    double ambient_temp;
    double htc_top, htc_bottom, htc_side;
} ThermalFDMGrid;

/* Thermal Resistance Network API */
void thermal_network_init(ThermalResistanceNetwork *net, unsigned nodes);
void thermal_network_free(ThermalResistanceNetwork *net);
void thermal_network_add_edge(ThermalResistanceNetwork *net,
    unsigned src, unsigned dst, double r_th);
int thermal_network_solve_direct(ThermalResistanceNetwork *net,
    double *solution);
int thermal_network_solve_iterative(ThermalResistanceNetwork *net,
    double *solution, double tol, unsigned max_iter);
double thermal_network_max_temp(const ThermalResistanceNetwork *net);
double thermal_network_junction_temp(const ThermalResistanceNetwork *net,
    unsigned junction_node, double ambient);

/* Compact Thermal Model API */
void compact_thermal_model_from_measurement(CompactThermalModel *ctm,
    double p_diss, double t_j, double t_c, double t_b, double t_a);
double compact_thermal_junction_temp(const CompactThermalModel *ctm,
    double p_diss, double t_ambient);
double compact_thermal_case_temp(const CompactThermalModel *ctm,
    double p_diss, double t_ambient);

/* Thermal FDM Solver API */
void thermal_fdm_init(ThermalFDMGrid *g, unsigned nx, unsigned ny, unsigned nz,
    double lx, double ly, double lz);
void thermal_fdm_free(ThermalFDMGrid *g);
void thermal_fdm_set_uniform_k(ThermalFDMGrid *g, double k);
void thermal_fdm_set_region_k(ThermalFDMGrid *g,
    unsigned x0, unsigned x1, unsigned y0, unsigned y1,
    unsigned z0, unsigned z1, double k);
void thermal_fdm_set_heat_source(ThermalFDMGrid *g,
    unsigned x0, unsigned x1, unsigned y0, unsigned y1,
    unsigned z0, unsigned z1, double q_vol);
int thermal_fdm_step(ThermalFDMGrid *g);
int thermal_fdm_solve_steady(ThermalFDMGrid *g, double tol, unsigned max_iter);
double thermal_fdm_max_temp(const ThermalFDMGrid *g);
double thermal_fdm_temp_at(const ThermalFDMGrid *g,
    unsigned ix, unsigned iy, unsigned iz);

/* Thermal Engineering Formulas */
double thermal_spreading_resistance(double a_s, double a_p,
    double t, double k);
double thermal_via_resistance(double diameter, double length,
    double k, unsigned n_vias);
double thermal_tim_resistance(double k, double area, double blt);
double heatsink_thermal_resistance(double l, double w,
    double h_fin, unsigned n_fins, double t_base, double k, double h_conv);
double forced_convection_htc(double v_air, double L_char);
double natural_convection_htc(double delta_t, double L_char);
double radiation_htc(double emissivity, double t_surface, double t_ambient);

#endif
