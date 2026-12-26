#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "opus_multistream.h"

int main(int argc,char **argv)
{
    int low=argc>1;
    (void)argv;
    unsigned id=0;
    for (int rate=low?8000:48000;rate<=(low?48000:96000);rate=rate==8000?12000:rate==12000?16000:rate==16000?24000:rate==24000?48000:96000+(rate==96000))
      for (int ch=3;ch<=(low?7:36);ch=low?ch+2:ch==3?6:ch==6?8:ch==8?16:ch==16?36:37)
       for (int u=0;u<6;u++)
        for (int vbr=0;vbr<2;vbr++)
         for (int qext=0;qext<(low?1:2);qext++)
          for (int app=0;app<2;app++) {
            const int durations[]={1,2,4,8,24,48};
            int units=durations[u];
            if (ch>8&&units<8) continue;
            if (ch>8&&vbr) {id++;continue;}
            int err,streams,coupled,n=rate*units/400;
            unsigned char mapping[36];
            int application=app==0?OPUS_APPLICATION_RESTRICTED_LOWDELAY:OPUS_APPLICATION_AUDIO;
            OpusMSEncoder *e;
            if (ch<=8) e=opus_multistream_surround_encoder_create(rate,ch,1,&streams,&coupled,mapping,application,&err);
            else {
                coupled=ch/4;streams=ch-coupled;
                for (int i=0;i<ch;i++) mapping[i]=i;
                e=opus_multistream_encoder_create(rate,ch,streams,coupled,mapping,application,&err);
            }
            if (!e||err) return 1;
            if (opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(ch*(low?6000:qext?256000:24000)))||
                opus_multistream_encoder_ctl(e,OPUS_SET_COMPLEXITY(5))||
                opus_multistream_encoder_ctl(e,OPUS_SET_VBR(vbr))||
                opus_multistream_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0))||
                opus_multistream_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC))||
                opus_multistream_encoder_ctl(e,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND))||
                opus_multistream_encoder_ctl(e,OPUS_SET_QEXT(qext))) return 2;
            float *pcm=malloc(n*ch*sizeof(float));
            unsigned char *packet=malloc(600000);
            if (!pcm||!packet) return 3;
            uint32_t seed=0x41a92832u+id;
            for (int k=0;k<4;k++) {
                for (int i=0;i<n*ch;i++) {
                    seed=1664525u*seed+1013904223u;
                    pcm[i]=((int32_t)(seed>>8)-8388608)/16777216.f;
                    if (i%ch==k%ch) pcm[i]*=0.125f;
                    if (k==2&&i%ch!=0) pcm[i]*=0.03125f;
                }
                int len=opus_multistream_encode_float(e,pcm,n,packet,600000);
                uint32_t range;
                if (len<0||opus_multistream_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range))) return 4;
                printf("%u %d %d %d %d %d %d %d %d %u ",id,rate,ch,units,vbr,qext,app,k,len,range);
                for(int j=0;j<len;j++) printf("%02x",packet[j]);
                putchar('\n');
            }
            free(pcm);free(packet);opus_multistream_encoder_destroy(e);id++;
         }
    return 0;
}
