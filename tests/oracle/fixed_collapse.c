#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "opus_custom.h"
#include "modes.h"
#include "bands.h"
#include "vq.h"

static uint64_t digest(const int32_t *x,int n)
{
    uint64_t h=UINT64_C(14695981039346656037);
    for(int i=0;i<n;i++) h=(h^(uint32_t)x[i])*UINT64_C(1099511628211);
    return h;
}

int main(void)
{
    int rate,frame,lm,ch,trial,count=0;
    uint64_t expected,expected_haar;
    while(scanf("%d %d %d %d %d %" SCNu64 " %" SCNu64,&rate,&frame,&lm,&ch,&trial,&expected,&expected_haar)==7) {
        int err;
        CELTMode *m=opus_custom_mode_create(rate,frame,&err);
        if(!m||err) return 1;
        int n=m->shortMdctSize<<lm,end=m->effEBands,stride=m->nbEBands,start=trial==1?2:0;
        int32_t x[2048]={0},log[50]={0},prev1[50]={0},prev2[50]={0};
        int pulses[25]={0};
        unsigned char masks[50]={0};
        uint32_t seed=0x783defad;
        for(int c=0;c<ch;c++) for(int b=start;b<end;b++) {
            int first=c*n+(m->eBands[b]<<lm),last=c*n+(m->eBands[b+1]<<lm);
            masks[b*ch+c]=(b*11+c*7+trial*5)&((1<<(1<<lm))-1);
            for(int j=first;j<last;j++) {
                seed=1664525u*seed+1013904223u;
                x[j]=(((int32_t)(seed&65535)-32768)>>4)*1024;
            }
            renormalise_vector(x+first,last-first,2147483647,0);
            log[c*stride+b]=(((b*37+trial*13+c*17)%89)-48)*(1<<22);
            prev1[c*stride+b]=(((b*19+trial*7+c*5)%41)-32)*(1<<22);
            prev2[c*stride+b]=(((b*17+trial*3+c*11)%41)-32)*(1<<22);
            pulses[b]=16+b*3+trial*7;
        }
        if(ch==1) for(int b=start;b<end;b++) {
            prev1[stride+b]=(((b*19+trial*7+5)%41)-32)*(1<<22);
            prev2[stride+b]=(((b*17+trial*3+11)%41)-32)*(1<<22);
        }
        anti_collapse(m,x,masks,lm,ch,n,start,end,log,prev1,prev2,pulses,seed,trial%2,0);
        if(digest(x,n*ch)!=expected) {
            fprintf(stderr,"collapse rate=%d frame=%d lm=%d ch=%d trial=%d\n",rate,frame,lm,ch,trial);
            return 2;
        }
        for(int c=0;c<ch;c++) for(int b=start;b<end;b++) {
            int first=c*n+(m->eBands[b]<<lm),last=c*n+(m->eBands[b+1]<<lm);
            haar1(x+first,(last-first)/2,2);
        }
        if(digest(x,n*ch)!=expected_haar) {
            fprintf(stderr,"haar rate=%d frame=%d lm=%d ch=%d trial=%d\n",rate,frame,lm,ch,trial);
            return 3;
        }
        opus_custom_mode_destroy(m);
        count++;
    }
    printf("%d fixed anti-collapse and haar configurations match native\n",count);
    return count==0;
}
