#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_private.h"

static void check(int code){if(code!=OPUS_OK)abort();}
static uint64_t digest(const int32_t *pcm,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++)h=(h^(uint32_t)pcm[i])*UINT64_C(1099511628211);
    return h;
}
static void record(int id,int rate,int ch,int n,int gain,int op,const unsigned char *p,int len,OpusDecoder *d,const int32_t *out)
{
    uint32_t range;int pitch;
    check(opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range)));
    check(opus_decoder_ctl(d,OPUS_GET_PITCH(&pitch)));
    uint64_t h=digest(out,n*ch);
    uint32_t hdr[]={id,rate,ch,n,(uint32_t)gain,op,len,range,(uint32_t)pitch,(uint32_t)h,(uint32_t)(h>>32)};
    if(fwrite(hdr,4,11,stdout)!=11||fwrite(p,1,len,stdout)!=(size_t)len)abort();
}
static void emit(int id,int mode,int rate,int channels,int coded,int fs,int scenario)
{
    int err;
    OpusEncoder *e=opus_encoder_create(48000,coded,OPUS_APPLICATION_VOIP,&err);check(err);
    OpusDecoder *d=opus_decoder_create(rate,channels,&err);check(err);
    check(opus_encoder_ctl(e,OPUS_SET_VBR(0)));
    check(opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(9)));
    check(opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(scenario==1)));
    check(opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(scenario==1?20:0)));
    uint32_t seed=0x376d9c0f;
    int filtered=0,n=fs*rate/48000;
    for(int f=0;f<10;f++) {
        int m=mode;
        if(scenario==2)m=f<3?MODE_CELT_ONLY:f<6?MODE_HYBRID:f<8?MODE_SILK_ONLY:MODE_CELT_ONLY;
        check(opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(m)));
        check(opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(m==MODE_CELT_ONLY?OPUS_BANDWIDTH_FULLBAND:m==MODE_HYBRID?OPUS_BANDWIDTH_SUPERWIDEBAND:OPUS_BANDWIDTH_WIDEBAND)));
        check(opus_encoder_ctl(e,OPUS_SET_BITRATE(coded*(m==MODE_CELT_ONLY?96000:m==MODE_HYBRID?40000:24000))));
        int32_t input[11520],out[11520];unsigned char p[8192];
        for(int i=0;i<fs*coded;i++){
            seed=1664525u*seed+1013904223u;
            int32_t noise=((int32_t)(seed&65535)-32768)>>2;
            filtered=(3*filtered+noise)/4;
            int32_t wave=((i/coded+f*fs)%103<35?3932:-1966)+filtered/2;
            input[i]=(f==0?0:(m==MODE_CELT_ONLY?noise:wave))*256+(int)(seed>>24);
        }
        int bytes=opus_encode24(e,input,fs,p,sizeof(p));if(bytes<=0)abort();
        int gain=f==7?512:f==8?-1024:0;
        check(opus_decoder_ctl(d,OPUS_SET_GAIN(gain)));
        if(scenario==1&&f==3)continue;
        int lost=scenario==0&&(f==0||f==4||f==5);
        int fec=scenario==1&&f==4;
        if(opus_decode24(d,lost?NULL:p,lost?0:bytes,out,n,fec)!=n)abort();
        record(id,rate,channels,n,gain,lost?1:fec?2:0,p,lost?0:bytes,d,out);
        if(fec){
            if(opus_decode24(d,p,bytes,out,n,0)!=n)abort();
            record(id,rate,channels,n,gain,0,p,bytes,d,out);
        }
    }
    opus_encoder_destroy(e);opus_decoder_destroy(d);
}
int main(void)
{
    int id=0;
    const int rates[]={8000,12000,16000,24000,48000};
    for(int r=0;r<5;r++)for(int c=1;c<=2;c++)for(int coded=1;coded<=2;coded++){
        for(int m=MODE_SILK_ONLY;m<=MODE_CELT_ONLY;m++){
            emit(++id,m,rates[r],c,coded,960,0);
            if(m!=MODE_CELT_ONLY)emit(++id,m,rates[r],c,coded,960,1);
        }
        emit(++id,MODE_CELT_ONLY,rates[r],c,coded,960,2);
        if(c==coded){
            emit(++id,MODE_CELT_ONLY,rates[r],c,coded,120,0);
            emit(++id,MODE_CELT_ONLY,rates[r],c,coded,240,0);
            emit(++id,MODE_CELT_ONLY,rates[r],c,coded,480,0);
            emit(++id,MODE_CELT_ONLY,rates[r],c,coded,5760,0);
            emit(++id,MODE_HYBRID,rates[r],c,coded,480,0);
            emit(++id,MODE_SILK_ONLY,rates[r],c,coded,480,0);
            emit(++id,MODE_SILK_ONLY,rates[r],c,coded,1920,0);
            emit(++id,MODE_SILK_ONLY,rates[r],c,coded,2880,0);
        }
    }
    return 0;
}
