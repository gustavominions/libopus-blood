#include <stdio.h>
#include <stdint.h>
#include "celt_encoder.c"

int main(void)
{
    int rate,frame,lm,trial,d,avg,hf,tap,stereo,count=0,err;
    int average=256,hf_average=20,tapset=1,previous=2;
    uint32_t seed=0x783defad;
    CELTMode *m=NULL;
    while(scanf("%d %d %d %d %d %d %d %d %d",&rate,&frame,&lm,&trial,&d,&avg,&hf,&tap,&stereo)==9) {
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
        count++;
    }
    if(m) opus_custom_mode_destroy(m);
    printf("%d fixed spreading and stereo decisions match native exactly\n",count);
    return count==0;
}
