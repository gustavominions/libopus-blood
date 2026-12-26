#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opus.h"
#include "opus_private.h"
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *file=fopen(argv[1],"rb");
    if(!file)return 2;
    fseek(file,0,SEEK_END);long size=ftell(file);rewind(file);
    unsigned char *weights=malloc(size);
    if(!weights||fread(weights,1,size,file)!=(size_t)size)return 3;
    fclose(file);
    uint32_t seed=0x7319bafe,id=0;
    int rates[]={16000,24000,48000};
    for(int ri=0;ri<3;ri++){
    int rate=rates[ri];
    for(int ch=1;ch<=2;ch++)
    for(int complexity=3;complexity<=7;complexity++)
    for(int variant=0;variant<2;variant++){
        int mode=0;

        int err,n=rate/(variant==0?50:100);
        OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err);
        OpusDecoder *d=opus_decoder_create(rate,ch,&err);
        if(!e||!d||err||opus_decoder_ctl(d,OPUS_SET_DNN_BLOB(weights,size))||
           opus_decoder_ctl(d,OPUS_SET_COMPLEXITY(complexity)))return 4;
        opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(MODE_SILK_ONLY+mode));
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(mode?OPUS_BANDWIDTH_FULLBAND:OPUS_BANDWIDTH_WIDEBAND));
        opus_encoder_ctl(e,OPUS_SET_BITRATE(ch*(mode?48000:24000)));
        opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(1));
        opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(15));
        id++;
        for(int t=0;t<48;t++){
            int enabled=t<12||t>=24;
            opus_decoder_ctl(d,OPUS_SET_OSCE_BWE(enabled));
            mode=(t>=33&&t<40&&rate>=24000)?1:(t>=41&&t<44)?2:0;
            opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(MODE_SILK_ONLY+mode));
            opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(t>=44?OPUS_BANDWIDTH_NARROWBAND:mode?OPUS_BANDWIDTH_FULLBAND:OPUS_BANDWIDTH_WIDEBAND));
            opus_encoder_ctl(e,OPUS_SET_BITRATE(ch*(mode==2?128000:mode?48000:24000)));
            if(t==16||t==36){if(opus_decoder_ctl(d,OPUS_SET_DNN_BLOB(weights,size)))return 7;}
            if(t==32)opus_decoder_ctl(d,OPUS_RESET_STATE);
            opus_int16 pcm[1920],out[1920];
            unsigned char packet[1276];
            int v=0;
            for(int i=0;i<n*ch;i++){
                seed=1664525u*seed+1013904223u;
                v=(3*v+((int)(seed>>16)-32768))/4;
                pcm[i]=t%11==0?0:v;
            }
            int len=opus_encode(e,pcm,n,packet,sizeof(packet));
            if(len<=0)return 5;
            int lost=t==19||t==20||t==37;
            int fec=t==27;
            int got=opus_decode(d,lost?NULL:packet,lost?0:len,out,n,fec);
            if(got!=n)return 6;
            uint32_t range;
            opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            uint32_t header[]={id,rate,ch,complexity,n,lost?0:len,range,fec,enabled};
            fwrite(header,4,9,stdout);
            if(!lost)fwrite(packet,1,len,stdout);
            fwrite(out,2,n*ch,stdout);
        }
        opus_encoder_destroy(e);opus_decoder_destroy(d);
    }
    }
    free(weights);
    return 0;
}
