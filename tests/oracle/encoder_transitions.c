#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "opus.h"
int main(void){
    uint32_t seed=0x519326df,rng;
    int rate,ch,app,units,f,used,count=0,accept=0,diff=0,invalid=0,exact=0,mismatch=0;
    char hex[15313];
    int16_t pcm[23040],decoded[23040];
    unsigned char out[7657],blood[7656];
    OpusEncoder *e=NULL;OpusDecoder *d=NULL;
    while(scanf("%d %d %d %d %d %d %u %15312s",&rate,&ch,&app,&f,&units,&used,&rng,hex)==8){
        int n=rate*units/400,err,mode=f/4%8;
        int bitrates[]={6000,12000,24000,64000,128000,500,96000,16000};
        if(f==0){
            if(e)opus_encoder_destroy(e);if(d)opus_decoder_destroy(d);
            e=opus_encoder_create(rate,ch,app,&err);if(!e||err)return 2;
            d=opus_decoder_create(rate,ch,&err);if(!d||err)return 2;
        }
        opus_encoder_ctl(e,OPUS_SET_BITRATE(bitrates[mode]*ch));
        opus_encoder_ctl(e,OPUS_SET_VBR(f/3%2==0));
        opus_encoder_ctl(e,OPUS_SET_VBR_CONSTRAINT(mode%2==0));
        opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(f/8%11));
        opus_encoder_ctl(e,OPUS_SET_FORCE_CHANNELS(ch==2&&mode%3==0?1:OPUS_AUTO));
        opus_encoder_ctl(e,OPUS_SET_SIGNAL(mode%3==0?OPUS_SIGNAL_VOICE:mode%3==1?OPUS_SIGNAL_MUSIC:OPUS_AUTO));
        opus_encoder_ctl(e,OPUS_SET_BANDWIDTH(mode%4==0?OPUS_BANDWIDTH_NARROWBAND:mode%4==1?OPUS_BANDWIDTH_WIDEBAND:OPUS_AUTO));
        opus_encoder_ctl(e,OPUS_SET_DTX(mode==5||mode==7));
        opus_encoder_ctl(e,OPUS_SET_INBAND_FEC(mode==0||mode==7));
        opus_encoder_ctl(e,OPUS_SET_PACKET_LOSS_PERC(mode==0||mode==7?20:0));
        for(int i=0;i<n*ch;i++){seed=seed*1664525u+1013904223u;pcm[i]=f%23>=18?0:((int)(seed>>16)-32768)>>(f%6);}
        memset(out,0xdd,sizeof(out));
        int len=opus_encode(e,pcm,n,out,7656);
        if((len>0)!=(used>0)){
            if(diff<50)printf("accept %d %d %d %d %d %d/%d\n",rate,ch,app,f,units,len,used);
            diff++;
        }
        if(used>0){
            if(used>7656||strlen(hex)!=2*used)return 4;
            for(int i=0;i<used;i++){unsigned byte;if(sscanf(hex+2*i,"%2x",&byte)!=1)return 4;blood[i]=byte;}
            int got=opus_decode(d,blood,used,decoded,n,0);
            uint32_t r;opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&r));
            if(got!=n||r!=rng){if(invalid<50)printf("decode %d %d %d %d %d %d/%d %u/%u\n",rate,ch,app,f,units,got,n,r,rng);invalid++;}
            if(len==used&&!memcmp(out,blood,used))exact++;
            else {if(mismatch<80)printf("diff %d %d %d %d %d %d/%d toc=%u/%u\n",rate,ch,app,f,units,len,used,out[0],blood[0]);mismatch++;}
            accept++;
        }
        count++;
    }
    printf("%d cases %d accepted %d disagreement %d invalid %d exact\n",count,accept,diff,invalid,exact);
    if(e)opus_encoder_destroy(e);if(d)opus_decoder_destroy(d);
#ifdef ORACLE_RATE96
    if(count!=1280||accept!=count)return 5;
#else
    if(count!=6400||accept!=count)return 5;
#endif
#ifdef FIXED_POINT
    if(exact!=count)return 6;
#elif defined(ORACLE_RATE96)
    if(exact<1278)return 6;
#else
    if(exact<6385)return 6;
#endif
    return diff!=0||invalid!=0;
}
