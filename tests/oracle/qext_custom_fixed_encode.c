#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "opus.h"
#include "opus_custom.h"

int main(void)
{
    OpusCustomDecoder *dec=NULL;
    OpusCustomMode *mode=NULL;
    unsigned id,last=0,rate,ch,n,range,ext,total=0,exts=0,max_packet=0;
    char hex[45913];
    unsigned char buf[22956];
    unsigned long long expected;
#if defined(ORACLE_FLOAT)
    float pcm[11520];
#elif defined(ENABLE_RES24)
    int32_t pcm[11520];
#else
    int16_t pcm[11520];
#endif
    while(scanf("%u %u %u %u %u %u %llu %45912s",&id,&rate,&ch,&n,&range,&ext,&expected,hex)==8) {
        int err;
        if(id!=last) {
            if(dec)opus_custom_decoder_destroy(dec);
            if(mode)opus_custom_mode_destroy(mode);
            mode=opus_custom_mode_create(rate,n,&err);
            if(!mode||err)return 1;
            dec=opus_custom_decoder_create(mode,ch,&err);
            if(!dec||err)return 1;
            last=id;
        }
        unsigned len=strlen(hex)/2;
        for(unsigned j=0;j<len;++j) {
            unsigned v;
            if(sscanf(hex+2*j,"%2x",&v)!=1)return 2;
            buf[j]=v;
        }
        uint32_t actual;
        #if defined(ORACLE_FLOAT)
        int got=opus_custom_decode_float(dec,buf,len,pcm,n);
#elif defined(ENABLE_RES24)
        int got=opus_custom_decode24(dec,buf,len,pcm,n);
#else
        int got=opus_custom_decode(dec,buf,len,pcm,n);
#endif
        opus_custom_decoder_ctl(dec,OPUS_GET_FINAL_RANGE(&actual));
        if(got!=(int)n||actual!=range) {
            fprintf(stderr,"id=%u rate=%u ch=%u n=%u got=%d range=%u/%u ext=%u len=%u\n",id,rate,ch,n,got,actual,range,ext,len);
            return 3;
        }
        uint64_t h=UINT64_C(14695981039346656037);
        for(unsigned i=0;i<n*ch;++i) {
#if defined(ORACLE_FLOAT)
            uint32_t v;memcpy(&v,pcm+i,sizeof(v));
            h=(h^v)*UINT64_C(1099511628211);
#elif defined(ENABLE_RES24)
            h=(h^(uint32_t)pcm[i])*UINT64_C(1099511628211);
#else
            h=(h^(uint32_t)((int32_t)pcm[i]*256))*UINT64_C(1099511628211);
#endif
        }
        if(h!=(uint64_t)expected) {
            fprintf(stderr,"pcm id=%u packet=%u rate=%u ch=%u n=%u ext=%u\n",id,total,rate,ch,n,ext);
            return 4;
        }
        ++total;exts+=ext;if(len>max_packet)max_packet=len;
    }
    if(dec)opus_custom_decoder_destroy(dec);
    if(mode)opus_custom_mode_destroy(mode);
    printf("%u packets %u qext extensions max packet %u\n",total,exts,max_packet);
    return total!=4608||exts==0;
}
