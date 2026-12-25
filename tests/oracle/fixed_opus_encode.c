#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "opus.h"
static uint32_t next(uint32_t *seed){return *seed=1664525u*(*seed)+1013904223u;}
static uint64_t digest(const int32_t *x,int n,uint64_t h)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}
int main(void)
{
    int rate,ch,app,units,bitrate,mode,trial,count=0,fail=0;
#ifdef ORACLE_LOOKAHEAD
    int fail_celt=0;
#endif
    uint64_t expected;
    OpusEncoder *st=NULL;
    while(scanf("%d %d %d %d %d %d %d %" SCNu64,&rate,&ch,&app,&units,&bitrate,&mode,&trial,&expected)==8) {
        uint32_t seed=0x78a5b431+trial;
        int frame=rate*units/400;
        int len=frame;
        if(mode==7)len+=trial%3==0?rate/25:trial%3==1?rate/50:0;
        if(trial==0){
            if(st)opus_encoder_destroy(st);
            int err=0;st=opus_encoder_create(rate,ch,app,&err);if(!st||err)return 3;
            opus_encoder_ctl(st,OPUS_SET_BITRATE(bitrate));
#ifdef ORACLE_QEXT
            opus_encoder_ctl(st,OPUS_SET_QEXT(1));
#endif
#ifdef ORACLE_ANALYSIS
            opus_encoder_ctl(st,OPUS_SET_COMPLEXITY(10));
#else
            opus_encoder_ctl(st,OPUS_SET_COMPLEXITY(mode%2?9:0));
#endif
            opus_encoder_ctl(st,OPUS_SET_SIGNAL(mode%3==0?OPUS_SIGNAL_VOICE:mode%3==1?OPUS_SIGNAL_MUSIC:OPUS_AUTO));
            opus_encoder_ctl(st,OPUS_SET_VBR(mode%2==0));opus_encoder_ctl(st,OPUS_SET_VBR_CONSTRAINT(mode%3!=0));
            opus_encoder_ctl(st,OPUS_SET_INBAND_FEC(mode%4==3));opus_encoder_ctl(st,OPUS_SET_PACKET_LOSS_PERC(mode%4==3?15:0));
        }
        if(mode>=4&&mode<=5){
            int variation=trial/4%4;
            opus_encoder_ctl(st,OPUS_SET_BITRATE(variation==0?12000*ch:variation==1?36000*ch:variation==2?96000*ch:18000*ch));
            opus_encoder_ctl(st,OPUS_SET_SIGNAL(variation==2?OPUS_SIGNAL_MUSIC:OPUS_SIGNAL_VOICE));
            opus_encoder_ctl(st,OPUS_SET_BANDWIDTH(variation==0?OPUS_BANDWIDTH_NARROWBAND:variation==1?OPUS_BANDWIDTH_WIDEBAND:OPUS_AUTO));
            opus_encoder_ctl(st,OPUS_SET_FORCE_CHANNELS(ch==2&&variation==0?1:OPUS_AUTO));
            opus_encoder_ctl(st,OPUS_SET_DTX(mode==5));
            opus_encoder_ctl(st,OPUS_SET_INBAND_FEC(variation==0));
            opus_encoder_ctl(st,OPUS_SET_PACKET_LOSS_PERC(variation==0?15:0));
        }
        if(mode==7&&trial==0){
            int duration=units==1?5001:units==4?5003:units==8?5004:units==16?5005:5009;
            opus_encoder_ctl(st,OPUS_SET_EXPERT_FRAME_DURATION(duration));
            opus_encoder_ctl(st,OPUS_SET_SIGNAL(OPUS_AUTO));
            opus_encoder_ctl(st,OPUS_SET_VBR(1));
            opus_encoder_ctl(st,OPUS_SET_VBR_CONSTRAINT(1));
            opus_encoder_ctl(st,OPUS_SET_INBAND_FEC(0));
            opus_encoder_ctl(st,OPUS_SET_PACKET_LOSS_PERC(0));
        }
        if(mode==6){opus_encoder_ctl(st,OPUS_SET_DTX(1));opus_encoder_ctl(st,OPUS_SET_SIGNAL(OPUS_SIGNAL_MUSIC));}
        int16_t pcm[23040];
        int period=rate/500*ch;
        for(int i=0;i<len*ch;i++){
            if(mode==7){uint32_t q=(uint32_t)(trial*frame*ch+i)*1664525u+1013904223u;pcm[i]=((int)(q>>16)-32768)/4;continue;}
            int v=((int32_t)(next(&seed)&65535)-32768)>>(trial%7);
            if(i>=period && trial%4!=0)v=(v>>3)+(pcm[i-period]-(pcm[i-period]>>3));
            pcm[i]=(mode==5&&trial>=8&&trial<24)?0:mode==6&&trial>=4&&trial<84?(trial<44?v>>11:0):v;
        }
        unsigned char bytes[22956]={0};
#ifdef ORACLE_FLOAT
        float input[23040];
        for(int i=0;i<len*ch;i++)input[i]=((int32_t)pcm[i]*256+(pcm[i]==0?0:(i*137+trial*19)%256))/8388608.f;
        #ifdef ORACLE_HEADROOM
        for(int i=0;i<len*ch;i++)input[i]*=trial==0?1.5f:trial==1?5.f:12.f;
#endif
        int n=opus_encode_float(st,input,len,bytes,sizeof(bytes));
#elif defined(ENABLE_RES24)
        int32_t input[23040];
        for(int i=0;i<len*ch;i++)input[i]=(int32_t)pcm[i]*256+(pcm[i]==0?0:(i*137+trial*19)%256);
        int n=opus_encode24(st,input,len,bytes,sizeof(bytes));
#else
        int n=opus_encode(st,pcm,len,bytes,sizeof(bytes));
#endif
        if(n<0){fprintf(stderr,"encode rc=%d\n",n);return 4;}
        uint32_t range=0;opus_encoder_ctl(st,OPUS_GET_FINAL_RANGE(&range));
        int32_t v[22956];uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<n;i++)v[i]=bytes[i];h=digest(v,n,h);
        int32_t end[]={n,(int32_t)range,bytes[0]};h=digest(end,3,h);
        if(h!=expected){if(fail<40)fprintf(stderr,"opus %d %d %d %d %d %d %d n=%d range=%u toc=%u %" PRIu64 "/%" PRIu64 "\n",rate,ch,app,units,bitrate,mode,trial,n,range,bytes[0],h,expected);fail++;}
#ifdef ORACLE_LOOKAHEAD
        if(h!=expected&&(app==2051||app==2053))fail_celt++;
#endif
        count++;
    }
    if(st)opus_encoder_destroy(st);
#ifdef FIXED_POINT
    printf("%d fixed Opus encoder packets, %d mismatch\n",count,fail);
#else
    printf("%d float Opus encoder packets, %d mismatch\n",count,fail);
#endif
#ifdef ORACLE_LOOKAHEAD
    printf("%d restricted CELT mismatches\n",fail_celt);
    return count!=1440||fail>45||fail_celt!=0;
#else
    return fail!=0||count==0;
#endif
}
