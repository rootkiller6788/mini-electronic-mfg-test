#ifndef ELECTRICAL_PARASITICS_H
#define ELECTRICAL_PARASITICS_H
#include "package_types.h"
#include <stdbool.h>

/* Transmission line RLGC parameters per unit length */
typedef struct {
    double resistance;
    double inductance;
    double capacitance;
    double conductance;
} RLGC_Parameter;

/* Coupled parasitic between two interconnects */
typedef struct {
    double self_inductance;
    double mutual_inductance;
    double self_capacitance;
    double mutual_capacitance;
} CoupledParasitic;

/* Multi-wire parasitic extraction structure */
typedef struct {
    unsigned n_wires;
    double *x_positions;
    double *y_positions;
    double *widths;
    double *heights;
    double height_over_plane;
    double *self_L;
    double **mutual_L;
    double *self_C;
    double **mutual_C;
} MultiWireParasitics;

/* S-parameter matrix for N-port network */
typedef struct {
    unsigned n_ports;
    double **s_params_real;
    double **s_params_imag;
    double freq;
    double z0;
} SParameterMatrix;

/* Wire Bond Parasitics (L1 - Gold/Aluminum/Cu wire) */
double wirebond_inductance(double length_um, double diameter_um,
    double height_um);
double wirebond_resistance(double length_um, double diameter_um,
    double resistivity_nOhm_m);
double wirebond_mutual_inductance(double L1, double L2,
    double D, double H);
double wirebond_capacitance(double length_um, double diameter_um,
    double height_um, double eps_r);

/* Leadframe Parasitics */
double leadframe_inductance(double length, double width,
    double thickness, double height_over_plane);
double leadframe_resistance(double length, double width,
    double thickness, double resistivity);
double leadframe_capacitance(double length, double width,
    double height_over_plane, double eps_r);

/* BGA Interconnect Parasitics */
double bga_via_inductance(double length, double diameter);
double bga_via_capacitance(double pad_d, double antipad_d,
    double length, double eps_r);
double bga_ball_inductance(double diameter, double height);
double bga_ball_resistance(double diameter, double resistivity_nOhm_m);

/* Flip-Chip / Solder Bump Parasitics */
double solder_bump_resistance(double diameter, double resistivity_nOhm_m);
double solder_bump_inductance(double diameter, double height);

/* Through-Silicon Via (TSV) Parasitics (L8 - 3D IC) */
double tsv_resistance(double diameter, double length,
    double resistivity_nOhm_m);
double tsv_inductance(double diameter, double length);
double tsv_capacitance(double diameter, double oxide_thickness,
    double length, double eps_r);
double tsv_depletion_capacitance(double diameter, double oxide_thickness,
    double length, double na, double v_bias, double eps_si);

/* Transmission Line Impedance Formulas (L2 - controlled impedance) */
double microstrip_impedance(double w, double h, double t, double eps_r);
double stripline_impedance(double w, double b, double t, double eps_r);
double coplanar_waveguide_impedance(double w, double s, double h,
    double eps_r);

/* S-parameter Conversions from RLGC */
void rlgc_to_s_params(const RLGC_Parameter *rlgc, double length,
    double freq, double z0, double *s11_mag, double *s11_phase,
    double *s21_mag, double *s21_phase);
double insertion_loss_db(double R, double L, double C, double G,
    double len, double freq, double Z0);
double return_loss_db(double R, double L, double C, double G,
    double len, double freq, double Z0);

/* Signal Integrity Metrics (L2 - packaging SI) */
double crosstalk_coefficient(double mutual_L, double self_L,
    double mutual_C, double self_C);
double simultaneous_switching_noise(double L_eff, double C_total,
    double di_dt, unsigned n_switching);
double power_plane_impedance(double L_plane, double C_plane,
    double R_esr, double freq);

/* Multi-Wire Parasitic Extraction */
void multi_wire_parasitics_init(MultiWireParasitics *mw, unsigned n);
void multi_wire_parasitics_free(MultiWireParasitics *mw);
void multi_wire_parasitics_compute_L(MultiWireParasitics *mw);
void multi_wire_parasitics_compute_C(MultiWireParasitics *mw);
double multi_wire_effective_inductance(const MultiWireParasitics *mw,
    unsigned i);
double multi_wire_loop_inductance(const MultiWireParasitics *mw,
    unsigned i, unsigned j);

/* S-Parameter Matrix Operations */
void sparams_init(SParameterMatrix *sp, unsigned n, double z0);
void sparams_free(SParameterMatrix *sp);
double sparams_insertion_loss(const SParameterMatrix *sp,
    unsigned in, unsigned out);
double sparams_return_loss(const SParameterMatrix *sp, unsigned port);
double sparams_isolation(const SParameterMatrix *sp,
    unsigned port1, unsigned port2);

#endif
