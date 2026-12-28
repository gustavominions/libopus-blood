#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include "opus_projection.h"

#define CH 169
#define N 960
#define CAP (CH*1276)
static int write_u32(uint32_t x){
    unsigned char b[4]={x,x>>8,x>>16,x>>24};
    return fwrite(b,1,4,stdout)==4;
}
static int read_u32(uint32_t *x){
    unsigned char b[4];
    if(fread(b,1,4,stdin)!=4)return 0;
    *x=b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return 1;
}
static int generate(void){
    int streams,coupled,err,size;
    OpusProjectionEncoder *e=opus_projection_ambisonics_encoder_create(48000,CH,3,&streams,&coupled,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
    if(!e||err)return 2;
    if(opus_projection_encoder_ctl(e,OPUS_SET_COMPLEXITY(6))||
       opus_projection_encoder_ctl(e,OPUS_SET_BITRATE(CH*32000))||
       opus_projection_encoder_ctl(e,OPUS_SET_VBR(0))||
       opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX_SIZE(&size)))return 2;
    unsigned char *matrix=malloc(size),*packet=malloc(CAP);
    int16_t *pcm=malloc(CH*N*sizeof(*pcm));
    if(!matrix||!packet||!pcm)return 2;
    if(opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX(matrix,size)))return 2;
    uint32_t seed=0x7319c421;
    for(int i=0;i<CH*N;i++){seed=seed*1664525u+1013904223u;pcm[i]=(int16_t)(seed>>16)>>3;}
    int len=opus_projection_encode(e,pcm,N,packet,CAP);
    if(len<=0)return 3;
    if(!write_u32(streams)||!write_u32(coupled)||!write_u32(size)||!write_u32(len)||
       fwrite(matrix,1,size,stdout)!=(size_t)size||fwrite(packet,1,len,stdout)!=(size_t)len)return 3;
    opus_projection_encoder_destroy(e);free(matrix);free(packet);free(pcm);
    return 0;
}
static uint64_t mix(uint64_t h,uint32_t v){return (h^v)*UINT64_C(1099511628211);}
int main(int argc,char **argv){
    if(argc!=4||strcmp(argv[1],"large"))return 1;
    if(!strcmp(argv[2],"packet"))return generate();
    int verify=!strcmp(argv[2],"verify");
    if(!verify&&strcmp(argv[2],"decode"))return 1;
    int fmt=!strcmp(argv[3],"16")?16:!strcmp(argv[3],"24")?24:!strcmp(argv[3],"float")?32:0;
    if(!fmt)return 1;
    uint32_t streams,coupled,size,len;
    if(!read_u32(&streams)||!read_u32(&coupled)||!read_u32(&size)||!read_u32(&len)||
       streams+coupled!=CH||coupled>streams||size!=CH*CH*2||!len||len>CAP)return 3;
    unsigned char *matrix=malloc(size),*packet=malloc(len);
    if(!matrix||!packet||fread(matrix,1,size,stdin)!=size||fread(packet,1,len,stdin)!=len||getc(stdin)!=EOF)return 3;
    int err;
    OpusProjectionDecoder *d=opus_projection_decoder_create(48000,CH,streams,coupled,matrix,size,&err);
    free(matrix);
    if(!d||err)return 2;
    int16_t *pcm=malloc(CH*N*sizeof(*pcm));
    int32_t *r=malloc(CH*N*sizeof(*r));
    float *f=malloc(CH*N*sizeof(*f));
    if(!pcm||!r||!f)return 2;
    uint64_t h=UINT64_C(14695981039346656037);
    int reps=verify?32:128;
    for(int i=0;i<reps;i++){
        int used=fmt==16?opus_projection_decode(d,packet,len,pcm,N,0):
            fmt==24?opus_projection_decode24(d,packet,len,r,N,0):opus_projection_decode_float(d,packet,len,f,N,0);
        uint32_t range;
        if(used!=N||opus_projection_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)))return 4;
        h=mix(h,range);
        int count=verify||i==reps-1?CH*N:CH;
        for(int j=0;j<count;j++){
            uint32_t v;
            if(fmt==16)v=(uint16_t)pcm[j];
            else if(fmt==24)v=(uint32_t)r[j];
            else memcpy(&v,&f[j],4);
            h=mix(h,v);
        }
    }
    printf("%" PRIu64 "\n",h);
    opus_projection_decoder_destroy(d);free(packet);free(pcm);free(r);free(f);
    return 0;
}
