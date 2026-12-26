#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "opus.h"
#include "opus_private.h"

int main(void)
{
    const int rates[]={8000,16000,48000};
    const int apps[]={OPUS_APPLICATION_AUDIO,OPUS_APPLICATION_VOIP,OPUS_APPLICATION_RESTRICTED_LOWDELAY};
    for(int r=0;r<3;r++)for(int a=0;a<3;a++)for(int ch=1;ch<=2;ch++){
        int rate=rates[r],n=rate/50,err;
        OpusEncoder *e=opus_encoder_create(rate,ch,apps[a],&err);
        if(!e||err||opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(0))||opus_encoder_ctl(e,OPUS_SET_BITRATE(32000*ch)))return 1;
        uint32_t seed=0x479de125u+r*100+a*10+ch;
        for(int t=0;t<12;t++){
            int val=t%4==0?-1:t%4==1?80:t%4==2?33:100;
            if(opus_encoder_ctl(e,OPUS_SET_VOICE_RATIO(val)))return 2;
            if(t==4||t==8)opus_encoder_ctl(e,OPUS_RESET_STATE);
            if(opus_encoder_ctl(e,OPUS_SET_VOICE_RATIO(-2))!=OPUS_BAD_ARG||
               opus_encoder_ctl(e,OPUS_SET_VOICE_RATIO(101))!=OPUS_BAD_ARG)return 3;
            int before,after;
            opus_encoder_ctl(e,OPUS_GET_VOICE_RATIO(&before));
            opus_int16 pcm[1920];
            unsigned char p[1276];
            for(int i=0;i<n*ch;i++){
                seed=1664525u*seed+1013904223u;
                pcm[i]=t%3==0?(int16_t)(seed>>16)/4:0;
            }
            int bytes=opus_encode(e,pcm,n,p,1276);
            if(bytes<1)return 4;
            opus_encoder_ctl(e,OPUS_GET_VOICE_RATIO(&after));
            uint32_t range;opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            printf("%d %d %d %d %d %d %d %" PRIu32 " %" PRIu64 "\n",rate,a,ch,t,before,after,bytes,range,h);
        }
        opus_encoder_destroy(e);
    }
    return 0;
}
