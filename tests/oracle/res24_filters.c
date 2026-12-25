#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "opus_encoder.c"
static uint64_t hash(uint64_t h,const int32_t *x,int n)
{
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}
int main(void)
{
    int rates[]={8000,12000,16000,24000,48000};
    for(int trial=0;trial<240;trial++){
        int rate=rates[trial%5],ch=1+trial/5%2,n=rate/50;
        int32_t in[1920],out[1920],hp[4]={0},dc[4]={0};
        uint32_t seed=0x78d123a4+trial;
        const CELTMode *mode=opus_custom_mode_create(48000,960,NULL);
        uint64_t h=UINT64_C(14695981039346656037);
        for(int f=0;f<3;f++){
            for(int i=0;i<n*ch;i++){seed=1664525u*seed+1013904223u;in[i]=(int32_t)(seed>>8)-8388608;}
            hp_cutoff(in,60+trial%90,out,hp,n,ch,rate,0);
            h=hash(hash(h,out,n*ch),hp,4);
            dc_reject(in,3,out,dc,n,ch,rate);
            h=hash(hash(h,out,n*ch),dc,4);
            gain_fade(out,out,32767,12345,120,n,ch,mode->window,rate);
            h=hash(h,out,n*ch);
            if(ch==2){stereo_fade(out,out,32767,16384,120,n,ch,mode->window,rate);h=hash(h,out,n*ch);}
        }
        printf("%d %" PRIu64 "\n",trial,h);
    }
}
