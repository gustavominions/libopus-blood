#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "opus.h"
int main(void){
    uint32_t seed=0x69bcae21;
    int rates[]={8000,12000,16000,24000,48000,96000};
#ifdef ORACLE_LARGE
    int lengths[]={1274,1275,1276,2550,3826,8192,16384};
    unsigned char p[16384];
#else
    int lengths[]={1,2,5,17,64};
    unsigned char p[128];
#endif
    int index=0;
    for(int pass=0;pass<2;pass++)for(int r=0;r<6;r++)for(int ch=1;ch<=2;ch++){
        int err;
        OpusDecoder *d=opus_decoder_create(rates[r],ch,&err);
        if(!d||err)return 2;
        for(int toc=0;toc<256;toc++)for(unsigned l=0;l<sizeof(lengths)/sizeof(*lengths);l++){
#if defined(ENABLE_RES24)
            int32_t pcm[23040];
#elif defined(FIXED_POINT)
            int16_t pcm[23040];
#else
            float pcm[23040];
#endif
            int n=lengths[l];p[0]=toc;
            if(pass==0)opus_decoder_ctl(d,OPUS_RESET_STATE);
            for(int i=1;i<n;i++){seed=1664525u*seed+1013904223u;p[i]=seed>>24;}
            for(int i=0;i<23040;i++)pcm[i]=-12345;
            int capacity=23040/ch, fec=0;
            const unsigned char *data=p;
#ifdef ORACLE_FEC
            capacity=rates[r]/400*(1+(index%8));
            fec=1;
            if(index%5==0){data=NULL;n=0;}
#elif defined(ORACLE_CAPACITY)
            capacity=rates[r]/400*(index%49);
#endif
#if defined(ENABLE_RES24)
            int got=opus_decode24(d,data,n,pcm,capacity,fec);
#elif defined(FIXED_POINT)
            int got=opus_decode(d,data,n,pcm,capacity,fec);
#else
            int got=opus_decode_float(d,data,n,pcm,capacity,fec);
#endif
            if(got>0){
                int end=got*ch;
                if(end>23040)return 3;
#ifndef FIXED_POINT
                for(int i=0;i<end;i++)if(!isfinite(pcm[i]))return 4;
#endif
                if(end<23040&&pcm[end]!=-12345)return 5;
            }
            printf("%d %d %d %d %d %d\n",++index,rates[r],ch,toc,lengths[l],got);
        }
        opus_decoder_destroy(d);
    }
}
