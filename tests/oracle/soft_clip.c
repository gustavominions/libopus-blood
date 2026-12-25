#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "opus.h"

static uint64_t mix(uint64_t h,float v)
{
    uint32_t bits;
    memcpy(&bits,&v,sizeof(bits));
    return (h^bits)*UINT64_C(1099511628211);
}

int main(void)
{
    const int channels[]={1,2,3,6,16,255};
    const int sizes[]={1,7,17,120};
    for(int c=0;c<6;c++)for(int n=0;n<4;n++)for(int mode=0;mode<3;mode++){
        float pcm[30600],mem[255]={0};
        uint32_t seed=0x56a9dc31u;
        int ch=channels[c],len=sizes[n];
        for(int t=0;t<8;t++){
            uint64_t h=UINT64_C(14695981039346656037);
            for(int i=0;i<ch*len;i++){
                seed=1664525u*seed+1013904223u;
                int v=(int)(seed>>16)-32768;
                if(mode==2)v=(v<0?-v:v)*((i/ch+t*len)%23<17?1:-1);
                pcm[i]=v*(mode==0?1.f:mode==1?3.f:2.f)/32768.f;
            }
            opus_pcm_soft_clip(pcm,len,ch,mem);
            for(int i=0;i<ch*len;i++)h=mix(h,pcm[i]);
            for(int i=0;i<ch;i++)h=mix(h,mem[i]);
            printf("%d %d %d %d %" PRIu64 "\n",ch,len,mode,t,h);
        }
    }
    return 0;
}
