#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "opus.h"

int main(void)
{
    OpusDecoder *d=NULL;
    unsigned id,last=0,ch,n,mode,range,total=0,modes[3]={0};
    char hex[45913];
    unsigned char packet[22956];
    float pcm[23040];
    while(scanf("%u %u %u %u %u %45912s",&id,&ch,&n,&mode,&range,hex)==6) {
        if(id!=last) {
            int err;
            if(d) opus_decoder_destroy(d);
            d=opus_decoder_create(96000,ch,&err);
            if(!d||err) return 1;
            last=id;
        }
        unsigned len=strlen(hex)/2;
        for(unsigned j=0;j<len;j++) {
            unsigned v;
            if(sscanf(hex+2*j,"%2x",&v)!=1) return 2;
            packet[j]=v;
        }
        uint32_t actual;
        int got=opus_decode_float(d,packet,len,pcm,n,0);
        opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&actual));
        if(got!=(int)n||actual!=range||mode>2) {
            fprintf(stderr,"id=%u ch=%u n=%u mode=%u got=%d range=%u/%u len=%u\n",id,ch,n,mode,got,actual,range,len);
            return 3;
        }
        for(unsigned i=0;i<n*ch;i++) if(!isfinite(pcm[i])) return 4;
        modes[mode]++;
        total++;
    }
    if(d) opus_decoder_destroy(d);
    printf("%u packets: %u silk %u hybrid %u celt\n",total,modes[0],modes[1],modes[2]);
    return total!=2048||!modes[0]||!modes[1]||!modes[2];
}
