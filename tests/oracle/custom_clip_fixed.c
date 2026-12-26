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
    const int rates[]={8000,12000,44100,48000,96000};
    const int sizes[]={160,240,960,960,1920};
#ifdef ENABLE_QEXT
    int first=4,last=5;
#else
    int first=0,last=4;
#endif
    for(int r=first;r<last;r++)for(int ch=1;ch<=2;ch++)for(int clip=0;clip<2;clip++){
        int rate=rates[r],n=sizes[r],err;
        CELTMode *m=opus_custom_mode_create(rate,n,&err);if(!m||err)return 1;
        OpusCustomEncoder *e=opus_custom_encoder_create(m,ch,&err);if(!e||err)return 1;
        opus_custom_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch));
        opus_custom_encoder_ctl(e,OPUS_SET_COMPLEXITY(5));
#ifdef ENABLE_QEXT
        opus_custom_encoder_ctl(e,OPUS_SET_QEXT(1));
#endif
        opus_custom_encoder_ctl(e,CELT_SET_INPUT_CLIPPING(clip));
        uint32_t seed=0xa6cf5437u+r*100+ch*10+clip;
        for(int t=0;t<6;t++){
            int32_t pcm[3840];unsigned char p[3826];
            if(t==4)opus_custom_encoder_ctl(e,OPUS_RESET_STATE);
            for(int i=0;i<n*ch;i++){seed=1664525u*seed+1013904223u;pcm[i]=((int16_t)(seed>>16))*256;}
            if(t==1)pcm[(n-1)*ch]=20000000;
            if(t==3)pcm[0]=-23000000;
            if(t==4)pcm[n*ch/2]=24000000;
            if(t==5)pcm[(n/3)*ch]=(1<<24);
            int bytes=opus_custom_encode24(e,pcm,n,p,r>=4?3826:1276);
            uint32_t range;opus_custom_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            printf("%d %d %d %d %d %" PRIu32 " %" PRIu64 "\n",r,ch,clip,t,bytes,range,h);
        }
        opus_custom_encoder_destroy(e);opus_custom_mode_destroy(m);
    }
    return 0;
}
