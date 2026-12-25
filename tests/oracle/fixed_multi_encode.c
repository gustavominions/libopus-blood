#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus_multistream.h"
#include "opus_projection.h"
static uint32_t next(uint32_t *seed){return *seed=1664525u*(*seed)+1013904223u;}
static uint64_t digest(const unsigned char *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++)h=(h^x[i])*UINT64_C(1099511628211);
    return h;
}
#ifdef ORACLE_ANALYSIS
#define ORACLE_COMPLEXITY 10
#else
#define ORACLE_COMPLEXITY 9
#endif

int main(void)
{
    int rate,ch,family,ms,cbr,bps,trial,count=0,fail=0;
    uint32_t expected_range;
    uint64_t expected;
    OpusMSEncoder *e=NULL;OpusProjectionEncoder *p=NULL;
    while(scanf("%d %d %d %d %d %d %d %" SCNu32 " %" SCNu64,&rate,&ch,&family,&ms,&cbr,&bps,&trial,&expected_range,&expected)==9){
        uint32_t seed=0x78a5b431+trial;
        int len=ms==2?rate/400:rate*ms/1000,err,streams,coupled;
        unsigned char mapping[255];
        if(trial==0){
            if(e)opus_multistream_encoder_destroy(e);if(p)opus_projection_encoder_destroy(p);
            e=NULL;p=NULL;
            if(family==3){
                p=opus_projection_ambisonics_encoder_create(rate,ch,3,&streams,&coupled,OPUS_APPLICATION_AUDIO,&err);
                if(!p||err)return 3;
                opus_projection_encoder_ctl(p,OPUS_SET_VBR(!cbr));
                opus_projection_encoder_ctl(p,OPUS_SET_BITRATE(ch*bps));
                opus_projection_encoder_ctl(p,OPUS_SET_COMPLEXITY(ORACLE_COMPLEXITY));
            }else{
                if(family==99){
                    unsigned char m[]={2,1,0,0,255};
                    e=opus_multistream_encoder_create(rate,ch,2,1,m,OPUS_APPLICATION_AUDIO,&err);
                }else e=opus_multistream_surround_encoder_create(rate,ch,family,&streams,&coupled,mapping,OPUS_APPLICATION_AUDIO,&err);
                if(!e||err)return 4;
                opus_multistream_encoder_ctl(e,OPUS_SET_VBR(!cbr));
                opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(ch*bps));
                opus_multistream_encoder_ctl(e,OPUS_SET_COMPLEXITY(ORACLE_COMPLEXITY));
            }
        }
        int16_t *pcm=malloc(len*ch*sizeof(*pcm));
        unsigned char *bytes=malloc(65004);
        for(int i=0;i<len*ch;i++)pcm[i]=((int32_t)(next(&seed)&65535)-32768)>>(trial%7);
        #if defined(ORACLE_FLOAT)
        float *res=malloc(len*ch*sizeof(*res));
        for(int i=0;i<len*ch;i++)res[i]=((int32_t)pcm[i]*256+(i*137+trial*19)%256)/8388608.f;
        int n=p?opus_projection_encode_float(p,res,len,bytes,65004):opus_multistream_encode_float(e,res,len,bytes,65004);
        free(res);
#elif defined(ENABLE_RES24)&&!defined(ORACLE_INPUT16)
        int32_t *res=malloc(len*ch*sizeof(*res));
        for(int i=0;i<len*ch;i++)res[i]=(int32_t)pcm[i]*256+(i*137+trial*19)%256;
        int n=p?opus_projection_encode24(p,res,len,bytes,65004):opus_multistream_encode24(e,res,len,bytes,65004);
        free(res);
#else
        int n=p?opus_projection_encode(p,pcm,len,bytes,65004):opus_multistream_encode(e,pcm,len,bytes,65004);
#endif
        if(n<0)return 5;
        uint32_t range=0;
        if(p)opus_projection_encoder_ctl(p,OPUS_GET_FINAL_RANGE(&range));else opus_multistream_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
        uint64_t h=digest(bytes,n);
        h=(h^(uint32_t)n)*UINT64_C(1099511628211);
        if(h!=expected||range!=expected_range){
            if(fail<30)fprintf(stderr,"multi %d %d %d %d %d %d %d n=%d range=%u/%u %" PRIu64 "/%" PRIu64 "\n",rate,ch,family,ms,cbr,bps,trial,n,range,expected_range,h,expected);
            fail++;
        }
        free(pcm);free(bytes);count++;
    }
    if(e)opus_multistream_encoder_destroy(e);if(p)opus_projection_encoder_destroy(p);
    printf("%d fixed multistream/projection packets, %d mismatch\n",count,fail);
    return fail!=0||count==0;
}
