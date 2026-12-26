#include <stdint.h>
#include <stdio.h>
#include "opus.h"
#include "opus_private.h"

int main(void)
{
    const int rates[]={8000,12000,16000,48000};
    int id=0;
    for(int ri=0;ri<4;ri++)for(int ch=1;ch<=2;ch++)for(int ms=10;ms<=20;ms+=10){
        int rate=rates[ri],n=rate*ms/1000,err,period=rate/125;
        OpusEncoder *e=opus_encoder_create(rate,ch,OPUS_APPLICATION_VOIP,&err);
        OpusDecoder *d=opus_decoder_create(rate,ch,&err);
        if(!e||!d||err)return 1;
        opus_encoder_ctl(e,OPUS_SET_FORCE_MODE(MODE_SILK_ONLY));
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(rate==8000?OPUS_BANDWIDTH_NARROWBAND:rate==12000?OPUS_BANDWIDTH_MEDIUMBAND:OPUS_BANDWIDTH_WIDEBAND));
        opus_encoder_ctl(e,OPUS_SET_BITRATE(24000*ch));
        opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(5));
        opus_encoder_ctl(e,OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
        opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(0));
        opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(1));
        opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(20));
        uint32_t seed=0x7de1b637u+(uint32_t)++id;
        for(int t=0;t<32;t++){
            opus_int16 pcm[1920],out[1920];
            unsigned char packet[1276];
            for(int i=0;i<n;i++){
                int phase=(t*n+i)%period,p=phase<period/2?phase:period-phase;
                int tri=48000*p/period-12000;
                for(int c=0;c<ch;c++){seed=1664525u*seed+1013904223u;pcm[i*ch+c]=tri+((int16_t)(seed>>16)>>6)/(c+1);}
            }
            int bytes=opus_encode(e,pcm,n,packet,sizeof(packet));
            if(bytes<1)return 2;
            int lost=(t>=6&&t<9)||(t>=17&&t<23);
            int fec=t==13||t==24;
            int got=opus_decode(d,lost?NULL:packet,lost?0:bytes,out,n,fec);
            if(got!=n)return 3;
            uint32_t range;opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&range));
            uint32_t header[]={id,rate,ch,n,t,lost?0:bytes,(uint32_t)fec,range};
            if(fwrite(header,4,8,stdout)!=8)return 4;
            if(!lost&&fwrite(packet,1,(size_t)bytes,stdout)!=(size_t)bytes)return 4;
            if(fwrite(out,2,(size_t)(n*ch),stdout)!=(size_t)(n*ch))return 4;
        }
        opus_encoder_destroy(e);opus_decoder_destroy(d);
    }
    return 0;
}
