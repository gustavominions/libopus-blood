#include <stdio.h>
#include <stdint.h>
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
    int id=40,begin=10,end=14;
#else
    int id=0,begin=0,end=10;
#endif
    for(int r=begin;r<end;r++)for(int ch=1;ch<=2;ch++)for(int vbr=0;vbr<2;vbr++){
        int rate=rates[r],n=sizes[r],err,qext=r>=10;
        CELTMode *m=opus_custom_mode_create(rate,n,&err);
        if(!m||err)abort();
        OpusCustomEncoder *e=opus_custom_encoder_create(m,ch,&err);
        if(!e||err)abort();
        opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(5));
        opus_custom_encoder_ctl(e,OPUS_SET_VBR(vbr));
        opus_custom_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        opus_custom_encoder_ctl(e,OPUS_SET_LSB_DEPTH(16));
#ifdef ENABLE_QEXT
        opus_custom_encoder_ctl(e,OPUS_SET_QEXT(qext));
#endif
        uint32_t seed=0x632cb618u+id++;
        celt_glog mask[50];
        if(m->nbEBands*ch>50)abort();
        for(int t=0;t<12;t++){
#ifdef ENABLE_RES24
            opus_int32 pcm[3840];
#else
            opus_int16 pcm[3840];
#endif
            unsigned char p[3826]={0};
            for(int i=0;i<n*ch;i++){
                seed=1664525u*seed+1013904223u;
#ifdef ENABLE_RES24
                pcm[i]=((int32_t)(seed>>8)-8388608)/(1+2*(i%ch));
#else
                pcm[i]=(int16_t)(seed>>16)/(1+2*(i%ch));
#endif
            }
            int lfe=t%4>=2;
            int usemask=t%2==1;
            int bitrate=(t<4?16000:t<8?64000:256000)*ch;
            if(t==8)opus_custom_encoder_ctl(e,OPUS_RESET_STATE);
            opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(bitrate));
            opus_custom_encoder_ctl(e,OPUS_SET_LFE(lfe));
            for(int i=0;i<m->nbEBands*ch;i++){
                int v=((i*17+t*5)%41)-24;
#ifdef FIXED_POINT
                mask[i]=v*(1<<20);
#else
                mask[i]=v/16.f;
#endif
            }
            if(t!=8)opus_custom_encoder_ctl(e,OPUS_SET_ENERGY_MASK(usemask?mask:NULL));
#ifdef ENABLE_RES24
            int bytes=opus_custom_encode24(e,pcm,n,p,qext?3826:1276);
#else
            int bytes=opus_custom_encode(e,pcm,n,p,qext?3826:1276);
#endif
            uint32_t range;opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            if(bytes<2){fprintf(stderr,"encode %d %d %d %d %d %d\n",rate,n,ch,vbr,t,bytes);return 2;}
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            printf("%d %d %d %d %d %d %d %d %" PRIu32 " %" PRIu64 "\n",rate,n,ch,vbr,qext,m->nbEBands,t,bytes,range,h);
        }
        opus_custom_encoder_destroy(e);opus_custom_mode_destroy(m);
    }
    return 0;
}
