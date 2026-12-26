#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "opus_multistream.h"

#define PACKETS 16
static int write_size(unsigned n)
{
    unsigned char b[4]={n,n>>8,n>>16,n>>24};
    return fwrite(b,1,4,stdout)==4;
}
static int read_size(void)
{
    unsigned char b[4];
    if(fread(b,1,4,stdin)!=4)return -1;
    uint32_t n=b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return n<=8*22956?(int)n:-1;
}
int main(int argc,char **argv)
{
    if(argc!=6)return 1;
    int ch=atoi(argv[1]),rate=atoi(argv[2]),ms=atoi(argv[3]);
    int generate=!strcmp(argv[4],"packet"),loss=!strcmp(argv[4],"loss");
    int f32=!strcmp(argv[5],"float"),res24=!strcmp(argv[5],"24");
    if((ch!=6&&ch!=8)||(rate!=48000&&rate!=96000)||(ms!=10&&ms!=20&&ms!=60&&ms!=120))return 1;
    int n=rate*ms/1000,sz=ch*n,cap=ch*22956,streams,coupled,err;
    unsigned char mapping[8];
    OpusMSEncoder *e=opus_multistream_surround_encoder_create(rate,ch,1,&streams,&coupled,mapping,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
    if(!e||err)return 2;
    if(generate){
        if(opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(ch*48000))||
           opus_multistream_encoder_ctl(e,OPUS_SET_COMPLEXITY(6))||
           opus_multistream_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC))||
           opus_multistream_encoder_ctl(e,OPUS_SET_QEXT(0)))return 2;
        int16_t *pcm=malloc(sz*sizeof(*pcm));unsigned char *p=malloc(cap);
        if(!pcm||!p)return 3;
        uint32_t seed=0x571694c2u;
        for(int t=0;t<PACKETS;t++){
            for(int i=0;i<sz;i++){seed=1664525u*seed+1013904223u;pcm[i]=(int16_t)(seed>>16)/(1+i%ch);}
            int len=opus_multistream_encode(e,pcm,n,p,cap);
            if(len<=0||!write_size(len)||fwrite(p,1,len,stdout)!=(size_t)len)return 4;
        }
        opus_multistream_encoder_destroy(e);free(pcm);free(p);return 0;
    }
    opus_multistream_encoder_destroy(e);
    OpusMSDecoder *d=opus_multistream_decoder_create(rate,ch,streams,coupled,mapping,&err);
    if(!d||err)return 2;
    unsigned char *packets[PACKETS];
    int lengths[PACKETS];
    for(int i=0;i<PACKETS;i++){
        lengths[i]=read_size();
        if(lengths[i]<=0)return 3;
        packets[i]=malloc(lengths[i]);
        if(!packets[i]||fread(packets[i],1,lengths[i],stdin)!=(size_t)lengths[i])return 3;
    }
    int16_t *pcm=malloc(sz*sizeof(*pcm));
    int32_t *pcm24=malloc(sz*sizeof(*pcm24));
    float *fp=malloc(sz*sizeof(*fp));
    if(!pcm||!pcm24||!fp)return 3;
    uint64_t h=UINT64_C(14695981039346656037),rh=h;
    int reps=ms<=20?2048:512;
    for(int t=0;t<reps;t++){
        int fec=loss&&t%4!=0,len=fec?0:lengths[t%PACKETS];
        const unsigned char *p=fec?NULL:packets[t%PACKETS];
        int got=f32?opus_multistream_decode_float(d,p,len,fp,n,fec):
            res24?opus_multistream_decode24(d,p,len,pcm24,n,fec):
            opus_multistream_decode(d,p,len,pcm,n,fec);
        uint32_t range;
        if(got!=n||opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)))return 4;
        rh=(rh^(uint32_t)got)*UINT64_C(1099511628211);rh=(rh^range)*UINT64_C(1099511628211);
        h=(h^range)*UINT64_C(1099511628211);
        for(int i=0;i<ch;i++){
            uint32_t v;
            if(f32)memcpy(&v,&fp[i],4);else if(res24)v=(uint32_t)pcm24[i];else v=(uint16_t)pcm[i];
            h=(h^v)*UINT64_C(1099511628211);
        }
    }
    for(int i=0;i<sz;i++){
        uint32_t v;
        if(f32)memcpy(&v,&fp[i],4);else if(res24)v=(uint32_t)pcm24[i];else v=(uint16_t)pcm[i];
        h=(h^v)*UINT64_C(1099511628211);
    }
    printf("%" PRIu64 " %" PRIu64 "\n",h,rh);
    opus_multistream_decoder_destroy(d);
    for(int i=0;i<PACKETS;i++)free(packets[i]);
    free(pcm);free(pcm24);free(fp);
    return 0;
}
