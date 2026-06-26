#include <stdio.h>
#include <math.h>
#include "../include/electrical_parasitics.h"
int main(void){
    printf("=== Wire Bond Inductance Analysis ===\n\n");
    double lengths[]={1000,2000,3000,5000};
    double diameters[]={18,25,33,50};
    double heights[]={100,200,500};
    printf("Bond Wire Self-Inductance [nH]:\n  Len[um]  Dia[um]  Ht[um]   L[nH]\n");
    for(int li=0;li<4;li++)for(int di=0;di<4;di++)for(int hi=0;hi<3;hi++){
        double L=wirebond_inductance(lengths[li],diameters[di],heights[hi]);
        if(L>0)printf("  %6.0f    %5.0f    %4.0f   %7.4f\n",lengths[li],diameters[di],heights[hi],L);
    }
    printf("\nMutual Inductance (L1=L2=2000um, H=200um):\n  Sep[um]   M[nH]\n");
    for(double s=50;s<=500;s+=50){
        double M=wirebond_mutual_inductance(2000,2000,s,200);
        if(M>0)printf("  %6.0f   %6.4f\n",s,M);
    }
    printf("\nCrosstalk Analysis:\n");
    double Ls=wirebond_inductance(2000,25,200);
    double M=wirebond_mutual_inductance(2000,2000,100,200);
    printf("  KL = M/L = %.4f (%.1f%% crosstalk)\n",M/Ls,M/Ls*100);
    printf("\nDone.\n");return 0;
}
