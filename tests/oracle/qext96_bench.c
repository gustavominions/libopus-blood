#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include "opus.h"
int main(int argc,char **argv){
    if(argc!=5||strcmp(argv[1],"celt96"))return 1;
    int decode=!strcmp(argv[2],"decode");
    int rate=96000,ch=2,bps=256000,err,capacity=3826;
    int n=rate/(!strcmp(argv[3],"2.5")?400:!strcmp(argv[3],"10")?100:50);
    int impulse=!strcmp(argv[4],"impulse"),ramp=!strcmp(argv[4],"ramp");
    OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);if(!e||err)return 2;
    OpusDecoder *d=opus_decoder_create(rate,ch,&err);if(!d||err)return 2;
    opus_encoder_ctl(e,OPUS_SET_BITRATE(bps));opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(9));opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC));opus_encoder_ctl(e,OPUS_SET_VBR(0));opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(OPUS_AUTO));
    if(opus_encoder_ctl(e,OPUS_SET_QEXT(1))!=OPUS_OK)return 2;
    int16_t all[64*n*ch],pcm[n*ch];unsigned char packets[64][capacity],out[capacity];int lengths[64];
    uint32_t seed=0x418bd721;
    for(int i=0;i<64*n*ch;i++){seed=seed*1664525u+1013904223u;all[i]=impulse?(i%137==0?16384:0):ramp?(i%197*80-7880):((int)(seed>>16)-32768)>>3;}
    for(int i=0;i<64;i++){lengths[i]=opus_encode(e,all+i*n*ch,n,packets[i],capacity);if(lengths[i]<0)return 3;}
    int modes[3]={0};
    for(int i=0;i<64;i++){int cfg=packets[i][0]>>3;modes[cfg<12?0:cfg<16?1:2]++;}
    uint64_t h=0;
    for(int i=0;i<(decode?16384:2048);i++){
        int j=i%64,used;uint32_t r;
        if(decode){used=opus_decode(d,packets[j],lengths[j],pcm,n,0);if(used<0)return 4;opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&r));h+=(uint64_t)r+used+(uint32_t)(int32_t)pcm[0];}
        else{used=opus_encode(e,all+j*n*ch,n,out,capacity);if(used<0)return 5;opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&r));h+=(uint64_t)r+used+out[0];}
    }
    printf("%" PRIu64 " %d %d %d\n",h,modes[0],modes[1],modes[2]);
    opus_encoder_destroy(e);opus_decoder_destroy(d);
}
