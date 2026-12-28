#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <stdlib.h>
#include "opus.h"
int main(int argc,char **argv){
    if((argc!=5&&argc!=9&&argc!=10)||(strcmp(argv[1],"celt96")&&strcmp(argv[1],"celt48")))return 1;
    int qext=!strcmp(argv[1],"celt96");
    int packet=!strcmp(argv[2],"packet"),shared=!strcmp(argv[2],"decode_packet");
    int decode=shared||!strcmp(argv[2],"decode");
    int rate=argc>=9?atoi(argv[5]):qext?96000:48000,ch=argc>=9?atoi(argv[6]):2,bps=argc>=9?atoi(argv[7]):256000,complexity=argc>=9?atoi(argv[8]):9,err,capacity=3826;
    int loss=argc==10?atoi(argv[9]):0;if(loss<0||loss>100)return 1;
    if((rate!=48000&&(!qext||rate!=96000))||(ch!=1&&ch!=2)||bps<=0||complexity<0||complexity>10)return 1;
    int n=rate/(!strcmp(argv[3],"2.5")?400:!strcmp(argv[3],"5")?200:!strcmp(argv[3],"10")?100:50);
    int impulse=!strcmp(argv[4],"impulse"),ramp=!strcmp(argv[4],"ramp");
    OpusEncoder *e=NULL;
    int16_t all[64*n*ch];
    if(!shared){
        e=opus_encoder_create(rate,ch,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);if(!e||err)return 2;
        opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(loss));opus_encoder_ctl(e,OPUS_SET_BITRATE(bps));opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(complexity));opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC));opus_encoder_ctl(e,OPUS_SET_VBR(0));opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(OPUS_AUTO));
        if(qext&&opus_encoder_ctl(e,OPUS_SET_QEXT(1))!=OPUS_OK)return 2;
        uint32_t seed=0x418bd721;
        for(int i=0;i<64*n*ch;i++){seed=seed*1664525u+1013904223u;all[i]=impulse?(i%137==0?16384:0):ramp?(i%197*80-7880):((int)(seed>>16)-32768)>>3;}
    }
    if(packet){
        unsigned char out[capacity];
        for(int i=0;i<64;i++){
            int len=opus_encode(e,all+i*n*ch,n,out,capacity);if(len<=0)return 3;
            unsigned char size[2]={len,len>>8};
            if(fwrite(size,1,2,stdout)!=2||fwrite(out,1,len,stdout)!=(size_t)len)return 3;
        }
        opus_encoder_destroy(e);
        return 0;
    }
    int modes[3]={0};
    uint64_t h=14695981039346656037ULL;
    if(decode){
        OpusDecoder *d=opus_decoder_create(rate,ch,&err);if(!d||err)return 2;
        int16_t pcm[n*ch];unsigned char packets[64][capacity];int lengths[64];
        for(int i=0;i<64;i++){
            if(shared){
                unsigned char size[2];
                if(fread(size,1,2,stdin)!=2)return 3;
                lengths[i]=size[0]|size[1]<<8;
                if(lengths[i]<=0||lengths[i]>capacity||fread(packets[i],1,lengths[i],stdin)!=(size_t)lengths[i])return 3;
            }else{
                lengths[i]=opus_encode(e,all+i*n*ch,n,packets[i],capacity);if(lengths[i]<=0)return 3;
            }
            int cfg=packets[i][0]>>3;modes[cfg<12?0:cfg<16?1:2]++;
        }
        if(shared&&getc(stdin)!=EOF)return 3;
        for(int i=0;i<16384;i++){
            int j=i%64;uint32_t r;
            int used=opus_decode(d,packets[j],lengths[j],pcm,n,0);if(used<0)return 4;
            opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&r));
            h=(h^(uint64_t)used)*1099511628211ULL;h=(h^r)*1099511628211ULL;
            for(int q=0;q<n*ch;q++)h=(h^(uint32_t)(int32_t)pcm[q])*1099511628211ULL;
        }
        opus_decoder_destroy(d);
    } else {
        unsigned char out[capacity];
        if(argc==5)for(int i=0;i<64;i++){
            if(opus_encode(e,all+i*n*ch,n,out,capacity)<0)return 3;
            int cfg=out[0]>>3;modes[cfg<12?0:cfg<16?1:2]++;
        }
        for(int i=0;i<2048;i++){
            int j=i%64;uint32_t r;
            int used=opus_encode(e,all+j*n*ch,n,out,capacity);if(used<0)return 5;
            if(argc>=9&&i<64){int cfg=out[0]>>3;modes[cfg<12?0:cfg<16?1:2]++;}
            opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&r));
            h=(h^(uint64_t)used)*1099511628211ULL;h=(h^r)*1099511628211ULL;
            for(int q=0;q<used;q++)h=(h^out[q])*1099511628211ULL;
        }
    }
    printf("%" PRIu64 " %d %d %d\n",h,modes[0],modes[1],modes[2]);
    if(e)opus_encoder_destroy(e);
}
