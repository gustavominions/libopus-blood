#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_private.h"

int main(int argc,char **argv)
{
#ifdef USE_WEIGHTS_FILE
    if(argc!=2)return 7;
    FILE *fp=fopen(argv[1],"rb");if(!fp)return 7;
    if(fseek(fp,0,SEEK_END))return 7;
    long size=ftell(fp);if(size<=0||size>2147483647L)return 7;
    rewind(fp);
    unsigned char *weights=malloc((size_t)size);
    if(!weights||fread(weights,1,(size_t)size,fp)!=(size_t)size)return 7;
    fclose(fp);
#else
    (void)argc;(void)argv;
#endif
#ifdef ENABLE_QEXT
    const int rates[]={48000,96000};
#else
    const int rates[]={16000,48000};
#endif
    const int apps[]={OPUS_APPLICATION_VOIP,OPUS_APPLICATION_AUDIO,OPUS_APPLICATION_RESTRICTED_LOWDELAY};
    for(int r=0;r<2;r++)for(int a=0;a<3;a++)for(int ch=1;ch<=2;ch++)for(int vbr=0;vbr<2;vbr++){
        int rate=rates[r],n=rate/50,err;
        OpusEncoder *e=opus_encoder_create(rate,ch,apps[a],&err);
        if(!e||err)return 1;
#ifdef USE_WEIGHTS_FILE
        if(opus_encoder_ctl(e,OPUS_SET_DNN_BLOB(weights,(int)size)))return 7;
#endif
#ifdef ENABLE_QEXT
        opus_encoder_ctl(e,OPUS_SET_QEXT(1));
        opus_encoder_ctl(e,OPUS_SET_BITRATE(256000*ch));
#else
        opus_encoder_ctl(e,OPUS_SET_BITRATE(64000*ch));
#endif
        opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(9));
        opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(20));
        opus_encoder_ctl(e,OPUS_SET_VBR(vbr));
        opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        uint32_t seed=0x5924d7acu+r*1000+a*100+ch*10+vbr;
        int active=0;
        for(int t=0;t<22;t++){
            if(t==0||t==6||t==16){
                if(t==6)opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(0));
                opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(100));
            }
            if(t==9)opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(0));
            if(t==11)opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(104));
            if(t==14)opus_encoder_ctl(e,OPUS_RESET_STATE);
#ifdef USE_WEIGHTS_FILE
            if(t==6||t==14){if(opus_encoder_ctl(e,OPUS_SET_DNN_BLOB(weights,(int)size)))return 7;}
#endif
            if(t==19)opus_encoder_ctl(e,OPUS_SET_DRED_DURATION(8));
            int duration;
            if(opus_encoder_ctl(e,OPUS_GET_DRED_DURATION(&duration)))return 2;
            opus_int16 pcm[3840];unsigned char packet[3826];
            for(int i=0;i<n*ch;i++){seed=1664525u*seed+1013904223u;pcm[i]=((int)(seed>>16)-32768)>>3;}
            int bytes=opus_encode(e,pcm,n,packet,rate==96000?3826:1276);
            if(bytes<1)return 3;
            uint32_t range;opus_encoder_ctl(e,OPUS_GET_FINAL_RANGE(&range));
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<bytes;i++)h=(h^packet[i])*UINT64_C(1099511628211);
            const unsigned char *pad=NULL;
            opus_int32 padlen=0,num=96;
            opus_int16 sizes[48];opus_extension_data ext[96];
            int frames=opus_packet_parse_impl(packet,bytes,0,NULL,NULL,sizes,NULL,NULL,&pad,&padlen);
            if(frames<1||opus_packet_extensions_parse(pad,padlen,ext,&num,frames)<0)return 4;
            int has=0;
            for(int i=0;i<num;i++)if(ext[i].id==126)has++;
            if(has&&!duration)return 5;
            active+=has;
            printf("%d %d %d %d %d %d %d %d %" PRIu32 " %" PRIu64 "\n",rate,a,ch,vbr,t,duration,has,bytes,range,h);
        }
        if(!active)return 6;
        opus_encoder_destroy(e);
    }
#ifdef USE_WEIGHTS_FILE
    free(weights);
#endif
    return 0;
}
