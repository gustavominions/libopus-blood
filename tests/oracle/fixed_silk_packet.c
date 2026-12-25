#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "main_FIX.h"
#include "API.h"
#include "entenc.h"
static uint32_t next(uint32_t *seed){return *seed=1664525u*(*seed)+1013904223u;}
static uint64_t digest(const int32_t *x,int n,uint64_t h)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}
int main(void)
{
    int fs,api,channels,ms,level,fec,trial,count=0,fail=0;
    uint64_t expected;
    int size=0;silk_Get_Encoder_Size(&size,2);void *st=malloc(size);
    silk_EncControlStruct q;
    while(scanf("%d %d %d %d %d %d %d %" SCNu64,&fs,&api,&channels,&ms,&level,&fec,&trial,&expected)==8) {
        uint32_t seed=0x78a5b431+trial;
        int bitrate=channels*(14000+level*3000),budget=bitrate*ms/1000;
        if(trial==0){
            memset(&q,0,sizeof(q));silk_InitEncoder(st,channels,0,&q);
            q.nChannelsAPI=channels;q.nChannelsInternal=channels;
            q.API_sampleRate=api*1000;q.maxInternalSampleRate=fs*1000;q.minInternalSampleRate=fs*1000;q.desiredInternalSampleRate=fs*1000;
            q.payloadSize_ms=ms;q.bitRate=bitrate;q.complexity=level;q.packetLossPercentage=fec?15:0;q.useInBandFEC=fec;q.LBRR_coded=fec;q.useCBR=0;
        }
        q.maxBits=budget;q.useCBR=trial%2;
        int16_t pcm[5760];
        for(int i=0;i<api*ms*channels;i++){
            int v=((int32_t)(next(&seed)&65535)-32768)>>(trial%7);
            if(i>=2*api*channels && trial%4!=0)v=(v>>3)+(pcm[i-2*api*channels]-(pcm[i-2*api*channels]>>3));
            pcm[i]=v;
        }
        unsigned char bytes[1276]={0};ec_enc r;ec_enc_init(&r,bytes,sizeof(bytes));
        int nbytes=1275;
        int rc=silk_Encode(st,&q,pcm,api*ms,&r,&nbytes,0,-1);
        if(rc){fprintf(stderr,"silk encode rc=%d\n",rc);return 3;}
        int bits=ec_tell(&r);uint32_t range=r.rng;ec_enc_done(&r);
        int32_t v[1276];uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<nbytes;i++)v[i]=bytes[i];h=digest(v,nbytes,h);
        int32_t end[]={nbytes,bits,(int32_t)range,q.internalSampleRate/1000,q.signalType==2,q.offset};h=digest(end,6,h);
        if(h!=expected){if(fail<20)fprintf(stderr,"packet %d %d %d %d %d %d %d n=%d bits=%d range=%u %" PRIu64 "/%" PRIu64 "\n",fs,api,channels,ms,level,fec,trial,nbytes,bits,range,h,expected);fail++;}
        count++;
    }
    free(st);
    printf("%d fixed SILK packets, %d mismatch\n",count,fail);
    return fail!=0||count==0;
}
