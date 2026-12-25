#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "osce_features.h"
static uint32_t seed=0x912a173d;
static uint32_t next(void){return seed=1664525u*seed+1013904223u;}
static int total[3],diffs[3];
static float max_error[3];
static void check(float x,int kind)
{
    uint32_t a,b;
    if(scanf("%u",&b)!=1)exit(1);
    memcpy(&a,&x,4);
    if(a!=b)diffs[kind]++;
    float y;memcpy(&y,&b,4);
    float d=fabsf(x-y);
    if(!isfinite(d))exit(2);
    if(d>max_error[kind])max_error[kind]=d;
    total[kind]++;
}
int main(void)
{
    for(int count=2;count<=4;count+=2){
        silk_decoder_state s={0};
        silk_decoder_control c={0};
        OSCEBWEFeatureState b={0};
        s.nb_subfr=count;s.LPC_order=16;
        for(int t=0;t<32;t++){
            opus_int16 pcm[320];
            float features[372],bwe[228],bits[2];
            int periods[4];
            for(int i=0;i<count*80;i++){uint32_t v=next();pcm[i]=t%5==0?0:(int16_t)(v>>16);}
            for(int i=0;i<32;i++)c.PredCoef_Q12[i/16][i%16]=((int)(next()>>16)-32768)/64;
            for(int i=0;i<20;i++)c.LTPCoef_Q14[i]=((int)(next()>>16)-32768)/8;
            for(int i=0;i<4;i++){uint32_t v=next();c.Gains_Q16[i]=1+(v>>18)*128;c.pitchL[i]=32+(v>>16)%260;}
            s.indices.signalType=t%3;
            osce_calculate_features(&s,&c,features,bits,periods,pcm,40+3*t);
            osce_bwe_calculate_features(&b,bwe,pcm,count*80);
            for(int i=0;i<2;i++)check(bits[i],0);
            for(int i=0;i<count;i++){int actual;if(scanf("%d",&actual)!=1||actual!=periods[i])return 3;}
            for(int i=0;i<count*93;i++)check(features[i],1);
            for(int i=0;i<count/2*114;i++)check(bwe[i],2);
        }
    }
    int fail=0;
    for(int i=0;i<3;i++){
        printf("features %d: %d values, %d bit differences, max error %.9g\n",i,total[i],diffs[i],max_error[i]);
        if(diffs[i])fail=1;
    }
    return fail||total[0]!=128||total[1]!=17856||total[2]!=10944;
}
