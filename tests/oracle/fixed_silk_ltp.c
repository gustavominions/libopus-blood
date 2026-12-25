#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "main_FIX.h"

static uint32_t next(uint32_t *seed){return *seed=1664525u*(*seed)+1013904223u;}
static uint64_t digest(const int32_t *x,int n,uint64_t h)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int sub,parts,trial,count=0;
    uint64_t expected;
    while(scanf("%d %d %d %" SCNu64,&sub,&parts,&trial,&expected)==4) {
        uint32_t seed=0x7ad35431+trial;
        int16_t x[768]={0},taps[20]={0},res[384]={0};
        int32_t mat[100]={0},vec[20]={0},lags[4]={0},inv[4]={0};
        int pre=trial%2?10:16;
        int period=23+trial%101;
        for(int i=0;i<320+parts*sub+5;i++){
            int v=((int32_t)(next(&seed)&65535)-32768)>>(trial%9);
            if(i>=period && trial%4!=0)v=(v>>3)+(x[i-period]-(x[i-period]>>3));
            x[i]=v;
        }
        for(int i=0;i<parts;i++){lags[i]=period+(trial%3==0?i:0);inv[i]=1024+(next(&seed)&32767);}
        silk_find_LTP_FIX(mat,vec,x+320,lags,sub,parts,0);
        int32_t sum=trial%19*128,gain=0;
        int8_t ix[4]={0},book=0;
        silk_quant_LTP_gains(taps,ix,&book,&sum,&gain,mat,vec,sub,parts,0);
        silk_encoder_state_FIX st;
        silk_encoder_control_FIX ctrl;
        memset(&st,0,sizeof(st));memset(&ctrl,0,sizeof(ctrl));
        st.sCmn.PacketLoss_perc=trial%31;
        st.sCmn.nFramesPerPacket=1+trial%3;
        st.sCmn.LBRR_flag=trial%2;
        st.sCmn.SNR_dB_Q7=1600+trial%20*128;
        ctrl.LTPredCodGain_Q7=gain;
        silk_LTP_scale_ctrl_FIX(&st,&ctrl,trial%3==0?CODE_CONDITIONALLY:CODE_INDEPENDENTLY);
        silk_LTP_analysis_filter_FIX(res,x+320-pre,taps,lags,inv,sub,parts,pre);
        uint64_t h=digest(mat,100,UINT64_C(14695981039346656037));
        h=digest(vec,20,h);
        int32_t a[384]={0};
        for(int i=0;i<20;i++)a[i]=taps[i];
        h=digest(a,20,h);
        for(int i=0;i<4;i++)a[i]=ix[i];
        h=digest(a,4,h);
        int32_t last[]={book,sum,gain,st.sCmn.indices.LTP_scaleIndex,ctrl.LTP_scale_Q14};
        h=digest(last,5,h);
        for(int i=0;i<parts*(sub+pre);i++)a[i]=res[i];
        h=digest(a,parts*(sub+pre),h);
        if(h!=expected){fprintf(stderr,"ltp %d %d %d %" PRIu64 "/%" PRIu64 "\n",sub,parts,trial,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK LTP configurations match native exactly\n",count);
    return count==0;
}
