#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "opus_custom.h"
#include "opus.h"
#include "celt.h"

int main(void)
{
    const int rates[]={8000,12000,44100,48000,96000};
    const int sizes[]={160,240,960,960,1920};
#ifdef ENABLE_QEXT
    int first=4,last=5;
#else
    int first=0,last=4;
#endif
    for(int r=first;r<last;r++)for(int ch=1;ch<=2;ch++)for(int clip=0;clip<2;clip++){
        int rate=rates[r],n=sizes[r],err;
        OpusCustomMode *m=opus_custom_mode_create(rate,n,&err);if(!m||err)return 1;
        OpusCustomEncoder *e=opus_custom_encoder_create(m,ch,&err);if(!e||err)return 1;
        OpusCustomDecoder *d=opus_custom_decoder_create(m,ch,&err);if(!d||err)return 1;
        opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch));
        opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(5));
#ifdef ENABLE_QEXT
        opus_custom_encoder_ctl(e,OPUS_SET_QEXT(1));
#endif
        opus_custom_encoder_ctl(e,CELT_SET_INPUT_CLIPPING(clip));
        uint32_t seed=0xa6cf5437u+r*100+ch*10+clip;
        for(int t=0;t<10;t++){
            float pcm[3840],out[3840];unsigned char p[3826];
            if(t==6){opus_custom_encoder_ctl(e,OPUS_RESET_STATE);opus_custom_decoder_ctl(d,OPUS_RESET_STATE);}
            for(int i=0;i<n*ch;i++){seed=1664525u*seed+1013904223u;pcm[i]=(float)((int32_t)(seed>>7)-16777216)/33554432.f;}
            if(t==1)pcm[(n-1)*ch]=2.5f;
            if(t==3)pcm[0]=-3.f;
            if(t==6)pcm[n*ch/2]=1.125f;
            if(t==9)pcm[(n/3)*ch]=-1.5f;
            int bytes=opus_custom_encode_float(e,pcm,n,p,r>=4?3826:1276);
            if(bytes<2)return 2;
            uint32_t range;opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            uint64_t h=UINT64_C(14695981039346656037),dh=h;
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            int lost=t==4||t==5;
            int got=opus_custom_decode_float(d,lost?NULL:p,lost?0:bytes,out,n);
            if(got!=n)return 3;
            for(int i=0;i<n*ch;i++){uint32_t bits;memcpy(&bits,&out[i],4);dh=(dh^bits)*UINT64_C(1099511628211);}
            printf("%d %d %d %d %d %" PRIu32 " %" PRIu64 " %" PRIu64 "\n",r,ch,clip,t,bytes,range,h,dh);
        }
        opus_custom_decoder_destroy(d);opus_custom_encoder_destroy(e);opus_custom_mode_destroy(m);
    }
    return 0;
}
