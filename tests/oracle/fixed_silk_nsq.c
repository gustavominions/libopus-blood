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
    int fs,parts,shape,states,trial,count=0;
    uint64_t expected;
    silk_nsq_state nsq;
    while(scanf("%d %d %d %d %d %" SCNu64,&fs,&parts,&shape,&states,&trial,&expected)==6) {
        uint32_t seed=0x7ad35431+trial;
        int len=fs*5,mem=fs*20,order=fs==16?16:10;
        silk_encoder_state st;
        memset(&st,0,sizeof(st));
        st.ltp_mem_length=mem;st.subfr_length=len;st.frame_length=parts*len;st.nb_subfr=parts;
        st.predictLPCOrder=order;st.shapingLPCOrder=shape;st.nStatesDelayedDecision=states;st.warping_Q16=states>1?fs*983:0;
        if(trial==0){memset(&nsq,0,sizeof(nsq));nsq.prev_gain_Q16=65536;nsq.lagPrev=100;}
        int16_t x[320]={0},a[32]={0},b[20]={0},ar[96]={0};
        int32_t g[4]={0},harm[4]={0},tilt[4]={0},lf[4]={0},lag[4]={0};
        int8_t pulses[320]={0};
        for(int i=0;i<parts*len;i++)x[i]=((int32_t)(next(&seed)&65535)-32768)>>(trial%9);
        for(int i=0;i<order;i++){a[i]=((int32_t)(next(&seed)&65535)-32768)>>7;a[16+i]=((int32_t)(next(&seed)&65535)-32768)>>7;}
        for(int j=0;j<parts;j++){
            for(int i=0;i<5;i++)b[j*5+i]=((int32_t)(next(&seed)&65535)-32768)>>5;
            for(int i=0;i<shape;i++)ar[j*24+i]=((int32_t)(next(&seed)&65535)-32768)>>7;
            g[j]=131072+(next(&seed)&65535)*16;harm[j]=trial%11*512;tilt[j]=-trial%9*500;
            lf[j]=(13000<<16)|(uint16_t)(-15000);lag[j]=trial%3==2?23+trial%39+j:0;
        }
        SideInfoIndices ix;
        memset(&ix,0,sizeof(ix));ix.Seed=trial&3;ix.signalType=trial%3;ix.quantOffsetType=trial%2;ix.NLSFInterpCoef_Q2=trial%5;
        int lambda=500+trial%17*160,scale=silk_LTPScales_table_Q14[trial%3];
        if(states==1) silk_NSQ_c(&st,&nsq,&ix,x,pulses,a,b,ar,harm,tilt,lf,g,lag,lambda,scale);
        else silk_NSQ_del_dec_c(&st,&nsq,&ix,x,pulses,a,b,ar,harm,tilt,lf,g,lag,lambda,scale);
        int32_t v[640];uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<parts*len;i++)v[i]=pulses[i];h=digest(v,parts*len,h);
        for(int i=0;i<mem;i++)v[i]=nsq.xq[i];h=digest(v,mem,h);
        h=digest(nsq.sLTP_shp_Q14,mem,h);h=digest(nsq.sLPC_Q14,16,h);h=digest(nsq.sAR2_Q14,24,h);
        int32_t end[]={nsq.sLF_AR_shp_Q14,nsq.sDiff_shp_Q14,nsq.lagPrev,nsq.prev_gain_Q16,ix.Seed};h=digest(end,5,h);
        if(h!=expected){fprintf(stderr,"nsq %d %d %d %d %d %" PRIu64 "/%" PRIu64 "\n",fs,parts,shape,states,trial,h,expected);return 2;}
        count++;
    }
    printf("%d fixed SILK NSQ frames match native exactly\n",count);
    return count==0;
}
