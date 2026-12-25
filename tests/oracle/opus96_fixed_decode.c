#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_private.h"

int main(void)
{
    uint32_t seed=0x6d1923a7;
    int frames[]={120,240,480,960,1920,2880,3840,4800,5760};
    int id=0;
    for(int rate=48000;rate<=96000;rate*=2)
    for(int ch=1;ch<=2;ch++)
    for(int mode=0;mode<3;mode++)
    for(int f=mode==2?0:2;f<9;f++){
        int err,n=frames[f]*rate/48000,out=frames[f]*2;
        OpusEncoder *e=opus_encoder_create(rate,ch,mode==2?OPUS_APPLICATION_RESTRICTED_LOWDELAY:OPUS_APPLICATION_VOIP,&err);
        OpusDecoder *d=opus_decoder_create(96000,ch,&err);
        if(!e||!d||err)return 1;
        opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(MODE_SILK_ONLY+mode));
        opus_encoder_ctl(e,OPUS_SET_BITRATE(ch*(mode==0?20000:mode==1?48000:256000)));
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(mode==0?OPUS_BANDWIDTH_WIDEBAND:mode==1?OPUS_BANDWIDTH_SUPERWIDEBAND:OPUS_BANDWIDTH_FULLBAND));
        opus_encoder_ctl(e,OPUS_SET_QEXT(mode==2));
        opus_encoder_ctl(e,OPUS_SET_VBR(0));
        id++;
        for(int t=0;t<6;t++){
#ifdef ENABLE_RES24
            int32_t pcm[23040],decoded[23040];
#else
            int16_t pcm[23040],decoded16[23040];
            int32_t decoded[23040];
#endif
            unsigned char packet[22956];
            float filtered=0;
            for(int i=0;i<n*ch;i++){
                seed=1664525u*seed+1013904223u;
                float v=((int)(seed>>16)-32768)/65536.f;
                filtered=.8f*filtered+.2f*v;
                #ifdef ENABLE_RES24
                pcm[i]=(int32_t)(8388608.f*(mode==2?v:filtered));
#else
                pcm[i]=(int16_t)(32768.f*(mode==2?v:filtered));
#endif
            }
            #ifdef ENABLE_RES24
            int len=opus_encode24(e,pcm,n,packet,sizeof(packet));
#else
            int len=opus_encode(e,pcm,n,packet,sizeof(packet));
#endif
            if(len<=0){fprintf(stderr,"encode %d %d %d %d %d\n",rate,ch,mode,n,len);return 2;}
            #ifdef ENABLE_RES24
            int got=opus_decode24(d,packet,len,decoded,out,0);
#else
            int got=opus_decode(d,packet,len,decoded16,out,0);
            for(int i=0;i<out*ch;i++)decoded[i]=(int32_t)decoded16[i]*256;
#endif
            if(got!=out){fprintf(stderr,"decode %d %d %d %d %d\n",rate,ch,mode,n,got);return 3;}
            uint32_t range;
            opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            int pitch;
            opus_decoder_ctl(d,OPUS_GET_PITCH(&pitch));
            uint32_t header[]={id,rate,ch,mode,out,len,range,(uint32_t)pitch};
            fwrite(header,4,8,stdout);
            fwrite(packet,1,len,stdout);
            fwrite(decoded,sizeof(int32_t),out*ch,stdout);
        }
        opus_encoder_destroy(e);
        opus_decoder_destroy(d);
    }
    return 0;
}
