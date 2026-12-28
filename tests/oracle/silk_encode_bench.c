#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "opus_private.h"

int main(int argc,char **argv)
{
    if(argc!=5&&argc!=6)return 1;
    int hybrid=argc==6&&!strcmp(argv[5],"hybrid");
    if(argc==6&&!hybrid)return 1;
    int rate=atoi(argv[1]),ch=atoi(argv[2]),ms=atoi(argv[3]),level=atoi(argv[4]);
    if((rate!=8000&&rate!=12000&&rate!=16000&&rate!=24000&&rate!=48000)||(ch!=1&&ch!=2)||(ms!=10&&ms!=20&&ms!=40&&ms!=60)||(hybrid&&rate!=48000)||level<0||level>10)return 2;
    int err,n=rate*ms/1000,period=rate/125,p2=rate/193;
    OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err);
    if(!e||err)return 3;
    opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(hybrid?MODE_HYBRID:MODE_SILK_ONLY));
    opus_encoder_ctl(e,OPUS_SET_FORCE_CHANNELS(ch));
    opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(hybrid?OPUS_BANDWIDTH_FULLBAND:rate==8000?OPUS_BANDWIDTH_NARROWBAND:rate==12000?OPUS_BANDWIDTH_MEDIUMBAND:OPUS_BANDWIDTH_WIDEBAND));
    opus_encoder_ctl(e,OPUS_SET_BITRATE((hybrid?32000:24000)*ch));
    opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(level));
    opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(e,OPUS_SET_VBR(1));
    opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
    uint32_t seed=0x7de1b637u;
    uint64_t h=UINT64_C(14695981039346656037);
    int16_t pcm[n*ch];
    unsigned char packet[1276];
    for(int f=0;f<2112;f++){
        for(int i=0;i<n;i++)for(int c=0;c<ch;c++){
            int p=c==0?period:p2;
            int phase=(f*n+i)%p,v=48000*(phase<p/2?phase:p-phase)/p-12000;
            seed=1664525u*seed+1013904223u;
            pcm[i*ch+c]=v+((int16_t)(seed>>16)>>6)/(c+1);
        }
        int bytes=opus_encode(e,pcm,n,packet,sizeof(packet));
        if(bytes<1)return 4;
        if(hybrid?(packet[0]>>3)<12||(packet[0]>>3)>=16:(packet[0]>>3)>=12)return 5;
        if(f>=64){
            uint32_t range;opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            h=(h^range)*UINT64_C(1099511628211);
            for(int i=0;i<bytes;i++)h=(h^packet[i])*UINT64_C(1099511628211);
        }
    }
    printf("%" PRIu64 "\n",h);
    opus_encoder_destroy(e);
    return 0;
}
