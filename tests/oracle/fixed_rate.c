#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "celt_encoder.c"

static uint32_t next(uint32_t *seed) {return *seed=1664525u*(*seed)+1013904223u;}
static uint64_t digest(const int32_t *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int rate,frame,lm,trial,depth,total,trim,saving0,v,count=0,err;
    uint64_t h,imp,spread;
    CELTMode *m=NULL;
    uint32_t seed;
    opus_val16 saving=0;
    AnalysisInfo analysis;
    memset(&analysis,0,sizeof(analysis));
    while(scanf("%d %d %d %d %d %d %d %d %d %" SCNu64 " %" SCNu64 " %" SCNu64,
       &rate,&frame,&lm,&trial,&depth,&total,&trim,&saving0,&v,&h,&imp,&spread)==12) {
        if(trial==0) {
            if(m)opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err)return 1;
            seed=0x420feed1;saving=0;
        }
        int n=m->shortMdctSize<<lm,ch=1+trial%2,end=m->effEBands-trial%2,start=trial%3;
        int32_t log[50]={0},log2[50]={0},old[50]={0},surround[25]={0},x[2048]={0};
        for(int i=0;i<ch*m->nbEBands;i++) {
            log[i]=((int32_t)(next(&seed)&65535)-32768)*4096;
            log2[i]=((int32_t)(next(&seed)&65535)-32768)*4096;
            old[i]=((int32_t)(next(&seed)&65535)-32768)*4096;
        }
        for(int i=0;i<end;i++) {
            uint32_t q=next(&seed);
            surround[i]=trial%5==0?(int32_t)(q&65535)*512:0;
        }
        for(int c=0;c<ch;c++)for(int i=0;i<end;i++) {
            int at=c*n+(m->eBands[i]<<lm),len=(m->eBands[i+1]-m->eBands[i])<<lm;
            for(int j=at;j<at+len;j++)x[j]=((int32_t)(next(&seed)&65535)-32768)*64;
            renormalise_vector(x+at,len,Q31ONE,0);
        }
        if(trial%4==1&&ch==2)memcpy(x+n,x,n*sizeof(*x));
        int lsb=16+trial%9,bytes=10+trial*29,transient=trial%3==0;
        int vbr=trial%2!=0||trial%5==0,constrained=trial%4<2,lfe=trial%7==0;
        int freq=trial*871,strength=trial%4==0?530000000:0;
        int offsets[25]={0},importance[25]={0},weights[25]={0},boost=0;
        int d=dynalloc_analysis(log,log2,old,m->nbEBands,start,end,ch,offsets,lsb,m->logN,transient,vbr,constrained,m->eBands,lm,bytes,&boost,lfe,surround,&analysis,importance,weights,freq,strength);
        if(d!=depth||boost!=total||digest(offsets,25)!=h||digest(importance,25)!=imp||digest(weights,25)!=spread) {
            fprintf(stderr,"dynalloc %d %d %d %d depth=%d/%d boost=%d/%d offsets=%" PRIu64 "/%" PRIu64 " importance=%" PRIu64 "/%" PRIu64 " spread=%" PRIu64 "/%" PRIu64 "\n",rate,frame,lm,trial,d,depth,boost,total,digest(offsets,25),h,digest(importance,25),imp,digest(weights,25),spread);
            return 2;
        }
        int estimate=trial%9*1920,masking=(trial%7-3)*(1<<21),bitrate=16000+trial*3400,intensity=end-trial%4;
        int tr=alloc_trim_analysis(m,x,log,end,lm,ch,n,&analysis,&saving,estimate,intensity,masking,bitrate,0);
        if(tr!=trim||saving!=saving0) {
            fprintf(stderr,"trim %d %d %d %d trim=%d/%d saving=%d/%d\n",rate,frame,lm,trial,tr,trim,saving,saving0);
            return 3;
        }
        int target=compute_vbr(m,&analysis,bytes*64,lm,bitrate,trial%3==0?0:end,ch,intensity,constrained,saving,boost,estimate,0,d,lfe,trial%4==0,masking,masking*2);
        if(target!=v) {fprintf(stderr,"vbr %d %d %d %d %d/%d\n",rate,frame,lm,trial,target,v);return 4;}
        count++;
    }
    if(m)opus_custom_mode_destroy(m);
    printf("%d fixed dynalloc, trim and VBR configurations match native exactly\n",count);
    return count==0;
}
