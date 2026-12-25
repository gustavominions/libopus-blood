#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "opus_multistream.h"
#include "opus_projection.h"

int main(void)
{
    OpusMSDecoder *d=NULL;
    OpusProjectionDecoder *p=NULL;
    unsigned id,last=0,family,ch,n,range,total=0,projection=0;
    char *hex=malloc(2*22956*9+1);
    unsigned char *packet=malloc(22956*9);
    opus_int16 *pcm=malloc(11520*9*sizeof(*pcm));
    if(!hex||!packet||!pcm) return 1;
    while(scanf("%u %u %u %u %u %413208s",&id,&family,&ch,&n,&range,hex)==6) {
        if(id!=last) {
            int err,streams,coupled;
            unsigned char mapping[255],matrix[65004];
            if(d) opus_multistream_decoder_destroy(d);
            if(p) opus_projection_decoder_destroy(p);
            d=NULL;p=NULL;
            if(family==3) {
                int size;
                OpusProjectionEncoder *e=opus_projection_ambisonics_encoder_create(96000,ch,3,&streams,&coupled,OPUS_APPLICATION_AUDIO,&err);
                if(!e||err||opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX_SIZE(&size))||
                   opus_projection_encoder_ctl(e,OPUS_PROJECTION_GET_DEMIXING_MATRIX(matrix,size))) return 2;
                p=opus_projection_decoder_create(96000,ch,streams,coupled,matrix,size,&err);
                opus_projection_encoder_destroy(e);
                if(!p||err) return 3;
            } else {
                OpusMSEncoder *e=opus_multistream_surround_encoder_create(96000,ch,family,&streams,&coupled,mapping,OPUS_APPLICATION_AUDIO,&err);
                if(!e||err) return 4;
                opus_multistream_encoder_destroy(e);
                d=opus_multistream_decoder_create(96000,ch,streams,coupled,mapping,&err);
                if(!d||err) return 5;
            }
            last=id;
        }
        unsigned len=strlen(hex)/2;
        for(unsigned j=0;j<len;j++) {
            unsigned v;
            if(sscanf(hex+2*j,"%2x",&v)!=1) return 6;
            packet[j]=v;
        }
        uint32_t actual;
        int got;
        if(p) {
            got=opus_projection_decode(p,packet,len,pcm,n,0);
            opus_projection_decoder_ctl(p,OPUS_GET_FINAL_RANGE(&actual));
            projection++;
        } else {
            got=opus_multistream_decode(d,packet,len,pcm,n,0);
            opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&actual));
        }
        if(got!=(int)n||actual!=range) {
            fprintf(stderr,"case %u family %u ch %u n %u got %d range %u/%u len %u\n",id,family,ch,n,got,actual,range,len);
            return 7;
        }
        total++;
    }
    if(d) opus_multistream_decoder_destroy(d);
    if(p) opus_projection_decoder_destroy(p);
    free(hex);free(packet);free(pcm);
    printf("%u multistream and %u projection packets match native duration and range\n",total-projection,projection);
    return total!=600||projection!=180;
}
