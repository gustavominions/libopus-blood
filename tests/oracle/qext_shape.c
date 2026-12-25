#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include "opus_custom.h"
#include "modes.h"
#include "bands.h"
#include "entenc.h"
#include "celt.h"
#include "vq.h"

static uint64_t digest(const unsigned char *x, int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for (int i=0;i<n;++i) h=(h^x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int error;
    const CELTMode *m=opus_custom_mode_create(48000,960,&error);
    CELTMode high;
    compute_qext_mode(&high,m);
    for (unsigned t=0;t<1536;++t) {
        const CELTMode *mode=(t<512||t>=1024)?m:&high;
        int end=(t<512||t>=1024)?21:2;
        int lm=t%4,ch=1+t/4%2,dual=ch==2&&t/8%2;
        int transient=t/16%2,spread=t/32%4,complexity=(t/64%2)*8;
        int intensity=(t<512||t>=1024)?12+t/128%4:1+t/128%2;
        int pulses[21]={0},extra[21]={0},cap[21],tf[21]={0};
        unsigned char buf[512]={0},ext[1024]={0},masks[42]={0};
        celt_norm x[960]={0},y[960]={0};
        celt_ener energy[42];
        uint32_t seed=0x2a66d07b+t;
        ec_enc r,q;
        init_caps(m,cap,lm,ch);
        for (int c=0;c<ch;++c) for (int i=0;i<end;++i) {
            int a=mode->eBands[i]<<lm,b=mode->eBands[i+1]<<lm;
            celt_norm *v=c?y:x;
#ifdef FIXED_POINT
            for(int j=a;j<b;++j) {seed=celt_lcg_rand(seed);v[j]=((int)(seed>>16)-32768)*128;}
            renormalise_vector(v+a,b-a,2147483647,0);
#else
            float s=0.f;
            for(int j=a;j<b;++j) {seed=celt_lcg_rand(seed);v[j]=((int)(seed>>16)-32768)/32768.f;s+=v[j]*v[j];}
            float g=1.f/sqrtf(s);
            for(int j=a;j<b;++j) v[j]*=g;
#endif
        }
        for (int i=0;i<end;++i) {
            int n=(mode->eBands[i+1]-mode->eBands[i])<<lm;
            pulses[i]=n*ch*(10+t/32%64);
            extra[i]=t<512?n*ch*(18+t/16%92):0;
        }
#ifdef FIXED_POINT
        for (int i=0;i<42;++i) energy[i]=1048576;
#else
        for (int i=0;i<42;++i) energy[i]=1;
#endif
        ec_enc_init(&r,buf,sizeof(buf));ec_enc_init(&q,ext,t<512?sizeof(ext):0);
        quant_all_bands(1,mode,0,end,x,ch==2?y:NULL,masks,energy,pulses,transient,spread,dual,intensity,tf,
            sizeof(buf)*64,0,&r,lm,end,&seed,complexity,0,0,&q,extra,t<512?sizeof(ext)*64:0,(t<512||t>=1024)?cap:NULL);
        printf("%u %u %u %u %u",t,r.rng,q.rng,ec_tell_frac(&r),ec_tell_frac(&q));
        ec_enc_done(&r);
        if(t<512)ec_enc_done(&q);
        printf(" %llu %llu\n",(unsigned long long)digest(buf,sizeof(buf)),(unsigned long long)digest(ext,t<512?sizeof(ext):0));
    }
    return 0;
}
