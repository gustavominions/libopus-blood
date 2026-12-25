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
    int sub,parts,order,trial,count=0;
    uint64_t expected;
    while(scanf("%d %d %d %d %" SCNu64,&sub,&parts,&order,&trial,&expected)==5) {
        uint32_t seed=0x7ad35431+trial;
        int16_t x[768]={0};
        int period=23+trial%101;
        for(int i=0;i<320+parts*sub+5;i++){
            int v=((int32_t)(next(&seed)&65535)-32768)>>(trial%9);
            if(i>=period && trial%4!=0)v=(v>>3)+(x[i-period]-(x[i-period]>>3));
            x[i]=v;
        }
        silk_encoder_state_FIX st;
        silk_encoder_control_FIX ctrl;
        memset(&st,0,sizeof(st));memset(&ctrl,0,sizeof(ctrl));
        st.sCmn.ltp_mem_length=320;st.sCmn.subfr_length=sub;st.sCmn.frame_length=parts*sub;st.sCmn.nb_subfr=parts;
        st.sCmn.predictLPCOrder=order;st.sCmn.psNLSF_CB=order==16?&silk_NLSF_CB_WB:&silk_NLSF_CB_NB_MB;
        st.sCmn.NLSF_MSVQ_Survivors=2+trial%15;st.sCmn.useInterpolatedNLSFs=trial%5!=0;st.sCmn.first_frame_after_reset=trial%7==0;
        st.sCmn.indices.signalType=trial%3;st.sCmn.sum_log_gain_Q7=trial%19*128;
        st.sCmn.speech_activity_Q8=trial%16*16;ctrl.coding_quality_Q14=trial%9*1800;
        st.sCmn.PacketLoss_perc=trial%31;st.sCmn.nFramesPerPacket=1+trial%3;st.sCmn.LBRR_flag=trial%2;st.sCmn.SNR_dB_Q7=1600+trial%20*128;
        for(int i=0;i<order;i++)st.sCmn.prev_NLSFq_Q15[i]=32768/(order+1)*(i+1);
        for(int i=0;i<parts;i++){ctrl.pitchL[i]=period+(trial%3==0?i:0);ctrl.Gains_Q16[i]=65536+(next(&seed)&0xfffff)*4;}
        silk_find_pred_coefs_FIX(&st,&ctrl,x+320,x+320,trial%3==0?CODE_CONDITIONALLY:CODE_INDEPENDENTLY);
        int32_t a[20]={0};
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<20;i++)a[i]=ctrl.LTPCoef_Q14[i];h=digest(a,20,h);
        for(int i=0;i<4;i++)a[i]=st.sCmn.indices.LTPIndex[i];h=digest(a,4,h);
        int32_t last[]={st.sCmn.indices.PERIndex,st.sCmn.sum_log_gain_Q7,ctrl.LTPredCodGain_Q7,st.sCmn.indices.LTP_scaleIndex,ctrl.LTP_scale_Q14,st.sCmn.indices.NLSFInterpCoef_Q2};
        h=digest(last,6,h);
        for(int i=0;i<16;i++)a[i]=st.sCmn.prev_NLSFq_Q15[i];h=digest(a,16,h);
        for(int i=0;i<17;i++)a[i]=st.sCmn.indices.NLSFIndices[i];h=digest(a,17,h);
        for(int i=0;i<16;i++)a[i]=ctrl.PredCoef_Q12[0][i];h=digest(a,16,h);
        for(int i=0;i<16;i++)a[i]=ctrl.PredCoef_Q12[1][i];h=digest(a,16,h);
        h=digest(ctrl.ResNrg,4,h);h=digest(ctrl.ResNrgQ,4,h);
        if(h!=expected){fprintf(stderr,"pred %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",sub,parts,order,trial,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK prediction configurations match native exactly\n",count);
    return count==0;
}
