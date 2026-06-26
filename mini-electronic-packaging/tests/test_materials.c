#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "../include/packaging_materials.h"
static int tr=0,tp=0;
#define T(n) do{tr++;printf("  TEST: %s... ",n);}while(0)
#define P() do{tp++;printf("PASS\n");}while(0)
#define F(m) do{printf("FAIL: %s\n",m);return;}while(0)
#define CK(c,m) do{if(!(c)){F(m);}}while(0)
static void t_init(void){T("init");material_library_init();const PackagingMaterial *m=material_get(MAT_SI);CK(m!=NULL,"si");CK(strcmp(m->name,"Silicon")==0,"name");material_library_free();P();}
static void t_find(void){T("find");material_library_init();CK(material_find_by_name("FR-4")!=NULL,"fr4");material_library_free();P();}
static void t_alpha(void){T("alpha");material_library_init();double a=material_thermal_diffusivity(material_get(MAT_CU_PURE));CK(a>0,"a>0");material_library_free();P();}
static void t_select(void){T("select");material_library_init();MaterialID c[10];int n=material_select_for_app(10,17,10,100,100,c,10);CK(n>0,"found");CK(n<=10,"<=max");material_library_free();P();}
int main(void){printf("=== Materials Tests ===\n");t_init();t_find();t_alpha();t_select();printf("\n%d/%d passed\n",tp,tr);return tp==tr?0:1;}
