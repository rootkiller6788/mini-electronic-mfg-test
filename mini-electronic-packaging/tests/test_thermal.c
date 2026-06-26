#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include "../include/thermal_package.h"
static int tr=0,tp=0;
#define T(n) do{tr++;printf("  TEST: %s... ",n);}while(0)
#define P() do{tp++;printf("PASS\n");}while(0)
#define F(m) do{printf("FAIL: %s\n",m);return;}while(0)
#define CK(c,m) do{if(!(c)){F(m);}}while(0)
static void t_init(void){T("init");ThermalResistanceNetwork n;thermal_network_init(&n,5);CK(n.node_count==5,"nc");CK(n.edge_src!=NULL,"alloc");thermal_network_free(&n);P();}
static void t_add(void){T("add");ThermalResistanceNetwork n;thermal_network_init(&n,4);thermal_network_add_edge(&n,0,1,10);thermal_network_add_edge(&n,1,2,20);CK(n.edge_count==2,"ec");thermal_network_free(&n);P();}
static void t_solve(void){T("solve");ThermalResistanceNetwork n;thermal_network_init(&n,4);thermal_network_add_edge(&n,0,1,10);thermal_network_add_edge(&n,1,2,5);thermal_network_add_edge(&n,2,3,8);n.node_power[2]=5;double s[4]={0};int rc=thermal_network_solve_direct(&n,s);CK(rc==0,"ok");CK(fabs(s[0])<1e-10,"s0");thermal_network_free(&n);P();}
static void t_compact(void){T("compact");CompactThermalModel c;compact_thermal_model_from_measurement(&c,5,125,100,85,25);CK(fabs(c.theta_ja-20)<0.1,"tja");CK(fabs(compact_thermal_junction_temp(&c,5,25)-125)<0.1,"Tj");P();}
static void t_fdm(void){T("fdm");ThermalFDMGrid g;thermal_fdm_init(&g,5,5,3,5,5,1);thermal_fdm_set_uniform_k(&g,1.0);thermal_fdm_set_heat_source(&g,1,4,1,4,0,1,1e3);thermal_fdm_solve_steady(&g,0.1,100);double Tm=thermal_fdm_max_temp(&g);CK(Tm>=0,"T>=0");thermal_fdm_free(&g);P();}
int main(void){printf("=== Thermal Tests ===\n");t_init();t_add();t_solve();t_compact();t_fdm();printf("\n%d/%d passed\n",tp,tr);return tp==tr?0:1;}
