#include <stdint.h>
#include <stdio.h>
#include "opus_multistream.h"

int main(void)
{
    uint32_t seed=0x72fb1695;
    const unsigned char input_mapping[]={0,1,2};
    const unsigned char output_mapping[]={2,1,0,0,255};
    int id=0;
    for(int rate=48000;rate<=96000;rate*=2)
    for(int frames=1;frames<=6;frames+=(frames==1?1:2))
    for(int vbr=0;vbr<=1;vbr++){
        int err,n=rate*frames/50,out=96000*frames/50;
        OpusMSEncoder *e=opus_multistream_encoder_create(rate,3,2,1,input_mapping,OPUS_APPLICATION_RESTRICTED_LOWDELAY,&err);
        OpusMSDecoder *d=opus_multistream_decoder_create(96000,5,2,1,output_mapping,&err);
        if(!e||!d||err)return 1;
        if(opus_multistream_encoder_ctl(e,OPUS_SET_QEXT(1))!=OPUS_OK)return 2;
        opus_multistream_encoder_ctl(e,OPUS_SET_BITRATE(768000));
        opus_multistream_encoder_ctl(e,OPUS_SET_VBR(vbr));
        opus_multistream_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        id++;
        for(int t=0;t<6;t++){
#ifdef ENABLE_RES24
            int32_t pcm[34560],decoded[57600];
#else
            int16_t pcm[34560],decoded16[57600];
            int32_t decoded[57600];
#endif
            unsigned char packet[46000];
            for(int i=0;i<n*3;i++){
                seed=1664525u*seed+1013904223u;
                #ifdef ENABLE_RES24
                pcm[i]=((int32_t)(seed>>8)-8388608)/2;
#else
                pcm[i]=((int)(seed>>16)-32768)/2;
#endif
            }
            #ifdef ENABLE_RES24
            int len=opus_multistream_encode24(e,pcm,n,packet,sizeof(packet));
#else
            int len=opus_multistream_encode(e,pcm,n,packet,sizeof(packet));
#endif
            if(len<=0)return 3;
            if(t==3||t==4)len=0;
            #ifdef ENABLE_RES24
            int got=opus_multistream_decode24(d,len?packet:NULL,len,decoded,out,0);
#else
            int got=opus_multistream_decode(d,len?packet:NULL,len,decoded16,out,0);
            for(int i=0;i<out*5;i++)decoded[i]=(int32_t)decoded16[i]*256;
#endif
            if(got!=out)return 4;
            uint32_t range;
            opus_multistream_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            uint32_t header[]={id,rate,out,len,range};
            fwrite(header,4,5,stdout);
            fwrite(packet,1,len,stdout);
            fwrite(decoded,sizeof(int32_t),out*5,stdout);
        }
        opus_multistream_encoder_destroy(e);
        opus_multistream_decoder_destroy(d);
    }
    return 0;
}
