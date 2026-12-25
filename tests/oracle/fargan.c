#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "fargan.h"
static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
static uint64_t floats(uint64_t h,const float *x,int n)
{
    for(int i=0;i<n;i++){uint32_t v;memcpy(&v,&x[i],4);h=(h^v)*UINT64_C(1099511628211);}
    return h;
}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    unsigned char *blob=malloc(size);
    if(fread(blob,1,size,f)!=(size_t)size)return 1;
    fclose(f);
    FARGANState st;
    memset(&st,0,sizeof(st));
    if(fargan_load_model(&st,blob,size))return 3;
    int trial,count=0;uint64_t expected;
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
        uint32_t seed=0x49371f13+trial;
        float pcm[320],features[100];
        for(int i=0;i<320;i++)pcm[i]=((int32_t)(next(&seed)>>16)-32768)*(1.f/131072);
        for(int i=0;i<100;i++)features[i]=((int32_t)(next(&seed)>>16)-32768)*(1.f/16384);
        fargan_cont(&st,pcm,features);
        uint64_t h=UINT64_C(14695981039346656037);
        int frames=1+trial%8;
        for(int i=0;i<frames;i++){
            for(int j=0;j<20;j++)features[j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/16384);
            fargan_synthesize(&st,pcm,features);
            h=floats(h,pcm,160);
        }
        if(h!=expected){fprintf(stderr,"fargan %d %" PRIu64 "/%" PRIu64 "\n",trial,h,expected);return 2;}
        count++;
    }
    free(blob);
    printf("%d FARGAN synthesis sequences match scalar native exactly\n",count);
    return count==0;
}
