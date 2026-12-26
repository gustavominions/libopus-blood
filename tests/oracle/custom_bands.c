#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "opus_custom.h"
#include "opus.h"
#include "celt.h"
#include "modes.h"

int main(void)
{
    const int rates[]={8000,12000,16000,22050,24000,32000,44100,48000,64000,96000,48000,96000,48000,96000};
    const int sizes[]={160,240,320,480,480,640,960,960,960,960,360,720,960,1920};
#ifdef ENABLE_QEXT
    int first=10,last=14;
#else
    int first=0,last=10;
#endif
    for(int r=first;r<last;r++)for(int ch=1;ch<=2;ch++)for(int coded=1;coded<=ch;coded++)
      for(int signal=r>=10?1:0;signal<=1;signal++)for(int vbr=0;vbr<2;vbr++)for(int cut=0;cut<3;cut++){
        int rate=rates[r],n=sizes[r],qext=r>=10,err,start=signal?0:cut*2;
        CELTMode *m=opus_custom_mode_create(rate,n,&err);if(!m||err)return 1;
        OpusCustomEncoder *e=opus_custom_encoder_create(m,ch,&err);if(!e||err)return 1;
        int end=m->effEBands-2*cut;
        /* native stereo analysis always reads the first 13 bands. */
        if(coded==2&&end<13){opus_custom_encoder_destroy(e);opus_custom_mode_destroy(m);continue;}
        if(opus_custom_encoder_ctl(e,CELT_SET_SIGNALLING(signal))||
           opus_custom_encoder_ctl(e,CELT_SET_CHANNELS(coded))||
           opus_custom_encoder_ctl(e,CELT_SET_START_BAND(start))||
           opus_custom_encoder_ctl(e,CELT_SET_END_BAND(end))||
           opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(32000*coded))||
           opus_custom_encoder_ctl(e,OPUS_SET_VBR(vbr))||
           opus_custom_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0))||
           opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(5)))return 2;
#ifdef ENABLE_QEXT
        opus_custom_encoder_ctl(e,OPUS_SET_QEXT(qext));
#endif
        uint32_t seed=0xd12c9418u+r*100000+ch*10000+coded*1000+signal*100+vbr*10+cut;
        for(int t=0;t<3;t++){
#ifdef ENABLE_RES24
            opus_int32 pcm[3840];
#else
            opus_int16 pcm[3840];
#endif
            unsigned char p[3826];
            for(int i=0;i<n*ch;i++){
                seed=1664525u*seed+1013904223u;
#ifdef ENABLE_RES24
                pcm[i]=((int32_t)(seed>>8)-8388608)/2;
#else
                pcm[i]=(int16_t)(seed>>16)/2;
#endif
            }
#ifdef ENABLE_RES24
            int bytes=opus_custom_encode24(e,pcm,n,p,qext?3826:1276);
#else
            int bytes=opus_custom_encode(e,pcm,n,p,qext?3826:1276);
#endif
            uint32_t range;opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            printf("%d %d %d %d %d %d %d %d %d %" PRIu32 " %" PRIu64 "\n",r,ch,coded,signal,vbr,cut,t,end,bytes,range,h);
        }
        opus_custom_encoder_destroy(e);opus_custom_mode_destroy(m);
    }
    return 0;
}
