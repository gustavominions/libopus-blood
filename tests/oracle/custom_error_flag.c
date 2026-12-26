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
#ifdef ENABLE_QEXT
    const int rates[]={48000,96000};
    const int sizes[]={720,1920};
    int count=2,signal=1;
#else
    const int rates[]={8000,16000,44100,48000,96000};
    const int sizes[]={160,320,960,960,960};
    int count=5,signal=0;
#endif
    for(int r=0;r<count;r++)for(int ch=1;ch<=2;ch++)for(int coded=1;coded<=2;coded++){
        int n=sizes[r],err;
        CELTMode *m=opus_custom_mode_create(rates[r],n,&err);if(!m||err)return 1;
        OpusCustomDecoder *d=opus_custom_decoder_create(m,ch,&err);if(!d||err)return 1;
        opus_custom_decoder_ctl(d,CELT_SET_SIGNALLING(signal));opus_custom_decoder_ctl(d,CELT_SET_CHANNELS(coded));
        uint32_t seed=0x37a11c39u+r*100+ch*10+coded;
        for(int t=0;t<512;t++){
            if(t%8==0)opus_custom_decoder_ctl(d,OPUS_RESET_STATE);
            unsigned char p[160];
            seed=1664525u*seed+1013904223u;
            int len=(seed>>24)%160;
            for(int i=0;i<len;i++){seed=1664525u*seed+1013904223u;p[i]=seed>>24;}
            if(signal&&len>0)p[0]=0xf8|((coded-1)<<2);
#if defined(FIXED_POINT) && defined(ENABLE_RES24)
            opus_int32 pcm[3840];
            int ret=opus_custom_decode24(d,len?p:NULL,len,pcm,n);
#elif defined(FIXED_POINT)
            opus_int16 pcm[3840];
            int ret=opus_custom_decode(d,len?p:NULL,len,pcm,n);
#else
            float pcm[3840];
            int ret=opus_custom_decode_float(d,len?p:NULL,len,pcm,n);
#endif
            int first,second;
            opus_custom_decoder_ctl(d,CELT_GET_AND_CLEAR_ERROR(&first));
            opus_custom_decoder_ctl(d,CELT_GET_AND_CLEAR_ERROR(&second));
            uint32_t range=0;if(ret>0)opus_custom_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            printf("%d %d %d %d %d %d %d %d %" PRIu32 "\n",r,ch,coded,t,len,ret>0?ret:-1,first,second,range);
        }
        opus_custom_decoder_destroy(d);opus_custom_mode_destroy(m);
    }
    return 0;
}
