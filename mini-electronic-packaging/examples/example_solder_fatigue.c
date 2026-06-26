#include <stdio.h>
#include <math.h>
#include "../include/mechanical_reliability.h"
int main(void){
    printf("=== Solder Joint Fatigue Life Prediction ===\n\n");
    double Ld=5000.0,h=200.0,da=16.0;
    printf("Die edge: %.1f mm, Solder height: %.0f um, CTE mismatch: %.1f ppm/K\n\n",Ld/1000,h,da);
    printf("Thermal Cycling Fatigue (SAC305):\n  dT[K]  ShearStrain  Nf_Darveaux\n");
    double dTs[]={50,75,100,125,165};
    for(int i=0;i<5;i++){
        double g=solder_shear_strain(Ld/2,da,dTs[i],h);
        double nf=solder_darveaux_life(Ld/2,da,dTs[i],h,1.0);
        printf("  %4.0f    %10.6f   %10.0f\n",dTs[i],g,nf);
    }
    printf("\nWeibull Reliability (beta=2.5, eta=3000):\n  Cycles  Reliability  N50=%.0f  B10=%.0f\n",
        weibull_n50(2.5,3000,0),weibull_b10(2.5,3000,0));
    for(double c=500;c<=6000;c+=1000)printf("  %6.0f    %10.4f\n",c,weibull_reliability(c,2.5,3000,0));
    printf("\nDone.\n");return 0;
}
