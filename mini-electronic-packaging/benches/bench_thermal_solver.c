#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../include/thermal_package.h"
int main(void){
    printf("=== Thermal Solver Benchmark ===\n\n");
    ThermalResistanceNetwork net;
    thermal_network_init(&net,50);
    for(unsigned i=0;i<49;i++)thermal_network_add_edge(&net,i,i+1,10+i*0.5);
    for(unsigned i=0;i<48;i++)thermal_network_add_edge(&net,i,i+2,25);
    for(unsigned i=5;i<45;i+=5)net.node_power[i]=1.0;
    clock_t start=clock();
    for(int iter=0;iter<10000;iter++){double sol[50]={0};thermal_network_solve_direct(&net,sol);}
    double t=(double)(clock()-start)/CLOCKS_PER_SEC;
    printf("Direct: 10000 solves in %.3f s (%.1f us/solve)\n",t,t/10000*1e6);
    start=clock();
    for(int iter=0;iter<10000;iter++){double sol[50]={0};thermal_network_solve_iterative(&net,sol,1e-6,1000);}
    t=(double)(clock()-start)/CLOCKS_PER_SEC;
    printf("Iterative: 10000 solves in %.3f s (%.1f us/solve)\n",t,t/10000*1e6);
    thermal_network_free(&net);
    printf("Done.\n");return 0;
}
