#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "package_types.h"
#include "packaging_materials.h"

static PackagingMaterial *g_material_db = NULL;
static unsigned g_mat_count = 0;

void material_library_init(void)
{
    g_mat_count = MAT_COUNT;
    g_material_db = calloc(g_mat_count, sizeof(PackagingMaterial));
    if (!g_material_db) return;

    g_material_db[0].id = MAT_FR4;
    g_material_db[0].name = "FR-4";
    g_material_db[0].thermal.thermal_conductivity = 0.3;
    g_material_db[0].thermal.specific_heat = 1000;
    g_material_db[0].thermal.density = 1900;
    g_material_db[0].thermal.cte = 14.0;
    g_material_db[0].thermal.glass_transition_temp = 135;
    g_material_db[0].thermal.melting_point = 0;
    g_material_db[0].electrical.resistivity = 0e-9;
    g_material_db[0].electrical.dielectric_constant = 4.4;
    g_material_db[0].electrical.loss_tangent = 0.02;
    g_material_db[0].mechanical.youngs_modulus = 22;
    g_material_db[0].mechanical.poisson_ratio = 0.28;
    g_material_db[0].mechanical.yield_strength = 300;
    g_material_db[0].mechanical.ultimate_strength = 350;
    g_material_db[0].cost_per_kg = 5;
    g_material_db[0].rohs = true;

    g_material_db[1].id = MAT_BT;
    g_material_db[1].name = "BT Resin";
    g_material_db[1].thermal.thermal_conductivity = 0.5;
    g_material_db[1].thermal.specific_heat = 900;
    g_material_db[1].thermal.density = 1800;
    g_material_db[1].thermal.cte = 12.0;
    g_material_db[1].thermal.glass_transition_temp = 180;
    g_material_db[1].thermal.melting_point = 0;
    g_material_db[1].electrical.resistivity = 0e-9;
    g_material_db[1].electrical.dielectric_constant = 3.8;
    g_material_db[1].electrical.loss_tangent = 0.008;
    g_material_db[1].mechanical.youngs_modulus = 15;
    g_material_db[1].mechanical.poisson_ratio = 0.25;
    g_material_db[1].mechanical.yield_strength = 200;
    g_material_db[1].mechanical.ultimate_strength = 250;
    g_material_db[1].cost_per_kg = 20;
    g_material_db[1].rohs = true;

    g_material_db[2].id = MAT_POLYIMIDE;
    g_material_db[2].name = "Polyimide";
    g_material_db[2].thermal.thermal_conductivity = 0.2;
    g_material_db[2].thermal.specific_heat = 1100;
    g_material_db[2].thermal.density = 1420;
    g_material_db[2].thermal.cte = 20.0;
    g_material_db[2].thermal.glass_transition_temp = 250;
    g_material_db[2].thermal.melting_point = 0;
    g_material_db[2].electrical.resistivity = 0e-9;
    g_material_db[2].electrical.dielectric_constant = 3.5;
    g_material_db[2].electrical.loss_tangent = 0.002;
    g_material_db[2].mechanical.youngs_modulus = 8;
    g_material_db[2].mechanical.poisson_ratio = 0.3;
    g_material_db[2].mechanical.yield_strength = 150;
    g_material_db[2].mechanical.ultimate_strength = 200;
    g_material_db[2].cost_per_kg = 30;
    g_material_db[2].rohs = true;

    g_material_db[3].id = MAT_LCP;
    g_material_db[3].name = "LCP";
    g_material_db[3].thermal.thermal_conductivity = 0.5;
    g_material_db[3].thermal.specific_heat = 1200;
    g_material_db[3].thermal.density = 1400;
    g_material_db[3].thermal.cte = 8.0;
    g_material_db[3].thermal.glass_transition_temp = 280;
    g_material_db[3].thermal.melting_point = 0;
    g_material_db[3].electrical.resistivity = 0e-9;
    g_material_db[3].electrical.dielectric_constant = 3.0;
    g_material_db[3].electrical.loss_tangent = 0.004;
    g_material_db[3].mechanical.youngs_modulus = 10;
    g_material_db[3].mechanical.poisson_ratio = 0.3;
    g_material_db[3].mechanical.yield_strength = 200;
    g_material_db[3].mechanical.ultimate_strength = 250;
    g_material_db[3].cost_per_kg = 50;
    g_material_db[3].rohs = true;

    g_material_db[4].id = MAT_AL2O3;
    g_material_db[4].name = "Alumina 96%";
    g_material_db[4].thermal.thermal_conductivity = 24.0;
    g_material_db[4].thermal.specific_heat = 880;
    g_material_db[4].thermal.density = 3900;
    g_material_db[4].thermal.cte = 6.7;
    g_material_db[4].thermal.glass_transition_temp = 0;
    g_material_db[4].thermal.melting_point = 2050;
    g_material_db[4].electrical.resistivity = 0e-9;
    g_material_db[4].electrical.dielectric_constant = 9.8;
    g_material_db[4].electrical.loss_tangent = 0.0002;
    g_material_db[4].mechanical.youngs_modulus = 370;
    g_material_db[4].mechanical.poisson_ratio = 0.22;
    g_material_db[4].mechanical.yield_strength = 300;
    g_material_db[4].mechanical.ultimate_strength = 400;
    g_material_db[4].cost_per_kg = 10;
    g_material_db[4].rohs = true;

    g_material_db[5].id = MAT_ALN;
    g_material_db[5].name = "AlN";
    g_material_db[5].thermal.thermal_conductivity = 170.0;
    g_material_db[5].thermal.specific_heat = 740;
    g_material_db[5].thermal.density = 3260;
    g_material_db[5].thermal.cte = 4.5;
    g_material_db[5].thermal.glass_transition_temp = 0;
    g_material_db[5].thermal.melting_point = 2200;
    g_material_db[5].electrical.resistivity = 0e-9;
    g_material_db[5].electrical.dielectric_constant = 8.8;
    g_material_db[5].electrical.loss_tangent = 0.0005;
    g_material_db[5].mechanical.youngs_modulus = 330;
    g_material_db[5].mechanical.poisson_ratio = 0.24;
    g_material_db[5].mechanical.yield_strength = 350;
    g_material_db[5].mechanical.ultimate_strength = 450;
    g_material_db[5].cost_per_kg = 50;
    g_material_db[5].rohs = true;

    g_material_db[6].id = MAT_BEO;
    g_material_db[6].name = "BeO";
    g_material_db[6].thermal.thermal_conductivity = 270.0;
    g_material_db[6].thermal.specific_heat = 1050;
    g_material_db[6].thermal.density = 2850;
    g_material_db[6].thermal.cte = 7.5;
    g_material_db[6].thermal.glass_transition_temp = 0;
    g_material_db[6].thermal.melting_point = 2530;
    g_material_db[6].electrical.resistivity = 0e-9;
    g_material_db[6].electrical.dielectric_constant = 6.8;
    g_material_db[6].electrical.loss_tangent = 0.0004;
    g_material_db[6].mechanical.youngs_modulus = 345;
    g_material_db[6].mechanical.poisson_ratio = 0.26;
    g_material_db[6].mechanical.yield_strength = 200;
    g_material_db[6].mechanical.ultimate_strength = 300;
    g_material_db[6].cost_per_kg = 80;
    g_material_db[6].rohs = true;

    g_material_db[7].id = MAT_SI;
    g_material_db[7].name = "Silicon";
    g_material_db[7].thermal.thermal_conductivity = 148.0;
    g_material_db[7].thermal.specific_heat = 712;
    g_material_db[7].thermal.density = 2330;
    g_material_db[7].thermal.cte = 2.6;
    g_material_db[7].thermal.glass_transition_temp = 0;
    g_material_db[7].thermal.melting_point = 1414;
    g_material_db[7].electrical.resistivity = 0e-9;
    g_material_db[7].electrical.dielectric_constant = 11.9;
    g_material_db[7].electrical.loss_tangent = 0.0001;
    g_material_db[7].mechanical.youngs_modulus = 130;
    g_material_db[7].mechanical.poisson_ratio = 0.28;
    g_material_db[7].mechanical.yield_strength = 1000;
    g_material_db[7].mechanical.ultimate_strength = 3000;
    g_material_db[7].cost_per_kg = 5;
    g_material_db[7].rohs = true;

    g_material_db[8].id = MAT_SIC;
    g_material_db[8].name = "SiC";
    g_material_db[8].thermal.thermal_conductivity = 370.0;
    g_material_db[8].thermal.specific_heat = 690;
    g_material_db[8].thermal.density = 3210;
    g_material_db[8].thermal.cte = 3.7;
    g_material_db[8].thermal.glass_transition_temp = 0;
    g_material_db[8].thermal.melting_point = 2830;
    g_material_db[8].electrical.resistivity = 0e-9;
    g_material_db[8].electrical.dielectric_constant = 9.7;
    g_material_db[8].electrical.loss_tangent = 0.001;
    g_material_db[8].mechanical.youngs_modulus = 410;
    g_material_db[8].mechanical.poisson_ratio = 0.21;
    g_material_db[8].mechanical.yield_strength = 800;
    g_material_db[8].mechanical.ultimate_strength = 2000;
    g_material_db[8].cost_per_kg = 100;
    g_material_db[8].rohs = true;

    g_material_db[9].id = MAT_GLASS;
    g_material_db[9].name = "Borosilicate";
    g_material_db[9].thermal.thermal_conductivity = 1.1;
    g_material_db[9].thermal.specific_heat = 750;
    g_material_db[9].thermal.density = 2230;
    g_material_db[9].thermal.cte = 3.3;
    g_material_db[9].thermal.glass_transition_temp = 525;
    g_material_db[9].thermal.melting_point = 0;
    g_material_db[9].electrical.resistivity = 0e-9;
    g_material_db[9].electrical.dielectric_constant = 4.6;
    g_material_db[9].electrical.loss_tangent = 0.005;
    g_material_db[9].mechanical.youngs_modulus = 64;
    g_material_db[9].mechanical.poisson_ratio = 0.2;
    g_material_db[9].mechanical.yield_strength = 50;
    g_material_db[9].mechanical.ultimate_strength = 100;
    g_material_db[9].cost_per_kg = 3;
    g_material_db[9].rohs = true;

    g_material_db[10].id = MAT_EMC_STD;
    g_material_db[10].name = "EMC Std";
    g_material_db[10].thermal.thermal_conductivity = 0.8;
    g_material_db[10].thermal.specific_heat = 1100;
    g_material_db[10].thermal.density = 1900;
    g_material_db[10].thermal.cte = 10.0;
    g_material_db[10].thermal.glass_transition_temp = 150;
    g_material_db[10].thermal.melting_point = 0;
    g_material_db[10].electrical.resistivity = 0e-9;
    g_material_db[10].electrical.dielectric_constant = 3.8;
    g_material_db[10].electrical.loss_tangent = 0.01;
    g_material_db[10].mechanical.youngs_modulus = 25;
    g_material_db[10].mechanical.poisson_ratio = 0.25;
    g_material_db[10].mechanical.yield_strength = 100;
    g_material_db[10].mechanical.ultimate_strength = 150;
    g_material_db[10].cost_per_kg = 5;
    g_material_db[10].rohs = true;

    g_material_db[11].id = MAT_EMC_HIGH_TG;
    g_material_db[11].name = "EMC High Tg";
    g_material_db[11].thermal.thermal_conductivity = 2.0;
    g_material_db[11].thermal.specific_heat = 1100;
    g_material_db[11].thermal.density = 1900;
    g_material_db[11].thermal.cte = 8.0;
    g_material_db[11].thermal.glass_transition_temp = 200;
    g_material_db[11].thermal.melting_point = 0;
    g_material_db[11].electrical.resistivity = 0e-9;
    g_material_db[11].electrical.dielectric_constant = 3.8;
    g_material_db[11].electrical.loss_tangent = 0.01;
    g_material_db[11].mechanical.youngs_modulus = 30;
    g_material_db[11].mechanical.poisson_ratio = 0.25;
    g_material_db[11].mechanical.yield_strength = 120;
    g_material_db[11].mechanical.ultimate_strength = 180;
    g_material_db[11].cost_per_kg = 15;
    g_material_db[11].rohs = true;

    g_material_db[12].id = MAT_EMC_LOW_WARP;
    g_material_db[12].name = "EMC Low Warp";
    g_material_db[12].thermal.thermal_conductivity = 1.0;
    g_material_db[12].thermal.specific_heat = 1050;
    g_material_db[12].thermal.density = 1850;
    g_material_db[12].thermal.cte = 7.0;
    g_material_db[12].thermal.glass_transition_temp = 160;
    g_material_db[12].thermal.melting_point = 0;
    g_material_db[12].electrical.resistivity = 0e-9;
    g_material_db[12].electrical.dielectric_constant = 3.7;
    g_material_db[12].electrical.loss_tangent = 0.01;
    g_material_db[12].mechanical.youngs_modulus = 28;
    g_material_db[12].mechanical.poisson_ratio = 0.24;
    g_material_db[12].mechanical.yield_strength = 110;
    g_material_db[12].mechanical.ultimate_strength = 160;
    g_material_db[12].cost_per_kg = 12;
    g_material_db[12].rohs = true;

    g_material_db[13].id = MAT_EMC_HIGH_K;
    g_material_db[13].name = "EMC High K";
    g_material_db[13].thermal.thermal_conductivity = 10.0;
    g_material_db[13].thermal.specific_heat = 1100;
    g_material_db[13].thermal.density = 1950;
    g_material_db[13].thermal.cte = 12.0;
    g_material_db[13].thermal.glass_transition_temp = 140;
    g_material_db[13].thermal.melting_point = 0;
    g_material_db[13].electrical.resistivity = 0e-9;
    g_material_db[13].electrical.dielectric_constant = 4.2;
    g_material_db[13].electrical.loss_tangent = 0.015;
    g_material_db[13].mechanical.youngs_modulus = 22;
    g_material_db[13].mechanical.poisson_ratio = 0.26;
    g_material_db[13].mechanical.yield_strength = 80;
    g_material_db[13].mechanical.ultimate_strength = 120;
    g_material_db[13].cost_per_kg = 20;
    g_material_db[13].rohs = true;

    g_material_db[14].id = MAT_EPOXY_DIE;
    g_material_db[14].name = "Epoxy Die Attach";
    g_material_db[14].thermal.thermal_conductivity = 1.5;
    g_material_db[14].thermal.specific_heat = 800;
    g_material_db[14].thermal.density = 2200;
    g_material_db[14].thermal.cte = 35.0;
    g_material_db[14].thermal.glass_transition_temp = 100;
    g_material_db[14].thermal.melting_point = 0;
    g_material_db[14].electrical.resistivity = 0e-9;
    g_material_db[14].electrical.dielectric_constant = 3.5;
    g_material_db[14].electrical.loss_tangent = 0.02;
    g_material_db[14].mechanical.youngs_modulus = 4;
    g_material_db[14].mechanical.poisson_ratio = 0.35;
    g_material_db[14].mechanical.yield_strength = 20;
    g_material_db[14].mechanical.ultimate_strength = 40;
    g_material_db[14].cost_per_kg = 3;
    g_material_db[14].rohs = true;

    g_material_db[15].id = MAT_AG_EPOXY;
    g_material_db[15].name = "Ag Epoxy";
    g_material_db[15].thermal.thermal_conductivity = 3.0;
    g_material_db[15].thermal.specific_heat = 700;
    g_material_db[15].thermal.density = 3000;
    g_material_db[15].thermal.cte = 40.0;
    g_material_db[15].thermal.glass_transition_temp = 120;
    g_material_db[15].thermal.melting_point = 0;
    g_material_db[15].electrical.resistivity = 50e-9;
    g_material_db[15].electrical.dielectric_constant = 5.0;
    g_material_db[15].electrical.loss_tangent = 0.03;
    g_material_db[15].mechanical.youngs_modulus = 6;
    g_material_db[15].mechanical.poisson_ratio = 0.33;
    g_material_db[15].mechanical.yield_strength = 25;
    g_material_db[15].mechanical.ultimate_strength = 45;
    g_material_db[15].cost_per_kg = 8;
    g_material_db[15].rohs = true;

    g_material_db[16].id = MAT_SINTER_AG;
    g_material_db[16].name = "Sintered Ag";
    g_material_db[16].thermal.thermal_conductivity = 200.0;
    g_material_db[16].thermal.specific_heat = 235;
    g_material_db[16].thermal.density = 10500;
    g_material_db[16].thermal.cte = 19.0;
    g_material_db[16].thermal.glass_transition_temp = 0;
    g_material_db[16].thermal.melting_point = 961;
    g_material_db[16].electrical.resistivity = 16e-9;
    g_material_db[16].electrical.dielectric_constant = 0;
    g_material_db[16].electrical.loss_tangent = 0.0;
    g_material_db[16].mechanical.youngs_modulus = 80;
    g_material_db[16].mechanical.poisson_ratio = 0.37;
    g_material_db[16].mechanical.yield_strength = 50;
    g_material_db[16].mechanical.ultimate_strength = 150;
    g_material_db[16].cost_per_kg = 200;
    g_material_db[16].rohs = true;

    g_material_db[17].id = MAT_SOLDER_AU80SN20;
    g_material_db[17].name = "Au80Sn20";
    g_material_db[17].thermal.thermal_conductivity = 57.0;
    g_material_db[17].thermal.specific_heat = 150;
    g_material_db[17].thermal.density = 14500;
    g_material_db[17].thermal.cte = 16.0;
    g_material_db[17].thermal.glass_transition_temp = 0;
    g_material_db[17].thermal.melting_point = 280;
    g_material_db[17].electrical.resistivity = 160e-9;
    g_material_db[17].electrical.dielectric_constant = 0;
    g_material_db[17].electrical.loss_tangent = 0.0;
    g_material_db[17].mechanical.youngs_modulus = 68;
    g_material_db[17].mechanical.poisson_ratio = 0.35;
    g_material_db[17].mechanical.yield_strength = 275;
    g_material_db[17].mechanical.ultimate_strength = 350;
    g_material_db[17].cost_per_kg = 500;
    g_material_db[17].rohs = true;

    g_material_db[18].id = MAT_UF_CAPILLARY;
    g_material_db[18].name = "Underfill Cap.";
    g_material_db[18].thermal.thermal_conductivity = 0.4;
    g_material_db[18].thermal.specific_heat = 900;
    g_material_db[18].thermal.density = 1600;
    g_material_db[18].thermal.cte = 28.0;
    g_material_db[18].thermal.glass_transition_temp = 140;
    g_material_db[18].thermal.melting_point = 0;
    g_material_db[18].electrical.resistivity = 0e-9;
    g_material_db[18].electrical.dielectric_constant = 3.8;
    g_material_db[18].electrical.loss_tangent = 0.02;
    g_material_db[18].mechanical.youngs_modulus = 8;
    g_material_db[18].mechanical.poisson_ratio = 0.3;
    g_material_db[18].mechanical.yield_strength = 70;
    g_material_db[18].mechanical.ultimate_strength = 100;
    g_material_db[18].cost_per_kg = 25;
    g_material_db[18].rohs = true;

    g_material_db[19].id = MAT_UF_MOLDED;
    g_material_db[19].name = "Underfill Mold.";
    g_material_db[19].thermal.thermal_conductivity = 1.0;
    g_material_db[19].thermal.specific_heat = 950;
    g_material_db[19].thermal.density = 1700;
    g_material_db[19].thermal.cte = 20.0;
    g_material_db[19].thermal.glass_transition_temp = 160;
    g_material_db[19].thermal.melting_point = 0;
    g_material_db[19].electrical.resistivity = 0e-9;
    g_material_db[19].electrical.dielectric_constant = 3.9;
    g_material_db[19].electrical.loss_tangent = 0.015;
    g_material_db[19].mechanical.youngs_modulus = 10;
    g_material_db[19].mechanical.poisson_ratio = 0.28;
    g_material_db[19].mechanical.yield_strength = 80;
    g_material_db[19].mechanical.ultimate_strength = 120;
    g_material_db[19].cost_per_kg = 30;
    g_material_db[19].rohs = true;

    g_material_db[20].id = MAT_UF_NCP;
    g_material_db[20].name = "NCP Underfill";
    g_material_db[20].thermal.thermal_conductivity = 0.6;
    g_material_db[20].thermal.specific_heat = 850;
    g_material_db[20].thermal.density = 1550;
    g_material_db[20].thermal.cte = 25.0;
    g_material_db[20].thermal.glass_transition_temp = 130;
    g_material_db[20].thermal.melting_point = 0;
    g_material_db[20].electrical.resistivity = 0e-9;
    g_material_db[20].electrical.dielectric_constant = 3.7;
    g_material_db[20].electrical.loss_tangent = 0.01;
    g_material_db[20].mechanical.youngs_modulus = 7;
    g_material_db[20].mechanical.poisson_ratio = 0.32;
    g_material_db[20].mechanical.yield_strength = 60;
    g_material_db[20].mechanical.ultimate_strength = 90;
    g_material_db[20].cost_per_kg = 40;
    g_material_db[20].rohs = true;

    g_material_db[21].id = MAT_AU_WIRE;
    g_material_db[21].name = "Au Wire";
    g_material_db[21].thermal.thermal_conductivity = 318.0;
    g_material_db[21].thermal.specific_heat = 129;
    g_material_db[21].thermal.density = 19300;
    g_material_db[21].thermal.cte = 14.2;
    g_material_db[21].thermal.glass_transition_temp = 0;
    g_material_db[21].thermal.melting_point = 1064;
    g_material_db[21].electrical.resistivity = 22.14e-9;
    g_material_db[21].electrical.dielectric_constant = 0;
    g_material_db[21].electrical.loss_tangent = 0.0;
    g_material_db[21].mechanical.youngs_modulus = 79;
    g_material_db[21].mechanical.poisson_ratio = 0.42;
    g_material_db[21].mechanical.yield_strength = 120;
    g_material_db[21].mechanical.ultimate_strength = 220;
    g_material_db[21].cost_per_kg = 600;
    g_material_db[21].rohs = true;

    g_material_db[22].id = MAT_CU_WIRE;
    g_material_db[22].name = "Cu Wire";
    g_material_db[22].thermal.thermal_conductivity = 401.0;
    g_material_db[22].thermal.specific_heat = 385;
    g_material_db[22].thermal.density = 8960;
    g_material_db[22].thermal.cte = 16.5;
    g_material_db[22].thermal.glass_transition_temp = 0;
    g_material_db[22].thermal.melting_point = 1085;
    g_material_db[22].electrical.resistivity = 16.78e-9;
    g_material_db[22].electrical.dielectric_constant = 0;
    g_material_db[22].electrical.loss_tangent = 0.0;
    g_material_db[22].mechanical.youngs_modulus = 120;
    g_material_db[22].mechanical.poisson_ratio = 0.34;
    g_material_db[22].mechanical.yield_strength = 200;
    g_material_db[22].mechanical.ultimate_strength = 350;
    g_material_db[22].cost_per_kg = 10;
    g_material_db[22].rohs = true;

    g_material_db[23].id = MAT_AG_WIRE;
    g_material_db[23].name = "Ag Wire";
    g_material_db[23].thermal.thermal_conductivity = 429.0;
    g_material_db[23].thermal.specific_heat = 235;
    g_material_db[23].thermal.density = 10500;
    g_material_db[23].thermal.cte = 18.9;
    g_material_db[23].thermal.glass_transition_temp = 0;
    g_material_db[23].thermal.melting_point = 962;
    g_material_db[23].electrical.resistivity = 15.87e-9;
    g_material_db[23].electrical.dielectric_constant = 0;
    g_material_db[23].electrical.loss_tangent = 0.0;
    g_material_db[23].mechanical.youngs_modulus = 83;
    g_material_db[23].mechanical.poisson_ratio = 0.37;
    g_material_db[23].mechanical.yield_strength = 150;
    g_material_db[23].mechanical.ultimate_strength = 300;
    g_material_db[23].cost_per_kg = 100;
    g_material_db[23].rohs = true;

    g_material_db[24].id = MAT_AL_WIRE;
    g_material_db[24].name = "Al Wire";
    g_material_db[24].thermal.thermal_conductivity = 237.0;
    g_material_db[24].thermal.specific_heat = 897;
    g_material_db[24].thermal.density = 2700;
    g_material_db[24].thermal.cte = 23.1;
    g_material_db[24].thermal.glass_transition_temp = 0;
    g_material_db[24].thermal.melting_point = 660;
    g_material_db[24].electrical.resistivity = 26.5e-9;
    g_material_db[24].electrical.dielectric_constant = 0;
    g_material_db[24].electrical.loss_tangent = 0.0;
    g_material_db[24].mechanical.youngs_modulus = 69;
    g_material_db[24].mechanical.poisson_ratio = 0.33;
    g_material_db[24].mechanical.yield_strength = 100;
    g_material_db[24].mechanical.ultimate_strength = 150;
    g_material_db[24].cost_per_kg = 5;
    g_material_db[24].rohs = true;

    g_material_db[25].id = MAT_AU_PD_WIRE;
    g_material_db[25].name = "Au-Pd Wire";
    g_material_db[25].thermal.thermal_conductivity = 250.0;
    g_material_db[25].thermal.specific_heat = 150;
    g_material_db[25].thermal.density = 17000;
    g_material_db[25].thermal.cte = 13.5;
    g_material_db[25].thermal.glass_transition_temp = 0;
    g_material_db[25].thermal.melting_point = 1100;
    g_material_db[25].electrical.resistivity = 30.0e-9;
    g_material_db[25].electrical.dielectric_constant = 0;
    g_material_db[25].electrical.loss_tangent = 0.0;
    g_material_db[25].mechanical.youngs_modulus = 90;
    g_material_db[25].mechanical.poisson_ratio = 0.4;
    g_material_db[25].mechanical.yield_strength = 150;
    g_material_db[25].mechanical.ultimate_strength = 280;
    g_material_db[25].cost_per_kg = 400;
    g_material_db[25].rohs = true;

    g_material_db[26].id = MAT_SAC305;
    g_material_db[26].name = "SAC305";
    g_material_db[26].thermal.thermal_conductivity = 58.0;
    g_material_db[26].thermal.specific_heat = 230;
    g_material_db[26].thermal.density = 7400;
    g_material_db[26].thermal.cte = 21.5;
    g_material_db[26].thermal.glass_transition_temp = 0;
    g_material_db[26].thermal.melting_point = 220;
    g_material_db[26].electrical.resistivity = 120.0e-9;
    g_material_db[26].electrical.dielectric_constant = 0;
    g_material_db[26].electrical.loss_tangent = 0.0;
    g_material_db[26].mechanical.youngs_modulus = 51;
    g_material_db[26].mechanical.poisson_ratio = 0.4;
    g_material_db[26].mechanical.yield_strength = 37;
    g_material_db[26].mechanical.ultimate_strength = 45;
    g_material_db[26].cost_per_kg = 15;
    g_material_db[26].rohs = true;

    g_material_db[27].id = MAT_SN63PB37;
    g_material_db[27].name = "Sn63Pb37";
    g_material_db[27].thermal.thermal_conductivity = 50.0;
    g_material_db[27].thermal.specific_heat = 200;
    g_material_db[27].thermal.density = 8400;
    g_material_db[27].thermal.cte = 24.0;
    g_material_db[27].thermal.glass_transition_temp = 0;
    g_material_db[27].thermal.melting_point = 183;
    g_material_db[27].electrical.resistivity = 145.0e-9;
    g_material_db[27].electrical.dielectric_constant = 0;
    g_material_db[27].electrical.loss_tangent = 0.0;
    g_material_db[27].mechanical.youngs_modulus = 32;
    g_material_db[27].mechanical.poisson_ratio = 0.4;
    g_material_db[27].mechanical.yield_strength = 30;
    g_material_db[27].mechanical.ultimate_strength = 40;
    g_material_db[27].cost_per_kg = 10;
    g_material_db[27].rohs = true;

    g_material_db[28].id = MAT_SN42BI58;
    g_material_db[28].name = "Sn42Bi58";
    g_material_db[28].thermal.thermal_conductivity = 21.0;
    g_material_db[28].thermal.specific_heat = 201;
    g_material_db[28].thermal.density = 8700;
    g_material_db[28].thermal.cte = 15.0;
    g_material_db[28].thermal.glass_transition_temp = 0;
    g_material_db[28].thermal.melting_point = 138;
    g_material_db[28].electrical.resistivity = 340.0e-9;
    g_material_db[28].electrical.dielectric_constant = 0;
    g_material_db[28].electrical.loss_tangent = 0.0;
    g_material_db[28].mechanical.youngs_modulus = 42;
    g_material_db[28].mechanical.poisson_ratio = 0.35;
    g_material_db[28].mechanical.yield_strength = 40;
    g_material_db[28].mechanical.ultimate_strength = 55;
    g_material_db[28].cost_per_kg = 12;
    g_material_db[28].rohs = true;

    g_material_db[29].id = MAT_SAC_Q;
    g_material_db[29].name = "SAC-Q";
    g_material_db[29].thermal.thermal_conductivity = 55.0;
    g_material_db[29].thermal.specific_heat = 230;
    g_material_db[29].thermal.density = 7400;
    g_material_db[29].thermal.cte = 20.0;
    g_material_db[29].thermal.glass_transition_temp = 0;
    g_material_db[29].thermal.melting_point = 218;
    g_material_db[29].electrical.resistivity = 115.0e-9;
    g_material_db[29].electrical.dielectric_constant = 0;
    g_material_db[29].electrical.loss_tangent = 0.0;
    g_material_db[29].mechanical.youngs_modulus = 48;
    g_material_db[29].mechanical.poisson_ratio = 0.39;
    g_material_db[29].mechanical.yield_strength = 35;
    g_material_db[29].mechanical.ultimate_strength = 48;
    g_material_db[29].cost_per_kg = 18;
    g_material_db[29].rohs = true;

    g_material_db[30].id = MAT_INNOLOT;
    g_material_db[30].name = "Innolot";
    g_material_db[30].thermal.thermal_conductivity = 55.0;
    g_material_db[30].thermal.specific_heat = 230;
    g_material_db[30].thermal.density = 7400;
    g_material_db[30].thermal.cte = 19.0;
    g_material_db[30].thermal.glass_transition_temp = 0;
    g_material_db[30].thermal.melting_point = 215;
    g_material_db[30].electrical.resistivity = 110.0e-9;
    g_material_db[30].electrical.dielectric_constant = 0;
    g_material_db[30].electrical.loss_tangent = 0.0;
    g_material_db[30].mechanical.youngs_modulus = 50;
    g_material_db[30].mechanical.poisson_ratio = 0.38;
    g_material_db[30].mechanical.yield_strength = 40;
    g_material_db[30].mechanical.ultimate_strength = 50;
    g_material_db[30].cost_per_kg = 25;
    g_material_db[30].rohs = true;

    g_material_db[31].id = MAT_CU_ALLOY;
    g_material_db[31].name = "Cu Alloy C194";
    g_material_db[31].thermal.thermal_conductivity = 260.0;
    g_material_db[31].thermal.specific_heat = 385;
    g_material_db[31].thermal.density = 8920;
    g_material_db[31].thermal.cte = 17.0;
    g_material_db[31].thermal.glass_transition_temp = 0;
    g_material_db[31].thermal.melting_point = 1080;
    g_material_db[31].electrical.resistivity = 25.0e-9;
    g_material_db[31].electrical.dielectric_constant = 0;
    g_material_db[31].electrical.loss_tangent = 0.0;
    g_material_db[31].mechanical.youngs_modulus = 125;
    g_material_db[31].mechanical.poisson_ratio = 0.34;
    g_material_db[31].mechanical.yield_strength = 350;
    g_material_db[31].mechanical.ultimate_strength = 450;
    g_material_db[31].cost_per_kg = 8;
    g_material_db[31].rohs = true;

    g_material_db[32].id = MAT_ALLOY42;
    g_material_db[32].name = "Alloy 42";
    g_material_db[32].thermal.thermal_conductivity = 15.0;
    g_material_db[32].thermal.specific_heat = 500;
    g_material_db[32].thermal.density = 8100;
    g_material_db[32].thermal.cte = 5.0;
    g_material_db[32].thermal.glass_transition_temp = 0;
    g_material_db[32].thermal.melting_point = 1450;
    g_material_db[32].electrical.resistivity = 750.0e-9;
    g_material_db[32].electrical.dielectric_constant = 0;
    g_material_db[32].electrical.loss_tangent = 0.0;
    g_material_db[32].mechanical.youngs_modulus = 150;
    g_material_db[32].mechanical.poisson_ratio = 0.3;
    g_material_db[32].mechanical.yield_strength = 350;
    g_material_db[32].mechanical.ultimate_strength = 500;
    g_material_db[32].cost_per_kg = 12;
    g_material_db[32].rohs = true;

    g_material_db[33].id = MAT_KOVAR;
    g_material_db[33].name = "Kovar";
    g_material_db[33].thermal.thermal_conductivity = 17.0;
    g_material_db[33].thermal.specific_heat = 440;
    g_material_db[33].thermal.density = 8360;
    g_material_db[33].thermal.cte = 5.3;
    g_material_db[33].thermal.glass_transition_temp = 0;
    g_material_db[33].thermal.melting_point = 1450;
    g_material_db[33].electrical.resistivity = 490.0e-9;
    g_material_db[33].electrical.dielectric_constant = 0;
    g_material_db[33].electrical.loss_tangent = 0.0;
    g_material_db[33].mechanical.youngs_modulus = 138;
    g_material_db[33].mechanical.poisson_ratio = 0.3;
    g_material_db[33].mechanical.yield_strength = 345;
    g_material_db[33].mechanical.ultimate_strength = 520;
    g_material_db[33].cost_per_kg = 30;
    g_material_db[33].rohs = true;

    g_material_db[34].id = MAT_CU_PURE;
    g_material_db[34].name = "Pure Cu";
    g_material_db[34].thermal.thermal_conductivity = 398.0;
    g_material_db[34].thermal.specific_heat = 385;
    g_material_db[34].thermal.density = 8960;
    g_material_db[34].thermal.cte = 17.0;
    g_material_db[34].thermal.glass_transition_temp = 0;
    g_material_db[34].thermal.melting_point = 1085;
    g_material_db[34].electrical.resistivity = 17.0e-9;
    g_material_db[34].electrical.dielectric_constant = 0;
    g_material_db[34].electrical.loss_tangent = 0.0;
    g_material_db[34].mechanical.youngs_modulus = 110;
    g_material_db[34].mechanical.poisson_ratio = 0.34;
    g_material_db[34].mechanical.yield_strength = 70;
    g_material_db[34].mechanical.ultimate_strength = 220;
    g_material_db[34].cost_per_kg = 10;
    g_material_db[34].rohs = true;

    g_material_db[35].id = MAT_TIM_GREASE;
    g_material_db[35].name = "TIM Grease";
    g_material_db[35].thermal.thermal_conductivity = 3.0;
    g_material_db[35].thermal.specific_heat = 1000;
    g_material_db[35].thermal.density = 2500;
    g_material_db[35].thermal.cte = 150.0;
    g_material_db[35].thermal.glass_transition_temp = 0;
    g_material_db[35].thermal.melting_point = 0;
    g_material_db[35].electrical.resistivity = 0e-9;
    g_material_db[35].electrical.dielectric_constant = 0;
    g_material_db[35].electrical.loss_tangent = 0.0;
    g_material_db[35].mechanical.youngs_modulus = 0.01;
    g_material_db[35].mechanical.poisson_ratio = 0.45;
    g_material_db[35].mechanical.yield_strength = 0;
    g_material_db[35].mechanical.ultimate_strength = 1;
    g_material_db[35].cost_per_kg = 5;
    g_material_db[35].rohs = true;

    g_material_db[36].id = MAT_TIM_PCM;
    g_material_db[36].name = "TIM PCM";
    g_material_db[36].thermal.thermal_conductivity = 30.0;
    g_material_db[36].thermal.specific_heat = 1500;
    g_material_db[36].thermal.density = 2500;
    g_material_db[36].thermal.cte = 100.0;
    g_material_db[36].thermal.glass_transition_temp = 50;
    g_material_db[36].thermal.melting_point = 0;
    g_material_db[36].electrical.resistivity = 0e-9;
    g_material_db[36].electrical.dielectric_constant = 0;
    g_material_db[36].electrical.loss_tangent = 0.0;
    g_material_db[36].mechanical.youngs_modulus = 0.1;
    g_material_db[36].mechanical.poisson_ratio = 0.4;
    g_material_db[36].mechanical.yield_strength = 0;
    g_material_db[36].mechanical.ultimate_strength = 2;
    g_material_db[36].cost_per_kg = 15;
    g_material_db[36].rohs = true;

    g_material_db[37].id = MAT_TIM_GEL;
    g_material_db[37].name = "TIM Gel";
    g_material_db[37].thermal.thermal_conductivity = 5.0;
    g_material_db[37].thermal.specific_heat = 1200;
    g_material_db[37].thermal.density = 2200;
    g_material_db[37].thermal.cte = 200.0;
    g_material_db[37].thermal.glass_transition_temp = 0;
    g_material_db[37].thermal.melting_point = 0;
    g_material_db[37].electrical.resistivity = 0e-9;
    g_material_db[37].electrical.dielectric_constant = 0;
    g_material_db[37].electrical.loss_tangent = 0.0;
    g_material_db[37].mechanical.youngs_modulus = 0.01;
    g_material_db[37].mechanical.poisson_ratio = 0.45;
    g_material_db[37].mechanical.yield_strength = 0;
    g_material_db[37].mechanical.ultimate_strength = 1;
    g_material_db[37].cost_per_kg = 10;
    g_material_db[37].rohs = true;

    g_material_db[38].id = MAT_TIM_SOLDER;
    g_material_db[38].name = "TIM Solder";
    g_material_db[38].thermal.thermal_conductivity = 50.0;
    g_material_db[38].thermal.specific_heat = 200;
    g_material_db[38].thermal.density = 7400;
    g_material_db[38].thermal.cte = 25.0;
    g_material_db[38].thermal.glass_transition_temp = 0;
    g_material_db[38].thermal.melting_point = 220;
    g_material_db[38].electrical.resistivity = 120e-9;
    g_material_db[38].electrical.dielectric_constant = 0;
    g_material_db[38].electrical.loss_tangent = 0.0;
    g_material_db[38].mechanical.youngs_modulus = 45;
    g_material_db[38].mechanical.poisson_ratio = 0.4;
    g_material_db[38].mechanical.yield_strength = 35;
    g_material_db[38].mechanical.ultimate_strength = 45;
    g_material_db[38].cost_per_kg = 12;
    g_material_db[38].rohs = true;

    g_material_db[39].id = MAT_BCB;
    g_material_db[39].name = "BCB";
    g_material_db[39].thermal.thermal_conductivity = 0.3;
    g_material_db[39].thermal.specific_heat = 1200;
    g_material_db[39].thermal.density = 1050;
    g_material_db[39].thermal.cte = 42.0;
    g_material_db[39].thermal.glass_transition_temp = 350;
    g_material_db[39].thermal.melting_point = 0;
    g_material_db[39].electrical.resistivity = 0e-9;
    g_material_db[39].electrical.dielectric_constant = 2.6;
    g_material_db[39].electrical.loss_tangent = 0.0008;
    g_material_db[39].mechanical.youngs_modulus = 3;
    g_material_db[39].mechanical.poisson_ratio = 0.34;
    g_material_db[39].mechanical.yield_strength = 30;
    g_material_db[39].mechanical.ultimate_strength = 50;
    g_material_db[39].cost_per_kg = 100;
    g_material_db[39].rohs = true;

    g_material_db[40].id = MAT_SU8;
    g_material_db[40].name = "SU-8";
    g_material_db[40].thermal.thermal_conductivity = 0.2;
    g_material_db[40].thermal.specific_heat = 1200;
    g_material_db[40].thermal.density = 1190;
    g_material_db[40].thermal.cte = 52.0;
    g_material_db[40].thermal.glass_transition_temp = 210;
    g_material_db[40].thermal.melting_point = 0;
    g_material_db[40].electrical.resistivity = 0e-9;
    g_material_db[40].electrical.dielectric_constant = 3.2;
    g_material_db[40].electrical.loss_tangent = 0.02;
    g_material_db[40].mechanical.youngs_modulus = 4;
    g_material_db[40].mechanical.poisson_ratio = 0.33;
    g_material_db[40].mechanical.yield_strength = 35;
    g_material_db[40].mechanical.ultimate_strength = 60;
    g_material_db[40].cost_per_kg = 80;
    g_material_db[40].rohs = true;

    g_material_db[41].id = MAT_SIO2;
    g_material_db[41].name = "SiO2";
    g_material_db[41].thermal.thermal_conductivity = 1.4;
    g_material_db[41].thermal.specific_heat = 740;
    g_material_db[41].thermal.density = 2200;
    g_material_db[41].thermal.cte = 0.5;
    g_material_db[41].thermal.glass_transition_temp = 0;
    g_material_db[41].thermal.melting_point = 1710;
    g_material_db[41].electrical.resistivity = 0e-9;
    g_material_db[41].electrical.dielectric_constant = 3.9;
    g_material_db[41].electrical.loss_tangent = 0.0001;
    g_material_db[41].mechanical.youngs_modulus = 70;
    g_material_db[41].mechanical.poisson_ratio = 0.17;
    g_material_db[41].mechanical.yield_strength = 100;
    g_material_db[41].mechanical.ultimate_strength = 200;
    g_material_db[41].cost_per_kg = 2;
    g_material_db[41].rohs = true;

    g_material_db[42].id = MAT_SIN;
    g_material_db[42].name = "Si3N4";
    g_material_db[42].thermal.thermal_conductivity = 30.0;
    g_material_db[42].thermal.specific_heat = 700;
    g_material_db[42].thermal.density = 3200;
    g_material_db[42].thermal.cte = 3.0;
    g_material_db[42].thermal.glass_transition_temp = 0;
    g_material_db[42].thermal.melting_point = 1900;
    g_material_db[42].electrical.resistivity = 0e-9;
    g_material_db[42].electrical.dielectric_constant = 7.5;
    g_material_db[42].electrical.loss_tangent = 0.0005;
    g_material_db[42].mechanical.youngs_modulus = 310;
    g_material_db[42].mechanical.poisson_ratio = 0.27;
    g_material_db[42].mechanical.yield_strength = 500;
    g_material_db[42].mechanical.ultimate_strength = 800;
    g_material_db[42].cost_per_kg = 40;
    g_material_db[42].rohs = true;

}

