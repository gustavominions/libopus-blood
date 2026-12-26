#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "opus_multistream.h"

int main(int argc,char **argv)
{
    if(argc!=6)return 1;
    int ch=atoi(argv[1]),rate=atoi(argv[2]),vbr=!strcmp(argv[4],"vbr");
    double ms=atof(argv[3]);
    int f32=!strcmp(argv[5],"float"),res24=!strcmp(argv[5],"24");
    if((ch!=6&&ch!=8)||(rate!=48000&&rate!=96000)||(ms!=2.5&&ms!=5&&ms!=10&&ms!=20&&ms!=60&&ms!=120))return 1;
    int n=(int)(rate*ms/1000),streams,coupled,err,sz=ch*n,cap=ch*22956;
    int reps=ms<=5?2048:ms<=20?1024:160;
    unsigned char mapping[8];
    OpusMSEncoder *e=opus_multistream_surround_encoder_create(rate,ch,1,&streams,&coupled,mapping,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
    if(!e||err)return 2;
    if(opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(ch*48000))||
       opus_multistream_encoder_ctl(e,OPUS_SET_COMPLEXITY(6))||
       opus_multistream_encoder_ctl(e,OPUS_SET_VBR(vbr))||
       opus_multistream_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC))||
       opus_multistream_encoder_ctl(e,OPUS_SET_QEXT(0)))return 2;
    int16_t *pcm=malloc((size_t)32*sz*sizeof(*pcm));
    int32_t *pcm24=malloc((size_t)32*sz*sizeof(*pcm24));
    float *fp=malloc((size_t)32*sz*sizeof(*fp));
    unsigned char *out=malloc(cap);
    if(!pcm||!pcm24||!fp||!out)return 3;
    uint32_t seed=0x571694c2u;
    for(int i=0;i<32*sz;i++){
        seed=1664525u*seed+1013904223u;
        pcm[i]=(int16_t)(seed>>16)/(1+i%ch);
        pcm24[i]=(int32_t)((seed>>8)-8388608u)/(1+i%ch);
        fp[i]=pcm24[i]/8388608.f;
    }
    uint64_t h=UINT64_C(14695981039346656037),rh=h;
    for(int t=0;t<reps;t++){
        int at=t%32*sz;
        int len=f32?opus_multistream_encode_float(e,&fp[at],n,out,cap):
            res24?opus_multistream_encode24(e,&pcm24[at],n,out,cap):
            opus_multistream_encode(e,&pcm[at],n,out,cap);
        uint32_t range;
        if(len<=0||opus_multistream_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range)))return 4;
        rh=(rh^(uint32_t)len)*UINT64_C(1099511628211);
        rh=(rh^range)*UINT64_C(1099511628211);
        h=(h^(uint32_t)len)*UINT64_C(1099511628211);
        h=(h^range)*UINT64_C(1099511628211);
        for(int i=0;i<len;i++)h=(h^out[i])*UINT64_C(1099511628211);
    }
    printf("%" PRIu64 " %" PRIu64 "\n",h,rh);
    opus_multistream_encoder_destroy(e);
    free(pcm);free(pcm24);free(fp);free(out);
    return 0;
}
