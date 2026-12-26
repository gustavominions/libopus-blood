#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
#include "opus.h"
#include "opus_private.h"
#include "celt.h"

int main(void)
{
    const int rates[]={16000,48000};
    const int apps[]={OPUS_APPLICATION_AUDIO,OPUS_APPLICATION_VOIP,OPUS_APPLICATION_RESTRICTED_LOWDELAY,OPUS_APPLICATION_RESTRICTED_SILK,OPUS_APPLICATION_RESTRICTED_CELT};
    for(int r=0;r<2;r++)for(int a=0;a<5;a++)for(int ch=1;ch<=2;ch++)for(int vbr=0;vbr<2;vbr++){
        int rate=rates[r],n=rate/50,err;
        OpusEncoder *e=opus_encoder_create(rate,ch,apps[a],&err);
        if(!e||err)return 1;
        opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(5));
        opus_encoder_ctl(e,OPUS_SET_VBR(vbr));
        opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        uint32_t seed=0x734cb615u+r*1000+a*100+ch*10+vbr;
        celt_glog mask[42];
        for(int t=0;t<16;t++){
            if(t==4||t==13)opus_encoder_ctl(e,OPUS_RESET_STATE);
            if(t==0||t==5||t==6||t==8||t==15){
                for(int i=0;i<21*ch;i++){
                    int val=((i*17+t*5)%41)-24;
#ifdef FIXED_POINT
                    mask[i]=val*(1<<20);
#else
                    mask[i]=val/16.f;
#endif
                }
                opus_encoder_ctl(e,OPUS_SET_ENERGY_MASK(mask));
            }else if(t==7)opus_encoder_ctl(e,OPUS_SET_ENERGY_MASK((celt_glog*)NULL));
            if(t==12)opus_encoder_ctl(e,OPUS_SET_LFE(1));
            if(t==14)opus_encoder_ctl(e,OPUS_SET_LFE(0));
            int bitrate=(t<2?32000:t<5?80000:t<9?24000:t<12?64000:48000)*ch;
            opus_encoder_ctl(e,OPUS_SET_BITRATE(bitrate));
            if(a<2){
                int mode=t<2?MODE_SILK_ONLY:t<5?MODE_CELT_ONLY:t<9?MODE_SILK_ONLY:t<12?MODE_HYBRID:t<14?MODE_SILK_ONLY:MODE_CELT_ONLY;
                opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(mode));
            }
            opus_int16 pcm[1920];unsigned char p[1276];
            for(int i=0;i<n*ch;i++){seed=1664525u*seed+1013904223u;pcm[i]=(int16_t)(seed>>16)/(4+2*(i%ch));}
            int bytes=opus_encode(e,pcm,n,p,1276);
            if(bytes<1)return 2;
            uint32_t range;opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<bytes;i++)h=(h^p[i])*UINT64_C(1099511628211);
            printf("%d %d %d %d %d %d %" PRIu32 " %" PRIu64 "\n",rate,a,ch,vbr,t,bytes,range,h);
        }
        opus_encoder_destroy(e);
    }
    return 0;
}
