#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
int main(void)
{
    int err,id,last=0,rate,channels,n,offset,count,decoded=0,extensions=0;
    uint32_t rng;
    char hex[15329];
    unsigned char packet[7664];
    float pcm[11520];
    OpusDecoder *d=NULL;
    OpusDREDDecoder *dd=opus_dred_decoder_create(&err);
    OpusDRED *dred=opus_dred_alloc(&err);
    if(!dd||!dred)return 1;
    while(scanf("%d %d %d %d %" SCNu32 " %d %d %15328s",&id,&rate,&channels,&n,&rng,&offset,&count,hex)==8){
        if(id!=last){if(d)opus_decoder_destroy(d);d=opus_decoder_create(rate,channels,&err);last=id;if(!d)return 1;}
        int len=strlen(hex)/2;
        if(((id-1)/4)%2&&len!=n*64000*channels/rate/8)return 4;
        for(int i=0;i<len;i++){unsigned v;if(sscanf(hex+2*i,"%2x",&v)!=1)return 1;packet[i]=v;}
        int r=opus_decode_float(d,packet,len,pcm,n,0);uint32_t actual;
        opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&actual));
        if(r!=n||actual!=rng){fprintf(stderr,"decode id=%d frame=%d got=%d range=%" PRIu32 "/%" PRIu32 "\n",id,decoded,r,actual,rng);return 2;}
        int end=0;
        r=opus_dred_parse(dd,dred,packet,len,rate*104/100,rate,&end,0);
        int want=count*rate/25-offset*rate/400;if(want<0)want=0;
        int endwant=-offset*rate/400;if(endwant<0)endwant=0;
        if(r!=want||(count&&end!=endwant)){fprintf(stderr,"dred id=%d frame=%d offset=%d count=%d samples=%d/%d end=%d/%d\n",id,decoded,offset,count,r,want,end,endwant);return 3;}
        if(count)extensions++;
        decoded++;
    }
    if(d)opus_decoder_destroy(d);
    opus_dred_free(dred);opus_dred_decoder_destroy(dd);
    printf("%d Opus packets decoded with exact range; %d DRED payloads parsed by native\n",decoded,extensions);
    return decoded==0||extensions==0;
}
