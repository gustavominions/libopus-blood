#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <math.h>
#include "analysis.h"
#include "modes.h"
#include "opus_custom.h"

int main(void)
{
    int err;
    CELTMode *m=opus_custom_mode_create(48000,960,&err);
    if(!m||err)return 1;
    int rate,ch,depth,units,frame,valid,band,width=0,count=0,fail=0;
    uint64_t hash;
    uint32_t seed=1;
    TonalityAnalysisState s;
    float expected[9],max[9]={0};
    while(scanf("%d %d %d %d %d %d %d",&rate,&ch,&depth,&units,&frame,&valid,&band)==7) {
        for(int i=0;i<9;i++)if(scanf("%f",expected+i)!=1)return 2;
        if(scanf("%" SCNu64,&hash)!=1)return 2;
        if(frame==0){tonality_analysis_init(&s,rate);seed=1;}
        int n=rate*units/400;
        int32_t pcm[11520];
        for(int i=0;i<n*ch;i++){
            seed=1664525u*seed+1013904223u;
            int v=(int)(seed>>8)-8388608;
            if(frame>=8&&frame<12)v>>=12;
            else if(frame>=12)v=0;
            pcm[i]=v;
        }
        AnalysisInfo info={0};
        run_analysis(&s,m,pcm,n,n,0,-2,ch,rate,depth,downmix_int24,&info);
        float got[]={info.tonality,info.tonality_slope,info.noisiness,info.activity,info.music_prob,
            info.music_prob_min,info.music_prob_max,info.activity_probability,info.max_pitch_ratio};
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<19;i++)h=(h^info.leak_boost[i])*UINT64_C(1099511628211);
        int bad=info.valid!=valid||info.bandwidth!=band||h!=hash;
        if(info.bandwidth!=band)width++;
        for(int i=0;i<9;i++){
            float d=fabsf(got[i]-expected[i]);
            if(d>max[i])max[i]=d;
            if(d>0.0001f)bad=1;
        }
        if(bad){
            if(fail<12)fprintf(stderr,"%d %d %d %d %d valid=%d/%d bw=%d/%d leak=%" PRIu64 "/%" PRIu64 "\n",
                rate,ch,depth,units,frame,info.valid,valid,info.bandwidth,band,h,hash);
            fail++;
        }
        count++;
    }
    opus_custom_mode_destroy(m);
    printf("%d fixed tonality frames, %d mismatch (%d bandwidth); max",count,fail,width);
    for(int i=0;i<9;i++)printf(" %.9g",max[i]);
    puts("");
    return count!=2592||fail!=0;
}
