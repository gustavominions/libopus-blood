#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "main_FLP.h"

static uint32_t next(uint32_t *seed){return *seed=1664525u*(*seed)+1013904223u;}

int main(void)
{
    const int orders[]={6,8,10,12,16};
    const int lengths[]={19,64,137,288,640};
    uint32_t seed=0x467c3512;
    for(int j=0;j<5;j++)for(int k=0;k<5;k++)for(int t=0;t<32;t++){
        int n=lengths[k],order=orders[j];
        float x[640],a[16],y[640];
        uint64_t h=UINT64_C(14695981039346656037),bits;
        for(int i=0;i<n;i++)x[i]=((int)(next(&seed)>>16)-32768)/8.f;
        for(int i=0;i<order;i++)a[i]=((int)(next(&seed)>>16)-32768)/131072.f;
        silk_LPC_analysis_filter_FLP(y,a,x,n,order);
        for(int i=0;i<n;i++){
            uint32_t b;
            memcpy(&b,y+i,4);
            h=(h^b)*UINT64_C(1099511628211);
        }
        double dot=silk_inner_product_FLP_c(x,y,n);
        memcpy(&bits,&dot,8);
        h=(h^bits)*UINT64_C(1099511628211);
        printf("%d %d %d %" PRIu64 "\n",order,n,t,h);
    }
    return 0;
}
