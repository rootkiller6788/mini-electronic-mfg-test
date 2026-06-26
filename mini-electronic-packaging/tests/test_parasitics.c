#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include "../include/electrical_parasitics.h"
static int tr=0,tp=0;
#define T(n) do{tr++;printf("  TEST: %s... ",n);}while(0)
#define P() do{tp++;printf("PASS\n");}while(0)
#define F(m) do{printf("FAIL: %s\n",m);return;}while(0)
#define CK(c,m) do{if(!(c)){F(m);}}while(0)
static void t_wbL(void){T("wbL");double L=wirebond_inductance(2000,25,200);CK(L>0&&L<10,"L");CK(wirebond_inductance(-1,25,200)<0,"bad");P();}
static void t_wbR(void){T("wbR");double R=wirebond_resistance(2000,25,22.14);CK(R>0&&R<1,"R");P();}
static void t_via(void){T("via");CK(bga_via_inductance(1600,100)>0,"vL");CK(bga_via_capacitance(500,1000,1600,4.4)>0,"vC");P();}
static void t_tsv(void){T("tsv");CK(tsv_resistance(10,50,17)>0,"R");CK(tsv_inductance(10,50)>0,"L");CK(tsv_capacitance(10,0.5,50,3.9)>0,"C");P();}
static void t_z0(void){T("z0");double z= microstrip_impedance(200,100,18,4.4);CK(z>30&&z<100,"ms");double z2=stripline_impedance(150,400,18,4.4);CK(z2>30&&z2<100,"sl");P();}
static void t_il(void){T("IL");double il=insertion_loss_db(10,2e-9,0.5e-12,0,0.05,1e9,50);CK(il>0,"il>0");P();}
static void t_xtalk(void){T("xtalk");double k=crosstalk_coefficient(0.5,2,0.1,1);CK(k>0&&k<1,"k");P();}
static void t_ssn(void){T("ssn");double v=simultaneous_switching_noise(1e-9,100e-12,1e6,32);CK(v>0,"v>0");P();}
int main(void){printf("=== Parasitics Tests ===\n");t_wbL();t_wbR();t_via();t_tsv();t_z0();t_il();t_xtalk();t_ssn();printf("\n%d/%d passed\n",tp,tr);return tp==tr?0:1;}
