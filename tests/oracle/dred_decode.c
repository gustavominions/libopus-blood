#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "dred_decoder.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
int main(void)
{
#ifdef ORACLE_SILK_RATES
    int rates[]={8000,12000,16000,24000,48000};
    for(int trial=0;trial<80;trial++){
        int rate=rates[trial%5],ch=1+(trial/5)%2,n=rate/(trial/10%2?100:50),err;
        int use_dred=trial/20%2,complexity=trial/40?9:0;
#elif defined(ORACLE_SILK) || defined(ORACLE_HYBRID) || defined(ORACLE_MIXED)
    for(int trial=0;trial<32;trial++){
#ifdef ORACLE_QEXT96
        int rate=96000;
#else
        int rate=48000;
#endif
        int ch=1+trial/2%2,n=rate/(trial/4%2?100:50),err;
        int use_dred=trial%2,complexity=trial/16?9:0;
#elif defined(ORACLE_QEXT96)
    for(int trial=0;trial<16;trial++){
        int rate=96000,ch=1+trial/2%2,n=rate/(trial/4%2?100:50),err;
        int use_dred=trial%2,complexity=trial/8?9:0;
#else
    int rates[]={8000,12000,16000,24000,48000};
    for(int trial=0;trial<80;trial++){
        int rate=rates[trial%5],ch=1+(trial/5)%2,n=rate/(trial/10%2?100:50),err;
        int use_dred=trial/20%2,complexity=trial/40?9:0;
#endif
#if defined(ORACLE_SILK) || defined(ORACLE_HYBRID) || defined(ORACLE_MIXED) || defined(ORACLE_SILK_RATES)
        OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err);
        if(!e)return 1;
        opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
#ifdef ORACLE_HYBRID
        opus_encoder_ctl(e,11002,1001);
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND));
        opus_encoder_ctl(e,OPUS_SET_BITRATE(40000*ch));
#else
        opus_encoder_ctl(e,11002,1000);
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_WIDEBAND));
        opus_encoder_ctl(e,OPUS_SET_BITRATE(24000*ch));
#endif
#else
        OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
        if(!e)return 1;
        opus_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch));
#endif
        opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(20));
        opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(100));
        opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        uint32_t seed=0x56a9b18f+trial;
        int16_t pcm[3840];
        unsigned char packets[24][4096];
        int len[24];
        for(int i=0;i<24;i++){
#ifdef ORACLE_MIXED
            int mode=i<8?1000:i<14?1001:i<18?1002:1000;
            opus_encoder_ctl(e,11002,mode);
            opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(mode==1000?OPUS_BANDWIDTH_WIDEBAND:OPUS_BANDWIDTH_FULLBAND));
            opus_encoder_ctl(e,OPUS_SET_BITRATE((mode==1000?24000:64000)*ch));
#endif
            for(int j=0;j<n*ch;j++)pcm[j]=(int32_t)(next(&seed)>>16)-32768;
            len[i]=opus_encode(e,pcm,n,packets[i],rate==96000?4096:1500);
            if(len[i]<0)return 2;
        }
        opus_encoder_destroy(e);
        OpusDecoder *d=opus_decoder_create(rate,ch,&err);
        OpusDREDDecoder *dd=opus_dred_decoder_create(&err);
        OpusDRED *f=opus_dred_alloc(&err);
        if(!d||!dd||!f)return 3;
        opus_decoder_ctl(d,OPUS_SET_COMPLEXITY(complexity));
        for(int i=0;i<24;i++){
            int lost=(i>=6&&i<9)||(i>=14&&i<18);
            int future=i<9?9:18;
            int op=0,offset=0,plen=len[i],r;
            unsigned char *p=packets[i];
            if(lost){
                op=1;plen=0;
                if(use_dred){
                    int end=0,available=opus_dred_parse(dd,f,packets[future],len[future],rate*104/100,rate,&end,0);
                    offset=(future-i)*n;
                    if(available>=offset&&offset>end){op=2;plen=len[future];p=packets[future];}
                }
            }
            if(op==2)r=opus_decoder_dred_decode(d,f,offset,pcm,n);
            else r=opus_decode(d,op==1?NULL:p,plen,pcm,n,0);
            if(r!=n)return 4;
            uint32_t range;
            opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            uint64_t fh=0;
            if(op==2){
                fh=UINT64_C(14695981039346656037);
                for(int j=0;j<80*f->nb_latents;j++){uint32_t bits;memcpy(&bits,f->fec_features+j,4);fh=(fh^bits)*UINT64_C(1099511628211);}
            }
            uint32_t hdr[]={trial,rate,ch,n,complexity,op,offset,plen,range,(uint32_t)fh,(uint32_t)(fh>>32)};
            if(fwrite(hdr,4,11,stdout)!=11||fwrite(p,1,plen,stdout)!=(size_t)plen||fwrite(pcm,2,n*ch,stdout)!=(size_t)(n*ch))return 5;
        }
        opus_decoder_destroy(d);opus_dred_decoder_destroy(dd);opus_dred_free(f);
    }
    return 0;
}
