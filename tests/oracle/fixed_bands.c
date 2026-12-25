#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "opus_custom.h"
#include "modes.h"
#include "bands.h"
#include "quant_bands.h"

int main(void)
{
    int rate,frame,lm,ch,trial,count=0,values=0;
    while(scanf("%d %d %d %d %d",&rate,&frame,&lm,&ch,&trial)==5) {
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err) return 1;
        int n=m->shortMdctSize<<lm,stride=m->nbEBands,end=m->effEBands;
        int32_t input[2048]={0},norm[2048]={0},amp[50]={0},log[50]={0},out[2048]={0};
        uint32_t seed=0x7638bca1;
        for(int i=0;i<n*ch;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t v=(int32_t)(seed&65535)-32768;
            input[i]=trial==0?0:trial==1?v>>13:trial==2?v*256:v*1024;
        }
        compute_band_energies(m,input,amp,end,ch,lm,0);
        normalise_bands(m,input,norm,amp,end,ch,1<<lm);
        amp2Log2(m,end,end,amp,log,ch);
        for(int c=0;c<ch;c++) denormalise_bands(m,norm+c*n,out+c*n,log+c*stride,trial==2?2:0,end,1<<lm,trial==3?2:1,trial==0);
        for(int i=0;i<stride*ch;i++) {
            int a,b;
            if(scanf("%d %d",&a,&b)!=2 || a!=amp[i] || b!=log[i]) {
                fprintf(stderr,"energy case %d rate %d frame %d lm %d ch %d trial %d band %d %d/%d %d/%d\n",count,rate,frame,lm,ch,trial,i,a,amp[i],b,log[i]);
                return 2;
            }
        }
        for(int i=0;i<n*ch;i++) {
            int a,b;
            if(scanf("%d %d",&a,&b)!=2 || a!=norm[i] || b!=out[i]) {
                fprintf(stderr,"spectrum case %d rate %d frame %d lm %d ch %d trial %d bin %d %d/%d %d/%d\n",count,rate,frame,lm,ch,trial,i,a,norm[i],b,out[i]);
                return 3;
            }
            values+=2;
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d fixed spectrum configurations, %d bit-exact normalised and denormalised values\n",count,values);
    return count==0;
}
