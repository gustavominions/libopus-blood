#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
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
#ifdef SOURCE96
    OpusEncoder *enc=NULL;
    uint32_t seed=0x6d289a33;
    int bitrates[]={128000,256000,512000,750000};
    unsigned exact=0,ranges=0,sizes=0;
#endif
    unsigned id,last=0,rate,ch,n,range,ext,total=0,exts=0,max_packet=0;
    char hex[45913];
    unsigned char buf[22956];
    float pcm[PCM_SAMPLES];
    while(scanf("%u %u %u %u %u %u %45912s",&id,&rate,&ch,&n,&range,&ext,hex)==7) {
        int err;
        if(id!=last) {
            if(dec)opus_decoder_destroy(dec);
            dec=opus_decoder_create(rate,ch,&err);
            if(!dec||err)return 1;
#ifdef SOURCE96
            if(enc)opus_encoder_destroy(enc);
            enc=opus_encoder_create(rate,ch,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
            if(!enc||err)return 1;
            opus_encoder_ctl(enc,OPUS_SET_QEXT(1));
            opus_encoder_ctl(enc,OPUS_SET_BITRATE(bitrates[(id-1)%4]*ch));
            opus_encoder_ctl(enc,OPUS_SET_VBR((id-1)/4%2));
            opus_encoder_ctl(enc,OPUS_SET_VBR_CONSTRAINT(0));
            opus_encoder_ctl(enc,OPUS_SET_BANDWIDTH(OPUS_BANDWIDTH_FULLBAND));
            opus_encoder_ctl(enc,OPUS_SET_COMPLEXITY(5));
#endif
            last=id;
        }
        unsigned len=strlen(hex)/2;
        for(unsigned j=0;j<len;++j) {
            unsigned v;
            if(sscanf(hex+2*j,"%2x",&v)!=1)return 2;
            buf[j]=v;
        }
        uint32_t actual;
        int got=opus_decode_float(dec,buf,len,pcm,n,0);
        opus_decoder_ctl(dec,OPUS_GET_FINAL_RANGE(&actual));
        if(got!=(int)n||actual!=range) {
            fprintf(stderr,"id=%u rate=%u ch=%u n=%u got=%d range=%u/%u ext=%u len=%u\n",id,rate,ch,n,got,actual,range,ext,len);
            return 3;
        }
        for(unsigned i=0;i<n*ch;++i)if(!isfinite(pcm[i]))return 4;
#ifdef SOURCE96
        for(unsigned i=0;i<n*ch;++i) {
            seed=seed*1664525u+1013904223u;
            pcm[i]=((int32_t)(seed>>16)-32768)/65536.f;
            if(total%4==2&&i<n*ch/2)pcm[i]*=0.001f;
        }
        unsigned char reference[22956];
        int nref=opus_encode_float(enc,pcm,n,reference,sizeof(reference));
        if(nref<=0)return 5;
        uint32_t ref_range;
        opus_encoder_ctl(enc,OPUS_GET_FINAL_RANGE(&ref_range));
        if(nref==(int)len) {
            ++sizes;
            if(!memcmp(reference,buf,len))++exact;
        }
        if(ref_range==range)++ranges;
#endif
        ++total;exts+=ext;if(len>max_packet)max_packet=len;
    }
    if(dec)opus_decoder_destroy(dec);
    printf("%u packets %u qext extensions max packet %u\n",total,exts,max_packet);
#ifdef SOURCE96
    if(enc)opus_encoder_destroy(enc);
    printf("native encode comparison: %u exact packets, %u equal ranges, %u equal sizes\n",exact,ranges,sizes);
    if(exact!=total)return 6;
#endif
    return total!=EXPECTED_PACKETS||exts==0;
}
