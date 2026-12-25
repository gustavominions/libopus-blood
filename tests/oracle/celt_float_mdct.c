#include <stdint.h>
#include <stdio.h>
#include "opus_custom.h"
#include "modes.h"
#include "mdct.h"

int main(void)
{
    uint32_t seed=0x7d346a21;
    int err;
    const CELTMode *mode=opus_custom_mode_create(48000,960,&err);
    if(!mode||err)return 1;
    for(int lm=0;lm<4;lm++){
        int n=120<<lm;
        for(int t=0;t<64;t++){
            float x[960],y[1080];
            for(int i=0;i<n;i++){
                seed=1664525u*seed+1013904223u;
                x[i]=(float)((int)(seed>>16)-32768);
            }
            for(int i=0;i<60;i++){
                seed=1664525u*seed+1013904223u;
                y[i]=(float)((int)(seed>>16)-32768);
            }
            fwrite(x,sizeof(float),n,stdout);
            fwrite(y,sizeof(float),60,stdout);
            clt_mdct_backward(&mode->mdct,x,y,mode->window,120,3-lm,1,0);
            fwrite(y,sizeof(float),n+60,stdout);
        }
    }
    return 0;
}
