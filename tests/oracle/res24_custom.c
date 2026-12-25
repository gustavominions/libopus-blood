#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include "opus_custom.h"
#include "opus.h"
#include "celt.h"
#include "modes.h"

int main(void)
{
    const int rates[]={8000,12000,16000,22050,24000,32000,44100,48000,64000,96000};
    const int sizes[]={160,240,320,480,480,640,960,960,960,960};
    int id=0;
    for(int r=0;r<10;r++)for(int ch=1;ch<=2;ch++)for(int vbr=0;vbr<2;vbr++)for(int signal=0;signal<2;signal++){
        int err,rate=rates[r],size=sizes[r];
        CELTMode *m=opus_custom_mode_create(rate,size,&err);if(!m||err)abort();
        OpusCustomEncoder *e=opus_custom_encoder_create(m,ch,&err);
        OpusCustomDecoder *d=opus_custom_decoder_create(m,ch,&err);
        if(!e||!d||err)abort();
        opus_custom_encoder_ctl(e,CELT_SET_SIGNALLING(signal));
        opus_custom_decoder_ctl(d,CELT_SET_SIGNALLING(signal));
        opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(9));
        opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch));
        opus_custom_encoder_ctl(e,OPUS_SET_VBR(vbr));
        opus_custom_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        opus_custom_encoder_ctl(e,OPUS_SET_LSB_DEPTH(24));
        uint32_t seed=0x76d43b1a+id;
        id++;
        for(int frame=0;frame<8;frame++){
            int32_t pcm[2048],out[2048];unsigned char p[1276]={0};
            for(int i=0;i<size*ch;i++){
                seed=1664525u*seed+1013904223u;
                int32_t noise=(int32_t)(seed>>8)-8388608;
                pcm[i]=frame==0||frame==7?0:frame==1?noise/4:frame==2&&i/ch<size/2?0:(noise/32+((i/ch+frame*size)%103<35?1006592:-503296));
            }
            int bytes=opus_custom_encode24(e,pcm,size,p,1276);
            if(bytes<2)abort();
            uint32_t range;
            opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            if(opus_custom_decode24(d,p,bytes,out,size)!=size)abort();
            uint64_t h=UINT64_C(14695981039346656037),pcmhash=h;
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            for(int i=0;i<size*ch;i++)pcmhash=(pcmhash^(uint32_t)out[i])*UINT64_C(1099511628211);
            printf("%d %d %d %d %d %d %d %d %" PRIu32 " %" PRIu64 " %" PRIu64 "\n",id,rate,size,ch,vbr,signal,frame,bytes,range,h,pcmhash);
        }
        opus_custom_encoder_destroy(e);opus_custom_decoder_destroy(d);opus_custom_mode_destroy(m);
    }
}
