#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "celt_encoder.c"

int main(void)
{
    int rate,frame,n,ch,trial,enabled,bytes,tapset,period,code,count=0,active=0;
    float freq,strength,estimate,gain;
    OpusCustomMode *m=NULL;
    CELTEncoder *st=NULL;
    float past[2048]={0};
    double max_error=0;
    while(scanf("%d %d %d %d %d %d %d %d %f %f %f %d %f %d",&rate,&frame,&n,&ch,&trial,&enabled,&bytes,&tapset,&freq,&strength,&estimate,&period,&gain,&code)==14) {
        if(trial==0) {
            if(st) opus_custom_encoder_destroy(st);
            if(m) opus_custom_mode_destroy(m);
            int err;
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err) return 1;
            st=opus_custom_encoder_create(m,ch,&err);
            if(!st||err) return 1;
            memset(past,0,sizeof(past));
        }
        int ov=m->overlap,span=n+ov;
        float in[3072]={0},expected[2048],native_gain;
        int native_period,native_code;
        for(int c=0;c<ch;c++) {
            memcpy(in+c*span,past+(c+1)*1024-ov,ov*sizeof(float));
            for(int i=0;i<n;i++) if(scanf("%f",&in[c*span+ov+i])!=1) return 2;
            for(int i=0;i<n;i++) if(scanf("%f",&expected[c*n+i])!=1) return 2;
        }
        float native_strength,native_freq=tone_detect(in,ch,span,&native_strength,rate);
        native_strength=fminf(native_strength,1-estimate);
        if(fabsf(freq-native_freq)>.0001 || fabsf(strength-native_strength)>.0001) return 3;
        int pf=run_prefilter(st,in,past,ch,n,tapset,&native_period,&native_gain,&native_code,enabled,5,estimate,bytes,&st->analysis,freq,strength);
        if((code!=0)!=pf || gain!=native_gain || (code && (period!=native_period || code!=native_code+1))) {
            fprintf(stderr,"rate=%d frame=%d ch=%d trial=%d pitch=%d/%d gain=%g/%g code=%d/%d\n",rate,frame,ch,trial,period,native_period,gain,native_gain,code,pf?native_code+1:0);
            return 4;
        }
        for(int c=0;c<ch;c++) for(int i=0;i<n;i++) {
            double diff=fabs(expected[c*n+i]-in[c*span+ov+i]);
            if(diff>max_error) max_error=diff;
            if(diff>.025) {
                fprintf(stderr,"rate=%d frame=%d ch=%d trial=%d sample=%d difference=%g\n",rate,frame,ch,trial,i,diff);
                return 5;
            }
        }
        if(code) active++;
        st->prefilter_period=native_period;
        st->prefilter_gain=native_gain;
        st->prefilter_tapset=tapset;
        count++;
    }
    if(st) opus_custom_encoder_destroy(st);
    if(m) opus_custom_mode_destroy(m);
    printf("%d mode-aware prefilter frames, %d active, max sample error=%g\n",count,active,max_error);
    return count==0;
}
