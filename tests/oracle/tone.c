#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "celt_encoder.c"

int main(void)
{
    int rate,n,chans,trial,short_blocks,weak,channel,pitch,count=0,tonal=0;
    float f,strength,estimate;
    double max_freq=0,max_strength=0,max_estimate=0;
    while(scanf("%d %d %d %d %f %f %d %d %f %d %d",&rate,&n,&chans,&trial,&f,&strength,&short_blocks,&weak,&estimate,&channel,&pitch)==11) {
        float x[1920],native_strength,native_estimate;
        int native_channel=0,native_weak=0,native_pitch=0;
        for(int i=0;i<n*chans;i++) if(scanf("%f",&x[i])!=1) return 1;
        float freq=tone_detect(x,chans,n,&native_strength,rate);
        int native_short=transient_analysis(x,n,chans,&native_estimate,&native_channel,trial%2,&native_weak,freq,native_strength);
        if(native_strength>0.99f && freq>=0) {
            float a=freq;
            int multiple=1;
            if(a>=3.1416f) a=3.141593f-a;
            while(a>=multiple*.39f) multiple++;
            native_pitch=a>.006148f?IMIN((int)floor(.5+2.f*M_PI*multiple/a),1022):15;
            tonal++;
        }
        double fd=fabs(f-freq),sd=fabs(strength-native_strength),ed=fabs(estimate-native_estimate);
        if(fd>max_freq) max_freq=fd;
        if(sd>max_strength) max_strength=sd;
        if(ed>max_estimate) max_estimate=ed;
        if(fd>0.0001 || sd>0.0001 || ed>0.0001 || short_blocks!=native_short || weak!=native_weak || channel!=native_channel || pitch!=native_pitch) {
            fprintf(stderr,"rate=%d n=%d ch=%d trial=%d freq=%g/%g strength=%g/%g transient=%d/%d weak=%d/%d estimate=%g/%g channel=%d/%d pitch=%d/%d\n",
                rate,n,chans,trial,f,freq,strength,native_strength,short_blocks,native_short,weak,native_weak,estimate,native_estimate,channel,native_channel,pitch,native_pitch);
            return 2;
        }
        count++;
    }
    printf("%d tone/transient cases, %d tonal pitches, max error freq=%g strength=%g estimate=%g\n",count,tonal,max_freq,max_strength,max_estimate);
    return count==0;
}
