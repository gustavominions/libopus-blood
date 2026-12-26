#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"

#ifdef SOURCE96
#define PCM_SAMPLES 23040
#define EXPECTED_PACKETS 576
#else
#define PCM_SAMPLES 11520
#define EXPECTED_PACKETS 2240
#endif

int main(void)
{
    OpusDecoder *dec=NULL;
    OpusEncoder *enc=NULL;
    uint32_t seed=0x6d289a33;
    unsigned exact=0,ranges=0,sizes=0;
    int bitrates[]={128000,256000,512000,750000};
    unsigned id,last=0,rate,ch,n,range,ext,total=0,exts=0,max_packet=0;
    unsigned long long expected;
    char hex[45913];
    unsigned char buf[22956];
#ifdef ENABLE_RES24
    int32_t pcm[PCM_SAMPLES];
#else
    int16_t pcm[PCM_SAMPLES];
#endif
    while(scanf("%u %u %u %u %u %u %llu %45912s",&id,&rate,&ch,&n,&range,&ext,&expected,hex)==8) {
        int err;
        if(id!=last) {
            if(dec)opus_decoder_destroy(dec);
            dec=opus_decoder_create(rate,ch,&err);
            if(!dec||err)return 1;
            if(enc)opus_encoder_destroy(enc);
            enc=opus_encoder_create(rate,ch,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
            if(!enc||err)return 1;
            opus_encoder_ctl(enc,OPUS_SET_QEXT(1));
            opus_encoder_ctl(enc,OPUS_SET_BITRATE(bitrates[(id-1)%4]*ch));
            opus_encoder_ctl(enc,OPUS_SET_VBR((id-1)/4%2));
            opus_encoder_ctl(enc,OPUS_SET_VBR_CONSTRAINT(0));
            opus_encoder_ctl(enc,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND));
            opus_encoder_ctl(enc,OPUS_SET_COMPLEXITY(5));
            last=id;
        }
        unsigned len=strlen(hex)/2;
        for(unsigned j=0;j<len;++j) {
            unsigned v;
            if(sscanf(hex+2*j,"%2x",&v)!=1)return 2;
            buf[j]=v;
        }
        uint32_t actual;
#ifdef ENABLE_RES24
        int got=opus_decode24(dec,buf,len,pcm,n,0);
#else
        int got=opus_decode(dec,buf,len,pcm,n,0);
#endif
        opus_decoder_ctl(dec,OPUS_GET_FINAL_RANGE(&actual));
        if(got!=(int)n||actual!=range) {
            fprintf(stderr,"id=%u rate=%u ch=%u n=%u got=%d range=%u/%u ext=%u len=%u\n",id,rate,ch,n,got,actual,range,ext,len);
            return 3;
        }
        uint64_t h=UINT64_C(14695981039346656037);
        for(unsigned i=0;i<n*ch;++i) {
#ifdef ENABLE_RES24
            h=(h^(uint32_t)pcm[i])*UINT64_C(1099511628211);
#else
            h=(h^(uint32_t)((int32_t)pcm[i]*256))*UINT64_C(1099511628211);
#endif
        }
        if(h!=(uint64_t)expected) {
            fprintf(stderr,"pcm id=%u packet=%u rate=%u ch=%u n=%u ext=%u\n",id,total,rate,ch,n,ext);
            return 4;
        }
        /* compare encoder choices independently of the decoding assertion. */
        for(unsigned i=0;i<n*ch;++i) {
            seed=seed*1664525u+1013904223u;
            int32_t v=((int32_t)(seed>>8)-8388608)/2;
            if(total%4==2&&i<n*ch/2)v/=1000;
#ifdef ENABLE_RES24
            pcm[i]=v;
#else
            pcm[i]=v>>8;
#endif
        }
        unsigned char reference[22956];
#ifdef ENABLE_RES24
        int nref=opus_encode24(enc,pcm,n,reference,sizeof(reference));
#else
        int nref=opus_encode(enc,pcm,n,reference,sizeof(reference));
#endif
        if(nref<=0)return 5;
        uint32_t ref_range;
        opus_encoder_ctl(enc,OPUS_GET_FINAL_RANGE(&ref_range));
        if(nref==(int)len) {
            ++sizes;
            if(!memcmp(reference,buf,len))++exact;
        }
        if(ref_range==range)++ranges;
        ++total;exts+=ext;if(len>max_packet)max_packet=len;
    }
    if(dec)opus_decoder_destroy(dec);
    if(enc)opus_encoder_destroy(enc);
    printf("%u fixed packets %u qext extensions max packet %u, pcm exact\n",total,exts,max_packet);
    printf("native encode comparison: %u exact packets, %u equal ranges, %u equal sizes\n",exact,ranges,sizes);
#ifdef SOURCE96
    if(exact!=total)return 6;
#endif
    return total!=EXPECTED_PACKETS||exts==0;
}
