#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "opus.h"
static unsigned char p[22956];
static char hex[45913];
#if defined(ENABLE_RES24)
static int32_t pcm[23040];
#elif defined(FIXED_POINT)
static int16_t pcm[23040];
#else
static float pcm[23040];
#endif
static int digit(char c) {return c>='a'?c-'a'+10:c-'0';}
int main(void) {
    int index,id,rate,ch,reset,ignore,len,want,last=0,err,fail=0,count=0,rangefail=0;
    uint32_t wanted_range,range;
    OpusDecoder *d=NULL;
    while(scanf("%d%d%d%d%d%d%d%d%u%45912s",&index,&id,&rate,&ch,&reset,&ignore,&len,&want,&wanted_range,hex)==10) {
        if(len<1||len>22956||strlen(hex)!=2u*(unsigned)len)return 2;
        if(id!=last) {
            if(d)opus_decoder_destroy(d);
            d=opus_decoder_create(rate,ch,&err);
            if(!d||err)return 3;
            last=id;
        }
        if(reset&&opus_decoder_ctl(d,OPUS_RESET_STATE)!=OPUS_OK)return 4;
        if(opus_decoder_ctl(d,OPUS_SET_IGNORE_EXTENSIONS(ignore))!=OPUS_OK)return 5;
        for(int i=0;i<len;i++)p[i]=digit(hex[2*i])*16+digit(hex[2*i+1]);
        for(int i=0;i<23040;i++)pcm[i]=-12345;
#if defined(ENABLE_RES24)
        int got=opus_decode24(d,p,len,pcm,23040/ch,0);
#elif defined(FIXED_POINT)
        int got=opus_decode(d,p,len,pcm,23040/ch,0);
#else
        int got=opus_decode_float(d,p,len,pcm,23040/ch,0);
#endif
        if(got>0) {
            if(got*ch>23040)return 6;
#ifndef FIXED_POINT
            for(int i=0;i<got*ch;i++)if(!isfinite(pcm[i]))return 7;
#endif
            if(got*ch<23040&&pcm[got*ch]!=-12345)return 8;
        }
        if(got<0)got=-1;
        if(got!=want) {
            printf("mismatch %d id %d rate %d ch %d reset %d ignore %d len %d blood %d native %d\n",index,id,rate,ch,reset,ignore,len,want,got);
            fail++;
        }
        if(got>0&&want>0) {
            if(opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range))!=OPUS_OK)return 9;
            if(range!=wanted_range) {
                printf("range %d id %d rate %d ch %d reset %d ignore %d got %d blood %u native %u\n",index,id,rate,ch,reset,ignore,got,wanted_range,range);
                rangefail++;
            }
        }
        count++;
    }
    if(d)opus_decoder_destroy(d);
    printf("%d cases %d mismatches %d range mismatches\n",count,fail,rangefail);
    return fail||rangefail||count!=3840?1:0;
}
