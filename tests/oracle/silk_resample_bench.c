#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus_types.h"
#include "resampler_structs.h"
#include "resampler_private.h"

int main(int argc,char **argv)
{
    if(argc!=4)return 1;
    int from=atoi(argv[1]),to=atoi(argv[2]),ms=atoi(argv[3]);
    if(from<=0||to<=0||ms<=0||ms>40||from>96||to>96)return 2;
    int n=from*ms,m=to*ms;
    silk_resampler_state_struct s;
    if(silk_resampler_init(&s,from*1000,to*1000,from>to))return 3;
    int16_t x[3840],y[3840];
    uint32_t seed=0x91d9c7ab;
    for(int i=0;i<n;i++){seed=1664525u*seed+1013904223u;x[i]=(int16_t)seed;}
    uint64_t h=UINT64_C(14695981039346656037);
    for(int f=0;f<16384;f++){
        seed=1664525u*seed+1013904223u;
        x[f%n]=(int16_t)seed;
        if(silk_resampler(&s,y,x,n))return 4;
        h=(h^(uint16_t)y[f%m])*UINT64_C(1099511628211);
    }
    printf("%" PRIu64 "\n",h);
    return 0;
}
