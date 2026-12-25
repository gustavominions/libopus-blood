#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "main_FIX.h"
#include "mathops.h"

int main(void)
{
    int fs,sub,complexity,trial,voiced,index,contour,corr,expected[4],count=0,active=0;
    int gain,signal,idx2,con2,corr2;
    uint64_t hash;
    while(scanf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %" SCNu64,&fs,&sub,&complexity,&trial,&voiced,&index,&contour,&corr,expected,expected+1,expected+2,expected+3,&gain,&signal,&idx2,&con2,&corr2,&hash)==18) {
        int n=(20+sub*5)*fs;
        int16_t x[672],idx;
        int8_t con;
        int lag[4]={0};
        uint32_t seed=0x731291fd+trial;
        for(int i=0;i<n+2*fs;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t noise=((int32_t)(seed&65535)-32768)>>(trial%6);
            int32_t wave=celt_cos_norm(i*((trial%23+1)*137)+(int32_t)seed%21)>>1;
            x[i]=trial%4==0?noise:trial%7==0?wave+noise/4:wave;
        }
        int prev=trial%3==0?0:2*fs+trial%100;
        int prev_corr=trial%9*3600;
        int thres1=36000+trial%7*3500,thres2=2000+trial%7*700;
        int on=!silk_pitch_analysis_core(x,lag,&idx,&con,&prev_corr,prev,thres1,thres2,fs,complexity,sub,0);
        if(on!=voiced||idx!=index||con!=contour||prev_corr!=corr) {
            fprintf(stderr,"pitch %d %d %d %d on=%d/%d index=%d/%d contour=%d/%d corr=%d/%d\n",fs,sub,complexity,trial,on,voiced,idx,index,con,contour,prev_corr,corr);
            return 2;
        }
        for(int i=0;i<4;i++)if(lag[i]!=expected[i])return 3;
        silk_encoder_state_FIX st;
        silk_encoder_control_FIX ctl;
        memset(&st,0,sizeof(st));memset(&ctl,0,sizeof(ctl));
        st.sCmn.fs_kHz=fs;st.sCmn.nb_subfr=sub;st.sCmn.frame_length=sub*5*fs;
        st.sCmn.la_pitch=2*fs;st.sCmn.ltp_mem_length=20*fs;st.sCmn.pitch_LPC_win_length=(sub==4?24:14)*fs;
        st.sCmn.pitchEstimationLPCOrder=6+2*(trial%6);st.sCmn.pitchEstimationComplexity=complexity;
        st.sCmn.pitchEstimationThreshold_Q16=thres1;st.sCmn.prevLag=prev;
        st.LTPCorr_Q15=trial%9*3600;st.sCmn.prevSignalType=trial%2==0?1:2;
        st.sCmn.speech_activity_Q8=trial%16*16;st.sCmn.input_tilt_Q15=(trial%17-8)*3000;
        st.sCmn.indices.signalType=trial%5==0?0:1;st.sCmn.first_frame_after_reset=trial%7==0;
        int16_t res[672];
        silk_find_pitch_lags_FIX(&st,&ctl,res,x,0);
        uint64_t h=UINT64_C(14695981039346656037);
        for(int j=0;j<n+2*fs;j++)h=(h^(uint32_t)(int32_t)res[j])*UINT64_C(1099511628211);
        if(ctl.predGain_Q16!=gain||st.sCmn.indices.signalType!=signal||st.sCmn.indices.lagIndex!=idx2||st.sCmn.indices.contourIndex!=con2||st.LTPCorr_Q15!=corr2||h!=hash) {
            fprintf(stderr,"analysis %d %d %d %d gain=%d/%d signal=%d/%d idx=%d/%d con=%d/%d corr=%d/%d hash=%" PRIu64 "/%" PRIu64 "\n",fs,sub,complexity,trial,ctl.predGain_Q16,gain,st.sCmn.indices.signalType,signal,st.sCmn.indices.lagIndex,idx2,st.sCmn.indices.contourIndex,con2,st.LTPCorr_Q15,corr2,h,hash);
            return 4;
        }
        count++;active+=on;
    }
    printf("%d fixed SILK pitch configurations match native exactly (%d voiced)\n",count,active);
    return count==0;
}
