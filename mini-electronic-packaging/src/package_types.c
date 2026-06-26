/**
 * @file package_types.c
 * Electronic Package Type Classification (L1 Definitions)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "package_types.h"

const char *package_type_name(PackageType type)
{
    switch (type) {
    case PKG_DIP:      return "DIP (Dual In-line Package)";
    case PKG_SIP:      return "SIP (Single In-line Package)";
    case PKG_ZIP:      return "ZIP (Zig-zag In-line Package)";
    case PKG_PGA:      return "PGA (Pin Grid Array)";
    case PKG_SOP:      return "SOP (Small Outline Package)";
    case PKG_QFP:      return "QFP (Quad Flat Package)";
    case PKG_PLCC:     return "PLCC (Plastic Leaded Chip Carrier)";
    case PKG_SOJ:      return "SOJ (Small Outline J-lead)";
    case PKG_QFN:      return "QFN (Quad Flat No-leads)";
    case PKG_DFN:      return "DFN (Dual Flat No-leads)";
    case PKG_LGA:      return "LGA (Land Grid Array)";
    case PKG_LCC:      return "LCC (Leadless Chip Carrier)";
    case PKG_BGA:      return "BGA (Ball Grid Array)";
    case PKG_FBGA:     return "FBGA (Fine-pitch BGA)";
    case PKG_mBGA:     return "micro-BGA";
    case PKG_CGA:      return "CGA (Column Grid Array)";
    case PKG_CSP:      return "CSP (Chip Scale Package)";
    case PKG_WLP:      return "WLP (Wafer-Level Package)";
    case PKG_FOWLP:    return "FOWLP (Fan-Out WLP)";
    case PKG_FC_CSP:   return "FC-CSP (Flip-Chip CSP)";
    case PKG_TCSP:     return "TCSP (Thin CSP)";
    case PKG_MCM_L:    return "MCM-L (Laminate MCM)";
    case PKG_MCM_C:    return "MCM-C (Ceramic MCM)";
    case PKG_MCM_D:    return "MCM-D (Deposited MCM)";
    case PKG_SiP:      return "SiP (System-in-Package)";
    case PKG_PoP:      return "PoP (Package-on-Package)";
    case PKG_PiP:      return "PiP (Package-in-Package)";
    case PKG_3D_TSV:   return "3D IC TSV Stack";
    case PKG_HBM:      return "HBM (High Bandwidth Memory)";
    case PKG_CoWoS:    return "CoWoS (Chip-on-Wafer-on-Substrate)";
    case PKG_EMIB:     return "EMIB (Embedded Bridge)";
    case PKG_TO:       return "TO (Transistor Outline)";
    case PKG_DPAK:     return "DPAK (Decawatt Package)";
    case PKG_PowerQFN: return "Power QFN";
    case PKG_IPM:      return "IPM (Intelligent Power Module)";
    case PKG_QFN_AIR:  return "Air-Cavity QFN";
    case PKG_BCB:      return "BCB Thin-Film Package";
    case PKG_eWLB:     return "eWLB (Embedded WLB)";
    case PKG_LGA_RF:   return "RF-Optimized LGA";
    default:           return "Unknown Package Type";
    }
}

PackageFamily package_type_family(PackageType type)
{
    if (type == PKG_DIP || type == PKG_SIP ||
        type == PKG_ZIP || type == PKG_PGA)
        return PKG_FAMILY_THROUGH_HOLE;
    if (type == PKG_SOP || type == PKG_QFP ||
        type == PKG_PLCC || type == PKG_SOJ)
        return PKG_FAMILY_SURFACE_MOUNT;
    if (type == PKG_BGA || type == PKG_FBGA ||
        type == PKG_CGA || type == PKG_LGA)
        return PKG_FAMILY_ARRAY;
    if (type == PKG_CSP || type == PKG_WLP ||
        type == PKG_FC_CSP || type == PKG_TCSP)
        return PKG_FAMILY_CHIP_SCALE;
    if (type == PKG_MCM_L || type == PKG_MCM_C ||
        type == PKG_MCM_D || type == PKG_SiP ||
        type == PKG_PoP || type == PKG_PiP)
        return PKG_FAMILY_MULTICHIP;
    if (type == PKG_3D_TSV || type == PKG_HBM ||
        type == PKG_CoWoS || type == PKG_EMIB)
        return PKG_FAMILY_3D;
    if (type == PKG_QFN || type == PKG_DFN ||
        type == PKG_TO || type == PKG_DPAK ||
        type == PKG_PowerQFN || type == PKG_IPM)
        return PKG_FAMILY_LEADFRAME;
    if (type == PKG_FOWLP || type == PKG_eWLB)
        return PKG_FAMILY_WAFER_LEVEL;
    return PKG_FAMILY_SURFACE_MOUNT;
}

bool package_is_chip_scale(const PackageDescriptor *pkg)
{
    if (!pkg) return false;
    double ratio = package_die_area_ratio(pkg);
    return (ratio > 0.0 && ratio <= 1.5);
}

double package_die_area_ratio(const PackageDescriptor *pkg)
{
    if (!pkg) return -1.0;
    double a_pkg = pkg->body.length_x * pkg->body.width_y;
    double a_die = pkg->die.length * pkg->die.width;
    if (a_die <= 0.0) return -1.0;
    return a_pkg / a_die;
}

double package_io_density(const PackageDescriptor *pkg)
{
    if (!pkg) return -1.0;
    double area_mm2 = (pkg->body.length_x * pkg->body.width_y) / 1.0e6;
    if (area_mm2 <= 0.0) return -1.0;
    return (double)pkg->interconnect.count / area_mm2;
}

double package_inductance_per_length(double h, double w, double mur)
{
    const double mu0 = 1.25663706212e-6;
    if (h <= 0.0 || w <= 0.0) return -1.0;
    double Lpm = (mu0 * mur * h * 1.0e-6) / (w * 1.0e-6);
    return Lpm * 1.0e9;
}
void package_descriptor_default(PackageType type, PackageDescriptor *pkg)
{
    if (!pkg) return;
    memset(pkg, 0, sizeof(*pkg));
    pkg->type = type;
    pkg->family = package_type_family(type);

    switch (type) {
    case PKG_QFP:
        snprintf(pkg->designation, 32, "LQFP-100");
        pkg->body.length_x = 14000.0; pkg->body.width_y = 14000.0;
        pkg->body.thickness = 1400.0; pkg->body.standoff = 100.0;
        pkg->die.length = 5000.0; pkg->die.width = 5000.0;
        pkg->die.thickness = 200.0; pkg->die.pad_pitch = 80.0;
        pkg->interconnect.pitch = 500.0; pkg->interconnect.width = 200.0;
        pkg->interconnect.length = 2000.0; pkg->interconnect.height = 100.0;
        pkg->interconnect.count = 100; pkg->interconnect.rows = 25;
        pkg->theta_ja = 45.0; pkg->theta_jc = 15.0; pkg->theta_jb = 25.0;
        pkg->max_junction_temp = 150; pkg->power_dissipation_max = 1.5;
        pkg->lead_inductance_typ = 6.0; pkg->lead_capacitance_typ = 0.8;
        pkg->lead_resistance_typ = 50.0;
        pkg->max_signal_freq = 0.2; pkg->characteristic_impedance = 50.0;
        pkg->msl = 3.0; pkg->max_reflow_temp = 260.0; pkg->warpage_max = 100.0;
        pkg->temp_cycle_range = 165.0; pkg->temp_cycles_n50 = 1000;
        pkg->esd_hbm = 2000.0; pkg->esd_cdm = 500.0;
        pkg->molding_compound = "EMC";
        pkg->leadframe_material = "Cu C194";
        pkg->bond_wire_material = "Au";
        pkg->wire_diameter = 25.0;
        pkg->die_attach_material_thickness = 25.0;
        break;
    case PKG_BGA:
        snprintf(pkg->designation, 32, "PBGA-256");
        pkg->body.length_x = 27000.0; pkg->body.width_y = 27000.0;
        pkg->body.thickness = 1700.0; pkg->body.standoff = 500.0;
        pkg->die.length = 10000.0; pkg->die.width = 10000.0;
        pkg->die.thickness = 300.0; pkg->die.pad_pitch = 100.0;
        pkg->interconnect.pitch = 1000.0; pkg->interconnect.width = 600.0;
        pkg->interconnect.length = 0.0; pkg->interconnect.height = 500.0;
        pkg->interconnect.count = 256; pkg->interconnect.rows = 4;
        pkg->theta_ja = 20.0; pkg->theta_jc = 5.0; pkg->theta_jb = 8.0;
        pkg->max_junction_temp = 125; pkg->power_dissipation_max = 5.0;
        pkg->lead_inductance_typ = 2.0; pkg->lead_capacitance_typ = 0.5;
        pkg->lead_resistance_typ = 10.0;
        pkg->max_signal_freq = 2.0; pkg->characteristic_impedance = 50.0;
        pkg->msl = 3.0; pkg->max_reflow_temp = 245.0; pkg->warpage_max = 150.0;
        pkg->temp_cycle_range = 165.0; pkg->temp_cycles_n50 = 2000;
        pkg->esd_hbm = 2000.0; pkg->esd_cdm = 500.0;
        pkg->molding_compound = "EMC";
        pkg->leadframe_material = "BT Resin";
        pkg->bond_wire_material = "Au";
        pkg->wire_diameter = 25.0;
        pkg->die_attach_material_thickness = 30.0;
        break;
    case PKG_QFN:
        snprintf(pkg->designation, 32, "QFN-48");
        pkg->body.length_x = 7000.0; pkg->body.width_y = 7000.0;
        pkg->body.thickness = 900.0; pkg->body.standoff = 80.0;
        pkg->die.length = 4000.0; pkg->die.width = 4000.0;
        pkg->die.thickness = 200.0; pkg->die.pad_pitch = 80.0;
        pkg->interconnect.pitch = 500.0; pkg->interconnect.width = 250.0;
        pkg->interconnect.length = 400.0; pkg->interconnect.height = 0.0;
        pkg->interconnect.count = 48; pkg->interconnect.rows = 12;
        pkg->theta_ja = 35.0; pkg->theta_jc = 5.0; pkg->theta_jb = 15.0;
        pkg->max_junction_temp = 150; pkg->power_dissipation_max = 3.0;
        pkg->lead_inductance_typ = 1.5; pkg->lead_capacitance_typ = 0.3;
        pkg->lead_resistance_typ = 5.0;
        pkg->max_signal_freq = 5.0; pkg->characteristic_impedance = 50.0;
        pkg->msl = 3.0; pkg->max_reflow_temp = 260.0; pkg->warpage_max = 80.0;
        pkg->temp_cycle_range = 165.0; pkg->temp_cycles_n50 = 1500;
        pkg->esd_hbm = 2000.0; pkg->esd_cdm = 500.0;
        pkg->molding_compound = "EMC";
        pkg->leadframe_material = "Cu C194";
        pkg->bond_wire_material = "Cu Pd";
        pkg->wire_diameter = 20.0;
        pkg->die_attach_material_thickness = 20.0;
        break;
    case PKG_WLP:
        snprintf(pkg->designation, 32, "WLCSP-49");
        pkg->body.length_x = 3000.0; pkg->body.width_y = 3000.0;
        pkg->body.thickness = 500.0; pkg->body.standoff = 250.0;
        pkg->die.length = 2900.0; pkg->die.width = 2900.0;
        pkg->die.thickness = 300.0; pkg->die.pad_pitch = 400.0;
        pkg->interconnect.pitch = 400.0; pkg->interconnect.width = 250.0;
        pkg->interconnect.length = 0.0; pkg->interconnect.height = 250.0;
        pkg->interconnect.count = 49; pkg->interconnect.rows = 7;
        pkg->theta_ja = 50.0; pkg->theta_jc = 2.0; pkg->theta_jb = 15.0;
        pkg->max_junction_temp = 125; pkg->power_dissipation_max = 1.0;
        pkg->lead_inductance_typ = 0.3; pkg->lead_capacitance_typ = 0.05;
        pkg->lead_resistance_typ = 2.0;
        pkg->max_signal_freq = 10.0; pkg->characteristic_impedance = 50.0;
        pkg->msl = 1.0; pkg->max_reflow_temp = 260.0; pkg->warpage_max = 30.0;
        pkg->temp_cycle_range = 165.0; pkg->temp_cycles_n50 = 800;
        pkg->esd_hbm = 1000.0; pkg->esd_cdm = 250.0;
        pkg->molding_compound = "None";
        pkg->leadframe_material = "RDL/Si";
        pkg->bond_wire_material = "Solder";
        pkg->wire_diameter = 0.0;
        pkg->die_attach_material_thickness = 0.0;
        break;
    default:
        snprintf(pkg->designation, 32, "DIP-8");
        pkg->body.length_x = 10000.0; pkg->body.width_y = 7000.0;
        pkg->body.thickness = 3500.0; pkg->body.standoff = 2000.0;
        pkg->die.length = 3000.0; pkg->die.width = 3000.0;
        pkg->die.thickness = 300.0; pkg->die.pad_pitch = 100.0;
        pkg->interconnect.pitch = 2540.0; pkg->interconnect.width = 500.0;
        pkg->interconnect.length = 3500.0; pkg->interconnect.height = 1000.0;
        pkg->interconnect.count = 8; pkg->interconnect.rows = 4;
        pkg->theta_ja = 100.0; pkg->theta_jc = 30.0; pkg->theta_jb = 60.0;
        pkg->max_junction_temp = 150; pkg->power_dissipation_max = 0.5;
        pkg->lead_inductance_typ = 15.0; pkg->lead_capacitance_typ = 2.0;
        pkg->lead_resistance_typ = 100.0;
        pkg->max_signal_freq = 0.01; pkg->characteristic_impedance = 50.0;
        pkg->msl = 1.0; pkg->max_reflow_temp = 245.0; pkg->warpage_max = 300.0;
        pkg->temp_cycle_range = 165.0; pkg->temp_cycles_n50 = 500;
        pkg->esd_hbm = 4000.0; pkg->esd_cdm = 1000.0;
        pkg->molding_compound = "EMC";
        pkg->leadframe_material = "Alloy42";
        pkg->bond_wire_material = "Au";
        pkg->wire_diameter = 25.0;
        pkg->die_attach_material_thickness = 25.0;
        break;
    }
}

bool package_descriptor_validate(const PackageDescriptor *pkg)
{
    if (!pkg) return false;
    if (pkg->body.length_x <= 0.0 || pkg->body.width_y <= 0.0 ||
        pkg->body.thickness <= 0.0) return false;
    if (pkg->die.length <= 0.0 || pkg->die.width <= 0.0 ||
        pkg->die.thickness <= 0.0) return false;
    if (pkg->interconnect.count == 0) return false;
    if (pkg->theta_ja < pkg->theta_jc && pkg->theta_jc > 0.0) return false;
    if (pkg->max_junction_temp < 25.0 || pkg->max_junction_temp > 250.0)
        return false;
    if (pkg->die.length > pkg->body.length_x ||
        pkg->die.width > pkg->body.width_y) return false;
    return true;
}

const char *package_classify_by_io_count(unsigned count)
{
    if (count < 50)   return "Low I/O (<50)";
    if (count < 200)  return "Medium I/O (50-199)";
    if (count < 1000) return "High I/O (200-999)";
    return "Very High I/O (>=1000)";
}

const char *package_classify_by_thickness(double t_mm)
{
    if (t_mm <= 0.0) return "Invalid";
    if (t_mm < 0.5)  return "Ultra-thin (<0.5mm)";
    if (t_mm < 0.8)  return "Thin (0.5-0.8mm)";
    if (t_mm <= 1.2) return "Standard (0.8-1.2mm)";
    return "Thick (>1.2mm)";
}

double package_linear_interpolate(double x, double x0, double x1,
                                  double y0, double y1)
{
    double dx = x1 - x0;
    if (fabs(dx) < 1e-15) return y0;
    return y0 + (x - x0) * (y1 - y0) / dx;
}

double package_clamp(double val, double lo, double hi)
{
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}