void material_library_free(void) { free(g_material_db); g_material_db = NULL; g_mat_count = 0; }

const PackagingMaterial *material_get(MaterialID id)
{
    for (unsigned i = 0; i < g_mat_count; i++)
        if (g_material_db[i].id == id) return &g_material_db[i];
    return NULL;
}

const PackagingMaterial *material_find_by_name(const char *name)
{
    if (!name) return NULL;
    for (unsigned i = 0; i < g_mat_count; i++)
        if (strcmp(g_material_db[i].name, name) == 0) return &g_material_db[i];
    return NULL;
}

double material_thermal_diffusivity(const PackagingMaterial *m)
{
    if (!m || m->thermal.density <= 0 || m->thermal.specific_heat <= 0) return -1.0;
    return m->thermal.thermal_conductivity / (m->thermal.density * m->thermal.specific_heat) * 1e6;
}

double material_thermal_effusivity(const PackagingMaterial *m)
{
    if (!m) return -1.0;
    return sqrt(m->thermal.thermal_conductivity * m->thermal.density * m->thermal.specific_heat);
}

double material_flexural_rigidity(const PackagingMaterial *m, double t)
{
    if (!m || t <= 0.0) return -1.0;
    return m->mechanical.youngs_modulus * 1e9 * t*t*t / 12.0;
}

