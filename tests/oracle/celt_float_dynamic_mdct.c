#include <stdint.h>
#include <stdio.h>
#include "opus_custom.h"
#include "modes.h"
#include "mdct.h"

int main(void)
{
    uint32_t seed=0x7d346a21;
    int rates[]={8000,12000,16000,24000,32000,44100,48000,96000};
    int frames[]={40,48,60,80,90,120,160,180,240,320,360,480,640,720,960,1024,1440,1920};
    int count=0;
    for(unsigned r=0;r<sizeof(rates)/sizeof(*rates);r++){
        for(unsigned f=0;f<sizeof(frames)/sizeof(*frames);f++){
            int err,rate=rates[r],frame=frames[f];
            const CELTMode *mode=opus_custom_mode_create(rate,frame,&err);
            if(!mode||err)continue;
            if(mode->shortMdctSize%2||mode->shortMdctSize>240){opus_custom_mode_destroy((CELTMode*)mode);continue;}
            for(int lm=0;lm<=mode->maxLM;lm++){
                int n=mode->shortMdctSize<<lm,ov=mode->overlap;
                if(n>1920||ov>240)return 1;
                uint32_t header[]={rate,frame,lm,n,ov,
#ifdef ENABLE_QEXT
                1
#else
                0
#endif
                };
                fwrite(header,sizeof(*header),6,stdout);
                float x[2160],y[2160],freq[1920];
                for(int i=0;i<n+ov;i++){
                    seed=1664525u*seed+1013904223u;
                    x[i]=(float)((int)(seed>>16)-32768);
                }
                fwrite(x,sizeof(float),n+ov,stdout);
                for(int i=0;i<ov/2;i++)y[i]=x[i];
                clt_mdct_forward(&mode->mdct,x,freq,mode->window,ov,mode->maxLM-lm,1,0);
                fwrite(freq,sizeof(float),n,stdout);
                clt_mdct_backward(&mode->mdct,freq,y,mode->window,ov,mode->maxLM-lm,1,0);
                fwrite(y,sizeof(float),n+ov/2,stdout);
                count++;
            }
            opus_custom_mode_destroy((CELTMode*)mode);
        }
    }
    return count==0;
}
