#include <stdint.h>
#include <stdio.h>
#include "mathops.h"

int main(void)
{
    uint32_t seed=0xc73916e5;
    for(int i=0;i<16384;i++){
        union {uint32_t u;float f;} a,b,x,y;
        seed=1664525u*seed+1013904223u;
        a.f=(float)(int32_t)(seed>>8)/262144.f-32.f;
        seed=1664525u*seed+1013904223u;
        b.u=(seed&0x7fffff)|((27+(seed>>24)%201)<<23);
        x.f=celt_exp2(a.f);
        y.f=celt_log2(b.f);
        uint32_t row[]={a.u,b.u,x.u,y.u};
        if(fwrite(row,sizeof(*row),4,stdout)!=4)return 1;
    }
    return 0;
}
