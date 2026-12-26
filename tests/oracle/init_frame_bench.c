#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <opus.h>

static OpusEncoder *new_encoder(int rate, int channels)
{
    int error;
    OpusEncoder *e=opus_encoder_create(rate,channels,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&error);
    if(!e||error!=OPUS_OK)abort();
    if(opus_encoder_ctl(e,OPUS_SET_QEXT(1))||
       opus_encoder_ctl(e,OPUS_SET_BITRATE(128000*channels))||
       opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(5))||
       opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC))||
       opus_encoder_ctl(e,OPUS_SET_VBR(0)))abort();
    return e;
}

int main(int argc,char **argv)
{
    if(argc!=4)return 1;
    int rate=atoi(argv[1])*1000,enc=!strcmp(argv[2],"enc");
    int short_frame=!strcmp(argv[3],"2.5"),n=rate/(short_frame?400:50);
    if((rate!=48000&&rate!=96000)||(strcmp(argv[2],"enc")&&strcmp(argv[2],"dec"))||
       (!short_frame&&strcmp(argv[3],"20")))return 1;
    int16_t pcm[3840],out[3840];
    unsigned char packets[2][3826],packet[3826];
    int sizes[2];
    uint32_t seed=0x418bd721;
    uint64_t h=0;
    for(int i=0;i<2*n;i++){
        seed=seed*1664525u+1013904223u;
        pcm[i]=(int16_t)(seed>>16)>>3;
    }
    for(int ch=1;ch<=2;ch++){
        OpusEncoder *e=new_encoder(rate,ch);
        sizes[ch-1]=opus_encode(e,pcm,n,packets[ch-1],sizeof(packet));
        opus_encoder_destroy(e);
        if(sizes[ch-1]<=0)return 2;
    }
    for(int i=0;i<(short_frame?4096:1024);i++){
        int ch=1+(i&1),size,error;
        uint32_t range;
        if(enc){
            OpusEncoder *e=new_encoder(rate,ch);
            size=opus_encode(e,pcm,n,packet,sizeof(packet));
            if(size<=0||opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range)))return 3;
            opus_encoder_destroy(e);
            h=h*31+size+range+packet[0]+packet[size/2]+packet[size-1];
            if(i>= (short_frame?4094:1022))
                for(int j=0;j<size;j++)h=h*31+packet[j];
        }else{
            OpusDecoder *d=opus_decoder_create(rate,ch,&error);
            if(!d||error!=OPUS_OK)return 4;
            size=opus_decode(d,packets[ch-1],sizes[ch-1],out,n,0);
            if(size!=n||opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)))return 5;
            opus_decoder_destroy(d);
            h=h*31+size+range+(uint16_t)out[0]+(uint16_t)out[n*ch/2]+(uint16_t)out[n*ch-1];
            if(i>= (short_frame?4094:1022))
                for(int j=0;j<n*ch;j++)h=h*31+(uint16_t)out[j];
        }
    }
    printf("%llu\n",(unsigned long long)h);
    return 0;
}
