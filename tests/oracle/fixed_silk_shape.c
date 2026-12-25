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
    int fs,parts,complexity,trial,count=0;
    uint64_t expected;
    while(scanf("%d %d %d %d %" SCNu64,&fs,&parts,&complexity,&trial,&expected)==5) {
        uint32_t seed=0x7ad35431+trial;
        int16_t x[480]={0};
        int period=23+trial%101,order[]={12,14,16,20,24};
        int la=(complexity==0?3:5)*fs,sub=5*fs;
        for(int i=0;i<2*la+parts*sub;i++){
            int v=((int32_t)(next(&seed)&65535)-32768)>>(trial%9);
            if(i>=period && trial%4!=0)v=(v>>3)+(x[i-period]-(x[i-period]>>3));
            x[i]=v;
        }
        silk_encoder_state_FIX st;
        silk_encoder_control_FIX ctrl;
        memset(&st,0,sizeof(st));memset(&ctrl,0,sizeof(ctrl));
        st.sCmn.fs_kHz=fs;st.sCmn.subfr_length=sub;st.sCmn.frame_length=parts*sub;st.sCmn.nb_subfr=parts;
        st.sCmn.shapingLPCOrder=order[complexity];st.sCmn.la_shape=la;st.sCmn.shapeWinLength=sub+2*la;
        st.sCmn.warping_Q16=complexity>=2?fs*983:0;
        st.sCmn.indices.signalType=trial%3;st.sCmn.speech_activity_Q8=trial%17*15;
        st.sCmn.input_quality_bands_Q15[0]=trial%19*1700;st.sCmn.input_quality_bands_Q15[1]=trial%13*2400;
        st.sCmn.useCBR=trial%2;st.sCmn.SNR_dB_Q7=1600+trial%20*128;st.LTPCorr_Q15=trial%17*1900;
        ctrl.predGain_Q16=65536+(next(&seed)&0xffff)*8;
        for(int i=0;i<parts;i++)ctrl.pitchL[i]=period+(trial%3==0?i:0);
        st.sShape.HarmShapeGain_smth_Q16=trial%11*1000;st.sShape.Tilt_smth_Q16=-(trial%9)*2000;
        silk_noise_shape_analysis_FIX(&st,&ctrl,x+la,x+la,0);
        uint64_t h=digest(ctrl.Gains_Q16,4,UINT64_C(14695981039346656037));
        int32_t a[24];
        for(int k=0;k<4;k++){for(int i=0;i<24;i++)a[i]=ctrl.AR_Q13[k*24+i];h=digest(a,24,h);}
        h=digest(ctrl.LF_shp_Q14,4,h);h=digest(ctrl.HarmShapeGain_Q14,4,h);h=digest(ctrl.Tilt_Q14,4,h);
        int32_t last[]={st.sCmn.indices.quantOffsetType,ctrl.input_quality_Q14,ctrl.coding_quality_Q14,st.sShape.HarmShapeGain_smth_Q16,st.sShape.Tilt_smth_Q16};
        h=digest(last,5,h);
        if(h!=expected){fprintf(stderr,"shape %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",fs,parts,complexity,trial,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK noise shaping configurations match native exactly\n",count);
    return count==0;
}
