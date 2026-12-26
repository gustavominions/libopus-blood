#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "opus_multistream.h"
#include "opus_private.h"

int main(int argc,char **argv)
{
    if(argc!=3)return 1;
    int streams=atoi(argv[1]),ms=atoi(argv[2]);
    if(streams!=8&&streams!=12&&streams!=16&&streams!=32)return 1;
    if(ms!=10&&ms!=20&&ms!=40)return 1;
    int count=ms*2/5,err;
    OpusEncoder *enc=opus_encoder_create(48000,1,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
    if(!enc||err)return 2;
    if(opus_encoder_ctl(enc,OPUS_SET_BITRATE(64000))||
       opus_encoder_ctl(enc,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND))||
       opus_encoder_ctl(enc,OPUS_SET_COMPLEXITY(5))||
       opus_encoder_ctl(enc,OPUS_SET_VBR(0)))return 2;
    OpusRepacketizer *rp=opus_repacketizer_create();
    if(!rp)return 2;
    unsigned char packets[16][1276],framed[1276],last[1276],packet[32*1276];
    int16_t pcm[120];
    uint32_t seed=0x7821c4c9u;
    for(int j=0;j<count;j++){
        for(int i=0;i<120;i++){
            seed=seed*1664525u+1013904223u;
            pcm[i]=(int16_t)seed>>4;
        }
        int n=opus_encode(enc,pcm,120,packets[j],1276);
        if(n<=0||opus_repacketizer_cat(rp,packets[j],n))return 3;
    }
    int len=opus_repacketizer_out_range_impl(rp,0,count,framed,1276,1,0,NULL,0);
    int end=opus_repacketizer_out(rp,last,1276);
    if(len<=0||end<=0)return 4;
    for(int i=0;i<streams-1;i++)memcpy(packet+i*len,framed,len);
    memcpy(packet+(streams-1)*len,last,end);
    int bytes=(streams-1)*len+end;
    unsigned char mapping[32];
    for(int i=0;i<streams;i++)mapping[i]=i;
    OpusMSDecoder *dec=opus_multistream_decoder_create(48000,streams,streams,0,mapping,&err);
    if(!dec||err)return 5;
    int32_t out[32*16*120];
    uint64_t h=0;
    for(int i=0;i<512;i++){
        uint32_t range;
        int n=opus_multistream_decode24(dec,packet,bytes,out,count*120,0);
        if(n!=count*120||opus_multistream_decoder_ctl(dec,OPUS_GET_FINAL_RANGE(&range)))return 6;
        h+=(uint64_t)range+n+(uint32_t)out[0];
    }
    for(int i=0;i<streams*count*120;i++)h+=(uint32_t)out[i];
    printf("%" PRIu64 "\n",h);
    opus_repacketizer_destroy(rp);
    opus_encoder_destroy(enc);
    opus_multistream_decoder_destroy(dec);
}
