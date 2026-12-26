#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include "opus_projection.h"

int main(int argc,char **argv)
{
    if(argc!=4)return 1;
    if(strcmp(argv[1],"large")&&strcmp(argv[1],"medium")&&strcmp(argv[1],"small")&&strcmp(argv[1],"compact"))return 1;
    if(strcmp(argv[2],"encode")&&strcmp(argv[2],"decode")&&strcmp(argv[2],"loss")&&strcmp(argv[2],"fec_fallback"))return 1;
    if(strcmp(argv[3],"16")&&strcmp(argv[3],"24")&&strcmp(argv[3],"float"))return 1;
    int ch=!strcmp(argv[1],"large")?169:!strcmp(argv[1],"medium")?36:!strcmp(argv[1],"compact")?16:4;
    int decode=strcmp(argv[2],"encode")!=0,is_float=!strcmp(argv[3],"float"),is24=!strcmp(argv[3],"24");
    int recovery=!strcmp(argv[2],"loss")||!strcmp(argv[2],"fec_fallback");
    int streams,coupled,err,size,sz=ch*960,cap=ch*1276;
    OpusProjectionEncoder *e=opus_projection_ambisonics_encoder_create(48000,ch,3,&streams,&coupled,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
    if(!e||err)return 2;
    int bitrate=ch*32000;
#ifdef ORACLE_QEXT_ACTIVE
    bitrate=ch*128000;
    if(opus_projection_encoder_ctl(e,OPUS_SET_QEXT(1)))return 2;
#endif
    if(opus_projection_encoder_ctl(e,OPUS_SET_COMPLEXITY(6))||
       opus_projection_encoder_ctl(e,OPUS_SET_BITRATE(bitrate))||
       opus_projection_encoder_ctl(e,OPUS_SET_VBR(0))||
       opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX_SIZE(&size)))return 2;
    unsigned char *matrix=malloc(size),*packet=malloc(cap),*out=malloc(cap);
    if(!matrix||!packet||!out)return 2;
    if(opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX(matrix,size)))return 2;
    OpusProjectionDecoder *d=opus_projection_decoder_create(48000,ch,streams,coupled,matrix,size,&err);
    if(!d||err)return 2;
    int16_t *pcm=malloc(sz*sizeof(*pcm)),*pcmout=malloc(sz*sizeof(*pcmout));
    float *f=malloc(sz*sizeof(*f)),*fout=malloc(sz*sizeof(*fout));
    int32_t *r=malloc(sz*sizeof(*r)),*rout=malloc(sz*sizeof(*rout));
    if(!pcm||!pcmout||!f||!fout||!r||!rout)return 2;
    uint32_t seed=0x7319c421;
    for(int i=0;i<sz;i++){
        seed=seed*1664525u+1013904223u;
        pcm[i]=(int16_t)(seed>>16)>>3;
        f[i]=pcm[i]*(1.0f/32768.0f);
        r[i]=pcm[i]*256;
    }
    int len=opus_projection_encode(e,pcm,960,packet,cap);
    if(len<=0)return 3;
    uint64_t h=0;uint32_t range;
    int reps=ch==169?32:ch==36?128:512;
    for(int i=0;i<reps;i++){
        if(decode){
            int fec=recovery&&i%4!=0;
            const unsigned char *data=fec&&!strcmp(argv[2],"loss")?NULL:packet;
            int bytes=data?len:0;
            int used=is_float?opus_projection_decode_float(d,data,bytes,fout,960,fec):
                is24?opus_projection_decode24(d,data,bytes,rout,960,fec):opus_projection_decode(d,data,bytes,pcmout,960,fec);
            if(used!=960||opus_projection_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)))return 4;
            h+=(uint64_t)used+range;
            for(int j=0;j<ch;j++){
                uint32_t bits;
                if(is_float){memcpy(&bits,&fout[j],4);h+=bits;}
                else if(is24)h+=(uint32_t)rout[j];
                else h+=(uint16_t)pcmout[j];
            }
        } else {
            int used=is_float?opus_projection_encode_float(e,f,960,out,cap):
                is24?opus_projection_encode24(e,r,960,out,cap):opus_projection_encode(e,pcm,960,out,cap);
            if(used<=0||opus_projection_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range)))return 5;
            h+=(uint64_t)used+range;
            for(int j=0;j<used;j++)h+=out[j];
        }
    }
    if(decode){
        uint64_t final=UINT64_C(14695981039346656037);
        for(int j=0;j<sz;j++){
            uint32_t v;
            if(is_float)memcpy(&v,&fout[j],4);
            else if(is24)v=(uint32_t)rout[j];
            else v=(uint16_t)pcmout[j];
            final=(final^v)*UINT64_C(1099511628211);
        }
        h+=final;
    }
    printf("%" PRIu64 "\n",h);
    opus_projection_encoder_destroy(e);
    opus_projection_decoder_destroy(d);
    free(matrix);free(packet);free(out);free(pcm);free(pcmout);free(f);free(fout);free(r);free(rout);
}
