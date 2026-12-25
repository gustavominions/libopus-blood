#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "freq.h"
static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t hash(uint64_t h,const float *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,&x[i],4);h=(h^v)*UINT64_C(1099511628211);}
    return h;
}
#define H UINT64_C(14695981039346656037)
int main(void)
{
    int trial,count=0;uint64_t expected[6];
    while(scanf("%d %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64,&trial,expected,expected+1,expected+2,expected+3,expected+4,expected+5)==7){
        uint32_t seed=0x49371f13+trial;
        float x[320],e[18],d[18],lpc[16];
        kiss_fft_cpx freq[161];
        uint64_t h[6];
        for(int i=0;i<320;i++)x[i]=(int32_t)(next(&seed)>>16)-32768;
        apply_window(x);h[0]=hash(H,x,320);
        forward_transform(freq,x);h[1]=H;
        for(int i=0;i<161;i++){float v[]={freq[i].r,freq[i].i};h[1]=hash(h[1],v,2);}
        lpcn_compute_band_energy(e,freq);h[2]=hash(H,e,18);
        for(int i=0;i<18;i++)e[i]=((int32_t)(next(&seed)>>16)-32768)*(1.f/65536);
        dct(d,e);h[3]=hash(H,d,18);
        float err=lpc_from_cepstrum(lpc,d);h[4]=hash(hash(H,lpc,16),&err,1);
        float burg[36];burg_cepstral_analysis(burg,x);h[5]=hash(H,burg,36);
        for(int i=0;i<6;i++)if(h[i]!=expected[i]){fprintf(stderr,"lpcnet %d stage %d %" PRIu64 "/%" PRIu64 "\n",trial,i,h[i],expected[i]);return 2;}
        count++;
    }
    printf("%d lpcnet spectral sequences match scalar native exactly\n",count);
    return count==0;
}
