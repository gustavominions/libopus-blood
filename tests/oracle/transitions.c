#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "opus.h"

int main(void)
{
    unsigned id, range;
    int rate,ch,n,err,frames=0,count=0,changes=0,previous=-1;
    unsigned char p[7664];
    char hex[15329];
    opus_int16 pcm[11520];
    OpusDecoder *d=NULL;
    while(scanf("%u %d %d %d %u %15328s",&id,&rate,&ch,&n,&range,hex)==6) {
        if (!frames) {
            d=opus_decoder_create(rate,ch,&err);
            if (err) return 1;
            previous=-1;
        }
        int len=strlen(hex)/2;
        for(int i=0;i<len;i++) { unsigned x; if(sscanf(hex+2*i,"%2x",&x)!=1)return 2; p[i]=x; }
        int mode=p[0]&128?2:(p[0]&96)==96?1:0;
        if(previous>=0 && mode!=previous) changes++;
        previous=mode;
        opus_uint32 rng;
        int samples=opus_decode(d,p,len,pcm,n,0);
        if(opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&rng))||samples!=n||rng!=range) {
            fprintf(stderr,"case %u frame %d mode %d samples %d/%d range %u/%u\n",id,frames,mode,samples,n,rng,range);
            return 3;
        }
        if(++frames==30) {
            opus_decoder_destroy(d); frames=0; count++;
        }
    }
    printf("%d transition cases, %d mode changes\n",count,changes);
    return count!=20||frames||changes<40;
}
