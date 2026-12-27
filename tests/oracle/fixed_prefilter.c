#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "celt_encoder.c"

static uint64_t digest(const int32_t *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++)h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

static int downsample(void)
{
    int n,ch,factor,trial,count;
    uint64_t expected;
    if(scanf("%d",&count)!=1||count!=512)return 1;
    for(int k=0;k<count;k++) {
        if(scanf("%d %d %d %d %" SCNu64,&n,&ch,&factor,&trial,&expected)!=5)return 1;
        int32_t samples[2][8192];
        int32_t *x[2]={samples[0],samples[1]};
        int16_t y[2048];
        uint32_t seed=0x418bd721;
        for(int c=0;c<ch;c++)for(int i=0;i<n*factor;i++) {
            seed=1664525u*seed+1013904223u;
            int32_t v=(int32_t)(seed>>16)-32768;
            switch(trial) {
                case 0:v=0;break;
                case 1:v>>=9;break;
                case 2:v>>=3;break;
                case 3:v*=256;break;
                case 4:v*=16384;break;
                case 5:v=(i&1)?-1073741824:1073741824;break;
                case 6:v=1073741824;break;
                default:v=i%29==0?1073741824:0;break;
            }
            samples[c][i]=v;
        }
        pitch_downsample(x,y,n,ch,factor,0);
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<n;i++)h=(h^(uint16_t)y[i])*UINT64_C(1099511628211);
        if(h!=expected) {
            fprintf(stderr,"pitch downsample %d %d %d %d: %" PRIu64 "/%" PRIu64 "\n",n,ch,factor,trial,h,expected);
            return 1;
        }
    }
    printf("%d fixed pitch downsample cases match native exactly\n",count);
    return 0;
}

int main(void)
{
    if(downsample())return 5;
    int rate,frame,lm,ch,trial,enabled,bytes,tapset,freq,strength,estimate,period,gain,code,count=0,active=0,err;
    uint64_t h,past_h,spec;
    CELTMode *m=NULL;
    CELTEncoder *st=NULL;
    int32_t past[2048]={0};
    uint32_t seed=0x783defad;
    while(scanf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %" SCNu64 " %" SCNu64 " %" SCNu64,
          &rate,&frame,&lm,&ch,&trial,&enabled,&bytes,&tapset,&freq,&strength,&estimate,&period,&gain,&code,&h,&past_h,&spec)==17) {
        if(trial==0) {
            if(st) opus_custom_encoder_destroy(st);
            if(m) opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err)return 1;
            st=opus_custom_encoder_create(m,ch,&err);
            if(!st||err)return 1;
            memset(past,0,sizeof(past));
            seed=0x783defad;
        }
        int n=m->shortMdctSize<<lm,ov=m->overlap,stride=n+ov;
        int32_t in[3072]={0},spectrum[2048]={0};
        for(int c=0;c<ch;c++) {
            memcpy(in+c*stride,past+(c+1)*1024-ov,ov*sizeof(int32_t));
            for(int i=0;i<n;i++) {
                seed=1664525u*seed+1013904223u;
                int32_t noise=((int32_t)(seed&65535)-32768)*1024;
                int32_t wave=celt_cos_norm((trial*n+i)*1491)*1024,v;
                switch(trial) {
                    case 0:v=0;break;
                    case 1:v=noise;break;
                    case 2:v=i<n/2?0:noise;break;
                    case 7:v=c==0?wave:noise;break;
                    case 8:v=c==0?noise:wave;break;
                    case 9:v=noise;break;
                    default:v=wave;
                }
                in[c*stride+ov+i]=v;
            }
        }
        opus_val32 native_strength;
        opus_val16 native_freq=tone_detect(in,ch,stride,&native_strength,rate);
        native_strength=MIN32(native_strength,QCONST32(1.f,29)-(estimate<<15));
        if(freq!=native_freq||strength!=native_strength) {
            fprintf(stderr,"tone %d %d %d %d %d %d/%d %d/%d\n",rate,frame,lm,ch,trial,native_freq,freq,native_strength,strength);
            return 2;
        }
        opus_val16 native_gain;
        int native_period,native_code;
        st->loss_rate=(trial%4)*3;
        int pf=run_prefilter(st,in,past,ch,n,tapset,&native_period,&native_gain,&native_code,enabled,5,estimate,bytes,&st->analysis,freq,strength);
        if((code!=0)!=pf||gain!=native_gain||period!=native_period||(code&&code!=native_code+1)||digest(in,ch*stride)!=h||digest(past,ch*1024)!=past_h) {
            fprintf(stderr,"prefilter %d %d %d %d %d pitch=%d/%d gain=%d/%d code=%d/%d h=%" PRIu64 "/%" PRIu64 "\n",rate,frame,lm,ch,trial,native_period,period,native_gain,gain,pf?native_code+1:0,code,digest(in,ch*stride),h);
            return 3;
        }
        int coded=trial%2==0?1:ch,tr=trial%3==0&&lm!=0,up=trial%2==0?1:2;
        compute_mdcts(m,tr?1<<lm:0,in,spectrum,coded,ch,lm,up,0);
        if(digest(spectrum,ch*n)!=spec) {fprintf(stderr,"mdct %d %d %d %d %d\n",rate,frame,lm,ch,trial);return 4;}
        if(code)active++;
        st->prefilter_period=native_period;
        st->prefilter_gain=native_gain;
        st->prefilter_tapset=tapset;
        count++;
    }
    if(st)opus_custom_encoder_destroy(st);
    if(m)opus_custom_mode_destroy(m);
    printf("%d fixed tone, prefilter and MDCT frames match native exactly (%d active)\n",count,active);
    return count==0;
}
