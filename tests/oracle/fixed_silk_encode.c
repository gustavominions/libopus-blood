#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "main_FIX.h"
#include "entenc.h"
static uint32_t next(uint32_t *seed){return *seed=1664525u*(*seed)+1013904223u;}
static uint64_t digest(const int32_t *x,int n,uint64_t h)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}
int main(void)
{
    int fs,parts,level,budget,trial,count=0;
    uint64_t expected;
    silk_encoder_state_FIX st;
    while(scanf("%d %d %d %d %d %" SCNu64,&fs,&parts,&level,&budget,&trial,&expected)==6) {
        uint32_t seed=0x78a5b431+trial;
        int len=fs*5,mem=fs*20,order=fs==16?16:10;
        int shape[]={12,14,12,14,16,16,20,20,24,24};
        int po[]={6,8,6,8,10,10,12,12,16,16};
        int threshold[]={52429,49807,52429,49807,48497,48497,47186,47186,45875,45875};
        int states[]={1,1,2,2,2,2,3,3,4,4};
        int survivors[]={2,3,2,4,6,6,8,8,16,16};
        int la=(level==0||level==2?3:5)*fs;
        if(trial==0){
            memset(&st,0,sizeof(st));st.sCmn.sNSQ.prev_gain_Q16=65536;st.sCmn.sNSQ.lagPrev=100;st.sCmn.prevLag=100;
            st.sCmn.first_frame_after_reset=1;st.sShape.LastGainIndex=10;
            st.sCmn.fs_kHz=fs;st.sCmn.ltp_mem_length=mem;st.sCmn.subfr_length=len;st.sCmn.frame_length=parts*len;st.sCmn.nb_subfr=parts;
            st.sCmn.predictLPCOrder=order;st.sCmn.psNLSF_CB=order==16?&silk_NLSF_CB_WB:&silk_NLSF_CB_NB_MB;
            st.sCmn.pitch_lag_low_bits_iCDF=fs==8?silk_uniform4_iCDF:fs==12?silk_uniform6_iCDF:silk_uniform8_iCDF;
            st.sCmn.pitch_contour_iCDF=fs==8?(parts==4?silk_pitch_contour_NB_iCDF:silk_pitch_contour_10_ms_NB_iCDF):(parts==4?silk_pitch_contour_iCDF:silk_pitch_contour_10_ms_iCDF);
            st.sCmn.pitchEstimationLPCOrder=po[level]>order?order:po[level];st.sCmn.pitchEstimationComplexity=level==0||level==2?0:level>=8?2:1;
            st.sCmn.pitchEstimationThreshold_Q16=threshold[level];st.sCmn.pitch_LPC_win_length=(parts==4?24:14)*fs;
            st.sCmn.la_pitch=2*fs;
            st.sCmn.shapingLPCOrder=shape[level];st.sCmn.la_shape=la;st.sCmn.shapeWinLength=len+2*la;st.sCmn.warping_Q16=level>=4?fs*983:0;
            st.sCmn.nStatesDelayedDecision=states[level];st.sCmn.NLSF_MSVQ_Survivors=survivors[level];st.sCmn.useInterpolatedNLSFs=level>=4;
            st.sCmn.nFramesPerPacket=1;
        }
        st.sCmn.indices.signalType=trial%7==0?0:1;st.sCmn.speech_activity_Q8=trial%7==0?5:200;
        st.sCmn.input_tilt_Q15=(trial%17-8)*3000;st.sCmn.input_quality_bands_Q15[0]=trial%19*1700;st.sCmn.input_quality_bands_Q15[1]=trial%13*2400;
        st.sCmn.SNR_dB_Q7=1400+trial%20*100;st.sCmn.PacketLoss_perc=trial%20;st.sCmn.useCBR=trial%2;
        int period=23+trial%29;
        for(int i=0;i<parts*len;i++){
            int v=((int32_t)(next(&seed)&65535)-32768)>>(trial%7);
            if(i>=period && trial%4!=0)v=(v>>3)+(st.sCmn.inputBuf[1+i-period]-(st.sCmn.inputBuf[1+i-period]>>3));
            st.sCmn.inputBuf[1+i]=v;
        }
        unsigned char bytes[1276]={0};ec_enc r;ec_enc_init(&r,bytes,sizeof(bytes));
        int nbytes=0;
        silk_encode_frame_FIX(&st,&nbytes,&r,trial%3==0?CODE_INDEPENDENTLY:CODE_CONDITIONALLY,budget,trial%2);
        int bits=ec_tell(&r);uint32_t range=r.rng;ec_enc_done(&r);
        int32_t v[1276];uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<nbytes;i++)v[i]=bytes[i];h=digest(v,nbytes,h);
        int32_t end[]={nbytes,bits,(int32_t)range,st.sCmn.prevLag,st.sCmn.prevSignalType,st.LTPCorr_Q15,st.sShape.LastGainIndex};
        h=digest(end,7,h);
        if(h!=expected){fprintf(stderr,"encode %d %d %d %d %d bits=%d range=%u prev=%d sig=%d corr=%d gain=%d %" PRIu64 "/%" PRIu64 "\n",fs,parts,level,budget,trial,bits,range,st.sCmn.prevLag,st.sCmn.prevSignalType,st.LTPCorr_Q15,st.sShape.LastGainIndex,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK encoder frames match native exactly\n",count);
    return count==0;
}
