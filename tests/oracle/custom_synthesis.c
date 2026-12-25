#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "opus_custom.h"
#include "celt.h"
#include "modes.h"
#include "bands.h"

static void synth(const CELTMode *m, float *x, float *energy, float *out[], int coded, int ch,
                  int lm, int short_blocks, int down)
{
    int n=m->shortMdctSize<<lm, blocks=short_blocks?1<<lm:1, half=n/blocks;
    int shift=short_blocks?m->maxLM:m->maxLM-lm;
    float freq[2][1024];
    for(int c=0;c<coded;c++)
        denormalise_bands(m,x+c*n,freq[c],energy+c*m->nbEBands,0,m->effEBands,1<<lm,down,0);
    if(coded==2&&ch==1) for(int i=0;i<n;i++) freq[0][i]=.5f*(freq[0][i]+freq[1][i]);
    if(coded==1&&ch==2) memcpy(freq[1],freq[0],n*sizeof(float));
    for(int c=0;c<ch;c++) for(int b=0;b<blocks;b++)
        clt_mdct_backward(&m->mdct,freq[c]+b,out[c]+b*half,m->window,m->overlap,shift,blocks,0);
}

int main(void)
{
    int rate,frame,lm,coded,ch,trial,short_blocks,down,count=0;
    float out0[1536]={0},out1[1536]={0},mem=0,maxdiff=0,maxpre=0;
    while(scanf("%d %d %d %d %d %d %d %d",&rate,&frame,&lm,&coded,&ch,&trial,&short_blocks,&down)==8) {
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err) return 1;
        int n=m->shortMdctSize<<lm,stride=m->nbEBands,ov=m->overlap/2;
        float x[2048]={0},energy[50]={0},pcm[1024],filtered[1024];
        float *out[]={out0,out1};
        if(trial==0) {
            memset(out0,0,sizeof(out0));
            memset(out1,0,sizeof(out1));
            mem=0;
        }
        for(int c=0;c<coded;c++) {
            for(int i=0;i<n;i++) x[c*n+i]=((i*37+c*19+trial*13)%127)/64.f-1.f;
            for(int b=0;b<stride;b++) energy[c*stride+b]=((b*13+c*7)%29)/8.f-7.f;
        }
        synth(m,x,energy,out,coded,ch,lm,short_blocks,down);
        for(int c=0;c<ch;c++) for(int i=0;i<n+ov;i++) {
            int q;
            if(scanf("%d",&q)!=1) return 2;
            float diff=fabsf(out[c][i]-q/100000.f);
            if(diff>maxdiff) maxdiff=diff;
            if(diff>0.02f) {
                fprintf(stderr,"rate %d frame %d lm %d coded %d ch %d trial %d i %d %.7g/%.7g diff %.7g\n",rate,frame,lm,coded,ch,trial,i,out[c][i],q/100000.f,diff);
                return 3;
            }
        }
        for(int i=0;i<n;i++) pcm[i]=((i*31+trial*17)%101)/128.f-.4f;
        celt_preemphasis(pcm,filtered,n,1,1,m->preemph,&mem,1);
        for(int i=0;i<n;i++) {
            int q;
            if(scanf("%d",&q)!=1) return 4;
            float diff=fabsf(filtered[i]-q/16.f);
            if(diff>maxpre) maxpre=diff;
            if(diff>.07f) return 5;
        }
        memmove(out0,out0+n,ov*sizeof(float));
        memmove(out1,out1+n,ov*sizeof(float));
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d synthesis/filter configurations; max abs synthesis %.8g preemphasis %.8g\n",count,maxdiff,maxpre);
    return count==0;
}
