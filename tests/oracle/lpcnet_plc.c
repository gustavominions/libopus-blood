#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "lpcnet_private.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    unsigned char *blob=malloc(size);
    if(!blob||fread(blob,1,size,f)!=(size_t)size)return 1;
    fclose(f);
    LPCNetPLCState st;
    memset(&st,0,sizeof(st));
    if(lpcnet_plc_load_model(&st,blob,size))return 3;
    int trial,count=0;uint64_t expected;
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
        lpcnet_plc_reset(&st);
        uint32_t seed=0x53a8f017+trial;
        int16_t pcm[160];
        float fec[20];
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<50;i++){
            int loss=trial%4==0?(i>=8&&i<32):trial%4==1?i%5>=2:trial%4==2?i%7>=3:(i<12||i%3==0);
            if(loss){
                if(trial%3==1&&i%5==2){
                    lpcnet_plc_fec_clear(&st);
                    lpcnet_plc_fec_add(&st,NULL);
                    for(int j=0;j<5;j++){
                        for(int k=0;k<20;k++)fec[k]=((int32_t)(next(&seed)>>16)-32768)*(1.f/16384);
                        lpcnet_plc_fec_add(&st,fec);
                    }
                }
                lpcnet_plc_conceal(&st,pcm);
                for(int j=0;j<160;j++)h=(h^(uint16_t)pcm[j])*UINT64_C(1099511628211);
            }else{
                for(int j=0;j<160;j++)pcm[j]=(int32_t)(next(&seed)>>16)-32768;
                lpcnet_plc_update(&st,pcm);
            }
        }
        if(h!=expected){fprintf(stderr,"lpcnet plc %d %" PRIu64 "/%" PRIu64 "\n",trial,h,expected);return 2;}
        count++;
    }
    free(blob);
    printf("%d lpcnet plc sequences match scalar native exactly\n",count);
    return count==0;
}
