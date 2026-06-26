#include <stdio.h>
#include <math.h>
#include "../include/package_types.h"
#include "../include/thermal_package.h"
int main(void){
    printf("=== BGA-256 Thermal Analysis ===\n\n");
    PackageDescriptor bga;
    package_descriptor_default(PKG_BGA,&bga);
    printf("Package: %s\nBody: %.1f x %.1f mm\nDie: %.1f x %.1f mm\nI/O: %u balls\n",
        bga.designation,bga.body.length_x/1000,bga.body.width_y/1000,
        bga.die.length/1000,bga.die.width/1000,bga.interconnect.count);
    printf("\nThermal: theta_ja=%.1f K/W theta_jc=%.1f K/W Tj_max=%.0f C\n",
        bga.theta_ja,bga.theta_jc,bga.max_junction_temp);
    double Ta=25.0;
    printf("\nPower vs Junction Temp:\n  P[W]  Tj[C]  Status\n");
    for(int i=1;i<=10;i++){
        double P=i*1.0;
        double Tj=Ta+P*bga.theta_ja;
        printf("  %4.1f  %5.0f  %s\n",P,Tj,Tj<=bga.max_junction_temp?"OK":"OVERTEMP");
    }
    printf("\nThermal Network Analysis:\n");
    ThermalResistanceNetwork net;
    thermal_network_init(&net,5);
    thermal_network_add_edge(&net,0,1,bga.theta_jc);
    thermal_network_add_edge(&net,1,2,bga.theta_jb);
    thermal_network_add_edge(&net,0,2,bga.theta_jb*2);
    thermal_network_add_edge(&net,0,3,bga.theta_ja);
    net.node_power[1]=5.0;net.node_power[2]=2.0;
    double sol[5]={0};
    if(thermal_network_solve_direct(&net,sol)==0){
        printf("  Node temps (C above ambient):\n");
        for(unsigned i=0;i<5;i++)printf("    T[%u] = %.1f C\n",i,sol[i]);
    }
    thermal_network_free(&net);
    printf("\nDone.\n");return 0;
}
