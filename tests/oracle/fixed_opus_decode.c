#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "opus_private.h"

static void check(int code) {if(code!=OPUS_OK)abort();}

#ifdef ORACLE_FLOAT
typedef float output_sample;
#define DECODE opus_decode_float
#define BLOOD_CONCEAL "conceal_float"
#define BLOOD_DECODE "decode_float"
#define BLOOD_FEC "decode_fec_float"
#define BLOOD_DIGEST "fixed_opus_digest_float"
#define BLOOD_TYPE "f32"
#else
typedef int16_t output_sample;
#define DECODE opus_decode
#define BLOOD_CONCEAL "conceal"
#define BLOOD_DECODE "decode"
#define BLOOD_FEC "decode_fec"
#define BLOOD_DIGEST "fixed_opus_digest"
#define BLOOD_TYPE "i16"
#endif
#ifdef ENABLE_RES24
#define BLOOD_NEW "new_res24"
#else
#define BLOOD_NEW "new_rate"
#endif

static uint64_t digest(const output_sample *pcm,int n)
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

static void emit(int mode,int rate,int channels,int coded,int fs,int scenario)
{
    int err;
    OpusEncoder *e=opus_encoder_create(48000,coded,OPUS_APPLICATION_VOIP,&err);
    check(err);
    OpusDecoder *d=opus_decoder_create(rate,channels,&err);
    check(err);
    check(opus_encoder_ctl(e,OPUS_SET_VBR(0)));
    check(opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(9)));
    check(opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(scenario==1)));
    check(opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(scenario==1?20:0)));
    printf("test \"native fixed opus decoder %d %d %d %d %d %d\" {\n",mode,rate,channels,coded,fs,scenario);
    printf("    let d=match OpusFixedDecoder." BLOOD_NEW "(%d,%d) { .Some(d)=>d, .None=>{ assert false; return } }\n",rate,channels);
    printf("    let k=OpusFixedScratch.new()\n    let pcm=[0" BLOOD_TYPE ";%d]\n",fs*rate/48000*channels);
    uint32_t seed=0x376d9c0f;
    int filtered=0,n=fs*rate/48000;
    for(int f=0;f<10;f++) {
        int m=mode;
        if(scenario==2) m=f<3?MODE_CELT_ONLY:f<6?MODE_HYBRID:f<8?MODE_SILK_ONLY:MODE_CELT_ONLY;
        check(opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(m)));
        check(opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(m==MODE_CELT_ONLY?OPUS_BANDWIDTH_FULLBAND:m==MODE_HYBRID?OPUS_BANDWIDTH_SUPERWIDEBAND:OPUS_BANDWIDTH_WIDEBAND)));
        check(opus_encoder_ctl(e,OPUS_SET_BITRATE(coded*(m==MODE_CELT_ONLY?96000:m==MODE_HYBRID?40000:24000))));
        int16_t input[11520];
        output_sample out[11520];
        unsigned char p[8192];
        for(int i=0;i<fs*coded;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t noise=((int32_t)(seed&65535)-32768)>>2;
            filtered=(3*filtered+noise)/4;
            int32_t wave=((i/coded+f*fs)%103<35?3932:-1966)+filtered/2;
            input[i]=f==0?0:(m==MODE_CELT_ONLY?noise:wave);
        }
        int bytes=opus_encode(e,input,fs,p,sizeof(p));
        if(bytes<=0)abort();
        int gain=f==7?512:f==8?-1024:0;
        check(opus_decoder_ctl(d,OPUS_SET_GAIN(gain)));
        printf("    assert d.set_gain(%d)\n",gain);
        if(scenario==1&&f==3)continue;
        int lost=scenario==0&&(f==0||f==4||f==5);
        if(lost) {
            if(DECODE(d,NULL,0,out,n,0)!=n)abort();
            printf("    assert d." BLOOD_CONCEAL "(mut k,%d,mut pcm)==%d\n",n,n);
        } else {
            printf("    let p%d=[%uu8",f,p[0]);
            for(int i=1;i<bytes;i++)printf(",%u",p[i]);
            printf("]\n");
            if(scenario==1&&f==4) {
                if(DECODE(d,p,bytes,out,n,1)!=n)abort();
                printf("    assert d." BLOOD_FEC "(mut k,p%d,%d,mut pcm) is .Some(%d)\n",f,n,n);
            } else {
                if(DECODE(d,p,bytes,out,n,0)!=n)abort();
                printf("    assert d." BLOOD_DECODE "(mut k,p%d,mut pcm) is .Some(%d)\n",f,n);
            }
        }
        uint32_t range;
        check(opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
        printf("    assert d.final_range()==%uu32\n",range);
        int pitch;
        check(opus_decoder_ctl(d,OPUS_GET_PITCH(&pitch)));
        printf("    assert d.pitch()==%d\n",pitch);
#if defined(FIXED_OPUS_DETAIL) && !defined(ORACLE_FLOAT)
        printf("    let expected%d=[%di16",f,out[0]);
        for(int i=1;i<n*channels;i++)printf(",%d",out[i]);
        printf("]\n    for i in 0..%d { assert pcm[i]==expected%d[i] }\n",n*channels,f);
#else
        printf("    assert " BLOOD_DIGEST "(pcm)==%" PRIu64 "u64\n",digest(out,n*channels));
#endif
        if(scenario==1&&f==4) {
            if(DECODE(d,p,bytes,out,n,0)!=n)abort();
            check(opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
            printf("    assert d." BLOOD_DECODE "(mut k,p%d,mut pcm) is .Some(%d)\n    assert d.final_range()==%uu32\n",f,n,range);
#if defined(FIXED_OPUS_DETAIL) && !defined(ORACLE_FLOAT)
            printf("    let primary=[%di16",out[0]);
            for(int i=1;i<n*channels;i++)printf(",%d",out[i]);
            printf("]\n    for i in 0..%d { assert pcm[i]==primary[i] }\n",n*channels);
#else
            printf("    assert " BLOOD_DIGEST "(pcm)==%" PRIu64 "u64\n",digest(out,n*channels));
#endif
        }
    }
    printf("}\n");
    opus_encoder_destroy(e);
    opus_decoder_destroy(d);
}

int main(void)
{
    const int rates[]={8000,12000,16000,24000,48000};
    for(unsigned r=0;r<5;r++)for(int c=1;c<=2;c++)for(int coded=1;coded<=2;coded++) {
        for(int mode=MODE_SILK_ONLY;mode<=MODE_CELT_ONLY;mode++) {
            emit(mode,rates[r],c,coded,960,0);
            if(mode!=MODE_CELT_ONLY)emit(mode,rates[r],c,coded,960,1);
        }
        emit(MODE_CELT_ONLY,rates[r],c,coded,960,2);
        if(c==coded) {
            emit(MODE_CELT_ONLY,rates[r],c,coded,120,0);
            emit(MODE_CELT_ONLY,rates[r],c,coded,240,0);
            emit(MODE_CELT_ONLY,rates[r],c,coded,480,0);
            emit(MODE_CELT_ONLY,rates[r],c,coded,5760,0);
            emit(MODE_HYBRID,rates[r],c,coded,480,0);
            emit(MODE_SILK_ONLY,rates[r],c,coded,480,0);
            emit(MODE_SILK_ONLY,rates[r],c,coded,1920,0);
            emit(MODE_SILK_ONLY,rates[r],c,coded,2880,0);
        }
    }
    return 0;
}
