#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "opus.h"

static int packet_file(int rate)
{
    int err,n=rate/50;
    OpusEncoder *enc=opus_encoder_create(rate,2,rate==16000?OPUS_APPLICATION_VOIP:OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
    if(!enc||err)return 2;
    if(opus_encoder_ctl(enc,OPUS_SET_BITRATE(rate==16000?24000:256000))||
       opus_encoder_ctl(enc,OPUS_SET_COMPLEXITY(5))||
       opus_encoder_ctl(enc,OPUS_SET_VBR(0))||
       opus_encoder_ctl(enc,OPUS_SET_SIGNAL(rate==16000?OPUS_SIGNAL_VOICE:OPUS_SIGNAL_MUSIC)))return 3;
    if(rate==96000&&opus_encoder_ctl(enc,OPUS_SET_QEXT(1)))return 3;
    int16_t pcm[3840];
    unsigned char packet[3826];
    uint32_t seed=0x18374ab2u;
    for(int i=0;i<2*n;i++){
        seed=seed*1664525u+1013904223u;
        pcm[i]=(int16_t)seed>>4;
    }
    int size=opus_encode(enc,pcm,n,packet,sizeof(packet));
    opus_encoder_destroy(enc);
    if(size<=0)return 5;
    return fwrite(packet,1,size,stdout)!=(size_t)size;
}

int main(int argc,char **argv)
{
    if(argc<3)return 1;
    int rate=atoi(argv[1]),reset=!strcmp(argv[2],"reset"),err;
    if(rate!=16000&&rate!=48000&&rate!=96000)return 1;
    if(argc==3&&!strcmp(argv[2],"packet"))return packet_file(rate);
    if(argc!=4||(!reset&&strcmp(argv[2],"decode")))return 1;
    int n=rate/50;
    OpusDecoder *dec=opus_decoder_create(rate,2,&err);
    if(!dec||err)return 4;
    int16_t out[3840];
    unsigned char packet[3826];
    FILE *f=fopen(argv[3],"rb");
    if(!f)return 5;
    int size=fread(packet,1,sizeof(packet),f);
    int done=fgetc(f);
    fclose(f);
    if(size<=0||done!=EOF)return 5;
    if(opus_decode(dec,packet,size,out,n,0)!=n)return 6;
    uint64_t h=0,pcm_hash=0;
    for(int i=0;i<(reset?65536:4096);i++){
        uint32_t range;
        if(opus_decoder_ctl(dec,OPUS_RESET_STATE))return 6;
        if(!reset&&opus_decode(dec,packet,size,out,n,0)!=n)return 6;
        if(opus_decoder_ctl(dec,OPUS_GET_FINAL_RANGE(&range)))return 6;
        h+=(uint64_t)range+(reset?rate:n);
        if(!reset)pcm_hash+=(uint16_t)out[0];
    }
    for(int i=0;i<2*n;i++)pcm_hash+=(uint16_t)out[i];
    printf("%" PRIu64 " %" PRIu64 "\n",h,pcm_hash);
    opus_decoder_destroy(dec);
}
