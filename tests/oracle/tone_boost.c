#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "celt_encoder.c"

int main(void)
{
    int rate,frame,lm,ch,trial,total,count=0;
    float depth;
    double max_depth=0;
    while(scanf("%d %d %d %d %d %f %d",&rate,&frame,&lm,&ch,&trial,&depth,&total)==7) {
        int err;
        OpusCustomMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err) return 1;
        int stride=m->nbEBands,end=m->effEBands,start=trial==2?1:0;
        float log[50]={0},log2[50]={0},old[50]={0},mask[25]={0};
        int offsets[25]={0},importance[25]={0},weight[25]={0},boost=0;
        AnalysisInfo info;
        memset(&info,0,sizeof(info));
        for(int i=0;i<stride*ch;i++) {
            log[i]=((i*37+trial*11)%97)/8.f-12.f;
            log2[i]=log[i]+((i*11+trial)%13)/4.f-1.f;
            old[i]=((i*23+trial*17)%81)/8.f-10.f;
        }
        int bytes=trial%4==0?20:trial%4==1?45:trial%4==2?100:480;
        float freq=trial%4==0?.009f:trial%4==1?.35f:trial%4==2?.8f:2.9f;
        float tone=trial>=4?.995f:.2f;
        float d=dynalloc_analysis(log,log2,old,stride,start,end,ch,offsets,16,m->logN,trial%2,trial%3!=0,trial%3==1,m->eBands,lm,bytes,&boost,0,mask,&info,importance,weight,freq,tone);
        double diff=fabs(depth-d);
        if(diff>max_depth) max_depth=diff;
        if(diff>.00002||total!=boost) {
            fprintf(stderr,"rate=%d frame=%d lm=%d ch=%d trial=%d depth=%g/%g total=%d/%d\n",rate,frame,lm,ch,trial,depth,d,total,boost);
            return 2;
        }
        for(int i=0;i<end;i++) {
            int a,b,c;
            if(scanf("%d %d %d",&a,&b,&c)!=3) return 3;
            if(a!=offsets[i]||b!=importance[i]||c!=weight[i]) {
                fprintf(stderr,"rate=%d frame=%d lm=%d ch=%d trial=%d band=%d offset=%d/%d importance=%d/%d weight=%d/%d\n",rate,frame,lm,ch,trial,i,a,offsets[i],b,importance[i],c,weight[i]);
                return 4;
            }
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d mode-dependent tone allocation cases match native, max depth error=%g\n",count,max_depth);
    return count==0;
}
