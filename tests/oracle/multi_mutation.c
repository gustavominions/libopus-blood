#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "opus_multistream.h"

static unsigned char p[262145];
static char hex[524291];
#if defined(ENABLE_RES24)
static int32_t pcm[36*11520];
#elif defined(FIXED_POINT)
static int16_t pcm[36*11520];
#else
static float pcm[36*11520];
#endif
static int digit(char c) {return c>='a'?c-'a'+10:c-'0';}

int main(void)
{
    int index,id,rate,ch,coupled,reset,ignore,fec,len,want,last=0,err,fail=0,count=0,rangefail=0;
    uint32_t wanted_range,range;
    OpusMSDecoder *d=NULL;
    while(scanf("%d%d%d%d%d%d%d%d%d%d%u%524290s",&index,&id,&rate,&ch,&coupled,&reset,&ignore,&fec,&len,&want,&wanted_range,hex)==12) {
        if(len<0||len>262145||(len&&strlen(hex)!=2u*(unsigned)len)||(!len&&strcmp(hex,"-")))return 2;
        if(id!=last) {
            unsigned char mapping[36];
            for(int i=0;i<ch;i++)mapping[i]=i;
            if(d)opus_multistream_decoder_destroy(d);
            d=opus_multistream_decoder_create(rate,ch,ch-coupled,coupled,mapping,&err);
            if(!d||err)return 3;
            last=id;
        }
        if(reset&&opus_multistream_decoder_ctl(d,OPUS_RESET_STATE)!=OPUS_OK)return 4;
        for(int i=0;i<ch-coupled;i++){
            OpusDecoder *stream=NULL;
            if(opus_multistream_decoder_ctl(d,OPUS_MULTISTREAM_GET_DECODER_STATE(i,&stream))!=OPUS_OK||
               opus_decoder_ctl(stream,OPUS_SET_IGNORE_EXTENSIONS(ignore))!=OPUS_OK)return 5;
        }
        for(int i=0;i<len;i++)p[i]=digit(hex[2*i])*16+digit(hex[2*i+1]);
        int max=rate*120/1000,capacity=fec?fec:max;
        for(int i=0;i<max*ch;i++)pcm[i]=-12345;
#if defined(ENABLE_RES24)
        int got=opus_multistream_decode24(d,len?p:NULL,len,pcm,capacity,fec!=0);
#elif defined(FIXED_POINT)
        int got=opus_multistream_decode(d,len?p:NULL,len,pcm,capacity,fec!=0);
#else
        int got=opus_multistream_decode_float(d,len?p:NULL,len,pcm,capacity,fec!=0);
#endif
        if(got>0) {
            if(got>max)return 6;
#ifndef FIXED_POINT
            for(int i=0;i<got*ch;i++)if(!isfinite(pcm[i]))return 7;
#endif
            if(got<max&&pcm[got*ch]!=-12345)return 8;
        }
        if(got<0)got=-1;
        if(got!=want) {
            printf("mismatch %d id %d rate %d ch %d reset %d ignore %d fec %d len %d blood %d native %d\n",index,id,rate,ch,reset,ignore,fec,len,want,got);
            fail++;
        }
        if(got>0&&want>0) {
            if(opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range))!=OPUS_OK)return 9;
            if(range!=wanted_range) {
                printf("range %d id %d rate %d ch %d reset %d ignore %d fec %d got %d blood %u native %u\n",index,id,rate,ch,reset,ignore,fec,got,wanted_range,range);
                rangefail++;
            }
        }
        count++;
    }
    if(d)opus_multistream_decoder_destroy(d);
    printf("%d cases %d mismatches %d range mismatches\n",count,fail,rangefail);
    return fail||rangefail||count!=1280?1:0;
}
