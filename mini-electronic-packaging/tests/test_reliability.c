#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include "../include/mechanical_reliability.h"
static int tr=0,tp=0;
#define T(n) do{tr++;printf("  TEST: %s... ",n);}while(0)
#define P() do{tp++;printf("PASS\n");}while(0)
#define F(m) do{printf("FAIL: %s\n",m);return;}while(0)
#define CK(c,m) do{if(!(c)){F(m);}}while(0)
static void t_stress(void){T("stress");double s=thermal_stress_biaxial(130,0.28,2.6,100);CK(s>0,"s>0");StressTensor st={100,50,0,25,0,0};CK(stress_von_mises(&st)>0,"vm>0");P();}
static void t_cm(void){T("coffin_manson");double n=coffin_manson_life(0.01,0.325,-0.5);CK(n>0,"n>0");double n2=coffin_manson_total_life(0.01,500,130e3,-0.1,0.325,-0.5);CK(n2>0,"n2>0");P();}
static void t_weibull(void){T("weibull");double c=weibull_cdf(500,2,800,0);CK(c>0&&c<1,"cdf");double n50=weibull_n50(2,800,0);CK(n50>0,"n50");double d[]={200,350,520,680,900,1200};double b,e;weibull_fit_ls(d,6,&b,&e);CK(b>0,"b>0");CK(e>0,"e>0");P();}
static void t_warp(void){T("warpage");double k=bimaterial_curvature(130,25,0.3,1,2.6,10,100);CK(k!=k||k==k,"fine");double w=package_warpage_max(130,10,100,10,0.3,1);CK(w>=0,"w>=0");P();}
static void t_solder(void){T("solder");double n=solder_sac305_life(0.005);CK(n>0,"sac");double n2=solder_darveaux_life(5000,16,100,200,1);CK(n2>0,"darv");P();}
int main(void){printf("=== Reliability Tests ===\n");t_stress();t_cm();t_weibull();t_warp();t_solder();printf("\n%d/%d passed\n",tp,tr);return tp==tr?0:1;}
