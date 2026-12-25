#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include "pitchdnn.h"

static uint32_t next(uint32_t *s){return *s=1664525u*(*s)+1013904223u;}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    unsigned char *blob=malloc(size);
    if(!blob||fread(blob,1,size,f)!=(size_t)size)return 1;
    fclose(f);
    PitchDNNState st;
    memset(&st,0,sizeof(st));
    if(pitchdnn_load_model(&st,blob,size))return 3;
    int trial,count=0;uint64_t expected;
    while(scanf("%d %" SCNu64,&trial,&expected)==2){
        pitchdnn_reset(&st);
        uint32_t seed=0x49371f13+trial;
        float ifs[88],xcorr[224];
        uint64_t h=UINT64_C(14695981039346656037);
        for(int i=0;i<1+trial%16;i++){
            for(int j=0;j<88;j++)ifs[j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/16384);
            for(int j=0;j<224;j++)xcorr[j]=((int32_t)(next(&seed)>>16)-32768)*(1.f/32768);
            float p=compute_pitchdnn(&st,ifs,xcorr,0);
            uint32_t v;memcpy(&v,&p,4);h=(h^v)*UINT64_C(1099511628211);
        }
        if(h!=expected){fprintf(stderr,"pitchdnn %d %" PRIu64 "/%" PRIu64 "\n",trial,h,expected);return 2;}
        count++;
    }
    free(blob);
    printf("%d pitchdnn sequences match scalar native exactly\n",count);
    return count==0;
}
