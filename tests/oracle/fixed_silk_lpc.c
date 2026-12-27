#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
#include "main_FIX.h"
#include "mathops.h"

static uint64_t digest(const int32_t *x,int n,uint64_t h)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int len,parts,p,trial,count=0,gains=0;
    uint64_t expected;
    while(scanf("%d %d %d %d %" SCNu64,&len,&parts,&p,&trial,&expected)==5) {
        if (!len) {
            int16_t lpc[16]={0};
            uint32_t seed=0x6a97612fu+trial;
            for(int k=0;k<p;k++) {
                seed=1664525u*seed+1013904223u;
                lpc[k]=((int32_t)(seed>>16)-32768)>>(trial%12);
            }
            uint64_t gain=(uint32_t)silk_LPC_inverse_pred_gain_c(lpc,p);
            if(gain!=expected) {fprintf(stderr,"silk inverse gain %d %d %" PRIu64 "/%" PRIu64 "\n",p,trial,gain,expected);return 2;}
            gains++;
            continue;
        }
        int16_t x[384],win[120],rc[24];
        int32_t ac[25],a[24],r[24],scale,scale2,e,e2,nrg,q;
        uint32_t seed=0x18ead11f+trial;
        for(int i=0;i<len*parts;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t v=((int32_t)(seed&65535)-32768)>>(trial%12);
            x[i]=trial%7==0?0:trial%5==0?celt_cos_norm(i*791+trial*32)>>2:v;
        }
        uint64_t h=UINT64_C(14695981039346656037);
        int wlen=16+4*(trial%27);
        if(wlen>len*parts)wlen=len*parts;
        silk_apply_sine_window(win,x,1+(trial%2),wlen);
        for(int i=0;i<wlen;i++)h=(h^(uint32_t)(int32_t)win[i])*UINT64_C(1099511628211);
        silk_autocorr(ac,&scale,x,len*parts,p+1,0);
        h=digest(ac,p+1,h);h=digest(&scale,1,h);
        e=silk_schur(rc,ac,p);
        silk_k2a(a,rc,p);
        for(int i=0;i<p;i++)h=(h^(uint32_t)(int32_t)rc[i])*UINT64_C(1099511628211);
        h=digest(a,p,h);h=digest(&e,1,h);
        silk_warped_autocorrelation_FIX_c(ac,&scale2,x,(trial%7)*2500,len*parts,p);
        h=digest(ac,p+1,h);h=digest(&scale2,1,h);
        e2=silk_schur64(r,ac,p);
        silk_k2a_Q16(a,r,p);
        h=digest(r,p,h);h=digest(a,p,h);h=digest(&e2,1,h);
        silk_burg_modified_c(&nrg,&q,a,x,1<<(20+trial%10),len,parts,p,0);
        h=digest(a,p,h);h=digest(&nrg,1,h);h=digest(&q,1,h);
        if(h!=expected) {fprintf(stderr,"silk lpc %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",len,parts,p,trial,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK LPC configurations match native exactly\n",count);
    printf("%d inverse gain configurations match native exactly\n",gains);
    return count==0||gains!=8192;
}
