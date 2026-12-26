#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus_multistream.h"
#include "opus_projection.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
#ifdef ENABLE_RES24
typedef int32_t output_sample;
#define DECODE_MULTI opus_multistream_decode24
#define DECODE_PROJ opus_projection_decode24
#define BLOOD_NEW "new_res24"
#define BLOOD_TYPE "i32"
#define BLOOD_CONCEAL "conceal24"
#define BLOOD_DECODE "decode24"
#define BLOOD_FEC "decode_fec24"
#define BLOOD_DIGEST "fixed_opus_digest24"
#else
typedef int16_t output_sample;
#define DECODE_MULTI opus_multistream_decode
#define DECODE_PROJ opus_projection_decode
#define BLOOD_NEW "new_rate"
#define BLOOD_TYPE "i16"
#define BLOOD_CONCEAL "conceal"
#define BLOOD_DECODE "decode"
#define BLOOD_FEC "decode_fec"
#define BLOOD_DIGEST "fixed_opus_digest"
#endif
#ifdef ORACLE_FLOAT
#undef DECODE_MULTI
#undef DECODE_PROJ
#undef BLOOD_TYPE
#undef BLOOD_CONCEAL
#undef BLOOD_DECODE
#undef BLOOD_FEC
#undef BLOOD_DIGEST
#define DECODE_MULTI opus_multistream_decode_float
#define DECODE_PROJ opus_projection_decode_float
#define BLOOD_TYPE "f32"
#define BLOOD_CONCEAL "conceal_float"
#define BLOOD_DECODE "decode_float"
#define BLOOD_FEC "decode_fec_float"
#define BLOOD_DIGEST "fixed_opus_digest_float"
#endif
#ifdef ORACLE_FLOAT
typedef float oracle_output;
#else
typedef output_sample oracle_output;
#endif
static uint64_t digest(const oracle_output *pcm,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++){
#ifdef ORACLE_FLOAT
        uint32_t v;
        memcpy(&v,pcm+i,sizeof(v));
#else
        uint32_t v=(uint32_t)(int32_t)pcm[i];
#endif
        h=(h^v)*UINT64_C(1099511628211);
    }
    return h;
}
static void bytes(const unsigned char *x,int n)
{
    putchar('[');
    for(int i=0;i<n;i++)printf("%s%uu8",i?",":"",x[i]);
    putchar(']');
}
static void emit(int rate,int channels,int family,int ms,int fec,int projection)
{
    int err,streams,coupled;
    unsigned char mapping[255],matrix[65004];
    int matrix_size=0;
    OpusMSEncoder *e=NULL;
    OpusMSDecoder *d=NULL;
    OpusProjectionEncoder *pe=NULL;
    OpusProjectionDecoder *pd=NULL;
    if(projection){
        pe=opus_projection_ambisonics_encoder_create(rate,channels,3,&streams,&coupled,OPUS_APPLICATION_AUDIO,&err);
        if(!pe||err)abort();
        if(opus_projection_encoder_ctl(pe,OPUS_PROJECTION_GET_DEMIXING_MATRIX_SIZE(&matrix_size))||opus_projection_encoder_ctl(pe,OPUS_PROJECTION_GET_DEMIXING_MATRIX(matrix,matrix_size)))abort();
        pd=opus_projection_decoder_create(rate,channels,streams,coupled,matrix,matrix_size,&err);
        if(!pd||err)abort();
        opus_projection_encoder_ctl(pe,OPUS_SET_BITRATE(channels*28000));
        opus_projection_encoder_ctl(pe,OPUS_SET_INBAND_FEC(fec));
        opus_projection_encoder_ctl(pe,OPUS_SET_PACKET_LOSS_PERC(fec?25:0));
        opus_projection_decoder_ctl(pd,OPUS_SET_GAIN(128));
    }else{
        if(family==99){
            streams=2;coupled=1;channels=5;
            unsigned char m[]={2,1,0,0,255};
            for(int i=0;i<5;i++)mapping[i]=m[i];
            e=opus_multistream_encoder_create(rate,channels,streams,coupled,mapping,OPUS_APPLICATION_VOIP,&err);
        }else{
            e=opus_multistream_surround_encoder_create(rate,channels,family,&streams,&coupled,mapping,OPUS_APPLICATION_VOIP,&err);
        }
        if(!e||err)abort();
        d=opus_multistream_decoder_create(rate,channels,streams,coupled,mapping,&err);
        if(!d||err)abort();
        opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE((streams+coupled)*22000));
        opus_multistream_encoder_ctl(e,OPUS_SET_INBAND_FEC(fec));
        opus_multistream_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(fec?25:0));
        opus_multistream_decoder_ctl(d,OPUS_SET_GAIN(128));
    }
    int n=rate*ms/1000;
    int16_t *pcm=calloc(n*channels,sizeof(*pcm));
    unsigned char *packet=malloc(65004);
    oracle_output *out=calloc(n*channels,sizeof(*out));
    printf("test \"native fixed multi %d %d %d %d %d %d\" {\n",rate,channels,family,ms,fec,projection);
    printf("    let d=match %s." BLOOD_NEW "(%d,%d,%d,%d,",projection?"OpusFixedProjectionDecoder":"OpusFixedMultiDecoder",rate,channels,streams,coupled);
    bytes(projection?matrix:mapping,projection?matrix_size:channels);
    printf(") {.Some(v)=>v,_=>{assert false;return}}\n");
