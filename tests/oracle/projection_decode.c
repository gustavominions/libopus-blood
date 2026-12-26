#include <stdio.h>
#include <stdlib.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "opus_projection.h"

static int unhex(const char *hex, unsigned char *bytes)
{
    int n=strlen(hex)/2;
    for(int i=0;i<n;i++) { unsigned v; if(sscanf(hex+2*i,"%2x",&v)!=1) abort(); bytes[i]=v; }
    return n;
}

int main(int argc,char **argv)
{
    unsigned id, range;
    int rate,ch,streams,coupled,err,count=0;
    char hex[130009];
    unsigned char bytes[65004], matrix[65004];
    opus_int16 pcm[960*171];
    while(scanf("%u %d %d %d %d %130008s",&id,&rate,&ch,&streams,&coupled,hex)==6) {
        int n=unhex(hex,bytes), ns,nc, size,gain;
        OpusProjectionEncoder *e=opus_projection_ambisonics_encoder_create(rate,ch,3,&ns,&nc,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
        if(err||!e||ns!=streams||nc!=coupled) return 1;
        if(opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX_SIZE(&size))||
           opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX_GAIN(&gain))||
           gain||size!=n||opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX(matrix,size))||
           memcmp(matrix,bytes,n)) { fprintf(stderr,"matrix mismatch case %u\n",id); return 2; }
        OpusProjectionDecoder *d=opus_projection_decoder_create(rate,ch,streams,coupled,matrix,n,&err);
        if(err||!d) return 3;
        for(int f=0;f<3;f++) {
            if(scanf("%u %130008s",&range,hex)!=2)return 4;
            int len=unhex(hex,bytes);
            int duration=opus_projection_decode(d,bytes,len,pcm,rate/50,0);
            opus_uint32 got;
#ifdef ORACLE_VBR
            int bad_length=len<=0;
#else
            int bad_length=len!=ch*80;
#endif
            if(opus_projection_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&got))||duration!=rate/50||got!=range||bad_length) {
                fprintf(stderr,"case %u rate %d ch %d frame %d duration %d/%d range %u/%u len %d/%d\n",id,rate,ch,f,duration,rate/50,got,range,len,ch*80);
                return 5;
            }
        }
        count++;
        opus_projection_encoder_destroy(e);
        opus_projection_decoder_destroy(d);
    }
#ifdef ORACLE_VBR
    printf("%d projection configurations, %d packets: native matrices, duration and range match\n",count,count*3);
#else
    printf("%d projection configurations, %d packets: native matrices, duration, range and CBR match\n",count,count*3);
#endif
    return count!=(argc>1?atoi(argv[1]):50);
}
