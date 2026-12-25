#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include "opus_custom.h"
#include "modes.h"
#include "mdct.h"

static uint64_t digest(const int32_t *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++) h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int rate,frame,lm,trial,count=0,err;
    uint32_t seed=0x783defad;
    uint64_t forward,inverse;
    OpusCustomMode *m=NULL;
    int32_t out[1536]={0};
    while(scanf("%d %d %d %d %" SCNu64 " %" SCNu64,&rate,&frame,&lm,&trial,&forward,&inverse)==6) {
        if(trial==0) {
            if(m) opus_custom_mode_destroy(m);
            m=opus_custom_mode_create(rate,frame,&err);
            if(!m||err) return 1;
            memset(out,0,sizeof(out));
            seed=0x783defad;
        }
        int n=m->shortMdctSize<<lm,ov=m->overlap,shift=m->maxLM-lm;
        int32_t input[1536],freq[1024];
        for(int i=0;i<n+ov;i++) {
            seed=1664525u*seed+1013904223u;
            input[i]=((int32_t)(seed&65535)-32768)*(1<<(trial*3));
        }
        clt_mdct_forward_c(&m->mdct,input,freq,m->window,ov,shift,1,0);
        if(digest(freq,n)!=forward) {fprintf(stderr,"forward rate=%d frame=%d lm=%d trial=%d\n",rate,frame,lm,trial);return 2;}
        clt_mdct_backward_c(&m->mdct,freq,out,m->window,ov,shift,1,0);
        if(digest(out,n+ov/2)!=inverse) {fprintf(stderr,"inverse rate=%d frame=%d lm=%d trial=%d\n",rate,frame,lm,trial);return 3;}
        memmove(out,out+n,(ov/2)*sizeof(*out));
        count++;
    }
    if(m) opus_custom_mode_destroy(m);
    printf("%d fixed MDCT/TDAC configurations match native exactly\n",count);
    return count==0;
}
