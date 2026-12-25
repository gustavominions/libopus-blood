#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "dred_encoder.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t add(uint64_t h,uint64_t v){return(h^v)*UINT64_C(1099511628211);}
static uint64_t floats(uint64_t h,const float *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,x+i,4);h=add(h,v);}
    return h;
}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    unsigned char *blob=malloc(size);
    if(!blob||fread(blob,1,size,f)!=(size_t)size)return 1;
    fclose(f);
    int trial,count=0;uint64_t expected;
    int rates[]={8000,12000,16000,24000,48000,96000};
    int durations[]={1,2,4,8,16,24,48};
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
        DREDEnc st;
        memset(&st,0,sizeof(st));
        int rate=rates[trial%6],channels=1+(trial/6)%2;
        dred_encoder_init(&st,rate,channels);
        if(dred_encoder_load_model(&st,blob,size))return 3;
        uint32_t seed=0x53a8f017+trial;
        float pcm[23040];
        unsigned char act[416]={0},buf[1000];
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<72;i++){
            int n=rate*durations[(trial/12+i)%7]/400;
            int active=trial%3==0?1:trial%3==1?i%8<4:i%7>=4;
            for(int j=0;j<n*channels;j++)pcm[j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/65536);
            dred_compute_latents(&st,pcm,n,rate/100,0);
            int n400=n*400/rate;
            memmove(act+n400,act,416-n400);memset(act,active,n400);
            h=add(h,st.latents_buffer_fill);h=add(h,(uint32_t)st.dred_offset);h=add(h,st.latent_offset);
            if(st.latents_buffer_fill){
                h=floats(h,st.state_buffer,50);h=floats(h,st.latents_buffer,25);
            }
            int lim=8+(trial+i*73)%500;
            int len=dred_encode_silk_frame(&st,buf,1+(trial+i)%26,lim,4+i%10,i%7,15,act,0);
            h=add(h,len);
            for(int j=0;j<len;j++)h=add(h,buf[j]);
        }
        if(h!=expected){fprintf(stderr,"dred stream %d %" PRIu64 "/%" PRIu64 "\n",trial,h,expected);return 2;}
        count++;
    }
    free(blob);
    printf("%d dred stream sequences match scalar native exactly\n",count);
    return count==0;
}
