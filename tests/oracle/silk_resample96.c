#include <stdint.h>
#include <stdio.h>
#include "opus_types.h"
#include "resampler_structs.h"
#include "resampler_private.h"
#include "SigProc_FIX.h"

int main(void)
{
    const int in[]={96,8,12,16};
    const int out[]={16,96,96,96};
    uint32_t seed=0x7d234ca1;
    for(int i=0;i<4;i++){
        silk_resampler_state_struct s;
        if(silk_resampler_init(&s,in[i]*1000,out[i]*1000,i==0))return 1;
        for(int t=0;t<64;t++){
            int ms=t%4==0?1:t%4==1?10:t%4==2?20:40;
            int16_t x[3840],y[3840];
            int n=in[i]*ms,m=out[i]*ms;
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