#ifdef ORACLE_PARALLEL
    printf("    let pcm=Vec.filled(%d,0" BLOOD_TYPE ")\n    assert d.set_gain(128)\n    provide {std.tasks.PoolTasks} {\n",n*channels);
#else
    printf("    let pcm=[0" BLOOD_TYPE ";%d]\n    assert d.set_gain(128)\n",n*channels);
#endif
    uint32_t seed=0x71d1a541;int left=0;
    for(int f=0;f<6;f++){
        for(int i=0;i<n*channels;i++){left=(3*left+(int)(next(&seed)&65535)-32768)/4;pcm[i]=left/2;}
        int len=projection?opus_projection_encode(pe,pcm,n,packet,65004):opus_multistream_encode(e,pcm,n,packet,65004);
        if(len<=0)abort();
        if(f==2){
            int got=projection?DECODE_PROJ(pd,NULL,0,out,n,0):DECODE_MULTI(d,NULL,0,out,n,0);
            if(got!=n)abort();
            printf("    assert d." BLOOD_CONCEAL "(%d,mut pcm)==%d\n    assert " BLOOD_DIGEST "(pcm)==%" PRIu64 "u64\n",n,n,digest(out,n*channels));
            continue;
        }
        if(f==3)continue;
        printf("    let p%d=",f);bytes(packet,len);printf("\n");
        if(f==4){
            int got=projection?DECODE_PROJ(pd,packet,len,out,n,1):DECODE_MULTI(d,packet,len,out,n,1);
            uint32_t range=0;
            if(projection)opus_projection_decoder_ctl(pd,OPUS_GET_FINAL_RANGE(&range));else opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            if(got!=n)abort();
            printf("    assert d." BLOOD_FEC "(p%d,%d,mut pcm)==.Some(%d)\n    assert " BLOOD_DIGEST "(pcm)==%" PRIu64 "u64\n    assert d.final_range()==%uu32\n",f,n,n,digest(out,n*channels),range);
        }
        int got=projection?DECODE_PROJ(pd,packet,len,out,n,0):DECODE_MULTI(d,packet,len,out,n,0);
        uint32_t range=0;
        if(projection)opus_projection_decoder_ctl(pd,OPUS_GET_FINAL_RANGE(&range));else opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
        if(got!=n)abort();
        printf("    assert d." BLOOD_DECODE
#ifdef ORACLE_PARALLEL
            "_parallel"
#endif
            "(p%d,mut pcm)==.Some(%d)\n    assert " BLOOD_DIGEST "(pcm)==%" PRIu64 "u64\n    assert d.final_range()==%uu32\n",f,n,digest(out,n*channels),range);
    }
#ifdef ORACLE_PARALLEL
    printf("    }\n");
#endif
    printf("}\n");
    if(projection){opus_projection_encoder_destroy(pe);opus_projection_decoder_destroy(pd);}else{opus_multistream_encoder_destroy(e);opus_multistream_decoder_destroy(d);}
    free(pcm);free(packet);free(out);
}
int main(void)
{
#ifdef ORACLE_PARALLEL
    for(int r=24000;r<=48000;r*=2)for(int fec=0;fec<2;fec++){
        emit(r,64,255,10,fec,0);
        emit(r,64,3,10,fec,1);
    }
#else
    int rates[]={8000,12000,16000,24000,48000},ch[]={4,6,9,11};
    for(int r=0;r<5;r++)for(int fec=0;fec<2;fec++)for(int ms=10;ms<=20;ms+=10){
        emit(rates[r],5,99,ms,fec,0);
        emit(rates[r],2,0,ms,fec,0);
        emit(rates[r],6,1,ms,fec,0);
        emit(rates[r],4,2,ms,fec,0);
        for(int i=0;i<4;i++)emit(rates[r],ch[i],3,ms,fec,1);
    }
#endif
    return 0;
}
