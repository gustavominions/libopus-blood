#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "osce.c"

#ifdef NOLACE
typedef NoLACEState ModelState;
#define RESET_STATE reset_nolace_state
#define PROCESS(m) nolace_process_20ms_frame(&(m).nolace,&s,y,x,features,bits,periods,0)
#define NAME "NoLACE"
#else
typedef LACEState ModelState;
#define RESET_STATE reset_lace_state
#define PROCESS(m) lace_process_20ms_frame(&(m).lace,&s,y,x,features,bits,periods,0)
#define NAME "LACE"
#endif

static uint32_t seed=0x82a74125;
static uint32_t next(void){return seed=1664525u*seed+1013904223u;}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *file=fopen(argv[1],"rb");
    if(!file)return 2;
    fseek(file,0,SEEK_END);long len=ftell(file);rewind(file);
    unsigned char *weights=malloc(len);
    if(!weights||fread(weights,1,len,file)!=(size_t)len)return 3;
    fclose(file);
    OSCEModel m={0};
    if(osce_load_models(&m,weights,len))return 4;
    ModelState s={0};
    silk_decoder_state f={0};
    silk_decoder_control c={0};
    f.nb_subfr=4;f.LPC_order=16;
    int count=0,diffs=0;
    float max_error=0;
    for(int t=0;t<96;t++){
        if(t%32==0){RESET_STATE(&s);memset(&f.osce.features,0,sizeof(f.osce.features));}
        opus_int16 pcm[320];
        float x[320],y[320],features[372],bits[2];
        int periods[4];
        for(int i=0;i<320;i++){
            uint32_t v=next();
            pcm[i]=t%9==0?0:(int16_t)(v>>16)/4;
            x[i]=pcm[i]/32768.f;
        }
        for(int i=0;i<32;i++)c.PredCoef_Q12[i/16][i%16]=((int)(next()>>16)-32768)/64;
        for(int i=0;i<20;i++)c.LTPCoef_Q14[i]=((int)(next()>>16)-32768)/8;
        for(int i=0;i<4;i++){uint32_t v=next();c.Gains_Q16[i]=1+(v>>18)*128;c.pitchL[i]=32+(v>>16)%260;}
        f.indices.signalType=t%3;
        osce_calculate_features(&f,&c,features,bits,periods,pcm,40+7*t);
        PROCESS(m);
        for(int i=0;i<320;i++){
            uint32_t a,b;
            if(scanf("%u",&b)!=1)return 5;
            memcpy(&a,y+i,4);
            if(a!=b)diffs++;
            float v;memcpy(&v,&b,4);
            float error=fabsf(v-y[i]);
            if(!isfinite(error))return 6;
            if(error>max_error)max_error=error;
            count++;
        }
    }
    printf("%d %s samples, %d bit differences, max error %.9g\n",count,NAME,diffs,max_error);
    free(weights);
    return count!=30720||diffs;
}
