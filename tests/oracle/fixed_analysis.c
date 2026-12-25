#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "celt_encoder.c"

int main(void)
{
    int rate,frame,lm,trial,d,avg,hf,tap,stereo,count=0,err;
    int tr_on,tr_weak,tr_chan,tr_est,tf_sel,jump;
    uint64_t hash;
    int average=256,hf_average=20,tapset=1,previous=2;
    uint32_t seed=0x783defad;
    CELTMode *m=NULL;
    while(scanf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %" SCNu64 " %d",&rate,&frame,&lm,&trial,&d,&avg,&hf,&tap,&stereo,&tr_on,&tr_weak,&tr_chan,&tr_est,&tf_sel,&hash,&jump)==16) {
        if(trial==0) {
            if(m) opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err) return 1;
            average=256;hf_average=20;tapset=1;previous=2;seed=0x783defad;
        }
        int n=m->shortMdctSize<<lm;
        int32_t x[2048];
        int weight[25]={0};
        for(int i=0;i<2*n;i++) {
            seed=1664525u*seed+1013904223u;
            x[i]=((int32_t)(seed&65535)-32768)*(1<<(trial%5+2));
            if(trial%3==0&&i%5!=0)x[i]=0;
            if(trial%4==0&&i>=n)x[i]=x[i-n];
        }
        if(trial%2!=0) for(int c=0;c<2;c++) for(int i=0;i<m->effEBands;i++) {
            int at=c*n+(m->eBands[i]<<lm),width=(m->eBands[i+1]-m->eBands[i])<<lm;
            renormalise_vector(x+at,width,Q31ONE,0);
        }
        for(int i=0;i<m->effEBands;i++)weight[i]=1+(i+trial)%16;
        int step=spreading_decision(m,x,&average,previous,&hf_average,&tapset,trial%3!=0,m->effEBands-trial%3,1+trial%2,1<<lm,weight);
        previous=step;
        int st=stereo_analysis(m,x,lm,n);
        if(step!=d||average!=avg||hf_average!=hf||tapset!=tap||st!=stereo) {
            fprintf(stderr,"analysis %d %d %d %d spread=%d/%d average=%d/%d hf=%d/%d tap=%d/%d stereo=%d/%d\n",rate,frame,lm,trial,step,d,average,avg,hf_average,hf,tapset,tap,st,stereo);
            return 2;
        }
        int len=n+m->overlap,ch=1+trial%2,end=m->effEBands-trial%3;
        int32_t input[3072],log[50],old[50];
        for(int i=0;i<ch*len;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t v=((int32_t)(seed&65535)-32768)*(1<<(trial%9));
            input[i]=trial%6==0?0:trial%3==0&&i%len<len/2?v>>6:v;
        }
        int tone=trial%4==0?530000000:0,freq=trial%8==0?100:400;
        int tc=0,tw=0;
        opus_val16 est=0;
        int tr=transient_analysis(input,len,ch,&est,&tc,trial%2!=0,&tw,freq,tone);
        if(tr!=tr_on||tw!=tr_weak||tc!=tr_chan||est!=tr_est) {
            fprintf(stderr,"transient %d %d %d %d on=%d/%d weak=%d/%d ch=%d/%d estimate=%d/%d\n",rate,frame,lm,trial,tr,tr_on,tw,tr_weak,tc,tr_chan,est,tr_est);
            return 3;
        }
        int out[25]={0};
        int sel=tf_analysis(m,end,tr,out,80+trial*12,x,n,lm,est,tc,weight);
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<end;i++)h=(h^(uint32_t)out[i])*UINT64_C(1099511628211);
        if(sel!=tf_sel||hash!=h) {
            fprintf(stderr,"tf %d %d %d %d select=%d/%d hash=%" PRIu64 "/%" PRIu64 "\n",rate,frame,lm,trial,sel,tf_sel,h,hash);
            return 4;
        }
        for(int i=0;i<ch*m->nbEBands;i++) {
            seed=1664525u*seed+1013904223u;
            log[i]=((int32_t)(seed&65535)-32768)*1024;
            seed=1664525u*seed+1013904223u;
            old[i]=((int32_t)(seed&65535)-32768)*1024;
        }
        if(patch_transient_decision(log,old,m->nbEBands,trial%2,end,ch)!=jump) return 5;
        count++;
    }
    if(m) opus_custom_mode_destroy(m);
    printf("%d fixed spread, stereo, transient and TF decisions match native exactly\n",count);
    return count==0;
}
