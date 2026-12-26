#include <stdint.h>
#include <stdio.h>
#include "opus_types.h"
#include "resampler_structs.h"
#include "resampler_private.h"
#include "SigProc_FIX.h"

int main(void)
{
    const int rates[]={8,12,16,24,48,96};
    uint32_t seed=0x7d234ca1;
    for(int enc=0;enc<=1;enc++)for(int i=0;i<(enc?6:3);i++)for(int j=0;j<(enc?3:6);j++){
        int from=rates[i],to=rates[j];
        if(enc&&from==96&&to!=16)continue;
        silk_resampler_state_struct s;
        if(silk_resampler_init(&s,from*1000,to*1000,enc))return 1;
        for(int t=0;t<64;t++){
            int ms=t%4==0?1:t%4==1?10:t%4==2?20:40;
            int16_t x[3840],y[3840];
            int n=from*ms,m=to*ms;
            for(int j=0;j<n;j++){
                seed=1664525u*seed+1013904223u;
                x[j]=(int16_t)((seed>>16)-32768);
            }
            if(silk_resampler(&s,y,x,n))return 2;
            fwrite(x,2,n,stdout);
            fwrite(y,2,m,stdout);
        }
    }
    for(int t=0;t<64;t++){
        int ms=t%2==0?30:40;
        int n=12*ms,m=8*ms;
        int32_t state[6]={0};
        int16_t x[480],y[320];
        for(int j=0;j<n;j++){
            seed=1664525u*seed+1013904223u;
            x[j]=(int16_t)((seed>>16)-32768);
        }
        silk_resampler_down2_3(state,y,x,n);
        fwrite(x,2,n,stdout);
        fwrite(y,2,m,stdout);
    }
    return 0;
}
