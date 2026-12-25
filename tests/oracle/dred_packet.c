#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
#include "opus_private.h"
int main(void)
{
    int err,id,last=0,rate,channels,n,offset,count,decoded=0,extensions=0,qext=0,both=0;
    uint32_t rng;
    char hex[45913];
    unsigned char packet[22956];
    float pcm[23040];
    int expected_qext;
    OpusDecoder *d=NULL;
    OpusEncoder *e=NULL;
    uint32_t seed=0;
    int trial=0,exact=0;
    OpusDREDDecoder *dd=opus_dred_decoder_create(&err);
    OpusDRED *dred=opus_dred_alloc(&err);
    if(!dd||!dred)return 1;
    while(scanf("%d %d %d %d %" SCNu32 " %d %d %d %45912s",&id,&rate,&channels,&n,&rng,&offset,&count,&expected_qext,hex)==9){
        if(id!=last){
            if(d)opus_decoder_destroy(d);d=opus_decoder_create(rate,channels,&err);last=id;if(!d)return 1;
            if(e)opus_encoder_destroy(e);
            int app=(id-1)/8%3;
            e=opus_encoder_create(rate,channels,app==0?OPUS_APPLICATION_VOIP:app==1?OPUS_APPLICATION_AUDIO:OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
            if(!e||err)return 1;
            opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(100));
#ifdef ENABLE_QEXT
            opus_encoder_ctl(e,OPUS_SET_QEXT(1));
            opus_encoder_ctl(e,OPUS_SET_BITRATE(256000*channels));
#else
            opus_encoder_ctl(e,OPUS_SET_BITRATE(64000*channels));
#endif
            opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(20));
            opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(9));
            opus_encoder_ctl(e,OPUS_SET_VBR((id-1)/4%2==0));
            opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
            seed=0x38eac92f+id;
            trial=0;
        }
        int len=strlen(hex)/2;
#ifdef ENABLE_QEXT
        int bitrate=256000;
#else
        int bitrate=64000;
#endif
        int want_bytes=(int)((int64_t)n*bitrate*channels/rate/8);
        if(((id-1)/4)%2&&len!=want_bytes){fprintf(stderr,"size id=%d frame=%d got=%d want=%d\n",id,decoded,len,want_bytes);return 4;}
        for(int i=0;i<len;i++){unsigned v;if(sscanf(hex+2*i,"%2x",&v)!=1)return 1;packet[i]=v;}
        int16_t input[23040];
        unsigned char native[22956];
        for(int i=0;i<n*channels;i++) {
            seed=1664525u*seed+1013904223u;
            input[i]=trial==5||trial==6?0:(int)(seed>>16)-32768;
        }
        int native_len=opus_encode(e,input,n,native,sizeof(native));
        uint32_t native_range;
        opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&native_range));
        if(native_len==len&&native_range==rng&&memcmp(native,packet,len)==0) exact++;
#ifdef ENABLE_QEXT
        else {fprintf(stderr,"encode id=%d trial=%d size=%d/%d range=%u/%u\n",id,trial,native_len,len,native_range,rng);return 7;}
#endif
        trial++;
        int r=opus_decode_float(d,packet,len,pcm,n,0);uint32_t actual;
        opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&actual));
        if(r!=n||actual!=rng){fprintf(stderr,"decode id=%d frame=%d got=%d range=%" PRIu32 "/%" PRIu32 "\n",id,decoded,r,actual,rng);return 2;}
        int end=0;
        r=opus_dred_parse(dd,dred,packet,len,rate*104/100,rate,&end,0);
        int want=count*rate/25-offset*rate/400;if(want<0)want=0;
        int endwant=-offset*rate/400;if(endwant<0)endwant=0;
        if(r!=want||(count&&end!=endwant)){fprintf(stderr,"dred id=%d frame=%d offset=%d count=%d samples=%d/%d end=%d/%d\n",id,decoded,offset,count,r,want,end,endwant);return 3;}
        if(count)extensions++;
        const unsigned char *pad=NULL;
        opus_int32 padlen=0,ext_count=96;
        opus_int16 sizes[48];
        opus_extension_data ext[96];
        int frames=opus_packet_parse_impl(packet,len,0,NULL,NULL,sizes,NULL,NULL,&pad,&padlen);
        if(frames<1||opus_packet_extensions_parse(pad,padlen,ext,&ext_count,frames)<0)return 5;
        int ext_q=0;
        for(int i=0;i<ext_count;i++)if(ext[i].id==124)ext_q++;
        if(ext_q!=expected_qext)return 6;
        qext+=ext_q;
        if(ext_q&&count)both++;
        decoded++;
    }
    if(d)opus_decoder_destroy(d);
    opus_dred_free(dred);opus_dred_decoder_destroy(dd);
    printf("%d Opus packets decoded with exact range; %d DRED payloads parsed by native\n",decoded,extensions);
    if(e)opus_encoder_destroy(e);
#ifdef ENABLE_QEXT
    printf("%d exact encoder packets, %d QEXT extensions, %d packets with both features\n",exact,qext,both);
    return decoded!=1152||exact!=decoded||extensions==0||qext==0||both==0;
#else
    printf("%d exact encoder packets, %d mismatches\n",exact,decoded-exact);
    return decoded!=2880||extensions==0||qext!=0||exact!=decoded;
#endif
}
