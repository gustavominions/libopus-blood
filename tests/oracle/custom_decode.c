#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "opus_custom.h"
#include "celt.h"

int main(void)
{
    int n,ch,signalling,vbr,err,count=0;
    while(scanf("%d %d %d %d",&n,&ch,&signalling,&vbr)==4) {
        OpusCustomMode *m=opus_custom_mode_create(48000,n,&err);
        if(!m||err) return 1;
        OpusCustomDecoder *d=opus_custom_decoder_create(m,ch,&err);
        if(!d||err||opus_custom_decoder_ctl(d,CELT_SET_SIGNALLING(signalling))) return 2;
        for(int f=0;f<3;f++) {
            char hex[2553]; unsigned range,got;
            unsigned char data[1276];
            float pcm[1920];
            if(scanf("%u %2552s",&range,hex)!=2) return 3;
            int len=strlen(hex)/2;
            for(int i=0;i<len;i++) {
                unsigned b;
                if(sscanf(hex+2*i,"%2x",&b)!=1) return 4;
                data[i]=b;
            }
            int samples=opus_custom_decode_float(d,data,len,pcm,n);
            if(opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&got))||samples!=n||range!=got||(!vbr&&len!=n*ch/6)) {
                fprintf(stderr,"n %d ch %d signalling %d vbr %d frame %d len %d range %u/%u samples %d\n",n,ch,signalling,vbr,f,len,got,range,samples);
                return 5;
            }
            count++;
        }
        opus_custom_decoder_destroy(d);
        opus_custom_mode_destroy(m);
    }
    printf("%d custom packets: native range, duration and CBR size\n",count);
    return count!=96;
}
