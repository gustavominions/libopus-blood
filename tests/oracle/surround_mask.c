#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include "opus.h"
#include "opus_custom.h"
#include "opus_private.h"
#include "modes.h"

void surround_analysis(const CELTMode *, const void *, celt_glog *, opus_val32 *, opus_val32 *, int, int, int, int, opus_copy_channel_in_func, int);
static void copy_pcm(opus_res *dst, int dst_stride, const void *pcm, int stride, int channel, int n, void *unused)
{
    const opus_int16 *src=pcm;
    (void)unused;
    for (int i=0;i<n;i++) dst[i*dst_stride]=INT16TORES(src[i*stride+channel]);
}

int main(void)
{
    int err, count=0;
    float max=0;
#ifdef SOURCE96
    const CELTMode *mode=opus_custom_mode_create(96000,1920,&err);
    int rates[]={96000};
#else
    const CELTMode *mode=opus_custom_mode_create(48000,960,&err);
    int rates[]={8000,12000,16000,24000,48000};
#endif
    if (!mode || err) return 1;
    int durations[]={1,2,4,8,16,24,48};
    for (int r=0;r<(int)(sizeof(rates)/sizeof(rates[0]));r++) for (int channels=3;channels<=8;channels++) for (int j=0;j<7;j++) {
        int n=rates[r]*durations[j]/400;
        opus_int16 *pcm=malloc(n*channels*sizeof(*pcm));
        if (!pcm) return 2;
        float mem[1920]={0}, pre[8]={0}, mask[168];
        uint32_t seed=0x923a71ef;
        for (int frame=0;frame<3;frame++) {
            for (int i=0;i<n*channels;i++) {
                seed^=seed<<13;
                seed^=seed>>17;
                seed^=seed<<5;
                pcm[i]=frame==2?0:((int)(seed&65535)-32768)/(1+2*(i%channels));
            }
            surround_analysis(mode,pcm,mask,mem,pre,n,mode->overlap,channels,rates[r],copy_pcm,0);
            for (int i=0;i<channels*21;i++) {
                int v;
                if (scanf("%d",&v)!=1) return 3;
                float d=fabsf(mask[i]-v/100000.f);
                if (d>max) max=d;
                if (d>0.003f) {
                    fprintf(stderr,"rate %d channels %d units %d frame %d band %d: %.7g/%.7g diff %.7g\n",rates[r],channels,durations[j],frame,i,mask[i],v/100000.f,d);
                    return 4;
                }
            }
            count+=channels*21;
        }
        free(pcm);
    }
    printf("%d surround mask values, max absolute difference %.7g\n",count,max);
    return 0;
}
