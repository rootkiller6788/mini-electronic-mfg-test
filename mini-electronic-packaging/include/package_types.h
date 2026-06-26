#ifndef PACKAGE_TYPES_H
#define PACKAGE_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

typedef enum {
    PKG_FAMILY_THROUGH_HOLE   = 0,
    PKG_FAMILY_SURFACE_MOUNT  = 1,
    PKG_FAMILY_ARRAY          = 2,
    PKG_FAMILY_CHIP_SCALE     = 3,
    PKG_FAMILY_MULTICHIP      = 4,
    PKG_FAMILY_3D             = 5,
    PKG_FAMILY_LEADFRAME      = 6,
    PKG_FAMILY_WAFER_LEVEL    = 7
} PackageFamily;

typedef enum {
    PKG_DIP = 0, PKG_SIP = 1, PKG_ZIP = 2, PKG_PGA = 3,
    PKG_SOP = 10, PKG_QFP = 11, PKG_PLCC = 12, PKG_SOJ = 13,
    PKG_QFN = 20, PKG_DFN = 21, PKG_LGA = 22, PKG_LCC = 23,
    PKG_BGA = 30, PKG_FBGA = 31, PKG_mBGA = 32, PKG_CGA = 33,
    PKG_CSP = 40, PKG_WLP = 41, PKG_FOWLP = 42, PKG_FC_CSP = 43, PKG_TCSP = 44,
    PKG_MCM_L = 50, PKG_MCM_C = 51, PKG_MCM_D = 52, PKG_SiP = 53, PKG_PoP = 54, PKG_PiP = 55,
    PKG_3D_TSV = 60, PKG_HBM = 61, PKG_CoWoS = 62, PKG_EMIB = 63,
    PKG_TO = 70, PKG_DPAK = 71, PKG_PowerQFN = 72, PKG_IPM = 73,
    PKG_QFN_AIR = 80, PKG_BCB = 81, PKG_eWLB = 82, PKG_LGA_RF = 83
} PackageType;

typedef struct {
    double length_x, width_y, thickness, standoff;
} PackageDimensions;

typedef struct {
    double length, width, thickness, pad_pitch;
} DieDimensions;

typedef struct {
    double pitch, width, length, height;
    unsigned count, rows;
} InterconnectGeometry;

typedef struct {
    unsigned layers;
    double core_thickness, prepreg_thickness, metal_thickness;
    double via_diameter, via_pitch;
} SubstrateStack;

typedef struct {
    double thermal_conductivity, specific_heat, density;
    double cte, glass_transition_temp, melting_point;
} ThermalMaterialProps;

typedef struct {
    double resistivity, dielectric_constant, loss_tangent;
    double dielectric_strength, surface_roughness_rms;
} ElectricalMaterialProps;

typedef struct {
    double youngs_modulus, poisson_ratio;
    double yield_strength, ultimate_strength;
    double fracture_toughness;
    double fatigue_strength_coeff, fatigue_ductility_coeff;
    double fatigue_strength_exp, fatigue_ductility_exp;
} MechanicalMaterialProps;

typedef struct {
    PackageType type;
    PackageFamily family;
    char designation[32], jedec_code[16];
    PackageDimensions body;
    DieDimensions die;
    InterconnectGeometry interconnect;
    SubstrateStack substrate;
    double theta_ja, theta_jc, theta_jb;
    double max_junction_temp, power_dissipation_max;
    double lead_inductance_typ, lead_capacitance_typ, lead_resistance_typ;
    double max_signal_freq, characteristic_impedance;
    double msl, max_reflow_temp, warpage_max;
    double temp_cycle_range;
    unsigned temp_cycles_n50;
    double esd_hbm, esd_cdm;
    const char *molding_compound, *leadframe_material, *bond_wire_material;
    double wire_diameter, die_attach_material_thickness;
} PackageDescriptor;

const char *package_type_name(PackageType type);
PackageFamily package_type_family(PackageType type);
bool package_is_chip_scale(const PackageDescriptor *pkg);
double package_die_area_ratio(const PackageDescriptor *pkg);
double package_io_density(const PackageDescriptor *pkg);
double package_inductance_per_length(double h, double w, double mur);
void package_descriptor_default(PackageType type, PackageDescriptor *pkg);
bool package_descriptor_validate(const PackageDescriptor *pkg);
const char *package_classify_by_io_count(unsigned count);
const char *package_classify_by_thickness(double t_mm);
double package_linear_interpolate(double x, double x0, double x1, double y0, double y1);
double package_clamp(double val, double lo, double hi);

#endif
