#include "cases.h"
#include "workload.h"
#include <windows.h>
#include <string.h>
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--bench")) {
        LARGE_INTEGER hz,start,end;
        Small data[ELEMENTS];
        fill_buffer(data);
        if(!QueryPerformanceFrequency(&hz)) return 1;
        for(unsigned i=0;i<=ROUNDS;i++){
            QueryPerformanceCounter(&start);
            Word sum=baseline(data);
            QueryPerformanceCounter(&end);
            if(i) printf("%.5f %016llx\n",(end.QuadPart-start.QuadPart)*1e9/hz.QuadPart/ITERATIONS,sum);
        }
        return 0;
    }
    Word seed=275, out[WORKLOADS];
    for(unsigned i=0;i<CASES;i++){
        struct Inputs x=inputs(i,&seed);
        reference(&x,out);
        print_row(out);
    }
    return 0;
}
