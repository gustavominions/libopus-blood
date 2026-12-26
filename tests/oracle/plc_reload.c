#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_private.h"

int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *fp=fopen(argv[1],"rb");
    if(!fp||fseek(fp,0,SEEK_END))return 2;
    long size=ftell(fp);if(size<=0||size>2147483647L)return 2;
    rewind(fp);
    unsigned char *weights=malloc((size_t)size);
    if(!weights||fread(weights,1,(size_t)size,fp)!=(size_t)size)return 2;
    fclose(fp);
    const int rates[]={16000,48000};
    int id=0;
    for(int ri=0;ri<2;ri++)for(int ch=1;ch<=2;ch++)for(int mode=0;mode<3;mode++)for(int complexity=0;complexity<=9;complexity+=9){
        if(ri==0&&mode==1)continue;
        int rate=rates[ri],n=rate/50,err;
        OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err);
        OpusDecoder *d=opus_decoder_create(rate,ch,&err);
        if(!e||!d||err||opus_decoder_ctl(d,OPUS_SET_DNN_BLOB(weights,(int)size))||opus_decoder_ctl(d,OPUS_SET_COMPLEXITY(complexity)))return 3;
        opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(MODE_SILK_ONLY+mode));
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(mode==0?OPUS_BANDWIDTH_WIDEBAND:OPUS_BANDWIDTH_FULLBAND));
        opus_encoder_ctl(e,OPUS_SET_BITRATE((mode==0?24000:64000)*ch));
        uint32_t seed=0x781a293eu+(uint32_t)++id;
        for(int t=0;t<24;t++){
            if(t==7||t==13||t==17){if(opus_decoder_ctl(d,OPUS_SET_DNN_BLOB(weights,(int)size)))return 4;}
            opus_int16 pcm[1920],out[1920];
            unsigned char packet[1276];
            for(int i=0;i<n*ch;i++){seed=1664525u*seed+1013904223u;pcm[i]=(int16_t)(seed>>16)/3;}
            int bytes=opus_encode(e,pcm,n,packet,sizeof(packet));
            if(bytes<1)return 5;
            int lost=(t>=6&&t<9)||(t>=14&&t<18);
            int got=opus_decode(d,lost?NULL:packet,lost?0:bytes,out,n,0);
            if(got!=n)return 6;
            uint32_t range;opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            uint32_t header[]={id,rate,ch,n,complexity,t,lost?0:bytes,range};
            if(fwrite(header,4,8,stdout)!=8)return 7;
            if(!lost&&fwrite(packet,1,(size_t)bytes,stdout)!=(size_t)bytes)return 7;
            if(fwrite(out,2,(size_t)(n*ch),stdout)!=(size_t)(n*ch))return 7;
        }
        opus_encoder_destroy(e);
        opus_decoder_destroy(d);
    }
    free(weights);
    return 0;
}
