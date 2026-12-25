#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#define RESYNTH
#include "celt_decoder.c"

static uint32_t next(uint32_t *seed)
{
    return *seed=1664525u*(*seed)+1013904223u;
}

static uint64_t digest(const int32_t *x,int n,uint64_t h)
{
    for(int i=0;i<n;i++) h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int rate,frame,lm,coded,channels,tr,down,count=0,err;
    uint64_t expected;
    OpusCustomMode *m=NULL;
    while(scanf("%d %d %d %d %d %d %d %" SCNu64,&rate,&frame,&lm,&coded,&channels,&tr,&down,&expected)==8) {
        if(!m||m->Fs!=rate||(m->shortMdctSize<<m->maxLM)!=frame) {
            if(m) opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err) return 1;
        }
        int n=m->shortMdctSize<<lm,ov=m->overlap,stride=m->nbEBands;
        int32_t x[2048],log[64],out0[1536]={0},out1[1536]={0},emph[1024],mem[2]={0},pre=0;
        int32_t *out[2]={out0,out1};
        int32_t history[2048],copy[1024];
        int16_t pcm[2048],input[2048];
        uint32_t seed=0x783defad;
        uint64_t h=UINT64_C(14695981039346656037);
        for(int trial=0;trial<3;trial++) {
            for(int i=0;i<coded*n;i++) x[i]=((int32_t)(next(&seed)&65535)-32768)*128;
            for(int i=0;i<coded*stride;i++) log[i]=((int32_t)(next(&seed)&65535)-49000)*2048;
            for(int i=0;i<channels*n/down;i++) pcm[i]=input[i]=(int16_t)(next(&seed)>>16);
            celt_preemphasis(input,emph,n,channels,down,m->preemph,&pre,0);
            h=digest(emph,n,h);
            h=digest(&pre,1,h);
            celt_synthesis(m,x,out,log,trial%2,m->effEBands,coded,channels,tr,lm,down,trial==2,0);
            h=digest(out0,n+ov/2,h);
            if(channels==2) h=digest(out1,n+ov/2,h);
            deemphasis(out,pcm,n,channels,down,m->preemph,mem,trial==1,0);
            for(int i=0;i<channels*n/down;i++) h=(h^(uint32_t)(int32_t)pcm[i])*UINT64_C(1099511628211);
            h=digest(mem,2,h);
            for(int i=0;i<1024+n;i++) history[i]=((int32_t)(next(&seed)&65535)-32768)*16384;
            int t0=trial==0?0:17+2*down,g0=trial==0?0:-16384+(coded<<10),tap0=coded-1;
            int t1=trial==1?t0:127+lm,g1=trial==2?0:trial==1?g0:16384,tap1=trial==1?tap0:2;
            comb_filter(copy,history+1024,t0,t1,n,g0,g1,tap0,tap1,m->window,ov,0);
            h=digest(copy,n,h);
            comb_filter(history+1024,history+1024,t0,t1,n,g0,g1,tap0,tap1,m->window,ov,0);
            h=digest(history+1024,n,h);
            memmove(out0,out0+n,(ov/2)*sizeof(*out0));
            memmove(out1,out1+n,(ov/2)*sizeof(*out1));
        }
        if(h!=expected) {
            fprintf(stderr,"synthesis rate=%d frame=%d lm=%d coded=%d channels=%d transient=%d down=%d got=%" PRIu64 " expected=%" PRIu64 "\n",rate,frame,lm,coded,channels,tr,down,h,expected);
            return 2;
        }
        count++;
    }
    if(m) opus_custom_mode_destroy(m);
    printf("%d fixed synthesis, emphasis and comb filter configurations match native exactly\n",count);
    return count==0;
}
