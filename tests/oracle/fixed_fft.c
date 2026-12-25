#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "kiss_fft.h"
#include "opus_custom.h"
#include "modes.h"

static uint64_t digest(const kiss_fft_cpx *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++) {
        h=(h^(uint32_t)x[i].r)*UINT64_C(1099511628211);
        h=(h^(uint32_t)x[i].i)*UINT64_C(1099511628211);
    }
    return h;
}

int main(void)
{
    int n,base,standard,trial,count=0;
    uint32_t seed=0x381073af;
    uint64_t tw,forward,inverse;
    const kiss_fft_state *f=NULL,*parent=NULL;
    while(scanf("%d %d %d %d %" SCNu64 " %" SCNu64 " %" SCNu64,&n,&base,&standard,&trial,&tw,&forward,&inverse)==7) {
        if(trial==0) {
            seed=0x381073af;
            if(standard) {
                int err;
                OpusCustomMode *m=opus_custom_mode_create(48000,960,&err);
                if(!m||err) return 1;
                int shift=0;
                while((n<<shift)!=480 && shift<4) shift++;
                if(shift>=4) return 2;
                f=m->mdct.kfft[shift];
            } else {
                parent=opus_fft_alloc_twiddles(base,NULL,NULL,NULL,0);
                if(!parent) return 3;
                f=n==base?parent:opus_fft_alloc_twiddles(n,NULL,NULL,parent,0);
                if(!f) return 4;
            }
        }
        uint64_t t=UINT64_C(14695981039346656037);
        for(int i=0;i<base;i++) {
            t=(t^(uint32_t)(int32_t)f->twiddles[i].r)*UINT64_C(1099511628211);
            t=(t^(uint32_t)(int32_t)f->twiddles[i].i)*UINT64_C(1099511628211);
        }
        if(t!=tw) {fprintf(stderr,"twiddle n=%d base=%d static=%d\n",n,base,standard);return 5;}
        kiss_fft_cpx input[512],out[512];
        for(int i=0;i<n;i++) {
            seed=1664525u*seed+1013904223u;input[i].r=((int32_t)(seed&65535)-32768)*(1<<trial);
            seed=1664525u*seed+1013904223u;input[i].i=((int32_t)(seed&65535)-32768)*(1<<trial);
        }
        opus_fft_c(f,input,out);
        if(digest(out,n)!=forward) {fprintf(stderr,"forward n=%d base=%d static=%d trial=%d\n",n,base,standard,trial);return 6;}
        opus_ifft_c(f,input,out);
        if(digest(out,n)!=inverse) {fprintf(stderr,"inverse n=%d base=%d static=%d trial=%d\n",n,base,standard,trial);return 7;}
        if(trial==2 && !standard) {
            if(f!=parent) opus_fft_free(f,0);
            opus_fft_free(parent,0);
            f=parent=NULL;
        }
        count++;
    }
    printf("%d fixed FFT/IFFT configurations match native exactly\n",count);
    return count==0;
}
