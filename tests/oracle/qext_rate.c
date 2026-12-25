#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "modes.h"
#include "rate.h"
#include "quant_bands.h"
#include "entenc.h"
#include "entdec.h"
#include "opus_custom.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t hash(uint64_t h,const int *v,int n)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)v[i])*UINT64_C(1099511628211);
    return h;
}
int main(void)
{
    int trial,count=0;uint64_t expected;
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
#ifdef FIXED_POINT
        if(trial%2==0)continue;
#else
        if(trial%2!=0)continue;
#endif
        int selector=trial%4,rate=selector>=2?96000:48000;
        int size=(selector%2==0?960:720)*(selector>=2?2:1);
        int err;
        CELTMode *m=opus_custom_mode_create(rate,size,&err),qm;
        if(!m||err)return 1;
        int ch=1+trial/4%2,lm=trial/8%4,high=trial/32%3==0?0:selector<2?2:14,start=trial/96%3==0?0:trial/96%3==1?5:17;
        int end=high==0&&trial%7==0?m->nbEBands-2:m->nbEBands;
        int cap=4+trial%997,total=trial%19==0?0:(trial*137)%(cap*64+1);
        if(high)compute_qext_mode(&qm,m);
        uint32_t seed=0x7ec02e55+trial;
        celt_glog log[50],highlog[28];
        for(int i=0;i<50;i++){
            int32_t a=((int32_t)(next(&seed)>>16)-32768)*8192;
#ifdef FIXED_POINT
            log[i]=a;
#else
            log[i]=a*(1.f/16777216);
#endif
        }
        for(int i=0;i<28;i++){
            int32_t a=((int32_t)(next(&seed)>>16)-32768)*8192;
#ifdef FIXED_POINT
            highlog[i]=a;
#else
            highlog[i]=a*(1.f/16777216);
#endif
        }
        int tone=next(&seed)>>18,ish=(next(&seed)>>16)<<13;
        unsigned char data[1000]={0};
        ec_enc ec;ec_enc_init(&ec,data,cap);
        int pulses[40]={0},fine[40]={0};
#ifdef FIXED_POINT
        clt_compute_extra_allocation(m,high?&qm:NULL,start,end,high,log,highlog,total,pulses,fine,ch,lm,&ec,1,tone,ish);
#else
        clt_compute_extra_allocation(m,high?&qm:NULL,start,end,high,log,highlog,total,pulses,fine,ch,lm,&ec,1,tone*(1.f/8192),ish*(1.f/536870912));
#endif
        uint64_t h=hash(hash(UINT64_C(14695981039346656037),pulses,40),fine,40);
        celt_glog old[50]={0},error[50]={0};
        int prev[25];
        for(int i=0;i<m->nbEBands;i++)prev[i]=i%8;
        for(int c=0;c<ch;c++)for(int i=start;i<end;i++){
            int j=c*m->nbEBands+i;old[j]=log[j];
#ifdef FIXED_POINT
            error[j]=log[j]>>(prev[i]+6);
#else
            error[j]=((int32_t)(log[j]*16777216.f)>>(prev[i]+6))*(1.f/16777216.f);
#endif
        }
        quant_fine_energy(m,start,end,old,error,prev,fine,&ec,ch);
        for(int i=0;i<50;i++){uint32_t v;memcpy(&v,old+i,4);h=(h^v)*UINT64_C(1099511628211);}
        ec_enc_done(&ec);
        for(int i=0;i<cap;i++)h=(h^data[i])*UINT64_C(1099511628211);
        ec_dec dec;ec_dec_init(&dec,data,cap);
        memset(pulses,0,sizeof(pulses));memset(fine,0,sizeof(fine));
        clt_compute_extra_allocation(m,high?&qm:NULL,start,end,high,NULL,NULL,total,pulses,fine,ch,lm,&dec,0,0,0);
        h=hash(hash(h,pulses,40),fine,40);
        if(h!=expected){fprintf(stderr,"qext allocation %d rate=%d size=%d high=%d start=%d end=%d total=%d %" PRIu64 "/%" PRIu64 "\n",trial,rate,size,high,start,end,total,h,expected);return 2;}
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d qext allocations match native exactly\n",count);
    return count==0;
}