double material_acoustic_impedance(const PackagingMaterial *m)
{
    if (!m) return -1.0;
    return sqrt(m->mechanical.youngs_modulus * 1e9 * m->thermal.density);
}

double material_fom_thermal_mechanical(MaterialID id)
{
    const PackagingMaterial *m = material_get(id);
    if (!m) return -1.0;
    double k = m->thermal.thermal_conductivity;
    double cte = m->thermal.cte;
    double E = m->mechanical.youngs_modulus;
    if (cte <= 0.0 || E <= 0.0) return -1.0;
    return k / (cte * E);
}

double material_fom_weighted(MaterialID id, double wt, double wm, double we, double wc)
{
    const PackagingMaterial *m = material_get(id);
    if (!m) return -1.0;
    double k_norm = m->thermal.thermal_conductivity / 400.0;
    double cte_norm = 1.0 / (1.0 + m->thermal.cte);
    double E_norm = m->mechanical.youngs_modulus / 400.0;
    double cost_norm = 1.0 / (1.0 + m->cost_per_kg);
    return wt*k_norm + wm*E_norm + we*cte_norm + wc*cost_norm;
}

int material_select_for_app(double k_min, double cte_target, double cte_tol, double E_min, double cost_max, MaterialID *cand, unsigned max_cand)
{
    if (!cand || max_cand == 0) return 0;
    unsigned count = 0;
    for (unsigned i = 0; i < g_mat_count && count < max_cand; i++) {
        const PackagingMaterial *m = &g_material_db[i];
        if (m->thermal.thermal_conductivity < k_min) continue;
        if (m->thermal.cte < cte_target - cte_tol || m->thermal.cte > cte_target + cte_tol) continue;
        if (m->mechanical.youngs_modulus < E_min) continue;
        if (m->cost_per_kg > cost_max) continue;
        cand[count++] = m->id;
    }
    return (int)count;
}

const char *material_category_name(MaterialCategory cat)
{
    switch (cat) {
    case MAT_CAT_SUBSTRATE: return "Substrate";
    case MAT_CAT_MOLDING:   return "Molding Compound";
    case MAT_CAT_DIE_ATTACH:return "Die Attach";
    case MAT_CAT_UNDERFILL: return "Underfill";
    case MAT_CAT_BOND_WIRE: return "Bond Wire";
    case MAT_CAT_SOLDER:    return "Solder";
    case MAT_CAT_LEADFRAME: return "Leadframe";
    case MAT_CAT_TIM:       return "Thermal Interface";
    case MAT_CAT_RDL:       return "Redistribution Layer";
    case MAT_CAT_CERAMIC:   return "Ceramic";
    default: return "Unknown";
    }
}
