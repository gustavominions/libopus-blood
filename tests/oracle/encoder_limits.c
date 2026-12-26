#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "opus.h"
int main(void){
    uint32_t seed=0x31e4a85f,rng;
    int rate,ch,app,units,cap,mode,used,count=0,accept=0,diff=0,invalid=0,exact=0,errors=0;
    char hex[2553];
    int16_t pcm[23040],decoded[23040];
    unsigned char out[1277],blood[1276];
    OpusEncoder *e=NULL;OpusDecoder *d=NULL;
    int oldr=0,oldc=0,olda=0;
    while(scanf("%d %d %d %d %d %d %d %u %2552s",&rate,&ch,&app,&units,&cap,&mode,&used,&rng,hex)==9){
        int n=rate*units/400,err;
        if(rate!=oldr||ch!=oldc||app!=olda){
            if(e)opus_encoder_destroy(e);if(d)opus_decoder_destroy(d);
            e=opus_encoder_create(rate,ch,app,&err);if(!e||err)return 2;
            d=opus_decoder_create(rate,ch,&err);if(!d||err)return 2;
            oldr=rate;oldc=ch;olda=app;
        }
        opus_encoder_ctl(e,OPUS_RESET_STATE);
        opus_encoder_ctl(e,OPUS_SET_BITRATE((mode==0?500:mode==1?64000:mode==2?6000:128000)*ch));
        opus_encoder_ctl(e,OPUS_SET_VBR(mode==1||mode==2));
        opus_encoder_ctl(e,OPUS_SET_COMPLEXITY(mode>=2?9:0));
        for(int i=0;i<n*ch;i++){seed=seed*1664525u+1013904223u;pcm[i]=(int)(seed>>16)-32768;}
        memset(out,0xdd,sizeof(out));
        int len=opus_encode(e,pcm,n,out,cap);
        for(int i=cap;i<1277;i++)if(out[i]!=0xdd)return 4;
        if((len>0)!=(used>0)){
            if(diff<50)printf("accept %d %d %d %d %d %d %d/%d\n",rate,ch,app,units,cap,mode,len,used);
            diff++;
        }
        if(len<0&&used<0&&len!=used){
            if(errors<50)printf("error %d %d %d %d %d %d %d/%d\n",rate,ch,app,units,cap,mode,len,used);
            errors++;
        }
        if(used>0){
            if(used>cap||strlen(hex)!=2*used)return 4;
            for(int i=0;i<used;i++){unsigned byte;if(sscanf(hex+2*i,"%2x",&byte)!=1)return 4;blood[i]=byte;}
            opus_decoder_ctl(d,OPUS_RESET_STATE);
            int got=opus_decode(d,blood,used,decoded,n,0);
            uint32_t r;opus_decoder_ctl(d,OPUS_GET_FINAL_RANGE(&r));
            if(got!=n||r!=rng){if(invalid<50)printf("decode %d %d %d %d %d %d %d/%d %u/%u\n",rate,ch,app,units,cap,mode,got,n,r,rng);invalid++;}
            if(len==used&&!memcmp(out,blood,used))exact++;
            accept++;
        }
        count++;
    }
    printf("%d cases %d accepted %d disagreement %d invalid %d exact, %d error code mismatches\n",count,accept,diff,invalid,exact,errors);
    if(e)opus_encoder_destroy(e);if(d)opus_decoder_destroy(d);
#ifdef ORACLE_RATE96
    if(count!=6720||accept!=4432)return 5;
#else
    if(count!=33600||accept!=22160)return 5;
#endif
    if(exact!=accept)return 6;
    return diff!=0||invalid!=0||errors!=0;
}
