#include <stdio.h>
#include <math.h>
#include "../include/thermal_package.h"
int main(void){
    printf("=== 3D Thermal FDM Simulation ===\n\n");
    ThermalFDMGrid g;
    thermal_fdm_init(&g,20,20,10,10,10,1);
    thermal_fdm_set_region_k(&g,0,20,0,20,0,3,148.0);
    thermal_fdm_set_region_k(&g,0,20,0,20,3,5,3.0);
    thermal_fdm_set_region_k(&g,0,20,0,20,5,8,398.0);
    thermal_fdm_set_uniform_k(&g,1.0);
    thermal_fdm_set_region_k(&g,0,20,0,20,0,5,148.0);
    thermal_fdm_set_heat_source(&g,5,15,5,15,0,1,1e9);
    g.ambient_temp=25.0;g.htc_top=100;g.htc_bottom=50;g.htc_side=10;
    printf("Grid: %ux%ux%u\nSolving steady-state...\n",g.nx,g.ny,g.nz);
    if(thermal_fdm_solve_steady(&g,0.01,10000)==0){
        printf("Max T: %.1f C\n",thermal_fdm_max_temp(&g));
        printf("Center column profile:\n");
        for(unsigned z=0;z<g.nz;z++)
            printf("  z=%u: %.1f C\n",z,thermal_fdm_temp_at(&g,g.nx/2,g.ny/2,z));
    }
    printf("\nSpreading Resistance: %.3f K/W\n",thermal_spreading_resistance(1e-4,1e-2,0.001,148));
    printf("TIM Resistance: %.3f K/W\n",thermal_tim_resistance(3,1e-4,5e-5));
    thermal_fdm_free(&g);
    printf("\nDone.\n");return 0;
}
