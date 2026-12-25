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
    int sub,parts,order,trial,prev=10,count=0;
    uint64_t expected;
    while(scanf("%d %d %d %d %" SCNu64,&sub,&parts,&order,&trial,&expected)==5) {
        uint32_t seed=0x123789ab+trial;
        if(trial==0)prev=10;
        int16_t x[384],a[2][MAX_LPC_ORDER];
        int32_t g[4]={0},inv[4]={0},nrg[4]={0},q[4]={0};
        for(int i=0;i<parts*(sub+order);i++)x[i]=((int32_t)(next(&seed)&65535)-32768)>>(trial%9);
        for(int i=0;i<order;i++) {
            a[0][i]=((int32_t)(next(&seed)&65535)-32768)>>7;
            a[1][i]=((int32_t)(next(&seed)&65535)-32768)>>7;
        }
        for(int i=0;i<parts;i++) {
            g[i]=65536+(next(&seed)&0xfffff)*4;
            inv[i]=32768+(next(&seed)&0xffff);
        }
        silk_residual_energy_FIX(nrg,q,x,a,inv,sub,parts,order,0);
        silk_encoder_state_FIX st;
        silk_encoder_control_FIX ctrl;
        memset(&st,0,sizeof(st));memset(&ctrl,0,sizeof(ctrl));
        st.sCmn.nb_subfr=parts;st.sCmn.subfr_length=sub;st.sCmn.indices.signalType=trial%3;st.sCmn.indices.quantOffsetType=trial%2;
        st.sCmn.SNR_dB_Q7=1800+trial%20*128;ctrl.LTPredCodGain_Q7=trial%17*128;
        st.sCmn.input_tilt_Q15=(trial%17-8)*3000;st.sCmn.nStatesDelayedDecision=1+trial%4;
        st.sCmn.speech_activity_Q8=trial%16*16;ctrl.input_quality_Q14=trial%11*1400;ctrl.coding_quality_Q14=trial%9*1800;
        st.sShape.LastGainIndex=prev;
        memcpy(ctrl.Gains_Q16,g,sizeof(g));memcpy(ctrl.ResNrg,nrg,sizeof(nrg));memcpy(ctrl.ResNrgQ,q,sizeof(q));
        silk_process_gains_FIX(&st,&ctrl,trial%3!=0?CODE_CONDITIONALLY:CODE_INDEPENDENTLY);
        prev=st.sShape.LastGainIndex;
        int32_t indices[4]={0};
        for(int i=0;i<parts;i++)indices[i]=st.sCmn.indices.GainsIndices[i];
        uint64_t h=digest(nrg,4,UINT64_C(14695981039346656037));h=digest(q,4,h);
        h=digest(ctrl.GainsUnq_Q16,4,h);h=digest(ctrl.Gains_Q16,4,h);h=digest(indices,4,h);
        int32_t last[]={ctrl.lastGainIndexPrev,st.sCmn.indices.quantOffsetType,ctrl.Lambda_Q10,prev};
        h=digest(last,4,h);
        if(h!=expected){fprintf(stderr,"gains %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",sub,parts,order,trial,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK residual energy and gain configurations match native exactly\n",count);
    return count==0;
}
