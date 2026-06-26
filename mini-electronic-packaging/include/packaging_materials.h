#ifndef PACKAGING_MATERIALS_H
#define PACKAGING_MATERIALS_H
#include "package_types.h"

typedef enum {
    MAT_CAT_SUBSTRATE = 0,
    MAT_CAT_MOLDING = 1,
    MAT_CAT_DIE_ATTACH = 2,
    MAT_CAT_UNDERFILL = 3,
    MAT_CAT_BOND_WIRE = 4,
    MAT_CAT_SOLDER = 5,
    MAT_CAT_LEADFRAME = 6,
    MAT_CAT_TIM = 7,
    MAT_CAT_RDL = 8,
    MAT_CAT_CERAMIC = 9
} MaterialCategory;

typedef enum {
    MAT_FR4, MAT_BT, MAT_POLYIMIDE, MAT_LCP,
    MAT_AL2O3, MAT_ALN, MAT_BEO, MAT_SI, MAT_SIC, MAT_GLASS,
    MAT_EMC_STD, MAT_EMC_HIGH_TG, MAT_EMC_LOW_WARP, MAT_EMC_HIGH_K,
    MAT_EPOXY_DIE, MAT_AG_EPOXY, MAT_SINTER_AG, MAT_SOLDER_AU80SN20,
    MAT_UF_CAPILLARY, MAT_UF_MOLDED, MAT_UF_NCP,
    MAT_AU_WIRE, MAT_CU_WIRE, MAT_AG_WIRE, MAT_AL_WIRE, MAT_AU_PD_WIRE,
    MAT_SAC305, MAT_SN63PB37, MAT_SN42BI58, MAT_SAC_Q, MAT_INNOLOT,
    MAT_CU_ALLOY, MAT_ALLOY42, MAT_KOVAR, MAT_CU_PURE,
    MAT_TIM_GREASE, MAT_TIM_PCM, MAT_TIM_GEL, MAT_TIM_SOLDER,
    MAT_BCB, MAT_SU8, MAT_SIO2, MAT_SIN,
    MAT_COUNT
} MaterialID;

typedef struct {
    MaterialID id;
    const char *name;
    MaterialCategory category;
    ThermalMaterialProps thermal;
    ElectricalMaterialProps electrical;
    MechanicalMaterialProps mechanical;
    double cost_per_kg;
    double moisture_pct;
    bool rohs;
} PackagingMaterial;

/* Material Database API */
void material_library_init(void);
void material_library_free(void);
const PackagingMaterial *material_get(MaterialID id);
const PackagingMaterial *material_find_by_name(const char *name);

/* Material Property Derived Quantities */
double material_thermal_diffusivity(const PackagingMaterial *mat);
double material_thermal_effusivity(const PackagingMaterial *mat);
double material_flexural_rigidity(const PackagingMaterial *mat,
    double thickness);
double material_acoustic_impedance(const PackagingMaterial *mat);

/* Material Selection & Figure-of-Merit */
double material_fom_thermal_mechanical(MaterialID id);
double material_fom_weighted(MaterialID id,
    double w_t, double w_m, double w_e, double w_c);
int material_select_for_app(double k_min, double cte_target,
    double cte_tol, double E_min, double cost_max,
    MaterialID *candidates, unsigned max_candidates);

const char *material_category_name(MaterialCategory cat);

#endif
