#include <stdio.h>
#include "../include/package_types.h"
int main(void){
    printf("=== Electronic Package Type Viewer ===\n\n");
    PackageType types[]={PKG_DIP,PKG_SOP,PKG_QFP,PKG_QFN,PKG_BGA,PKG_CSP,PKG_WLP,PKG_FOWLP,PKG_SiP,PKG_3D_TSV,PKG_HBM,PKG_TO};
    int n=sizeof(types)/sizeof(types[0]);
    printf("%-12s %-30s %-15s %s\n","Designation","Type Name","Family","I/O Density");
    printf("%-12s %-30s %-15s %s\n","-----------","---------","------","----------");
    for(int i=0;i<n;i++){
        PackageDescriptor pkg;
        package_descriptor_default(types[i],&pkg);
        printf("%-12s %-30s %-15s %.1f/mm2\n",pkg.designation,package_type_name(types[i]),
            package_is_chip_scale(&pkg)?"Chip-Scale":"Standard",package_io_density(&pkg));
    }
    printf("\nDone.\n");return 0;
}
