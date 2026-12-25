#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include "opus.h"
int main(void){
    int err;OpusEncoder *e=opus_encoder_create(48000,1,OPUS_APPLICATION_VOIP,&err);if(!e||err)return 2;
    opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(100));
    opus_encoder_ctl(e,OPUS_SET_BITRATE(64000));
    opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(9));
    opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(20));
    opus_encoder_ctl(e,OPUS_SET_VBR(1));
    opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
    int16_t pcm[960];unsigned char out[1276];uint32_t seed=0x5924d7ac,r;uint64_t h=0;
    for(int f=0;f<1024;f++){
        for(int i=0;i<960;i++){seed=seed*1664525u+1013904223u;pcm[i]=f%64>=56?0:((int)(seed>>16)-32768)>>3;}
        int n=opus_encode(e,pcm,960,out,sizeof(out));if(n<0)return 3;
        opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&r));h+=(uint64_t)r+n+out[0];
    }
    printf("%" PRIu64 "\n",h);opus_encoder_destroy(e);
}
